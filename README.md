# BLOCK 1.30 remaster

[English](README.md) | [繁體中文](README_zh-TW.md)

An unofficial patch and extension for **BLOCK 1.30**, a freeware breakout game for Windows released by KENTA(22) in 2000.

The original program still runs the game. This project adds a small DLL beside it that fixes it for current Windows and adds a few features. **Supply your own copy of BLOCK 1.30.**

## What changes from the original

**Runs on current Windows**

- A resizable 960×720 window in place of the 640×480, 256-colour full screen.
- Correct colours and text outlines on modern display drivers.
- The window close button and Alt+F4 save records and settings, as leaving the game does.

**Added**

- **Level editor** on the title screen. Stages are saved as `.txt` files in `custom` and can be shared.
- **Resume for TIME TRIAL.** An unfinished run is remembered; the next time you can continue from the stage you reached with the clock where you left it, or restart.
- **Pause menu on ESC.** In the original, ESC quits the program.
- **EXIT GAME** on the title screen, with a confirmation.
- **ESC or right-click goes back** in menus, and name entry has a MAIN MENU item.
- **BGM and SE switches**, and volume adjustment from every pause menu.
- **Three sound packs** (ORIGINAL, ARCADE and CUSTOM folders) that can be switched in OPTIONS. CUSTOM is for your own sounds.

**Unchanged**

- Physics, collisions, items, the 50 stages and the ranking rules all run from the original code.
- `block130.dat` and `block130.sys` keep their format, so existing records carry over.

## Using the patcher

1. Get `Block130Patcher.exe` from this repository's Releases, or [build it](docs/BUILD.md), and run it. Paste the original game folder into **Game folder**, use **Browse**, or drop the folder or `block130.exe` onto the window.
2. Check **Output folder**. The default is a sibling folder ending in `-remaster`. To update, close the game and choose the existing Remaster folder.
3. Optionally place `block_wave.zip` and `block_wave_arcade.zip` beside the patcher to fill **Original** and **Arcade** automatically. You can also browse for a ZIP or paste a WAV folder. Blank fields preserve installed sounds.
4. Click **Patch** and run `block130.exe` in the output folder. Updates replace the program files, `ddraw.ini` and matching selected sounds while preserving saves, records and custom levels.

Open **Licenses** for the project and bundled component terms. See [Build instructions](docs/BUILD.md) to compile from source.

| Original executable | Expected value |
| --- | --- |
| Size | 311,296 bytes |
| SHA-256 | `1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea` |

The game was distributed as the freeware archive `block130.lzh` (November 2000). The author's site (kusoge.net, earlier under interq.or.jp) is no longer online and this project cannot provide the file; look for the site's BLOCK download page in a web archive and extract the archive (7-Zip opens `.lzh`). The patcher accepts only the file matching the values above.

### Sound (optional)

The `block130.lzh` archive contains no sound; the game plays whatever WAV files the player puts in its `wave` folder. The author's download page offered an optional sound effect set contributed by dorari, who holds its copyright, and some later redistributions of the game came with a set of their own. This project provides none of them. Without sound files the game plays silently.

Put your own WAV files in `wave/custom` inside the output folder and select **SOUND PACK: CUSTOM** in OPTIONS. Updates preserve that folder.

The file names are fixed: `ball`, `bgm`, `big`, `block`, `block2`, `change`, `clear`, `close`, `ending`, `error`, `gameover`, `item`, `mugen`, `nameentry`, `open`, `pad`, `ranking`, `reverse`, `small`, `title`, each ending in `.wav`.

### If something goes wrong

| Problem | What to do |
| --- | --- |
| **Patch** disabled | Your `block130.exe` is a different version or was modified; use an untouched 1.30 |
| The picture shimmers or shows nothing | In `ddraw.ini`, change `renderer=opengl` to `direct3d9` or `gdi` |

## Controls

| Control | Action |
| --- | --- |
| Move the mouse | Move the paddle |
| Right mouse button | Launch a ball; go back in menus |
| Hold the left mouse button | Lower the paddle; release to spring it up |
| ESC | Pause during play; go back in menus |
| Ctrl+Tab | Release the mouse from the window |

TIME TRIAL MODE plays all 50 stages against the clock. Finishing it unlocks FREE MODE, where any stage can be chosen. In the level editor, the left button draws, the right button erases, and F5 tries the stage.

## Legal

- This is an unofficial fan project and is not affiliated with the original author.
- BLOCK 1.30 is copyright KENTA(22); its sound code uses the EZSound System by Styx. The author does not support modified programs; do not send them questions about this project.
- The optional sound effect set from the author's site is copyright dorari.
- The code and documents in this repository are under the [PolyForm Noncommercial License 1.0.0](LICENSE): free to use, change and share for non-commercial purposes.
- cnc-ddraw and miniz each use an MIT license. See [LICENSES](LICENSES).

Notice: the original terms forbid redistributing that program in whole or in part. Please read and follow them before using this project. Content here may be changed or removed without notice at the request of a rights holder; to make such a request, please open an issue.

## More

- [Implementation notes](docs/BUILD.md)
- [Technical report](docs/TECHNICAL_REPORT.md)
