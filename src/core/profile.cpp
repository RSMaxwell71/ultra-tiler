#include "profile.h"

#include "config.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QStandardPaths>

namespace Profile
{

static const QStringList BOOKKEEPING{QString::fromLatin1(ACTIVE_KEY), QStringLiteral("migratedFromScript")};

bool validName(const QString &name)
{
    static const QRegularExpression ok(QStringLiteral("^[\\p{L}\\p{N} _-]{1,64}$"));
    return ok.match(name).hasMatch() && name.trimmed() == name;
}

QString defaultDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/ultra-tiler/profiles");
}

static QString fileOf(const QString &dir, const QString &name)
{
    return dir + QLatin1Char('/') + name + QStringLiteral(".conf");
}

Values live(const KConfigGroup &group)
{
    Values out;
    for (const QString &k : group.keyList()) {
        if (!BOOKKEEPING.contains(k)) {
            out[k] = group.readEntry(k, QString());
        }
    }
    return out;
}

QStringList names(const QString &dir)
{
    QStringList out;
    for (const QFileInfo &f : QDir(dir).entryInfoList({QStringLiteral("*.conf")}, QDir::Files, QDir::Name)) {
        if (validName(f.completeBaseName())) {
            out << f.completeBaseName();
        }
    }
    return out;
}

QString freeName(const QString &dir, const QString &base)
{
    QString name = base;
    for (int n = 2; QFile::exists(fileOf(dir, name)); ++n) {
        name = QStringLiteral("%1-%2").arg(base).arg(n);
    }
    return name;
}

std::optional<Values> load(const QString &dir, const QString &name)
{
    const QFileInfo info(fileOf(dir, name));
    if (!validName(name) || !info.isFile() || !info.isReadable()) {
        return std::nullopt;
    }
    KConfig file(info.filePath(), KConfig::SimpleConfig);
    if (info.size() > 0 && !file.hasGroup(QString::fromLatin1(GROUP))) {
        return std::nullopt; // an empty file is the all-defaults profile; anything else must be ours
    }
    return live(file.group(QString::fromLatin1(GROUP)));
}

bool save(const QString &dir, const QString &name, const Values &values)
{
    if (!validName(name) || !QDir().mkpath(dir)) {
        return false;
    }
    // Replace the group in place: KConfig writes a new file and renames it over the old one, so a
    // failed write leaves the old profile intact.
    KConfig file(fileOf(dir, name), KConfig::SimpleConfig);
    file.deleteGroup(QString::fromLatin1(GROUP));
    KConfigGroup g = file.group(QString::fromLatin1(GROUP));
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        if (!BOOKKEEPING.contains(it.key())) {
            g.writeEntry(it.key(), it.value());
        }
    }
    if (!file.sync()) {
        return false;
    }
    QFile f(fileOf(dir, name)); // KConfig writes no file for an empty group: all defaults is a profile too
    if (values.isEmpty() && f.exists()) {
        return f.resize(0); // the group was deleted above but KConfig may keep the old bytes
    }
    return f.exists() || f.open(QIODevice::WriteOnly);
}

bool remove(const QString &dir, const QString &name)
{
    return validName(name) && QFile::remove(fileOf(dir, name));
}

bool rename(const QString &dir, const QString &from, const QString &to)
{
    return validName(from) && validName(to) && !QFile::exists(fileOf(dir, to)) && QFile::rename(fileOf(dir, from), fileOf(dir, to));
}

Config::Reader reader(const Values &values)
{
    return [values](const QString &key, const QVariant &fallback) {
        return values.contains(key) ? QVariant(values[key]) : fallback;
    };
}

QStringList diff(const Values &live, const Values &profile)
{
    return Config::changedKeys(Config::parse(reader(profile)), Config::parse(reader(live)));
}

bool setActive(KConfigGroup &group, const QString &name)
{
    if (name.isEmpty()) {
        group.deleteEntry(ACTIVE_KEY);
    } else {
        group.writeEntry(ACTIVE_KEY, name);
    }
    return group.sync();
}

bool writeLive(KConfigGroup &group, const Values &values, const QString &name)
{
    for (const QString &k : group.keyList()) {
        if (!BOOKKEEPING.contains(k)) {
            group.deleteEntry(k);
        }
    }
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        if (!BOOKKEEPING.contains(it.key())) {
            group.writeEntry(it.key(), it.value());
        }
    }
    return setActive(group, name);
}

}
