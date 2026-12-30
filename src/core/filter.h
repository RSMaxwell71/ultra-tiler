#pragma once
// Window classification from plain window properties (port of filter.js).

#include "config.h"

#include <QSizeF>

namespace Filter
{

// Skip: special window, never tracked. Precedence: special > ignore list > center list > float list > auto-float > tile.
enum class Kind { Skip, Ignore, Center, Float, Tile };

struct WindowProps {
    bool specialWindow = false, popupWindow = false, normalWindow = false, dialog = false, utility = false;
    bool splash = false, transient = false, modal = false, resizeable = false, fullScreen = false;
    bool internal = false; // one of KWin's own windows (on-screen displays)
    QString resourceClass, caption;
    QSizeF minSize, maxSize;
};

// The decision and why, e.g. {Float, "floatList entry kcalc"} or {Float, "fixed size, opens over caller"}.
struct Decision {
    Kind kind;
    QString reason;
};
Decision decide(const WindowProps &w, const Config::Cfg &cfg);

Kind classify(const WindowProps &w, const Config::Cfg &cfg); // decide(w, cfg).kind

// Opens centered over its parent or the window focused before it: dialogs, modals, transients, and
// fixed-size or non-resizable windows (password prompts such as polkit's have no parent).
bool opensOverCaller(const WindowProps &w);

// Float, center, ignore and opaque lists match the same way: class case-insensitively (also the
// last part of a reverse-DNS class), title by case-sensitive substring.
bool matches(const QStringList &entries, const WindowProps &w);
// The entry that matched, or a null string.
QString matchedEntry(const QStringList &entries, const WindowProps &w);

}
