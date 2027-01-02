#include "ultratilereffect.h"

#include "core/filter.h"
#include "settings.h"

#include <config-kwin.h>
#if KWIN_BUILD_ACTIVITIES
#include <activities.h>
#endif
#include <core/output.h>
#include <effect/effecthandler.h>
#include <main.h>
#include <virtualdesktops.h>
#include <wayland/display.h>
#include <wayland/xdgshell.h>
#include <wayland-server-core.h>
#include <wayland_server.h>
#include <window.h>
#include <workspace.h>

#include <KConfigGroup>
#include <KConfigWatcher>
#include <KGlobalAccel>
#include <KSharedConfig>

#include <QAction>
#include <QCoreApplication>
#include <QLoggingCategory>
#include <QTextStream>

Q_LOGGING_CATEGORY(UT, "ultratiler", QtInfoMsg)

using State::Mode;

// ---- helpers ----

static QString wid(const KWin::Window *w)
{
    return w->internalId().toString(QUuid::WithoutBraces);
}

static QString currentActivity()
{
#if KWIN_BUILD_ACTIVITIES
    if (const KWin::Activities *a = KWin::workspace()->activities()) {
        return a->current();
    }
#endif
    return {};
}

static QString activityOf(const KWin::Window *w)
{
    const QString current = currentActivity();
    const QStringList all = w->activities();
    return all.isEmpty() || all.contains(current) ? current : all.first();
}

static KWin::VirtualDesktop *currentDesktop()
{
    return KWin::VirtualDesktopManager::self()->currentDesktop();
}

static KWin::VirtualDesktop *desktopOf(const KWin::Window *w)
{
    const QList<KWin::VirtualDesktop *> all = w->desktops();
    return all.isEmpty() || all.contains(currentDesktop()) ? currentDesktop() : all.first();
}

static Filter::WindowProps props(const KWin::Window *w)
{
    Filter::WindowProps p;
    p.specialWindow = w->isSpecialWindow();
    p.popupWindow = w->isPopupWindow();
    p.normalWindow = w->isNormalWindow();
    p.dialog = w->isDialog();
    p.utility = w->isUtility();
    p.splash = w->isSplash();
    p.transient = w->isTransient();
    p.modal = w->isModal();
    p.resizeable = w->isResizable();
    p.fullScreen = w->isFullScreen();
    p.internal = w->isInternal();
    p.resourceClass = w->resourceClass();
    p.caption = w->caption();
    p.minSize = w->minSize();
    p.maxSize = w->maxSize();
    return p;
}

// KWin's minSize() is a client size; the layout compares it against frame rects, so add the
// decoration margins unless the effect will make the window borderless.
static QSizeF layoutMinSize(const KWin::Window *w, bool borderless)
{
    return Layout::frameMinSize(w->minSize(), w->frameGeometry().size(), w->clientGeometry().size(), !borderless);
}

// Every xdg toplevel alive right now: toplevels that predate the effect never emit
// toplevelCreated for it, so they are found through their Wayland resources instead.
static wl_iterator_result collectToplevel(wl_resource *resource, void *data)
{
    if (KWin::XdgToplevelInterface *toplevel = KWin::XdgToplevelInterface::get(resource)) {
        static_cast<QList<KWin::XdgToplevelInterface *> *>(data)->append(toplevel);
    }
    return WL_ITERATOR_CONTINUE;
}

static QList<KWin::XdgToplevelInterface *> xdgToplevels()
{
    QList<KWin::XdgToplevelInterface *> out;
    KWin::Display *display = KWin::waylandServer() ? KWin::waylandServer()->display() : nullptr;
    if (!display) {
        return out;
    }
    wl_list *clients = wl_display_get_client_list(*display);
    for (wl_list *link = clients->next; link != clients; link = link->next) {
        wl_client_for_each_resource(wl_client_from_link(link), collectToplevel, &out);
    }
    return out;
}

QRectF UltraTilerEffect::areaOf(const KWin::LogicalOutput *output)
{
    return KWin::workspace()->clientArea(KWin::MaximizeArea, output);
}

// The screen after `from` in KWin's order, wrapping; null when there is no other screen.
static KWin::LogicalOutput *nextOutput(KWin::LogicalOutput *from)
{
    const QList<KWin::LogicalOutput *> all = KWin::workspace()->outputs();
    return all.size() < 2 ? nullptr : all[(all.indexOf(from) + 1) % all.size()];
}

// Nearest output in a direction that overlaps the current one on the other axis.
static KWin::LogicalOutput *outputToward(KWin::LogicalOutput *from, Layout::Dir dir)
{
    using Layout::Dir;
    const QRectF f = KWin::RectF(from->geometry());
    KWin::LogicalOutput *best = nullptr;
    double bestDist = INFINITY;
    for (KWin::LogicalOutput *o : KWin::workspace()->outputs()) {
        if (o == from) {
            continue;
        }
        const QRectF g = KWin::RectF(o->geometry());
        const double dist = dir == Dir::Right ? g.x() - f.right() : dir == Dir::Left ? f.x() - g.right() : dir == Dir::Down ? g.y() - f.bottom() : f.y() - g.bottom();
        const double overlap = dir == Dir::Left || dir == Dir::Right ? std::min(f.bottom(), g.bottom()) - std::max(f.y(), g.y())
                                                                    : std::min(f.right(), g.right()) - std::max(f.x(), g.x());
        if (dist >= -1 && overlap > 0 && dist < bestDist) {
            best = o;
            bestDist = dist;
        }
    }
    return best;
}

static Config::Cfg loadConfig()
{
    const KConfigGroup group = KWin::kwinApp()->config()->group(QLatin1String(Settings::GROUP));
    if (const QStringList bad = Settings::invalid(group); !bad.isEmpty()) {
        qCWarning(UT).noquote() << "ultra-tiler: invalid settings replaced by their defaults:" << bad.join(", ");
    }
    return Settings::load(group);
}

// For log lines: class and title.
static QString describe(const KWin::Window *w)
{
    return QStringLiteral("%1 \"%2\"").arg(w->resourceClass(), w->caption());
}

static QString verbOf(Filter::Kind kind)
{
    switch (kind) {
    case Filter::Kind::Skip: return "skip";
    case Filter::Kind::Ignore: return "ignore";
    case Filter::Kind::Center: return "center";
    case Filter::Kind::Float: return "float";
    case Filter::Kind::Tile: return "tile";
    }
    return {};
}

static QString toward(Layout::Dir dir)
{
    switch (dir) {
    case Layout::Dir::Left: return "to the left";
    case Layout::Dir::Right: return "to the right";
    case Layout::Dir::Up: return "above";
    case Layout::Dir::Down: return "below";
    }
    return {};
}

void UltraTilerEffect::logScreens()
{
    QHash<QString, bool> now;
    for (const KWin::LogicalOutput *o : KWin::workspace()->outputs()) {
        now[o->name()] = Layout::isPortrait(o->geometryF());
    }
    const bool first = m_screens.isEmpty();
    const auto shape = [](bool portrait) { return portrait ? "portrait" : "landscape"; };
    QStringList gone, added;
    for (auto it = m_screens.cbegin(); it != m_screens.cend(); ++it) {
        if (!now.contains(it.key())) {
            gone << it.key();
        }
    }
    for (auto it = now.cbegin(); it != now.cend(); ++it) {
        if (!m_screens.contains(it.key())) {
            added << it.key();
        } else if (m_screens[it.key()] != *it) {
            qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: screen %1 is now %2").arg(it.key(), shape(*it));
        }
    }
    if (!first) {
        // one out and one in with the same shape: the screen dropped out and came back renamed
        if (gone.size() == 1 && added.size() == 1 && m_screens[gone[0]] == now[added[0]]) {
            qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: screen %1 renamed %2 (%3)").arg(gone[0], added[0], shape(now[added[0]]));
        } else {
            for (const QString &n : gone) {
                qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: screen %1 removed (%2)").arg(n, shape(m_screens[n]));
            }
            for (const QString &n : added) {
                qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: screen %1 added (%2)").arg(n, shape(now[n]));
            }
        }
    }
    m_screens = now;
}

KWin::Window *UltraTilerEffect::window(const QString &id) const
{
    return m_wins.value(id);
}

State::Win *UltraTilerEffect::info(const QString &id)
{
    return State::findWin(m_st, id);
}

// Laid out right now: tiled, not detached, and still open.
bool UltraTilerEffect::tiled(const QString &id)
{
    const State::Win *i = info(id);
    return i && i->mode == Mode::Tile && !i->detached && window(id);
}

QString UltraTilerEffect::keyOf(KWin::Window *w) const
{
    return State::key(w->output() ? w->output()->name() : QString(), desktopOf(w)->id(), activityOf(w));
}

void UltraTilerEffect::setBorderless(const QString &id, bool on)
{
    if (!on) {
        restoreDecor(id);
        return;
    }
    KWin::Window *w = window(id);
    if (w && !m_borderless.contains(id) && !w->noBorder()) {
        w->setNoBorder(true);
        m_borderless << id;
        updateVisuals(id);
    }
}

void UltraTilerEffect::restoreDecor(const QString &id)
{
    if (m_borderless.remove(id)) {
        if (KWin::Window *w = window(id)) {
            w->setNoBorder(false);
        }
        updateVisuals(id);
    }
}

void UltraTilerEffect::setAbove(const QString &id, bool on)
{
    KWin::Window *w = window(id);
    if (on && !m_above.contains(id)) {
        if (w && !w->keepAbove()) {
            w->setKeepAbove(true);
            m_above << id;
        }
    } else if (!on && m_above.remove(id)) {
        if (w) {
            w->setKeepAbove(false);
        }
    }
}

// ---- lifecycle ----

bool UltraTilerEffect::supported()
{
    const QString built = QStringLiteral(ULTRATILER_BUILT_FOR_KWIN), running = QCoreApplication::applicationVersion();
    if (built != running) {
        qCWarning(UT).noquote() << QStringLiteral("ultra-tiler: built for KWin %1, running %2, rebuild needed").arg(built, running);
        return false;
    }
    return true;
}

UltraTilerEffect::UltraTilerEffect()
{
    if (Settings::migrateFromScript(*KWin::kwinApp()->config())) {
        qCInfo(UT, "ultra-tiler: settings copied from the ultra-tiler script");
    }
    m_cfg = loadConfig();
    m_retileTimer.setSingleShot(true);
    m_retileTimer.setInterval(30); // coalesces bursts of changes into one re-tile
    connect(&m_retileTimer, &QTimer::timeout, this, &UltraTilerEffect::flush);

    const KWin::Workspace *ws = KWin::workspace();
    connect(ws, &KWin::Workspace::windowAdded, this, &UltraTilerEffect::manage);
    connect(ws, &KWin::Workspace::windowRemoved, this, &UltraTilerEffect::unmanage);
    connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, [this](KWin::EffectWindow *w) {
        m_opacity.remove(w); // the pointer may be reused: never let a new window inherit a factor
    });
    connect(ws, &KWin::Workspace::windowActivated, this, &UltraTilerEffect::activated);
    connect(ws, &KWin::Workspace::currentDesktopChanged, this, &UltraTilerEffect::markAll);
    connect(ws, &KWin::Workspace::currentActivityChanged, this, &UltraTilerEffect::markAll);
    logScreens(); // the screens at start, without logging them as added
    const auto roomAll = [this] { // the screen areas (and the gaps) may have grown
        logScreens();
        for (const auto &[k, c] : m_st.contexts) {
            m_retryNoRoom << k;
        }
        markAll();
        // Screens can vanish and come back renamed: once KWin has moved the windows, file every
        // window under the screen it is on now.
        QTimer::singleShot(0, this, [this] {
            for (const QString &id : m_wins.keys()) {
                rekey(id);
            }
        });
    };
    connect(ws, &KWin::Workspace::outputsChanged, this, roomAll);
    connect(ws, &KWin::Workspace::geometryChanged, this, roomAll);

    // Wayland size limits change on a client commit. The xdg-toplevel object carrying the signals
    // is private to KWin, but the shell announces every new toplevel, before its window is mapped.
    if (KWin::WaylandServer *server = KWin::waylandServer()) {
        if (KWin::XdgShellInterface *shell = server->findChild<KWin::XdgShellInterface *>()) {
            connect(shell, &KWin::XdgShellInterface::toplevelCreated, this, &UltraTilerEffect::watchToplevel);
        } else {
            qCWarning(UT, "ultra-tiler: xdg shell not found, Wayland size limits are not watched");
        }
        const QList<KWin::XdgToplevelInterface *> existing = xdgToplevels(); // already open before us
        for (KWin::XdgToplevelInterface *toplevel : existing) {
            watchToplevel(toplevel);
        }
        qCDebug(UT).noquote() << "ultra-tiler: xdg toplevels watched at start" << existing.size();
    }

    m_colorWatcher = KConfigWatcher::create(KWin::kwinApp()->kdeglobals());
    connect(m_colorWatcher.data(), &KConfigWatcher::configChanged, this, &UltraTilerEffect::updateAccent);
    updateAccent();

    registerActions();
    m_starting = true; // windows already open: placed, but not raised or focused
    const QList<KWin::Window *> open = ws->stackingOrder(); // a copy: managing may restack
    for (KWin::Window *w : open) {
        manage(w);
    }
    m_starting = false;
    markAll();
    qCInfo(UT, "ultra-tiler: started");
}

UltraTilerEffect::~UltraTilerEffect()
{
    // Give back what we changed. Signal connections and shortcuts go with this object.
    m_retileTimer.stop();
    for (const QString &id : m_wins.keys()) {
        restoreDecor(id);
        setAbove(id, false);
        clearVisuals(id);
    }
}

void UltraTilerEffect::reconfigure(ReconfigureFlags)
{
    const Config::Cfg next = loadConfig();
    if (next == m_cfg) {
        return;
    }
    const Config::Cfg old = std::exchange(m_cfg, next);
    qCInfo(UT).noquote() << "ultra-tiler: settings reloaded:" << Config::changedKeys(old, next).join(", ");
    if (old.masterRatio != next.masterRatio || old.masterCount != next.masterCount) {
        State::resetScreens(m_st);
    }
    if (!next.borderless) {
        for (const QString &id : QSet(m_borderless)) {
            restoreDecor(id);
        }
    }
    if (old.opacity != next.opacity || old.opaqueList != next.opaqueList || old.centerList != next.centerList) {
        for (const QString &id : m_wins.keys()) {
            refreshOpaque(id);
        }
        KWin::effects->addRepaintFull(); // every managed window is drawn differently now
    }
    for (const auto &[k, c] : m_st.contexts) {
        m_retryNoRoom << k; // the gaps may have grown the tiles
    }
    markAll();
    updateAllVisuals();
}

// ---- window opacity ----

// What ultra-tiler draws a window at: 1 = as KWin does. Called per window and frame, so it builds
// no strings: the window pointer maps back to our id. A window that left m_idOf is closing: it
// keeps the factor it was last drawn with until windowDeleted.
qreal UltraTilerEffect::paintOpacity(KWin::EffectWindow *w)
{
    if (m_cfg.opacity >= 100 || !w) {
        return 1.0;
    }
    const KWin::Window *win = w->window();
    const auto id = m_idOf.constFind(win);
    if (id == m_idOf.constEnd()) {
        return m_opacity.value(w, 1.0);
    }
    const auto i = m_st.windows.find(*id);
    const bool shown = i != m_st.windows.end() && (i->second.mode == Mode::Tile || i->second.mode == Mode::Float || i->second.mode == Mode::Scratch);
    const qreal opacity = shown && !win->isFullScreen() && !m_opaque.contains(*id) ? m_cfg.opacity / 100.0 : 1.0;
    m_opacity[w] = opacity;
    return opacity;
}

void UltraTilerEffect::refreshOpaque(const QString &id)
{
    const KWin::Window *w = window(id);
    // Opaque list, and pop-ups: dialogs, prompts and centered windows are never see-through.
    const Filter::WindowProps p = w ? props(w) : Filter::WindowProps();
    const bool opaque = w && (Filter::matches(m_cfg.opaqueList, p) || Filter::opensOverCaller(p) || Filter::matches(m_cfg.centerList, p));
    if (opaque == m_opaque.contains(id)) {
        return;
    }
    if (opaque) {
        m_opaque << id;
    } else {
        m_opaque.remove(id);
    }
    KWin::effects->addRepaintFull(); // the window is drawn at another opacity now
}

void UltraTilerEffect::prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *w, KWin::WindowPrePaintData &data)
{
    if (paintOpacity(w) < 1.0) {
        data.setTranslucent(); // let KWin paint what is behind it too
    }
    KWin::effects->prePaintWindow(view, w, data);
}

bool UltraTilerEffect::paintWindow(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *w, int mask,
                                   const KWin::Region &region, KWin::WindowPaintData &data)
{
    if (const qreal opacity = paintOpacity(w); opacity < 1.0) {
        data.multiplyOpacity(opacity); // composes with fades KWin may be running
    }
    return KWin::effects->paintWindow(renderTarget, viewport, w, mask, region, data);
}

// ---- window tracking ----

void UltraTilerEffect::watchToplevel(KWin::XdgToplevelInterface *toplevel)
{
    // The queued call can outlive the toplevel: the client may destroy it in the same flush.
    const QPointer<KWin::XdgToplevelInterface> guard(toplevel);
    const auto limitsChanged = [this, guard] {
        if (!guard) {
            qCDebug(UT).noquote() << "ultra-tiler: xdg toplevel gone before its queued size-limit handler ran";
            return;
        }
        KWin::Window *w = KWin::waylandServer()->findWindow(guard->surface());
        if (!w || w->isDeleted()) {
            return;
        }
        const QString id = wid(w);
        if (!m_wins.contains(id)) { // not ours, or already unmanaged
            return;
        }
        qCDebug(UT).noquote() << "ultra-tiler: xdg size limits changed" << id;
        minSizeChanged(id);
        reclassifyFloat(id); // a fixed-size auto-float may now be resizable
        refreshOpaque(id);   // a fixed-size window counts as a pop-up, so is drawn opaque
    };
    // Queued: KWin's own handler, connected when the window was made, updates minSize()
    // during this signal, and this connection may have been made before it.
    connect(toplevel, &KWin::XdgToplevelInterface::minimumSizeChanged, this, limitsChanged, Qt::QueuedConnection);
    connect(toplevel, &KWin::XdgToplevelInterface::maximumSizeChanged, this, limitsChanged, Qt::QueuedConnection);
}

void UltraTilerEffect::manage(KWin::Window *w)
{
    const QString id = wid(w);
    if (m_wins.contains(id) || w->isDeleted()) {
        return;
    }
    const Filter::Decision d = Filter::decide(props(w), m_cfg);
    const Filter::Kind kind = d.kind;
    if (kind == Filter::Kind::Skip) { // panels, pop-ups, OSDs: too many for the info level
        qCDebug(UT).noquote() << QStringLiteral("ultra-tiler: skip %1: %2").arg(describe(w), d.reason);
        return;
    }
    qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: %1 %2: %3").arg(verbOf(kind), describe(w), d.reason);
    m_wins[id] = w;
    m_idOf[w] = id;
    m_minSizes[id] = layoutMinSize(w, m_cfg.borderless);
    State::Win &i = State::win(m_st, id);
    i.key = keyOf(w);
    if (kind == Filter::Kind::Ignore) {
        i.mode = Mode::Ignore;
        return;
    }
    refreshOpaque(id);

    // minimized / fullscreen / maximized: leave the layout, keep the slot
    connect(w, &KWin::Window::minimizedChanged, this, [this, id] { windowStateChanged(id); });
    connect(w, &KWin::Window::fullScreenChanged, this, [this, id] { windowStateChanged(id); });
    connect(w, &KWin::Window::maximizedChanged, this, [this, id] { windowStateChanged(id); });
    connect(w, &KWin::Window::outputChanged, this, [this, id, w] {
        if (w->isInteractiveMove()) { // a drag is sorted out when it ends
            return;
        }
        if (m_applying) { // moved by our own retile (or KWin during it): file it once that is done
            QTimer::singleShot(0, this, [this, id] { rekey(id); });
            return;
        }
        rekey(id);
    });
    connect(w, &KWin::Window::desktopsChanged, this, [this, id] { desktopsChanged(id); });
    connect(w, &KWin::Window::activitiesChanged, this, [this, id] { rekey(id); });
    connect(w, &KWin::Window::interactiveMoveResizeStarted, this, [this, id, w] {
        m_drag[id] = {w->isInteractiveMove(), w->isInteractiveResize()};
    });
    connect(w, &KWin::Window::interactiveMoveResizeFinished, this, [this, id] { moveResizeFinished(id); });
    connect(w, &KWin::Window::frameGeometryChanged, this, [this, id] {
        updateVisuals(id);
        // X11 has no size-limit signal: a limit change only shows up as a geometry change.
        minSizeChanged(id);
        if (const State::Win *i = info(id); i && i->autoFloat) {
            reclassifyFloat(id);
        }
        refreshOpaque(id); // a size-limit change can make it a pop-up or stop being one
    });
    // An auto-floated window gets another chance once it stops looking like a dialog or fixed size.
    connect(w, &KWin::Window::captionChanged, this, [this, id] { reclassifyFloat(id); refreshOpaque(id); });
    connect(w, &KWin::Window::windowClassChanged, this, [this, id] { reclassifyFloat(id); refreshOpaque(id); });
    connect(w, &KWin::Window::borderRadiusChanged, this, [this, id, w] {
        if (!m_settingRadius) { // KWin changed it (new decoration): remember its value, then put ours back
            m_vis[id].native = w->borderRadius();
            updateVisuals(id);
        }
    });
    m_vis[id].native = w->borderRadius();
    updateVisuals(id);

    if (kind == Filter::Kind::Float || kind == Filter::Kind::Center || w->isOnAllDesktops()) {
        i.mode = Mode::Float;
        i.autoFloat = kind == Filter::Kind::Float;
        if (kind == Filter::Kind::Center) {
            // The focused window's screen; a new window can already have the focus itself.
            // With no active window, fall through to the screen under the pointer.
            KWin::Window *focus = KWin::workspace()->activeWindow();
            if (focus == w) {
                focus = m_prevFocus.data();
            }
            const KWin::LogicalOutput *out = focus && focus->output() ? focus->output() : KWin::workspace()->outputAt(KWin::effects->cursorPos());
            m_applying = true;
            w->moveResize(Layout::centerIn(w->frameGeometry().size(), areaOf(out ? out : KWin::workspace()->activeOutput())));
            m_applying = false;
        } else {
            // A dialog or password prompt opens over its parent, or the window focused before it.
            KWin::Window *caller = nullptr;
            if (kind == Filter::Kind::Float && Filter::opensOverCaller(props(w))) {
                caller = w->transientFor() ? w->transientFor() : m_prevFocus.data();
                // A new prompt here stays in front until it closes, so a re-layout or a click on a
                // tile cannot bury it. Not for windows open before the effect loaded, minimized ones
                // or ones on another desktop: focusing them would switch desktops or unminimize.
                if (!m_starting && !w->isMinimized() && (w->isOnAllDesktops() || w->isOnCurrentDesktop())) {
                    setAbove(id, true);
                    KWin::workspace()->activateWindow(w);
                }
            }
            if (caller && caller != w && caller->output()) {
                const QRectF size(QPointF(), w->frameGeometry().size());
                m_applying = true;
                w->moveResize(Layout::centerOver(size, caller->frameGeometry(), areaOf(caller->output())));
                m_applying = false;
            }
        }
        activated(w->isActive() ? w : nullptr); // it can be activated before it is added
        return;
    }
    State::tile(m_st, id, i.key);
    if (w->isMinimized() || w->isFullScreen() || w->maximizeMode() != KWin::MaximizeRestore) {
        State::detach(m_st, id);
    }
    activated(w->isActive() ? w : nullptr); // a new window can be activated before it is added
    markDirty(i.key);
}

void UltraTilerEffect::unmanage(KWin::Window *w)
{
    if (m_prevFocus == w) {
        m_prevFocus.clear(); // QPointer: not null until the window is deleted, which is not yet
    }
    const QString id = wid(w);
    if (const State::Win *i = info(id)) {
        const QString k = i->key;
        w->disconnect(this);
        clearVisuals(id);
        m_vis.remove(id);
        m_minSizes.remove(id);
        m_borderless.remove(id);
        m_above.remove(id);
        State::forget(m_st, id);
        if (!k.isEmpty()) {
            markRoomMayAppear(k); // the closed window's tile is free
        }
    }
    m_wins.remove(id);
    m_idOf.remove(w);
    m_opaque.remove(id);
    m_drag.remove(id);
}

void UltraTilerEffect::windowStateChanged(const QString &id)
{
    const State::Win *i = info(id);
    KWin::Window *w = window(id);
    updateVisuals(id); // fullscreen and maximized windows are square, floating ones too
    refreshOpaque(id); // a window that opened fullscreen is judged again once it is windowed
    if (!i || !w) {
        return;
    }
    if (i->mode != Mode::Tile) {
        if (i->mode == Mode::Float && w->isFullScreen()) {
            setAbove(id, false); // a fixed-size window that goes fullscreen (a game) is no prompt
        }
        if (i->noRoom) {
            markRoomMayAppear(i->key); // back from minimize/fullscreen/maximize: retile retries it
        }
        return;
    }
    if (w->isMinimized() || w->isFullScreen() || w->maximizeMode() != KWin::MaximizeRestore) {
        if (State::detach(m_st, id)) {
            setAbove(id, false);
            markRoomMayAppear(i->key); // its tile is free now
        }
    } else {
        // Back from maximize/fullscreen/minimize: file it under the screen it is on now first,
        // in case the screen it left is gone (screens that drop out and come back renamed).
        rekey(id);
        if (State::reattach(m_st, id)) {
            markDirty(i->key);
        }
    }
}

void UltraTilerEffect::reclassifyFloat(const QString &id)
{
    const State::Win *i = info(id);
    KWin::Window *w = window(id);
    if (!i || !w || i->mode != Mode::Float || !i->autoFloat || w->isOnAllDesktops()) {
        return;
    }
    if (w->isInteractiveMove() || w->isInteractiveResize()) { // sorted out when the drag ends
        return;
    }
    if (Filter::classify(props(w), m_cfg) != Filter::Kind::Tile) {
        return;
    }
    const QString k = keyOf(w);
    if (State::retileAutoFloat(m_st, id, k)) {
        qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: tile %1: no longer floats by itself").arg(describe(w));
        if (w->isMinimized() || w->isFullScreen() || w->maximizeMode() != KWin::MaximizeRestore) {
            State::detach(m_st, id); // as when it opens in one of those states
        }
        markDirty(k);
    }
}

void UltraTilerEffect::minSizeChanged(const QString &id)
{
    KWin::Window *w = window(id);
    const State::Win *i = info(id);
    if (!w || !i) {
        return;
    }
    const QSizeF m = layoutMinSize(w, m_cfg.borderless);
    if (m_minSizes.value(id) == m) {
        return;
    }
    m_minSizes[id] = m;
    // A tiled window may no longer fit its tile, and a no-room float may now fit.
    if (i->mode == Mode::Tile || i->noRoom) {
        markRoomMayAppear(i->key);
    }
}

void UltraTilerEffect::rekey(const QString &id)
{
    const State::Win *i = info(id);
    KWin::Window *w = window(id);
    if (!i || !w || i->mode == Mode::Ignore) {
        return;
    }
    const QString old = i->key, k = keyOf(w);
    if (State::rekey(m_st, id, k)) {
        if (State::outputOf(old) != State::outputOf(k) && !State::outputOf(k).isEmpty()) {
            qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: filed %1 onto %2").arg(describe(w), State::outputOf(k));
        }
        if (i->mode == Mode::Tile) {
            setAbove(id, false);
        } else if (i->noRoom) {
            State::releaseNoRoom(m_st, id); // moved to another screen: a normal float now
        }
        markRoomMayAppear(old); // a window left the old screen's layout
        markDirty(k);
    }
}

void UltraTilerEffect::desktopsChanged(const QString &id)
{
    const State::Win *i = info(id);
    const KWin::Window *w = window(id);
    if (i && w && i->mode == Mode::Tile && w->isOnAllDesktops()) {
        qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: float %1: on all desktops").arg(describe(w));
        State::setFloat(m_st, id);
        restoreDecor(id);
        markRoomMayAppear(i->key); // it left the layout
        return;
    }
    rekey(id);
}

void UltraTilerEffect::activated(KWin::Window *w)
{
    const State::Win *i = w ? info(wid(w)) : nullptr;
    if (i && i->mode != Mode::Ignore && !Filter::opensOverCaller(props(w))) {
        m_prevFocus = w;
    }
    if (w && w->output() && tiled(wid(w))) {
        m_lastFocus[w->output()->name()] = wid(w);
    }
    // the focus border moves with the focus
    for (const QString previous : {m_borderOwner, m_glowOwner}) {
        if (!previous.isEmpty()) {
            updateVisuals(previous);
        }
    }
    if (w) {
        updateVisuals(wid(w));
    }
}

// ---- interactive move / resize ----

void UltraTilerEffect::moveResizeFinished(const QString &id)
{
    KWin::Window *w = window(id);
    if (!w || !m_drag.contains(id)) {
        return;
    }
    const Drag d = m_drag.take(id);
    if (!tiled(id)) {
        if (State::Win *i = info(id); i && i->noRoom) {
            State::releaseNoRoom(m_st, id); // the user moved or resized it: a normal float now
            rekey(id);                      // on another screen it simply stays where it was dropped
        }
        return;
    }
    if (d.resize) {
        mouseResize(id);
        return;
    }
    const QString k = keyOf(w);
    if (k != info(id)->key) { // dropped on another screen
        rekey(id);
        return;
    }
    const State::Context *c = State::findContext(m_st, k);
    if (!c) {
        return;
    }
    const QPointF cursor = KWin::effects->cursorPos();
    QString target;
    for (const auto &[other, r] : c->rects) {
        if (other != id && r.contains(cursor)) {
            target = other;
        }
    }
    if (!target.isEmpty()) {
        State::swap(m_st, k, id, target);
    }
    markDirty(k); // swap, or snap back
}

void UltraTilerEffect::mouseResize(const QString &id)
{
    const QString k = info(id)->key;
    State::Context *c = State::findContext(m_st, k);
    if (!c || c->area.isNull()) {
        return;
    }
    if (!c->half) { // ratios don't apply while a window holds a half: only snap back
        const QRectF frame = window(id)->frameGeometry();
        if (c->layout == "master-stack") {
            State::Screen &sp = State::screen(m_st, State::outputOf(k), m_cfg);
            if (c->order.size() > sp.masterCount) {
                sp.masterRatio = Layout::masterRatioFromFrame(c->area, frame, c->order.indexOf(id) < sp.masterCount);
            }
        } else if (c->layout == "dwindle") {
            if (const auto r = Layout::splitRatioFromFrame(c->tree.get(), id, frame)) {
                Layout::treeParent(c->tree.get(), id).node->ratio = *r;
            }
        }
    }
    markDirty(k);
}

// ---- re-tiling ----

void UltraTilerEffect::markDirty(const QString &k)
{
    m_dirty << k;
    m_retileTimer.start();
}

void UltraTilerEffect::markRoomMayAppear(const QString &k)
{
    m_retryNoRoom << k;
    markDirty(k);
}

void UltraTilerEffect::markAll()
{
    for (const auto &[k, c] : m_st.contexts) {
        markDirty(k);
    }
}

void UltraTilerEffect::flush()
{
    for (const QString &k : std::exchange(m_dirty, {})) {
        retile(k);
    }
}

void UltraTilerEffect::retile(const QString &k)
{
    State::Context *c = State::findContext(m_st, k);
    if (!c) {
        return;
    }
    const QString outputName = State::outputOf(k);
    const KWin::LogicalOutput *output = KWin::workspace()->findOutput(outputName);
    if (!output || !KWin::VirtualDesktopManager::self()->desktopForId(k.section('|', 1, 1))) {
        return;
    }
    const QRectF a = areaOf(output);
    const bool portrait = Layout::isPortrait(a);
    const bool turned = c->portrait && *c->portrait != portrait;
    if (turned) {
        Layout::treeResetAxes(c->tree.get());
    }
    c->portrait = portrait;
    c->area = a;
    c->layout = Config::layoutFor(m_cfg, outputName, portrait);
    if (QString &shown = m_layoutShown[outputName]; shown != c->layout) { // once per screen, not per desktop
        if (!shown.isEmpty()) {
            const char *cause = turned ? "rotation" : m_cfg.overrides.contains(outputName) ? "override" : "settings";
            qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: layout %1 %2 -> %3 (%4)").arg(outputName, shown, c->layout, QLatin1String(cause));
        }
        shown = c->layout;
    }
    // Windows floated for lack of room get another chance only when room may have appeared here.
    QStringList retry;
    if (m_retryNoRoom.contains(k)) {
        bool skipped = false;
        for (const auto &[id, i] : m_st.windows) {
            const KWin::Window *w = i.noRoom && i.key == k ? window(id) : nullptr;
            if (!w) {
                continue;
            }
            if (w->isMinimized() || w->isFullScreen() || w->maximizeMode() != KWin::MaximizeRestore || w->isInteractiveMove() || w->isInteractiveResize()) {
                skipped = true; // try again when its state ends
                continue;
            }
            if (State::retileNoRoom(m_st, id, k)) {
                retry << id;
            }
        }
        if (!skipped) {
            m_retryNoRoom.remove(k);
        }
    }
    const QSet<QString> retried(retry.cbegin(), retry.cend());
    const State::Screen &sp = State::screen(m_st, outputName, m_cfg);
    QStringList ids;
    QHash<QString, QSizeF> minSizes;
    for (const QString &id : c->order) {
        if (KWin::Window *w = window(id)) {
            ids << id;
            minSizes[id] = layoutMinSize(w, m_cfg.borderless);
        }
    }
    const auto layoutParams = [&] {
        return Layout::Params{.masterRatio = sp.masterRatio, .masterCount = sp.masterCount, .gapInner = m_cfg.gapInner, .gapOuter = m_cfg.gapOuter,
                              .smartGaps = m_cfg.smartGaps, .tree = c->tree.get(), .newest = c->last, .half = c->half,
                              .lone = Config::loneFor(m_cfg, outputName, portrait), .rows = c->rows,
                              .minSizes = State::layoutMinSizes(m_st, minSizes)};
    };
    Layout::Rects tooSmall;
    bool halfDropped = false, rearranged = false;
    c->rects = Layout::compute(c->layout, a, ids, layoutParams(), &tooSmall, &halfDropped, &rearranged);
    if (halfDropped && c->half) { // not both sides: release the pin and tile normally
        State::clearHalf(m_st, k);
        tooSmall.clear();
        c->rects = Layout::compute(c->layout, a, ids, layoutParams(), &tooSmall, nullptr, &rearranged);
    }
    if (rearranged) {
        qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: rearrange %1: as it was split, a window had less than its minimum size").arg(outputName);
    }

    bool roomAppeared = rearranged && !tooSmall.isEmpty(); // the tiles are others now: the windows without room may fit
    m_applying = true;
    for (const auto &[id, rect] : tooSmall) {
        // No room for its minimum: float it centered over the tile it was denied, once.
        State::setFloatNoRoom(m_st, id);
        restoreDecor(id);
        setAbove(id, true);
        if (retried.contains(id) || rect.isNull()) {
            continue; // already placed there: a retry that still does not fit does not move it
        }
        if (KWin::Window *w = window(id)) {
            qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: float %1: no room on %2 (a window would be below its minimum size)").arg(describe(w), outputName);
            w->moveResize(Layout::centerOver(QRectF(QPointF(), w->frameGeometry().size()), rect, a));
        }
        roomAppeared = true; // the new float frees room for the other no-room windows
    }
    if (roomAppeared) {
        markRoomMayAppear(k);
    }
    for (const auto &[id, rect] : c->rects) {
        QRectF r = rect;
        setBorderless(id, m_cfg.borderless);
        if (info(id)->tiledMax) {
            const int g = m_cfg.smartGaps && ids.size() == 1 ? 0 : m_cfg.gapOuter;
            r = a.adjusted(g, g, -g, -g);
            setAbove(id, true);
        } else {
            setAbove(id, false); // a no-room float retried into the layout gives its keep-above back
        }
        window(id)->moveResize(r);
        updateVisuals(id);
    }
    KWin::Window *active = KWin::workspace()->activeWindow();
    if (c->layout == "monocle" && active && ids.contains(wid(active))) {
        KWin::workspace()->raiseWindow(active);
    }
    m_applying = false;
}

// ---- actions ----

void UltraTilerEffect::addAction(const QString &name, const QString &text, const QString &keys, std::function<void()> run)
{
    auto *action = new QAction(this);
    action->setObjectName(name); // kglobalaccel stores the binding under this name
    action->setText(text);
    const QList<QKeySequence> shortcut = keys.isEmpty() ? QList<QKeySequence>() : QList<QKeySequence>{QKeySequence(keys)};
    KGlobalAccel::self()->setDefaultShortcut(action, shortcut);
    KGlobalAccel::self()->setShortcut(action, shortcut); // a binding the user already set wins
    connect(action, &QAction::triggered, this, [this, name, run = std::move(run)] {
        const KWin::Window *before = KWin::workspace()->activeWindow();
        const QString on = before ? describe(before) : QStringLiteral("no window");
        m_nothing.clear();
        run();
        if (m_nothing.isEmpty()) {
            qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: %1 on %2").arg(name, on);
        } else {
            qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: %1 did nothing: %2").arg(name, m_nothing);
        }
    });
}

void UltraTilerEffect::registerActions()
{
    // Same names, texts and default keys as the script.
    const struct {
        const char *name;
        const char *halfLabel;
        Dir dir;
    } dirs[] = {{"Left", "Left", Dir::Left}, {"Right", "Right", Dir::Right}, {"Up", "Top", Dir::Up}, {"Down", "Bottom", Dir::Down}};
    for (const auto &d : dirs) {
        const QString n = d.name;
        const Dir dir = d.dir;
        addAction("UltraTilerFocus" + n, "Ultra-tiler: Focus " + n, {}, [this, dir] { focusOrSwap(dir, false); });
        addAction("UltraTilerMove" + n, "Ultra-tiler: Move " + n, "Meta+" + n, [this, dir] { move(dir); });
        addAction("UltraTilerSwap" + n, "Ultra-tiler: Swap " + n, "Meta+Shift+" + n, [this, dir] { focusOrSwap(dir, true); });
        addAction("UltraTilerHalf" + n, QStringLiteral("Ultra-tiler: Half Tile ") + d.halfLabel, "Meta+Ctrl+" + n, [this, dir] { half(dir); });
    }
    addAction("UltraTilerGrow", "Ultra-tiler: Grow Window", "Meta+Shift++", [this] { grow(0.05); });
    addAction("UltraTilerShrink", "Ultra-tiler: Shrink Window", "Meta+Shift+-", [this] { grow(-0.05); });
    addAction("UltraTilerMasterInc", "Ultra-tiler: Increase Master Count", "Meta+I", [this] { masterCount(1); });
    addAction("UltraTilerMasterDec", "Ultra-tiler: Decrease Master Count", "Meta+D", [this] { masterCount(-1); });
    addAction("UltraTilerToggleSplit", "Ultra-tiler: Toggle Split", "Meta+J", [this] { toggleSplit(); });
    addAction("UltraTilerToggleFloat", "Ultra-tiler: Toggle Float", "Meta+T", [this] { toggleFloat(); });
    addAction("UltraTilerTiledMaximize", "Ultra-tiler: Tiled Maximize", "Meta+Ctrl+F", [this] { tiledMaximize(); });
    addAction("UltraTilerFocusNextScreen", "Ultra-tiler: Focus Next Screen", "Ctrl+Alt+Tab", [this] { focusNextScreen(); });
    addAction("UltraTilerMoveNextScreen", "Ultra-tiler: Move Window to Next Screen", "Ctrl+Alt+Shift+Tab", [this] { moveNextScreen(); });
    addAction("UltraTilerScratchToggle", "Ultra-tiler: Toggle Scratchpad", "Meta+S", [this] { scratchToggle(); });
    addAction("UltraTilerScratchSend", "Ultra-tiler: Send to Scratchpad", "Meta+Alt+S", [this] { scratchSend(); });
    const char shifted[] = "!@#$%^&*("; // Meta+Shift+number, written the way KWin stores it (US layout shifted symbols)
    for (int n = 1; n <= 9; n++) {
        addAction(QStringLiteral("UltraTilerDesktop%1").arg(n), QStringLiteral("Ultra-tiler: Switch to Desktop %1").arg(n), QStringLiteral("Meta+%1").arg(n),
                  [this, n] { switchDesktop(n); });
        addAction(QStringLiteral("UltraTilerWindowToDesktop%1").arg(n), QStringLiteral("Ultra-tiler: Window to Desktop %1").arg(n),
                  QStringLiteral("Meta+") + shifted[n - 1], [this, n] { windowToDesktop(n); });
    }
}

// The active window when ultra-tiler manages it (not ignored); with tiledOnly, only while it is laid out.
KWin::Window *UltraTilerEffect::activeManaged(bool tiledOnly)
{
    KWin::Window *w = KWin::workspace()->activeWindow();
    if (!w) {
        m_nothing = "no active window";
        return nullptr;
    }
    const State::Win *i = info(wid(w));
    if (!i || i->mode == Mode::Ignore) {
        m_nothing = "window not managed";
        return nullptr;
    }
    if (tiledOnly && !tiled(wid(w))) {
        m_nothing = "window not tiled";
        return nullptr;
    }
    return w;
}

void UltraTilerEffect::half(Dir side)
{
    if (const KWin::Window *w = activeManaged(true)) {
        const QString k = info(wid(w))->key;
        if (State::setHalf(m_st, k, wid(w), side)) {
            markDirty(k);
        } else {
            m_nothing = "no half tile here";
        }
    }
}

void UltraTilerEffect::move(Dir dir)
{
    KWin::Window *w = activeManaged(true);
    if (!w) {
        return;
    }
    const QString id = wid(w), k = info(id)->key;
    const State::Context &c = State::context(m_st, k);
    const QString to = c.layout == "monocle" ? QString() : Layout::neighbor(c.rects, id, dir);
    if (!to.isEmpty()) {
        State::move(m_st, k, id, to, dir);
        markDirty(k);
    } else if (KWin::LogicalOutput *out = outputToward(w->output(), dir)) { // at the edge: next screen that way
        w->sendToOutput(out);
        rekey(id);
    } else {
        m_nothing = "no neighbour " + toward(dir);
    }
}

void UltraTilerEffect::focusOrSwap(Dir dir, bool swap)
{
    const KWin::Window *w = activeManaged(true);
    if (!w) {
        return;
    }
    const QString id = wid(w), k = info(id)->key;
    const State::Context &c = State::context(m_st, k);
    const bool monocle = c.layout == "monocle";
    const QString target = monocle ? Layout::cycle(c.order, id, dir) : Layout::neighbor(c.rects, id, dir);
    if (target.isEmpty()) {
        m_nothing = "no neighbour " + toward(dir);
        return;
    }
    if (swap) {
        State::swap(m_st, k, id, target);
        markDirty(k);
    } else if (KWin::Window *t = window(target)) {
        KWin::workspace()->activateWindow(t);
        if (monocle) {
            KWin::workspace()->raiseWindow(t);
        }
    } else {
        m_nothing = "the window " + toward(dir) + " is gone";
    }
}

void UltraTilerEffect::grow(double delta)
{
    const KWin::Window *w = activeManaged(true);
    if (!w) {
        return;
    }
    const QString id = wid(w), k = info(id)->key;
    const State::Context &c = State::context(m_st, k);
    State::Screen &sp = State::screen(m_st, State::outputOf(k), m_cfg);
    if (c.layout == "master-stack" && c.order.size() > sp.masterCount) {
        const bool isMaster = c.order.indexOf(id) < sp.masterCount;
        const double before = sp.masterRatio;
        sp.masterRatio = Layout::clampRatio(std::round((sp.masterRatio + (isMaster ? delta : -delta)) * 100) / 100);
        if (sp.masterRatio == before) {
            m_nothing = "a limit reached: master ratio";
        }
    } else if (c.layout == "dwindle") {
        if (!Layout::treeGrow(c.tree.get(), id, delta)) {
            m_nothing = Layout::treeParent(c.tree.get(), id).node ? "a limit reached: split ratio" : "the window has no split to grow (it is alone)";
        }
    } else if (c.layout == "rows" && !c.half) {
        if (!State::rowsGrow(m_st, k, id, delta)) {
            m_nothing = "only one row, or a row at its smallest";
        }
    } else {
        m_nothing = c.layout == "master-stack" ? "every window is a master" : "this layout has no sizes to change";
    }
    markDirty(k);
}

void UltraTilerEffect::masterCount(int delta)
{
    if (const KWin::Window *w = activeManaged(true)) {
        const QString k = info(wid(w))->key;
        if (State::context(m_st, k).layout != "master-stack") {
            m_nothing = "only master-stack has masters";
            return;
        }
        State::Screen &sp = State::screen(m_st, State::outputOf(k), m_cfg);
        if (sp.masterCount + delta < 1) {
            m_nothing = "a limit reached: one master";
            return;
        }
        if (delta > 0 && sp.masterCount >= State::context(m_st, k).order.size()) {
            m_nothing = "a limit reached: every window is a master";
            return;
        }
        sp.masterCount += delta;
        markDirty(k);
    }
}

void UltraTilerEffect::toggleSplit()
{
    if (const KWin::Window *w = activeManaged(true)) {
        const QString k = info(wid(w))->key;
        const State::Context &c = State::context(m_st, k);
        if (c.layout == "dwindle" && Layout::treeToggle(c.tree.get(), wid(w))) {
            markDirty(k);
        } else {
            m_nothing = c.layout == "dwindle" ? "no split to toggle here" : "only dwindle splits can be toggled";
        }
    }
}

void UltraTilerEffect::tiledMaximize()
{
    if (const KWin::Window *w = activeManaged(true)) {
        State::Win *i = info(wid(w));
        i->tiledMax = !i->tiledMax;
        if (!i->tiledMax) {
            setAbove(wid(w), false);
        }
        markDirty(i->key);
    }
}

void UltraTilerEffect::toggleFloat()
{
    KWin::Window *w = activeManaged(false);
    if (!w || !w->output()) {
        if (w) {
            m_nothing = "window is on no screen";
        }
        return;
    }
    const QString id = wid(w);
    State::Win *i = info(id);
    if (i->mode == Mode::Tile && !i->detached) {
        const QString k = i->key;
        qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: float %1: toggled by user").arg(describe(w));
        State::setFloat(m_st, id);
        restoreDecor(id);
        setAbove(id, true);
        if (i->floatGeom) {
            w->moveResize(*i->floatGeom);
        } else { // first time: centered at its current size
            const QRectF a = areaOf(w->output()), f = w->frameGeometry();
            w->moveResize(QRectF(a.x() + (a.width() - f.width()) / 2, a.y() + (a.height() - f.height()) / 2, f.width(), f.height()));
        }
        markRoomMayAppear(k); // it left the layout
    } else if (i->mode == Mode::Float) {
        if (i->noRoom) { // toggling float keeps it floating: a normal user float from now on
            qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: float %1: toggled by user, kept floating").arg(describe(w));
            State::releaseNoRoom(m_st, id);
            return;
        }
        qCInfo(UT).noquote() << QStringLiteral("ultra-tiler: tile %1: toggled by user").arg(describe(w));
        i->floatGeom = w->frameGeometry();
        setAbove(id, false);
        State::tile(m_st, id, keyOf(w));
        markDirty(i->key);
    } else if (i->detached) {
        m_nothing = "window is maximized, fullscreen or minimized";
    } else if (i->mode == Mode::Scratch) {
        m_nothing = "window is in the scratchpad (send it out with Meta+Alt+S)";
    }
}

// Switch to desktop n (1-based), creating any missing desktops up to it.
void UltraTilerEffect::switchDesktop(int n)
{
    KWin::VirtualDesktopManager *vdm = KWin::VirtualDesktopManager::self();
    if (int(vdm->count()) < n) {
        vdm->setCount(n);
    }
    vdm->setCurrent(vdm->desktops().value(n - 1));
}

// Send the active window to desktop n (created if missing) and follow it there.
void UltraTilerEffect::windowToDesktop(int n)
{
    if (KWin::Window *w = activeManaged(false)) {
        switchDesktop(n);
        w->setDesktops({KWin::VirtualDesktopManager::self()->desktops().value(n - 1)});
        KWin::workspace()->activateWindow(w);
    }
}

void UltraTilerEffect::focusNextScreen()
{
    const KWin::Window *w = KWin::workspace()->activeWindow();
    const KWin::LogicalOutput *next = nextOutput(w ? w->output() : KWin::workspace()->activeOutput());
    if (!next) {
        m_nothing = "no other screen";
        return;
    }
    const QString k = State::key(next->name(), currentDesktop()->id(), currentActivity());
    QString candidate = m_lastFocus.value(next->name());
    if (!tiled(candidate) || info(candidate)->key != k) {
        candidate = State::visible(m_st, k).value(0);
    }
    if (KWin::Window *t = window(candidate)) {
        KWin::workspace()->activateWindow(t);
    } else {
        m_nothing = "no tiled window on the next screen";
    }
}

void UltraTilerEffect::moveNextScreen()
{
    KWin::Window *w = activeManaged(false);
    if (!w) {
        return;
    }
    if (KWin::LogicalOutput *next = nextOutput(w->output())) {
        w->sendToOutput(next);
        rekey(wid(w));
    } else {
        m_nothing = "no other screen";
    }
}

void UltraTilerEffect::scratchSend()
{
    KWin::Window *w = activeManaged(false);
    if (!w) {
        return;
    }
    const QString id = wid(w);
    const State::Win *i = info(id);
    if (i->mode == Mode::Scratch) { // again on a scratchpad window: back into the layout
        State::scratchTake(m_st, id, keyOf(w));
        setAbove(id, false);
        w->setMinimized(false);
        markDirty(i->key);
        return;
    }
    const QString k = i->key;
    State::scratchSend(m_st, id);
    restoreDecor(id);
    setAbove(id, false);
    // shown at the scratchpad's size later, and tiled normally when taken out
    if (w->isFullScreen()) {
        w->setFullScreen(false);
    }
    if (w->maximizeMode() != KWin::MaximizeRestore) {
        w->maximize(KWin::MaximizeRestore);
    }
    w->setMinimized(true);
    m_st.lastScratch = id;
    markRoomMayAppear(k); // it left the layout
}

void UltraTilerEffect::scratchToggle()
{
    QStringList ids;
    for (const QString &id : m_st.scratch) {
        if (window(id)) {
            ids << id;
        }
    }
    if (ids.isEmpty()) {
        m_nothing = "the scratchpad is empty";
        return;
    }
    if (m_st.scratchShown) {
        for (const QString &id : ids) {
            setAbove(id, false);
            window(id)->setMinimized(true);
        }
        m_st.scratchShown = false;
        return;
    }
    const KWin::LogicalOutput *out = KWin::workspace()->outputAt(KWin::effects->cursorPos());
    const QRectF a = areaOf(out ? out : KWin::workspace()->activeOutput());
    const QRectF g(a.x() + a.width() * 0.2, a.y() + a.height() * 0.2, a.width() * 0.6, a.height() * 0.6);
    for (const QString &id : ids) {
        KWin::Window *w = window(id);
        w->setDesktops({currentDesktop()});
        w->setMinimized(false);
        setAbove(id, true);
        w->moveResize(g);
    }
    m_st.scratchShown = true;
    KWin::workspace()->activateWindow(window(ids.contains(m_st.lastScratch) ? m_st.lastScratch : ids.last()));
}

// ---- state dump for tests ----

QString UltraTilerEffect::debug(const QString &) const
{
    static const char *modes[] = {"none", "tile", "float", "ignore", "scratch"};
    auto rect = [](const QRectF &r) { return QStringLiteral("%1,%2,%3,%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()); };
    auto name = [this](const QString &id) {
        const KWin::Window *w = window(id);
        return w ? w->resourceClass() + ":" + w->caption() : id;
    };
    QString out;
    QTextStream s(&out);
    for (const auto &[k, c] : m_st.contexts) {
        s << "context " << State::outputOf(k) << " layout=" << c.layout << " tiles=" << c.rects.size();
        if (c.half) {
            s << " half=" << name(c.half->id);
        }
        s << "\n";
        for (const auto &[id, r] : c.rects) {
            s << "  tile " << name(id) << " " << rect(r) << "\n";
        }
    }
    for (const auto &[id, i] : m_st.windows) {
        if (const KWin::Window *w = window(id)) {
            s << "window " << name(id) << " mode=" << modes[int(i.mode)] << " autoFloat=" << i.autoFloat << " noRoom=" << i.noRoom
              << " detached=" << i.detached
              << " geom=" << rect(w->frameGeometry())
              << " output=" << (w->output() ? w->output()->name() : QString()) << " desktop=" << desktopOf(w)->x11DesktopNumber()
              << " noBorder=" << w->noBorder() << " above=" << w->keepAbove() << " min=" << w->isMinimized() << " active=" << w->isActive() << " radius=" << w->borderRadius().topLeft()
              << " border=" << (m_border && m_borderOwner == id ? m_border->outline().color().name() : QStringLiteral("no"))
              << " shadow=" << bool(m_vis.value(id).shadow) << " glow=" << bool(m_glow && m_glowOwner == id) << "\n";
        }
    }
    s << "scratch shown=" << m_st.scratchShown << " count=" << m_st.scratch.size() << "\n";
    return out;
}

KWIN_EFFECT_FACTORY_SUPPORTED(UltraTilerEffect, "metadata.json", return UltraTilerEffect::supported();)

#include "ultratilereffect.moc"
