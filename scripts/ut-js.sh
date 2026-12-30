#!/bin/bash
# Test helper: run KWin script JS inside the nested KWin (to minimize, maximize, move windows...),
# then print the tiler state. `win("kcalc")` finds a window by class substring.
#   scripts/ut-js.sh 'win("kcalc").minimized = true'
case "${1:-}" in -h | --help) sed -n '2,4p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;; esac
cd "$(dirname "$0")/.." || exit 1
f=$(mktemp --suffix=.js)
echo 'function win(c) { return workspace.windowList().find(w => String(w.resourceClass).includes(c)); }' > "$f"
echo "$1" >> "$f"
n=$(scripts/nested.sh run qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$f" "ut-test-$$") || exit 1
scripts/nested.sh run qdbus6 org.kde.KWin "/Scripting/Script$n" org.kde.kwin.Script.run
sleep 0.6
scripts/nested.sh run qdbus6 org.kde.KWin "/Scripting/Script$n" org.kde.kwin.Script.stop >/dev/null
rm -f "$f"
scripts/nested.sh run qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.debug ultratiler ""
