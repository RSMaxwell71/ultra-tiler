# window-actions Specification

## Purpose

Defines the keyboard and mouse actions users take on tiled windows: focusing, swapping, resizing, floating, fullscreening, minimizing and drag-to-swap.

## Requirements

### Requirement: Shortcut registration
Every keyboard action in this capability SHALL be registered as a KWin global shortcut by the ultra-tiler plugin, so users can rebind it in System Settings > Shortcuts. Action names SHALL stay the same as in the former script (`UltraTiler...`), so key bindings the user already set carry over. Native KWin fullscreen keeps its own binding.

#### Scenario: Rebind
- **WHEN** the user opens System Settings > Shortcuts
- **THEN** each ultra-tiler action is listed and can be rebound

#### Scenario: Bindings carry over
- **GIVEN** the user had changed "Ultra-tiler: Toggle Float" to Meta+F2 while using the script
- **WHEN** the plugin replaces the script
- **THEN** Meta+F2 still toggles float

### Requirement: Directional focus
The user SHALL be able to focus the tiled window nearest to the focused window in the left, right, up or down direction on the same screen, by shortcut. When no window lies in that direction, focus SHALL stay unchanged.

#### Scenario: Focus right
- **GIVEN** windows A (left half) and B (right half) with A focused
- **WHEN** the user triggers "focus right"
- **THEN** B is focused

#### Scenario: Nothing in that direction
- **GIVEN** A is the leftmost tiled window and is focused
- **WHEN** the user triggers "focus left"
- **THEN** A stays focused

### Requirement: Directional move
The user SHALL be able to move the focused tiled window in a direction, by shortcut. The window leaves its slot and joins the nearest tile in that direction: in dwindle it splits that tile, taking the half on the side of travel, where the minimum sizes allow it; in other layouts it moves just past that tile in the window order. With no tile in that direction, it moves to the screen on that side, if any, and is appended there.

#### Scenario: Move into the stack
- **GIVEN** master-stack with A in the master area and B in the stack, A focused
- **WHEN** the user triggers "move right"
- **THEN** B is in the master area and A is in the stack

#### Scenario: Move across screens
- **GIVEN** the focused tiled window is at the right edge of the landscape screen, and the portrait screen is to its right
- **WHEN** the user triggers "move right"
- **THEN** the window is tiled at the end of the portrait screen's window order

### Requirement: Half tile
The user SHALL be able to pin the focused tiled window to the left, right, top or bottom half of its screen's tiling area, by shortcut. The other tiled windows on that screen SHALL tile in the remaining half with the screen's layout. Triggering the same half again SHALL release the window into its slot. At most one window per screen and desktop holds a half; a new one releases the previous one.

#### Scenario: Half right and release
- **GIVEN** windows A and B tiled side by side on the landscape screen, A focused
- **WHEN** the user triggers "half tile right"
- **THEN** A fills the right half and B fills the left half
- **WHEN** the user triggers "half tile right" again
- **THEN** A and B return to their earlier tiles

#### Scenario: Half on a screen with one window
- **WHEN** the only tiled window on the portrait screen is half-tiled to the bottom
- **THEN** it fills the bottom half and the top half stays empty

### Requirement: Desktop switching
The user SHALL be able to switch to virtual desktop N, for N from 1 to 9, by shortcut. When fewer than N desktops exist, the missing desktops SHALL be created first, so that desktop N exists, and then switched to.

#### Scenario: Missing desktop
- **GIVEN** only desktop 1 exists
- **WHEN** the user triggers "switch to desktop 3"
- **THEN** desktops 2 and 3 are created and desktop 3 is current

### Requirement: Window to desktop
The user SHALL be able to send the focused window to virtual desktop N, for N from 1 to 9, by shortcut. Missing desktops up to N SHALL be created first. The view SHALL follow the window to desktop N, the window SHALL stay on its screen, and it SHALL be appended to that desktop's window order.

#### Scenario: Send to a new desktop
- **GIVEN** only desktop 1 exists and a tiled window on the landscape screen is focused
- **WHEN** the user triggers "window to desktop 2"
- **THEN** desktop 2 is created and current, and the window is tiled on the landscape screen there

### Requirement: Directional swap
The user SHALL be able to swap the focused tiled window with the tiled window nearest to it in a direction, by shortcut. The two windows exchange positions in the window order and focus stays on the moved window.

#### Scenario: Swap into master
- **GIVEN** master-stack with A in the master area and B in the stack, B focused
- **WHEN** the user triggers "swap left"
- **THEN** B is in the master area, A is in the stack, and B is still focused

### Requirement: Keyboard resize
The user SHALL be able to grow or shrink the focused tiled window by shortcut. In master-stack this adjusts the master ratio; in dwindle it adjusts the ratio of the split containing the window. Ratios SHALL stay between 0.1 and 0.9. Monocle and quarter ignore resize.

#### Scenario: Grow master
- **GIVEN** master-stack with master ratio 0.55 and the master window focused
- **WHEN** the user triggers "grow window"
- **THEN** the master ratio increases by 0.05 and windows re-tile

#### Scenario: Limit
- **GIVEN** master ratio 0.9
- **WHEN** the user triggers "grow window"
- **THEN** the ratio stays 0.9

### Requirement: Mouse resize
When the user finishes resizing a tiled window with the mouse in dwindle or master-stack, the affected ratio SHALL be updated to match the new edge position (within 0.1 to 0.9) and all windows re-tiled. In monocle and quarter, the window SHALL snap back to its tile.

#### Scenario: Drag master edge
- **GIVEN** master-stack on a landscape screen
- **WHEN** the user drags the master window's right edge to 70% of the tiling width
- **THEN** the master ratio becomes 0.7 and the stack fills the remaining 30%

### Requirement: Toggle float
The user SHALL be able to toggle the focused window between tiled and floating, by shortcut. A floating window is removed from the layout and kept above tiled windows. When floated again, it SHALL return to its last floating size and position; the first time, it SHALL be centered at its current size.

#### Scenario: Float then re-tile
- **GIVEN** tiled windows A, B, C
- **WHEN** the user floats B
- **THEN** A and C re-tile to fill the area and B stays above them
- **WHEN** the user toggles float on B again
- **THEN** B is appended to the window order and tiled

### Requirement: Tiled maximize
The user SHALL be able to toggle "tiled maximize" on the focused tiled window, by shortcut. While on, the window fills the tiling area minus outer gaps, stays above the other tiled windows, and the panels stay visible. The other windows keep their tiles. Native KWin fullscreen and maximize SHALL keep working, and fullscreen or maximized windows SHALL be left alone by the tiler until they leave that state.

#### Scenario: Tiled maximize
- **GIVEN** tiled windows A and B with A focused
- **WHEN** the user triggers "tiled maximize"
- **THEN** A covers the tiling area within the gaps and the panel stays visible
- **WHEN** the user triggers it again
- **THEN** A returns to its tile

#### Scenario: Native fullscreen
- **WHEN** a tiled video player enters native fullscreen
- **THEN** the tiler does not move or resize it until it leaves fullscreen, then re-tiles it in its earlier position

#### Scenario: Native maximize
- **GIVEN** tiled windows A, B, C in that order
- **WHEN** the user maximizes B with KWin's own Maximize shortcut
- **THEN** B covers the screen's usable area as KWin sets it, A and C re-tile without B
- **WHEN** the user restores B
- **THEN** the order is A, B, C again

### Requirement: Minimize keeps slot
A minimized tiled window SHALL leave the layout while minimized, and when restored SHALL return to the position in the window order it had before, or the end if that position no longer exists.

#### Scenario: Restore to same slot
- **GIVEN** tiled windows A, B, C in that order
- **WHEN** B is minimized and later restored
- **THEN** the order is A, B, C again

### Requirement: Drag to swap
When the user drags a tiled window with the mouse and drops it with the cursor over another tiled window on the same screen, the two windows SHALL swap positions. Dropping over a different screen SHALL apply the multi-monitor re-tile-on-move rule. Dropping anywhere else SHALL return the window to its tile.

#### Scenario: Swap by drag
- **GIVEN** tiled windows A and B
- **WHEN** the user drags A and drops it with the cursor over B
- **THEN** A and B exchange tiles

#### Scenario: Drop on empty space
- **WHEN** the user drops a dragged tiled window where no other tiled window is under the cursor, on the same screen
- **THEN** the window returns to its tile
