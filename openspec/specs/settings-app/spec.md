# settings-app Specification

## Purpose
Lets the user change every ultra-tiler setting in one window with staged Apply, keep named profiles of settings, and apply or check them from the command line (as plasma-keeper does).

## Requirements

### Requirement: Settings window
ultra-tiler SHALL install an app `ultra-tiler-settings` with a desktop entry. It SHALL open its own window, drawn with the user's Plasma theme colors and fonts, with a layout made for ultra-tiler (not a System Settings page). The window SHALL let the user change every key in `[Effect-ultratiler]`, grouped by topic: layouts, gaps and sizes, window lists, appearance.

#### Scenario: Open from the launcher
- **WHEN** the user starts "ultra-tiler settings" from the application launcher
- **THEN** a window opens that shows the current value of every ultra-tiler setting

#### Scenario: Follows the Plasma theme
- **GIVEN** a dark Plasma color scheme
- **WHEN** the app opens
- **THEN** it uses the dark scheme's colors

### Requirement: Staged apply
Edits in the window SHALL stay staged until the user clicks Apply. Apply SHALL write all staged values to `[Effect-ultratiler]` in kwinrc at once and ask KWin over D-Bus to reload the ultra-tiler effect. It SHALL NOT restart KWin. Discard SHALL drop all staged edits. Closing the window with staged edits SHALL ask whether to apply or discard them.

#### Scenario: Two edits, one apply
- **WHEN** the user changes inner gap and corner radius and clicks Apply
- **THEN** both values are written together and the windows re-tile and redraw once

#### Scenario: Discard
- **WHEN** the user changes the opacity and clicks Discard
- **THEN** kwinrc is unchanged and the window shows the live value again

#### Scenario: Stored value refused
- **GIVEN** kwinrc holds outer gap -5, which the tiler refuses
- **WHEN** the window opens
- **THEN** it shows the default 8 that the tiler uses, and Apply is enabled and writes 8

### Requirement: Named profiles
A profile SHALL be the whole `[Effect-ultratiler]` group, stored as `~/.config/ultra-tiler/profiles/<name>.conf`. The app SHALL let the user save the current values as a new profile, switch to a profile (which stages its values), rename and delete profiles, and revert the staged values to the profile shown in the picker (the active one unless another is selected). Save as and rename SHALL refuse a name that already exists.

#### Scenario: Save and switch
- **GIVEN** profiles "work" (gap 8) and "gaming" (gap 0)
- **WHEN** the user selects "gaming" and clicks Apply
- **THEN** kwinrc has gap 0 and `activeProfile=gaming`

#### Scenario: Revert
- **GIVEN** the active profile "work" with gap 8
- **WHEN** the user stages gap 20 and clicks Revert
- **THEN** the staged gap is 8 again

#### Scenario: Delete the active profile
- **WHEN** the user deletes the active profile
- **THEN** the profile file is removed, `activeProfile` is cleared and the live settings are unchanged

### Requirement: Active profile
The name of the profile last applied SHALL be stored as `activeProfile` in `[Effect-ultratiler]`. `activeProfile` SHALL NOT be stored inside profile files.

#### Scenario: Apply records the name
- **WHEN** the user applies profile "work"
- **THEN** kwinrc has `activeProfile=work` and `work.conf` has no `activeProfile` key

### Requirement: Profile names
Profile names SHALL be 1-64 characters from letters, digits, space, `-` and `_`, with no space at either end. Other names SHALL be refused, so a name can never point outside the profiles folder.

#### Scenario: Name refused
- **WHEN** the user saves a profile named `a/b`
- **THEN** the app refuses the name and writes no file

### Requirement: Modified indicator
The app SHALL show when the live `[Effect-ultratiler]` values differ from the active profile, and list the keys that differ.

#### Scenario: Changed outside the app
- **GIVEN** active profile "work" with opacity 95
- **WHEN** another program sets opacity to 80, and the window is opened or comes back into focus
- **THEN** the app shows the profile as modified, with `opacity` listed

### Requirement: Apply a profile from the command line
`ultra-tiler-settings --apply-profile <name>` SHALL write the profile's values to `[Effect-ultratiler]`, set `activeProfile`, ask KWin to reload the effect and exit without opening a window. It SHALL exit with status 0 on success and a non-zero status with a message on standard error when the profile does not exist or cannot be read.

#### Scenario: Apply by script
- **WHEN** `ultra-tiler-settings --apply-profile work` runs
- **THEN** kwinrc holds the values of "work", `activeProfile=work`, and the exit status is 0

#### Scenario: Unknown profile
- **WHEN** `ultra-tiler-settings --apply-profile nope` runs
- **THEN** kwinrc is unchanged, an error is printed and the exit status is not 0

### Requirement: Save the live settings from the command line
`ultra-tiler-settings --save-active` SHALL copy the live `[Effect-ultratiler]` group (without `activeProfile`) into the active profile's file and exit. When no profile is active, it SHALL create a profile named `default` (or `default-2`, `default-3` and so on when that name is taken, so no profile is overwritten), write the live values to it and make it the active profile. It SHALL NOT reload the effect.

#### Scenario: Follow a change made by another program
- **GIVEN** active profile "work" with opacity 95
- **WHEN** another program sets opacity to 80 and then runs `ultra-tiler-settings --save-active`
- **THEN** "work" holds opacity 80 and the live values match the profile

#### Scenario: No active profile
- **GIVEN** no `activeProfile`
- **WHEN** `ultra-tiler-settings --save-active` runs
- **THEN** `profiles/default.conf` holds the live values and `activeProfile=default`

### Requirement: Show the active profile
`ultra-tiler-settings --show-active` SHALL print the active profile name and whether the live `[Effect-ultratiler]` values match it, then exit with status 0. With `--json` it SHALL print one JSON object `{"name": <name or null>, "matches": <bool>, "differs": [<key names>]}`. When no profile is active, `name` SHALL be null, `matches` false and `differs` empty.

#### Scenario: Drift check by plasma-keeper
- **GIVEN** active profile "work" and live opacity changed from 95 to 80
- **WHEN** `ultra-tiler-settings --show-active --json` runs
- **THEN** it prints one JSON object with `name` "work", `matches` false and `differs` ["opacity"]
