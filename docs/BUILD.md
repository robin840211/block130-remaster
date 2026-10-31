# Compatibility source

`compat.c` builds the 32-bit `B130D.dll`. It forwards DirectDraw creation to the pinned cnc-ddraw `B130R.dll` and replaces Block 1.30's bitmap uploader with an indexed surface copy. The uploader reads back the effective palette and translates source colors changed by reserved palette entries to their nearest opaque color. This maps the bitmap's dark index 255 to black index 0 while the framebuffer's index 255 remains white. Source color key 71 and unaffected indices are preserved.

The renderer stores and composites the original 640×480 indexed surfaces in memory, then presents through GDI at the configured window size. `ddraw.ini` uses 960×720, nearest-neighbor scaling, 60 Hz flip emulation, and windowed presentation. The game keeps its original rules, assets, sound, and save format.

## Build

From the repository root, with Python and Visual Studio 2022 C++ tools, and the original game files in `original/`:

```powershell
& .\tools\build_compat.ps1
python .\tools\build_patch.py
```

The package is written to `bin/`. Rebuilding updates the program files in place and keeps an existing `block130.dat`, `block130.sys` and settings. The patch builder verifies the original EXE and the pinned renderer SHA-256. `patch-manifest.json` records the resulting hashes and byte edits.

| File offset | Change |
| --- | --- |
| `0x1a05c` | Import `B130D.dll` for DirectDraw creation |
| `0x8eca` | Create a hidden overlapped window; renderer sizes and shows it |
| `0x906c` | Handle activation restoration after the sprite surface exists |

At runtime the shim redirects the loader at VA `0x402420` to `upload_bitmap`, using the original cdecl signature. The binary has a fixed image base of `0x400000`. Resource dimensions and format, the loader bytes, Lock results and destination pitch are checked before copying.

cnc-ddraw: [v7.1.0.0 source](https://github.com/FunkyFr3sh/cnc-ddraw/tree/v7.1.0.0), [MIT license](https://github.com/FunkyFr3sh/cnc-ddraw/blob/v7.1.0.0/LICENSE). The build downloads its release DLL and includes its license.

## Isolated runtime probe

```powershell
python .\tests\verify_isolated.py --seconds 8 --play
```

The probe defaults to `bin`; `--source` selects another build and `--work-dir` selects its separate test directory. It creates an unshown Win32 desktop, launches a verified patched copy with silent assets, captures the indexed surfaces, reads the original frame-history counter, and exits through ESC. `--play` supplies process-local cursor coordinates and window messages to enter the first stage and follow a ball. The resulting JSON and PNGs default to `obj/verify/gdi-v3/`; JSON includes executable, DLL, configuration and probe hashes. Python needs Pillow for image output.

This measures the game loop and indexed frame contents. Foreground mouse scaling, audio output and GPU presentation require their respective runtime checks.
