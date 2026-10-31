# BLOCK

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
| ESC | Save records and exit |

TIME TRIAL MODE contains 50 stages and ranks your total completion time. Complete all stages to unlock stage selection in FREE MODE.

OPTIONS provides volume adjustment, record reset, fragment effects, and sound pack selection.

Click **SOUND PACK** to switch between **ORIGINAL** and **ARCADE**. The selection takes effect immediately and plays the title sound. The game saves your choice and starts with ORIGINAL on its first launch.

| Sound pack | Sound directory |
| --- | --- |
| ORIGINAL | `bin\wave\original` |
| ARCADE (rooster version) | `bin\wave\arcade` |

## LEVEL EDITOR

Choose **OPTIONS → LEVEL EDITOR**. Select an object on the right, then hold the left mouse button over the grid to place it. Right-click to erase.

| Control | Action |
| --- | --- |
| NEW | Create an empty stage |
| NAME | Enter a filename using letters, digits, underscores, or hyphens, up to 24 characters |
| SAVE | Save the stage; an existing file with the same name is updated |
| LOAD | Select a saved stage; use PREV/NEXT to change pages |
| TEST / F5 | Try the current stage |
| ESC / F5 during a trial | Return to the editor |
| BACK / ESC while editing | Return to the title screen |

A trial returns to the editor after you clear the stage or run out of balls. A stage needs at least one breakable object.

Custom stages are stored in `bin\custom`, which is created at startup. Share a stage's `.txt` file; the recipient can put it in their own `custom` directory and open it with LOAD.

| Message | Action |
| --- | --- |
| SAVED / LOADED | The stage was saved or loaded |
| FAIL: ADD BREAKABLE BLOCK | Add a breakable object |
| FAIL: INVALID FORMAT / INVALID BLOCK | Check the stage file or obtain another copy |
| FAIL: INVALID NAME | Choose another filename, such as `my_level` |
| FAIL: SAVE / LOAD | Check read/write access to the `custom` directory and file |
| FAIL: CUSTOM FOLDER | Create a `custom` directory in the game directory |
