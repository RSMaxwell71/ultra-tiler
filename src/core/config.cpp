#include "config.h"

#include <QRegularExpression>
#include <cmath>
#include <optional>

namespace Config
{

const QStringList LAYOUTS{"dwindle", "master-stack", "monocle", "quarter", "rows"};

static const QStringList LONE_SIZES{"full", "half-height", "half-width"};

// Each helper returns nullopt for a value it refuses; parse then keeps the default.
static std::optional<QString> layoutAt(const QVariant &index)
{
    bool ok;
    const double i = index.toDouble(&ok);
    return ok && i == std::floor(i) && i >= 0 && i < LAYOUTS.size() ? std::optional(LAYOUTS[int(i)]) : std::nullopt;
}

static std::optional<double> num(const QVariant &value, const std::function<bool(double)> &valid)
{
    bool ok;
    const double n = value.toDouble(&ok);
    return ok && std::isfinite(n) && valid(n) ? std::optional(n) : std::nullopt;
}

// whole number in [min, max]
static std::function<std::optional<int>(const QVariant &)> whole(int min, int max = INT_MAX)
{
    return [=](const QVariant &value) -> std::optional<int> {
        const auto n = num(value, [=](double n) { return n == std::floor(n) && n >= min && n <= max; });
        return n ? std::optional(int(*n)) : std::nullopt;
    };
}

static QStringList list(const QVariant &value)
{
    QStringList out;
    for (const QString &s : value.toString().split(',')) {
        if (const QString t = s.trimmed(); !t.isEmpty()) {
            out << t;
        }
    }
    return out;
}

// "DP-2:monocle, HDMI-A-1:dwindle" -> {"DP-2": "monocle", ...}. Entries with a value outside `valid`
// are dropped; nullopt when any was, though the valid ones still apply (see parse).
static std::function<std::optional<QMap<QString, QString>>(const QVariant &)> overrides(const QStringList &valid, QMap<QString, QString> *kept)
{
    return [=](const QVariant &value) -> std::optional<QMap<QString, QString>> {
        QMap<QString, QString> out;
        bool dropped = false;
        for (const QString &entry : list(value)) {
            const int i = entry.lastIndexOf(':');
            const QString connector = i > 0 ? entry.left(i).trimmed() : QString(), v = entry.mid(i + 1).trimmed();
            if (!connector.isEmpty() && valid.contains(v)) {
                dropped = dropped || out.contains(connector); // a repeated connector: the last one wins
                out[connector] = v;
            } else {
                dropped = true;
            }
        }
        *kept = out;
        return dropped ? std::nullopt : std::optional(out);
    };
}

static std::optional<bool> boolean(const QVariant &value)
{
    const QString s = value.toString(); // a bool QVariant gives "true"/"false" too
    return s == "true" ? std::optional(true) : s == "false" ? std::optional(false) : std::nullopt;
}

// "#rrggbb", or "r,g,b" / "r,g,b,a" the way KConfig writes colors (alpha is ignored).
static std::optional<QString> color(const QVariant &value)
{
    static const QRegularExpression hex("^#[0-9a-f]{6}$");
    const QString s = value.toString().toLower();
    if (hex.match(s).hasMatch()) {
        return s;
    }
    const QStringList parts = s.split(',');
    if (parts.size() != 3 && parts.size() != 4) {
        return std::nullopt;
    }
    QString out = "#";
    for (int i = 0; i < 3; i++) {
        bool ok;
        const int v = parts[i].trimmed().toInt(&ok);
        if (!ok || v < 0 || v > 255) {
            return std::nullopt;
        }
        out += QString::number(v, 16).rightJustified(2, '0');
    }
    return out;
}

Cfg parse(const Reader &read, QStringList *invalid)
{
    Cfg c;
    // A stored value replaces the default when its helper accepts it; a refused, non-blank one is
    // listed in invalid. One list of keys and rules, for both parse and invalidKeys.
    const auto take = [&](const char *key, auto &field, const auto &helper) {
        const QVariant raw = read(QString::fromLatin1(key), QVariant());
        if (!raw.isValid()) {
            return;
        }
        if (const auto v = helper(raw)) {
            field = *v;
        } else if (invalid && !raw.toString().trimmed().isEmpty()) {
            *invalid << QString::fromLatin1(key);
        }
    };
    const auto lists = [](const QVariant &v) { return std::optional(list(v)); };
    QMap<QString, QString> keptOverrides, keptLone;
    take("landscapeLayout", c.landscapeLayout, layoutAt);
    take("portraitLayout", c.portraitLayout, layoutAt);
    take("screenOverrides", c.overrides, overrides(LAYOUTS, &keptOverrides));
    take("loneOverrides", c.loneOverrides, overrides(LONE_SIZES, &keptLone));
    c.overrides.insert(keptOverrides); // valid entries apply even when others were dropped
    c.loneOverrides.insert(keptLone);
    take("masterRatio", c.masterRatio, [](const QVariant &v) { return num(v, [](double n) { return n >= 0.1 && n <= 0.9; }); });
    take("masterCount", c.masterCount, whole(1));
    take("gapInner", c.gapInner, whole(0));
    take("gapOuter", c.gapOuter, whole(0));
    take("smartGaps", c.smartGaps, boolean);
    take("borderless", c.borderless, boolean);
    take("floatList", c.floatList, lists);
    take("centerList", c.centerList, lists);
    take("ignoreList", c.ignoreList, lists);
    take("opaqueList", c.opaqueList, lists);
    take("cornerRadius", c.cornerRadius, whole(0));
    take("borderWidth", c.borderWidth, whole(0));
    take("borderAccent", c.borderAccent, boolean);
    take("borderColor", c.borderColor, color);
    take("shadowSize", c.shadowSize, whole(0));
    take("shadowStrength", c.shadowStrength, whole(0, 100));
    take("glowSize", c.glowSize, whole(0));
    take("glowStrength", c.glowStrength, whole(0, 100));
    take("opacity", c.opacity, whole(10, 100));
    return c;
}

QStringList invalidKeys(const Reader &read)
{
    QStringList out;
    parse(read, &out);
    return out;
}

QStringList changedKeys(const Cfg &a, const Cfg &b)
{
    const std::pair<const char *, bool> fields[] = {
        {"landscapeLayout", a.landscapeLayout != b.landscapeLayout},
        {"portraitLayout", a.portraitLayout != b.portraitLayout},
        {"screenOverrides", a.overrides != b.overrides},
        {"loneOverrides", a.loneOverrides != b.loneOverrides},
        {"masterRatio", a.masterRatio != b.masterRatio},
        {"masterCount", a.masterCount != b.masterCount},
        {"gapInner", a.gapInner != b.gapInner},
        {"gapOuter", a.gapOuter != b.gapOuter},
        {"smartGaps", a.smartGaps != b.smartGaps},
        {"borderless", a.borderless != b.borderless},
        {"floatList", a.floatList != b.floatList},
        {"centerList", a.centerList != b.centerList},
        {"ignoreList", a.ignoreList != b.ignoreList},
        {"opaqueList", a.opaqueList != b.opaqueList},
        {"cornerRadius", a.cornerRadius != b.cornerRadius},
        {"borderWidth", a.borderWidth != b.borderWidth},
        {"borderAccent", a.borderAccent != b.borderAccent},
        {"borderColor", a.borderColor != b.borderColor},
        {"shadowSize", a.shadowSize != b.shadowSize},
        {"shadowStrength", a.shadowStrength != b.shadowStrength},
        {"glowSize", a.glowSize != b.glowSize},
        {"glowStrength", a.glowStrength != b.glowStrength},
        {"opacity", a.opacity != b.opacity},
    };
    QStringList out;
    for (const auto &[name, changed] : fields) {
        if (changed) {
            out << QString::fromLatin1(name);
        }
    }
    return out;
}

QString layoutFor(const Cfg &cfg, const QString &connector, bool portrait)
{
    if (const auto it = cfg.overrides.constFind(connector); it != cfg.overrides.constEnd()) {
        return *it;
    }
    return portrait ? cfg.portraitLayout : cfg.landscapeLayout;
}

QString loneFor(const Cfg &cfg, const QString &connector, bool portrait)
{
    for (const QString &key : {connector, QString(portrait ? "portrait" : "landscape")}) {
        if (const auto it = cfg.loneOverrides.constFind(key); it != cfg.loneOverrides.constEnd()) {
            return *it;
        }
    }
    return QStringLiteral("full");
}

}
