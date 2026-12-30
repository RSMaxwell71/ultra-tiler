#include "filter.h"

namespace Filter
{

bool matches(const QStringList &entries, const WindowProps &w)
{
    return !matchedEntry(entries, w).isNull();
}

QString matchedEntry(const QStringList &entries, const WindowProps &w)
{
    const QString cls = w.resourceClass.toLower();
    for (const QString &e : entries) {
        const QString entry = e.toLower();
        if (entry.endsWith('*')) { // class prefix, e.g. steam_app_* for every Steam game
            if (cls.startsWith(entry.chopped(1))) {
                return e;
            }
            continue;
        }
        // Wayland classes are often reverse-DNS ("org.kde.kcalc"): match the last segment too.
        if (entry == cls || cls.endsWith("." + entry) || w.caption.contains(e)) {
            return e;
        }
    }
    return QString();
}

static bool isSpecial(const WindowProps &w)
{
    // kwin_wayland: KWin's own windows (lock screen, overlays) report themselves as normal windows
    return w.specialWindow || w.popupWindow || w.resourceClass == "plasmashell" || w.resourceClass == "kwin_wayland"
        || !(w.normalWindow || w.dialog || w.utility);
}

// Why a window floats by itself; empty when it doesn't.
static QStringList autoFloatReasons(const WindowProps &w)
{
    const bool fixed = w.minSize.width() > 0 && w.minSize == w.maxSize;
    QStringList why;
    const std::pair<bool, const char *> causes[] = {{w.dialog, "dialog"}, {w.modal, "modal"},
        {w.transient, "transient"}, {w.utility, "utility"}, {w.splash, "splash"}, {fixed, "fixed size"},
        {!w.resizeable && !fixed, "not resizable"}};
    for (const auto &[on, text] : causes) {
        if (on) {
            why << QString::fromLatin1(text);
        }
    }
    return why;
}

bool opensOverCaller(const WindowProps &w)
{
    if (w.dialog || w.modal || w.transient) {
        return true;
    }
    // KWin reports a fullscreen window as not resizable: that says nothing about the app.
    const bool fixed = w.minSize.width() > 0 && w.minSize == w.maxSize;
    return !w.fullScreen && (!w.resizeable || fixed);
}

Decision decide(const WindowProps &w, const Config::Cfg &cfg)
{
    if (w.internal) {
        return {Kind::Skip, "KWin's own window"};
    }
    if (isSpecial(w)) {
        return {Kind::Skip, "special window"};
    }
    const struct {
        Kind kind;
        const QStringList &entries;
        const char *name;
    } lists[] = {{Kind::Ignore, cfg.ignoreList, "ignoreList"}, {Kind::Center, cfg.centerList, "centerList"}, {Kind::Float, cfg.floatList, "floatList"}};
    for (const auto &l : lists) { // precedence: ignore > center > float
        if (const QString entry = matchedEntry(l.entries, w); !entry.isNull()) {
            return {l.kind, QStringLiteral("%1 entry %2").arg(QLatin1String(l.name), entry)};
        }
    }
    QStringList why = autoFloatReasons(w);
    if (!why.isEmpty()) {
        if (opensOverCaller(w)) {
            why << "opens over caller";
        }
        return {Kind::Float, why.join(", ")};
    }
    return {Kind::Tile, "resizable normal window"};
}

Kind classify(const WindowProps &w, const Config::Cfg &cfg)
{
    return decide(w, cfg).kind;
}

}
