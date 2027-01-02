#pragma once
// Tiler bookkeeping, free of KWin objects (port of state.js). Window ids are strings.
// A context is one (output, desktop, activity) combination with its own window order and dwindle tree.

#include "config.h"
#include "layout.h"

#include <map>

namespace State
{

enum class Mode { None, Tile, Float, Ignore, Scratch };

struct Context {
    QStringList order;
    Layout::Tree tree;
    QString last;                     // last window added: the next one splits its tile
    std::optional<Layout::Half> half; // window holding half the screen; it stays in order but leaves the tree
    QList<double> rows;               // rows layout: height share per window, in order; empty = equal
    // filled in when the context is laid out
    std::optional<bool> portrait;
    QRectF area;
    QString layout;
    Layout::Rects rects;
};

// Per-screen runtime params, seeded from config.
struct Screen {
    double masterRatio;
    int masterCount;
};

struct Win {
    Mode mode = Mode::None;
    QString key;                     // context the window belongs to
    bool detached = false;           // minimized, fullscreen or maximized: out of the layout, slot remembered
    int slot = -1;
    double rowsShare = 0;            // rows height share while the window is out of the order; 0 = none
    std::optional<QRectF> floatGeom; // geometry to restore when floated again
    bool tiledMax = false;
    // Floats because of the auto-float rules or the float list, not because the user toggled it.
    bool autoFloat = false;
    // Floats because the screen cannot give it its minimum size; tiled again when it can.
    bool noRoom = false;
};

// std::map: references stay valid while other entries are added.
struct St {
    std::map<QString, Context> contexts;
    std::map<QString, Screen> screens;
    std::map<QString, Win> windows;
    QStringList scratch;
    bool scratchShown = false;
    QString lastScratch;
};

QString key(const QString &output, const QString &desktopId, const QString &activity);
QString outputOf(const QString &k);

Context &context(St &st, const QString &k);     // created when missing
Context *findContext(St &st, const QString &k); // null when missing
Screen &screen(St &st, const QString &output, const Config::Cfg &cfg);
void resetScreens(St &st);
Win &win(St &st, const QString &id);     // created when missing
Win *findWin(St &st, const QString &id); // null when missing

// Minimum sizes to lay out with, each at least 100x100. A tiled-maximized window is drawn over the
// whole area, so it has none.
QHash<QString, QSizeF> layoutMinSizes(const St &st, const QHash<QString, QSizeF> &sizes);

// ---- context order ----
void insertAt(St &st, const QString &k, const QString &id, int index = -1);
int removeFrom(St &st, const QString &k, const QString &id); // old index, or -1
bool swap(St &st, const QString &k, const QString &a, const QString &b);
// Hyprland-style move: id leaves its slot and joins targetId's tile in direction dir.
// Order-based layouts place id just past the target in the direction of travel.
bool move(St &st, const QString &k, const QString &id, const QString &targetId, Layout::Dir dir);

// Rows layout: grow id's height by delta against the row below (the row above for the last one),
// each row keeping at least 10% of the area's height. False when nothing changed.
bool rowsGrow(St &st, const QString &k, const QString &id, double delta);

// ---- half tiling ----
// The same side again releases the half; another window takes it over.
bool setHalf(St &st, const QString &k, const QString &id, Layout::Dir side);
void clearHalf(St &st, const QString &k);

// ---- window lifecycle ----
void tile(St &st, const QString &id, const QString &k);
void setFloat(St &st, const QString &id, bool autoFloated = false);
// The screen cannot give it its minimum size: float it and remember why.
void setFloatNoRoom(St &st, const QString &id);
// The user moved, resized or toggled float on a no-room float: a normal user float from now on.
void releaseNoRoom(St &st, const QString &id);
// A window floated for lack of room gets another chance. False for any other window.
bool retileNoRoom(St &st, const QString &id, const QString &k);
void forget(St &st, const QString &id);
// An auto-floated window now classifies as tiled: tile it as if it had just opened.
// False when it is not auto-floated, so a user-floated window stays floating.
bool retileAutoFloat(St &st, const QString &id, const QString &k);
// Minimized, fullscreen or natively maximized: leave the layout but remember the slot.
bool detach(St &st, const QString &id);
bool reattach(St &st, const QString &id);
// Window now belongs to context k (other screen, desktop or activity): drop it from every other
// order and, if laid out, append it to k's. True if anything changed.
bool rekey(St &st, const QString &id, const QString &k);

// ---- scratchpad ----
void scratchSend(St &st, const QString &id);
void scratchTake(St &st, const QString &id, const QString &k);

// Ids in a context that are currently laid out.
QStringList visible(St &st, const QString &k);

}
