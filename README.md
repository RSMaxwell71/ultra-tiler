# ultra-tiler

> **Disclaimer: the next section is tongue in cheek.** ultra-tiler is a hobby project for one person's two monitors. It is not revolutionary, it has no users to speak of, and it will break on the next Plasma update until someone rebuilds it. The plain description starts at "What it actually is".

## This is so awesome

Behold. ultra-tiler is the most awesome tiling window manager ever written for exactly one landscape screen and exactly one portrait screen. Other tilers tile. ultra-tiler *tiles with conviction*.

- **Windows go where they belong.** Not where they want. Where they *belong*.
- **Rounded corners.** Twelve whole pixels of curvature. Your windows have never felt so friendly.
- **A glowing accent border** on the focused window, so you never again wonder which window you are typing into. (You will still type into the wrong one. That one is on you.)
- **Soft shadows** that politely stop at the gap instead of falling on your neighbors. Good fences, good neighbors.
- **Compiled C++.** Faster than a script. Measurably? No. Spiritually? Yes.
- **A version guard** that refuses to load after a Plasma update, so it can never crash your session with stale code. It also never tiles anything until you rebuild. Safety first.
- **More than 150 tests.** All passing. Some of them even test things.

Experts agree*: once you tile a portrait screen in dwindle, you never go back.

<sub>*The expert is the author.</sub>

## What it actually is

Tiling for KWin 6.8.4+ (Wayland) that tiles each screen with a layout suited to its shape, so a landscape screen and a portrait screen work side by side. It is a compiled KWin effect: it also draws rounded corners, a border on the focused window and soft shadows on borderless tiles.

Layouts: dwindle (spiral), master-stack, monocle, quarter, rows (full-width, stacked). On a portrait screen, master-stack puts the master on top and dwindle splits top/bottom.

Dialogs open centered over the window that opened them: their parent, or for parentless prompts like polkit's agent, the window that was focused just before.

Tiles respect each window's minimum size: a split moves so the window on each side gets at least its minimum width or height, as long as the other side keeps its own. When that is not enough, dwindle moves the newest window to another tile with room or turns splits, those you toggled last. Only when a screen still cannot give every tiled window its minimum do windows float, latest first, centered over where their tile would be until there is room again.

## Before you install

Run only one tiler. Disable any other tiling script (Krohnkite, Polonium, Bismuth, the former ultra-tiler script) in System Settings > Window Management > KWin Scripts.

KDE will not give ultra-tiler a key that another action already holds. Free these first in System Settings > Keyboard > Shortcuts, or give ultra-tiler other keys there: Meta+D ("Peek at Desktop"), Meta+Ctrl+Arrows ("Switch One Desktop ..."), Meta+1...9 and Meta+Shift+1...9, and any keys of a former tiler.

## Build

Needs the KWin development files (Arch: `kwin`), `cmake`, `extra-cmake-modules` and `ninja`.

```sh
git clone https://github.com/RSMaxwell71/ultra-tiler.git && cd ultra-tiler
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure
```

## Install, update, uninstall

```sh
sudo pacman -U "$(scripts/rebuild.sh)"    # build the package, run the tests, install or update
sudo pacman -R ultra-tiler                # uninstall
```

`scripts/rebuild.sh` builds a pacman package from this checkout (`packaging/arch/PKGBUILD`), prints its path and installs nothing itself. When the build or the tests fail it exits non-zero and leaves no package.

Then enable "ultra-tiler" in System Settings > Window Management > Desktop Effects.

## After a Plasma update

The plugin uses KWin internals and only loads in the KWin version it was built for. After KWin is updated, ultra-tiler stays off (windows are not tiled, KWin logs that the effect needs a rebuild) until you rebuild and install it again:

```sh
sudo pacman -U "$(scripts/rebuild.sh)"
```

Log out and back in afterwards, so KWin loads the new build.

plasma-keeper, the author's tool for looking after a Plasma desktop (not public yet), does this automatically. ultra-tiler does not need it.

## Default shortcuts

Change them in System Settings > Keyboard > Shortcuts > KWin ("Ultra-tiler: ..."). If you use plasma-keeper, it sets the keys below itself, except tiled maximize, which it leaves without a key.

| Action | Keys |
|---|---|
| Move window left/right/up/down | Meta+Arrows |
| Swap left/right/up/down | Meta+Shift+Arrows |
| Half tile left/right/top/bottom (same key again releases) | Meta+Ctrl+Arrows |
| Focus left/right/up/down | no default key |
| Grow / shrink window | Meta++ / Meta+_ (Meta+Shift+= / Meta+Shift+-) |
| Increase / decrease master count | Meta+I / Meta+D |
| Toggle split (dwindle) | Meta+J |
| Toggle float | Meta+T |
| Tiled maximize (keeps gaps and panels) | Meta+Ctrl+F |
| Focus next screen | Ctrl+Alt+Tab |
| Move window to next screen | Ctrl+Alt+Shift+Tab |
| Switch to desktop 1-9 (created if it does not exist) | Meta+1 ... Meta+9 |
| Send window to desktop 1-9 and follow it (created if needed) | Meta+Shift+1 ... Meta+Shift+9 |
| Toggle scratchpad | Meta+S |
| Send to / take out of scratchpad | Meta+Alt+S |

KWin's own fullscreen (Meta+F) and maximize keep working; the tiler leaves those windows alone until they return.

Move takes the window out of its tile and into the neighboring tile in that direction (in dwindle it splits that tile); at the screen edge it moves to the screen on that side. Swap exchanges two tiles. Half tile pins the window to that half of its screen and the other windows tile in the remaining half; one half window per screen.

In monocle, focus right/down goes to the next window and left/up to the previous one.

## Settings

Open **ultra-tiler settings** from the application launcher (or the configure button next to ultra-tiler in Desktop Effects, whose page has a button that opens it). Changes are staged until you click Apply, which saves them to the active profile, writes them all at once and reloads the effect; KWin is never restarted. Discard drops them; closing with unapplied changes asks first. Save as, Rename and Delete in the profile bar act on profile files at once. Stored values the tiler rejects are listed at the top of the window.

### Profiles

A profile is the whole set of settings, saved as `~/.config/ultra-tiler/profiles/<name>.conf` (plain KConfig, easy to diff or copy). The bar at the bottom saves the current values as a new profile, switches profiles (which stages their values), renames, deletes and reverts. The profile last applied is the active one (`activeProfile` in kwinrc, never inside a profile file), and the app warns when the live settings differ from it. On first start the live settings become the profile `default`. Names are 1 to 64 letters, digits, spaces, `-` or `_`, with no space at either end; Save as and Rename refuse a name that exists.

### Command line

```sh
ultra-tiler-settings --apply-profile work   # write "work" to kwinrc, make it active, reload the effect
ultra-tiler-settings --save-active          # copy the live settings into the active profile ("default" if none)
ultra-tiler-settings --show-active --json   # {"differs":["opacity"],"matches":false,"name":"work"}
```

Give exactly one action; anything else exits with status 2. A profile that is missing or cannot be read exits with status 1 and leaves kwinrc alone. With no active profile, `--save-active` saves to `default`, or `default-2` and so on when that name is taken.

### plasma-keeper

The active profile is the single source of truth for ultra-tiler's settings. plasma-keeper reads `--show-active --json` to find drift and runs `--apply-profile <name>` to restore it; when plasma-keeper writes one of ultra-tiler's keys itself, it runs `--save-active` right after, so the profile follows. ultra-tiler does not depend on plasma-keeper: the contract is these options and the file layout.

### What can be set

- Layout for landscape screens and for portrait screens (default dwindle for both)
- Per-screen overrides: `connector:layout`, comma separated, e.g. `DP-2:monocle`. Layout names: `dwindle`, `master-stack`, `monocle`, `quarter`, `rows`. Connector names come from `kscreen-doctor -o`.
- Lone window size per screen: `key:size`, comma separated, e.g. `portrait:half-height`. The key is a connector or `landscape`/`portrait`; a connector entry wins over its orientation, and with neither the size is `full`. Sizes: `full` (default), `half-height` (top half), `half-width` (left half). With two or more windows the screen tiles as usual.
- Default master ratio (0.1-0.9) and master count
- Inner and outer gaps in pixels (default 8), smart gaps (no gaps for a single window; default off)
- Hide title bars on tiled windows
- Float, center and ignore lists: window class or title, comma separated. A class entry also matches the last part of a reverse-DNS class (`kcalc` matches `org.kde.kcalc`). Titles match by substring. A centered window opens floating in the middle of the focused window's screen, shrunk to fit if larger; ignore beats center, center beats float. A window floated automatically is tiled once its class, title or size limits no longer match; a window floated with toggle float stays floating.
- Window opacity (default 95 %; 100 turns it off): every window ultra-tiler tiles, floats or shows from the scratchpad is drawn at that opacity, focused or not. The always-opaque list (class or title, matched like the float list; default `steam,steam_app_*,haruna,firefox,google-chrome`) fullscreen windows and pop-ups (dialogs, password prompts, centered windows) stay opaque; in every list, an entry ending in `*` matches a class prefix, e.g. `steam_app_*` for Steam games; windows ultra-tiler skips or ignores are drawn as KWin draws them.
- Corner radius (default 14 px; 0 leaves corners to KWin, so decorated windows keep their theme's rounding). Fullscreen and maximized windows, and a window that fills its screen edge to edge, have square corners.
- Focus border width (default 2 px, 0 = none) and color: the color scheme's accent, or a custom color
- Focus glow size (default 15 px, 0 = none) and strength (default 40 %): a soft glow in the border's color around the focused window, stopping at the gap
- Shadow size (default 24 px, 0 = none) and strength, for tiled windows without a title bar

Settings of the former script are copied over the first time the plugin starts.

## Log

ultra-tiler writes one line for each decision: how a new window is handled and why, windows filed onto another screen, screens added, removed or renamed, layout changes, each shortcut (and why it did nothing), and the settings keys that changed. Read this session's lines:

```sh
journalctl --user -b -t kwin_wayland -g ultra-tiler
```

To see more (skipped windows such as panels and pop-ups, and Wayland size-limit events) or less, set the "ultra-tiler" category to debug, warning or off in KDebugSettings (`kdebugsettings`), then log in again.

## Development

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure
```

Layout and state logic lives in `src/core` (no KWin dependency, tested with Qt Test). `src/effect` connects it to KWin, `src/app` is the settings app and its command line (with the profile code in `src/core/profile.*`), and `src/kcm` is the Desktop Effects page that opens the app. `src/kcm/ultratiler.kcfg` lists every setting with its type and default; the app reads it, and tests check it against the tiler's defaults.

Never load an untested build into your own session: a crash in KWin closes every app. Test in a nested KWin, which has its own D-Bus session, config and two outputs like the host:

```sh
scripts/nested.sh start                     # headless KWin with the build from build/bin
scripts/nested.sh run kwrite &              # a client inside it
scripts/ut-action.sh UltraTilerMoveRight    # invoke a shortcut, then print the tiler state
scripts/ut-js.sh 'win("kwrite").minimized = true'    # run KWin script code, then print the tiler state
scripts/nested.sh run build/bin/ut-input drag 600 700 1900 400    # Meta + left-button drag
scripts/nested.sh shot /tmp/nested.png      # screenshot
scripts/nested.sh stop
```

Every script answers `--help`. Tab completion for `nested.sh`'s subcommands and `ut-action.sh`'s shortcut names:

```sh
scripts/completion.sh fish | source      # fish
source <(scripts/completion.sh bash)     # bash
```

`scripts/rebuild.sh` announces its stages (1 check, 2 build and test, 3 package) on stderr; when one fails, its last line says which stage it stopped at and which did not run.

## License

Copyright (C) 2026 Scott Maxwell. GPL-3.0-or-later: see [LICENSE](LICENSE). Not a KDE project.
