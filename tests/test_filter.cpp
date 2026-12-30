// Port of tests/filter.test.js.
#include "core/filter.h"

#include <QTest>

using Filter::Kind;

static Config::Cfg cfg(const QVariantMap &values = {})
{
    return Config::parse([values](const QString &k, const QVariant &d) { return values.value(k, d); });
}

static Filter::WindowProps win()
{
    Filter::WindowProps w;
    w.normalWindow = true;
    w.resizeable = true;
    w.resourceClass = "org.kde.dolphin";
    w.caption = "Home";
    w.minSize = QSizeF(100, 100);
    w.maxSize = QSizeF(0, 0);
    return w;
}

// win() with some members changed
template<typename F>
static Filter::WindowProps win(F change)
{
    Filter::WindowProps w = win();
    change(w);
    return w;
}

class TestFilter : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // decide() gives the reason next to the kind classify() returns (one code path).
    void decisionsNameTheirReason()
    {
        const auto why = [](const Filter::WindowProps &w, const QVariantMap &c = {}) {
            const auto d = Filter::decide(w, cfg(c));
            return std::make_pair(d.kind, d.reason);
        };
        using P = std::pair<Kind, QString>;
        QCOMPARE(why(win(), {{"floatList", "kcalc"}}), P(Kind::Tile, "resizable normal window"));
        QCOMPARE(why(win([](auto &w) { w.resourceClass = "org.kde.kcalc"; }), {{"floatList", "kcalc"}}),
                 P(Kind::Float, "floatList entry kcalc"));
        QCOMPARE(why(win(), {{"ignoreList", "Home"}}), P(Kind::Ignore, "ignoreList entry Home"));
        QCOMPARE(why(win(), {{"centerList", "dolphin"}}), P(Kind::Center, "centerList entry dolphin"));
        QCOMPARE(why(win([](auto &w) { w.specialWindow = true; })), P(Kind::Skip, "special window"));
        QCOMPARE(why(win([](auto &w) { w.dialog = true; })), P(Kind::Float, "dialog, opens over caller"));
        QCOMPARE(why(win([](auto &w) { w.modal = true; })), P(Kind::Float, "modal, opens over caller"));
        QCOMPARE(why(win([](auto &w) { w.transient = true; })), P(Kind::Float, "transient, opens over caller"));
        QCOMPARE(why(win([](auto &w) { w.minSize = w.maxSize = QSizeF(630, 200); })),
                 P(Kind::Float, "fixed size, opens over caller"));
        QCOMPARE(why(win([](auto &w) { w.resizeable = false; })), P(Kind::Float, "not resizable, opens over caller"));
        QCOMPARE(why(win([](auto &w) { w.utility = true; })), P(Kind::Float, "utility"));
    }

    // Password prompts (polkit) are fixed-size windows with no parent, not dialogs.
    void dialogsAndFixedSizeWindowsOpenOverTheirCaller()
    {
        QVERIFY(Filter::opensOverCaller(win([](auto &w) { w.dialog = true; })));
        QVERIFY(Filter::opensOverCaller(win([](auto &w) { w.modal = true; })));
        QVERIFY(Filter::opensOverCaller(win([](auto &w) { w.transient = true; })));
        QVERIFY(Filter::opensOverCaller(win([](auto &w) { w.resizeable = false; })));
        QVERIFY(Filter::opensOverCaller(win([](auto &w) { w.minSize = w.maxSize = QSizeF(630, 200); })));
        QVERIFY(!Filter::opensOverCaller(win()));
        QVERIFY(!Filter::opensOverCaller(win([](auto &w) { w.utility = true; })));
        QVERIFY(!Filter::opensOverCaller(win([](auto &w) { w.splash = true; })));
        // KWin reports a fullscreen window as not resizable: a game opening fullscreen stays put.
        QVERIFY(!Filter::opensOverCaller(win([](auto &w) { w.fullScreen = true; w.resizeable = false; })));
        QVERIFY(Filter::opensOverCaller(win([](auto &w) { w.fullScreen = true; w.dialog = true; })));
    }

    void normalResizableWindowIsTiled()
    {
        QCOMPARE(Filter::classify(win(), cfg()), Kind::Tile);
    }

    void panelsNotificationsOsdsAndPlasmashellAreSkipped()
    {
        QCOMPARE(Filter::classify(win([](auto &w) { w.specialWindow = true; }), cfg()), Kind::Skip);
        QCOMPARE(Filter::classify(win([](auto &w) { w.popupWindow = true; }), cfg()), Kind::Skip);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "plasmashell"; }), cfg()), Kind::Skip);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "kwin_wayland"; }), cfg()), Kind::Skip);
        QCOMPARE(Filter::classify(win([](auto &w) { w.normalWindow = false; }), cfg()), Kind::Skip);
        // KWin's own windows, such as the desktop-change on-screen display: no class, normal type
        const auto osd = Filter::decide(win([](auto &w) { w.internal = true; w.resourceClass.clear(); }), cfg());
        QCOMPARE(std::make_pair(osd.kind, osd.reason), std::make_pair(Kind::Skip, QStringLiteral("KWin's own window")));
    }

    void dialogsTransientsUtilitySplashFloat()
    {
        QCOMPARE(Filter::classify(win([](auto &w) { w.dialog = true; w.normalWindow = false; }), cfg()), Kind::Float);
        QCOMPARE(Filter::classify(win([](auto &w) { w.transient = true; }), cfg()), Kind::Float);
        QCOMPARE(Filter::classify(win([](auto &w) { w.utility = true; w.normalWindow = false; }), cfg()), Kind::Float);
        QCOMPARE(Filter::classify(win([](auto &w) { w.modal = true; }), cfg()), Kind::Float);
    }

    void fixedSizeAndNonResizableWindowsFloat()
    {
        QCOMPARE(Filter::classify(win([](auto &w) { w.minSize = w.maxSize = QSizeF(300, 200); }), cfg()), Kind::Float);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resizeable = false; }), cfg()), Kind::Float);
    }

    void floatListMatchesClassCaseInsensitively()
    {
        const auto c = cfg({{"floatList", "kcalc"}});
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "org.kde.kcalc"; }), c), Kind::Float);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "org.kde.notkcalc"; }), c), Kind::Tile);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "KCalc"; }), c), Kind::Float);
    }

    void ignoreListMatchesTitleSubstringCaseSensitively()
    {
        const auto c = cfg({{"ignoreList", "steam_app_"}});
        QCOMPARE(Filter::classify(win([](auto &w) { w.caption = "steam_app_1234"; }), c), Kind::Ignore);
        QCOMPARE(Filter::classify(win([](auto &w) { w.caption = "STEAM_APP_1234"; }), c), Kind::Tile);
    }

    void ignoreBeatsFloatListFloatListBeatsAutoFloat()
    {
        const auto both = cfg({{"ignoreList", "kcalc"}, {"floatList", "kcalc"}});
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "kcalc"; }), both), Kind::Ignore);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "kcalc"; w.dialog = true; }), cfg({{"floatList", "kcalc"}})), Kind::Float);
    }

    void centerListMatchesLikeFloatList()
    {
        const auto c = cfg({{"centerList", "All shortcuts"}});
        QCOMPARE(Filter::classify(win([](auto &w) { w.caption = "All shortcuts"; }), c), Kind::Center);
        QCOMPARE(Filter::classify(win([](auto &w) { w.caption = "all shortcuts"; }), c), Kind::Tile);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "org.kde.all shortcuts"; }), c), Kind::Center);
    }

    // Steam games are steam_app_<id>: an entry ending in * matches a class prefix, never a title.
    void starEntryMatchesAClassPrefix()
    {
        const QStringList list{"steam_app_*"};
        QVERIFY(Filter::matches(list, win([](auto &w) { w.resourceClass = "steam_app_1245620"; })));
        QVERIFY(Filter::matches(list, win([](auto &w) { w.resourceClass = "Steam_App_9"; })));
        QVERIFY(!Filter::matches(list, win([](auto &w) { w.resourceClass = "steam"; })));
        QVERIFY(!Filter::matches(list, win([](auto &w) { w.caption = "steam_app_ notes"; })));
    }

    // The opaque list is not a classification: it only decides how ultra-tiler draws a managed window.
    void opaqueListMatchesLikeTheFloatList()
    {
        const auto c = cfg({{"opaqueList", "kcalc, Picture-in-Picture"}});
        QVERIFY(Filter::matches(c.opaqueList, win([](auto &w) { w.resourceClass = "org.kde.kcalc"; })));
        QVERIFY(Filter::matches(c.opaqueList, win([](auto &w) { w.resourceClass = "KCalc"; })));
        QVERIFY(Filter::matches(c.opaqueList, win([](auto &w) { w.caption = "Picture-in-Picture"; })));
        QVERIFY(!Filter::matches(c.opaqueList, win([](auto &w) { w.resourceClass = "org.kde.notkcalc"; })));
        QVERIFY(!Filter::matches(c.opaqueList, win([](auto &w) { w.caption = "picture-in-picture"; })));
        QVERIFY(!Filter::matches({}, win()));
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "org.kde.kcalc"; }), c), Kind::Tile);
    }

    void ignoreBeatsCenterCenterBeatsFloatAndAutoFloat()
    {
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "kcalc"; }), cfg({{"ignoreList", "kcalc"}, {"centerList", "kcalc"}})), Kind::Ignore);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "kcalc"; }), cfg({{"floatList", "kcalc"}, {"centerList", "kcalc"}})), Kind::Center);
        QCOMPARE(Filter::classify(win([](auto &w) { w.resourceClass = "kcalc"; w.dialog = true; }), cfg({{"centerList", "kcalc"}})), Kind::Center);
    }
};

QTEST_APPLESS_MAIN(TestFilter)
#include "test_filter.moc"
