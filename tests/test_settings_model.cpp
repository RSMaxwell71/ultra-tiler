// The settings window's model: staging, apply, profiles.
#include "app/settingsmodel.h"
#include "core/profile.h"

#include <KConfig>
#include <KConfigGroup>

#include <QTemporaryDir>
#include <QTest>

class TestSettingsModel : public QObject
{
    Q_OBJECT

    QTemporaryDir m_home;
    int m_reloads = 0;

    std::unique_ptr<SettingsModel> model()
    {
        return std::make_unique<SettingsModel>(QStringLiteral(KCFG_FILE), Profile::defaultDir(), [this] { ++m_reloads; return true; });
    }
    static QString liveValue(const QString &key)
    {
        KConfig c(QStringLiteral("kwinrc"));
        return c.group(QString::fromLatin1(Profile::GROUP)).readEntry(key, QString());
    }
    static void setLive(const Profile::Values &v, const QString &active)
    {
        KConfig c(QStringLiteral("kwinrc"));
        KConfigGroup g = c.group(QString::fromLatin1(Profile::GROUP));
        Profile::writeLive(g, v, active);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_home.isValid()); // else XDG_CONFIG_HOME below would be empty: the real ~/.config
    }

    void init()
    {
        QDir(m_home.path()).removeRecursively();
        QDir().mkpath(m_home.path());
        qputenv("XDG_CONFIG_HOME", m_home.path().toUtf8());
        m_reloads = 0;
    }

    void firstStartSavesTheLiveValuesAsDefault()
    {
        setLive({{"gapInner", "12"}}, QString());
        auto m = model();
        QCOMPARE(m->activeProfile(), "default");
        QCOMPARE(Profile::load(Profile::defaultDir(), "default")->value("gapInner"), "12");
        QCOMPARE(m->staged().value("gapInner").toInt(), 12);
        QCOMPARE(m->staged().value("cornerRadius").toInt(), 14); // unset: the kcfg default
        QVERIFY(!m->dirty());
    }

    void twoEditsApplyTogetherWithOneReloadAndUpdateTheProfile()
    {
        auto m = model();
        m->set("gapInner", 16);
        m->set("cornerRadius", 20);
        QVERIFY(m->dirty());
        QCOMPARE(liveValue("gapInner"), QString()); // staged, not written
        QVERIFY(m->apply());
        QCOMPARE(liveValue("gapInner"), "16");
        QCOMPARE(liveValue("cornerRadius"), "20");
        QCOMPARE(m_reloads, 1);
        QCOMPARE(Profile::load(Profile::defaultDir(), "default")->value("cornerRadius"), "20");
        QVERIFY(!m->dirty() && m->modifiedKeys().isEmpty());
    }

    void discardDropsStagedEdits()
    {
        auto m = model();
        m->set("opacity", 50);
        m->discard();
        QCOMPARE(m->staged().value("opacity").toInt(), 95);
        QVERIFY(!m->dirty());
        QCOMPARE(m_reloads, 0);
    }

    void switchingStagesTheProfileAndApplyMakesItActive()
    {
        auto m = model();
        QVERIFY(Profile::save(Profile::defaultDir(), "gaming", {{"gapInner", "0"}}));
        m->refresh();
        m->selectProfile("gaming");
        QCOMPARE(m->staged().value("gapInner").toInt(), 0);
        QVERIFY(m->dirty());
        QVERIFY(m->apply());
        QCOMPARE(liveValue("gapInner"), "0");
        QCOMPARE(liveValue("activeProfile"), "gaming");
        QCOMPARE(m->activeProfile(), "gaming");
    }

    void revertGoesBackToTheProfile()
    {
        setLive({{"gapInner", "8"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        auto m = model();
        m->set("gapInner", 20);
        m->revert();
        QCOMPARE(m->staged().value("gapInner").toInt(), 8);
    }

    void deletingTheActiveProfileKeepsTheLiveSettings()
    {
        setLive({{"gapInner", "8"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        auto m = model();
        QVERIFY(m->deleteProfile("work"));
        QVERIFY(!QFile::exists(Profile::defaultDir() + "/work.conf"));
        QCOMPARE(liveValue("activeProfile"), QString());
        QCOMPARE(liveValue("gapInner"), "8");
        QCOMPARE(m->activeProfile(), QString());
    }

    void renamingTheActiveProfileFollowsIt()
    {
        setLive({{"gapInner", "8"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        auto m = model();
        QVERIFY(m->renameProfile("work", "office"));
        QCOMPARE(liveValue("activeProfile"), "office");
        QCOMPARE(m->profiles(), QStringList{"office"});
    }

    void badNamesAreRefused()
    {
        auto m = model();
        QVERIFY(!m->saveAs("a/b"));
        QVERIFY(!m->error().isEmpty());
        QVERIFY(!QFile::exists(Profile::defaultDir() + "/a"));
        QVERIFY(m->saveAs("Gaming 2"));
        QCOMPARE(m->pendingProfile(), "Gaming 2");
    }

    // Task 3.1: every kcfg key has a control in the window.
    void everyKeyIsReachableInTheWindow()
    {
        QFile f(QStringLiteral(QML_FILE));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString qml = QString::fromUtf8(f.readAll());
        QStringList missing;
        for (const QString &k : model()->keys()) {
            if (!qml.contains(QStringLiteral("key: \"%1\"").arg(k)) && !qml.contains(QStringLiteral("settings.set(\"%1\"").arg(k))) {
                missing << k;
            }
        }
        QVERIFY2(missing.isEmpty(), qPrintable("no control for: " + missing.join(", ")));
    }

    void anUnfinishedFirstStartIsFinished()
    {
        QVERIFY(Profile::save(Profile::defaultDir(), "default", {{"gapInner", "4"}}));
        setLive({{"gapInner", "4"}}, QString()); // saved, but never marked active
        auto m = model();
        QCOMPARE(m->activeProfile(), "default");
    }

    void anOutsideChangeMakesTheWindowDirty()
    {
        setLive({{"gapInner", "8"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        auto m = model();
        setLive({{"gapInner", "30"}}, "work");
        QVERIFY(m->dirty());
    }

    void applyWithNoActiveProfileNeverOverwritesDefault()
    {
        QVERIFY(Profile::save(Profile::defaultDir(), "default", {{"gapInner", "4"}}));
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        setLive({{"gapInner", "8"}}, "work");
        auto m = model();
        QVERIFY(m->deleteProfile("work"));
        m->set("gapInner", 20);
        QVERIFY(m->apply());
        QCOMPARE(Profile::load(Profile::defaultDir(), "default")->value("gapInner"), "4");
        QCOMPARE(m->activeProfile(), "default-2");
    }

    void saveAsRefusesAProfileMadeSinceTheWindowOpened()
    {
        auto m = model();
        QVERIFY(Profile::save(Profile::defaultDir(), "late", {{"gapInner", "2"}}));
        QVERIFY(!m->saveAs("late"));
        QCOMPARE(Profile::load(Profile::defaultDir(), "late")->value("gapInner"), "2");
    }

    void reloadShowsAnOutsideChangeAndKeepsEdits()
    {
        setLive({{"opacity", "95"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"opacity", "95"}}));
        auto m = model();
        m->set("gapInner", 16);
        setLive({{"opacity", "80"}}, "work");
        m->reload();
        QCOMPARE(m->modifiedKeys(), QStringList{"opacity"});
        QCOMPARE(m->staged().value("gapInner").toInt(), 16);
    }

    void saveAsAnExistingNameIsRefused()
    {
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        auto m = model();
        m->set("gapInner", 30);
        QVERIFY(!m->saveAs("work"));
        QCOMPARE(Profile::load(Profile::defaultDir(), "work")->value("gapInner"), "8");
    }

    void deletingOrRenamingAnotherProfileKeepsTheSelection()
    {
        setLive({{"gapInner", "8"}}, "work");
        for (const auto &[n, g] : {std::pair{"work", "8"}, {"gaming", "0"}, {"old", "3"}}) {
            QVERIFY(Profile::save(Profile::defaultDir(), n, {{"gapInner", g}}));
        }
        auto m = model();
        m->selectProfile("gaming");
        QVERIFY(m->deleteProfile("old"));
        QCOMPARE(m->pendingProfile(), "gaming");
        QVERIFY(m->renameProfile("work", "office"));
        QCOMPARE(m->pendingProfile(), "gaming");
        QVERIFY(m->apply());
        QCOMPARE(Profile::load(Profile::defaultDir(), "office")->value("gapInner"), "8"); // untouched
    }

    void deletingTheSelectedProfileDropsItsStagedValues()
    {
        setLive({{"gapInner", "8"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        QVERIFY(Profile::save(Profile::defaultDir(), "gaming", {{"gapInner", "0"}}));
        auto m = model();
        m->selectProfile("gaming");
        QVERIFY(m->deleteProfile("gaming"));
        QCOMPARE(m->pendingProfile(), "work");
        QCOMPARE(m->staged().value("gapInner").toInt(), 8);
        QVERIFY(!m->dirty());
    }

    void repickingTheSelectedProfileKeepsEdits()
    {
        setLive({{"gapInner", "8"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        auto m = model();
        m->set("gapInner", 16);
        m->selectProfile("work");
        QCOMPARE(m->staged().value("gapInner").toInt(), 16);
    }

    void applySavesTheProfileBeforeTouchingKwinrc()
    {
        setLive({{"gapInner", "8"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "8"}}));
        auto m = model();
        m->set("gapInner", 16);
        QFile::setPermissions(Profile::defaultDir(), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        QVERIFY(!m->apply());
        QFile::setPermissions(Profile::defaultDir(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QCOMPARE(liveValue("gapInner"), "8"); // nothing written when the profile could not be
        QVERIFY(!m->error().isEmpty());
    }

    void storedValuesShowAsTheTilerReadsThem()
    {
        setLive({{"gapInner", "12.0"}, {"gapOuter", "-5"}}, QString());
        auto m = model();
        QCOMPARE(m->staged().value("gapInner").toInt(), 12);
        QVERIFY(m->invalidKeys().contains("gapOuter"));
        QCOMPARE(m->staged().value("gapOuter").toInt(), 8); // the default the tiler uses
        QVERIFY(m->dirty()); // so Apply can write the valid value
    }

    void theScriptsSettingsAreMigratedBeforeTheFirstProfile()
    {
        {
            KConfig c(QStringLiteral("kwinrc"));
            c.group(QStringLiteral("Script-ultra-tiler")).writeEntry("gapInner", "20");
        }
        auto m = model();
        QCOMPARE(Profile::load(Profile::defaultDir(), "default")->value("gapInner"), "20");
        QCOMPARE(m->staged().value("gapInner").toInt(), 20);
    }

    void anOutsideChangeShowsAsModified()
    {
        setLive({{"opacity", "95"}}, "work");
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"opacity", "95"}}));
        auto m = model();
        QVERIFY(m->modifiedKeys().isEmpty());
        setLive({{"opacity", "80"}}, "work");
        m->refresh();
        QCOMPARE(m->modifiedKeys(), QStringList{"opacity"});
    }
};

QTEST_GUILESS_MAIN(TestSettingsModel)
#include "test_settings_model.moc"
