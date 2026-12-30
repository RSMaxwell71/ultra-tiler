#pragma once
// The plugin's settings in kwinrc. KConfig only, no KWin, so it is testable with Qt Test.

#include "core/config.h"

class KConfig;
class KConfigGroup;

namespace Settings
{

inline constexpr char GROUP[] = "Effect-ultratiler";

// Invalid values fall back to their defaults (Config::parse).
Config::Cfg load(const KConfigGroup &group);

// Keys whose stored value is invalid (Config::invalidKeys), to warn about.
QStringList invalid(const KConfigGroup &group);

// One-time copy of the former script's settings: only when the plugin has none of its
// own and the script's exist. Returns true when it copied.
bool migrateFromScript(KConfig &config);

}
