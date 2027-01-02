// Port of tests/state.test.js.
#include "core/state.h"

#include <QTest>

using namespace State;
using Layout::Dir;

static const QString K1 = key("DP-2", "d1", "act");
static const QString K2 = key("DP-2", "d2", "act");
static const QString P = key("DP-1", "d1", "act");
static const QRectF AREA(0, 0, 1600, 1000);

static St setup(const QStringList &ids, const QString &k = K1)
{
    St st;
    for (const QString &id : ids) {
        tile(st, id, k);
    }
    return st;
}

static Layout::Rects dwindle(St &st, const QStringList &ids)
{
    Layout::Params p;
    p.tree = st.contexts[K1].tree.get();
    return Layout::compute("dwindle", AREA, ids, p);
}

static QStringList sortedLeaves(const Context &c)
{
    QStringList l = Layout::leaves(c.tree.get());
    l.sort();
    return l;
}

class TestState : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void desktopsKeepSeparateOrders()
    {
        St st = setup({"A", "B"});
        tile(st, "C", K2);
        QCOMPARE(visible(st, K1), (QStringList{"A", "B"}));
        QCOMPARE(visible(st, K2), (QStringList{"C"}));
    }

    void minimizeKeepsSlotAndRestoresToSamePosition()
    {
        St st = setup({"A", "B", "C"});
        detach(st, "B");
        QCOMPARE(visible(st, K1), (QStringList{"A", "C"}));
        reattach(st, "B");
        QCOMPARE(visible(st, K1), (QStringList{"A", "B", "C"}));
    }

    void restoreGoesToTheEndWhenTheOldSlotIsGone()
    {
        St st = setup({"A", "B", "C"});
        detach(st, "C");
        forget(st, "B");
        reattach(st, "C");
        QCOMPARE(visible(st, K1), (QStringList{"A", "C"}));
    }

    void dwindleTreeFollowsOrderChanges()
    {
        St st = setup({"A", "B", "C"});
        detach(st, "B");
        QCOMPARE(Layout::leaves(st.contexts[K1].tree.get()), (QStringList{"A", "C"}));
    }

    void dwindleRestoredWindowGetsItsOldTileBack()
    {
        St st = setup({"A", "B", "C"});
        const auto before = dwindle(st, {"A", "B", "C"});
        detach(st, "B");
        dwindle(st, {"A", "C"});
        reattach(st, "B");
        QCOMPARE(dwindle(st, {"A", "B", "C"}), before);
    }

    void rekeyAppendsToTheNewScreensOrder()
    {
        St st = setup({"A", "B"});
        tile(st, "X", P);
        rekey(st, "A", P);
        QCOMPARE(visible(st, K1), (QStringList{"B"}));
        QCOMPARE(visible(st, P), (QStringList{"X", "A"}));
    }

    // Screens that vanish and come back renamed can leave a window in stale orders, maximized
    // (detached) and filed under a gone screen: rekey must clean every order and file it anew.
    void rekeyCleansStaleOrdersAndRefilesADetachedWindow()
    {
        St st = setup({"A", "B"});
        insertAt(st, K2, "A"); // stale copy in another order
        detach(st, "A");
        QVERIFY(rekey(st, "A", P));
        QCOMPARE(visible(st, K1), (QStringList{"B"}));
        QCOMPARE(visible(st, K2), QStringList());
        QCOMPARE(st.contexts[K2].order, QStringList());
        reattach(st, "A");
        QCOMPARE(visible(st, P), (QStringList{"A"}));
    }

    void rekeyToTheSameScreenPutsAMissingTileBack()
    {
        St st = setup({"A", "B"});
        removeFrom(st, K1, "A"); // tiled, filed under K1, but in no order
        QVERIFY(rekey(st, "A", K1));
        QCOMPARE(visible(st, K1), (QStringList{"B", "A"}));
        QVERIFY(!rekey(st, "A", K1)); // nothing left to fix
    }

    void floatRemovesFromLayoutTileAppends()
    {
        St st = setup({"A", "B", "C"});
        setFloat(st, "B");
        QCOMPARE(visible(st, K1), (QStringList{"A", "C"}));
        tile(st, "B", K1);
        QCOMPARE(visible(st, K1), (QStringList{"A", "C", "B"}));
    }

    void autoFloatedWindowsAreRetiledButUserFloatedOnesAreNot()
    {
        St st = setup({"A"});
        setFloat(st, "B", true);
        QVERIFY(st.windows["B"].autoFloat);
        QVERIFY(retileAutoFloat(st, "B", K1));
        QCOMPARE(st.windows["B"].mode, Mode::Tile);
        QCOMPARE(visible(st, K1), (QStringList{"A", "B"}));

        setFloat(st, "C");
        QVERIFY(!st.windows["C"].autoFloat);
        QVERIFY(!retileAutoFloat(st, "C", K1));
        QCOMPARE(st.windows["C"].mode, Mode::Float);
        QCOMPARE(visible(st, K1), (QStringList{"A", "B"}));
    }

    void windowsFloatedForLackOfRoomComeBackWhenThereIsRoom()
    {
        St st = setup({"A"});
        setFloatNoRoom(st, "B");
        QCOMPARE(visible(st, K1), (QStringList{"A"}));
        QCOMPARE(st.windows["B"].mode, Mode::Float);
        QVERIFY(st.windows["B"].noRoom);
        QVERIFY(!st.windows["B"].autoFloat);

        QVERIFY(retileNoRoom(st, "B", K1));
        QCOMPARE(st.windows["B"].mode, Mode::Tile);
        QCOMPARE(visible(st, K1), (QStringList{"A", "B"}));
        QVERIFY(!st.windows["B"].noRoom);
    }

    void userFloatsAreNeverBroughtBackByNoRoomRetiling()
    {
        St st = setup({"A"});
        setFloat(st, "B");
        QVERIFY(!retileNoRoom(st, "B", K1));
        QCOMPARE(st.windows["B"].mode, Mode::Float);
        QCOMPARE(visible(st, K1), (QStringList{"A"}));

        // a no-room float that the user then leaves alone stays floating
        setFloatNoRoom(st, "C");
        QVERIFY(st.windows["C"].noRoom);
        setFloat(st, "C");
        QVERIFY(!st.windows["C"].noRoom);
        QVERIFY(!retileNoRoom(st, "C", K1));
        QCOMPARE(st.windows["C"].mode, Mode::Float);
    }

    void tiledMaximizedWindowsHaveNoMinimumForTheLayout()
    {
        St st = setup({"A", "B"});
        st.windows["A"].tiledMax = true;
        const QHash<QString, QSizeF> mins = layoutMinSizes(st, {{"A", QSizeF(2000, 2000)}, {"B", QSizeF(100, 100)}});
        QVERIFY(!mins.contains("A"));
        QCOMPARE(mins.value("B"), QSizeF(100, 100));

        // drawn over the whole area, it is never reported as not fitting
        Layout::Rects tooSmall;
        const auto rects = Layout::compute("master-stack", AREA, {"A", "B"}, {.minSizes = mins}, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QVERIFY(Layout::rectOf(rects, "A").has_value());
    }

    void aWindowWithoutAMinimumStillGetsAUsableTile()
    {
        const auto mins = layoutMinSizes(setup({"A", "B"}), {{"A", QSizeF(0, 0)}, {"B", QSizeF(502, 40)}});
        QCOMPARE(mins.value("A"), QSizeF(100, 100));
        QCOMPARE(mins.value("B"), QSizeF(502, 100));
    }

    void everyTileIsUsableWhenTheNeighboursNeedNearlyAll()
    {
        St st = setup({"A", "B"});
        Layout::Params p;
        p.tree = context(st, K1).tree.get();
        p.minSizes = layoutMinSizes(st, {{"A", QSizeF(0, 0)}, {"B", QSizeF(880, 40)}});
        Layout::Rects tooSmall;
        const auto rects = Layout::compute("dwindle", QRectF(0, 0, 1000, 500), {"A", "B"}, p, &tooSmall);
        QVERIFY(tooSmall.isEmpty());
        QVERIFY(Layout::rectOf(rects, "A")->width() >= 100);
    }

    void tilingClearsTheNoRoomMark()
    {
        St st = setup({"A"});
        setFloatNoRoom(st, "B");
        tile(st, "B", K1);
        QVERIFY(!st.windows["B"].noRoom);
    }

    void aNoRoomFloatTheUserTakesOverIsNeverRetiled()
    {
        St st = setup({"A"});
        setFloatNoRoom(st, "B");
        releaseNoRoom(st, "B"); // the user dragged, resized or toggled float on it
        QVERIFY(!st.windows["B"].noRoom);
        QVERIFY(!retileNoRoom(st, "B", K1));
        QCOMPARE(st.windows["B"].mode, Mode::Float);
        QCOMPARE(visible(st, K1), (QStringList{"A"}));
    }

    void swapExchangesOrderPositions()
    {
        St st = setup({"A", "B"});
        swap(st, K1, "A", "B");
        QCOMPARE(visible(st, K1), (QStringList{"B", "A"}));
    }

    void scratchpadSendTakeOutCloseWhileShown()
    {
        St st = setup({"A", "B"});
        scratchSend(st, "B");
        QCOMPARE(visible(st, K1), (QStringList{"A"}));
        QCOMPARE(st.scratch, (QStringList{"B"}));
        QCOMPARE(st.windows["B"].mode, Mode::Scratch);

        tile(st, "S", K1);
        scratchSend(st, "S");
        st.scratchShown = true;
        forget(st, "S");
        QCOMPARE(st.scratch, (QStringList{"B"}));
        QCOMPARE(visible(st, K1), (QStringList{"A"}));

        scratchTake(st, "B", P);
        QCOMPARE(st.scratch, QStringList());
        QCOMPARE(st.scratchShown, false);
        QCOMPARE(visible(st, P), (QStringList{"B"}));
    }

    void screenParamsSeededFromConfigAndReset()
    {
        St st;
        Config::Cfg cfg;
        cfg.masterRatio = 0.6;
        cfg.masterCount = 2;
        screen(st, "DP-1", cfg).masterRatio = 0.7;
        QCOMPARE(screen(st, "DP-1", cfg).masterRatio, 0.7);
        resetScreens(st);
        QCOMPARE(screen(st, "DP-1", cfg).masterRatio, 0.6);
        QCOMPARE(screen(st, "DP-1", cfg).masterCount, 2);
    }

    void moveOrderShiftsPastTheTargetDwindleSplitsTheTargetTile()
    {
        St st = setup({"A", "B", "C"});
        move(st, K1, "A", "B", Dir::Right);
        QCOMPARE(visible(st, K1), (QStringList{"B", "A", "C"}));
        move(st, K1, "C", "B", Dir::Left);
        QCOMPARE(visible(st, K1), (QStringList{"C", "B", "A"}));

        St st2 = setup({"A", "B", "C"});
        dwindle(st2, {"A", "B", "C"});
        move(st2, K1, "A", "C", Dir::Down); // A joins C's tile (bottom right), below it
        const auto r = dwindle(st2, {"A", "B", "C"});
        QCOMPARE(Layout::rectOf(r, "B"), QRectF(0, 0, 1600, 500));
        QCOMPARE(Layout::rectOf(r, "C"), QRectF(0, 500, 1600, 250));
        QCOMPARE(Layout::rectOf(r, "A"), QRectF(0, 750, 1600, 250));
    }

    void halfSetSameKeyReleasesOtherWindowTakesOverSwapClears()
    {
        St st = setup({"A", "B", "C"});
        Context &c = st.contexts[K1];
        setHalf(st, K1, "B", Dir::Left);
        QCOMPARE(c.half, (Layout::Half{"B", Dir::Left}));
        QCOMPARE(Layout::leaves(c.tree.get()), (QStringList{"A", "C"}));
        QCOMPARE(visible(st, K1), (QStringList{"A", "B", "C"}));
        setHalf(st, K1, "B", Dir::Right);
        QCOMPARE(c.half, (Layout::Half{"B", Dir::Right}));
        setHalf(st, K1, "B", Dir::Right);
        QVERIFY(!c.half);
        QCOMPARE(sortedLeaves(c), (QStringList{"A", "B", "C"}));
        setHalf(st, K1, "A", Dir::Up);
        setHalf(st, K1, "C", Dir::Down);
        QCOMPARE(c.half, (Layout::Half{"C", Dir::Down}));
        QCOMPARE(sortedLeaves(c), (QStringList{"A", "B"}));
        swap(st, K1, "C", "A");
        QVERIFY(!c.half);
        QCOMPARE(sortedLeaves(c), (QStringList{"A", "B", "C"}));
    }

    // ---- rows ----

    // A row opened after resizing adds its share on top: the floor is 10 % of the real total.
    void rowsFloorIsTenPercentOfTheCurrentTotal()
    {
        St st = setup({"A", "B"});
        QVERIFY(rowsGrow(st, K1, "A", 0.05)); // shares now set: 0.55, 0.45
        tile(st, "C", K1);                    // adds 1/3: total 4/3
        Context &c = st.contexts[K1];
        QCOMPARE(c.rows.size(), 3);
        for (int i = 0; i < 50; i++) {
            rowsGrow(st, K1, "A", 0.05);
        }
        double total = 0;
        for (double r : c.rows) {
            total += r;
        }
        QVERIFY(c.rows[1] / total >= 0.1 - 1e-9);
    }

    void rowsGrowChangesTwoAdjacentSharesAndKeepsTenPercent()
    {
        St st = setup({"A", "B", "C"});
        Context &c = st.contexts[K1];
        QVERIFY(rowsGrow(st, K1, "A", 0.05));
        QCOMPARE(c.rows.size(), 3);
        QVERIFY(std::abs(c.rows[0] - (1.0 / 3 + 0.05)) < 1e-12);
        QVERIFY(std::abs(c.rows[1] - (1.0 / 3 - 0.05)) < 1e-12);
        QVERIFY(std::abs(c.rows[2] - 1.0 / 3) < 1e-12);

        // the last row grows against the row above it
        QVERIFY(rowsGrow(st, K1, "C", 0.05));
        QVERIFY(std::abs(c.rows[2] - (1.0 / 3 + 0.05)) < 1e-12);
        QVERIFY(std::abs(c.rows[1] - (1.0 / 3 - 0.1)) < 1e-12);

        // no row ever goes below 10 % of the area's height
        for (int i = 0; i < 50; i++) {
            rowsGrow(st, K1, "A", 0.05);
        }
        QVERIFY(c.rows[1] >= 0.1 - 1e-9 && c.rows[1] <= 0.1 + 1e-9);
        for (int i = 0; i < 50; i++) {
            rowsGrow(st, K1, "A", -0.05);
        }
        QVERIFY(c.rows[0] >= 0.1 - 1e-9 && c.rows[0] <= 0.1 + 1e-9);
    }

    void rowsGrowIsPerContext()
    {
        St st = setup({"A", "B"});
        tile(st, "X", K2);
        tile(st, "Y", K2);
        QVERIFY(rowsGrow(st, K1, "A", 0.1));
        QCOMPARE(st.contexts[K1].rows.size(), 2);
        QVERIFY(st.contexts[K2].rows.isEmpty());
        QVERIFY(rowsGrow(st, K2, "Y", 0.1)); // last row grows against the row above
        QVERIFY(std::abs(st.contexts[K2].rows[1] - 0.6) < 1e-12);
    }

    void rowsSharesFollowTheOrderThroughANoRoomRetry()
    {
        St st = setup({"A", "B", "C"});
        Context &c = st.contexts[K1];
        c.rows = {0.5, 0.3, 0.2};
        setFloatNoRoom(st, "C");
        QVERIFY(c.rows == (QList<double>{0.5, 0.3}));
        QVERIFY(retileNoRoom(st, "C", K1));
        QVERIFY(c.rows == (QList<double>{0.5, 0.3, 0.2}));
        setFloatNoRoom(st, "C");
        QVERIFY(c.rows == (QList<double>{0.5, 0.3}));
    }

    void rowsSharesSurviveMinimizeAndRestore()
    {
        St st = setup({"A", "B", "C"});
        Context &c = st.contexts[K1];
        c.rows = {0.5, 0.3, 0.2};
        detach(st, "B");
        QVERIFY(c.rows == (QList<double>{0.5, 0.2}));
        reattach(st, "B");
        QVERIFY(c.rows == (QList<double>{0.5, 0.3, 0.2}));
    }

    void halfClearsWhenTheWindowLeavesTheLayout()
    {
        St st = setup({"A", "B"});
        setHalf(st, K1, "A", Dir::Left);
        detach(st, "A");
        QVERIFY(!st.contexts[K1].half);
    }
};

QTEST_APPLESS_MAIN(TestState)
#include "test_state.moc"
