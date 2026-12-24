# Changelog

[English](CHANGELOG.md) | [繁體中文](CHANGELOG_zh-TW.md)

Each entry covers the changes since the previous version tag. The first release is compared with the original BLOCK 1.30.

## [v1.2.1](https://github.com/robin840211/block130-remaster/releases/tag/v1.2.1) — 2026-12-24

### Added

- Type your name on the name entry page with the keyboard. Backspace removes a character and Enter starts the game. The limits are the same as with the mouse: 7 characters.

### Changed

- RESET YOUR DATA also clears the saved TIME TRIAL run, which it used to leave in place.

## [v1.2.0](https://github.com/robin840211/block130-remaster/releases/tag/v1.2.0) — 2026-12-24

### Added

- Set full screen, window size, scaling and renderer under DISPLAY in OPTIONS. Full screen and window size change at once; scaling and renderer apply the next time the game starts.
- Turn the mouse move limit on or off under OTHER in OPTIONS.
- Restore the default settings with DEFAULTS.
- Go back with the right mouse button on the ranking and name entry pages.

### Changed

- OPTIONS is split into DISPLAY, SOUND and OTHER. Volume, BGM, SE and the sound pack sit directly under SOUND.
- Changes made in OPTIONS are kept when you press SAVE, and closing with unsaved changes asks first. The pause menus still keep BGM and SE at once.
- DISPLAY BROKEN BLOCKS is now the BREAK EFFECT switch.
- Display settings saved in the game are stored in `block130-modern.ini` and survive an update.
- The ranking page's EXIT is now MAIN MENU.
- Menu windows on the title screen no longer show the text behind them.
- The YES / CANCEL and error windows are spaced more evenly.

### Fixed

- The game closed when you went from BUILT-IN back to CUSTOM on the stage page and CUSTOM had fewer stages.
- The stage page blinked when BUILT-IN had nothing to list yet.
- RESET YOUR DATA now closes its question after YES. The original left it open.

## [v1.1.0](https://github.com/robin840211/block130-remaster/releases/tag/v1.1.0) — 2026-12-24

### Added

- Browse your custom stages on a stage page with a preview. Play, edit or delete a stage from there.
- Copy a built-in stage into the editor as a template. Stages you have cleared are listed; all 50 appear once FREE MODE is open.
- Undo a stroke in the editor with UNDO or Ctrl+Z.
- Switch to borderless full screen and back with Alt+Enter.

### Changed

- The game pauses when its window loses focus.
- Time lost while the window has no focus, or is being dragged or resized, no longer counts toward your record.
- The window opens on the monitor you are using instead of always the primary one.
- A fast drag in the editor no longer leaves gaps between cells.
- SAVE asks before it replaces the file of another stage. A stage file that cannot be read says so when you play or edit it.
- Leaving the editor returns to the stage page and asks only when there are unsaved changes.

### Fixed

- A mouse with a very high report rate could delay each frame. The game now handles one mouse move per frame; set `LimitMouseMoves=0` under `[Input]` in `block130-modern.ini` to turn this off.

## [v1.0.0](https://github.com/robin840211/block130-remaster/releases/tag/v1.0.0) — 2026-12-22

### Added

- Install the remaster in a separate folder with a standalone Windows patcher. It verifies your original executable and accepts optional sound packs as ZIP files or folders.
- Create, save, share and playtest custom stages in the level editor. Select a brick repeatedly to cycle through its damage states.
- Resume an unfinished TIME TRIAL run. The saved stage starts over with the elapsed time preserved.
- Switch between ORIGINAL, ARCADE and CUSTOM sound packs in OPTIONS. Adjust volume and toggle music and sound effects separately from OPTIONS or any pause menu.

### Changed

- Play in a resizable window that opens at 960 × 720 instead of switching the desktop to 640 × 480.
- Press Esc to pause during play or go back in menus. Right-click also goes back in menus. Exiting from the title screen now asks for confirmation.
- Close the window or press Alt+F4 to save records and settings on exit.

### Fixed

- Corrected black screens, purple sprite backgrounds and missing text outlines on modern Windows.
