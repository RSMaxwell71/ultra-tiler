// Port of tests/layout.test.js: same areas, same expected rects.
#include "core/layout.h"

#include <QElapsedTimer>
#include <QTest>

using namespace Layout;
using R = QRectF;

static const R LAND(0, 0, 2000, 1000);
static const R PORT(0, 0, 1000, 2000);
// 16:10-ish landscape: half of it is taller than wide, like a real 16:9 screen half
static const R DLAND(0, 0, 1600, 1000);

static Params noGaps()
{
    return Params{.masterRatio = 0.55, .masterCount = 1, .gapInner = 0, .gapOuter = 0, .smartGaps = false};
}

static Params gaps()
{
    return Params{.masterRatio = 0.55, .masterCount = 1, .gapInner = 8, .gapOuter = 8, .smartGaps = true};
}

static Params with(Params p, const std::function<void(Params &)> &change)
{
    change(p);
    return p;
}

static QHash<QString, QSizeF> minSize(const QString &id, const QSizeF &size)
{
    return {{id, size}};
}

static R at(const Rects &rects, const QString &id)
{
    const auto r = rectOf(rects, id);
    return r ? *r : R();
}

// whole result, in order: "A=x,y,w,h B=..."
static QString dump(const Rects &rects)
{
    QStringList out;
    for (const auto &[id, r] : rects) {
        out << QString("%1=%2,%3,%4,%5").arg(id).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
    }
    return out.join(' ');
}

struct Dw {
    Tree tree;
    Rects out;
};

static Dw dw(const R &area, const QStringList &ids, Params params = noGaps(), Rects *tooSmall = nullptr)
{
    Dw d;
    d.tree = treeFromOrder(ids);
    params.tree = d.tree.get();
    d.out = compute("dwindle", area, ids, params, tooSmall);
    return d;
}

static Rects dwCompute(const R &area, const QStringList &ids, Node *tree)
{
    return compute("dwindle", area, ids, with(noGaps(), [&](Params &p) { p.tree = tree; }));
}

class TestLayout : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void orientation()
    {
        QVERIFY(!isPortrait(LAND));
        QVERIFY(isPortrait(PORT));
    }

    // ---- master-stack ----

    void masterStackDefaultOnLandscape()
    {
        QCOMPARE(dump(compute("master-stack", LAND, {"A", "B", "C"}, noGaps())), "A=0,0,1100,1000 B=1100,0,900,500 C=1100,500,900,500");
    }

    void masterStackOnPortrait()
    {
        QCOMPARE(dump(compute("master-stack", PORT, {"A", "B", "C"}, noGaps())), "A=0,0,1000,1100 B=0,1100,500,900 C=500,1100,500,900");
    }

    void masterStackIncreasedMasterCount()
    {
        const auto out = compute("master-stack", LAND, {"A", "B", "C"}, with(noGaps(), [](Params &p) { p.masterCount = 2; }));
        QCOMPARE(at(out, "C").x(), 1100);
        QCOMPARE(at(out, "C").height(), 1000);
        QCOMPARE(at(out, "A").x() + at(out, "A").width() + at(out, "B").width(), 1100);
    }

    void masterStackWithNoStackFillsArea()
    {
        QCOMPARE(dump(compute("master-stack", LAND, {"A"}, noGaps())), "A=0,0,2000,1000");
    }

    // ---- dwindle ----

    void dwindleThreeWindowsOnLandscape()
    {
        QCOMPARE(dump(dw(DLAND, {"A", "B", "C"}).out), "A=0,0,800,1000 B=800,0,800,500 C=800,500,800,500");
    }

    void dwindleSingleWindowFillsArea()
    {
        QCOMPARE(dump(dw(LAND, {"A"}).out), "A=0,0,2000,1000");
    }

    void dwindleOnPortraitSplitsTopBottom()
    {
        QCOMPARE(dump(dw(PORT, {"A", "B"}).out), "A=0,0,1000,1000 B=0,1000,1000,1000");
    }

    void dwindleToggleSplitFlipsTheContainingSplit()
    {
        auto d = dw(DLAND, {"A", "B", "C"});
        QVERIFY(treeToggle(d.tree.get(), "B"));
        const auto out = dwCompute(DLAND, {"A", "B", "C"}, d.tree.get());
        QCOMPARE(at(out, "B"), R(800, 0, 400, 1000));
        QCOMPARE(at(out, "C"), R(1200, 0, 400, 1000));
    }

    void dwindleToggledSplitSurvivesAnUnrelatedClose()
    {
        auto d = dw(LAND, {"A", "B", "C", "D"});
        treeToggle(d.tree.get(), "D"); // split holding C and D
        const char axisBefore = treeParent(d.tree.get(), "D").node->axis;
        d.tree = treeRemove(std::move(d.tree), "A");
        QCOMPARE(treeParent(d.tree.get(), "D").node->axis, axisBefore);
        QCOMPARE(leaves(d.tree.get()), (QStringList{"B", "C", "D"}));
    }

    void dwindleRemovePromotesSibling()
    {
        auto d = dw(DLAND, {"A", "B", "C"});
        d.tree = treeRemove(std::move(d.tree), "B");
        QCOMPARE(at(dwCompute(DLAND, {"A", "C"}, d.tree.get()), "C"), R(800, 0, 800, 1000));
    }

    void dwindleSwapExchangesLeaves()
    {
        auto d = dw(LAND, {"A", "B"});
        treeSwap(d.tree.get(), "A", "B");
        QCOMPARE(leaves(d.tree.get()), (QStringList{"B", "A"}));
    }

    void dwindleResetAxesKeepsToggledOnes()
    {
        auto d = dw(DLAND, {"A", "B", "C"});
        treeToggle(d.tree.get(), "C");
        treeResetAxes(d.tree.get());
        QCOMPARE(d.tree->axis, char(0));
        QCOMPARE(treeParent(d.tree.get(), "C").node->axis, 'h');
    }

    // ---- monocle and quarter ----

    void monocleGivesEveryWindowTheFullArea()
    {
        QCOMPARE(dump(compute("monocle", LAND, {"A", "B"}, noGaps())), "A=0,0,2000,1000 B=0,0,2000,1000");
    }

    void quarterWith2And3And5Windows()
    {
        QCOMPARE(dump(compute("quarter", LAND, {"A", "B"}, noGaps())), "A=0,0,1000,1000 B=1000,0,1000,1000");
        QCOMPARE(dump(compute("quarter", LAND, {"A", "B", "C"}, noGaps())), "A=0,0,1000,500 B=1000,0,1000,500 C=0,500,2000,500");
        const auto five = compute("quarter", LAND, {"A", "B", "C", "D", "E"}, noGaps());
        QCOMPARE(at(five, "D"), R(1000, 500, 1000, 500));
        QCOMPARE(at(five, "E"), at(five, "D"));
    }

    // ---- rows ----

    void rowsOneTwoAndThreeWindows()
    {
        QCOMPARE(dump(compute("rows", LAND, {"A"}, noGaps())), "A=0,0,2000,1000");
        QCOMPARE(dump(compute("rows", PORT, {"A", "B"}, noGaps())), "A=0,0,1000,1000 B=0,1000,1000,1000");
        // 1000 / 3 in whole pixels: 333, 334, 333 top to bottom
        QCOMPARE(dump(compute("rows", LAND, {"A", "B", "C"}, noGaps())), "A=0,0,2000,333 B=0,333,2000,334 C=0,667,2000,333");
    }

    void rowsWithGaps()
    {
        QCOMPARE(dump(compute("rows", PORT, {"A", "B", "C"}, gaps())), "A=8,8,984,656 B=8,672,984,656 C=8,1336,984,656");
        // smart gaps: a single window still fills the area
        QCOMPARE(dump(compute("rows", PORT, {"A"}, gaps())), "A=0,0,1000,2000");
    }

    void rowsNeighborsRunUpAndDown()
    {
        const auto rects = compute("rows", PORT, {"A", "B", "C"}, gaps());
        QCOMPARE(neighbor(rects, "A", Dir::Down), "B");
        QCOMPARE(neighbor(rects, "B", Dir::Up), "A");
        QCOMPARE(neighbor(rects, "C", Dir::Up), "B");
        QCOMPARE(neighbor(rects, "A", Dir::Up), QString());
        QCOMPARE(neighbor(rects, "C", Dir::Down), QString());
        QCOMPARE(neighbor(rects, "B", Dir::Left), QString());
    }

    void rowsUseTheGivenHeightShares()
    {
        auto p = noGaps();
        p.rows = {0.5, 0.3, 0.2};
        QCOMPARE(dump(compute("rows", LAND, {"A", "B", "C"}, p)), "A=0,0,2000,500 B=0,500,2000,300 C=0,800,2000,200");
    }

    void rowsKeepTheVisibleSharesWhenAWindowIsDropped()
    {
        // Shares 0.2 : 0.7 : 0.1. C's minimum does not fit, so C floats; A and B must keep
        // their proportion (renormalized), not fall back to equal halves.
        auto p = with(noGaps(), [](Params &params) {
            params.rows = {0.2, 0.7, 0.1};
            params.minSizes = {{"B", QSizeF(0, 700)}, {"C", QSizeF(0, 400)}};
        });
        Rects tooSmall;
        const auto out = compute("rows", R(0, 0, 2000, 1000), {"A", "B", "C"}, p, &tooSmall);
        QCOMPARE(dump(out), "A=0,0,2000,222 B=0,222,2000,778");
        QCOMPARE(tooSmall.size(), 1);
        QCOMPARE(tooSmall.first().first, QString("C"));
    }

    // ---- minimum sizes ----

    void dwindleMovesASplitToMeetAMinimumHeight()
    {
        // A on top, B below; A needs 814 of the 1000x1424 area
        auto p = with(noGaps(), [](Params &p) { p.minSizes = minSize("A", QSizeF(0, 814)); });
        const auto out = dw(R(0, 0, 1000, 1424), {"A", "B"}, p).out;
        QCOMPARE(at(out, "A"), R(0, 0, 1000, 814));
        QCOMPARE(at(out, "B"), R(0, 814, 1000, 610));
        QCOMPARE(at(out, "A").bottom(), at(out, "B").y()); // no overlap
    }

    void dwindleKeepsTheSplitWhereTheMinimumAlreadyFits()
    {
        auto p = with(noGaps(), [](Params &p) { p.minSizes = minSize("A", QSizeF(0, 300)); });
        QCOMPARE(dump(dw(R(0, 0, 1000, 1424), {"A", "B"}, p).out), "A=0,0,1000,712 B=0,712,1000,712");
    }

    void dwindleMovesASplitToMeetAMinimumWidth()
    {
        auto p = with(noGaps(), [](Params &p) { p.minSizes = minSize("A", QSizeF(600, 0)); });
        const auto out = dw(R(0, 0, 1000, 500), {"A", "B"}, p).out;
        QCOMPARE(at(out, "A"), R(0, 0, 600, 500));
        QCOMPARE(at(out, "B"), R(600, 0, 400, 500));
    }

    void dwindleMinimumSizeAccountsForTheGaps()
    {
        auto p = with(gaps(), [](Params &p) { p.minSizes = minSize("A", QSizeF(0, 814)); });
        const auto out = dw(R(0, 0, 1000, 1440), {"A", "B"}, p).out;
        QCOMPARE(at(out, "A"), R(8, 8, 984, 814));
        QCOMPARE(at(out, "B").bottom(), 1432); // 1440 - outer gap
        QCOMPARE(at(out, "B").y() - at(out, "A").bottom(), 8); // inner gap, no overlap
    }

    void masterStackMovesTheMasterEdgeForAMinimumWidth()
    {
        // A is the master column at 55 % = 550, needs 600; its stack keeps at least its own minimum
        auto p = with(noGaps(), [](Params &p) { p.minSizes = minSize("A", QSizeF(600, 0)); });
        QCOMPARE(dump(compute("master-stack", R(0, 0, 1000, 500), {"A", "B", "C"}, p)),
                 "A=0,0,600,500 B=600,0,400,250 C=600,250,400,250");
    }

    void masterStackGrowsTheMasterAreaForTwoMastersThatNeedIt()
    {
        // two masters share a 1100 px master area; A needs 700, B keeps the rest
        auto p = with(noGaps(), [](Params &p) {
            p.masterCount = 2;
            p.minSizes = minSize("A", QSizeF(700, 0));
        });
        const auto out = compute("master-stack", LAND, {"A", "B", "C"}, p);
        QCOMPARE(at(out, "A"), R(0, 0, 700, 1000));
        QCOMPARE(at(out, "B"), R(700, 0, 400, 1000));
        QCOMPARE(at(out, "C"), R(1100, 0, 900, 1000));
    }

    void masterStackOnPortraitMovesTheBoundaryForAMinimumHeight()
    {
        auto p = with(noGaps(), [](Params &p) { p.minSizes = minSize("A", QSizeF(0, 800)); });
        QCOMPARE(dump(compute("master-stack", R(0, 0, 1000, 1200), {"A", "B"}, p)),
                 "A=0,0,1000,800 B=0,800,1000,400");
    }

    void quarterMovesTheColumnSplitForAMinimumWidth()
    {
        auto p = with(noGaps(), [](Params &p) { p.minSizes = minSize("A", QSizeF(600, 0)); });
        QCOMPARE(dump(compute("quarter", R(0, 0, 1000, 500), {"A", "B"}, p)), "A=0,0,600,500 B=600,0,400,500");
    }

    void quarterMovesTheRowAndColumnSplitsForMinimums()
    {
        // A and B on top, C below; A needs 600 high, C still needs 300
        auto p = with(noGaps(), [](Params &p) { p.minSizes = {{"A", QSizeF(0, 600)}, {"C", QSizeF(0, 300)}}; });
        QCOMPARE(dump(compute("quarter", R(0, 0, 1000, 1000), {"A", "B", "C"}, p)),
                 "A=0,0,500,600 B=500,0,500,600 C=0,600,1000,400");
    }

    void rowsMoveHeightsToMeetMinimums()
    {
        // equal thirds, A needs 400: B and C give up 33 each and keep 300
        auto p = with(noGaps(), [](Params &p) { p.minSizes = minSize("A", QSizeF(0, 400)); });
        QCOMPARE(dump(compute("rows", LAND, {"A", "B", "C"}, p)), "A=0,0,2000,400 B=0,400,2000,300 C=0,700,2000,300");
    }

    // ---- minimum sizes that do not fit ----

    void dwindleFloatsTheLatestWindowWhenBothMinimumsCannotFit()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(600, 814)}, {"B", QSizeF(600, 814)}};
        });
        Rects tooSmall;
        const auto out = dw(R(0, 0, 1000, 1424), {"A", "B"}, p, &tooSmall).out;
        QCOMPARE(dump(out), "A=0,0,1000,1424"); // B's space goes back to A
        QCOMPARE(tooSmall.size(), 1);
        QCOMPARE(tooSmall.first().first, QString("B"));
        QCOMPARE(tooSmall.first().second, R(0, 712, 1000, 712)); // where B's tile would have been
    }

    void dwindlePutsAWindowThatDoesNotFitInAnotherTileWithRoom()
    {
        // B's tile cannot be shared side by side (908 + 502 + gap > 1412), A's can
        const auto p = with(noGaps(), [](Params &p) {
            p.gapInner = 10;
            p.gapOuter = 14;
            p.minSizes = {{"A", QSizeF(176, 82)}, {"B", QSizeF(908, 588)}, {"C", QSizeF(502, 394)}};
        });
        Rects tooSmall;
        const auto d = dw(R(0, 0, 1440, 2524), {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(dump(d.out), "A=14,14,701,1243 B=14,1267,1412,1243 C=725,14,701,1243");
        QCOMPARE(leaves(d.tree.get()), (QStringList{"A", "C", "B"})); // it stays there
    }

    void dwindleTurnsASplitWhenNoTileHasRoom()
    {
        const QSizeF m(900, 300);
        const auto p = with(noGaps(), [&](Params &p) { p.minSizes = {{"A", m}, {"B", m}, {"C", m}}; });
        Rects tooSmall;
        const auto d = dw(R(0, 0, 1000, 2000), {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(dump(d.out), "A=0,0,1000,1000 B=0,1000,1000,500 C=0,1500,1000,500");
    }

    void dwindleTriesTheLargestTileFirst()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(100, 100)}, {"B", QSizeF(200, 1000)}, {"C", QSizeF(100, 700)}, {"D", QSizeF(100, 400)}};
        });
        Tree tree = treeInsert(treeInsert(treeFromOrder({"A", "B"}), "C", "A"), "D", "C");
        p.tree = tree.get();
        Rects tooSmall;
        compute("dwindle", PORT, {"A", "B", "C", "D"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(leaves(tree.get()), (QStringList{"A", "C", "B", "D"}));
    }

    void dwindleSplitsATileAcrossItsShorterSideWhenOnlyThatFits()
    {
        const auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(800, 300)}, {"B", QSizeF(800, 900)}, {"C", QSizeF(800, 300)}};
        });
        Rects tooSmall;
        const auto d = dw(LAND, {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(dump(d.out), "A=0,0,1000,500 B=1000,0,1000,1000 C=0,500,1000,500");
    }

    void dwindleUndoesATurnThatDoesNotHelp()
    {
        const auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(200, 300)}, {"B", QSizeF(900, 300)}, {"C", QSizeF(900, 300)}};
        });
        Rects tooSmall;
        dw(R(0, 0, 1000, 1000), {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
    }

    void dwindleRearrangesTheRestAfterAWindowFloats()
    {
        const QSizeF m(900, 900);
        auto p = with(noGaps(), [&](Params &p) { p.minSizes = {{"A", m}, {"B", m}, {"C", m}}; });
        Tree tree = treeFromOrder({"A", "B", "C"});
        tree->axis = 'h';
        p.tree = tree.get();
        Rects tooSmall;
        bool rearranged = false;
        const auto out = compute("dwindle", PORT, {"A", "B", "C"}, p, &tooSmall, nullptr, &rearranged);
        QCOMPARE(tooSmall.size(), 1);
        QCOMPARE(tooSmall.first().first, "C");
        QCOMPARE(dump(out), "A=0,0,1000,1000 B=0,1000,1000,1000");
        QVERIFY(rearranged); // the caller tries C again: the tiles are others now
        compute("dwindle", PORT, {"A", "B"}, p, &tooSmall, nullptr, &rearranged);
        QVERIFY(!rearranged);
    }

    void dwindleRearrangesBesideAPinnedHalf()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.half = Half{"H", Dir::Left};
            p.minSizes = {{"B", QSizeF(800, 100)}, {"C", QSizeF(500, 100)}};
        });
        Tree tree = treeFromOrder({"A", "B", "C"});
        tree->axis = 'v';
        tree->b->axis = 'h';
        p.tree = tree.get();
        Rects tooSmall;
        const auto out = compute("dwindle", R(0, 0, 2000, 2000), {"A", "B", "C", "H"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(at(out, "H"), R(0, 0, 1000, 2000));
        QCOMPARE(leaves(tree.get()), (QStringList{"A", "C", "B"}));
    }

    void dwindleStacksEightWideWindows()
    {
        QStringList ids;
        const auto p = with(noGaps(), [&](Params &p) {
            for (int i = 0; i < 8; i++) {
                ids << QString(QChar('A' + i));
                p.minSizes[ids.last()] = QSizeF(900, 100);
            }
        });
        Rects tooSmall;
        dw(R(0, 0, 1000, 4000), ids, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
    }

    void dwindleGivesUpSoonWhenManyWindowsCannotFit()
    {
        QStringList ids;
        const auto p = with(noGaps(), [&](Params &p) {
            for (int i = 0; i < 40; i++) {
                ids << QString::number(i);
                p.minSizes[ids.last()] = QSizeF(900, 900);
            }
        });
        Rects tooSmall;
        QElapsedTimer timer;
        timer.start();
        dw(LAND, ids, p, &tooSmall);
        QCOMPARE(tooSmall.size(), 38);
        QVERIFY(timer.elapsed() < 3000); // runs inside KWin; about 0.8 s in a build without optimization, without the limits far longer
    }

    void rearrangingKeepsTheOtherSplitsAsTheUserLeftThem()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(100, 100)}, {"B", QSizeF(800, 100)}, {"C", QSizeF(500, 100)}};
        });
        Tree tree = treeFromOrder({"A", "B", "C"});
        tree->axis = 'v';
        tree->toggled = true;
        tree->ratio = 0.7;
        tree->b->axis = 'h';
        p.tree = tree.get();
        Rects tooSmall;
        const auto out = compute("dwindle", PORT, {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(at(out, "B"), R(0, 1400, 1000, 600));
        QVERIFY(tree->toggled);
    }

    void dwindleTurnsOtherSplitsBeforeOneTheUserToggled()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(700, 300)}, {"B", QSizeF(500, 300)}, {"C", QSizeF(900, 300)}};
        });
        Tree tree = treeFromOrder({"A", "B", "C"});
        p.tree = tree.get();
        compute("dwindle", LAND, {"A", "B", "C"}, p); // A beside B over C
        QVERIFY(treeToggle(tree.get(), "B"));
        Rects tooSmall;
        const auto out = compute("dwindle", LAND, {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(dump(out), "A=0,0,2000,500 B=0,500,1000,500 C=1000,500,1000,500"); // still side by side
    }

    void dwindleTurnsTheInnerSplitFirst()
    {
        // (A over B|C) | (D|E): turning B|C or turning D|E would do, and B|C is deeper
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(100, 100)}, {"B", QSizeF(900, 350)}, {"C", QSizeF(900, 350)}, {"D", QSizeF(800, 200)}, {"E", QSizeF(800, 700)}};
        });
        Tree tree = treeInsert(treeInsert(treeInsert(treeFromOrder({"A", "D"}), "B", "A"), "C", "B"), "E", "D");
        tree->a->axis = 'v';
        p.tree = tree.get();
        Rects tooSmall;
        const auto out = compute("dwindle", R(0, 0, 3000, 1000), {"A", "B", "C", "D", "E"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(dump(out), "A=0,0,1400,300 B=0,300,1400,350 C=0,650,1400,350 D=1400,0,800,1000 E=2200,0,800,1000");
    }

    void aToggleThatCannotFitIsTakenBack()
    {
        const QSizeF m(900, 300);
        auto p = with(noGaps(), [&](Params &p) { p.minSizes = {{"A", m}, {"B", m}}; });
        Tree tree = treeFromOrder({"A", "B"});
        p.tree = tree.get();
        compute("dwindle", PORT, {"A", "B"}, p);
        tree->ratio = 0.7;
        QVERIFY(treeToggle(tree.get(), "B"));
        Rects tooSmall;
        bool rearranged = false;
        const auto out = compute("dwindle", PORT, {"A", "B"}, p, &tooSmall, nullptr, &rearranged);
        QVERIFY(tooSmall.isEmpty() && rearranged);
        QCOMPARE(dump(out), "A=0,0,1000,1400 B=0,1400,1000,600");
        QVERIFY(!tree->toggled); // its axis is the layout's again, not the user's
    }

    void theWindowThatCameLastIsTheOneThatMoves()
    {
        // B comes back from minimized into C's tile, C is later in the order
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(300, 300)}, {"B", QSizeF(300, 600)}, {"C", QSizeF(700, 700)}};
            p.newest = "B";
        });
        Tree tree = treeInsert(treeFromOrder({"A", "C"}), "B", "C", true);
        p.tree = tree.get();
        Rects tooSmall;
        const auto out = compute("dwindle", DLAND, {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(at(out, "C"), R(800, 0, 800, 1000));
        QCOMPARE(leaves(tree.get()), (QStringList{"A", "B", "C"}));
    }

    void anotherWindowMovesWhenTheNewestHasNoRoomAnywhere()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(1100, 500)}, {"B", QSizeF(1100, 900)}, {"C", QSizeF(1100, 1000)}};
        });
        Rects tooSmall;
        const auto d = dw(R(0, 0, 2560, 1440), {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(d.out.size(), 3);
    }

    void turningTheWindowsOwnSplitKeepsItsOrderAndRatio()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(600, 100)}, {"B", QSizeF(600, 100)}};
            p.newest = "A";
        });
        Tree tree = treeFromOrder({"A", "B"});
        tree->axis = 'h';
        tree->ratio = 0.7;
        p.tree = tree.get();
        QCOMPARE(dump(compute("dwindle", PORT, {"A", "B"}, p)), "A=0,0,1000,1400 B=0,1400,1000,600");
    }

    void rearrangingLeavesAWindowThatIsNotLaidOutInTheTree()
    {
        auto p = with(noGaps(), [](Params &p) { p.minSizes = {{"B", QSizeF(800, 100)}, {"C", QSizeF(500, 100)}}; });
        Tree tree = treeFromOrder({"A", "X", "B", "C"}); // X is minimized
        p.tree = tree.get();
        Rects tooSmall;
        const auto out = compute("dwindle", PORT, {"A", "B", "C"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QCOMPARE(out.size(), 3);
        QVERIFY(leaves(tree.get()).contains("X"));
    }

    void theNewArrangementStaysWhenThereIsRoomAgain()
    {
        auto p = with(noGaps(), [](Params &p) { p.minSizes = {{"B", QSizeF(800, 100)}, {"C", QSizeF(500, 100)}}; });
        Tree tree = treeFromOrder({"A", "B", "C"});
        p.tree = tree.get();
        const auto first = compute("dwindle", PORT, {"A", "B", "C"}, p);
        QCOMPARE(leaves(tree.get()), (QStringList{"A", "C", "B"}));
        p.minSizes.clear();
        QCOMPARE(dump(compute("dwindle", PORT, {"A", "B", "C"}, p)), dump(first));
    }

    void computeReportsEveryWindowThatCannotFitLatestFirst()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(0, 814)}, {"B", QSizeF(0, 814)}};
        });
        Rects tooSmall;
        const auto out = dw(R(0, 0, 1000, 700), {"A", "B"}, p, &tooSmall).out;
        QVERIFY(out.isEmpty());
        QCOMPARE(tooSmall.size(), 2);
        QCOMPARE(tooSmall.at(0).first, QString("B"));
        QCOMPARE(tooSmall.at(1).first, QString("A"));
    }

    void rowsReportTheLatestWindowsThatCannotFit()
    {
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(0, 600)}, {"B", QSizeF(0, 600)}, {"C", QSizeF(0, 600)}};
        });
        Rects tooSmall;
        const auto out = compute("rows", R(0, 0, 2000, 1000), {"A", "B", "C"}, p, &tooSmall);
        QCOMPARE(dump(out), "A=0,0,2000,1000");
        QCOMPARE(tooSmall.size(), 2);
        QCOMPARE(tooSmall.at(0).first, QString("C"));
        QCOMPARE(tooSmall.at(1).first, QString("B"));
    }

    void masterStackFloatsTheMostRecentlyTiledWindowsUntilTheRestFit()
    {
        // A needs 600 and B needs 500 of the 1000 px: C, tiled last, floats first even though it
        // has no minimum; then B, whose minimum still does not fit next to A's.
        auto p = with(noGaps(), [](Params &p) {
            p.minSizes = {{"A", QSizeF(600, 0)}, {"B", QSizeF(500, 0)}};
        });
        Rects tooSmall;
        const auto out = compute("master-stack", R(0, 0, 1000, 500), {"A", "B", "C"}, p, &tooSmall);
        QCOMPARE(dump(out), "A=0,0,1000,500");
        QCOMPARE(tooSmall.size(), 2);
        QCOMPARE(tooSmall.at(0).first, QString("C"));
        QCOMPARE(tooSmall.at(1).first, QString("B"));
    }

    void frameMinimumAddsTheDecorationMargins()
    {
        // KWin's minimum is a client size: a decorated window needs the frame-minus-client margin too
        QCOMPARE(frameMinSize(QSizeF(800, 600), QSizeF(840, 650), QSizeF(800, 600)), QSizeF(840, 650));
        // undecorated: frame and client are the same size
        QCOMPARE(frameMinSize(QSizeF(800, 600), QSizeF(800, 600), QSizeF(800, 600)), QSizeF(800, 600));
        // never below the client minimum
        QCOMPARE(frameMinSize(QSizeF(800, 600), QSizeF(790, 590), QSizeF(800, 600)), QSizeF(800, 600));
    }

    void borderlessMinimumIgnoresTheDecorationMargins()
    {
        // Borderless tiling removes the decoration, so the minimum must not include its margins
        QCOMPARE(frameMinSize(QSizeF(800, 600), QSizeF(840, 650), QSizeF(800, 600), false), QSizeF(800, 600));
    }

    // ---- gaps ----

    void defaultGaps8BetweenWindowsAndAtEdges()
    {
        const auto out = compute("quarter", LAND, {"A", "B"}, gaps());
        const R a = at(out, "A"), b = at(out, "B");
        QCOMPARE(a, R(8, 8, 988, 984));
        QCOMPARE(b.x() - (a.x() + a.width()), 8);
        QCOMPARE(LAND.width() - (b.x() + b.width()), 8);
    }

    void zeroGapsWindowsTouch()
    {
        const auto out = compute("quarter", LAND, {"A", "B"}, with(gaps(), [](Params &p) { p.gapInner = p.gapOuter = 0; }));
        QCOMPARE(at(out, "A").x() + at(out, "A").width(), at(out, "B").x());
    }

    void smartGapsSingleWindowEdgeToEdgeSecondWindowBringsGaps()
    {
        QCOMPARE(dump(compute("master-stack", LAND, {"A"}, gaps())), "A=0,0,2000,1000");
        QCOMPARE(at(compute("master-stack", LAND, {"A", "B"}, gaps()), "A").x(), 8);
    }

    void smartGapsOffKeepsOuterGapForOneWindow()
    {
        QCOMPARE(dump(compute("monocle", LAND, {"A"}, with(gaps(), [](Params &p) { p.smartGaps = false; }))), "A=8,8,1984,984");
    }

    // ---- lone window ----

    void loneWindowFillsTheScreenPartItsSizeAsksFor()
    {
        QCOMPARE(dump(compute("master-stack", LAND, {"A"}, with(noGaps(), [](Params &p) { p.lone = "full"; }))), "A=0,0,2000,1000");
        QCOMPARE(dump(compute("master-stack", LAND, {"A"}, with(noGaps(), [](Params &p) { p.lone = "half-height"; }))), "A=0,0,2000,500");
        QCOMPARE(dump(compute("master-stack", LAND, {"A"}, with(noGaps(), [](Params &p) { p.lone = "half-width"; }))), "A=0,0,1000,1000");
        // every layout honours it, not only master-stack
        QCOMPARE(dump(compute("monocle", LAND, {"A"}, with(noGaps(), [](Params &p) { p.lone = "half-width"; }))), "A=0,0,1000,1000");
        QCOMPARE(dump(dw(LAND, {"A"}, with(noGaps(), [](Params &p) { p.lone = "half-height"; })).out), "A=0,0,2000,500");
    }

    void loneHalfWithGapsHasTheOuterGapOnEverySideUnlessSmart()
    {
        // smart gaps: no gaps at all, so exactly the top half
        QCOMPARE(dump(compute("master-stack", PORT, {"A"}, with(gaps(), [](Params &p) { p.lone = "half-height"; }))), "A=0,0,1000,1000");
        QCOMPARE(at(compute("master-stack", PORT, {"A"}, with(gaps(), [](Params &p) { p.lone = "half-height"; p.smartGaps = false; })), "A"), R(8, 8, 984, 984));
        QCOMPARE(at(compute("master-stack", LAND, {"A"}, with(gaps(), [](Params &p) { p.lone = "half-width"; p.smartGaps = false; })), "A"), R(8, 8, 984, 984));
    }

    void twoWindowsIgnoreTheLoneSize()
    {
        QCOMPARE(dump(compute("master-stack", LAND, {"A", "B"}, with(noGaps(), [](Params &p) { p.lone = "half-height"; }))), "A=0,0,1100,1000 B=1100,0,900,1000");
    }

    void loneHalfFallsBackToTheFullAreaWhenTheMinimumDoesNotFit()
    {
        // a 1440 px screen: the half is 720 px, the window needs 800
        auto p = with(noGaps(), [](Params &p) {
            p.lone = "half-height";
            p.minSizes = minSize("A", QSizeF(0, 800));
        });
        Rects tooSmall;
        QCOMPARE(dump(compute("master-stack", R(0, 0, 1440, 1440), {"A"}, p, &tooSmall)), "A=0,0,1440,1440");
        QVERIFY(tooSmall.isEmpty());

        auto w = with(noGaps(), [](Params &p) {
            p.lone = "half-width";
            p.minSizes = minSize("A", QSizeF(800, 0));
        });
        Rects tooSmallW;
        QCOMPARE(dump(compute("master-stack", R(0, 0, 1440, 1000), {"A"}, w, &tooSmallW)), "A=0,0,1440,1000");
        QVERIFY(tooSmallW.isEmpty());

        // a minimum that fits the half keeps it
        auto fits = with(noGaps(), [](Params &p) {
            p.lone = "half-height";
            p.minSizes = minSize("A", QSizeF(0, 700));
        });
        QCOMPARE(dump(compute("master-stack", R(0, 0, 1440, 1440), {"A"}, fits)), "A=0,0,1440,720");

        // with outer gaps the half tile is 704 px high, so a 710 px minimum does not fit it
        auto g = with(gaps(), [](Params &p) {
            p.lone = "half-height";
            p.smartGaps = false;
            p.minSizes = minSize("A", QSizeF(0, 710));
        });
        QCOMPARE(dump(compute("master-stack", R(0, 0, 1440, 1440), {"A"}, g)), "A=8,8,1424,1424");
    }

    // ---- navigation ----

    void neighborFocusRightNothingToTheLeft()
    {
        const auto rects = compute("master-stack", LAND, {"A", "B", "C"}, gaps());
        QCOMPARE(neighbor(rects, "A", Dir::Right), "B");
        QCOMPARE(neighbor(rects, "A", Dir::Left), QString());
        QCOMPARE(neighbor(rects, "C", Dir::Up), "B");
        QCOMPARE(neighbor(rects, "C", Dir::Left), "A");
    }

    void neighborOnPortraitMasterStack()
    {
        const auto rects = compute("master-stack", PORT, {"A", "B", "C"}, gaps());
        QCOMPARE(neighbor(rects, "B", Dir::Up), "A");
        QCOMPARE(neighbor(rects, "B", Dir::Right), "C");
        QCOMPARE(neighbor(rects, "A", Dir::Down), "B");
    }

    void monocleCycleWraps()
    {
        QCOMPARE(cycle({"A", "B", "C"}, "A", Dir::Right), "B");
        QCOMPARE(cycle({"A", "B", "C"}, "A", Dir::Left), "C");
        QCOMPARE(cycle({"A"}, "A", Dir::Right), QString());
    }

    // ---- resizing ----

    void masterRatioFromDraggedMasterEdgeClamped()
    {
        QCOMPARE(masterRatioFromFrame(LAND, R(0, 0, 1400, 1000), true), 0.7);
        QCOMPARE(masterRatioFromFrame(LAND, R(1900, 0, 100, 1000), false), 0.9);
        QCOMPARE(masterRatioFromFrame(PORT, R(0, 600, 1000, 1400), false), 0.3);
    }

    void dwindleSplitRatioFromDraggedFrame()
    {
        auto d = dw(LAND, {"A", "B"});
        QCOMPARE(splitRatioFromFrame(d.tree.get(), "A", R(0, 0, 1200, 1000)), 0.6);
        QCOMPARE(splitRatioFromFrame(d.tree.get(), "B", R(800, 0, 1200, 1000)), 0.4);
    }

    void treeGrowRespectsSideAndLimits()
    {
        auto d = dw(LAND, {"A", "B"});
        treeGrow(d.tree.get(), "A", 0.05);
        QCOMPARE(d.tree->ratio, 0.55);
        treeGrow(d.tree.get(), "B", 0.05);
        QCOMPARE(d.tree->ratio, 0.5);
        for (int i = 0; i < 20; i++) {
            treeGrow(d.tree.get(), "A", 0.05);
        }
        QCOMPARE(d.tree->ratio, 0.9);
        QVERIFY(!treeGrow(d.tree.get(), "A", 0.05)); // at the limit: nothing changed
        QVERIFY(treeGrow(d.tree.get(), "B", 0.05));
    }

    // ---- half ----

    void halfWindowTakesTheLeftHalfTheOthersTileInTheRightHalf()
    {
        const auto out = compute("master-stack", LAND, {"A", "B", "C"}, with(noGaps(), [](Params &p) { p.half = Half{"B", Dir::Left}; }));
        QCOMPARE(at(out, "B"), R(0, 0, 1000, 1000));
        // rest is 1000x1000 (square = landscape): master A left 55%, C right
        QCOMPARE(at(out, "A"), R(1000, 0, 550, 1000));
        QCOMPARE(at(out, "C"), R(1550, 0, 450, 1000));
    }

    void halfBottomHalfOnPortraitAloneAndMonocleRest()
    {
        QCOMPARE(at(compute("dwindle", PORT, {"A"}, with(noGaps(), [](Params &p) { p.half = Half{"A", Dir::Down}; })), "A"), R(0, 1000, 1000, 1000));
        const auto m = compute("monocle", LAND, {"A", "B", "C"}, with(noGaps(), [](Params &p) { p.half = Half{"A", Dir::Right}; }));
        QCOMPARE(at(m, "A"), R(1000, 0, 1000, 1000));
        QCOMPARE(at(m, "B"), R(0, 0, 1000, 1000));
        QCOMPARE(at(m, "C"), at(m, "B"));
    }

    void halfWithGapsKeepsInnerGapBetweenTheHalves()
    {
        const auto out = compute("master-stack", LAND, {"A", "B"}, with(gaps(), [](Params &p) { p.half = Half{"A", Dir::Left}; }));
        const R a = at(out, "A"), b = at(out, "B");
        QCOMPARE(a.x(), 8);
        QCOMPARE(b.x() - (a.x() + a.width()), 8);
        QCOMPARE(LAND.width() - (b.x() + b.width()), 8);
    }

    void halfMovesItsEdgeForTheHalfWindowsMinimum()
    {
        // A is pinned to the left half but needs 600 of the 1000 px; B keeps its own 350
        auto p = with(noGaps(), [](Params &p) {
            p.half = Half{"A", Dir::Left};
            p.minSizes = {{"A", QSizeF(600, 0)}, {"B", QSizeF(350, 0)}};
        });
        Rects tooSmall;
        const auto out = compute("master-stack", R(0, 0, 1000, 1000), {"A", "B"}, p, &tooSmall);
        QCOMPARE(at(out, "A"), R(0, 0, 600, 1000));
        QCOMPARE(at(out, "B"), R(600, 0, 400, 1000));
        QVERIFY(tooSmall.isEmpty());
    }

    void halfFloatsTheLatestOtherWindowsBeforeReleasingThePin()
    {
        // A pinned left needs 600 of the 1000 px; B needs 500, so B floats and A keeps the pin
        auto p = with(noGaps(), [](Params &params) {
            params.half = Half{"A", Dir::Left};
            params.minSizes = {{"A", QSizeF(600, 0)}, {"B", QSizeF(500, 0)}};
        });
        Rects tooSmall;
        bool halfDropped = true;
        const auto out = compute("master-stack", R(0, 0, 1000, 1000), {"A", "B"}, p, &tooSmall, &halfDropped);
        QVERIFY(!halfDropped);
        QCOMPARE(dump(out), "A=0,0,600,1000");
        QCOMPARE(tooSmall.size(), 1);
        QCOMPARE(tooSmall.first().first, QString("B"));
    }

    void monocleWithAPinnedHalfStillChecksMinimumSizes()
    {
        // B pinned right needs 600 of 1000 px; A on the left needs 500: A floats, no overlap
        auto p = with(noGaps(), [](Params &params) {
            params.half = Half{"B", Dir::Right};
            params.minSizes = {{"A", QSizeF(500, 0)}, {"B", QSizeF(600, 0)}};
        });
        Rects tooSmall;
        bool halfDropped = true;
        const auto out = compute("monocle", R(0, 0, 1000, 1000), {"A", "B"}, p, &tooSmall, &halfDropped);
        QVERIFY(!halfDropped);
        QCOMPARE(dump(out), "B=400,0,600,1000");
        QCOMPARE(tooSmall.size(), 1);
        QCOMPARE(tooSmall.first().first, QString("A"));
    }

    void halfPinnedWindowIsNeverFloatedEvenWhenItIsLastInOrder()
    {
        // B pinned left needs 600; A is the latest window but floats first, never the half
        auto p = with(noGaps(), [](Params &params) {
            params.half = Half{"B", Dir::Left};
            params.minSizes = {{"A", QSizeF(500, 0)}, {"B", QSizeF(600, 0)}};
        });
        Rects tooSmall;
        bool halfDropped = true;
        const auto out = compute("master-stack", R(0, 0, 1000, 1000), {"A", "B"}, p, &tooSmall, &halfDropped);
        QVERIFY(!halfDropped);
        QCOMPARE(dump(out), "B=0,0,600,1000");
        QCOMPARE(tooSmall.size(), 1);
        QCOMPARE(tooSmall.first().first, QString("A"));
    }

    void halfReleasesThePinOnlyWhenItCannotFitAlone()
    {
        // A pinned left needs 1200 of a 1000 px area: even alone it cannot fit
        auto p = with(noGaps(), [](Params &params) {
            params.half = Half{"A", Dir::Left};
            params.minSizes = minSize("A", QSizeF(1200, 0));
        });
        bool halfDropped = false;
        compute("master-stack", R(0, 0, 1000, 1000), {"A", "B"}, p, nullptr, &halfDropped);
        QVERIFY(halfDropped);
    }

    void centeredSizeShrunkToFitTheArea()
    {
        // centered in the area, whole pixels
        QCOMPARE(centerIn(QSizeF(400, 300), LAND), R(800, 350, 400, 300));
        QCOMPARE(centerIn(QSizeF(401, 300), LAND), R(799, 350, 401, 300));
        QCOMPARE(centerIn(QSizeF(400, 300), R(2000, 0, 1000, 2000)), R(2300, 850, 400, 300));
        // larger than the area: shrunk to fit it
        QCOMPARE(centerIn(QSizeF(3000, 1200), LAND), R(0, 0, 2000, 1000));
        QCOMPARE(centerIn(QSizeF(2500, 300), LAND), R(0, 350, 2000, 300));
    }

    void dialogCenteredOverCallerAndKeptInsideTheScreen()
    {
        // centered over the caller, size kept, whole pixels
        QCOMPARE(centerOver(R(0, 0, 401, 300), R(1000, 200, 800, 600), LAND), R(1199, 350, 401, 300));
        // caller near the right and bottom edges: moved just inside
        QCOMPARE(centerOver(R(0, 0, 400, 300), R(1800, 900, 200, 100), LAND), R(1600, 700, 400, 300));
        // near the left and top edges, on a screen that does not start at 0,0
        QCOMPARE(centerOver(R(0, 0, 400, 300), R(2000, -100, 100, 100), R(2000, 0, 1000, 2000)), R(2000, 0, 400, 300));
        // larger than the screen: top-left corner stays visible
        QCOMPARE(centerOver(R(0, 0, 3000, 1200), R(500, 500, 100, 100), LAND), R(0, 0, 3000, 1200));
    }
};

QTEST_APPLESS_MAIN(TestLayout)
#include "test_layout.moc"
