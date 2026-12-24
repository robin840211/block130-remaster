# BLOCK 1.30 remaster

[English](README.md) | [繁體中文](README_zh-TW.md)

An unofficial patch and extension for **BLOCK 1.30**, a freeware breakout game for Windows released by KENTA(22) in 2000.

The original program still runs the game; the fixes and new features come from DLLs that the patcher installs beside it. **Supply your own copy of BLOCK 1.30.**

## What changes from the original

**Runs on current Windows**

- A resizable 960×720 window in place of the 640×480, 256-colour full screen.
- Correct colours and text outlines on modern display drivers.
- The window close button and Alt+F4 save records and settings, as leaving the game does.

**Added**

- **Level editor** on the title screen. Its stage page lists your stages with a preview and lets you play, edit or delete them. Stages are saved as `.txt` files in `custom` and can be shared.
- **Built-in stages as templates.** A stage you have cleared can be copied into the editor as a starting point.
- **Resume for TIME TRIAL.** An unfinished run is remembered; the next time you can continue from the stage you reached with the clock where you left it, or restart.
- **Pause menu on ESC.** In the original, ESC quits the program.
- **Pauses when the window loses focus.** Time lost to that, or to dragging the window, is not added to your record.
- **Alt+Enter** switches to borderless full screen and back.
- **Display settings in OPTIONS**: full screen, window size, scaling and renderer, next to sound and other settings. Changes are kept when you press SAVE.
- **EXIT GAME** on the title screen, with a confirmation.
- **ESC or right-click goes back** in menus and on the ranking and name entry pages, which also have a MAIN MENU item.
- **BGM and SE switches**, and volume adjustment from every pause menu.
- **Three sound packs** (ORIGINAL, ARCADE and CUSTOM folders) that can be switched in OPTIONS. CUSTOM is for your own sounds.

**Unchanged**

- Physics, collisions, items, the 50 stages and the ranking rules all run from the original code.
- `block130.dat` and `block130.sys` keep their format, so existing records carry over.

## Using the patcher

### What you need

Your own copy of the original `block130.exe`. The patcher accepts only this file:

| Original executable | Expected value |
| --- | --- |
| Size | 311,296 bytes |
| SHA-256 | `1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea` |

The game was distributed as the freeware archive `block130.lzh` (November 2000). The author's site (kusoge.net, earlier under interq.or.jp) is no longer online and this project cannot provide the file; look for the site's BLOCK download page in a web archive and extract the archive (7-Zip opens `.lzh`). The same archive is also listed in the Vector software library, a Japanese freeware site: [BLOCK on Vector](https://www.vector.co.jp/soft/win95/game/se148055.html).

### Steps

1. Get `Block130Patcher.exe` from the [latest release](https://github.com/robin840211/block130-remaster/releases/latest), or [build it](docs/BUILD.md), and run it.
2. Paste the original game folder into **Game folder**, use **Browse**, or drop the folder or `block130.exe` onto the window.
3. Check **Output folder**. The default is a folder next to the game, named with `-remaster` added. To update, close the game and choose the existing remaster folder.
4. Optionally place `block_wave.zip` and `block_wave_arcade.zip` (see [Sound](#sound-optional)) beside the patcher to fill **Original** and **Arcade** automatically. You can also browse for a ZIP or paste a WAV folder. Blank fields preserve installed sounds.
5. Click **Patch** and run `block130.exe` in the output folder. Updates replace the program files, `ddraw.ini` and the sound packs you chose this time, while preserving saves, records, settings and custom levels.

Open **Licenses** in the patcher for the project and bundled component terms.

### Sound (optional)

The original `block130.lzh` archive has no audio. Two sound packs can be downloaded separately from the [sound packs release](https://github.com/robin840211/block130-remaster/releases/tag/sounds-1): [`block_wave.zip`](https://github.com/robin840211/block130-remaster/releases/download/sounds-1/block_wave.zip) (ORIGINAL, 18 WAV files) and [`block_wave_arcade.zip`](https://github.com/robin840211/block130-remaster/releases/download/sounds-1/block_wave_arcade.zip) (ARCADE, 20 WAV files). They are the same for every version of the remaster. Choose the installed pack under **OPTIONS → SOUND**. A missing sound is simply not played.

Put your own WAV files in `wave/custom` inside the output folder and select **SOUND PACK: CUSTOM** in OPTIONS. Updates preserve that folder.

The file names are fixed: `ball`, `bgm`, `big`, `block`, `block2`, `change`, `clear`, `close`, `ending`, `error`, `gameover`, `item`, `mugen`, `nameentry`, `open`, `pad`, `ranking`, `reverse`, `small`, `title`, each ending in `.wav`.

### If something goes wrong

| Problem | What to do |
| --- | --- |
| **Patch** disabled | Your `block130.exe` is a different version or was modified; use an untouched 1.30 |
| The picture shimmers or shows nothing | Change RENDERER under OPTIONS > DISPLAY, save and restart. If you cannot see the menu, add `Renderer=direct3d9` or `Renderer=gdi` under `[Display]` in `block130-modern.ini` |

## Controls

| Control | Action |
| --- | --- |
| Move the mouse | Move the paddle |
| Right mouse button | Launch a ball; go back in menus |
| Hold the left mouse button | Lower the paddle; release to spring it up |
| ESC | Pause during play; go back in menus |
| Keyboard | Type your name on the name entry page; Enter starts the game |
| Ctrl+Tab | Release the mouse from the window |
| Alt+Enter | Switch between window and full screen |

TIME TRIAL MODE plays all 50 stages against the clock. Finishing it unlocks FREE MODE, where any stage can be chosen. In the level editor, the left button draws, the right button erases, Ctrl+Z undoes a stroke, and F5 tries the stage.

## Legal

- This is an unofficial fan project and is not affiliated with the original author.
- BLOCK 1.30 is copyright KENTA(22); its sound code uses the EZSound System by Styx. The author does not support modified programs, so please raise questions about this project here rather than contacting them.
- The ORIGINAL sound pack was made by dorari, who holds its copyright. The ARCADE sound pack comes from an early redistribution of the game; its maker is unknown.
- The code and documents in this repository are under the [PolyForm Noncommercial License 1.0.0](LICENSE): free to use, change and share for non-commercial purposes.
- cnc-ddraw and miniz each use an MIT license. See [LICENSES](LICENSES).

Notice: the original terms forbid redistributing the original game in whole or in part. Please read and follow them before using this project. Content in this repository and its releases may be changed or removed without notice at the request of a rights holder; to make such a request, please open an issue.

## More

- [Changelog](CHANGELOG.md)
- [Implementation notes](docs/BUILD.md)
- [Technical report](docs/TECHNICAL_REPORT.md)
