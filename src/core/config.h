#pragma once
// Settings parsing and validation (port of config.js). No KWin or GUI dependency.

#include <QMap>
#include <QStringList>
#include <QVariant>
#include <functional>

namespace Config
{

// Index in this list is what the settings store for the default layouts.
extern const QStringList LAYOUTS;

struct Cfg {
    QString landscapeLayout = "dwindle";
    QString portraitLayout = "dwindle";
    QMap<QString, QString> overrides; // connector -> layout
    QMap<QString, QString> loneOverrides; // connector or "landscape"/"portrait" -> lone size ("full" when absent)
    double masterRatio = 0.55;
    int masterCount = 1;
    int gapInner = 8;
    int gapOuter = 8;
    bool smartGaps = false;
    bool borderless = true;
    QStringList floatList;
    QStringList centerList{"All shortcuts"};
    QStringList ignoreList;
    QStringList opaqueList{"steam", "steam_app_*", "haruna", "firefox", "google-chrome"}; // always drawn opaque
    // visuals
    int cornerRadius = 14;
    int borderWidth = 2;
    bool borderAccent = true;          // border in the color scheme's accent; else borderColor
    QString borderColor = "#3daee9";   // "#rrggbb"
    int shadowSize = 24;
    int shadowStrength = 50;           // 0..100
    int glowSize = 15;                 // focus glow outside the frame, 0 = none
    int glowStrength = 40;             // 0..100
    int opacity = 95;                  // window opacity in percent, 100 = off

    bool operator==(const Cfg &) const = default;
};

// read(key, fallback): the stored value, or fallback when the key is not set.
using Reader = std::function<QVariant(const QString &key, const QVariant &fallback)>;

// Invalid values are replaced by their defaults.
Cfg parse(const Reader &read, QStringList *invalid = nullptr); // invalid: keys whose stored value was refused

// The settings keys whose stored value is invalid (parse replaces it by its default, or drops an
// override entry), in settings order.
QStringList invalidKeys(const Reader &read);

// The settings keys (kcfg names) whose values differ, in settings order; empty when equal.
QStringList changedKeys(const Cfg &old, const Cfg &next);

// Layout for a screen: connector override, else the default for its orientation.
QString layoutFor(const Cfg &cfg, const QString &connector, bool portrait);

// Lone size for a screen: connector entry, else its orientation's entry, else "full".
QString loneFor(const Cfg &cfg, const QString &connector, bool portrait);

}
