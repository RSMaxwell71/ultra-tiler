# window-visuals Specification

## Purpose

Defines the window decoration effects ultra-tiler draws itself: rounded corners, an accent border on the focused window, and soft shadows on borderless tiled windows.

## Requirements

### Requirement: Rounded corners
Normal windows and dialogs that ultra-tiler tiles or floats SHALL be drawn with rounded corners of the configured radius (default 14 px, 0 leaves rounding to KWin, so a decorated window keeps its theme's corners). A window SHALL be drawn with square corners while it is fullscreen, natively maximized, or fills its screen's tiling area edge to edge.

#### Scenario: Tiled window with gaps
- **GIVEN** two tiled windows side by side with 8 px gaps
- **WHEN** they are drawn
- **THEN** each has all four corners rounded with the configured radius

#### Scenario: Single window with smart gaps
- **GIVEN** smart gaps on and one tiled window filling the tiling area edge to edge
- **WHEN** it is drawn
- **THEN** its corners are square

#### Scenario: Native fullscreen
- **WHEN** a window enters native fullscreen
- **THEN** its corners are square until it leaves fullscreen

### Requirement: Focus border
The focused window SHALL be drawn with a border of the configured width (default 2 px, 0 turns it off) that follows its rounded corners. The border color SHALL be the color scheme's accent (selection background) unless a custom color is set, and SHALL update when the color scheme changes. Other windows SHALL have no border.

#### Scenario: Focus moves
- **GIVEN** windows A and B with A focused
- **WHEN** the user focuses B
- **THEN** B has the accent border and A has none

#### Scenario: Wallpaper changes the palette
- **WHEN** the color scheme's accent changes from orange to red
- **THEN** the focused window's border is drawn in the new red without restarting anything

### Requirement: Soft shadows for borderless tiles
Tiled windows drawn without a decoration SHALL get a soft shadow of the configured size (default 24 px, 0 turns it off) and strength, following the rounded corners. Windows that have a decoration SHALL keep the decoration's shadow and SHALL NOT get a second one.

#### Scenario: Borderless tile
- **GIVEN** borderless tiles on
- **WHEN** a window is tiled without its title bar
- **THEN** a soft shadow is drawn around it

#### Scenario: Floating decorated window
- **WHEN** a floating window with its title bar is drawn
- **THEN** only the decoration's shadow is drawn

### Requirement: Windows left alone
ultra-tiler SHALL NOT round, outline or shadow windows it skips or ignores: panels, desktop, notifications, on-screen displays, menus, tooltips, and windows on the ignore list.

#### Scenario: Panel
- **WHEN** a Plasma panel is drawn
- **THEN** it is drawn exactly as without ultra-tiler

#### Scenario: Ignored game
- **GIVEN** the ignore list contains `steam_app_`
- **WHEN** a game with that title is drawn
- **THEN** it has no rounded corners, border or shadow from ultra-tiler

### Requirement: Focus glow
The focused window SHALL be drawn with a soft glow outside its frame, in the focus border's color, of the configured size (default 15 px, 0 turns it off) and strength (default 40 %), following its rounded corners. The glow SHALL NOT reach past the gap to a neighboring tile or past the edge of the tiling area, SHALL be drawn above the window's shadow, SHALL NOT show through a translucent window, and SHALL follow focus like the border. Other windows SHALL have no glow.

#### Scenario: Focus moves
- **GIVEN** tiled windows A and B with A focused
- **WHEN** the user focuses B
- **THEN** B has the glow and A has none

#### Scenario: Glow stops at the gap
- **GIVEN** inner gap 8 and glow size 10
- **WHEN** the focused tile is drawn
- **THEN** its glow reaches 8 px toward its neighbor and does not lie on the neighbor

#### Scenario: Glow off
- **WHEN** glow size is 0
- **THEN** the focused window has only the border

### Requirement: Window opacity
Settings SHALL hold a window opacity (10-100 %, default 95) and an opaque list (default `steam,steam_app_*,haruna,firefox,google-chrome`), matched like the float list. Every window ultra-tiler tiles, floats or shows from the scratchpad SHALL be drawn at the configured opacity, focused or not, except opaque-list windows, fullscreen windows and pop-ups, which SHALL be drawn opaque. Windows ultra-tiler skips or ignores SHALL keep the opacity KWin gives them. Invalid values SHALL fall back to 95.

#### Scenario: Tiled windows at 80 %
- **GIVEN** opacity 80
- **WHEN** Konsole and Dolphin are tiled
- **THEN** both are drawn at 80 % opacity, focused or not

#### Scenario: Opaque list
- **GIVEN** opacity 80 and the opaque list contains `firefox`
- **WHEN** Firefox is tiled
- **THEN** it is drawn opaque

#### Scenario: Fullscreen video
- **GIVEN** opacity 80
- **WHEN** a window goes fullscreen
- **THEN** it is drawn opaque until it leaves fullscreen, then at 80 % again

#### Scenario: Panel
- **WHEN** a Plasma panel is drawn
- **THEN** its opacity is whatever KWin and the Plasma theme give it

### Requirement: Pop-ups are opaque
Pop-ups SHALL be drawn opaque whatever the window opacity: dialogs, modal and transient windows, fixed-size or non-resizable windows such as password prompts, and windows on the center list.

#### Scenario: Password prompt
- **GIVEN** opacity 80
- **WHEN** polkit's password prompt opens
- **THEN** it is drawn opaque

#### Scenario: Shortcut sheet
- **GIVEN** opacity 80 and the center list contains `All shortcuts`
- **WHEN** the shortcut sheet opens
- **THEN** it is drawn opaque

### Requirement: Class prefix entries
In the float, ignore, center and opaque lists, an entry ending in `*` SHALL match every window class that starts with the rest of the entry (case-insensitive) and SHALL NOT match titles.

#### Scenario: Windowed Steam game
- **GIVEN** opacity 80 and the opaque list contains `steam_app_*`
- **WHEN** a game with class `steam_app_1245620` runs in a window
- **THEN** it is drawn opaque
