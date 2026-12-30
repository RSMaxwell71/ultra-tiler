#!/bin/bash
# Test helper: invoke an ultra-tiler shortcut by name in the nested KWin, then print the tiler state.
#   scripts/ut-action.sh [ActionName ...]      e.g. scripts/ut-action.sh UltraTilerMoveNextScreen
case "${1:-}" in -h | --help) sed -n '2,3p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;; esac
cd "$(dirname "$0")/.." || exit 1
for action in "$@"; do
    scripts/nested.sh run qdbus6 org.kde.kglobalaccel /component/kwin org.kde.kglobalaccel.Component.invokeShortcut "$action" || exit 1
    sleep 0.3
done
sleep 0.3
scripts/nested.sh run qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.debug ultratiler ""
