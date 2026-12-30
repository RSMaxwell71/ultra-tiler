# scratchpad Specification

## Purpose

Provides one hidden holding area for windows the user wants within reach but out of the layout, shown over the current screen on demand.

## Requirements

### Requirement: Send to scratchpad
The user SHALL be able to send the focused window to the scratchpad, by shortcut. The window leaves any layout, leaves fullscreen and maximize, and is hidden (minimized). Sending a window that is already in the scratchpad SHALL take it out and tile it on the current screen.

#### Scenario: Send tiled window
- **GIVEN** tiled windows A, B with B focused
- **WHEN** the user triggers "send to scratchpad"
- **THEN** B is hidden and A fills the tiling area

#### Scenario: Take out
- **GIVEN** scratchpad window S is shown and focused
- **WHEN** the user triggers "send to scratchpad"
- **THEN** S leaves the scratchpad and is tiled on the current screen

#### Scenario: Send a fullscreen window
- **GIVEN** a fullscreen window W
- **WHEN** the user sends it to the scratchpad and shows the scratchpad
- **THEN** W is shown at the scratchpad size, not fullscreen

### Requirement: Toggle scratchpad
The user SHALL be able to show or hide all scratchpad windows, by shortcut. When shown, they appear floating and kept above, centered on the screen with the cursor, sized to 60% of that screen's tiling area, on the current virtual desktop; the last one shown is focused. Hiding minimizes them again.

#### Scenario: Show on portrait screen
- **GIVEN** a scratchpad window S and the cursor on the portrait screen
- **WHEN** the user triggers "toggle scratchpad"
- **THEN** S appears centered on the portrait screen, above tiled windows, and is focused

#### Scenario: Hide
- **GIVEN** the scratchpad is shown
- **WHEN** the user triggers "toggle scratchpad"
- **THEN** all scratchpad windows are hidden and the tiled layout is unchanged

#### Scenario: Empty scratchpad
- **GIVEN** no windows in the scratchpad
- **WHEN** the user triggers "toggle scratchpad"
- **THEN** nothing changes

### Requirement: Scratchpad window closed
A scratchpad window that closes SHALL be removed from the scratchpad without affecting any layout.

#### Scenario: Close while shown
- **WHEN** a shown scratchpad window is closed
- **THEN** the scratchpad holds the remaining windows and tiled windows do not move
