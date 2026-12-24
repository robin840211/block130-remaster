# Compatibility source

[English](BUILD.md) | [繁體中文](BUILD_zh-TW.md)

`compat.c`, `editor.c`, `options.c`, and `level_file.c` build the 32-bit `B130D.dll`. It forwards DirectDraw creation to the pinned cnc-ddraw `B130R.dll` and replaces Block 1.30's bitmap uploader with an indexed surface copy. The uploader reads back the effective palette and translates source colors changed by reserved palette entries to their nearest opaque color. This maps the bitmap's dark index 255 to black index 0 while the framebuffer's index 255 remains white. Source color key 71 and unaffected indices are preserved.

The renderer stores and composites the original 640×480 indexed surfaces in memory, then presents through OpenGL (GDI scaling shimmered on some 1600×900 displays; the renderer falls back to GDI if OpenGL is unavailable) at the configured window size. `ddraw.ini` sets `game_handles_close=true`, so the window close button and Alt+F4 reach the game's own close path, which saves records and settings; without it the renderer ends the process directly and nothing is saved. It also uses 960×720, nearest-neighbor scaling, 60 Hz flip emulation, and windowed presentation. The game keeps its original rules, graphics, sound engine, and save format.

The SOUND page of OPTIONS includes a SOUND PACK row with three choices: ORIGINAL, ARCADE and CUSTOM. Clicking it reloads the selected pack immediately and plays its title sound. SAVE stores the selection in the executable-adjacent `block130-modern.ini`, section `Audio`, key `SoundPack`; the initial value is `original`. Files load from `wave/original`, `wave/arcade` or `wave/custom` relative to the executable. Missing sounds follow the original loader's silent empty-slot behavior.

## Build

Open `block130-remaster.sln` with Visual Studio 2022 (Desktop development with C++) and build Release / Win32. Alternatively, run these commands in Developer PowerShell. The first builds the standalone tool. The second installs the game from your local copy.

```powershell
msbuild .\block130-remaster.sln /m
Start-Process .\release\Block130Patcher.exe -ArgumentList '--source original --output bin' -Wait -NoNewWindow
```

The first build downloads and verifies cnc-ddraw 7.1.0.0 and miniz 3.1.2. The cache and intermediate files live in `obj/`. The offline patcher embeds both DLLs, configuration and licenses. Add `--original assets/wave/original --arcade assets/wave/arcade` or pass ZIP paths to install optional sounds. The installer puts license files in `LICENSES/` inside the game folder. Run `python tests/verify_patcher.py` with `original/block130.exe` to test the installer.

| File offset | Change |
| --- | --- |
| `0x1a05c` | Import `B130D.dll` for DirectDraw creation |
| `0x8eca` | Create a hidden overlapped window; renderer sizes and shows it |
| `0x906c` | Handle activation restoration after the sprite surface exists |

At runtime the shim redirects the loader at VA `0x402420` to `upload_bitmap`, using the original cdecl signature. The binary has a fixed image base of `0x400000`. Resource dimensions and format, the loader bytes, Lock results and destination pitch are checked before copying.

The OPTIONS routine at `0x40a5c0` is replaced with C code in `options.c` that reuses the original dialog animation, bitmap font and renderer-adjusted cursor. It draws a category panel (DISPLAY, SOUND, OTHER, then SAVE, DEFAULTS and CLOSE) beside a settings panel; RESET YOUR DATA still opens the original child dialog; its CALL at `0x408458` goes through a wrapper that, once YES has reset, closes the dialog (the original never did) and clears `block130-run.sav`. On the name entry page `WM_CHAR` is queued and applied before the original page draws: printable ASCII, 7 characters, Backspace, and Enter for the page's last item. Settings stay in a working copy until SAVE writes `[Display]`, `[Input]` and `[Audio]` in `block130-modern.ini`. Full screen (cnc-ddraw's toggle message) and window size (multiples of 320×240 inside the monitor's work area) apply at once (the size change is sent to the renderer as a size drag, `WM_ENTERSIZEMOVE` / `WM_SIZING` / `WM_EXITSIZEMOVE`, because it rebuilds its output only when one ends); scaling and renderer are copied into `ddraw.ini` before `B130R.dll` loads on the next start. On the title screen the dialog draw at `0x40a970` is wrapped to fill the panel area first, so panels there are opaque. The title wrapper at CALL `0x408431` retains the original logo and footer, adds LEVEL EDITOR and EXIT GAME to the three original menu items. Twenty verified startup calls to the original stdcall sound loader at `0x40db50` are redirected to the pack path adapter. The original loader itself remains intact. Switching frees the twenty slots through `0x40ddd0`, reloads them, and restores the original per-slot attenuation through `0x40e3b0`; the primary-buffer volume controlled by ADJUST VOLUME remains unchanged.

cnc-ddraw: [v7.1.0.0 source](https://github.com/FunkyFr3sh/cnc-ddraw/tree/v7.1.0.0), [MIT license](https://github.com/FunkyFr3sh/cnc-ddraw/blob/v7.1.0.0/LICENSE). The build downloads its release DLL and includes its license.

## Isolated runtime probe

```powershell
python .\tests\verify_isolated.py --seconds 8 --play
```

The probe defaults to `bin`; `--source` selects another build and `--work-dir` selects its separate test directory. It creates an unshown Win32 desktop, launches a verified patched copy with silent assets, captures the indexed surfaces, reads the original frame-history counter, and exits through the title ESC confirmation. `--play` supplies process-local cursor coordinates and window messages to enter the first stage and follow a ball, then returns through END GAME. The resulting JSON and PNGs default to `obj/verify/gdi-v3/`; JSON includes executable, DLL, configuration and probe hashes. Python needs Pillow for image output.

This measures the game loop and indexed frame contents. Foreground mouse scaling, audio output and GPU presentation require their respective runtime checks.

To verify the sound selector on an unshown desktop:

```powershell
python .\tests\verify_sound_packs.py --work-dir .\obj\verify\sound-packs
```

The probe creates silent PCM copies with the WAV files' original formats and lengths. It checks loaded buffer paths and slot counts, repeated switching and held-click behavior, persistence across process restarts, the volume dialog and empty-pack behavior. Its working directory must be new. The report distinguishes these checks from audible-output verification.

## Level editor

`editor.c` owns the editor UI, executable-relative `custom` directory, filename selection, and playtest lifecycle. The canvas uses the original 15×26 grid, 32×16 cells, and bitmap atlas. Mouse input is scoped to the editor through a chained WndProc. ESC opens the trial pause menu, returns through original dialogs and screens, and opens an exit confirmation from the bare title. Right-click cancels menus while gameplay retains right-click launch and the editor retains right-click erase. Ranking and name entry use ESC for back navigation. Editor controls stay visible; errors and successful saves use modal notices.

The frame CALL at `0x40900a` dispatches editor rendering or the original `0x407fa0` frame. Playtest calls `0x4012d0` for runtime initialization and replaces all 390 block records, including fragments, adjacency masks and breakable count. Draw CALLs at `0x4081a6`, `0x40821d`, `0x408261`, and `0x4082b1` retain original gameplay rendering and append the trial hint. Trials enter state 2 for the original READY/GO sequence and retain state 4/8 for result animation, audio, and the original phase-nonzero click acknowledgment. The clear wrapper at `0x408266` temporarily sets the stage timer to INT_MAX so the original ranking scan skips insertion, then restores time/place. Four text call hooks replace result prompts and suppress record-only labels during trials. A custom pause menu freezes the original frame and offers retry, editor return, and cancel; retry restores the persistent snapshot before restarting. Rank tables, stage times/places, total elapsed/rank, unlock, stage and mode are restored on trial return or window close.

`level_file.c` provides transactional parsing and validation. Files contain `BLOCK130 LEVEL 1`, followed by exactly 26 rows of 15 space-separated integers. `-1` is empty; supported atlas types are `0..17`. At least one breakable block is required. UTF-8 BOM and CRLF are accepted. Save writes a temporary file in `custom` and replaces the destination after a complete successful write.

MSBuild compiles `obj/native/B130D.dll` and embeds it in the patcher alongside the verified renderer. The separate development workflow uses `tools/build_compat.ps1` to record source and DLL hashes in `obj/build-manifest.json`. Only `tools/build_patch.py` checks that manifest before copying `obj/B130D.dll`.

```powershell
python .\tests\verify_editor.py --work-dir .\obj\verify\editor
```

The editor probe checks startup directory creation, every selectable object, erase, save/replace, load and empty opening of unreadable files, original runtime block records, launch, ESC return, clear/death return and persistent-memory restoration. It uses absent audio assets for silence. `test_level_file.c` separately exercises text parsing and writing using standard C. From a Visual Studio developer prompt:

```powershell
cl /nologo /W4 /WX /Isrc tests\test_level_file.c src\level_file.c /Feobj\test_level_file.exe /Foobj\
.\obj\test_level_file.exe
```

To check title and original-menu back navigation with silent sound fixtures:

```powershell
python .\tests\verify_navigation.py --work-dir .\obj\verify\navigation
```

The input probe replaces both GetCursorPos and SetCursorPos in the test process, keeping native READY/paddle/pause cursor positioning inside the private test coordinates.

## Shared dialog audio controls

`audio_controls.h` shares the native atlas slider and BGM/SE switches between ADJUST VOLUME and both pause flows. Audio settings use `BGM` and `SE` in the existing Audio ini section, defaulting to 1. Slots 5 and 15–18 form BGM; the remaining slots form SE. Secondary-buffer attenuation is remembered through the original volume hook and applied after loading; muting uses -10000 without changing master volume or playback position.

Editor notice, browser, and pause panels use private copies of the original 56-byte dialog record. A synchronous adapter saves the native slot, invokes the original reset/draw/open/close helpers, retains the updated local state, and restores the slot. Dismissal and loading run after the closing animation completes. Trial retry initializes READY immediately and hands the closing panel to native pause slot 2; editor return switches immediately with the native change sound. Leaving the editor (MAIN MENU or ESC) opens a confirmation panel: LEAVE EDITOR? when the stage matches its last save or load, otherwise SAVE / DISCARD / CANCEL, driven by a flag set whenever a cell changes and cleared by a successful save, load or NEW. NEW and LOAD go through the same panel before they clear or list anything. Leaving resets the stage, name, selected brick and variants and file list. Notices are shown as a titled dialog (STAGE SAVED, or SAVE/TEST/LOAD FAILED) with two lines of explanation. In a trial result the click acknowledgment is swallowed; a key opens the pause menu, and while it is open the READY, clear or game-over animation keeps drawing behind it, as in the original game. Unreadable stage files load as an empty stage without the edited flag.

A time-trial run is stored in `block130-run.sav` beside the executable (magic, version, valid flag, name, stage, total and stage times, the per-stage time and place arrays, and the rank word); writes ignore errors and the file is never deleted, only marked invalid. A frame hook saves on entering state 2, and window close and the regular pause END GAME save the current values (a cleared stage is stored as the next one); the ending (state 0x10) and RESTART mark it invalid.

When name entry (state 0x80) is reached in time-trial mode with a valid save, the frame hook resets the mode dialog, returns to the title and opens a RESUME? panel. CONTINUE restores name, stage, places and rank, runs the original stage initialization and then puts the saved stage and total times back; CANCEL reopens the mode dialog. The title's phase and timer are put back as they were at the click, so the title is neither set up again nor replays its sound behind the panel. Name entry is wrapped at `0x40848e`: it draws a MAIN MENU item and, like ESC, resets the mode dialog slot and returns to the title. The OK row is patched down one row (`0x40b42a`, `0x40baf0`), so SPACE, BACK SPACE, MAIN MENU and OK are evenly spaced two rows apart.

Every pause menu (regular, FREE MODE stage select, editor trial) has an ADJUST VOLUME item that opens the volume dialog (dialog slot 1, shared through `audio_volume_*`) in front of it; the pause rows ignore the mouse until it closes, and ESC or right-click closes only the child (`top_dialog` now treats slot 1 as the top dialog during play too). The FREE MODE stage panel is one row taller (height 28) and its CANCEL row moves down one row by patching the two row constants at `0x40861e` and `0x408d76`, leaving GOTO THIS STAGE, ADJUST VOLUME and CANCEL evenly spaced; the original rows still do the work. The title wrapper draws five items at rows 232-360: GAME START, RANKING, LEVEL EDITOR, OPTIONS, and EXIT GAME, which opens the same confirmation as ESC.

To verify the OPTIONS panels, their prompts and the settings they save:

```powershell
python .\tests\verify_options.py --source .\obj\pkg_run
```

To verify audio switches, native overlay animations, and shared pause controls with silent PCM fixtures:

```powershell
python .\tests\verify_dialog_audio.py --work-dir .\obj\verify\dialog-audio
```

The probe reads actual secondary-buffer volume through GetVolume and checks the editor panel animation phases. Title exit confirmation uses the same native animation adapter; YES requests the normal window-close path immediately, without a close sound or contraction.

The title version draw call at `0x405dea` displays `Version 1.30 remaster` with the original font. The original EXE and HUD version strings remain 1.30. Repeated palette selection cycles native damage types (0/1, 2/3/4, 7/8, 10/11, 16/17); the existing renderer and collision code retain their durability.

## Repository layout and persistence

| Path | Purpose |
| --- | --- |
| `original/` | Original game files and source archives, kept locally and ignored |
| `bin/` | Built game package: executable, DLLs, settings, `custom` and `wave`; ignored |
| `release/` | Standalone patcher output, ignored by Git. |
| `obj/` | MSBuild writes the extension DLL to `native/` and extracts dependencies into `deps/`. The PowerShell build writes its DLL and `build-manifest.json` directly to `obj/`. Git ignores this directory. |
| `assets/wave/original/`, `assets/wave/arcade/` | Sound packs, kept locally and ignored; `assets/arcade-wave-sources.json` records the arcade recordings' source |
| `analysis/generated/` | Recovered resources and decompiler output written by `tools/Invoke-Recovery.ps1`; ignored |
| `toolchain.local/` | Local Ghidra, JDK and Python libraries for the recovery tools |

The extension resolves `wave`, `custom`, `block130-modern.ini` and `block130-run.sav` from the executable directory. Original `block130.dat` and `block130.sys` use relative filenames against the process current working directory. Launching with the game directory as CWD keeps these files together.

Recovery and implementation analysis continue in the [technical report](TECHNICAL_REPORT.md) and [source map](../analysis/SOURCE_MAP.md).
