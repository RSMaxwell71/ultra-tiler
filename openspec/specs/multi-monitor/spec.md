# multi-monitor Specification

## Purpose

Lets each screen tile independently with a layout suited to its shape, so a landscape screen and a portrait screen can be used side by side, and lets users move focus and windows between screens.

## Requirements

### Requirement: Screen orientation
A screen SHALL be treated as portrait when its tiling area is taller than it is wide, and as landscape otherwise. Orientation SHALL be re-evaluated whenever the screen's geometry changes.

#### Scenario: Rotated screen
- **GIVEN** a 2560x1440 screen treated as landscape
- **WHEN** the user rotates it to 1440x2560 in Plasma display settings
- **THEN** it is treated as portrait and its windows are re-tiled

### Requirement: Layout per screen
Each screen SHALL have its own layout. The layout SHALL be the per-screen override from settings when one names that screen's connector (for example `DP-2`), otherwise the configured default for the screen's orientation (defaults: dwindle for both).

#### Scenario: Mixed orientations
- **GIVEN** default settings and a landscape screen and a portrait screen
- **WHEN** windows are tiled on both
- **THEN** both screens use dwindle

#### Scenario: Override by connector
- **GIVEN** a setting that assigns monocle to `HDMI-A-1`
- **WHEN** windows are tiled on the screen connected to `HDMI-A-1`
- **THEN** that screen uses monocle regardless of its orientation

### Requirement: Orientation-aware master-stack
In master-stack layout, the master area SHALL be on the left with the stack to its right on a landscape screen, and on top with the stack below on a portrait screen. Stack windows SHALL be arranged along the stack area's longer side.

#### Scenario: Portrait master-stack
- **GIVEN** a portrait screen in master-stack layout with windows A, B, C
- **WHEN** the windows are tiled
- **THEN** A fills the top 55% of the tiling area and B and C sit side by side in the bottom 45%

### Requirement: Aspect-ratio splits
In dwindle layout, each new split SHALL divide the area being split across its longer side: side by side when the area is wider than tall, one above the other otherwise, unless the user toggled that split or it was turned to make room (tiling-layouts, "Dwindle rearranges before it floats").

#### Scenario: Portrait dwindle
- **GIVEN** an empty portrait screen in dwindle layout
- **WHEN** windows A and B open
- **THEN** A takes the top half and B the bottom half

### Requirement: Re-tile on move between screens
A tiled window that moves to another screen, by shortcut, by KWin's own actions, or by dragging, SHALL be removed from the old screen's layout, added to the end of the new screen's window order, and tiled with the new screen's layout and orientation.

#### Scenario: Window to portrait screen
- **GIVEN** a tiled window in the master area of a landscape screen
- **WHEN** it is moved to the portrait screen
- **THEN** the landscape screen re-tiles without it, and the window is tiled at the end of the portrait screen's order

### Requirement: Focus and move by screen
The user SHALL be able to focus the most recently focused tiled window on the next screen, and to move the focused window to the next screen, by shortcut. Next wraps around in KWin's screen order.

#### Scenario: Focus other screen
- **GIVEN** two screens, each with tiled windows
- **WHEN** the user triggers "focus next screen"
- **THEN** focus goes to the window most recently focused on the other screen

#### Scenario: Empty target screen
- **GIVEN** the other screen has no windows
- **WHEN** the user triggers "move window to next screen"
- **THEN** the window fills the other screen's tiling area

### Requirement: Screen removed
When a screen is disconnected, windows that KWin moves to the remaining screens SHALL be appended to those screens' window orders and re-tiled.

#### Scenario: Portrait screen unplugged
- **GIVEN** three tiled windows on the portrait screen
- **WHEN** the portrait screen is unplugged
- **THEN** the three windows are tiled on the remaining screen with its layout

### Requirement: Windows follow renamed screens
When the set of screens changes, ultra-tiler SHALL file every window under the screen it is on, remove it from every other screen's window order, and tile it there if it is tiled. A window that returns from maximize, fullscreen or minimize SHALL return to the layout of the screen it is on, not the one it was on before.

#### Scenario: Screens come back under new names
- **GIVEN** Konsole tiled on DP-1
- **WHEN** the screens drop out and come back as DP-4 and HDMI-A-2, and KWin maximizes Konsole on DP-4 meanwhile
- **THEN** restoring Konsole tiles it on DP-4, and no other screen's layout keeps a slot for it
