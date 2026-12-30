# tiler-configuration Specification

## Purpose

Lets users change ultra-tiler's settings (in the settings app, opened from the launcher or from Desktop Effects) and see the changes take effect without restarting KWin or the session.

## Requirements

### Requirement: Settings page
ultra-tiler SHALL provide a settings page opened from the configure button next to ultra-tiler in System Settings > Window Management > Desktop Effects. The page SHALL show one button that opens the `ultra-tiler-settings` app, and no settings of its own.

#### Scenario: Open settings
- **WHEN** the user clicks configure on ultra-tiler in Desktop Effects and then the button on the page
- **THEN** the ultra-tiler settings app opens

### Requirement: Live settings
After the user applies settings in the ultra-tiler settings app, or a profile is applied from the command line, the running plugin SHALL use the new values, re-tile all screens and redraw all windows, without the user disabling and re-enabling the plugin, restarting KWin, or logging out. Window order, floating state and scratchpad contents SHALL be preserved.

#### Scenario: Change gap
- **GIVEN** inner gap 8 with windows tiled
- **WHEN** the user sets inner gap to 16 and clicks Apply in the app
- **THEN** the windows re-tile with 16 px between them in the same order, with the app still open

#### Scenario: Apply without closing
- **WHEN** the user clicks Apply and leaves the app open
- **THEN** the new values take effect immediately; closing the app later changes nothing further

#### Scenario: Change portrait layout
- **GIVEN** the portrait screen tiled in dwindle
- **WHEN** the user sets portrait default layout to master-stack and clicks Apply
- **THEN** the portrait screen re-tiles in master-stack and the landscape screen is unchanged

#### Scenario: Change corner radius
- **WHEN** the user sets corner radius to 20 and clicks Apply
- **THEN** every rounded window is redrawn with 20 px corners

#### Scenario: Apply a profile
- **WHEN** `ultra-tiler-settings --apply-profile gaming` runs
- **THEN** the running plugin uses the values of "gaming" at once

### Requirement: Invalid settings
Invalid values SHALL be replaced by their defaults: gaps below 0, master ratio outside 0.1 to 0.9, master count below 1, corner radius, border width or shadow size below 0, shadow strength outside 0 to 100, and override entries that are not `connector:layout` with a known layout name. Valid entries SHALL still apply.

#### Scenario: Bad override entry
- **GIVEN** overrides `DP-2:monocle, HDMI-A-1:spiral`
- **WHEN** settings are applied
- **THEN** `DP-2` uses monocle and the `HDMI-A-1` entry is ignored

#### Scenario: Negative radius
- **WHEN** corner radius is set to -5 in the config file
- **THEN** the default 14 px radius is used

### Requirement: Settings migration
On first start of the plugin or of the settings app, whichever comes first, when the plugin has no settings of its own and the former script's settings exist, it SHALL copy them over once, so the user keeps their layouts, gaps, lists and overrides.

#### Scenario: Upgrade from the script
- **GIVEN** the script's settings have inner gap 10 and float list `kcalc`
- **WHEN** the plugin starts for the first time
- **THEN** it uses inner gap 10 and floats KCalc, and the settings page shows those values

#### Scenario: Settings app opened first
- **GIVEN** the script's settings have inner gap 10 and the plugin has never run
- **WHEN** the user opens the settings app
- **THEN** the window and the profile `default` show inner gap 10
