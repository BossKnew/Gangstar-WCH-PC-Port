# How the Windows build runs

## From APK to an x64 host

[game_inputs.py](../tools/game_inputs.py) reads the ARM library directly from a single user-supplied APK. The translator checks its SHA-256 before applying any version-specific changes. It uses ELF load segments, relocation entries and ARM mapping symbols to distinguish Thumb instructions, ARM functions and literal pools. [lift.py](../tools/lift.py) emits an AMD64 COFF object with translated instructions and a table of dispatch offsets.

This version translates 1,036,176 Thumb instructions and handles 331 ARM routines. A guest address is a 32-bit offset into memory reserved by [core.h](../src/core.h). A read-only table maps indirect branches to linked x64 code. The host does not load an Android VM or create executable memory at runtime.

The object omits the original data image. [runtime_assets.py](../tools/runtime_assets.py) records how to construct it from the APK. It also records changes to three menu sprites, the optional translated strings and the fonts. The build reads the HD application icon directly from `res/drawable-hdpi-v4/icon.png`. The smaller Android resources contain placeholders.

## Startup and file locations

[runtime.h](../src/runtime.h) checks the APK and menu digests before decompression. The build records the APK's size, SHA-256 and ZIP entry offset, so even a repacked APK with a different signature may fail the check. The data image is reconstructed in memory. Each generated file has an expected digest. On a repeat launch the host reuses matching files in `cache` and regenerates missing or damaged files.

[main.cpp](../src/main.cpp) sets the working directory to the executable's location and anchors output paths there. Normal play uses `userdata`. Runs with a frame limit use `tests/<profile>` under the executable directory. [platform.h](../src/platform.h) maps game filenames to the corresponding local input, cached menu, language file or save. Original game inputs are read-only.

## Platform bridge

- [core.h](../src/core.h) owns guest memory, heap allocation, native call dispatch and fault reporting.
- [platform.h](../src/platform.h) implements the used subset of bionic, EABI, timing and JNI calls. It starts the original renderer with a 1024 × 600 logical surface. Billing, tracking and web services remain offline.
- [audio.h](../src/audio.h) feeds decoded Ogg audio to XAudio2. [intro.h](../src/intro.h) uses Media Foundation and video timestamps for the opening movie.
- [pc_menu.py](../tools/pc_menu.py) adapts the existing UI without changing the input SWF. [pc_options.h](../src/pc_options.h) handles PC settings. Tutorial and language choices use the in-game preferences.
- [pc_input.h](../src/pc_input.h) and [pc_actions.h](../src/pc_actions.h) handle movement, manual aiming, the map and the car radio. The aim radius is 16% of screen height. Both the camera and the character or vehicle must have a clear line of sight.

## Tests and limits

Run `.\compile.cmd boot` after a full build. Run `.\build\boot.exe --languages` to exercise the string manager and glyph cache. Run `.\build\boot.exe --physics` to test the expanded collision pools, including their limits and slot reuse. The latter covers 1,024 proxies and 8,192 pairs.

The translator targets the checked 3.1.2 library. Rare floating-point and carry-flag behavior, exception unwinding, other APK layouts, all story branches and every rendering state have not been exhaustively tested. The separate Android device helper is not executed.

The graphics and timing notes describe [scene composition](graphics.md), [visibility and density](draw-distance.md) and [frame measurements](performance.md).
