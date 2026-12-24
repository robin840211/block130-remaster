# BLOCK 1.30 remaster: disassembly, compatibility patches, and extensions

[English](TECHNICAL_REPORT.md) | [繁體中文](TECHNICAL_REPORT_zh-TW.md)

The current architecture preserves the original game's machine code, recovers its data and calling interfaces, and connects new C implementations to extend it. Much of the physics, collision handling, items, drawing, and control flow still executes inside the original EXE. Buildable C source provides the editor, menus, audio controls, and compatibility handling. This supports incremental additions while retaining the original behavior and assets.

The title screen displays `Version 1.30 remaster`. This report brings together the implementation, decompiled material, build manifests, and historical test records. The evidence table identifies the versions covered by earlier tests.

## 1. What actually runs

```mermaid
flowchart TD
    EXE[block130.exe: original game and embedded assets]
    SHIM[B130D.dll: compatibility and extensions]
    RENDER[B130R.dll: cnc-ddraw display compatibility]
    SCREEN[OpenGL window: 960×720]
    OLD[Original functions: physics, fonts, audio, animation, state machine]
    FILES[wave packs, custom stages, settings and records]
    EXE -->|imports DirectDrawCreate| SHIM
    SHIM -->|forwards DirectDrawCreate| RENDER
    RENDER --> SCREEN
    SHIM -->|redirects selected CALLs and entries| EXE
    SHIM -->|calls recovered interfaces| OLD
    SHIM <--> FILES
```

| File/module | Responsibility |
| --- | --- |
| `block130.exe` | Original game machine code, atlas, 50 built-in stages, and Windows entry point, with three fixed on-disk patches. |
| `B130D.dll` | Project extension layer: atlas upload repair, sound packs and volume controls, menus, editor, trials, and input flow. |
| `B130R.dll` | Pinned cnc-ddraw v7.1.0.0, implementing the legacy DirectDraw interface and presentation. |
| `ddraw.ini` | Window size, scaling, presentation backend, and update timing. Display settings saved in OPTIONS are copied into it at startup. |
| `block130-modern.ini` | Sound pack, BGM/SE switches, display settings and the mouse move limit, relative to the EXE directory. |
| `block130.dat`, `block130.sys` | Original records and settings, opened relative to the process current working directory (CWD). |
| `block130-run.sav` | One unfinished TIME TRIAL run, saved beside the EXE. |
| `wave/original`, `wave/arcade`, `wave/custom` | Selectable sound folders beside the EXE. CUSTOM holds the player’s own WAV files. |
| `custom` | Exchangeable custom stage TXT files, relative to the EXE directory. |
| `LICENSES/` | Original BLOCK 1.30 copyright notice (2000-11-02), Remaster license and renderer notices. |

A DLL is a compiled machine-code module loaded into the same process as the EXE. It can read the original game's memory and call its functions; the game can also jump into the DLL's new functions. `B130D.dll` carries the new implementation, while `B130R.dll` provides modern display compatibility.

Implementation entry points are [compat.c](../src/compat.c), [editor.c](../src/editor.c) and [options.c](../src/options.c).

## 2. Building a usable map of the EXE

Analysis starts with a fixed sample: a 32-bit x86 PE, 311,296 bytes, with image base `0x400000`. Its SHA-256 is:

```text
1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea
```

Fixing the sample gives every instruction address, data location, and patch point a specific target. The builder checks both the original EXE hash and the original bytes at each patch site. Fixed-address extensions depend on this version's memory layout.

Three complementary paths establish the map:

1. **PE and resource analysis:** identify imported Windows/DirectX functions, sections, strings, and embedded resources; locate window initialization, graphics, and stage data.
2. **Disassembly and decompilation:** use Ghidra 11.4.2 headless to export functions, cross-references, and C representations, then infer roles from strings, API calls, and data access.
3. **Runtime verification:** inspect game memory and images in an isolated desktop process to check static inferences against execution.

Ghidra's `FUN_0040xxxx` and `DAT_004xxxxx` names derive from addresses. Behavioral interpretation supplies descriptive names and structure definitions. A function reading paddle coordinates, ball positions and velocities before updating collisions and brick types identifies physics work. An array traversed in `0x490`-byte steps for 390 entries identifies the block layout.

| Address (VA) | Confirmed role |
| --- | --- |
| `0x4012d0` | Original stage initialization, including blocks, fragments, and initial gameplay state. |
| `0x402290` | DirectDraw initialization. |
| `0x402420` | Original atlas loader. |
| `0x4026c0`, `0x4028e0` | Font drawing and text width. |
| `0x4029f0` | Paddle, ball, and collision physics. |
| `0x406c00` | Gameplay rendering. |
| `0x407fa0` | Frame update and state dispatch. |
| `0x409030` | Original window message procedure. |
| `0x421308` | Game state value. |
| `0x4290d8` | Start of 390 block records. |

File offsets address bytes on disk; virtual addresses (VA) address the loaded image. Import-string patches use offsets, while runtime calls use VAs. PE sections define their mapping. [Microsoft PE format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)

Ghidra identified 342 functions and exported C for 341, with 44 gameplay functions collected separately. Seventy-seven functions contain decompiler warnings; the sole failed export is in CRT math code. These counts measure decompiler output coverage. A complete source rebuild still requires global types, x87 floating-point stack recovery, and API interfaces. See [SOURCE_MAP.md](../analysis/SOURCE_MAP.md) and `source-map.json`.

## 3. Recovering graphics, transparency, and stages

Two resources in the EXE provide the main data:

| Resource | Contents | Interpretation |
| --- | --- | --- |
| `BITMAP` | 640×272, 8-bit DIB | A shared atlas of bricks, fonts, paddle graphics, and icons; pixels store palette indices. |
| `DATA` | 161×136, 4-bit DIB | Colored stage objects arranged as 10 stages across and 5 down. |

Stages can be read as color-coded data tables. Each occupies a 16×27 atlas region, of which 15×26 cells are used. For stage `s`, column `x`, and row `y`:

```text
atlas_x = (s % 10) * 16 + 1 + x
atlas_y = floor(s / 10) * 27 + 1 + y
```

The original loader's color branches map colors to object types. This mapping produces `stages.json` and the buildable `stage_loader.c`. The 50 stages contain 19,500 cells. Verification covers types, adjacent collision flags, and clear-target counts. Reinjecting unchanged JSON reproduces the original EXE byte for byte; the historical single-cell edit changed one byte within DATA.

Built-in stages continue to load from the EXE's DATA resource. Editor stages load from TXT and become the same native block records. The editor can therefore represent damage types produced during collisions as well as types available in DATA's initial color codes.

Resource extraction and injection are implemented in [recover_assets.py](../tools/recover_assets.py); the buildable recovery module is [stage_loader.c](../analysis/src/stage_loader.c).

## 4. Presenting the original game in a modern window

The original requests exclusive `640×480×8-bit` mode and presents through DirectDraw surfaces, color keys, BltFast, and Flip. ESC still exiting the game during a black screen pointed the investigation at presentation and initialization. The black screen and sub-3-FPS behavior were observed with the unmodified executable on a modern system. The original exclusive mode was kept off the active desktop, so the single cause of that historical low frame rate remains experimentally unresolved.

The EXE receives three on-disk changes:

| File offset | Change | Purpose |
| --- | --- | --- |
| `0x1a05c` | Replace `DDRAW.dll` with equal-length `B130D.dll` | Load the replacement DirectDrawCreate export. |
| `0x8eca` | Change the window creation style | Create a hidden overlapped window, then let the renderer size and show it. |
| `0x906c` | Check the sprite surface before activation restoration | Restore only after the surface exists. |

The third patch follows a reproduced initialization fault: in windowed mode, `WM_ACTIVATEAPP` can enter surface restoration early. The original checked the DirectDraw object while the sprite surface was still unallocated, causing a null-pointer access at `0x4025a6`. Checking the later-created sprite surface closes that initialization gap.

`B130R.dll` services the original DirectDraw operations through cnc-ddraw. The supplied configuration uses OpenGL presentation (falling back to GDI when OpenGL is unavailable), a 960×720 window, smooth scaling (cnc-ddraw's built-in Catmull-Rom filter, used because `shader=` is empty), and approximately 60 Hz Flip emulation. Internal coordinates remain 640×480; the display layer scales presentation while the original collision coordinates remain usable.

Atlas upload now reads DIB pixels directly, locks the surface, copies indexed pixels using its pitch, unlocks it, and sets the color key. This preserves meaningful source indices in the compatibility surface.

An early functional probe measured approximately 59.055–61 game-loop FPS over eight seconds, with an active ball and the remaining breakable count falling from 55 to 46. The measurement was cross-checked with image contents. The game's own FPS display uses a different historical estimate and can show different values.

## 5. Transparency and font shadows

Atlas transparency uses palette index 71 (`0x47`), whose RGB is magenta `(255,0,255)`. The original sets both color-key bounds to 71 with `SetColorKey` and draws with the source-color-key flag. Other palette indices can carry visible purple artwork.

Upload preserves index 71 and lets the original color-key composition handle it. The atlas contains 113,204 transparent-marker pixels; sampled composited frames contained zero pixels with that transparent index.

Font shadows involve reserved entries in the 8-bit display palette. Atlas index 255 is dark `(4,4,4)`, while the effective display palette reserves 255 as white. Copying indices directly makes the font's dark edge white. The white stage background also uses framebuffer index 255.

The uploader reads back the effective palette and remaps source entries changed by reserved colors to the nearest visible color, preserving transparent index 71. The verified mapping was source 255→destination 0 and source 0→destination 3, with other indices retained. This restores the dark font edge while keeping the white framebuffer background.

The shadow correction compared all 174,080 atlas pixels against the expected palette conversion with zero differences, followed by comparison with a reference screenshot of the title screen. See the [atlas uploader](../src/compat.c).

## 6. Connecting new features to the original game

Windows resolves `DirectDrawCreate` through the EXE's imports. After the imported module becomes `B130D.dll`, the custom DLL exports the same name and calling convention. Its first call installs the extension hooks, then forwards DirectDraw creation to `B130R.dll`.

`DllMain` stores the module handle and disables unnecessary thread notifications. Installation occurs in `DirectDrawCreate`. `B130R.dll` loads through `LoadLibraryExW` using its full path beside the extension DLL, and `GetProcAddress` resolves its export. [LoadLibraryExW documentation](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw)

| Hook technique | Use | Execution behavior |
| --- | --- | --- |
| Replace a `CALL` target | Frame entry, title, version label, sound loading, trial result text | Redirect the selected call site to a new function. |
| Write a `JMP` at function entry | Atlas upload, OPTIONS, volume and pause UI | Route callers into the replacement implementation. |
| Trampoline | Retain original FREE MODE pause drawing | Save complete overwritten instructions, execute them, then jump back to the original function. |
| Chain WndProc | Scene-specific ESC, right-click, and editor input | Install through `SetWindowLongPtrA` and forward remaining messages. |

At these x86 sites, relative CALL/JMP instructions use five bytes:

```text
relative_distance = target_address - (patch_address + 5)
```

Installation checks the original instruction bytes or CALL target, temporarily grants write access with `VirtualProtect`, restores protection afterward, and calls `FlushInstructionCache`. The three disk patches introduce the extension; the additional redirects modify the current process memory.

Calling original functions requires their ABI: parameter passing, stack cleanup, return values, and data layout. Disassembly confirms stdcall for sound Load/Play/SetVolume and cdecl for text/menu helpers. Instruction and `ret` behavior establish these details; a wrong convention can corrupt the stack and fail later.

C structures and compile-time size/offset checks fix the native block size at `0x490` and ball size at `0x28`. The original code can use records populated by the DLL. See [original_layout.h](../src/original_layout.h).

## 7. Integrating each extension

The rooster sound pack comes from an archived Loxa 2000 distribution. Archive provenance, WAV hashes, and original-name mappings are recorded in the [sound manifest](../assets/arcade-wave-sources.json). The current choices are ORIGINAL, ARCADE and CUSTOM.

Twenty original sound-load CALLs route through a path adapter selecting `wave/original`, `wave/arcade` or `wave/custom`. The original engine creates and plays the buffers. Switching releases old slots, loads the new pack, restores each slot's default attenuation, and reapplies BGM/SE switches. Slots are grouped by purpose; DirectSound secondary-buffer attenuation mutes each group while retaining master volume and playback position. Settings persist in `block130-modern.ini`. Missing or invalid sounds retain the loader's empty-slot handling.

A drawing wrapper preserves the original logo and copyright screen and draws five entries in order — GAME START, RANKING, LEVEL EDITOR, OPTIONS and EXIT GAME. New C code controls OPTIONS, ADJUST VOLUME, and pause panels while calling original functions for fonts, icons, and slider graphics.

TIME TRIAL saves one run to `block130-run.sav` at stage entry, on END GAME and when the window closes during play. After a clear, the next stage is saved if one remains. On the next TIME TRIAL, RESUME? appears before name entry. CONTINUE restores the player and rankings, initializes the saved stage from the beginning and restores the stage and total times. RESTART invalidates the save and opens name entry. CANCEL returns to mode selection. Reaching the ending also invalidates the save.

New dialogs reuse the original animation helpers. Those helpers operate on a global 56-byte dialog record, so each new panel keeps a private record. For each synchronous call, the adapter saves the native slot, installs the panel state, invokes original draw/open/close helpers, retrieves the updated state, and restores the native slot. Panels retain independent animation state with the original timing and borders.

The editor uses a 15×26 grid of 32×16 cells and the original atlas. A level file starts with `BLOCK130 LEVEL 1`, followed by 26 rows of 15 integers: `-1` is empty and `0..17` are native object types. Loading completes parsing and validation before replacing the draft. Saving completes a temporary file before replacing the destination. Errors distinguish format, object type, filename, and missing breakable targets.

Trials use the original runtime:

1. Snapshot persistent rankings, times, unlock status, stage, and mode.
2. Call original stage initialization to prepare balls, paddle, and runtime state.
3. Rebuild all 390 block records from the draft, including types, adjacency flags, fragment initial values, and clear count.
4. Enter the original READY/GO state and run original physics and collisions.
5. Reuse result animation, sound, and click acknowledgment on clear/death, then return to editing and restore persistent state.

TRY AGAIN rebuilds READY immediately and hands the contracting pause panel to the native pause slot for continued drawing. BACK TO EDITOR switches immediately. The chained WndProc handles ESC/right-click by scene and forwards other messages.

Damage variants use existing native types: `0↔1`, `2→3→4→2`, `7↔8`, `10↔11`, and `16↔17`. Repeated selection cycles those values, which survive saving and trials. Original collision code controls durability and transitions, including ball-size and directional-hit rules for some bricks.

## 8. Verification on an isolated desktop

Probes create an unshown Win32 desktop with `CreateDesktop` and launch a test copy there. Window messages provide keyboard and mouse events; process-local GetCursorPos/SetCursorPos hooks use private coordinates. Original READY, paddle, and pause cursor positioning stays within the probe's coordinate model.

Images come from indexed game surfaces converted to PNG with the effective palette. State and frame counts are read at confirmed memory addresses. Audio probes use silent PCM fixtures preserving original formats and durations, and inspect paths, buffer state, and actual GetVolume results. Whether the recordings sound right still needs a listening check.

| Probe | Coverage |
| --- | --- |
| [verify_isolated.py](../tests/verify_isolated.py) | Boot, title and play: eight seconds of play at approximately 59–61 FPS, active ball and block updates, atlas and palette capture, ESC exit. |
| [verify_sound_packs.py](../tests/verify_sound_packs.py) | Loaded buffer paths per pack, repeated switching, held clicks, persistence across restarts, empty packs. |
| [verify_dialog_audio.py](../tests/verify_dialog_audio.py) | Native panel expansion and contraction, BGM/SE buffer volumes, regular and FREE MODE controls. |
| [verify_editor.py](../tests/verify_editor.py) | Every selectable object, save/load, invalid files, native trial records, pause menu, result return and persistent-state restoration. |
| [verify_navigation.py](../tests/verify_navigation.py) | ESC and right-click paths through the title, original menus, ranking and name entry. |
| [verify_actions.py](../tests/verify_actions.py) | Immediate retry and editor return, change-sound calls, persistent-state restoration, immediate exit. |
| [verify_damage.py](../tests/verify_damage.py) | Five damage cycles, one change per held click, selection memory, TXT save/load, native trial records and the title text. |
| [verify_recovery.py](../tests/verify_recovery.py), [verify_stage_loader.c](../tests/verify_stage_loader.c) | Independent C loader comparison for 50 stages and 19,500 cells. |

These probes cover static analysis, data comparisons, and isolated-process execution. Full 50-stage completion, all computers/DPI/GPU backends, and every audible audio combination require their own validation. Each probe writes a JSON report under `obj/verify/` that records the hashes of the executable, DLL, configuration and probe, so a result stays tied to its build.

## 9. Source recovery status

| Layer | Current state | Further work |
| --- | --- | --- |
| Assets and stages | Recovered atlas, transparency index, 50-stage JSON, and resource injection tools. | Edit assets and existing stages. |
| Original semantics | Decompiled C, addresses, and cross-references for most functions. | Continue tracing rules and call sites. |
| Independent recovered module | `stage_loader.c` builds and matches original data. | Use as the loading foundation for a full rebuild. |
| New implementation | Buildable C for compatibility, editor, menus, and audio controls. | Extend features and rebuild B130D.dll. |
| Entire game rebuilt from source | Original physics, global data, platform interfaces, and the full state machine still need recovery. | Assemble a standalone buildable game project. |

Decompilation expresses machine code in a C-like form. Original variable names, comments, and project organization usually disappear during compilation and must be reconstructed. The original x87 calculations leave `extraout_ST*` and `unaff_*` expressions that require comparison with instructions and execution.

The current architecture supports stage, interface, flow, and some item-behavior extensions. Major physics, coordinate-system, multiplayer, or cross-platform changes benefit from recovering core state and platform boundaries. Modules can become buildable C one at a time, reconnect to the original game for behavioral comparisons, and eventually support a new EXE entry point.

## 10. Three approaches to a single executable

The original EXE already embeds its atlas and built-in stages. Audio, settings, records, and editable `custom` stages are external. Code integration, distribution packaging, and mutable data storage are separate choices.

| Approach | Distribution form | Engineering work | Effect on the current game |
| --- | --- | --- | --- |
| Self-extracting distribution EXE | Transfer one file; execution creates working files. | Embed EXE, DLLs, settings, and assets; extract to a versioned location and launch. | Closest to the playable build and retains its architecture. |
| Integrate extension code and renderer into PE | One program EXE, with external sounds/stages as needed. | Add sections, bootstrap, imports/relocations, and initialization, or rebuild available components into linked modules. | Retains original machine code with substantial packaging/loading work. |
| Full source rebuild | Link recovered core, extensions, and backend into one project. | Recover physics/state, platform interfaces, resource/audio loading, and verify behavior. | Best long-term extensibility, with greater potential to change subtle original behavior. |

Self-extracting distribution is the most direct packaging simplification. It needs stable locations for sound packs, stages, and saves, plus update and concurrent-launch handling. New sound packs, `custom`, and `block130-modern.ini` use the EXE directory. Original `block130.dat`/`block130.sys` use relative filenames and therefore CWD. A launcher must arrange asset/EXE location and CWD separately, or redirect the original save paths before selecting a stable user-data location. Launching from another directory or extracting to temporary storage makes this distinction relevant.

PE integration must account for work normally performed by the Windows loader: sections, imports, relocations, and possible TLS initialization. Embedded DLL bytes need a loading or relinking strategy. The current EXE statically imports B130D.dll, which Windows resolves before its entry point; an embedded bootstrap also requires restructuring that dependency. [Microsoft PE format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)

The custom DLL's source can be made into a linkable module. cnc-ddraw also supplies source; its DLL entry, global state, resources, and configuration need evaluation before confirming static integration. The MIT license accompanies the adopted component. [cnc-ddraw v7.1.0.0 license](https://github.com/FunkyFr3sh/cnc-ddraw/blob/v7.1.0.0/LICENSE)

A full rebuild makes separate DLLs a linking and deployment choice. Windows still provides system APIs, and external custom stages/saves support editing and exchange.

For easier sharing, a single distribution package is the most direct choice. For gameplay extension, the current DLL architecture supports substantial changes. For fully maintainable game source, incremental core recovery is the priority. Physics and state recovery can proceed independently of the number of distributed files.

## 11. Repository layout and build entry points

| Location | Contents |
| --- | --- |
| `original/` | Local original EXE, assets and source archives; ignored by Git. |
| `bin/` | Current playable EXE, DLLs, settings, custom stages, and wave packs; ignored by Git. |
| `release/` | Standalone patcher output, ignored by Git. |
| `obj/` | MSBuild writes the extension DLL to `native/` and extracts dependencies into `deps/`. The PowerShell build writes its DLL and `build-manifest.json` directly to `obj/`. Git ignores this directory. |
| `assets/wave/original/`, `assets/wave/arcade/` | Local WAV packs: 18 ORIGINAL files and 20 ARCADE files; ignored by Git. |
| `analysis/generated/` | Local recovered resources, atlases, stages and decompiler output; ignored by Git. |
| `toolchain.local/` | Local Ghidra, JDK and Python libraries for the recovery tools. |
| [src/compat.c](../src/compat.c) | DirectDraw forwarding, atlas repair, audio, and native-menu integration. |
| [src/editor.c](../src/editor.c) | Editor, trials, title menu, dialogs, version text, and input flow. |
| [src/options.c](../src/options.c) | OPTIONS panels, saved settings, and their startup copy into `ddraw.ini`. |
| [src/level_file.c](../src/level_file.c) | TXT parsing, validation, and writing. |
| [tools/build_compat.ps1](../tools/build_compat.ps1) | MSVC x86 `/O2 /MT /LD /W4 /WX`; produces `obj/B130D.dll` and a source manifest. |
| [patcher/install.cpp](../patcher/install.cpp) | Original EXE verification, three byte patches, renderer and audio packaging. |
| [tools/Invoke-Recovery.ps1](../tools/Invoke-Recovery.ps1) | Resource extraction and Ghidra decompilation into `analysis/generated/`. |
| [analysis/SOURCE_MAP.md](../analysis/SOURCE_MAP.md) | Resource formats, addresses, memory layout, and recovery operations. |

From the repository root, rebuild the extension and update the game directory:

```powershell
msbuild .\block130-remaster.sln /m
Start-Process .\release\Block130Patcher.exe -ArgumentList '--source original --output bin' -Wait -NoNewWindow
```

The first build downloads and verifies cnc-ddraw 7.1.0.0 and miniz 3.1.2. The cache and intermediate files live in `obj/`. The offline patcher embeds both DLLs, configuration and licenses. Add `--original assets/wave/original --arcade assets/wave/arcade` or pass ZIP paths to install optional sounds. The installer puts license files in `LICENSES/` inside the game folder. Run `python tests/verify_patcher.py` with `original/block130.exe` to test the installer.

The extension rests on four recovered contracts: fixed version/addresses, native structures, correct calling conventions, and reproducible image/state verification. DLL loading connects new code to the original game; reverse engineering establishes the shared rules that let them operate together.
