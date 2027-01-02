#include "layout.h"

#include <QHash>
#include <QSet>
#include <algorithm>
#include <bit>
#include <cmath>
#include <tuple>

namespace Layout
{

static const double MIN_RATIO = 0.1, MAX_RATIO = 0.9;

// Math.round of the script: halves go up, also for negative coordinates.
static double jsRound(double v) { return std::floor(v + 0.5); }

std::optional<QRectF> rectOf(const Rects &rects, const QString &id)
{
    for (const auto &[i, r] : rects) {
        if (i == id) {
            return r;
        }
    }
    return std::nullopt;
}

double clampRatio(double r) { return std::min(MAX_RATIO, std::max(MIN_RATIO, r)); }

bool isPortrait(const QRectF &area) { return area.height() > area.width(); }

static QRectF inset(const QRectF &r, double d) { return r.adjusted(d, d, -d, -d); }

static QRectF round(const QRectF &r)
{
    const double x = jsRound(r.x()), y = jsRound(r.y());
    return QRectF(x, y, jsRound(r.x() + r.width()) - x, jsRound(r.y() + r.height()) - y);
}

// Sizes that sum to total: the shares, moved only as far as the minimums need.
// When the minimums do not fit, the shares are kept and the too-small windows are reported.
static QList<double> allocate(double total, const QList<double> &weights, const QList<double> &mins)
{
    const int n = weights.size();
    double weightSum = 0, minSum = 0;
    for (int i = 0; i < n; i++) {
        weightSum += weights.value(i);
        minSum += mins.value(i);
    }
    QList<double> out;
    for (int i = 0; i < n; i++) {
        out << (weightSum > 0 ? total * weights.value(i) / weightSum : total / n);
    }
    if (minSum > total) {
        return out;
    }
    double deficit = 0, surplus = 0;
    for (int i = 0; i < n; i++) {
        if (out[i] < mins.value(i)) {
            deficit += mins.value(i) - out[i];
        } else {
            surplus += out[i] - mins.value(i);
        }
    }
    if (deficit <= 0) {
        return out;
    }
    // Raise the short ones to their minimum, taking the difference from the ones with slack.
    for (int i = 0; i < n; i++) {
        const double m = mins.value(i);
        out[i] = out[i] < m ? m : out[i] - (out[i] - m) * deficit / surplus;
    }
    return out;
}

// Split r into k equal parts along its longer side (side by side when wider than tall),
// each part at least mins[i] where the minimums allow it.
static QList<QRectF> splitAlong(const QRectF &r, int k, const QList<QSizeF> &mins)
{
    QList<QRectF> out;
    const bool wide = r.width() >= r.height();
    QList<double> weights(k, 1.0), needs;
    for (int i = 0; i < k; i++) {
        needs << (wide ? mins.value(i, QSizeF(0, 0)).width() : mins.value(i, QSizeF(0, 0)).height());
    }
    const QList<double> sizes = allocate(wide ? r.width() : r.height(), weights, needs);
    double pos = wide ? r.x() : r.y();
    for (int i = 0; i < k; i++) {
        out << (wide ? QRectF(pos, r.y(), sizes[i], r.height()) : QRectF(r.x(), pos, r.width(), sizes[i]));
        pos += sizes[i];
    }
    return out;
}

// A missing minimum is no minimum: QSizeF's own default is (-1, -1).
static QSizeF minOf(const QHash<QString, QSizeF> &mins, const QString &id)
{
    return mins.value(id, QSizeF(0, 0));
}

// Minimum width and height a group of tiles needs when splitAlong shares its rect.
static QSizeF groupMin(const QRectF &r, const QList<QSizeF> &mins)
{
    QSizeF out(0, 0);
    const bool wide = r.width() >= r.height();
    for (const QSizeF &m : mins) {
        out.setWidth(wide ? out.width() + m.width() : std::max(out.width(), m.width()));
        out.setHeight(wide ? std::max(out.height(), m.height()) : out.height() + m.height());
    }
    return out;
}

// ---- master-stack ----

static QList<QRectF> masterStack(const QRectF &area, const QStringList &ids, double ratio, int count,
                                 const QHash<QString, QSizeF> &mins)
{
    const int n = ids.size();
    const int m = std::min(count, n);
    if (n == 0) {
        return {};
    }
    const auto minList = [&](int from, int to) {
        QList<QSizeF> out;
        for (int i = from; i < to; i++) {
            out << minOf(mins, ids.at(i));
        }
        return out;
    };
    if (m == n) {
        return splitAlong(area, n, minList(0, n));
    }
    const bool portrait = isPortrait(area);
    const double total = portrait ? area.height() : area.width();
    double at = total * ratio;
    // Move the master/stack edge until each side can hold its own minimums.
    for (int pass = 0; pass < 2; pass++) {
        const QRectF master = portrait ? QRectF(area.x(), area.y(), area.width(), at)
                                       : QRectF(area.x(), area.y(), at, area.height());
        const QRectF stack = portrait ? QRectF(area.x(), area.y() + at, area.width(), total - at)
                                      : QRectF(area.x() + at, area.y(), total - at, area.height());
        const QSizeF masterNeed = groupMin(master, minList(0, m));
        const QSizeF stackNeed = groupMin(stack, minList(m, n));
        const double needMaster = portrait ? masterNeed.height() : masterNeed.width();
        const double needStack = portrait ? stackNeed.height() : stackNeed.width();
        if (needMaster + needStack > total) {
            break; // not both sides: the windows that do not fit are reported
        }
        const double moved = std::clamp(at, needMaster, total - needStack);
        if (moved == at) {
            break;
        }
        at = moved;
    }
    const QRectF master = portrait ? QRectF(area.x(), area.y(), area.width(), at)
                                   : QRectF(area.x(), area.y(), at, area.height());
    const QRectF stack = portrait ? QRectF(area.x(), area.y() + at, area.width(), area.height() - at)
                                  : QRectF(area.x() + at, area.y(), area.width() - at, area.height());
    return splitAlong(master, m, minList(0, m)) + splitAlong(stack, n - m, minList(m, n));
}

// ---- quarter ----

static QList<QRectF> quarter(const QRectF &a, const QStringList &ids, const QHash<QString, QSizeF> &mins)
{
    const int n = ids.size();
    if (n == 0) {
        return {};
    }
    if (n == 1) {
        return {a};
    }
    const auto m = [&](int i) { return minOf(mins, ids.at(i)); };
    // The 50/50 edge moves only as far as the minimums on each side need.
    const auto edge = [](double total, double needA, double needB) {
        return needA + needB <= total ? std::clamp(total / 2, needA, total - needB) : total / 2;
    };
    const double w = a.width(), h = a.height();
    if (n == 2) {
        const double x = edge(w, m(0).width(), m(1).width());
        return {QRectF(a.x(), a.y(), x, h), QRectF(a.x() + x, a.y(), w - x, h)};
    }
    double bottomNeed = 0;
    for (int i = 2; i < n; i++) {
        bottomNeed = std::max(bottomNeed, m(i).height());
    }
    const double y = edge(h, std::max(m(0).height(), m(1).height()), bottomNeed);
    const double topX = edge(w, m(0).width(), m(1).width());
    const QRectF tl(a.x(), a.y(), topX, y), tr(a.x() + topX, a.y(), w - topX, y);
    if (n == 3) {
        return {tl, tr, QRectF(a.x(), a.y() + y, w, h - y)};
    }
    double brNeed = 0;
    for (int i = 3; i < n; i++) {
        brNeed = std::max(brNeed, m(i).width());
    }
    const double bottomX = edge(w, m(2).width(), brNeed);
    QList<QRectF> out{tl, tr, QRectF(a.x(), a.y() + y, bottomX, h - y)};
    for (int i = 3; i < n; i++) {
        out << QRectF(a.x() + bottomX, a.y() + y, w - bottomX, h - y);
    }
    return out;
}

// ---- dwindle tree ----

static Tree leaf(const QString &id)
{
    auto n = std::make_unique<Node>();
    n->id = id;
    return n;
}

static Tree split(Tree a, Tree b, char axis = 0, bool toggled = false)
{
    auto n = std::make_unique<Node>();
    n->axis = axis;
    n->toggled = toggled;
    n->a = std::move(a);
    n->b = std::move(b);
    return n;
}

QStringList leaves(const Node *node)
{
    if (!node) {
        return {};
    }
    return node->isLeaf() ? QStringList{node->id} : leaves(node->a.get()) + leaves(node->b.get());
}

// Replace the leaf of id with fn(leaf).
static Tree replaceLeaf(Tree node, const QString &id, const std::function<Tree(Tree)> &fn)
{
    if (!node) {
        return node;
    }
    if (node->isLeaf()) {
        return node->id == id ? fn(std::move(node)) : std::move(node);
    }
    node->a = replaceLeaf(std::move(node->a), id, fn);
    node->b = replaceLeaf(std::move(node->b), id, fn);
    return node;
}

Tree treeInsert(Tree tree, const QString &id, const QString &targetId, bool first)
{
    if (!tree) {
        return leaf(id);
    }
    const QStringList all = leaves(tree.get());
    const QString target = all.contains(targetId) ? targetId : all.last();
    return replaceLeaf(std::move(tree), target, [&](Tree old) {
        return first ? split(leaf(id), std::move(old)) : split(std::move(old), leaf(id));
    });
}

Tree treeRemove(Tree node, const QString &id)
{
    if (!node) {
        return nullptr;
    }
    if (node->isLeaf()) {
        return node->id == id ? nullptr : std::move(node);
    }
    if (node->a->isLeaf() && node->a->id == id) {
        return std::move(node->b);
    }
    if (node->b->isLeaf() && node->b->id == id) {
        return std::move(node->a);
    }
    node->a = treeRemove(std::move(node->a), id);
    node->b = treeRemove(std::move(node->b), id);
    return node;
}

void treeSwap(Node *node, const QString &a, const QString &b)
{
    if (!node) {
        return;
    }
    if (node->isLeaf()) {
        if (node->id == a) {
            node->id = b;
        } else if (node->id == b) {
            node->id = a;
        }
        return;
    }
    treeSwap(node->a.get(), a, b);
    treeSwap(node->b.get(), a, b);
}

Parent treeParent(Node *node, const QString &id)
{
    if (!node || node->isLeaf()) {
        return {};
    }
    if (node->a->isLeaf() && node->a->id == id) {
        return {node, 'a'};
    }
    if (node->b->isLeaf() && node->b->id == id) {
        return {node, 'b'};
    }
    const Parent p = treeParent(node->a.get(), id);
    return p.node ? p : treeParent(node->b.get(), id);
}

Tree treeInsertBeside(Tree tree, const QString &id, const QString &targetId, Dir dir)
{
    return replaceLeaf(std::move(tree), targetId, [&](Tree old) {
        const bool after = dir == Dir::Right || dir == Dir::Down;
        const char axis = dir == Dir::Left || dir == Dir::Right ? 'h' : 'v';
        return after ? split(std::move(old), leaf(id), axis, true) : split(leaf(id), std::move(old), axis, true);
    });
}

Tree treeFromOrder(const QStringList &order)
{
    Tree tree;
    QString prev;
    for (const QString &id : order) {
        tree = treeInsert(std::move(tree), id, prev);
        prev = id;
    }
    return tree;
}

void treeResetAxes(Node *node)
{
    if (!node || node->isLeaf()) {
        return;
    }
    if (!node->toggled) {
        node->axis = 0;
    }
    treeResetAxes(node->a.get());
    treeResetAxes(node->b.get());
}

static void turn(Node *split) { split->axis = split->axis == 'h' ? 'v' : 'h'; }

bool treeToggle(Node *tree, const QString &id)
{
    const Parent p = treeParent(tree, id);
    if (!p.node) {
        return false;
    }
    turn(p.node);
    p.node->toggled = true;
    return true;
}

// A tile is inset by inner/2 on every side, so a leaf must be that much larger than its window's minimum.
static QHash<QString, QSizeF> paddedMinimums(const QHash<QString, QSizeF> &mins, double inner)
{
    QHash<QString, QSizeF> out;
    for (auto it = mins.cbegin(); it != mins.cend(); ++it) {
        const QSizeF m = it.value();
        out.insert(it.key(), QSizeF(m.width() > 0 ? m.width() + inner : 0, m.height() > 0 ? m.height() + inner : 0));
    }
    return out;
}

static bool hasActive(const Node *node, const QSet<QString> &active)
{
    if (!node) {
        return false;
    }
    return node->isLeaf() ? active.contains(node->id) : hasActive(node->a.get(), active) || hasActive(node->b.get(), active);
}

// Minimum size the active leaves of this subtree need, with the axes it will use in region.
static QSizeF subtreeMin(const Node *node, const QRectF &region, const QHash<QString, QSizeF> &mins, const QSet<QString> &active)
{
    if (!node) {
        return QSizeF(0, 0);
    }
    if (node->isLeaf()) {
        return active.contains(node->id) ? minOf(mins, node->id) : QSizeF(0, 0);
    }
    const char axis = node->axis ? node->axis : (region.width() >= region.height() ? 'h' : 'v');
    QRectF ra, rb;
    if (axis == 'h') {
        const double w = region.width() * node->ratio;
        ra = QRectF(region.x(), region.y(), w, region.height());
        rb = QRectF(region.x() + w, region.y(), region.width() - w, region.height());
    } else {
        const double h = region.height() * node->ratio;
        ra = QRectF(region.x(), region.y(), region.width(), h);
        rb = QRectF(region.x(), region.y() + h, region.width(), region.height() - h);
    }
    const QSizeF a = subtreeMin(node->a.get(), ra, mins, active), b = subtreeMin(node->b.get(), rb, mins, active);
    return axis == 'h' ? QSizeF(a.width() + b.width(), std::max(a.height(), b.height()))
                       : QSizeF(std::max(a.width(), b.width()), a.height() + b.height());
}

static void dwindle(Node *node, const QRectF &region, const QHash<QString, QSizeF> &mins,
                    const QSet<QString> &active, QHash<QString, QRectF> &out)
{
    if (!node) {
        return;
    }
    if (node->isLeaf()) {
        if (active.contains(node->id)) {
            out[node->id] = region;
        }
        return;
    }
    const bool aOn = hasActive(node->a.get(), active), bOn = hasActive(node->b.get(), active);
    if (!aOn && !bOn) {
        return;
    }
    if (!aOn) { // the other side has the whole region, like after a close
        dwindle(node->b.get(), region, mins, active, out);
        return;
    }
    if (!bOn) {
        dwindle(node->a.get(), region, mins, active, out);
        return;
    }
    if (!node->axis) {
        node->axis = region.width() >= region.height() ? 'h' : 'v';
    }
    node->region = region;
    const bool h = node->axis == 'h';
    const double total = h ? region.width() : region.height();
    QRectF ra, rb;
    if (h) {
        const double w = region.width() * node->ratio;
        ra = QRectF(region.x(), region.y(), w, region.height());
        rb = QRectF(region.x() + w, region.y(), region.width() - w, region.height());
    } else {
        const double tall = region.height() * node->ratio;
        ra = QRectF(region.x(), region.y(), region.width(), tall);
        rb = QRectF(region.x(), region.y() + tall, region.width(), region.height() - tall);
    }
    const QSizeF minA = subtreeMin(node->a.get(), ra, mins, active), minB = subtreeMin(node->b.get(), rb, mins, active);
    const double needA = h ? minA.width() : minA.height(), needB = h ? minB.width() : minB.height();
    double at = total * node->ratio;
    if (needA + needB <= total) { // move the edge only as far as the minimums need
        at = std::clamp(at, needA, total - needB);
    }
    if (h) {
        dwindle(node->a.get(), QRectF(region.x(), region.y(), at, region.height()), mins, active, out);
        dwindle(node->b.get(), QRectF(region.x() + at, region.y(), region.width() - at, region.height()), mins, active, out);
    } else {
        dwindle(node->a.get(), QRectF(region.x(), region.y(), region.width(), at), mins, active, out);
        dwindle(node->b.get(), QRectF(region.x(), region.y() + at, region.width(), region.height() - at), mins, active, out);
    }
}

// ---- entry point ----

// Split r into the half on `side` (first) and the rest (second), the first `size` wide (Left,
// Right) or high (Up, Down); size < 0 means half.
static std::pair<QRectF, QRectF> halves(const QRectF &r, Dir side, double size = -1)
{
    const bool horizontal = side == Dir::Left || side == Dir::Right;
    const double w = horizontal && size >= 0 ? size : r.width() / 2;
    const double h = !horizontal && size >= 0 ? size : r.height() / 2;
    const QRectF left(r.x(), r.y(), w, r.height()), leftRest(r.x() + w, r.y(), r.width() - w, r.height());
    const QRectF right(r.x() + r.width() - w, r.y(), w, r.height()), rightRest(r.x(), r.y(), r.width() - w, r.height());
    const QRectF top(r.x(), r.y(), r.width(), h), topRest(r.x(), r.y() + h, r.width(), r.height() - h);
    const QRectF bottom(r.x(), r.y() + r.height() - h, r.width(), h), bottomRest(r.x(), r.y(), r.width(), r.height() - h);
    switch (side) {
    case Dir::Left:
        return {left, leftRest};
    case Dir::Right:
        return {right, rightRest};
    case Dir::Up:
        return {top, topRest};
    default:
        return {bottom, bottomRest};
    }
}

// Rects for the non-half windows inside region, before the tile inset.
static QHash<QString, QRectF> layoutOthers(const QString &layout, const QRectF &region, const QStringList &others,
                                           const Params &params, const QHash<QString, QSizeF> &mins,
                                           const QSet<QString> &active, const QHash<QString, double> &shares)
{
    QHash<QString, QRectF> raw;
    if (others.isEmpty()) {
        return raw;
    }
    if (layout == "dwindle") {
        dwindle(params.tree, region, mins, active, raw);
    } else if (layout == "monocle") {
        for (const QString &id : others) {
            raw[id] = region;
        }
    } else if (layout == "rows") {
        const int m = others.size();
        // A row that floated takes its share with it; allocate() renormalizes the rest.
        QList<double> rows;
        for (const QString &id : others) {
            rows << shares.value(id, 0.0);
        }
        QList<double> needs;
        for (const QString &id : others) {
            needs << minOf(mins, id).height();
        }
        const QList<double> sizes = allocate(region.height(), rows, needs);
        double y = region.y();
        for (int i = 0; i < m; i++) {
            const double h = i == m - 1 ? region.bottom() - y : sizes[i];
            raw[others[i]] = QRectF(region.x(), y, region.width(), h);
            y += h;
        }
    } else {
        const QList<QRectF> rects = layout == "quarter" ? quarter(region, others, mins)
                                                        : masterStack(region, others, params.masterRatio, params.masterCount, mins);
        for (int i = 0; i < others.size(); i++) {
            raw[others[i]] = rects[i];
        }
    }
    return raw;
}

// Height share per window from the context's order; a stale size means equal heights.
static QHash<QString, double> rowShares(const QStringList &ids, const QList<double> &rows)
{
    QHash<QString, double> out;
    if (rows.size() == ids.size()) {
        for (int i = 0; i < ids.size(); i++) {
            out.insert(ids[i], rows[i]);
        }
    }
    return out;
}

static bool allFit(const Rects &rects, const QHash<QString, QSizeF> &mins)
{
    return std::all_of(rects.cbegin(), rects.cend(), [&](const auto &tile) {
        const QSizeF m = minOf(mins, tile.first);
        return (m.width() <= 0 || tile.second.width() >= m.width()) && (m.height() <= 0 || tile.second.height() >= m.height());
    });
}

static Rects computeOnce(const QString &layout, const QRectF &area, const QStringList &ids, const Params &params,
                         const QHash<QString, double> &shares, bool *halfDropped = nullptr)
{
    Rects out;
    const int n = ids.size();
    if (n == 0) {
        return out;
    }
    bool half = params.half && ids.contains(params.half->id);
    const bool smart = params.smartGaps && n == 1 && !half;
    const double inner = smart ? 0 : params.gapInner;
    const double outer = smart ? 0 : params.gapOuter;
    const QHash<QString, QSizeF> mins = paddedMinimums(params.minSizes, inner);
    const QSet<QString> active(ids.cbegin(), ids.cend());

    // A screen's only window takes the part its lone size asks for; the outer gap goes around it.
    // When its minimum does not fit that part, it takes the whole area instead of floating.
    if (n == 1 && !half && (params.lone == "half-height" || params.lone == "half-width")) {
        const QRectF part = round(inset(halves(area, params.lone == "half-height" ? Dir::Up : Dir::Left).first, outer));
        out.append({ids.first(), allFit({{ids.first(), part}}, params.minSizes) ? part : round(inset(area, outer))});
        return out;
    }

    if (layout == "monocle" && !half) {
        for (const QString &id : ids) {
            out.append({id, round(inset(area, outer))});
        }
        return out;
    }

    // Shrinking the area by (outer - inner/2) and every tile by inner/2 gives exactly
    // `outer` at the edges and `inner` between tiles.
    QRectF region = inset(area, outer - inner / 2);
    QStringList others = ids;
    QHash<QString, QRectF> raw;
    if (half) {
        auto [first, rest] = halves(region, params.half->side);
        others.removeAll(params.half->id);
        // The half's edge moves for its minimum; the other side floats its latest windows if needed.
        const bool horizontal = params.half->side == Dir::Left || params.half->side == Dir::Right;
        const QSizeF m = minOf(mins, params.half->id);
        const double need = std::ceil(horizontal ? m.width() : m.height());
        const double total = horizontal ? region.width() : region.height();
        const double have = horizontal ? first.width() : first.height();
        if (need > total) { // not even alone: release the pin and let the caller tile normally
            half = false;
            if (halfDropped) {
                *halfDropped = true;
            }
        } else {
            if (need > have) {
                const auto [grown, shrunk] = halves(region, params.half->side, need);
                first = grown;
                rest = shrunk;
            }
            raw[params.half->id] = first;
            region = rest;
        }
    }
    const QHash<QString, QRectF> laid = layoutOthers(layout, region, others, params, mins, active, shares);
    for (auto it = laid.cbegin(); it != laid.cend(); ++it) {
        raw.insert(it.key(), it.value());
    }
    for (const QString &id : ids) {
        if (const auto it = raw.constFind(id); it != raw.constEnd()) {
            out.append({id, round(inset(*it, inner / 2))});
        }
    }
    return out;
}

static Tree clone(const Node *node)
{
    if (!node) {
        return nullptr;
    }
    Tree out = split(clone(node->a.get()), clone(node->b.get()), node->axis, node->toggled);
    out->id = node->id;
    out->ratio = node->ratio;
    return out;
}

// The splits that divide space between active windows, level by level: the outer ones first.
static QList<Node *> splitsInUse(Node *root, const QSet<QString> &active)
{
    QList<Node *> level{root}, used;
    while (!level.isEmpty()) {
        QList<Node *> next;
        for (Node *node : std::as_const(level)) {
            if (!node || node->isLeaf()) {
                continue;
            }
            if (hasActive(node->a.get(), active) && hasActive(node->b.get(), active)) {
                used << node;
            }
            next << node->a.get() << node->b.get();
        }
        level = next;
    }
    return used;
}

// A dwindle tree in which every active window gets its minimum, or null when none was found.
// One of `movable` goes to another tile, the largest first; otherwise as few splits as possible
// turn, the inner ones first; otherwise one of `movable` splits another tile across its shorter
// side. A split that the user chose is changed only when none of that helps, and then the other
// windows move.
static Tree roomFor(const QStringList &movable, const QRectF &area, const QStringList &active, Params params)
{
    Node *tree = params.tree;
    const auto lay = [&](Node *t, const QStringList &ids) {
        params.tree = t;
        return computeOnce("dwindle", area, ids, params, {});
    };

    const auto moved = [&](const QString &id, bool across) -> Tree {
        const Tree without = treeRemove(clone(tree), id);
        QStringList others = active;
        others.removeAll(id);
        Rects tiles = lay(without.get(), others);
        std::stable_sort(tiles.begin(), tiles.end(), [](const auto &x, const auto &y) {
            return x.second.width() * x.second.height() > y.second.width() * y.second.height();
        });
        QStringList targets = leaves(without.get());
        const Parent own = treeParent(tree, id);
        if (const Node *other = !own.node ? nullptr : own.side == 'a' ? own.node->b.get() : own.node->a.get(); other && other->isLeaf()) {
            targets.removeAll(other->id); // the tile it shares now: that split turns instead, and keeps its order and ratio
        }
        for (const auto &[target, rect] : std::as_const(tiles)) {
            if (!targets.contains(target)) { // the pinned half is not in the tree
                continue;
            }
            Tree out = treeInsert(clone(without.get()), id, target);
            if (across) {
                lay(out.get(), active); // gives the new split its usual axis
                turn(treeParent(out.get(), id).node);
            }
            if (allFit(lay(out.get(), active), params.minSizes)) {
                return out;
            }
        }
        return nullptr;
    };

    const auto turned = [&](bool chosenToo) -> Tree {
        // shortcut: only the 6 innermost splits are turned (64 layouts), search smarter if a screen ever holds more windows
        const auto inner = [&](Node *root) {
            const QList<Node *> all = splitsInUse(root, QSet<QString>(active.cbegin(), active.cend()));
            return all.last(std::min<qsizetype>(all.size(), 6));
        };
        const QList<Node *> splits = inner(tree);
        uint chosen = 0; // the splits that the user chose
        QList<uint> choices;
        for (int i = 0; i < splits.size(); i++) {
            chosen |= uint(splits[i]->toggled) << i;
        }
        for (uint choice = 1; choice < 1u << splits.size(); choice++) {
            if (bool(choice & chosen) == chosenToo) {
                choices << choice;
            }
        }
        std::sort(choices.begin(), choices.end(), [chosen](uint x, uint y) {
            return std::tuple(std::popcount(x & chosen), std::popcount(x), y) < std::tuple(std::popcount(y & chosen), std::popcount(y), x);
        });
        for (const uint choice : std::as_const(choices)) {
            Tree out = clone(tree);
            const QList<Node *> own = inner(out.get());
            for (int i = 0; i < own.size(); i++) {
                if (choice >> i & 1) {
                    turn(own[i]);
                    own[i]->toggled = false; // its axis is no longer the user's choice
                }
            }
            if (allFit(lay(out.get(), active), params.minSizes)) {
                return out;
            }
        }
        return nullptr;
    };

    QStringList free, held; // held: in a split that the user chose, which moving the window away would undo
    for (const QString &id : movable) {
        const Node *split = treeParent(tree, id).node;
        (split && split->toggled ? held : free) << id;
    }
    const auto movedAny = [&](const QStringList &ids, bool across) -> Tree {
        for (const QString &id : ids) {
            if (Tree out = moved(id, across)) {
                return out;
            }
        }
        return nullptr;
    };
    Tree out = movedAny(free, false);
    out = out ? std::move(out) : turned(false);
    out = out ? std::move(out) : movedAny(free, true);
    out = out ? std::move(out) : turned(true);
    out = out ? std::move(out) : movedAny(held, false);
    out = out ? std::move(out) : movedAny(held, true);
    if (out || active.size() > 10) { // shortcut: with more windows, trying them all would hold up KWin
        return out;
    }
    QStringList others(active.crbegin(), active.crend());
    others.removeIf([&](const QString &id) { return movable.contains(id) || (params.half && params.half->id == id); });
    out = movedAny(others, false);
    return out ? std::move(out) : movedAny(others, true);
}

Rects compute(const QString &layout, const QRectF &area, const QStringList &ids, const Params &params, Rects *tooSmall,
              bool *halfDropped, bool *rearranged)
{
    if (rearranged) {
        *rearranged = false;
    }
    if (tooSmall) {
        tooSmall->clear();
    }
    if (halfDropped) {
        *halfDropped = false;
    }
    QStringList active = ids;
    const QHash<QString, double> shares = rowShares(ids, params.rows);
    Rects out;
    while (!active.isEmpty()) {
        bool dropped = false;
        out = computeOnce(layout, area, active, params, shares, &dropped);
        if (dropped) { // the caller releases the half pin and lays out again
            if (halfDropped) {
                *halfDropped = true;
            }
            return out;
        }
        // Monocle stacks every window on one area by design: its overlap is the layout. With a
        // pinned half the stack and the half sit side by side, so their minimums still count.
        if (layout == "monocle" && !params.half) {
            break;
        }
        if (allFit(out, params.minSizes)) {
            break;
        }
        // The last window in the order gives way, whether or not it is the one that is too small;
        // in dwindle only when rearranging makes no room.
        // A pinned half never floats: the latest other window gives way instead.
        int drop = active.size() - 1;
        if (params.half && active.at(drop) == params.half->id) {
            --drop;
        }
        if (drop < 0) { // only the half is left and it does not fit: let the caller release it
            if (halfDropped) {
                *halfDropped = true;
            }
            return out;
        }
        const QString id = active.at(drop);
        if (layout == "dwindle" && params.tree) {
            QStringList movable{id};
            if (params.newest != id && active.contains(params.newest) && !(params.half && params.half->id == params.newest)) {
                movable.prepend(params.newest);
            }
            if (Tree better = roomFor(movable, area, active, params)) {
                *params.tree = std::move(*better); // in place: the caller owns the root
                if (rearranged) {
                    *rearranged = true;
                }
                out = computeOnce(layout, area, active, params, shares);
                break;
            }
        }
        if (tooSmall) {
            tooSmall->append({id, rectOf(out, id).value_or(QRectF())});
        }
        active.removeAt(drop);
    }
    if (active.isEmpty()) {
        out.clear(); // every window was floated
    }
    return out;
}

QSizeF frameMinSize(const QSizeF &min, const QSizeF &frame, const QSizeF &client, bool decorated)
{
    if (!decorated) { // borderless once tiled: frame and client end up the same size
        return min;
    }
    const QSizeF margins(std::max(0.0, frame.width() - client.width()), std::max(0.0, frame.height() - client.height()));
    return min + margins;
}

// ---- navigation ----

QString neighbor(const Rects &rects, const QString &fromId, Dir dir)
{
    const auto from = rectOf(rects, fromId);
    if (!from) {
        return {};
    }
    const QRectF f = *from;
    const QPointF fc = f.center();
    const bool horizontal = dir == Dir::Left || dir == Dir::Right;
    QString best;
    double bestScore = INFINITY;
    for (const auto &[id, r] : rects) {
        if (id == fromId) {
            continue;
        }
        const QPointF c = r.center();
        const double dist = dir == Dir::Right ? r.x() - f.right()
            : dir == Dir::Left                ? f.x() - r.right()
            : dir == Dir::Down                ? r.y() - f.bottom()
                                              : f.y() - r.bottom();
        // allow tiles that touch or sit across a gap; reject ones behind us
        const bool ahead = dir == Dir::Right ? c.x() > fc.x() : dir == Dir::Left ? c.x() < fc.x() : dir == Dir::Down ? c.y() > fc.y() : c.y() < fc.y();
        if (!ahead || dist < -1) {
            continue;
        }
        const double overlap = horizontal ? std::min(f.bottom(), r.bottom()) - std::max(f.y(), r.y())
                                          : std::min(f.right(), r.right()) - std::max(f.x(), r.x());
        const double perp = horizontal ? std::abs(c.y() - fc.y()) : std::abs(c.x() - fc.x());
        const double score = (overlap > 0 ? 0 : 1e6) + std::max(dist, 0.0) * 1000 + perp;
        if (score < bestScore) {
            bestScore = score;
            best = id;
        }
    }
    return best;
}

QString cycle(const QStringList &ids, const QString &fromId, Dir dir)
{
    const int i = ids.indexOf(fromId);
    if (i < 0 || ids.size() < 2) {
        return {};
    }
    const int step = dir == Dir::Right || dir == Dir::Down ? 1 : -1;
    return ids[(i + step + ids.size()) % ids.size()];
}

// ---- resizing ----

double masterRatioFromFrame(const QRectF &area, const QRectF &frame, bool isMaster)
{
    if (isPortrait(area)) {
        return clampRatio(((isMaster ? frame.bottom() : frame.y()) - area.y()) / area.height());
    }
    return clampRatio(((isMaster ? frame.right() : frame.x()) - area.x()) / area.width());
}

std::optional<double> splitRatioFromFrame(Node *tree, const QString &id, const QRectF &frame)
{
    const Parent p = treeParent(tree, id);
    if (!p.node || p.node->region.isNull()) {
        return std::nullopt;
    }
    const QRectF reg = p.node->region;
    if (p.node->axis == 'h') {
        return clampRatio(((p.side == 'a' ? frame.right() : frame.x()) - reg.x()) / reg.width());
    }
    return clampRatio(((p.side == 'a' ? frame.bottom() : frame.y()) - reg.y()) / reg.height());
}

bool treeGrow(Node *tree, const QString &id, double delta)
{
    const Parent p = treeParent(tree, id);
    if (!p.node) {
        return false;
    }
    const double before = p.node->ratio;
    p.node->ratio = clampRatio(jsRound((p.node->ratio + (p.side == 'a' ? delta : -delta)) * 100) / 100);
    return p.node->ratio != before;
}

QRectF centerOver(const QRectF &dialog, const QRectF &caller, const QRectF &area)
{
    // max last: a dialog larger than the area keeps its top-left corner visible
    const double x = std::max(area.x(), std::min(std::floor(caller.center().x() - dialog.width() / 2), area.right() - dialog.width()));
    const double y = std::max(area.y(), std::min(std::floor(caller.center().y() - dialog.height() / 2), area.bottom() - dialog.height()));
    return QRectF(x, y, dialog.width(), dialog.height());
}

QRectF centerIn(const QSizeF &size, const QRectF &area)
{
    const QSizeF fit(std::min(size.width(), area.width()), std::min(size.height(), area.height()));
    return centerOver(QRectF(QPointF(), fit), area, area);
}

}
