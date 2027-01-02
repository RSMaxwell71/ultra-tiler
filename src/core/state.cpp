#include "state.h"

#include <algorithm>

namespace State
{

QString key(const QString &output, const QString &desktopId, const QString &activity)
{
    return output + "|" + desktopId + "|" + activity;
}

QString outputOf(const QString &k) { return k.section('|', 0, 0); }

Context &context(St &st, const QString &k) { return st.contexts[k]; }

Context *findContext(St &st, const QString &k)
{
    const auto it = st.contexts.find(k);
    return it == st.contexts.end() ? nullptr : &it->second;
}

Screen &screen(St &st, const QString &output, const Config::Cfg &cfg)
{
    return st.screens.try_emplace(output, Screen{cfg.masterRatio, cfg.masterCount}).first->second;
}

void resetScreens(St &st) { st.screens.clear(); }

Win &win(St &st, const QString &id) { return st.windows[id]; }

Win *findWin(St &st, const QString &id)
{
    const auto it = st.windows.find(id);
    return it == st.windows.end() ? nullptr : &it->second;
}

static const QSizeF MIN_TILE(100, 100); // for a window that declares no minimum or a smaller one: its neighbours could squeeze it to nothing

QHash<QString, QSizeF> layoutMinSizes(const St &st, const QHash<QString, QSizeF> &sizes)
{
    QHash<QString, QSizeF> out;
    for (auto it = sizes.cbegin(); it != sizes.cend(); ++it) {
        const auto w = st.windows.find(it.key());
        if (w == st.windows.end() || !w->second.tiledMax) {
            out.insert(it.key(), it.value().expandedTo(MIN_TILE));
        }
    }
    return out;
}

static bool laidOut(const Win &w) { return w.mode == Mode::Tile && !w.detached; }

// ---- context order ----

void insertAt(St &st, const QString &k, const QString &id, int index)
{
    Context &c = context(st, k);
    if (c.order.contains(id)) {
        return;
    }
    if (index < 0 || index > c.order.size()) {
        index = c.order.size();
    }
    if (!c.rows.isEmpty() && c.rows.size() == c.order.size()) { // keep the shares in step with the order
        const Win *w = findWin(st, id);
        c.rows.insert(index, w && w->rowsShare > 0 ? w->rowsShare : 1.0 / (c.order.size() + 1));
    }
    // Back into an earlier slot: split the tile of the window now in that slot, taking its first half.
    c.tree = index < c.order.size() ? Layout::treeInsert(std::move(c.tree), id, c.order[index], true)
                                    : Layout::treeInsert(std::move(c.tree), id, c.last);
    c.order.insert(index, id);
    c.last = id;
}

int removeFrom(St &st, const QString &k, const QString &id)
{
    Context *c = findContext(st, k);
    if (!c) {
        return -1;
    }
    const int i = c->order.indexOf(id);
    if (i < 0) {
        return -1;
    }
    c->order.removeAt(i);
    if (c->rows.size() == c->order.size() + 1) { // remember the share for when it comes back
        win(st, id).rowsShare = c->rows.takeAt(i);
    }
    c->tree = Layout::treeRemove(std::move(c->tree), id);
    if (c->half && c->half->id == id) {
        c->half.reset();
    }
    if (c->last == id) {
        c->last = c->order.isEmpty() ? QString() : c->order.last();
    }
    return i;
}

bool swap(St &st, const QString &k, const QString &a, const QString &b)
{
    Context *c = findContext(st, k);
    if (!c) {
        return false;
    }
    if (c->half && (c->half->id == a || c->half->id == b)) {
        clearHalf(st, k);
    }
    const int i = c->order.indexOf(a), j = c->order.indexOf(b);
    if (i < 0 || j < 0) {
        return false;
    }
    c->order[i] = b;
    c->order[j] = a;
    Layout::treeSwap(c->tree.get(), a, b);
    return true;
}

bool move(St &st, const QString &k, const QString &id, const QString &targetId, Layout::Dir dir)
{
    Context *c = findContext(st, k);
    if (!c || id == targetId) {
        return false;
    }
    if (c->half && (c->half->id == id || c->half->id == targetId)) {
        clearHalf(st, k);
    }
    const int i = c->order.indexOf(id);
    int j = c->order.indexOf(targetId);
    if (i < 0 || j < 0) {
        return false;
    }
    c->order.removeAt(i);
    j = c->order.indexOf(targetId);
    c->order.insert(i <= j ? j + 1 : j, id);
    c->tree = Layout::treeInsertBeside(Layout::treeRemove(std::move(c->tree), id), id, targetId, dir);
    return true;
}

bool rowsGrow(St &st, const QString &k, const QString &id, double delta)
{
    Context *c = findContext(st, k);
    const int n = c ? c->order.size() : 0;
    const int i = c ? c->order.indexOf(id) : -1;
    if (i < 0 || n < 2) {
        return false;
    }
    if (c->rows.size() != n) {
        c->rows = QList<double>(n, 1.0 / n);
    }
    const int j = i + 1 < n ? i + 1 : i - 1;
    // Shares are weights (a new row adds its own on top), so the step and the floor of 10% of
    // the area's height are taken against their current total.
    double total = 0;
    for (double r : c->rows) {
        total += r;
    }
    const double step = delta * total, floor = 0.1 * total;
    const double d = step > 0 ? std::min(step, std::max(0.0, c->rows[j] - floor))
                              : std::max(step, std::min(0.0, floor - c->rows[i]));
    if (d == 0) {
        return false;
    }
    c->rows[i] += d;
    c->rows[j] -= d;
    return true;
}

// ---- half tiling ----

bool setHalf(St &st, const QString &k, const QString &id, Layout::Dir side)
{
    Context *c = findContext(st, k);
    if (!c || !c->order.contains(id)) {
        return false;
    }
    if (c->half && c->half->id == id && c->half->side == side) { // same key: release
        clearHalf(st, k);
        return true;
    }
    if (c->half && c->half->id != id) {
        clearHalf(st, k);
    }
    if (!c->half) {
        c->tree = Layout::treeRemove(std::move(c->tree), id);
    }
    c->half = Layout::Half{id, side};
    return true;
}

void clearHalf(St &st, const QString &k)
{
    Context *c = findContext(st, k);
    if (!c || !c->half) {
        return;
    }
    const QString id = c->half->id;
    const int i = c->order.indexOf(id);
    c->half.reset();
    if (i < 0) {
        return;
    }
    c->tree = i < c->order.size() - 1 ? Layout::treeInsert(std::move(c->tree), id, c->order[i + 1], true)
                                      : Layout::treeInsert(std::move(c->tree), id, c->last);
}

// ---- window lifecycle ----

void tile(St &st, const QString &id, const QString &k)
{
    Win &w = win(st, id);
    w.mode = Mode::Tile;
    w.key = k;
    w.detached = false;
    w.autoFloat = false;
    w.noRoom = false;
    insertAt(st, k, id);
}

void setFloat(St &st, const QString &id, bool autoFloated)
{
    Win &w = win(st, id);
    if (laidOut(w)) {
        removeFrom(st, w.key, id);
    }
    w.mode = Mode::Float;
    w.detached = false;
    w.tiledMax = false;
    w.autoFloat = autoFloated;
    w.noRoom = false;
}

void setFloatNoRoom(St &st, const QString &id)
{
    setFloat(st, id);
    win(st, id).noRoom = true;
}

void releaseNoRoom(St &st, const QString &id)
{
    Win *w = findWin(st, id);
    if (!w) {
        return;
    }
    w->noRoom = false;
    w->autoFloat = false;
}

bool retileNoRoom(St &st, const QString &id, const QString &k)
{
    Win *w = findWin(st, id);
    if (!w || w->mode != Mode::Float || !w->noRoom) {
        return false;
    }
    tile(st, id, k);
    return true;
}

bool retileAutoFloat(St &st, const QString &id, const QString &k)
{
    Win *w = findWin(st, id);
    if (!w || w->mode != Mode::Float || !w->autoFloat) {
        return false;
    }
    tile(st, id, k);
    return true;
}

static void dropFromScratch(St &st, QString id) // by value: id may be an element of st.scratch
{
    st.scratch.removeAll(id);
    if (st.lastScratch == id) {
        st.lastScratch = st.scratch.isEmpty() ? QString() : st.scratch.last();
    }
}

void forget(St &st, const QString &id)
{
    const Win *w = findWin(st, id);
    if (!w) {
        return;
    }
    if (laidOut(*w)) {
        removeFrom(st, w->key, id);
    }
    dropFromScratch(st, id);
    st.windows.erase(id);
}

bool detach(St &st, const QString &id)
{
    Win *w = findWin(st, id);
    if (!w || !laidOut(*w)) {
        return false;
    }
    w->slot = removeFrom(st, w->key, id);
    w->detached = true;
    w->tiledMax = false;
    return true;
}

bool reattach(St &st, const QString &id)
{
    Win *w = findWin(st, id);
    if (!w || w->mode != Mode::Tile || !w->detached) {
        return false;
    }
    w->detached = false;
    insertAt(st, w->key, id, w->slot);
    return true;
}

bool rekey(St &st, const QString &id, const QString &k)
{
    Win *w = findWin(st, id);
    if (!w) {
        return false;
    }
    // Sweep every order, not only the one it is filed under: screens that vanish and come back
    // renamed can leave stale copies behind.
    bool changed = false;
    QStringList stale;
    for (const auto &[ck, c] : st.contexts) {
        if (c.order.contains(id) && (ck != k || !laidOut(*w))) {
            stale << ck;
        }
    }
    for (const QString &ck : stale) {
        removeFrom(st, ck, id);
        changed = true;
    }
    if (w->key != k) {
        w->key = k;
        w->tiledMax = false;
        changed = true;
    }
    if (laidOut(*w) && !st.contexts[k].order.contains(id)) {
        insertAt(st, k, id);
        changed = true;
    }
    return changed;
}

// ---- scratchpad ----

void scratchSend(St &st, const QString &id)
{
    setFloat(st, id);
    win(st, id).mode = Mode::Scratch;
    if (!st.scratch.contains(id)) {
        st.scratch << id;
    }
}

void scratchTake(St &st, const QString &id, const QString &k)
{
    dropFromScratch(st, id);
    if (st.scratch.isEmpty()) {
        st.scratchShown = false;
    }
    tile(st, id, k);
}

QStringList visible(St &st, const QString &k)
{
    const Context *c = findContext(st, k);
    return c ? c->order : QStringList();
}

}
