// Profile names, files and diffs.
#include "core/profile.h"

#include <KConfig>
#include <KConfigGroup>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QXmlStreamReader>

// Every key the settings page's kcfg declares.
static QStringList kcfgKeys()
{
    QFile f(QStringLiteral(KCFG_FILE));
    f.open(QIODevice::ReadOnly);
    QXmlStreamReader xml(&f);
    QStringList keys;
    while (!xml.atEnd()) {
        if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == QLatin1String("entry")) {
            keys << xml.attributes().value("name").toString();
        }
    }
    return keys;
}

class TestProfile : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
    }

    void namesAreLettersDigitsSpaceDashUnderscore()
    {
        for (const QString &ok : {QStringLiteral("work"), QStringLiteral("Gaming 2"), QStringLiteral("a-b_c"), QString(64, 'x')}) {
            QVERIFY2(Profile::validName(ok), qPrintable(ok));
        }
        for (const QString &bad : {QString(), QStringLiteral("../x"), QStringLiteral("a/b"), QStringLiteral("."), QStringLiteral("a.conf"), QString(65, 'x'),
                                   QStringLiteral("tab\there")}) {
            QVERIFY2(!Profile::validName(bad), qPrintable(bad));
        }
    }

    void aProfileRoundTripsEveryKeyAndNeverStoresActiveProfile()
    {
        const QString dir = m_dir.filePath("profiles");
        Profile::Values v;
        int i = 0;
        for (const QString &k : kcfgKeys()) {
            v[k] = QStringLiteral("value %1, with comma").arg(i++);
        }
        QVERIFY(v.size() >= 23);
        v["activeProfile"] = "work";
        QVERIFY(Profile::save(dir, "work", v));
        const auto back = Profile::load(dir, "work");
        QVERIFY(back.has_value());
        v.remove("activeProfile");
        QCOMPARE(*back, v);
        QFile f(dir + "/work.conf");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!f.readAll().contains("activeProfile"));
        QVERIFY(!Profile::save(dir, "a/b", v)); // a refused name writes nothing
        QVERIFY(!QFile::exists(m_dir.filePath("a/b.conf")) && !QFile::exists(dir + "/a/b.conf"));
        QVERIFY(!Profile::load(dir, "nope").has_value());
        // all defaults: no keys, and still a profile
        QVERIFY(Profile::save(dir, "empty", {}));
        QVERIFY(Profile::names(dir).contains("empty"));
        QCOMPARE(*Profile::load(dir, "empty"), Profile::Values());
    }

    // Review: a profile that cannot be read is no profile, never "all defaults".
    void anUnreadableOrForeignFileIsNotAProfile()
    {
        const QString dir = m_dir.filePath("bad");
        QVERIFY(Profile::save(dir, "locked", {{"gapInner", "4"}}));
        QFile::setPermissions(dir + "/locked.conf", QFileDevice::Permissions());
        QVERIFY(!Profile::load(dir, "locked").has_value());
        QFile::setPermissions(dir + "/locked.conf", QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QFile f(dir + "/kwinrc-copy.conf");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[Plugins]\nultratilerEnabled=true\n");
        f.close();
        QVERIFY(!Profile::load(dir, "kwinrc-copy").has_value());
    }

    // Review: saving over a profile never deletes it first.
    void savingKeepsTheOldFileUntilTheNewOneIsWritten()
    {
        const QString dir = m_dir.filePath("ro");
        QVERIFY(Profile::save(dir, "work", {{"gapInner", "4"}}));
        QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::ExeOwner); // no writes
        QVERIFY(!Profile::save(dir, "work", {{"gapInner", "40"}}));
        QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QCOMPARE(Profile::load(dir, "work")->value("gapInner"), "4");
    }

    void freeNameNeverReusesAnExistingProfile()
    {
        const QString dir = m_dir.filePath("free");
        QCOMPARE(Profile::freeName(dir, "default"), "default");
        QVERIFY(Profile::save(dir, "default", {}));
        QCOMPARE(Profile::freeName(dir, "default"), "default-2");
    }

    void diffNamesChangedKeysAndMissingKeysMeanTheirDefault()
    {
        const Profile::Values work{{"gapInner", "8"}, {"opacity", "95"}};
        QVERIFY(Profile::diff(work, work).isEmpty());
        QVERIFY(Profile::diff({}, {{"opacity", "95"}}).isEmpty()); // 95 is the default
        QCOMPARE(Profile::diff({{"gapInner", "8"}, {"opacity", "80"}}, work), QStringList{"opacity"});
        QCOMPARE(Profile::diff({{"gapInner", "16"}, {"cornerRadius", "20"}}, work), (QStringList{"gapInner", "cornerRadius"}));
        QVERIFY(Profile::diff({{"activeProfile", "x"}}, {}).isEmpty());
    }

    void liveValuesComeFromTheGroupWithoutBookkeeping()
    {
        KConfig c(m_dir.filePath("kwinrc"), KConfig::SimpleConfig);
        KConfigGroup g = c.group(QStringLiteral("Effect-ultratiler"));
        g.writeEntry("gapInner", 16);
        g.writeEntry("activeProfile", "work");
        g.writeEntry("migratedFromScript", true);
        QCOMPARE(Profile::live(g), (Profile::Values{{"gapInner", "16"}}));
    }
};

QTEST_GUILESS_MAIN(TestProfile)
#include "test_profile.moc"
