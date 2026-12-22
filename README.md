# BLOCK 1.30 remaster

[English](README.md) | [繁體中文](README_zh-TW.md)

An unofficial patch and extension for **BLOCK 1.30**, a freeware breakout game for Windows released by KENTA(22) in 2000.

The original program still runs the game. This project adds a small DLL beside it that fixes it for current Windows and adds a few features. **The repository contains none of the original game's files; you supply your own copy and build the package yourself.**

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

## Build it yourself

You need:

- Windows
- Python 3
- Visual Studio 2022 or Build Tools, with **Desktop development with C++**
- Your own copy of BLOCK 1.30

1. Create a folder named `original` in the repository root and put your `block130.exe` in it. It must be this exact file, or the build stops:

   | | |
   | --- | --- |
   | Size | 311,296 bytes |
   | SHA-256 | `1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea` |

   The game was distributed as the freeware archive `block130.lzh` (November 2000). The author's site (kusoge.net, earlier under interq.or.jp) is no longer online and this project cannot provide the file; look for the site's BLOCK download page in a web archive, extract the archive (7-Zip opens `.lzh`), and check the result against the values above.

2. From the repository root, in PowerShell:

   ```powershell
   & .\tools\build_compat.ps1
   python .\tools\build_patch.py
   ```

3. Run `bin\block130.exe`.

The second step downloads the pinned [cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) v7.1.0.0 renderer once. Rebuilding keeps your records and settings in `bin`.

### Sound (optional)

The `block130.lzh` archive contains no sound; the game plays whatever WAV files the player puts in its `wave` folder. The author's download page offered an optional sound effect set contributed by dorari, who holds its copyright, and some later redistributions of the game came with a set of their own. This project provides none of them. Without sound files the game builds and plays silently.

The simplest way to add sound is to put your WAV files in `bin\wave\custom` and choose **SOUND PACK: CUSTOM** in OPTIONS. That folder is created by the build and is never replaced by a rebuild. The ORIGINAL and ARCADE packs are filled at build time from `assets\wave\original` and `assets\wave\arcade`, if you put files there. A missing file or folder is simply skipped.

The file names are fixed: `ball`, `bgm`, `big`, `block`, `block2`, `change`, `clear`, `close`, `ending`, `error`, `gameover`, `item`, `mugen`, `nameentry`, `open`, `pad`, `ranking`, `reverse`, `small`, `title`, each ending in `.wav`.

### If something goes wrong

| Problem | What to do |
| --- | --- |
| `SHA-256 does not match` | Your `block130.exe` is a different version or was modified; use an untouched 1.30 |
| `MSVC x86 tools not found` | Install the **Desktop development with C++** workload |
| The picture shimmers or shows nothing | In `bin\ddraw.ini`, change `renderer=opengl` to `direct3d9` or `gdi` |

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
- BLOCK 1.30 is copyright KENTA(22); its sound code uses the EZSound System by Styx. The original terms forbid redistributing the program in whole or in part, so **please do not share the original files or a built `bin` folder**. The author does not support modified programs; do not send them questions about this project.
- The optional sound effect set from the author's site is copyright dorari.
- The code and documents in this repository are under the [PolyForm Noncommercial License 1.0.0](LICENSE): free to use, change and share for non-commercial purposes.
- cnc-ddraw is used under its MIT license; see [LICENSES](LICENSES).

If you hold rights in the original game and want something here changed or removed, please open an issue.

## More

- [Implementation notes](docs/BUILD.md)
- [Technical report](docs/TECHNICAL_REPORT.md)
