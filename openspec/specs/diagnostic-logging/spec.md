# diagnostic-logging Specification

## Purpose
Lets the user find out from the journal why ultra-tiler tiled, floated, centered or ignored a window, what changed on the screens, and what each shortcut did or why it did nothing.

## Requirements

### Requirement: Logging category
ultra-tiler SHALL write all log lines through one logging category named `ultratiler`, so they reach the user journal through `kwin_wayland`. Each line SHALL start with `ultra-tiler:`. ultra-tiler SHALL install a categories file, so the user can switch the category between info, debug, warning and off in KDebugSettings. The default level SHALL be info.

#### Scenario: Read the log
- **WHEN** the user runs `journalctl --user -b -t kwin_wayland -g ultra-tiler`
- **THEN** the output shows the ultra-tiler lines of this session

#### Scenario: Switch to debug
- **WHEN** the user sets the ultra-tiler category to debug in KDebugSettings and logs in again
- **THEN** debug lines are also written

### Requirement: Window decisions
When ultra-tiler decides how to handle a new window (tile, float, center or ignore), and when it changes that decision later, it SHALL log at info level one line with the window class, the title, the decision and the reason. Later changes include an auto-floated window tiled again, a toggle by the user, a window put on all desktops, and a refusal for no room or minimum size.

#### Scenario: Toggle float
- **GIVEN** Konsole tiled
- **WHEN** the user presses Meta+T
- **THEN** the journal shows a float line for Konsole with the reason `toggled by user`

### Requirement: Skipped windows at debug level
Windows ultra-tiler skips (panels, pop-ups, on-screen displays) SHALL be logged at debug level only, because they are too many for the info level.

#### Scenario: Panel opens
- **WHEN** a panel pop-up opens at the info level
- **THEN** no ultra-tiler line is written for it

### Requirement: Decision reasons
The reason in a decision line SHALL name the cause: special window, KWin's own window, the list (`ignoreList`, `centerList`, `floatList`) and the entry that matched, a resizable normal window (tiled), dialog, modal, transient, fixed size, not resizable, opens over its caller, no room on the screen, below its minimum size, or toggled by the user.

#### Scenario: Float-list match
- **GIVEN** the float list contains `kcalc`
- **WHEN** KCalc opens
- **THEN** the journal shows `ultra-tiler: float org.kde.kcalc "KCalc": floatList entry kcalc`

#### Scenario: Password prompt
- **WHEN** a fixed-size polkit prompt opens
- **THEN** the journal shows a float line with the reason `fixed size, opens over caller`

#### Scenario: No room
- **WHEN** a window cannot fit on a full screen and is floated
- **THEN** the journal shows a float line with the reason `no room on <connector>`

### Requirement: Screen events
ultra-tiler SHALL log at info level when a screen is added, removed or renamed, with its connector and orientation, and one line for each window it files onto another screen because of that change.

#### Scenario: Screen drops out
- **GIVEN** Konsole tiled on DP-2
- **WHEN** DP-2 comes back as DP-4
- **THEN** the journal shows the rename and a line that Konsole is filed onto DP-4

### Requirement: Layout changes
ultra-tiler SHALL log at info level each change of a screen's layout, with the connector, the old and new layout, and the cause (settings, override, or the screen's rotation).

#### Scenario: Portrait layout changed in settings
- **WHEN** the portrait layout changes from dwindle to master-stack and settings are applied
- **THEN** the journal shows `ultra-tiler: layout DP-1 dwindle -> master-stack (settings)`

### Requirement: Rearranged tiles
When dwindle rearranges a screen's tiles to give every window its minimum size, ultra-tiler SHALL log one line at info level with the connector and the cause.

#### Scenario: A window has no room in its tile
- **WHEN** a new window goes to another tile because its own has no room
- **THEN** the journal shows a `rearrange <connector>` line

### Requirement: Shortcut actions
ultra-tiler SHALL log at info level each shortcut action it runs, with the action name and the window it acts on. When an action changes nothing, it SHALL log why: no active window, window not managed, no neighbour in that direction, or a limit reached.

#### Scenario: Move with no neighbour
- **GIVEN** the active window is the leftmost tile
- **WHEN** the user presses Meta+Left
- **THEN** the journal shows that UltraTilerMoveLeft did nothing because there is no neighbour to the left

### Requirement: Settings reload
When settings are reloaded, ultra-tiler SHALL log at info level the names of the keys whose values changed. When no key changed, it SHALL log nothing.

#### Scenario: Gap change
- **WHEN** the inner gap changes from 8 to 16 and settings are applied
- **THEN** the journal shows `ultra-tiler: settings reloaded: gapInner`

### Requirement: Refusals and noise levels
Refusals and errors (build made for another KWin version, missing Wayland interfaces, an invalid setting replaced by its default) SHALL be logged at warning level. Events that happen per frame or per geometry change SHALL be logged at debug level only, so the info level stays readable during normal use.

#### Scenario: Wrong KWin version
- **WHEN** a build made for KWin 6.8.4 loads in KWin 6.8.5
- **THEN** the journal shows a warning that names both versions and says a rebuild is needed

#### Scenario: Dragging a window
- **WHEN** the user drags a floating window across the screen at the info level
- **THEN** no ultra-tiler lines are written for the drag
