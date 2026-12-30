# developer-scripts Specification

## Purpose
Lets a developer find out what each script in `scripts/` does and how to call it, complete its arguments in bash or fish, and see where a rebuild stopped.

## Requirements

### Requirement: Script help
Every script in `scripts/` SHALL print what it does and its subcommands or arguments when run with `--help` or `-h`, and exit 0. A script with subcommands SHALL print the same text to stderr and exit 1 for an unknown or missing subcommand.

#### Scenario: Help for the nested KWin
- **WHEN** the user runs `scripts/nested.sh --help`
- **THEN** it lists start, run, shot, log and stop with one line each, and exits 0

#### Scenario: Unknown subcommand
- **WHEN** the user runs `scripts/nested.sh restart`
- **THEN** it prints the same list to stderr and exits 1

### Requirement: Shell completion
`scripts/completion.sh` SHALL print a completion script for bash or fish, named by its argument. The completion SHALL offer `nested.sh`'s subcommands and `ut-action.sh`'s action names, taken from the effect's source when the script is printed, whether the scripts are run as `scripts/nested.sh` or by another path.

#### Scenario: Complete a subcommand in fish
- **GIVEN** `scripts/completion.sh fish | source`
- **WHEN** the user types `scripts/nested.sh s` and presses Tab
- **THEN** fish offers shot, start and stop

#### Scenario: Complete an action
- **GIVEN** `source <(scripts/completion.sh bash)`
- **WHEN** the user types `scripts/ut-action.sh UltraTilerMoveN` and presses Tab
- **THEN** bash completes UltraTilerMoveNextScreen
