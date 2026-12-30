#pragma once
// ultra-tiler-settings without a window: --apply-profile, --save-active, --show-active.

#include <QStringList>
#include <functional>

namespace Cli
{

inline constexpr int OPEN_WINDOW = -1; // no command-line action: the caller opens the window

// Runs a command-line action and returns its exit status, or OPEN_WINDOW. reload asks KWin to
// reload the effect; it is a parameter so tests need no D-Bus.
int run(const QStringList &args, QString &out, QString &err, const std::function<bool()> &reload);

// The real reload: D-Bus reconfigureEffect ultratiler (never restarts KWin).
bool reloadEffect();

}
