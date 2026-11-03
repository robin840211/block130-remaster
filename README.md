# BLOCK 1.30 remaster

[English](README.md) | [繁體中文](README_zh-TW.md)

Open `bin\block130.exe`.

The game opens in a 960×720 window. Drag a window edge to resize it.

1. Select **GAME START**.
2. Select **TIME TRIAL MODE**.
3. Enter a name and select **START**.

| Control | Action |
| --- | --- |
| Move the mouse | Move the paddle left or right |
| Right mouse button | Launch a ball |
| Hold the left mouse button | Lower the paddle |
| Release the left mouse button | Spring the paddle upward |
| Other keyboard keys | Pause |
| Ctrl+Tab | Release the mouse |
| ESC | Open the pause menu during play; go back in menus; open exit confirmation on the title screen |
| Right-click in a menu | Go back one level |

TIME TRIAL MODE contains 50 stages and ranks your total completion time. Complete all stages to unlock stage selection in FREE MODE.

A TIME TRIAL run in progress is remembered in `block130-run.sav` beside the game. It is saved each time a stage begins, and again when you leave through END GAME or close the window. The next time you choose TIME TRIAL MODE, a **RESUME?** window shows the name, stage, total time and time spent on the current stage: **CONTINUE** restarts that stage with the clock where you left it, **RESTART** forgets the run and goes on to name entry, and **CANCEL** returns to MODE SELECT. Finishing all 50 stages ends the run. Only a completed run reaches the ranking, and FREE MODE keeps no progress.

OPTIONS provides volume adjustment, record reset, fragment effects, and sound pack selection.

Drag the slider in **ADJUST VOLUME** between MIN and MAX. **BGM** switches background music on or off; **SE** switches sound effects on or off. These settings are saved automatically. Every **PAUSE** menu (regular play, FREE MODE stage select and editor trials) has an **ADJUST VOLUME** item that opens this same window; ESC, right-click or **CLOSE** returns to the pause menu.

Click **SOUND PACK** to switch between **ORIGINAL** and **ARCADE**. The selection takes effect immediately and plays the title sound. The game saves your choice and starts with ORIGINAL on its first launch.

| Sound pack | Sound directory |
| --- | --- |
| ORIGINAL | `bin\wave\original` |
| ARCADE (rooster version) | `bin\wave\arcade` |

## LEVEL EDITOR

Choose **LEVEL EDITOR** on the title screen. Select an object on the right, then hold the left mouse button over the grid to place it. Right-click to erase. Click the selected brick again to cycle between intact and damaged versions; blue bricks have two damage stages.

| Control | Action |
| --- | --- |
| NEW | Create an empty stage; asks first if the current stage has unsaved edits |
| NAME | Enter a filename using letters, digits, underscores, or hyphens, up to 24 characters |
| SAVE | Save the stage; an existing file with the same name is updated |
| LOAD | Select a saved stage; use PREV/NEXT to change pages. Asks about unsaved edits before showing the list, and nothing is replaced until you pick a stage. A file whose content cannot be read opens as an empty stage |
| TEST / F5 | Try the current stage |
| ESC during a trial | Open TRY AGAIN / BACK TO EDITOR / CANCEL |
| MAIN MENU / ESC while editing | Ask before returning to the title screen |

Leaving always asks first. NEW and LOAD ask the same way (SAVE, DISCARD or CANCEL) when the stage has unsaved edits. For leaving, if the stage has edits that are not saved, **SAVE** writes it and leaves (a failed save stays in the editor with the message), **DISCARD** leaves without saving, and **CANCEL** returns to the editor; otherwise choose **YES** or **CANCEL**. Leaving clears the stage, name and selected bricks, so the next visit starts with an empty editor.

Trials begin with READY/GO, and the READY animation stays on screen behind the pause menu. Clearing the stage or running out of balls plays the result animation and stays on it; press ESC or any key (not a mouse button) to open the menu, so extra clicks cannot send you back to editing. A stage needs at least one breakable object.

In the pause menu, **TRY AGAIN** restarts the trial, **BACK TO EDITOR** returns to editing, and **CANCEL** resumes the trial. ESC or right-click closes the menu.

Save results and errors appear in a dialog. Close it with **OK**, ESC, or right-click. The controls remain visible along the bottom.

On the title screen, the **EXIT GAME** item or ESC opens **EXIT GAME?**. Choose **YES** to save records and exit, or **CANCEL**, ESC, or right-click to return to the title screen.

ESC returns from RANKING to the title screen, and from name entry to the title screen; name entry also has a **MAIN MENU** item that does the same.

Custom stages are stored in `bin\custom`, which is created at startup. LOAD lists `.txt` files whose names use only letters, digits, underscores and hyphens (up to 24 characters); other files are not shown. Share a stage's `.txt` file; the recipient can put it in their own `custom` directory and open it with LOAD.

| Message | Action |
| --- | --- |
| STAGE SAVED | The file name and its location are shown; close the dialog and continue editing |
| LOADED | The stage is ready |
| SAVE / TEST FAILED: NO BREAKABLE BLOCK | Add a breakable object |
| SAVE FAILED: THE NAME CANNOT BE USED | Choose another filename, such as `my_level` |
| SAVE / LOAD FAILED: THE FILE COULD NOT BE WRITTEN / READ | Check read/write access to the `custom` directory and file |
| THE CUSTOM FOLDER IS MISSING | Create a `custom` directory in the game directory |
