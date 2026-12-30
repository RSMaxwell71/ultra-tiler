#!/bin/bash
# Nested KWin for testing ultra-tiler without touching the host session.
# Headless, own D-Bus session, throwaway config, two outputs: Virtual-0 landscape 2560x1440
# and Virtual-1 portrait 1440x2560, like the host.
#   scripts/nested.sh start [kwin args]  start in the background with the effect enabled
#   scripts/nested.sh run <cmd...>       run a command inside it (its Wayland socket, D-Bus, config)
#   scripts/nested.sh shot <file.png>    screenshot of all outputs
#   scripts/nested.sh log                print KWin's log
#   scripts/nested.sh stop               stop it
# Before "start": UT_ENABLED=false starts with the effect disabled; UT_SEED=<dir> copies config
# files from <dir> into the throwaway config first; UT_PLUGINS=<dir> loads the plugins from there
# (e.g. packaging/arch/pkg/ultra-tiler/usr/lib/qt6/plugins, to test the packaged build).
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
dir=${XDG_RUNTIME_DIR:-/tmp}/ultra-tiler-nested
socket=wayland-ultra-tiler   # must differ from the state directory name

inside() { (. "$dir/env" && "$@"); }

help() { sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//'; }

case "${1:-}" in
-h | --help)
    help
    ;;
start)
    shift
    [ -f "$dir/pid" ] && kill -0 "$(cat "$dir/pid")" 2>/dev/null && { echo "already running; scripts/nested.sh stop" >&2; exit 1; }
    rm -rf "$dir"
    mkdir -p "$dir"/{config,data,cache,state}
    [ -n "${UT_SEED:-}" ] && cp -r "$UT_SEED"/. "$dir/config/"
    kwriteconfig6 --file "$dir/config/kwinrc" --group Plugins --key ultratilerEnabled "${UT_ENABLED:-true}"
    # visuals must come from ultra-tiler alone
    kwriteconfig6 --file "$dir/config/kwinrc" --group Plugins --key kwin4_effect_shapecornersEnabled false
    cat > "$dir/env" <<EOF
export XDG_CONFIG_HOME=$dir/config XDG_DATA_HOME=$dir/data XDG_CACHE_HOME=$dir/cache XDG_STATE_HOME=$dir/state
export QT_PLUGIN_PATH=${UT_PLUGINS:-$root/build/bin} WAYLAND_DISPLAY=$socket QT_QPA_PLATFORM=wayland
export QT_LOGGING_RULES="ultratiler.debug=true" QT_FORCE_STDERR_LOGGING=1   # log to the file, not the journal
export KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1
# no desktop portal: it cannot start in this session and only dumps core
export QT_NO_XDG_DESKTOP_PORTAL=1
unset DISPLAY
EOF
    (
        . "$dir/env"
        unset WAYLAND_DISPLAY QT_QPA_PLATFORM   # KWin itself must not connect to a compositor
        # shellcheck disable=SC2016
        exec dbus-run-session -- sh -c 'echo "export DBUS_SESSION_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS" >> "$0/env"; echo $$ > "$0/pid"; exec kwin_wayland "$@"' \
            "$dir" --virtual --width 2560 --height 1440 --output-count 2 --socket "$socket" --no-lockscreen "$@"
    ) > "$dir/log" 2>&1 &
    # ready when the compositor answers on its bus (the socket alone appears before xdg-shell does)
    for _ in $(seq 50); do [ -S "${XDG_RUNTIME_DIR}/$socket" ] && inside qdbus6 org.kde.KWin /KWin org.kde.KWin.currentDesktop >/dev/null 2>&1 && break; sleep 0.2; done
    [ -S "${XDG_RUNTIME_DIR}/$socket" ] || { echo "nested KWin did not start:" >&2; cat "$dir/log" >&2; exit 1; }
    inside kscreen-doctor output.Virtual-1.rotation.right output.Virtual-1.position.2560,0 >/dev/null
    echo "nested KWin running (log: $dir/log)"
    ;;
run)
    shift
    inside "$@"
    ;;
shot)
    inside spectacle --background --nonotify --fullscreen --output "$2"
    ;;
log)
    cat "$dir/log"
    ;;
stop)
    [ -f "$dir/pid" ] || exit 0
    pid=$(cat "$dir/pid")
    kill "$pid" 2>/dev/null || true
    while kill -0 "$pid" 2>/dev/null; do sleep 0.1; done   # the socket lock is held until it is gone
    rm -f "$dir/pid"
    ;;
*)
    help >&2
    exit 1
    ;;
esac
