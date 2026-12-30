# tile-appearance Specification

## Purpose

Controls the spacing around tiled windows and whether tiled windows show their window borders and title bars.

## Requirements

### Requirement: Gaps
Tiled windows SHALL be separated from each other by the inner gap and from the tiling area's edges by the outer gap, both set in pixels in settings (default 8 each, 0 allowed).

#### Scenario: Default gaps
- **GIVEN** default settings and two windows side by side
- **WHEN** they are tiled
- **THEN** 8 px separate the windows and 8 px separate each from the tiling area's edges

#### Scenario: Zero gaps
- **GIVEN** inner and outer gaps set to 0
- **WHEN** windows are tiled
- **THEN** windows touch each other and the tiling area's edges

### Requirement: Smart gaps
When smart gaps is on (default off) and a screen has exactly one visible tiled window, that window SHALL fill the tiling area with no outer gap.

#### Scenario: Single window
- **GIVEN** smart gaps on
- **WHEN** only one tiled window is on a screen
- **THEN** it fills the tiling area edge to edge

#### Scenario: Second window opens
- **WHEN** a second tiled window opens on that screen
- **THEN** both windows get inner and outer gaps

### Requirement: Borderless tiled windows
When borderless tiles is on (default on), tiled windows SHALL have no window decoration. A window SHALL get its decoration back when it becomes floating, is ignored, enters the scratchpad, or when the plugin is disabled or unloaded.

#### Scenario: Float restores border
- **GIVEN** borderless tiles on and a tiled window without a title bar
- **WHEN** the user floats it
- **THEN** its title bar returns

#### Scenario: Script disabled
- **WHEN** the user disables the former ultra-tiler script in KWin Scripts while switching to the plugin
- **THEN** every window the script made borderless gets its decoration back

#### Scenario: Plugin disabled
- **WHEN** the user disables ultra-tiler in Desktop Effects
- **THEN** every window the tiler made borderless gets its decoration back
