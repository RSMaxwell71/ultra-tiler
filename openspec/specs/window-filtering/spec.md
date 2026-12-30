# window-filtering Specification

## Purpose

Decides, for every window KWin manages, whether ultra-tiler tiles it, floats it, or leaves it entirely alone.

## Requirements

### Requirement: Non-normal windows are ignored
The tiler SHALL never move, resize or track desktop, dock/panel, on-screen-display, notification, popup menu, tooltip, KWin's own internal windows (such as the desktop-change on-screen display) or other special windows.

#### Scenario: Panel ignored
- **WHEN** a Plasma panel or notification appears
- **THEN** the tiler does not move it and it does not take a tile

#### Scenario: Desktop-change popup
- **WHEN** the user switches virtual desktop and KWin shows its desktop-change on-screen display
- **THEN** the tiler does not manage, round or move it

### Requirement: Auto-float dialogs
Dialogs, transient windows (windows with a parent), utility windows, splash screens and windows whose minimum and maximum size are equal SHALL open floating instead of tiled. The user SHALL still be able to tile them with toggle float.

#### Scenario: Save dialog
- **WHEN** an application opens a file-save dialog
- **THEN** the dialog floats centered over the application's window and the tiled layout does not change

### Requirement: Dialogs open over their caller
A dialog, modal or transient window, or a fixed-size or non-resizable window that is not fullscreen (such as a password prompt), SHALL open centered over its parent window; one without a parent SHALL open centered over the window that was focused just before it opened. It SHALL be moved only as far as needed to lie inside that window's screen. When there is no such window it SHALL keep the position KWin gives it. Placement SHALL happen only when the window opens.

#### Scenario: Password prompt without a parent
- **GIVEN** Konsole on DP-1 is focused
- **WHEN** `pkexec` makes polkit's agent open its password dialog
- **THEN** the dialog opens centered over Konsole on DP-1

#### Scenario: Caller near the screen edge
- **WHEN** the calling window is so close to the screen edge that a centered dialog would cross it
- **THEN** the dialog is moved just inside the screen

#### Scenario: Fixed-size window
- **WHEN** a window whose minimum and maximum sizes are equal opens
- **THEN** it floats

### Requirement: Float by class or title
Settings SHALL hold a float list of entries. A new window SHALL open floating when its window class equals an entry or ends with `.` plus the entry (case-insensitive, so `kcalc` matches `org.kde.kcalc`), or its title contains an entry (case-sensitive substring).

#### Scenario: Float by class
- **GIVEN** the float list contains `kcalc`
- **WHEN** KCalc opens
- **THEN** it opens floating

### Requirement: Ignore by class or title
Settings SHALL hold an ignore list using the same matching as the float list. A matching window SHALL never be tiled, floated, re-bordered or moved by the tiler, and tiler shortcuts SHALL do nothing on it.

#### Scenario: Ignored game
- **GIVEN** the ignore list contains `steam_app_`
- **WHEN** a game whose title contains `steam_app_` opens
- **THEN** the tiler does not touch it and the layout does not change

### Requirement: Filtering precedence
When a window matches more than one rule, the ignore list SHALL win over the float list, and the float list over auto-float, and auto-float over tiling.

#### Scenario: Ignore beats float
- **GIVEN** a window matching both the ignore list and the float list
- **WHEN** it opens
- **THEN** it is ignored

### Requirement: Re-classify auto-floated windows
A window that floats because of the auto-float rules or the float list SHALL be classified again when its window class, title, or minimum or maximum size changes. If it then classifies as tiled, it SHALL be tiled as if it had just opened. A window floated by the user with toggle float SHALL NOT be tiled by this.

#### Scenario: App becomes resizable after opening
- **GIVEN** a window that opened with equal minimum and maximum size and floats
- **WHEN** the app removes the maximum size
- **THEN** the window is tiled

#### Scenario: User floated window
- **GIVEN** the user floated a window with toggle float
- **WHEN** its title changes
- **THEN** it stays floating

### Requirement: Float centered by class or title
Settings SHALL hold a center list (default `All shortcuts`), matched like the float list and shown on the settings page. A new window matching it SHALL open floating, centered on the tiling area of the screen that holds the focused window (the screen under the pointer when no window is focused), at its own size, shrunk to fit that area if larger. The ignore list SHALL take precedence over the center list, and the center list over the float list.

#### Scenario: Shortcut sheet
- **GIVEN** the center list contains `All shortcuts`
- **WHEN** a window titled "All shortcuts" opens while a window on DP-1 is focused
- **THEN** it floats in the middle of DP-1's tiling area and the layout does not change

#### Scenario: Larger than the screen
- **WHEN** a centered window is taller than the tiling area
- **THEN** it is shrunk to the area's height and centered

### Requirement: Prompts stay in front
A window that opens over its caller SHALL stay in front of other windows (keep above) and get the focus when it opens, so tiled windows re-laid out behind it cannot cover it.

#### Scenario: Prompt stays in front
- **GIVEN** a password prompt opened over Konsole
- **WHEN** the tiled layout behind it is re-laid out or another window is focused
- **THEN** the prompt stays in front of every tiled window until it closes
