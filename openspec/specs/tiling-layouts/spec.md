# tiling-layouts Specification

## Purpose

Defines the layout algorithms ultra-tiler uses to place tiled windows inside a screen's tiling area, and how users switch between layouts and adjust splits.

## Requirements

### Requirement: Tiling area
Each layout SHALL place windows only inside the tiling area of a screen: the screen's usable area on the current virtual desktop, excluding panels and other reserved space. Each (screen, virtual desktop, activity) combination SHALL keep its own ordered list of tiled windows.

#### Scenario: Panel is excluded
- **GIVEN** a screen with a 44 px panel on its bottom edge
- **WHEN** windows are tiled on that screen
- **THEN** no tiled window overlaps the panel

#### Scenario: Desktops keep separate orders
- **GIVEN** windows A, B tiled on desktop 1 and window C on desktop 2 of the same screen
- **WHEN** the user switches from desktop 1 to desktop 2 and back
- **THEN** desktop 1 still shows A and B in their earlier positions

### Requirement: Dwindle layout
The dwindle layout SHALL split the area of the newest window in two for each additional window, alternating into a spiral, with the split axis chosen by the multi-monitor aspect-ratio rule. Where the windows would not get their minimum sizes that way, "Dwindle rearranges before it floats" applies.

#### Scenario: Three windows
- **GIVEN** an empty landscape tiling area in dwindle layout
- **WHEN** windows A, B, C open in that order
- **THEN** A fills the left half, and B and C share the right half one above the other

#### Scenario: Single window
- **WHEN** only one tiled window is on the screen
- **THEN** it fills the whole tiling area

### Requirement: Dwindle split toggle
The user SHALL be able to flip the split axis of the split that contains the focused window, by shortcut. The flipped axis SHALL hold as long as other changes can give every window its minimum size; when only flipping it back can, the layout SHALL flip it back.

#### Scenario: Flip split
- **GIVEN** windows B and C stacked vertically in a dwindle split
- **WHEN** the user focuses B and triggers "toggle split"
- **THEN** B and C are placed side by side in the same area

#### Scenario: The flip has no room
- **GIVEN** two windows stacked on a portrait screen 1000 px wide, each 900 px wide at least
- **WHEN** the user triggers "toggle split"
- **THEN** they stay stacked as they were and nothing floats

### Requirement: Stable dwindle splits
When a tiled window closes, minimizes or leaves the screen, the dwindle layout SHALL give its area to its sibling and keep the split axis of every other split unchanged, including axes the user toggled, as long as every window gets its minimum size that way.

#### Scenario: Toggled split survives a close
- **GIVEN** a toggled split elsewhere in the dwindle tree
- **WHEN** an unrelated tiled window closes
- **THEN** the toggled split keeps its axis

### Requirement: Master-stack layout
The master-stack layout SHALL divide the tiling area into a master area holding the first N windows and a stack area holding the rest, with N (master count, default 1) and the master ratio (default 0.55) adjustable by shortcut. The orientation of the two areas follows the multi-monitor orientation rule.

#### Scenario: Default master-stack
- **GIVEN** a landscape screen in master-stack layout with defaults
- **WHEN** windows A, B, C are tiled
- **THEN** A occupies the left 55% and B and C split the right 45% equally, one above the other

#### Scenario: Increase master count
- **WHEN** the user triggers "increase master count" with windows A, B, C tiled
- **THEN** A and B share the master area and C fills the stack area

#### Scenario: No stack
- **WHEN** the number of tiled windows is less than or equal to the master count
- **THEN** the master windows fill the whole tiling area

### Requirement: Monocle layout
The monocle layout SHALL give every tiled window the whole tiling area, with the focused window on top. In monocle, directional focus right or down SHALL focus the next tiled window in order, and left or up the previous one, wrapping around.

#### Scenario: Cycle in monocle
- **GIVEN** windows A, B, C in monocle with A focused
- **WHEN** the user triggers "focus right"
- **THEN** B is raised, focused and fills the tiling area

### Requirement: Quarter layout
The quarter layout SHALL place up to four windows in a 2x2 grid, filling cells in reading order (top-left, top-right, bottom-left, bottom-right) and using fewer cells when fewer windows exist. Windows beyond four SHALL share the bottom-right cell, overlapping.

#### Scenario: Two windows
- **WHEN** two windows are tiled in quarter layout
- **THEN** they fill the left and right halves of the tiling area

#### Scenario: Three windows
- **WHEN** three windows are tiled in quarter layout
- **THEN** the first two fill the top-left and top-right cells and the third fills the full bottom half

#### Scenario: Five windows
- **WHEN** five windows are tiled in quarter layout
- **THEN** the fourth and fifth windows both occupy the bottom-right cell

### Requirement: Layout selection
Each screen's layout SHALL come from settings, as described in the multi-monitor capability. Changing a screen's layout SHALL keep that screen's window order. There is no shortcut to cycle layouts.

#### Scenario: Layout changed in settings
- **GIVEN** a screen in quarter layout with windows A, B, C
- **WHEN** the user changes that screen's layout to dwindle in settings and applies
- **THEN** A, B, C are re-tiled in dwindle in the same order

### Requirement: Tiles never overlap
Layouts SHALL take each window's minimum size into account: a split SHALL move so the window on each side gets at least its minimum width or height, as long as the windows on the other side still get theirs. Tiled windows SHALL never overlap one another. KWin's minimum size is a client size, so a window that stays decorated SHALL have its decoration's frame-minus-client margins added to its minimum; a window the effect makes borderless SHALL be compared by its client minimum alone.

#### Scenario: Tall minimum height
- **GIVEN** two windows stacked on a 1424 px high area, the top one with minimum height 814
- **WHEN** they are tiled
- **THEN** the top tile is at least 814 px high, the bottom one gets the rest, and they do not overlap

#### Scenario: Decorated window minimum
- **GIVEN** a decorated window whose client minimum is 800x600 and whose frame is 40 px wider and 50 px taller than its client area
- **WHEN** it is tiled
- **THEN** its tile is at least 840x650

#### Scenario: Borderless window minimum
- **GIVEN** borderless tiling is on and a window's client minimum is 700 px high
- **WHEN** it is tiled
- **THEN** its tile is compared against 700 px, not against 700 plus the decoration it will lose

### Requirement: Pinned half tile makes room for its minimum
A pinned half window SHALL move the half's edge so that it gets its minimum. When the windows on the other side no longer fit beside it, in dwindle also after rearranging them, the most recently tiled of them SHALL float, one at a time, until the rest fit. The pin SHALL be released only when the half cannot get its minimum even with every other window floated. While pinned, the half window itself SHALL never float for lack of room.

#### Scenario: Pinned half needs more room
- **GIVEN** a window pinned to the left half with minimum width 600 on a 1000 px wide area, and a window on the right
- **WHEN** they are tiled
- **THEN** the pinned window's tile is 600 px wide, the right window keeps its minimum, and they do not overlap

#### Scenario: Pinned half cannot fit with the others
- **GIVEN** a pinned half window whose minimum plus the other side's minimums exceed the area, but whose minimum fits the area alone
- **WHEN** they are tiled
- **THEN** the most recently tiled windows on the other side float until the rest fit, the half keeps its edge, and the pin is not released

#### Scenario: Pinned half cannot fit even alone
- **GIVEN** a pinned half window whose minimum exceeds the whole area
- **WHEN** they are tiled
- **THEN** the pin is released and the layout proceeds normally

### Requirement: Size limit changes are watched from the start
The effect SHALL react to an xdg window's minimum and maximum size changes for every window, including windows that already existed when the effect started. A queued handler that outlives its toplevel SHALL NOT touch the destroyed toplevel.

#### Scenario: Effect enabled after the window opened
- **GIVEN** a fixed-size window opened before the effect was enabled
- **WHEN** the window removes its maximum size
- **THEN** the effect notices and tiles it

#### Scenario: Toplevel destroyed with its size-limit change
- **GIVEN** a client that sets a minimum size and destroys its window before the queued handler runs
- **WHEN** the handler runs
- **THEN** it does nothing and KWin keeps running

### Requirement: Dwindle rearranges before it floats
When a dwindle screen cannot give every tiled window its minimum size as it is split, the layout SHALL try these in order and keep the first that gives it:

1. the most recently tiled window, or else the last in the order, splits another tile, the largest first;
2. as few splits as needed turn, the inner ones first;
3. that window splits another tile across its shorter side;
4. a split whose axis the user chose, by toggling it or by moving a window there, turns or is taken apart.

#### Scenario: Another tile has room
- **GIVEN** a portrait screen with a window that needs little width in the top half and one that needs 908 px in the bottom half
- **WHEN** a window that needs 502 px of width opens and the two do not fit side by side in the bottom half
- **THEN** the new window is tiled beside the one in the top half and nothing floats

#### Scenario: A split turns
- **GIVEN** a portrait screen 1000 px wide with two windows, each 900 px wide at least
- **WHEN** a third window that needs 900 px of width opens
- **THEN** the three windows are stacked and nothing floats

#### Scenario: A toggled split is spared
- **GIVEN** a landscape screen with A beside B and C, which the user toggled to stand side by side
- **WHEN** the three no longer fit side by side, but B and C do below A
- **THEN** A is above B and C, which are still side by side

#### Scenario: A window comes back
- **GIVEN** a minimized window that is not the last in the order
- **WHEN** it is restored and its old place has no room for it
- **THEN** that window goes to another tile with room, and the others keep their places

### Requirement: Rearranged tiles stay
A window SHALL float for lack of room only when no rearrangement gives every window its minimum; of a screen with more than seven windows only the six innermost splits need be turned. When windows float and the rest is rearranged, the floated ones SHALL be tried again. The new arrangement SHALL stay when room appears again; turned splits follow the screen's shape again when its orientation changes.

#### Scenario: Room appears again
- **GIVEN** a window that went to another tile because its own had no room
- **WHEN** the windows that needed the room no longer do
- **THEN** every window keeps its tile

### Requirement: Smallest tile
Every tiled window SHALL be given a tile of at least 100x100 px, also when it declares a smaller minimum size or none. A tiled-maximized window is drawn over the whole area and is exempt.

#### Scenario: A window without a minimum
- **GIVEN** a tiled window that declares no minimum size
- **WHEN** its neighbours need nearly all of the area
- **THEN** its tile is at least 100x100 px, or the most recently tiled window floats

### Requirement: Windows that do not fit float
When the tiling area cannot give every tiled window its minimum size, in dwindle also after rearranging, the most recently tiled windows SHALL float, centered over where their tile would be, until the remaining windows fit. The layout SHALL float the last window in the order even when that window itself fits, then repeat with the new last window; with a pinned half, it floats the latest window other than the half.

#### Scenario: No room
- **GIVEN** windows whose minimum sizes together exceed the tiling area
- **WHEN** they are tiled
- **THEN** the most recently tiled window floats, the layout is retried, and more of the most recently tiled windows float until the rest fit without overlap

### Requirement: A no-room float is placed once
A window floated for lack of room SHALL be placed once, when it is floated; a later re-tile SHALL NOT move it, and SHALL NOT change its keep-above state, so a retry does not raise it again. Moving or resizing it, or toggling float on it, SHALL make it a normal user float that is never re-tiled automatically. Dragging it to another screen SHALL only move it there.

#### Scenario: Retry without room does not move it
- **GIVEN** a window floated for lack of room
- **WHEN** the screen is re-tiled while the window still does not fit
- **THEN** it stays where it is

#### Scenario: The user takes over
- **GIVEN** a window floated for lack of room
- **WHEN** the user drags or resizes it, or toggles float on it
- **THEN** it becomes a normal user float and is never re-tiled automatically

#### Scenario: Dragged to another screen
- **GIVEN** a window floated for lack of room on one screen
- **WHEN** the user drags it to another screen
- **THEN** it stays where it was dropped

### Requirement: No-room retry only when room may appear
A no-room float SHALL be tried again only when room may have appeared on its screen: a window there closed, was floated, minimized or moved away, or the screen's area grew. If it still does not fit, it SHALL stay where it is.

#### Scenario: Room again
- **GIVEN** a window floated for lack of room
- **WHEN** another window on that screen closes and there is room
- **THEN** the floated window is tiled again

### Requirement: Rows shares survive temporary changes
The rows layout's per-window height shares SHALL persist while windows temporarily leave and rejoin the layout: a window floated for lack of room and tiled again, or minimized and restored, SHALL keep the other rows' shares and get its own share back. While a window is out, the rows that remain SHALL keep their relative shares, renormalized over the visible windows, instead of falling back to equal heights. Shares SHALL be reset only when the set of laid-out windows really changes.

#### Scenario: No-room retry keeps the shares
- **GIVEN** rows with custom height shares
- **WHEN** a row is floated for lack of room and later tiled again
- **THEN** the other rows keep their shares and the returned row gets its own share back

#### Scenario: Visible rows keep their proportions
- **GIVEN** rows with shares 0.2, 0.7 and 0.1
- **WHEN** the last row floats for lack of room
- **THEN** the two visible rows keep the 0.2 : 0.7 proportion instead of splitting equally

#### Scenario: Minimize and restore keep the shares
- **GIVEN** rows with custom height shares
- **WHEN** a row is minimized and restored
- **THEN** every row has its earlier share back

### Requirement: Rows layout
The rows layout SHALL give every window the full width of the tiling area and stack the windows top to bottom in window order, with equal heights and the inner gap between them. Grow and shrink SHALL change the focused window's height against the row below it (the row above for the last one), each row keeping at least 10 % of the area's height. Directional focus, move and swap SHALL go to the row above or below.

#### Scenario: Three windows on the portrait screen
- **GIVEN** DP-1 in rows layout
- **WHEN** windows A, B, C are tiled
- **THEN** A, B and C span the full width, in that order from the top, each about a third of the height

#### Scenario: Grow a row
- **GIVEN** rows A, B, C with A focused
- **WHEN** the user grows A
- **THEN** A gets taller, B gets shorter by the same amount, C is unchanged

#### Scenario: Selected in settings
- **WHEN** the user sets DP-1's layout to rows
- **THEN** DP-1's windows re-tile as rows in the same order

### Requirement: Lone window size
Settings SHALL hold per-screen lone window sizes (`loneOverrides`, `key:size`, comma separated) shown on the settings page. A key SHALL be a connector name or `landscape` / `portrait`; a size SHALL be `full` (the default), `half-height` or `half-width`. A connector entry SHALL win over the entry for the screen's orientation; without either, the size SHALL be `full`. Invalid entries SHALL be ignored.

#### Scenario: Unknown size
- **WHEN** `loneOverrides=DP-1:third`
- **THEN** the entry is ignored and a lone window on DP-1 fills the area

### Requirement: Lone window placement
When exactly one window is tiled on a screen, it SHALL fill that screen's tiling area for size `full`, the top half for `half-height`, or the left half for `half-width`, with the outer gap on every side (none with smart gaps). Two or more windows SHALL tile as without the setting.

#### Scenario: Half height on the portrait screen
- **GIVEN** `loneOverrides=DP-1:half-height` and one window on DP-1
- **WHEN** it is tiled
- **THEN** it fills the top half of DP-1's tiling area

#### Scenario: Portrait screens
- **GIVEN** `loneOverrides=portrait:half-height, DP-2:half-width` and one window on each screen
- **WHEN** the windows are tiled
- **THEN** the lone window on the portrait screen DP-1 fills the top half of DP-1's tiling area
- **AND** the lone window on the landscape screen DP-2 fills the left half of DP-2's tiling area, its connector entry winning over the orientation

#### Scenario: Second window opens
- **GIVEN** a lone half-height window on DP-1
- **WHEN** a second window opens on DP-1
- **THEN** both tile in DP-1's layout over the whole area

### Requirement: Lone window minimum size
When the lone window's minimum size does not fit in the half its lone size asks for, it SHALL fill the whole tiling area instead of floating.

#### Scenario: Minimum does not fit the half
- **GIVEN** `loneOverrides=DP-2:half-height` and one window on DP-2 whose minimum height is more than half the tiling area's height
- **WHEN** it is tiled
- **THEN** it fills the whole tiling area instead of floating
