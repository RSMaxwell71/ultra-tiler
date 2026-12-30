#!/bin/bash
# Rebuild the ultra-tiler package against the installed KWin. For plasma-keeper, after a Plasma update.
# Builds from scratch and runs the tests. On success: prints the package path on stdout (the build
# log goes to stderr) and exits 0. On a build or test failure: the errors are on stderr, the exit
# code is non-zero and no package is left behind. Installs nothing and needs no root; install with
#   sudo pacman -U "$(scripts/rebuild.sh)"
# Stages, each announced on stderr; a failure ends with the stage it stopped at:
#   1 check            makepkg and the installed KWin's CMake config are there
#   2 build and test   a clean build, then the tests
#   3 package          the pacman package
#   scripts/rebuild.sh [-h|--help]
set -euo pipefail
help() { sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'; }
case "${1:-}" in
-h | --help) help; exit 0 ;;
'') ;;
*) help >&2; exit 1 ;;
esac
cd "$(dirname "$0")/../packaging/arch"

stages=("check" "build and test" "package")
at=0
stage() {
    at=$1
    echo "rebuild.sh: stage $at of ${#stages[@]}: ${stages[at - 1]}" >&2
}
stopped() {
    local rc=$?
    [ "$rc" -eq 0 ] || [ "$at" -eq 0 ] && return
    rm -f ./*.pkg.tar.*   # no package from a failed run
    local rest=("${stages[@]:at}")
    local IFS=,
    rest="${rest[*]}"
    echo "rebuild.sh: stopped at stage $at of ${#stages[@]} (${stages[at - 1]})${rest:+; not reached: ${rest//,/, }}" >&2
}
trap stopped EXIT

stage 1
command -v makepkg >/dev/null || { echo "rebuild.sh: makepkg not found" >&2; exit 1; }
kwin=${KWIN_CMAKE:-/usr/lib/cmake/KWin/KWinConfigVersion.cmake}
[ -f "$kwin" ] || { echo "rebuild.sh: $kwin not found: is kwin installed?" >&2; exit 1; }
rm -f ./*.pkg.tar.*   # a failed build must not leave an older package to pick up

stage 2
makepkg -f --cleanbuild --noconfirm --noarchive >&2

stage 3
makepkg -f --repackage --noconfirm >&2
makepkg --packagelist | grep -v -- '-debug-' | head -n 1
