#pragma once
// Pure layout math (port of layout.js). Areas are tiling areas (panels excluded).

#include <QHash>
#include <QList>
#include <QRectF>
#include <QSizeF>
#include <QStringList>
#include <memory>
#include <optional>

namespace Layout
{

enum class Dir { Left, Right, Up, Down };

// Dwindle tree. A leaf holds a window id; a split holds two subtrees.
struct Node {
    QString id;           // leaf only
    char axis = 0;        // split: 'h' side by side, 'v' stacked, 0 until first laid out (then from the region's shape); also turned to make room
    bool toggled = false; // the user chose the axis: keep it when the screen changes orientation
    double ratio = 0.5;   // share of the first subtree
    std::unique_ptr<Node> a, b;
    QRectF region;        // split: where it was last laid out

    bool isLeaf() const { return !a; }
};
using Tree = std::unique_ptr<Node>;

// id -> rect, in layout order (neighbor() breaks ties by that order).
using Rects = QList<std::pair<QString, QRectF>>;
std::optional<QRectF> rectOf(const Rects &rects, const QString &id);

struct Half {
    QString id;
    Dir side;
    bool operator==(const Half &) const = default;
};

struct Params {
    double masterRatio = 0.55;
    int masterCount = 1;
    int gapInner = 0;
    int gapOuter = 0;
    bool smartGaps = false;
    Node *tree = nullptr;     // dwindle only; must not contain the half window; rearranged when windows do not fit
    QString newest;           // dwindle only: the window tiled last, the first to go to another tile; it need not be the last in the order
    std::optional<Half> half; // this window takes half the area, the layout runs in the other half
    QString lone;             // the screen's only window fills "full", the "half-height" top or "half-width" left part
    QList<double> rows;       // rows layout: height share per window, in order; empty = equal heights
    QHash<QString, QSizeF> minSizes; // per window minimum size; a missing entry means none
};

double clampRatio(double r);
bool isPortrait(const QRectF &area);

QStringList leaves(const Node *node);
// Insert id by splitting the leaf of targetId (or the last leaf when targetId is not in the tree).
// The new window takes the second half, or the first half when `first` is set.
Tree treeInsert(Tree tree, const QString &id, const QString &targetId = {}, bool first = false);
// Remove a leaf; its sibling takes the parent's place, other splits are untouched.
Tree treeRemove(Tree tree, const QString &id);
void treeSwap(Node *node, const QString &a, const QString &b);
struct Parent {
    Node *node = nullptr;
    char side = 0; // 'a' or 'b'
};
// The split directly containing leaf id; node is null when there is none.
Parent treeParent(Node *node, const QString &id);
// Split targetId's tile with id on the side facing dir (moving right puts id in the right half).
Tree treeInsertBeside(Tree tree, const QString &id, const QString &targetId, Dir dir);
Tree treeFromOrder(const QStringList &order);
// Forget split axes that the user did not toggle (used when a screen changes orientation).
void treeResetAxes(Node *node);
bool treeToggle(Node *tree, const QString &id);

// Rects for ids, gaps applied, whole-pixel coordinates. Splits move so each window gets its
// minimum size where the others allow it. When they do not all fit, dwindle rearranges its tree
// and sets rearranged: the newest window splits another tile, or splits turn. When that does not
// help either, the last windows in the order are left out and appended to tooSmall, with the tile
// they would have had. A pinned half that does not fit even with every other window left out sets
// halfDropped: the caller releases the pin and lays out again.
Rects compute(const QString &layout, const QRectF &area, const QStringList &ids, const Params &params,
              Rects *tooSmall = nullptr, bool *halfDropped = nullptr, bool *rearranged = nullptr);

// KWin's minimum size is a client size: add the frame-minus-client margins of a decorated window.
// A window the effect will make borderless keeps its client minimum as-is.
QSizeF frameMinSize(const QSizeF &min, const QSizeF &frame, const QSizeF &client, bool decorated = true);

// Nearest tile in a direction, or a null string. Tiles that overlap on the other axis win; then the smallest edge distance.
QString neighbor(const Rects &rects, const QString &fromId, Dir dir);
// Monocle: right/down = next, left/up = previous, wrapping. Null string when there is no other window.
QString cycle(const QStringList &ids, const QString &fromId, Dir dir);

// Master ratio after the user drags a tile edge with the mouse. Uses the far edge of a master tile,
// the near edge of a stack tile.
double masterRatioFromFrame(const QRectF &area, const QRectF &frame, bool isMaster);
// Dwindle: new ratio for the split directly containing id, from the dragged frame.
std::optional<double> splitRatioFromFrame(Node *tree, const QString &id, const QRectF &frame);
// Keyboard grow/shrink on the split containing id. False when id has no split or the ratio is at its limit.
bool treeGrow(Node *tree, const QString &id, double delta);

// Dialog of this size centered over caller, moved just inside area; whole-pixel coordinates.
QRectF centerOver(const QRectF &dialog, const QRectF &caller, const QRectF &area);
// A window of this size centered in area, shrunk to fit it; whole-pixel coordinates.
QRectF centerIn(const QSizeF &size, const QRectF &area);

}
