# Changelog

[English](CHANGELOG.md) | [繁體中文](CHANGELOG_zh-TW.md)

Each entry covers the changes since the previous version tag. The first release is compared with the original BLOCK 1.30.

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
