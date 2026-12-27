# OXCE3Dspriter

A small C++ sprite editor inside [OXCE3D](https://github.com/b0realis/OXCE3D). Compare a unit's original isometric drawing with its first-person artwork, follow a walk cycle and fix individual pixels without leaving the game.

![The Sentinel autocannon facing and its eight directions in OXCE3Dspriter](docs/spriter.png)

Open **Options → 3D VIEW → Advanced → OXCE3Dspriter**. Try searching for `SENTINEL_AUTOCANNON` under **FPS art**. Row 519 is the standing pose. The next four rows make up the stride, each held for two ticks.

| Tab | What you can inspect |
| --- | --- |
| **FPS art** | All 549 atlas rows, including bodies, turrets and animation layers. Each row has eight 64 × 32 views. Wider windows show a clickable strip of facings. |
| **Units** | The units and armour in the current mod stack. Switch between FPS and ISO, rotate the unit, or play its walk cycle. The status line distinguishes dedicated art from the regular UnitSprite renderer. |
| **Frames** | The original pieces that the game assembles. Select a frame and open **Info** for its dimensions, palette and source path, including paths inside ZIP archives. |

To inspect another mod, enable it in the game's Mods menu first. The viewer builds a preview from the loaded rules. Soldier-only armour uses a stand-in without a campaign soldier's equipment.

## Build with OXCE3D

This repository contains the editor source and its integration with OXCE3D. It runs inside a source build of the game. You will need Git, Python 3, the engine's build dependencies and your own UFO or TFTD data.

Start in an empty workspace. The following commands prepare a dedicated engine checkout at the [tested revision](https://github.com/b0realis/OXCE3D/commit/33336c0e07f35a4b2135e782c2429c0829dcdf9f).

```sh
git clone https://github.com/b0realis/OXCE3Dspriter.git
git clone https://github.com/b0realis/OXCE3D.git OXCE3D-editor
git -C OXCE3D-editor switch --detach 33336c0e07f35a4b2135e782c2429c0829dcdf9f
python3 OXCE3Dspriter/integrate.py --check OXCE3D-editor
python3 OXCE3Dspriter/integrate.py OXCE3D-editor
cd OXCE3D-editor
```

On Windows use `py -3` in place of `python3`. Follow [BUILDING.md](https://github.com/b0realis/OXCE3D/blob/33336c0e07f35a4b2135e782c2429c0829dcdf9f/BUILDING.md) in the prepared checkout. Build the **openxcom** target, use the updated `mod/OpenXcom3D` in a separate test profile and enable OpenXcom3D in Mods. An older copy of the mod can leave the menu label or artwork missing.

Integration runs once. It checks the engine revision and working tree, applies the small [engine changes](engine.patch), then copies the [C++ files](src) and [indexed atlas](assets/Turrets.png). The editor needs no extra runtime libraries or network access. The files compiled by CMake are in the prepared engine's `src/FirstPerson` directory.

## Editing

| Control | Action |
| --- | --- |
| **/**, type, **Enter** | Filter the list by name, sheet or atlas row number |
| **↑ ↓** or wheel over the list | Select a row |
| **← →** and **Space** | Turn or step through frames, play or pause |
| **Page Up / Down** | Jump a page of entries, or ten original frames |
| Wheel over the picture, middle drag, **Fit** | Zoom, pan, recenter |
| Left drag, right click, **E** | Paint, pick a colour, erase |
| **Shift** + click | Replace the clicked index across the current picture with the selected index |
| **Shift** + arrow | Move pixels by one step. Pixels beyond the edge are clipped |
| **G**, **Z**, **Y** | Toggle the grid at 4× or higher, undo, redo |
| **P** or **Shift + P** | Cycle game palettes forward or backward |

Click an RGB value to increase it, right-click to decrease it and hold Shift for steps of eight. Right-click **Palette** to restore the current palette. **Reset** restores the selected frame. Changing frames keeps your edits and starts a fresh undo history.

**Export** saves the current picture. **Sheet** on the FPS art tab saves the full atlas with all edits made on that tab. Composed unit and original frame edits stay separate. Both commands create new indexed PNGs under `SpriteExports/` in your user folder, with index zero transparent. Export before closing the viewer. Session edits never rewrite installed artwork or saves.

## Checks and credits

The integration extends the OXCE3D display tests with checks for eight-way crops, isolation of edited pixels, walking phases and gameplay random state. With a Unix Makefiles build, run `python3 tools/ci/check_iso_display.py build` from the engine directory, substituting your build directory as needed.

Built on OpenXcom, OpenXcom Extended and OpenXcom3D. Thanks to the mod authors and testers who helped us spot awkward poses and missing frames. Original game data and third-party mod packages are supplied by the player.

[GNU GPL v3 or later](LICENSE)
