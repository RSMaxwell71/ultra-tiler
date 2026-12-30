// Port of tests/config.test.js, plus the visual settings.
#include "core/config.h"

#include <QTest>

// sizeof(Config::Cfg) when every field is covered by changedKeys (x86-64, Qt 6)
constexpr size_t CFG_SIZE = 248;

static Config::Reader reader(const QVariantMap &values)
{
    return [values](const QString &key, const QVariant &fallback) { return values.value(key, fallback); };
}

class TestConfig : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // Values parse() replaces by their default are named, so the effect can warn about them.
    void invalidKeysNameValuesReplacedByDefaults()
    {
        // a repeated connector is reported; the last entry still wins
        QCOMPARE(Config::invalidKeys(reader({{"screenOverrides", "DP-2:monocle, DP-2:dwindle"}})), QStringList{"screenOverrides"});
        QCOMPARE(Config::invalidKeys(reader({{"gapInner", 16}, {"smartGaps", "false"}, {"borderColor", "61,174,233"},
                                             {"screenOverrides", "DP-2:monocle"}, {"floatList", "kcalc"}})),
                 QStringList());
        QCOMPARE(Config::invalidKeys(reader({{"gapInner", -3}, {"smartGaps", "maybe"}, {"borderColor", "blue"},
                                             {"screenOverrides", "DP-2:monocle, DP-1:bogus"}, {"opacity", 5},
                                             {"landscapeLayout", 9}, {"masterRatio", 2}})),
                 (QStringList{"landscapeLayout", "screenOverrides", "masterRatio", "gapInner", "smartGaps", "borderColor", "opacity"}));
    }

    // Each settings key, changed alone, is named by changedKeys; equal configs name none.
    void changedKeysNamesEachChangedSetting()
    {
        const QVariantMap changed = {
            {"landscapeLayout", 2}, {"portraitLayout", 1}, {"screenOverrides", "DP-2:monocle"},
            {"loneOverrides", "portrait:half-height"}, {"masterRatio", 0.6}, {"masterCount", 2},
            {"gapInner", 16}, {"gapOuter", 4}, {"smartGaps", true}, {"borderless", false},
            {"floatList", "kcalc"}, {"centerList", "kcalc"}, {"ignoreList", "kcalc"}, {"opaqueList", "kcalc"},
            {"cornerRadius", 4}, {"borderWidth", 3}, {"borderAccent", false}, {"borderColor", "#112233"},
            {"shadowSize", 5}, {"shadowStrength", 10}, {"glowSize", 3}, {"glowStrength", 20}, {"opacity", 90},
        };
        const auto defaults = Config::parse(reader({}));
        QVERIFY(Config::changedKeys(defaults, defaults).isEmpty());
        for (auto it = changed.cbegin(); it != changed.cend(); ++it) {
            const auto next = Config::parse(reader({{it.key(), it.value()}}));
            QCOMPARE(Config::changedKeys(defaults, next), QStringList{it.key()});
        }
        QCOMPARE(Config::changedKeys(defaults, Config::parse(reader(changed))).size(), changed.size());
        // A new Cfg field changes its size: give it a kcfg name in changedKeys and a line above.
#if defined(__x86_64__)
        QCOMPARE(sizeof(Config::Cfg), size_t(CFG_SIZE));
#endif
    }

    void defaultsWhenNothingIsSet()
    {
        QVERIFY(Config::parse(reader({})) == Config::Cfg());
        const Config::Cfg d;
        QCOMPARE(d.landscapeLayout, "dwindle");
        QCOMPARE(d.portraitLayout, "dwindle");
        QCOMPARE(d.masterRatio, 0.55);
        QCOMPARE(d.masterCount, 1);
        QCOMPARE(d.gapInner, 8);
        QCOMPARE(d.gapOuter, 8);
        QVERIFY(!d.smartGaps && d.borderless && d.overrides.isEmpty() && d.floatList.isEmpty() && d.ignoreList.isEmpty());
        QCOMPARE(d.centerList, QStringList{"All shortcuts"});
        QCOMPARE(d.opaqueList, (QStringList{"steam", "steam_app_*", "haruna", "firefox", "google-chrome"}));
        QCOMPARE(d.opacity, 95);
        QCOMPARE(d.cornerRadius, 14);
        QCOMPARE(d.glowSize, 15);
        QCOMPARE(Config::parse(reader({{"glowSize", -1}})).glowSize, 15);
    }

    void invalidNumbersFallBackToDefaults()
    {
        const auto cfg = Config::parse(reader({{"gapInner", -4}, {"gapOuter", "x"}, {"masterRatio", 0.95}, {"masterCount", 0}}));
        QCOMPARE(cfg.gapInner, 8);
        QCOMPARE(cfg.gapOuter, 8);
        QCOMPARE(cfg.masterRatio, 0.55);
        QCOMPARE(cfg.masterCount, 1);
    }

    void validNumbersAndBooleansAreKept()
    {
        const auto cfg = Config::parse(reader({{"gapInner", 0}, {"gapOuter", 16}, {"masterRatio", 0.7}, {"masterCount", 2}, {"smartGaps", "false"}, {"borderless", false}}));
        QCOMPARE(cfg.gapInner, 0);
        QCOMPARE(cfg.gapOuter, 16);
        QCOMPARE(cfg.masterRatio, 0.7);
        QCOMPARE(cfg.masterCount, 2);
        QCOMPARE(cfg.smartGaps, false);
        QCOMPARE(cfg.borderless, false);
    }

    void badOverrideEntryIsIgnoredValidOneApplies()
    {
        const auto cfg = Config::parse(reader({{"screenOverrides", "DP-2:monocle, HDMI-A-1:spiral, junk"}}));
        QCOMPARE(cfg.overrides, (QMap<QString, QString>{{"DP-2", "monocle"}}));
    }

    void loneOverridesParseValidSizesAndDropUnknown()
    {
        const auto cfg = Config::parse(reader({{"loneOverrides", "DP-1:half-height, DP-2:half-width, HDMI-A-1:third, junk, DP-3:full"}}));
        QCOMPARE(cfg.loneOverrides, (QMap<QString, QString>{{"DP-1", "half-height"}, {"DP-2", "half-width"}, {"DP-3", "full"}}));
    }

    void loneOverridesKeepOrientationKeys()
    {
        const auto cfg = Config::parse(reader({{"loneOverrides", "portrait:half-height, landscape:half-width"}}));
        QCOMPARE(cfg.loneOverrides, (QMap<QString, QString>{{"landscape", "half-width"}, {"portrait", "half-height"}}));
    }

    void layoutIndexesMapToNamesOutOfRangeFallsBack()
    {
        const auto cfg = Config::parse(reader({{"landscapeLayout", 3}, {"portraitLayout", 9}}));
        QCOMPARE(cfg.landscapeLayout, "quarter");
        QCOMPARE(cfg.portraitLayout, "dwindle");
    }

    void rowsIsAppendedKeepingExistingLayoutIndexes()
    {
        QCOMPARE(Config::LAYOUTS, (QStringList{"dwindle", "master-stack", "monocle", "quarter", "rows"}));
        QCOMPARE(Config::parse(reader({{"landscapeLayout", 4}})).landscapeLayout, "rows");
        QCOMPARE(Config::parse(reader({{"screenOverrides", "DP-1:rows"}})).overrides, (QMap<QString, QString>{{"DP-1", "rows"}}));
    }

    void listsAreSplitAndTrimmed()
    {
        const auto cfg = Config::parse(reader({{"floatList", " kcalc , ,Steam"}, {"centerList", " All shortcuts "}, {"ignoreList", "steam_app_"}}));
        QCOMPARE(cfg.floatList, (QStringList{"kcalc", "Steam"}));
        QCOMPARE(cfg.centerList, (QStringList{"All shortcuts"}));
        QCOMPARE(cfg.ignoreList, (QStringList{"steam_app_"}));
    }

    // ---- window opacity (spec window-visuals: Window opacity) ----

    // The user's own settings are the defaults (change user-defaults).
    void defaultsAreTheUsersSettings()
    {
        const Config::Cfg d;
        QCOMPARE(d.landscapeLayout, "dwindle");
        QCOMPARE(d.portraitLayout, "dwindle");
        QCOMPARE(d.smartGaps, false);
        QCOMPARE(d.centerList, QStringList{"All shortcuts"});
        QCOMPARE(d.opaqueList, (QStringList{"steam", "steam_app_*", "haruna", "firefox", "google-chrome"}));
        QCOMPARE(d.opacity, 95);
        QCOMPARE(d.cornerRadius, 14);
        QCOMPARE(d.glowSize, 15);
        QVERIFY(Config::parse(reader({})) == d);
        const auto bad = Config::parse(reader({{"opacity", 5}, {"cornerRadius", -1}, {"glowSize", -1}, {"landscapeLayout", 9}}));
        QCOMPARE(bad.opacity, 95);
        QCOMPARE(bad.cornerRadius, 14);
        QCOMPARE(bad.glowSize, 15);
        QCOMPARE(bad.landscapeLayout, "dwindle");
    }

    void opacityIsAWholePercentageFrom10To100()
    {
        QCOMPARE(Config::parse(reader({{"opacity", "80"}})).opacity, 80);
        QCOMPARE(Config::parse(reader({{"opacity", 10}})).opacity, 10);
        QCOMPARE(Config::parse(reader({{"opacity", "100"}})).opacity, 100);
        for (const QVariant &bad : {QVariant(9), QVariant(101), QVariant(0), QVariant(-80), QVariant(80.5), QVariant("x"), QVariant("")}) {
            QCOMPARE(Config::parse(reader({{"opacity", bad}})).opacity, 95);
        }
    }

    void opaqueListIsSplitAndTrimmed()
    {
        QCOMPARE(Config::parse(reader({{"opaqueList", " dolphin , ,mpv"}})).opaqueList, (QStringList{"dolphin", "mpv"}));
    }

    void layoutForOverrideByConnectorElseOrientationDefault()
    {
        const auto cfg = Config::parse(reader({{"screenOverrides", "HDMI-A-1:monocle"}}));
        QCOMPARE(Config::layoutFor(cfg, "HDMI-A-1", false), "monocle");
        QCOMPARE(Config::layoutFor(cfg, "DP-2", false), "dwindle");
        QCOMPARE(Config::layoutFor(cfg, "DP-1", true), "dwindle");
    }

    void loneForConnectorThenOrientationThenFull()
    {
        const auto cfg = Config::parse(reader({{"loneOverrides", "portrait:half-height, DP-1:half-width"}}));
        QCOMPARE(Config::loneFor(cfg, "DP-1", true), "half-width"); // connector wins
        QCOMPARE(Config::loneFor(cfg, "DP-2", true), "half-height"); // orientation
        QCOMPARE(Config::loneFor(cfg, "DP-2", false), "full"); // neither
    }

    void equalsComparesParsedConfigs()
    {
        QVERIFY(Config::parse(reader({})) == Config::parse(reader({})));
        QVERIFY(!(Config::parse(reader({})) == Config::parse(reader({{"gapInner", 16}}))));
    }

    // ---- visual settings (spec tiler-configuration: Invalid settings) ----

    void visualDefaults()
    {
        const Config::Cfg d;
        QCOMPARE(d.cornerRadius, 14);
        QCOMPARE(d.borderWidth, 2);
        QCOMPARE(d.borderAccent, true);
        QCOMPARE(d.shadowSize, 24);
        QCOMPARE(d.shadowStrength, 50);
        QCOMPARE(d.glowSize, 15);
        QCOMPARE(d.glowStrength, 40);
    }

    void invalidVisualsFallBackToDefaults()
    {
        const auto cfg = Config::parse(reader({{"cornerRadius", -5}, {"borderWidth", -1}, {"shadowSize", -24}, {"shadowStrength", 101}, {"glowSize", -1}, {"glowStrength", 101}, {"borderColor", "orange-ish"}}));
        QVERIFY(cfg == Config::Cfg());
        QCOMPARE(Config::parse(reader({{"shadowStrength", -1}})).shadowStrength, 50);
        QCOMPARE(Config::parse(reader({{"cornerRadius", "x"}})).cornerRadius, 14);
    }

    void validVisualsAreKept()
    {
        // values as strings, the way they come out of kwinrc
        const auto cfg = Config::parse(reader({{"cornerRadius", "20"}, {"borderWidth", "0"}, {"shadowSize", "0"}, {"shadowStrength", "100"}, {"borderAccent", "false"}, {"borderColor", "#FF8000"}}));
        QCOMPARE(cfg.cornerRadius, 20);
        QCOMPARE(cfg.borderWidth, 0);
        QCOMPARE(cfg.shadowSize, 0);
        QCOMPARE(cfg.shadowStrength, 100);
        QCOMPARE(cfg.borderAccent, false);
        QCOMPARE(cfg.borderColor, "#ff8000");
        QCOMPARE(Config::parse(reader({{"shadowStrength", 0}})).shadowStrength, 0);
        const auto glow = Config::parse(reader({{"glowSize", "0"}, {"glowStrength", "100"}}));
        QCOMPARE(glow.glowSize, 0);
        QCOMPARE(glow.glowStrength, 100);
    }

    // KConfig writes colors as "r,g,b" (or "r,g,b,a")
    void colorInKConfigFormat()
    {
        QCOMPARE(Config::parse(reader({{"borderColor", "255,128,0"}})).borderColor, "#ff8000");
        QCOMPARE(Config::parse(reader({{"borderColor", "0, 10, 255, 255"}})).borderColor, "#000aff");
        const QString d = Config::Cfg().borderColor;
        QCOMPARE(Config::parse(reader({{"borderColor", "256,0,0"}})).borderColor, d);
        QCOMPARE(Config::parse(reader({{"borderColor", "1,2"}})).borderColor, d);
        QCOMPARE(Config::parse(reader({{"borderColor", "a,b,c"}})).borderColor, d);
    }
};

QTEST_APPLESS_MAIN(TestConfig)
#include "test_config.moc"
