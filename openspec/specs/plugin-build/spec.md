# plugin-build Specification

## Purpose

Defines how ultra-tiler is built, packaged and rebuilt against the installed KWin, and how a build that does not match the running KWin is kept from loading.

## Requirements

### Requirement: Build against the installed KWin
One documented command SHALL configure and build the plugin, its settings page and its tests against the KWin development files installed on the machine, and run the tests.

#### Scenario: Clean build
- **GIVEN** a checkout and the KWin 6.8.4 development files installed
- **WHEN** the user runs the documented build command
- **THEN** the plugin and settings page are built and all tests pass

### Requirement: Arch package
The repository SHALL contain a PKGBUILD that builds a pacman package from the working tree, so the plugin can be installed, upgraded and removed with pacman.

#### Scenario: Install with pacman
- **WHEN** the user builds the package and installs it with `pacman -U`
- **THEN** ultra-tiler appears in System Settings > Window Management > Desktop Effects

### Requirement: Rebuild script
The repository SHALL contain a non-interactive rebuild script for plasma-keeper. It SHALL build the package against the currently installed KWin, run the tests, print the path of the built package on success, and exit non-zero without producing a package when the build or tests fail. It SHALL NOT install anything or need root.

#### Scenario: KWin updated
- **GIVEN** KWin was updated
- **WHEN** plasma-keeper runs the rebuild script
- **THEN** it prints the new package path and exits 0

#### Scenario: KWin internals changed
- **GIVEN** a KWin update changed an internal API ultra-tiler uses
- **WHEN** plasma-keeper runs the rebuild script
- **THEN** it exits non-zero, prints the compiler error, and the installed package is unchanged

#### Scenario: Stage that failed is named
- **WHEN** the tests fail during a rebuild
- **THEN** the last line on stderr is `rebuild.sh: stopped at stage 2 of 3 (build and test); not reached: package`

### Requirement: Rebuild stages
The rebuild script SHALL write a numbered line to stderr as it starts each stage (check, build and test, package) and, when a stage fails, a last stderr line naming the stage it stopped at and the stages that did not run. Its stdout SHALL hold only the package path.

#### Scenario: Tests fail
- **WHEN** a test fails during the rebuild
- **THEN** the last stderr line is "rebuild.sh: stopped at stage 2 of 3 (build and test); not reached: package" and stdout is empty

### Requirement: Version guard
The plugin SHALL record the KWin version it was built against. When the running KWin version differs, the plugin SHALL decline to load, KWin SHALL keep running, and a log message SHALL name both versions and say to rebuild.

#### Scenario: Stale build after a Plasma update
- **GIVEN** the installed plugin was built against KWin 6.8.4
- **WHEN** KWin 6.8.5 starts
- **THEN** ultra-tiler does not load, windows stay where they are, and the journal says why: KWin's own message that the plugin was built for another version, or, when KWin's check lets it through, "ultra-tiler: built for KWin 6.8.4, running 6.8.5, rebuild needed"
