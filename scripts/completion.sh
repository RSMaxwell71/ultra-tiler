#!/bin/bash
# Print shell completion for the scripts in scripts/: nested.sh's subcommands and ut-action.sh's
# action names (read from the effect's source now, so a new shortcut shows up after a re-run).
#   source <(scripts/completion.sh bash)
#   scripts/completion.sh fish | source
set -euo pipefail
help() { sed -n '2,5p' "$0" | sed 's/^# \{0,1\}//'; }
src="$(dirname "$0")/../src/effect/ultratilereffect.cpp"
actions() {
    [ -r "$src" ] || { echo "completion.sh: $src not found" >&2; exit 1; }
    grep -o 'addAction("UltraTiler[A-Za-z]*",' "$src" | cut -d'"' -f2   # whole names, not "Move" + n
    for prefix in $(grep -o 'addAction("UltraTiler[A-Za-z]*" + n' "$src" | cut -d'"' -f2); do
        printf "$prefix%s\n" Left Right Up Down
    done
    for prefix in $(grep -o 'QStringLiteral("UltraTiler[A-Za-z]*%1")' "$src" | cut -d'"' -f2 | sed 's/%1$//'); do
        printf "$prefix%s\n" 1 2 3 4 5 6 7 8 9
    done
}
subs="start run shot log stop --help"
case "${1:-}" in
bash)
    cat <<BASH
# ultra-tiler scripts completion for bash
_ut_nested() { [ "\$COMP_CWORD" -eq 1 ] && COMPREPLY=(\$(compgen -W "$subs" -- "\${COMP_WORDS[1]}")); }
_ut_action() { COMPREPLY=(\$(compgen -W "$(actions | tr '\n' ' ')--help" -- "\${COMP_WORDS[COMP_CWORD]}")); }
complete -F _ut_nested nested.sh
complete -F _ut_action ut-action.sh
BASH
    ;;
fish)
    echo "# ultra-tiler scripts completion for fish"
    echo "complete -c nested.sh -f"
    echo "complete -p '*/nested.sh' -f"
    for s in start run shot log stop; do
        for c in "-c nested.sh" "-p '*/nested.sh'"; do
            echo "complete $c -n '__fish_is_first_arg' -a $s"
        done
    done
    for a in $(actions); do
        echo "complete -c ut-action.sh -f -a $a"
        echo "complete -p '*/ut-action.sh' -f -a $a"
    done
    ;;
-h | --help) help ;;
*) help >&2; exit 1 ;;
esac
