// Settings loading from a config file and the one-time migration from the script.
#include "effect/settings.h"

#include <KConfig>
#include <KConfigGroup>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QXmlStreamReader>

class TestSettings : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    int m_n = 0;

    // A fresh config file holding `lines`.
    std::unique_ptr<KConfig> config(const QByteArray &lines)
    {
        const QString path = m_dir.filePath(QStringLiteral("kwinrc%1").arg(m_n++));
        QFile f(path);
        f.open(QIODevice::WriteOnly);
        f.write(lines);
        f.close();
        return std::make_unique<KConfig>(path, KConfig::SimpleConfig);
    }

private Q_SLOTS:
    void emptyConfigGivesDefaults()
    {
        const auto c = config("");
        QVERIFY(Settings::load(c->group(Settings::GROUP)) == Config::Cfg());
    }

    void invalidValuesFallBackToDefaultsValidOnesApply()
    {
        const auto c = config("[Effect-ultratiler]\n"
                              "gapInner=-4\ngapOuter=16\nmasterRatio=2\nmasterCount=abc\n"
                              "cornerRadius=-5\nborderWidth=-1\nshadowSize=-3\nshadowStrength=500\n"
                              "screenOverrides=DP-2:monocle, HDMI-A-1:spiral\n"
                              "landscapeLayout=7\nportraitLayout=1\nsmartGaps=maybe\nborderless=false\nborderColor=garbage\n");
        const Config::Cfg cfg = Settings::load(c->group(Settings::GROUP)), d;
        QCOMPARE(cfg.gapInner, d.gapInner);
        QCOMPARE(cfg.gapOuter, 16);
        QCOMPARE(cfg.masterRatio, d.masterRatio);
        QCOMPARE(cfg.masterCount, d.masterCount);
        QCOMPARE(cfg.cornerRadius, 14);
        QCOMPARE(cfg.borderWidth, d.borderWidth);
        QCOMPARE(cfg.shadowSize, d.shadowSize);
        QCOMPARE(cfg.shadowStrength, d.shadowStrength);
        QCOMPARE(cfg.overrides, (QMap<QString, QString>{{"DP-2", "monocle"}}));
        QCOMPARE(cfg.landscapeLayout, d.landscapeLayout);
        QCOMPARE(cfg.portraitLayout, "master-stack");
        QCOMPARE(cfg.smartGaps, d.smartGaps);
        QCOMPARE(cfg.borderless, false);
        QCOMPARE(cfg.borderColor, d.borderColor);
    }

    void colorIsReadTheWayTheSettingsPageWritesIt()
    {
        const auto c = config("[Effect-ultratiler]\nborderAccent=false\nborderColor=255,128,0\n");
        const Config::Cfg cfg = Settings::load(c->group(Settings::GROUP));
        QCOMPARE(cfg.borderAccent, false);
        QCOMPARE(cfg.borderColor, "#ff8000");
    }

    void opacityAndOpaqueListAreReadFromKwinrc()
    {
        const auto c = config("[Effect-ultratiler]\nopacity=80\nopaqueList=dolphin, mpv\n");
        const Config::Cfg cfg = Settings::load(c->group(Settings::GROUP));
        QCOMPARE(cfg.opacity, 80);
        QCOMPARE(cfg.opaqueList, (QStringList{"dolphin", "mpv"}));
        QCOMPARE(Settings::load(config("[Effect-ultratiler]\nopacity=101\n")->group(Settings::GROUP)).opacity, 95);
    }

    // The settings page (kcfg) and the effect (Config::parse) must use the same keys.
    void kcfgHasExactlyTheKeysTheEffectReads()
    {
        QStringList read;
        Config::parse([&read](const QString &key, const QVariant &fallback) {
            read << key;
            return fallback;
        });
        QFile f(QStringLiteral(KCFG_FILE));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QStringList declared;
        for (QXmlStreamReader xml(&f); !xml.atEnd(); xml.readNext()) {
            if (xml.isStartElement() && xml.name() == QLatin1String("entry")) {
                declared << xml.attributes().value("name").toString();
            }
        }
        read.sort();
        declared.sort();
        QCOMPARE(declared, read);
    }

    // ---- migration from the script ----

    void scriptSettingsAreCopiedOnce()
    {
        const auto c = config("[Script-ultra-tiler]\ngapInner=10\nfloatList=kcalc\n");
        QVERIFY(Settings::migrateFromScript(*c));
        const Config::Cfg cfg = Settings::load(c->group(Settings::GROUP));
        QCOMPARE(cfg.gapInner, 10);
        QCOMPARE(cfg.floatList, (QStringList{"kcalc"}));

        // later changes to the script's group are not copied again
        c->group("Script-ultra-tiler").writeEntry("gapInner", 99);
        QVERIFY(!Settings::migrateFromScript(*c));
        QCOMPARE(Settings::load(c->group(Settings::GROUP)).gapInner, 10);

        // written to the file, not only held in memory
        KConfig again(c->name(), KConfig::SimpleConfig);
        QCOMPARE(Settings::load(again.group(Settings::GROUP)).gapInner, 10);
    }

    // Review: the settings app may write activeProfile before the effect ever ran.
    void anActiveProfileAloneDoesNotBlockTheCopy()
    {
        const auto c = config("[Effect-ultratiler]\nactiveProfile=default\n[Script-ultra-tiler]\ngapInner=10\n");
        QVERIFY(Settings::migrateFromScript(*c));
        QCOMPARE(Settings::load(c->group(Settings::GROUP)).gapInner, 10);
    }

    // Review: the window shows kcfg defaults, the tiler uses Config's: they must be the same.
    void kcfgDefaultsAreTheTilersDefaults()
    {
        QFile f(QStringLiteral(KCFG_FILE));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QXmlStreamReader xml(&f);
        QMap<QString, QString> defaults;
        QString key;
        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isStartElement() && xml.name() == QLatin1String("entry")) {
                key = xml.attributes().value("name").toString();
            } else if (xml.isStartElement() && xml.name() == QLatin1String("default")) {
                defaults[key] = xml.readElementText();
            }
        }
        const Config::Cfg fromKcfg = Config::parse([&defaults](const QString &k, const QVariant &fallback) {
            return defaults.contains(k) ? QVariant(defaults[k]) : fallback;
        });
        QVERIFY(!defaults.isEmpty());
        QCOMPARE(Config::changedKeys(Config::Cfg(), fromKcfg), QStringList());
    }

    void pluginSettingsAreNeverOverwritten()
    {
        const auto c = config("[Effect-ultratiler]\ngapInner=4\n[Script-ultra-tiler]\ngapInner=10\n");
        QVERIFY(!Settings::migrateFromScript(*c));
        QCOMPARE(Settings::load(c->group(Settings::GROUP)).gapInner, 4);
    }

    void nothingToMigrate()
    {
        const auto c = config("");
        QVERIFY(!Settings::migrateFromScript(*c));
        QVERIFY(c->group(Settings::GROUP).keyList().isEmpty());
    }

    // After a migration, resetting every setting to its default must not bring the script's values back.
    void resetAfterMigrationStaysReset()
    {
        const auto c = config("[Script-ultra-tiler]\ngapInner=10\n");
        QVERIFY(Settings::migrateFromScript(*c));
        c->group(Settings::GROUP).deleteEntry("gapInner");
        QVERIFY(!Settings::migrateFromScript(*c));
        QCOMPARE(Settings::load(c->group(Settings::GROUP)).gapInner, 8);
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "test_settings.moc"
