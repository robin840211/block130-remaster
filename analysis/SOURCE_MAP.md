# BLOCK 1.30 source recovery

[English](SOURCE_MAP.md) | [繁體中文](SOURCE_MAP_zh-TW.md)

## Available material

[src/stage_loader.c](src/stage_loader.c) is a standalone C99 stage-loading module. It recovers all 50 original stages, each with 15×26 cells, block types, initial collision flags, and clear-target counts. [src/original_layout.h](../src/original_layout.h) defines the confirmed ball and block memory layouts.

`generated/stages.json` supports stage editing; `tools/recover_assets.py inject` writes the data into another game executable. The original program has a 50-stage limit. Increasing the count also requires changes to code limits and related structures.

`generated/block130_decompiled.c` preserves the full Ghidra C output. `generated/gameplay_decompiled.c` collects 44 gameplay functions with names inferred from addresses and behavior. A full buildable game still requires global-variable types, DirectDraw interfaces, and recovered x87 expressions.

## Repeat extraction and decompilation

Run the commands from the repository root. For full decompilation, `Invoke-Recovery.ps1` expects the original executable at `block130/block130.exe`. Keep this local copy out of version control.

```powershell
& .\tools\Invoke-Recovery.ps1
```

For resources and stages only, use `-AssetsOnly` with the same layout. If your copy is already in `original/`, specify its path directly with the second command. Choose one command.

```powershell
& .\tools\Invoke-Recovery.ps1 -AssetsOnly
python .\tools\recover_assets.py extract --exe .\original\block130.exe
```

The PowerShell script defaults to `C:\Python38\python.exe`; use `-Python` to select another executable. PE resource handling uses pefile from [tools/requirements.txt](../tools/requirements.txt). Full decompilation uses portable tools under `toolchain.local/recovery/ghidra/` and `toolchain.local/recovery/jdk/` at the repository root, with `-GhidraHome` and `-JavaHome` overrides.

Tool versions and downloads:

- [Ghidra 11.4.2](https://github.com/NationalSecurityAgency/ghidra/releases/tag/Ghidra_11.4.2_build), `ghidra_11.4.2_PUBLIC_20250826.zip`, SHA-256 `795a02076af16257bd6f3f4736c4fc152ce9ff1f95df35cd47e2adc086e037a6`.
- [Microsoft Build of OpenJDK 21 ZIP](https://aka.ms/download-jdk/microsoft-jdk-21-windows-x64.zip), recovered version `21.0.13.0.2+1`, ZIP SHA-256 `c5706a9cf482ef1a0622a86eea5b13d557b07f04554572af061e2d02b58c0f99`.

The Ghidra project and toolchains remain in the local, ignored root `toolchain.local/recovery/` directory. Resources, atlas images, stage data, and decompiler exports are written to `generated/` by the recovery tools; the directory is kept locally and is not tracked.

## Edit stages and produce an executable

Edit `stages[].cells` in `generated/stages.json`. Each stage has exactly 26 rows of 15 cells. Use `-1` for an empty cell and the block codes below for objects. The tool recalculates `occupied` and `clear_target_count`.

```powershell
C:\Python38\python.exe .\tools\recover_assets.py inject `
  .\analysis\generated\stages.json `
  --exe .\bin\block130.exe `
  --output .\analysis\generated\block130-custom-stages.exe
```

`--exe` accepts an original or compatibility-patched executable. The tool locates its DATA resource, replaces the same-length data, and creates the specified output file. Place the compatibility build's required DLLs, configuration, and `wave` directory beside the output executable when running it.

To produce only an atlas:

```powershell
C:\Python38\python.exe .\tools\recover_assets.py pack `
  .\analysis\generated\stages.json `
  .\analysis\generated\DATA.bmp `
  .\analysis\generated\DATA-edited.bmp
```

## Build the stage module

```text
cmake -S analysis -B analysis/build
cmake --build analysis/build
```

This produces the `block130_stage` static library and `verify_stage_loader`. The library entry point `block130_load_stage` takes original `RT_BITMAP` DIB bytes and a stage index from 0 to 49.

The historical verification used WSL GCC C99 with `-Wall -Wextra -Werror`, checking all 19,500 cells, collision flags, and clear-target counts against original DATA. Results are in the local root `toolchain.local/recovery/stage-loader-verification.csv`. Compile-time checks verify structure sizes and field offsets. Repacking unchanged JSON reproduces the original BMP byte for byte; reinjecting it into the EXE reproduces the original SHA-256. A single-cell edit changes one byte within DATA.

## Original executable and resources

The original EXE is `311296` bytes, with SHA-256:

```text
1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea
```

| Resource | RVA | File offset | Size | Format |
| --- | --- | --- | --- | --- |
| BITMAP | `0xbe140` | `119104` | `175144` | 640×272, 8-bit DIB |
| DATA | `0xe8d68` | `294248` | `11528` | 161×136, 4-bit DIB |
| Icon 1 | `0xeba70` | `305776` | `3240` | RT_ICON |
| ICON | `0xec718` | `309016` | `20` | RT_GROUP_ICON |

`generated/manifest.json` stores resource hashes and addresses.

BITMAP transparency uses **palette index 71 (`0x47`)**, RGB `(255,0,255)`. At `0x402569`, the original sets both color-key bounds to `0x47`; `0x402585` calls `SetColorKey(DDCKEY_SRCBLT=8)`. Drawing uses BltFast flags `0x11`, combining source color key and wait. `BITMAP.rgba.png` and `BITMAP.alpha.png` derive alpha from source indices: the 113,204 pixels at index 71 have alpha 0, and the remaining 60,876 have alpha 255. `BITMAP.bmp` and the DIB retain the complete original palette.

The DATA atlas arranges 10 stages across and 5 down, with 16×27 pixels per stage region. Sample coordinates for stage `s`, row `y`, column `x` are:

```text
atlas_x = (s % 10) * 16 + 1 + x
atlas_y = (s / 10) * 27 + 1 + y
```

Here `/` uses integer division; `s` ranges from 0–49, `x` from 0–14, and `y` from 0–25. Original stages contain 11,223 occupied cells.

| RGB | Block code | Initial clear count |
| --- | ---: | --- |
| `#FFFFFF` | -1 | Empty |
| `#808000` | 0 | +1 |
| `#FFFF00` | 1 | +1 |
| `#0000FF` | 2 | +1 |
| `#808080` | 5 | +0 |
| `#FF0000` | 6 | +1 |
| `#FF00FF` | 7 | +1 |
| `#00FFFF` | 9 | +1 |
| `#000000` | 10 | +1 |
| `#800000` | 12 | +0 |
| `#000080` | 13 | +0 |
| `#008000` | 14 | +0 |
| `#00FF00` | 15 | +0 |
| `#C0C0C0` | 16 | +1 |

Codes come from COLORREF branches at `0x401487..0x4016c7`. RGB values above use ordinary image channel ordering.

## Function and global-data addresses

Addresses are VAs in the original EXE, with image base `0x400000`.

| Address | Role |
| --- | --- |
| `0x401000` | Initial frame-timing history |
| `0x401040` | Graphics and audio loading |
| `0x4012d0` | Stage initialization, block and fragment initial data |
| `0x401900` | Block, fragment, and object updates |
| `0x402290` | DirectDraw initialization |
| `0x4023e0` | DirectDraw resource release |
| `0x402420` | Load image into surface and set color key to index 71 |
| `0x4025a0` | Surface restoration |
| `0x4025f0`, `0x4026c0` | Font drawing |
| `0x4028e0` | String width |
| `0x4029f0` | Paddle, ball, gravity, and collision physics |
| `0x4046a0` | Text-particle data generation |
| `0x406c00` | Gameplay rendering |
| `0x407fa0` | Frame timing, state dispatch, drawing, and Flip |
| `0x4085d0` | Stage-selection panel and atlas preview |
| `0x408e40`, `0x408f00` | Window-class registration and initialization |
| `0x409030` | Window messages, mouse, keyboard, and ball launch |
| `0x40cbd0`, `0x40cef0` | Save/load settings and records |
| `0x40d880` | EZSound initialization and subsequent audio-function region |

| Address | Data |
| --- | --- |
| `0x421308` | Game state: 1 gameplay, 2 start, 4 clear, 8 game over, 0x10 ending, 0x20 loading, 0x40 menu |
| `0x425268` | Current stage, 0–49 |
| `0x41d478` | Remaining clear-target blocks |
| `0x4290d8` | 390 block records, stride `0x490` |
| `0x498444`, `0x498448` | Ball count and ball array, stride `0x28` |
| `0x4b8fc8` | Ball launch stock, initialized to 10 |
| `0x41ce58` | Ball radius, initialized to 8 |
| `0x49d288`, `0x49d290` | Paddle x (integer), y (double) |
| `0x4290d0` | Left-button held state |
| `0x4a15ec` | Paddle-width units, initialized to 6 |
| `0x498438` | Gravity double |
| `0x49d278` | FPS used for physics updates |
| `0x428f60` | Previous-frame tick |
| `0x41ce50`, `0x49f6ac` | Index and data of the 2,000-entry frame-time ring buffer |
| `0x421310` | Calculated FPS double |

During gameplay, `0x407fa0` calls `0x4029f0` twice per frame, then `0x401900`. The launch branch in `0x409030` allows up to 500 active balls; an ordinary start provides a stock of 10 launches.

## Decompilation quality

Ghidra identified 342 functions and exported C for 341, including all 44 gameplay functions. The only failure is CRT math routine `0x4102e2`. Seventy-seven functions contain Ghidra warnings. `generated/source-map.json` stores each function's address, size, suggested name, warnings, and unresolved x87 value count; `generated/functions.tsv` and `generated/references.tsv` preserve functions and cross-references.

A complete game rebuild requires cross-function global types, corrected floating-point stack/compiler-helper inference, confirmed interfaces for indirect DirectDraw/DirectSound calls, and integration of the original state machine, rendering, and persistence formats. Physics `extraout_ST*` values and frame-update `unaff_*` values require instruction-level recovery. Build and data-comparison results cover the standalone stage module. Runtime results belong to the compatibility-patched game and are documented separately in the [technical report](../docs/TECHNICAL_REPORT.md).
