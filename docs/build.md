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

### Standalone tests

The first test covers template bits, four-tile part order, inherited dimensions and armour rules. The second covers effect masks, frame movement, session history and loop boundaries. The third checks display fitting and scaling across desktop sizes and aspect ratios. All three run without the engine or game data.

```sh
c++ -std=c++17 tests/shape.cpp src/SpriteCollision.cpp -o check-shape && ./check-shape
c++ -std=c++17 tests/editing.cpp -o check-editing && ./check-editing
c++ -std=c++17 tests/display.cpp -o check-display && ./check-display
```

### Opt-in authoring smoke test

Use a fresh build directory. This variant runs [the smoke test](../tests/authoring.inc) when the editor opens, then exits. It checks indexed PNG and static GIF round trips, duplicate palette entries, alpha and animation safeguards, selection edits, grouped undo, session restore, four-tile composition and HandOb bindings. It also drives the overview through mouse and keyboard events, including cell edges, rotated FPS facings, scroll and zoom, private item artwork, mod offsets and a custom 7×9 cell layout.

```sh
python3 prepare.py --source /path/to/OXCE3D --output build/check-engine --test-authoring
```

Build that source tree with the same platform toolchain as above. On Linux, run the following from the repository root after configuring and building inside `build/check-engine`. Supply a disposable writable profile containing your own game files and configuration. It creates test folders under `SpriteExports`.

```sh
profile=/absolute/path/to/disposable-profile
bin="$PWD/build/check-engine/build/bin"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "$bin/OXCE3Dspriter" \
  -data "$bin/" -user "$profile/" -cfg "$profile/"
```

Check for `PASS Spriter authoring round trip` and exit code zero. Set `SPRITER_DISPLAY=1` to exercise window resizing, scaled clicks, fullscreen, dialog text and recovery. It writes `spriter-display.cfg` in the disposable profile. Omit `SDL_VIDEODRIVER=dummy` to exercise a real desktop. Set `SPRITER_AUDIT=1` for the optional full-profile walk, death, four-tile and held-item scan. Read the audit counts separately. Missing mod art is reported and the scan continues. Build packages from a separate normal preparation without the test flag. No game files or mod archives belong in the repository.

### Multipart unit checks

Set `SPRITER_PARTS=1` for a separate run. Look for `PASS Spriter parts`. The test paints one arm, checks the live pose and undo history, then tracks both arms and the legs through eight facings and eight walking ticks. It also checks the previous-frame guide and the return to a rotated pose. Inspect `SpriteExports/parts.png` for the canvas and inset.

Add `SPRITER_MOD_PARTS=1` to prefer a different sheet from the standard soldier. The log names the actual unit and sheet. On an original UFO profile, add `SPRITER_URBAN=1` to test switching between rifle, arm and projectile sources and stopping when the projectile disappears.

### Image and terrain checks

Set `SPRITER_RESOURCES=1` for the opt-in test build and use a fresh, writable test profile. The test visits every catalogued single picture and opens the last frame of every terrain set. It also edits TAC00.SCR and BLANKS.PCK, checks the reserved PCK indices, exercises undo and redo, saves the changed resources in a session and writes two example mods and two reference PNGs under `SpriteExports`.

For a reload check, copy the new Image and Terrain mod folders into another disposable profile with the same game and mods. Enable their metadata IDs last in that profile. Unset `SPRITER_RESOURCES` and set `SPRITER_VERIFY_RESOURCES` to the absolute path of the first profile’s `SpriteExports` folder. Launch the same test build with the second profile and check for **PASS Spriter resource reload**. The check compares the reloaded image and full terrain set against the saved pixel indices.

### Terrain checks

Use a build prepared with `--test-authoring` and a disposable profile for each run. These checks exit after the terrain pass.

- Set `SPRITER_TERRAIN=1` to enumerate terrain sets, resolve all eight slots of each record, follow destruction links and exercise all three cameras on each set. Add `SPRITER_ALL_TILES=1` to build 3DIso previews for every record and its differing animation frames.
- In the original UFO profile, also set `SPRITER_URBAN=1`. The test drives the toolbar, pauses a swinging door, checks a sliding door and exports preview images. It edits armour and a LOFT layer, checks undo and redo, then saves and reopens a session with both rules and artwork. Look for **PASS Spriter terrain**.
- Copy the generated `TerrainRules-1` folder into the mods directory of a second clean UFO profile. Activate `Spriter-TerrainRules-1` after the master and run with `SPRITER_TERRAIN=1`, `SPRITER_URBAN=1` and `SPRITER_VERIFY_MCD=1`. Look for **PASS Spriter MCD reload**. The second run checks record 59 of URBAN for armour 47 and template 3 on layer 5.

### Item and equipment checks

The authoring smoke test exercises property edits, ammo and type validation, nested overrides, copying a loaded inventory picture to a new item, clearing and undoing, editing an individual pixel, exporting a submod and reopening the session. It uses a donor from the active profile.

For the load check, enable the exported submod after the source mod in a second disposable profile. Inspect the new item in Items. Compare its property values and all 32×48 pixel indices with the exported PNG. Verify the donor keeps its old index. Repeat with **Register new strip** and inspect the eight HandOb frames. Test an item with inherited properties, one without equipment art and one that shares a frame with another item.

### Manual regression check

Use a disposable game profile. Inspect an atlas row and all eight facings, then a walking and dying unit. Pause in each view and step back and forward. Preview a rifle shot and an explosion. Edit one tick, change views, return and check that neighbouring ticks are untouched. Export the frame and sheet twice. Confirm distinct filenames, palette index zero transparency, a byte-identical source backup and unchanged source files and options. Restart and confirm the original artwork loads.

Play at all three speeds. Use **O** and **Tab** to compare poses. Start an empty search, press Enter, then **J** to return to the edit. Undo, redo and compare the picture between Effects and Sheets. Confirm an export with the grid and onion skin enabled contains only artwork. Export a range starting on a sparse slot and check the first cell stays transparent.

For alignment, nudge a planted foot, undo and try a move that would cut off the sprite. Inspect a four-part Classic footprint, change one quadrant and export Rules. Load the override in a disposable mod and compare the selected template and dimensions. In Realistic, clear a pixel, export a mask and verify that the same pixel becomes transparent. Repeat on another facing to check isolation.

Press **Shift+G** on equipment, unlink the axes and set a 4×3 mesh. Verify the four combinations of **Grid** and **Slot grid**. Slot lines should always follow the engine's inventory cell size. Pan, zoom, switch palettes and check that clicking a ruler label paints nothing. Save and reopen a session and check both settings. Compare exported pixel indices with and without guides.

Open HandObs and check all eight facings of a rifle, including aiming and switching hands. Register a new strip, load the replacement in a fresh profile and confirm the item receives eight private frames. Verify an item that shared the original keeps its previous frames. Export one sparse change to a shared set and compare its untouched neighbours.

Select a large unit. Change each of its four body tiles independently, undo and compare the assembled pixels. Export and reopen the body, apply one facing to Idle, undo from a changed source and verify the whole group reverts. Check turret and propulsion layers separately. [Local validation and known exceptions](authoring-roadmap.md#validation).
