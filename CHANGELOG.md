# Changelog

All notable changes to Pac2600Comp, newest first. The version number in the file `VERSION` is the one of the newest entry.

## How the numbers work

A version is three numbers, **big.feature.fix** (for example 1.2.3):

- **big** goes up only if what the game does by default changes (this is not intended: the default is the original game), or if files that people keep (`settings.ini`, recordings) would stop working.
- **feature** goes up when something new is added: an option, a screen, a tool. New things are off by default and never change the game.
- **fix** goes up for a repair, a better document, a test or a build change that adds nothing new.

The Git tag of a published release is `vX.Y.Z` (for example `v1.0.0`). Three older tags mark milestones of the work and are not releases: `v0.1.0`, `0.5.0-native` and `1.0.0-preservation` (the permanent baseline of the game: no later change may alter what the game does at that tag).

## [Unreleased]

- **Scaling (Graphics options):** Fill (standard) or Sharp (whole-number steps), remembered between runs; it replaces the picture keys 1 to 5.
- **Output filter (Sound options):** Off (standard), Soft or Warm, remembered between runs, as in the other Pac-Man ports.
- **An achievement earned is more than a notice (G7):** a short four-note chime (volume and mute apply), one pulse on the pad (rumble) and 1.5 seconds of gold on the light bar (light bar), as in the other Pac-Man ports.

- The long explanations under the menu rows are gone (Game, Graphics, Sound and the other choosing pages show only the rows and the keys line); the box is as high and as wide as its rows need. The Controls and Change bindings pages still show the bindings, and the Achievements and Statistics pages the text of the marked entry.
- The menu box keeps its size and place while the mark moves from row to row (it is as high as the longest explanation of the page); before, the box grew and shrank with each explanation, which moved the rows away from under the mouse pointer.
- Mouse in the Escape menu (C7): moving over a row marks it, the left button does what Enter does (on a row that holds a value, the left half of the row steps back and the right half steps on), the right button goes back like Esc, the wheel moves the mark. The pointer shows in full screen while the menu is open. Keys and pads work as before.
- Auto-pause (Escape menu, Control options; off by default): the menu opens when the window is left or a game pad is unplugged. The game itself is unchanged.
- The light bar of a PlayStation pad has a setting now: Control options > Light bar, On (the default, as before) or Off (the light is put out); kept in settings.ini as `light_bar`. The rumble row is now called Vibration. Its levels are now Off / Light / Heavy, as in the other Pac-Man ports (Strong was renamed Heavy; an older settings file that says `strong` still works).
- Quit from the menu asks "Really quit?" first (the safe answer, No, is marked; the window's close button still closes at once).
- Control options layout (standard across the ports): the page opens on a Device row (Keyboard, Xbox pad, PlayStation pad; Left/Right) and the bindings of that device are listed beside it at once; "Change bindings..." (was "Change keys...") sits directly under the Device row. With a pad shown the buttons are fixed, so Change bindings is greyed ("keyboard only") and skipped by Up/Down.
- Change keys (C3): Control options > Change bindings opens a page where each game action has two keys of the player's choice (it replaces the "Keyboard: Both / Arrows / WASD" row, whose old saved value becomes the starting keys). Enter waits for a key, Delete empties a place, a key used elsewhere changes places, Esc/Enter/Delete/F1/F7/F11/1-5 are kept for the window; "Reset keys" puts the usual ones back; Restore Defaults leaves them. The F1 list shows the chosen keys. Only keyboard keys for now (pad buttons are fixed). Player 2 uses the same keys.
- A pad each in a two-player game (the console has two joystick ports): with two pads connected, the first pad plays player 1's turns and the second pad player 2's; one pad plays both turns; the keyboard plays every turn. Before a game begins, the second pad's Start (Options) swaps the pads so that whoever starts is player 1; Control options > Swap pads 1 and 2 does it by hand. Only the input routing changes: recordings still replay (the recorded input is what the console got).
- Restore Defaults (main page of the Escape menu, above Quit): asks first on a question page (No is marked; Esc also goes back), then Yes puts every choice in the menu back to its first-start value without restarting the game. Achievements and statistics are not touched. (It was "Restore the standard settings", pressed twice.)
- Vibration now starts on Heavy, like the other Pac-Man ports (it was Off). A settings.ini with `rumble=off` or `rumble=light` keeps that choice; one without the line gets Heavy.

## [1.0.0] - 2026-10-29

The first public version.

### The game

- Plays the Atari 2600 game *Pac-Man* (1981) with its own rebuilt game code, picture and sound, with no emulator inside. Its memory, picture and sound are identical to the original's after every frame in 70 recorded games (439,680 frames) and 120 games with random input (2,400,000 frames).
- Runs at the console's own speed (59.9227 pictures a second), shows the picture in its true 12:7 pixel shape, and keeps the ghost flicker, as the original does.
- The game itself is not included: the program asks for the player's own copy of the game file and checks its size and SHA-1 before it starts.

### Added (optional, and off by default unless the original look needs it)

- A menu (Esc) that pauses the game and explains each row: **Game options** (game 1 to 8, one or two players taking turns, the two difficulty switches, frame rate, frame counter), **Graphics options**, **Sound options**, **Control options**, **Achievements** and **Statistics**.
- Smoother motion at 30, 75, 120 and 144 pictures a second, or unlocked (60, the original look, is the default).
- Looks: backgrounds around the picture (black, ambient glow, solid colour, gradient, arcade panel, TV bezel), three CRT filters (CRT-Lottes, CRT-Geom, GDV NTSC 2600), HDR highlights on an HDR screen, TV type (colour or black and white), soft glow, five picture modes, fullscreen.
- Sound: volume and mute.
- Controls: arrow keys, W A S D or both; PlayStation (DualShock 4, DualSense) and Xbox game pads, with the menu, the difficulty switches and the TV type on the pad's buttons; a light bar that follows the game and optional rumble on a DualShock 4.
- The 14 achievements of the RetroAchievements set, worked out offline, and statistics of your own play (games, time, high score, wafers, power pills, ghosts, times caught, most extra lives, longest game), kept between runs.
- Recording a game and playing it back exactly.

### Fixed

- The original's 8 and 9 extra lives are now drawn and counted as the original does.
- The program no longer crashes when Windows takes the graphics device away.
- A mistyped command-line option is no longer taken for a game file.
- The shader files in a fresh Windows clone are no longer changed by line-ending conversion.

### The project

- Licensed under the GNU General Public License, version 2 or later; notices and credits for everything from others are in `THIRD_PARTY_NOTICES.md`.
- A README with screenshots, a build guide, and write-ups of how it works and how the game was preserved.
- Tests that need no game file run on GitHub on every change; a release zip is built by a script and scanned so that it can hold no game file.

## [0.5.0] - 2026-10-26

A milestone (tag `0.5.0-native`), not published. The program that is played now runs on the rebuilt game code; the Stella emulator stays only in a reference program used by the tests.

## [0.1.0] - 2026-10-25

A milestone (tag `v0.1.0`), not published. The first working PC program: a window around the Stella emulator running the original game, with sound, keyboard and pad, a remembered window, and recordings.
