# Building the standalone editor

The [package workflow](../.github/workflows/packages.yml) builds from [OXCE3D 33336c0](https://github.com/b0realis/OXCE3D/tree/33336c0e07f35a4b2135e782c2429c0829dcdf9f). Spriter reuses its C++ mod loader, palettes, unit drawing routines and window system. The private executable starts directly in the editor.

From the Spriter repository root run `python3 prepare.py` with Git and Python 3 installed. This fetches the pinned revision, checks and applies `engine.patch`, and copies the editor sources and atlas to a **new** `build/engine` folder. To use a local clone, run `python3 prepare.py --source /path/to/OXCE3D` instead. Neither route modifies the original game checkout. Use a fresh output directory for another preparation.

For release packages use the toolchain prerequisites listed in the workflow. These builds download and verify the engine’s pinned dependency sources. The internal CMake target retains the name `openxcom`. The emitted executable is `OXCE3Dspriter`.

### Linux x86-64

```sh
(cd build/engine && sh tools/portable/build_libs.sh && sh tools/portable/configure.sh && cmake --build build --parallel 4)
sh packaging/package.sh linux
```

### Windows x64 from Linux

```sh
(cd build/engine && sh tools/windows/build_libs.sh && sh tools/windows/configure.sh && cmake --build build-win64 --parallel 4)
sh packaging/package.sh windows
```

### macOS universal

```sh
(cd build/engine && sh tools/macos/build_libs.sh && sh tools/macos/configure.sh && cmake --build build-macos --parallel 4)
sh packaging/package.sh macos
```

Look in `dist/`. The package step copies the editor, runtime libraries, common assets, standard rules, guide and licence notices. Never add player profiles or original game data to a release. The workflow checks the version on each operating system and verifies the Mac app signature and both architectures.

### Geometry test

Run this without the engine or game data to check mirrored template bits, four-tile part order, inherited dimensions and armour rule output.

```sh
c++ -std=c++17 tests/shape.cpp src/SpriteCollision.cpp -o check-shape && ./check-shape
```

### Manual regression check

Use a disposable game profile. Inspect an atlas row and all eight facings, then a walking and dying unit. Pause in each view and step back and forward. Preview a rifle shot and an explosion. Edit one tick, change views, return and check that neighbouring ticks are untouched. Export the frame and sheet twice. Confirm distinct filenames, palette index zero transparency, a byte-identical source backup and unchanged source files and options. Restart and confirm the original artwork loads.


For alignment, nudge a planted foot, undo and try a move that would cut off the sprite. Inspect a four-part Classic footprint, change one quadrant and export Rules. Load the override in a disposable mod and compare the selected template and dimensions. In Realistic, clear a pixel, export a mask and verify that the same pixel becomes transparent. Repeat on another facing to check isolation.
