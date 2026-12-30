#include "settings.h"

#include "core/profile.h" // ACTIVE_KEY only (inline constant; no link to the profile library)

#include <KConfig>
#include <KConfigGroup>

namespace Settings
{

static Config::Reader reader(const KConfigGroup &group)
{
    // Raw strings: validation is Config::parse's job, and a typed read would turn garbage into 0.
    return [&group](const QString &key, const QVariant &fallback) -> QVariant {
        return group.hasKey(key) ? QVariant(group.readEntry(key, QString())) : fallback;
    };
}

Config::Cfg load(const KConfigGroup &group)
{
    return Config::parse(reader(group));
}

QStringList invalid(const KConfigGroup &group)
{
    return Config::invalidKeys(reader(group));
}

bool migrateFromScript(KConfig &config)
{
    KConfigGroup mine = config.group(GROUP);
    const KConfigGroup script = config.group(QStringLiteral("Script-ultra-tiler"));
    // activeProfile is written by the settings app, maybe before the effect ever ran: not a setting
    QStringList own = mine.keyList();
    own.removeAll(QString::fromLatin1(Profile::ACTIVE_KEY));
    if (!own.isEmpty() || script.keyList().isEmpty()) {
        return false;
    }
    for (const QString &key : script.keyList()) {
        mine.writeEntry(key, script.readEntry(key, QString()));
    }
    // Keeps the group non-empty when the user later resets everything to defaults, so this runs once.
    mine.writeEntry("migratedFromScript", true);
    config.sync();
    return true;
}

}
