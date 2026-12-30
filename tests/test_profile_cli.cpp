// ultra-tiler-settings command line, against a temporary
// XDG_CONFIG_HOME; the KWin reload is a counter.
#include "app/cli.h"
#include "core/profile.h"

#include <KConfig>
#include <KConfigGroup>

#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

class TestProfileCli : public QObject
{
    Q_OBJECT

    QTemporaryDir m_home;
    int m_reloads = 0;
    QString m_out, m_err;

    int run(const QStringList &args)
    {
        m_out.clear();
        m_err.clear();
        return Cli::run(QStringList{"ultra-tiler-settings"} + args, m_out, m_err, [this] { ++m_reloads; return true; });
    }
    static KConfigGroup group(KConfig &c) { return c.group(QString::fromLatin1(Profile::GROUP)); }
    static void setLive(const Profile::Values &v, const QString &active)
    {
        KConfig c(QStringLiteral("kwinrc"));
        KConfigGroup g = group(c);
        Profile::writeLive(g, v, active);
    }
    static Profile::Values liveNow(QString *active = nullptr)
    {
        KConfig c(QStringLiteral("kwinrc"));
        if (active) {
            *active = group(c).readEntry(Profile::ACTIVE_KEY, QString());
        }
        return Profile::live(group(c));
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

    void applyProfileWritesValuesAndActiveName()
    {
        setLive({{"gapInner", "8"}}, QString());
        QVERIFY(Profile::save(Profile::defaultDir(), "gaming", {{"gapInner", "0"}, {"opacity", "100"}}));
        QCOMPARE(run({"--apply-profile", "gaming"}), 0);
        QString active;
        QCOMPARE(liveNow(&active), (Profile::Values{{"gapInner", "0"}, {"opacity", "100"}}));
        QCOMPARE(active, "gaming");
        QCOMPARE(m_reloads, 1);
    }

    void applyUnknownProfileChangesNothing()
    {
        setLive({{"gapInner", "8"}}, "work");
        QVERIFY(run({"--apply-profile", "nope"}) != 0);
        QVERIFY(m_err.contains("nope"));
        QString active;
        QCOMPARE(liveNow(&active), (Profile::Values{{"gapInner", "8"}}));
        QCOMPARE(active, "work");
        QCOMPARE(m_reloads, 0);
        QVERIFY(run({"--apply-profile", "../x"}) != 0);
    }

    void saveActiveFollowsTheLiveValuesWithoutReloading()
    {
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"opacity", "95"}}));
        setLive({{"opacity", "80"}}, "work");
        QCOMPARE(run({"--save-active"}), 0);
        QCOMPARE(*Profile::load(Profile::defaultDir(), "work"), (Profile::Values{{"opacity", "80"}}));
        QCOMPARE(m_reloads, 0);
    }

    void saveActiveWithNoneActiveCreatesDefault()
    {
        setLive({{"gapInner", "12"}}, QString());
        QCOMPARE(run({"--save-active"}), 0);
        QCOMPARE(*Profile::load(Profile::defaultDir(), "default"), (Profile::Values{{"gapInner", "12"}}));
        QString active;
        liveNow(&active);
        QCOMPARE(active, "default");
    }

    void showActiveSaysWhetherTheLiveValuesMatch()
    {
        QCOMPARE(run({"--show-active", "--json"}), 0);
        QCOMPARE(QJsonDocument::fromJson(m_out.toUtf8()).object(),
                 QJsonDocument::fromJson(R"({"name": null, "matches": false, "differs": []})").object());
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"opacity", "95"}}));
        setLive({{"opacity", "80"}}, "work");
        QCOMPARE(run({"--show-active", "--json"}), 0);
        QCOMPARE(QJsonDocument::fromJson(m_out.toUtf8()).object(),
                 QJsonDocument::fromJson(R"({"name": "work", "matches": false, "differs": ["opacity"]})").object());
        QCOMPARE(run({"--show-active"}), 0);
        QVERIFY(m_out.contains("work") && m_out.contains("opacity"));
        setLive({{"opacity", "95"}}, "work");
        run({"--show-active", "--json"});
        QCOMPARE(QJsonDocument::fromJson(m_out.toUtf8()).object().value("matches").toBool(), true);
    }

    void saveActiveWithNoneActiveNeverOverwritesAnExistingDefault()
    {
        QVERIFY(Profile::save(Profile::defaultDir(), "default", {{"gapInner", "4"}}));
        setLive({{"gapInner", "12"}}, QString());
        QCOMPARE(run({"--save-active"}), 0);
        QCOMPARE(Profile::load(Profile::defaultDir(), "default")->value("gapInner"), "4");
        QString active;
        liveNow(&active);
        QCOMPARE(active, "default-2");
    }

    void aProfileThatCannotBeReadIsRefused()
    {
        setLive({{"gapInner", "8"}}, "work");
        QDir().mkpath(Profile::defaultDir());
        QFile f(Profile::defaultDir() + "/broken.conf");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("gapInner=0\n"); // no [Effect-ultratiler] group
        f.close();
        QVERIFY(run({"--apply-profile", "broken"}) != 0);
        QCOMPARE(liveNow().value("gapInner"), "8");
    }

    void argumentsWithoutAnActionAreAnError()
    {
        QCOMPARE(run({"apply-profile", "work"}), 2);
        QCOMPARE(run({"--json"}), 2);
        QCOMPARE(run({"--apply-profile", "work", "--save-active"}), 2);
        QVERIFY(!m_err.isEmpty());
    }

    void aFailedReloadIsReported()
    {
        QVERIFY(Profile::save(Profile::defaultDir(), "work", {{"gapInner", "0"}}));
        QString out, err;
        QCOMPARE(Cli::run({"ultra-tiler-settings", "--apply-profile", "work"}, out, err, [] { return false; }), 1);
        QVERIFY(err.contains("reload"));
    }

    void noOptionMeansTheWindow()
    {
        QCOMPARE(run({}), Cli::OPEN_WINDOW);
    }
};

QTEST_GUILESS_MAIN(TestProfileCli)
#include "test_profile_cli.moc"
