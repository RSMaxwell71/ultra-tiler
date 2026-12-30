#pragma once
// Named profiles of the [Effect-ultratiler] group.
// A profile file is a plain KConfig file with that one group, so it can be diffed or copied.

#include "config.h"

#include <QMap>
#include <QStringList>
#include <optional>

class KConfigGroup;

namespace Profile
{

using Values = QMap<QString, QString>; // key -> raw string, as stored in kwinrc

inline constexpr char GROUP[] = "Effect-ultratiler";
inline constexpr char ACTIVE_KEY[] = "activeProfile";

// 1-64 characters: letters, digits, space, '-', '_'. Nothing that can leave the profiles folder.
bool validName(const QString &name);

// ~/.config/ultra-tiler/profiles
QString defaultDir();

// The group's settings without bookkeeping keys (activeProfile, migratedFromScript).
Values live(const KConfigGroup &group);

QStringList names(const QString &dir);
// base, or base-2, base-3 ...: the first name with no profile file yet.
QString freeName(const QString &dir, const QString &base);
// nullopt when the file is missing, unreadable, or not a profile (no [Effect-ultratiler] group):
// never an empty "all defaults" profile by accident.
std::optional<Values> load(const QString &dir, const QString &name);
bool save(const QString &dir, const QString &name, const Values &values); // false for a bad name or write error
bool remove(const QString &dir, const QString &name);
bool rename(const QString &dir, const QString &from, const QString &to);

// Reads raw strings from values for Config::parse; a missing key gives parse's default.
Config::Reader reader(const Values &values);

// Write activeProfile (delete it when name is empty) and sync.
bool setActive(KConfigGroup &group, const QString &name);

// Settings keys whose values differ; a missing key counts as its default (Config::parse).
QStringList diff(const Values &live, const Values &profile);

// Replace the group's settings with values, set activeProfile to name (cleared when empty), sync.
bool writeLive(KConfigGroup &group, const Values &values, const QString &name);

}
