# Artist’s guide

[Overview](../README.md) · [Build instructions](build.md)

## Window and fullscreen

Spriter starts in a resizable window up to 1280×800, leaving space for the desktop controls. Drag an edge or corner to change the size. The canvas and panels adapt while you work.

| Action | Control |
| --- | --- |
| Recover a window that is too big, even with a dialog open | **F10** or **File → Display → Fit screen** |
| Pick a window size | Open **File**. Under **Display**, choose a size that fits this desktop. |
| Toggle fullscreen and return to the last window size | **F11**, **Alt+Enter** or the fullscreen button in **File** |
| Toggle fullscreen on Mac | **Option+Return** or **Control+Command+F**. If the function keys control sound, hold **Fn** for F10 or F11. |

The editor remembers the window dimensions and fullscreen choice on normal exit in `spriter-display.cfg` in the user folder. Your game’s `options.cfg` stays unchanged. After switching to a smaller monitor, relaunch to fit the saved size to the new desktop. To reset the editor’s display preferences, close Spriter and remove only `spriter-display.cfg`.

## Using your mod profile

Spriter reads the same mod IDs, load order, dependencies and virtual resource paths as the pinned OXCE3D engine. The user directory normally contains `UFO/` or `TFTD/`, `mods/` and `options.cfg`. A profile can have both games. Copying saves is unnecessary. The profile must be writable for the log, backups and exports.

For portable Windows and Linux installs you can copy those folders and the configuration into the release’s `user` folder. Keep the original game folder names. For instance, `user/UFO/GEODATA` is correct. If your installation stores mods in the game’s `data/standard` directory, copy any required third-party mods into the editor profile’s `mods` directory. Spriter already has its own FPS atlas.

To read an existing profile directly, set `SPRITER_USER` to an absolute user directory. Set `SPRITER_CFG` only if the folder containing `options.cfg` is different. The editor never writes back the game’s options. Exit and relaunch after changing mods. A mod must be enabled in the chosen configuration for its units to appear. Only load mods you trust.

**Linux** — run from the unpacked folder. For an AppImage profile you might use

```sh
SPRITER_USER="$HOME/.local/share/openxcom3d" SPRITER_CFG="$HOME/.config/openxcom3d" ./spriter.sh
```

**Windows** — if you used OpenXcom3D Setup and keep your game data in its Documents profile, open PowerShell in the unpacked Spriter folder and run

```powershell
$env:SPRITER_USER = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'OpenXcom3D'
.\spriter.bat
```

For the portable ZIP, use the `user` folder next to `play.bat`. For example

```powershell
$env:SPRITER_USER = 'D:\Games\OpenXcom3D\user'
.\spriter.bat
```

**macOS** — the default profile is `~/Library/Application Support/OpenXcom3D`. For another profile, run from the directory containing the app

```sh
SPRITER_USER="$HOME/My mod profile" ./OXCE3Dspriter.app/Contents/MacOS/spriter
```

The Mac app is ad-hoc signed. If macOS asks for confirmation, review the download’s origin before allowing the application in Privacy & Security. Linux requires glibc 2.34 or newer and a desktop with OpenGL libraries. Keep the launch script next to the bundled files.

## Find a frame

1. Open **Units**. Press **/**, type part of a name such as `SENTINEL`, then press **Enter**. Backspace removes one character. Delete clears the field. **Ctrl/Cmd+F** starts a fresh search. Use **Up/Down** or the wheel over the list to select a result.
2. Cycle the pose with **A** or click its name. Right-click the pose or use **Shift+A** to step back. **Left/Right** change facing. **Space** plays the selected pose. Use **,** and **.** to stop and move one tick. Directions and raw frames start at zero. The pose counter starts at one.
3. Switch stages with **V** or the labelled buttons. Classic uses the isometric unit renderer. 3DIso rotates in 45-degree steps with **[** and **]**. FPS uses dedicated eye-level artwork where it exists and the normal unit renderer elsewhere. The status line names the renderer. The pose tick survives a switch. Atlas and raw frames show the selected artwork directly.
4. Switch between **Units** and **Frames** to inspect the same model. **Guns** uses the last unit. Choose a weapon there, then return to Units to see the equipped pose. Press **U** on Units to clear the weapon. Some designs have a built-in weapon or no hand animation.
5. In **Effects**, **Frames** or **Sheets**, use **Left/Right** for single frames and **Page Up/Down** for ten. Set **B** at the beginning and **N** at the inclusive end of a custom sequence. Play or export that range. Selecting a different row resets the range. **Home/End** select the first or last list entry.

## Sheet overview

Open **Overview** above the canvas or press **F**. For a new or imported image, **Accept + overview** opens the grid immediately after you choose the cell size. The header shows how many cells fit across and down. An image with 16 columns of 32-pixel cells is 512 pixels wide.

![X-Piratez MUT_4.png sliced into a 16 by 9 grid of 32 by 40 pixel frames](overview-slices.png)

*In this X-Piratez sheet, row 5, column 10 starts at x 288, y 160. Click the outlined cell to edit frame 73. Blank cells still count.*

- **Hover** over a cell to read its frame number, row and column. The first row and column are 1. Pixel coordinates start at 0 in the top left. Frame IDs and FPS atlas IDs also start at 0. Where space permits, a magnified view appears beside the grid.
- **Click** a cell or use the **arrow keys** and **Enter**. A white border follows the selection. The accent border marks your starting frame. A small square in the upper right marks an edited frame. **F**, **Esc** or right-click cancels navigation.
- **Fit** or **0** shrinks the sheet to the available space. Very large sheets still scroll so every cell stays clickable. Use **1** for native size, **+** and **−** for zoom, or hold **Ctrl/Cmd** while scrolling. Scroll vertically with the wheel and horizontally with **Shift** and the wheel. Click a scrollbar to jump. **Page Up/Down** move by a screen and **Home/End** jump to the first or last cell.
- **Grid** (**G**) toggles the slice lines. **IDs** (**I**) adds frame numbers where they fit. These overlays leave the pixel ruler, inventory slot guide and exported artwork unchanged.

### Which sheet opens?

- **FPS art** opens the complete eight-direction atlas. An imported PNG or GIF keeps your chosen slice dimensions. Mod images with subdivision rules use their declared layout. **All frames** and **Slices** (**S**) switch between the loaded set and the source grid for the starting frame. The grid shows active mod overrides and your current frame edits. To inspect an unmodified file, open the original image as a document.
- **Frame grid** means the game has a numbered set without a source image layout, as with packed PCK data. Spriter groups frames in rows of eight. A dash means there is no frame at that number. Those gaps stay in place and cannot be edited. A transparent frame with a checkerboard is editable.
- **Units** opens the body source. **Guns** uses the held weapon when visible. To inspect a specific part, isolate it in **Layers** first. After clicking a source frame, press **R** to return to the assembled pose. Overview shows source cells, so edits made only on a flattened pose stay with that pose.
- **HandObs** and **Effects** keep the active strip or clip when the chosen frame belongs to it. Clicking outside it opens the underlying set in **Sheets**. The **equipment gallery** keeps one cell per item, including drafts and private copies of shared images. Open BIGOBS.PCK in **Sheets** to see the underlying numbered set.

## Terrain workbench

Click **Terrain** in the top toolbar. This opens the records that tell OXCE how to use the pictures in a terrain set. The older **Sheets → Terrain** filter is still useful for finding raw frames, including pictures with no MCD record.

### Find an object

- Click the set name at the top left. Type part of a name, scroll and click a set. Backspace removes a letter. The catalogue uses matching MCD, PCK and TAB files from the active game or mod profile.
- Choose **All**, **Doors**, **Animated** or **Breaks**. Breaks lists records with a nonzero destruction link. Other destructible objects can simply disappear. Scroll or press the up and down arrows to select a record.
- **#** is the MCD record. **Art** is the active PCK picture. They can differ. **Alt** names the alternate record used by a swinging door. **Y** is the vertical drawing offset.

### Check the edges and damage

Try **BARN** in the original UFO profile. Select wall **#6**, click **A Auto** and **B Auto** to pin that wall on both sides, then select door **#17**. Choose **Y**, **3DIso** and **Compare**. The centre door becomes **#25** in the second view. The adjacent wall pieces stay put.

![BARN door and two neighbours with the destroyed centre shown alongside](terrain-barn.png)

- **Join** repeats the current record on both sides. A and B pin the currently selected tile to the negative or positive side of the chosen axis. Click a pin again to release it. Pins belong to the current set.
- **X / Y** changes the direction of the row. Selecting a west wall starts along Y. North walls start along X.
- **Compare** follows one destruction link. **Removed** means there is no replacement in the record. Special map behaviour such as scorched ground, linked explosions and support collapse is outside this preview.
- **Classic** draws the indexed 32×40 art at its MCD offset. **3DIso** and **FPS** use the OXCE3D terrain voxel builder with an isolated preview camera. Click **Orbit** or press **[** and **]** to turn in eight directions. Lighting, tactical visibility, effects and context-dependent corrections can differ in a live battle. A lone grav lift is treated as a single floor.

### Play and paint

Press **Space** to play or pause. Use the left and right arrows or click a slot to inspect a tick. The strip shows the PCK frame IDs. Repeated numbers share a picture, so painting one changes every use of it.

Scenery follows the eight MCD frame references. Sliding doors replay the opening sequence. Craft ramps skip their unused intermediate slots during playback. Swinging doors switch between the original and alternate records. The preview holds each position for four ticks to make inspection easier. In battle the game changes the record when the door opens.

Press **Enter** or **Paint frame** to edit the displayed picture in Sheets. Click **Terrain** again to check the edited frame in place. To export artwork, use **File → Mod / Apply → Export PCK + TAB** in Sheets.

### Inspect collision and export rules

The right panel shows the selected record after the active profile’s MCD patches. Click **−** or **+** to adjust a field. Hold **Shift** to step by ten. Values in the accent colour have changed. **Undo / Redo** or **Z / Y** steps through this record’s edits.

| Field | Meaning |
| --- | --- |
| Walk, fly, slide TU | Movement costs. 255 usually blocks that movement. |
| Armour, HE block | Resistance to destruction and blockage of blast propagation. |
| Fuel, flammable, explosive | Stored MCD fuel, flammability and explosive strength values. |
| Height | Terrain level used for placement. Raised surfaces use negative values. |
| Destroyed | Replacement record. Zero removes the part. |
| No floor, stop LOS | Floor and visibility flags. Zero is off and one is on. |
| LOFT | Template assigned to the selected pair of voxel heights. |

Select one of **12 layers** or scroll over the property panel. Each 16×16 template spans two voxel heights from Z 0 to 23. The small plan view shows the selected record’s template. **Collision** shows the occupied volume from the preview camera, highlighting the selected layer. A sliding door clears its collision as it opens. The template picker uses the active profile’s LOFTEMPS data. It changes the assignment on this record only.

**Rules** creates a fresh `SpriteExports/TerrainRules-…` mod for the current set. The `Terrain.rul` file contains changed properties only. A changed collision template writes the whole 12-layer list, as the rules loader reads it from the bottom. Enable this mod after its source. Export the artwork separately if you also painted frames. **Save all** keeps artwork and rule changes across all sets in a reopenable session. Spriter backs up the source PCK, TAB and MCD before the first change. Use a disposable profile to test gameplay changes.

## Screens and terrain

Choose **Sheets → Images** or **Sheets → Terrain**. Click the active filter again to clear it. Press **/** to narrow the list by name. Press **Enter** before using the editing shortcuts. **Info** shows the resolved source where available. Use **P** and **Shift+P** to choose the appropriate palette for the screen or terrain. The same indices can have very different colours in the Geoscape and Battlescape.

- **Images** lists individual pictures known to the engine, including mod-defined single images, inventory portraits, interface panels and backgrounds. Open a picture, paint it and choose **File → Mod / Apply → Export image mod**. The resulting submod contains an indexed PNG and a single-image rule with the original resource ID and dimensions. Engine-generated variants may be regenerated at runtime.
- **Terrain** lists the active profile’s TERRAIN PCK files with matching TAB tables. Open **Overview** to inspect the 32×40 tiles. Select a frame, edit it and choose **File → Mod / Apply → Export PCK + TAB**. This always includes every frame in the set, even if you marked a shorter playback range. It preserves the indices used by the original MCD. For behaviour and collision edits, open the [Terrain workbench](#terrain-workbench) and export Rules separately.
- **Terrain colour limits.** PCK reserves indices 254 and 255 for compression. If you paint with either, export stops and names the frame to correct. Choose a nearby palette colour or save the artwork as a PNG instead.

![All 59 frames of FOREST.PCK, with a larger preview of frame 16](terrain.png)

*This is a packed frame grid. The last row contains only three frames. The unused area cannot select a tile.*

Each export goes to a new folder under **SpriteExports**. To test it, copy that folder into a disposable profile’s **mods** directory and enable it after the source mod. A terrain export includes unchanged artwork from your own data. Keep that in mind before sharing files. For an editable work in progress, use **File → Save All**.

The catalogue follows the active profile. It covers game sprite sets, standalone indexed pictures and paired terrain tiles. Fonts, videos and runtime drawing instructions have separate formats. Open loose artwork through **File → Open** as an indexed PNG or static GIF. Arbitrary binary files outside the profile have no automatic size or format detection.

## Open or create artwork

**File → Open** (**Ctrl/Cmd+O**) starts in `SpriteExports`. Browse with **Up**, the wheel and the file list, or enter a path. Choose an indexed PNG or single-image GIF. Click **Open**, check the cell dimensions and choose **Accept**. One loose document can stay open alongside the profile. **File → Document** returns to it. Save All before replacing or reloading it. **Reload** reads the disk copy again and asks before discarding the document edits.

**File → New** (**Ctrl/Cmd+N**) starts with a blank grid. Choose a preset or enter the cell size, rows and columns. For a sheet based on the loaded mod, choose **Selected unit**, **Soldier**, **Aquanaut** or **Tank** in File. Templates use the available drawing routine and sheet dimensions. A partial final row has empty cells. Inspect frame numbers in Frames before filling them. A custom FPS row has eight 64×32 cells.

| Source | Reading and saving |
| --- | --- |
| Indexed PNG | Retains indices, including colours with identical RGB values. Output is 8-bit indexed. Animated PNGs are refused. |
| Static GIF | One full-size indexed image per file. Save As writes a single sheet. Animated GIFs are refused. |
| RGB or RGBA PNG | Enable **Convert RGB** to map opaque colours to the nearest nonzero game index. Fully transparent pixels become zero. Partial alpha is refused. |
| MCD and LOFTEMPS | Preview terrain, edit record properties and assign collision templates. Export MCDPatches in a separate rules mod. |
| PCK/TAB, DAT and mod ZIPs | Browse the active profile in Sheets. Export a PNG replacement for a sprite set or a complete PCK/TAB pair for terrain. Keep the original files intact. |
| Spriter session | Open `session.spriter` in its original folder with the same profile to restore your work. |

Loose images are limited to 64 MiB input, 32 million pixels and 32,768 whole cells. Spriter swaps a nonzero transparent index with zero for the game preview. With **View embedded**, Save As restores the original numbering and transparency, including a source with no transparency. Extra PNG alpha entries survive PNG Save As. GIF cannot store those entries. In OXCE, index zero alone is transparent.

In **File → Palette**, click a source swatch to compare exact RGB values and see the destination index. The displayed swatches use the available screen palette. **View game** and **View embedded** choose the display and output palette without moving pixels between indices. To change the indices, choose **Preview remap**, check the filmstrip, then **Apply**. Check any inexact matches before saving.

## Items

Press **K** or click **Items**. Spriter uses the active game and mod list, including items without a hand sprite. Open the panel from Guns, HandObs or Inventory art to go straight to the selected item.

![Item inspector showing the original rifle weight, its rules file and staged changes](items.png)

*UFO · The original rifle weighs 8. The staged override sets it to 16. The asterisks mark changes waiting for export.*

1. **Find** searches names and rule IDs. Cycle **All types** to narrow the results. **Changed** lists items with pending rules or equipment artwork. The left list and right table scroll independently.
2. **Used** shows properties found in the loaded rules, including inherited properties. Search **Property** across all groups to find an omitted setting. **All** includes the available fields. **Edits** lists staged values for the selected item. An unset property has a dash. **Engine** identifies an available engine value without a source line.
3. Pick a property. The bottom panel shows the original value and the source filename and line when available. Edit with the arrow keys, Home, End, Backspace and Delete. **Ctrl/Cmd+A** clears the field. **Ctrl/Cmd+C** copies the whole field and **Ctrl/Cmd+V** inserts one line. Linux uses the same desktop helpers as PNG exchange.
4. **Enter** or **Set** stages the value. The number steppers and true/false buttons stage immediately. Hold Shift to step by ten. **Reset** drops this override. **Undo** reverses the last property change across items. **Esc** first cancels unfinished typing, then returns to the artwork.
5. For a new rule, enter an unused ID such as `STR_SURVEY_BEACON` under **New item ID** and click **Create**. Set `battleType`, `name`, inventory dimensions, artwork and the properties the item needs. A new item starts at type 0. Translation strings, acquisition and research belong in the mod’s other rules.

| Group | Typical edits |
| --- | --- |
| Item | Name ID, battle type, weight, inventory footprint, categories, land or water restrictions |
| Combat and Damage | Power, damage type, blast radius, shotgun settings, range, fuse, AI and damage modifiers |
| Ammo and Actions | Ammo slots 0–3, reload time, accuracy, firing modes, per-action costs and flat rates |
| Art | Sprite and sound references, projectile, hit animation and vapour |
| Base and More | Costs, transfer time, recovery, requirements, medikit effects, spawned items or units, advanced YAML |

### Editing rules

A dotted key represents a nested property. For example, set `confAuto.shots` to `5` and `costSnap.energy` to `4`. The output for those two edits on a rifle is

```yaml
items:
  - type: STR_RIFLE
    confAuto:
      shots: 5
    costSnap:
      energy: 4
```

Look for `confAuto.shots` when the source uses `autoShots`, and `tuSnap` for `costSnap.time`. Slot zero uses `compatibleAmmo`. Enter a complete list such as `[STR_RIFLE_CLIP]`. A second slot uses `ammo.1.compatibleAmmo`. For an ammo-fed weapon with `clipSize: 0`, supply ammunition for every required slot. Unlimited ammunition uses `-1`. Many guns take their damage and power from the loaded clip. Check the ammo item as well.

Use a single YAML value for advanced fields. Enter a list in brackets or a mapping in braces. Text can use double quotes and escaped newlines. A compound field replaces the value you enter as a whole, subject to OXCE’s merge rules. Spriter checks types, key ranges and ammo links. The game still resolves mod-specific references, scripts and interactions at load time. Test the result in a separate profile.

**Save all** in Items or **File → Save All** keeps a working session, including unfinished items. **Write .rul** creates a numbered `SpriteExports/Items-…` folder containing `metadata.yml`, `Items.rul` and any new equipment PNGs. Only staged keys and the necessary art references are written. Copy the complete folder into the test profile’s `mods` directory and enable it after the source mod. Reload to see the new rules in game. Editing does not change installed rules or an active battle.

### Equipment artwork

The soldier equipment screen uses **BIGOBS.PCK**. **HandObs** is the separate eight-direction picture of an item held on the battlescape. **Floor** opens the ground picture in the shared sheet editor.

1. Choose **Items → Inventory art**. The item list stays on the left. An item without a picture starts with a transparent 32×48 canvas.
2. Paint directly, or click **Blank** to draw a new image. To use a donor, click **Copy art**, select another item, then **Paste art**. This copies all 1,536 indices including transparency. Change individual pixels, recolour or move a selection. **Undo** reverses a paste or a clear. **Reset** restores the original. Hold **Tab** to compare.
3. For a smaller overlay, select a region and use **Ctrl/Cmd+C** and **Ctrl/Cmd+V**. Add **Shift** to exchange a PNG with another application. Region paste leaves underlying pixels visible through transparent areas.
4. **Slot grid** marks the game's fixed 16×16 cells independently of the [pixel ruler](#pixel-ruler). The **Slots** preview starts at the top left. **Hand** centres the footprint in two columns by three rows. Press **K** to change `invWidth` or `invHeight` and return to check the result. The preview uses the base frame. Scripts that substitute other frames during play need a separate in-game check.
5. **Write .rul** assigns one private `bigSprite` per edited item. Other items sharing the old frame keep their pictures. To point at existing art instead, reset the drawing and edit `bigSprite` directly. Use a shared number or a private reference such as `{mod: MY_MOD, index: 128}`. Artwork buttons open the loaded source. New numeric assignments take effect after reload.

![TFTD equipment editor showing Disruptor Ammo and its 1 by 2 footprint](equipment-tftd.png)

*Terror From the Deep · The same ammo picture sits at the top left in a 1×2 slot and moves down and right when held.*

## HandObs

A HandOb is what a unit holds in its hand. The inventory picture, projectile and impact are separate resources.

1. Pick a soldier in **Units**, then open **HandObs** and search by item ID. The list includes non-weapons. Items can share one `HANDOB.PCK` strip. Changes to a shared source appear on every item using it.
2. Select one of the eight 32×40 cells. Check the smaller equipped preview as you paint. Switch hands and cycle **Idle**, **Aim** and **Kneel** below it. Aiming can rotate the item, so Spriter finds the facing that actually uses your cell. **Hidden by rule** marks hidden fixed equipment. **No matching hand** means the model or script did not draw this cell. Try a soldier with a hand animation.
3. For a fresh strip use **New strip** or **File → New HandOb**. For existing artwork open a 256×40 file as **Weapon strip**. **Save As** writes all eight facings. You can draw a future item before you have written its rules.
4. To give an existing or newly created item its own artwork, use **Register**, check the exact item ID, then **Register new strip**. This exports a new submod with eight private frames and an `items` rule for `handSprite`. It also includes staged item properties and equipment pictures. Use this combined export on its own to keep the new art together. Load it after the item’s mod in a test profile. The strip always contains all eight cells. A blank cell will be invisible. For a shared replacement use **Export mod** instead.
5. For a loose strip, **Apply in memory** previews replacement cells on the existing sheet. Use **Guns** to check the firing sequence. The new private registration takes effect when the exported mod loads.

![Rifle artwork with the equipped soldier and all eight hand frames](handobs.png)

*UFO · Check the grip in the left hand while aiming. The centre shows the editable source cell.*

## Four-tile units

**2x2** filters the active roster to large units. Choose a pose and direction. Press **1–4** or the numbered buttons to edit one body tile in Sheets. The inset assembles all four tiles. Switch tiles without losing the pose and press **R** to return. The order follows the engine’s footprint, with 1 at the back, 2 on the right, 3 on the left and 4 in front in the unrotated view. Turrets, propulsion and dedicated FPS overlays remain separate source layers. Use **L** on the unit to inspect those. A death pose can use a separate collapsing sprite.

![A Cyberdisc hull tile with the complete unit on the left](four-tiles.png)

*UFO · Tile 4 contributes the front edge. The assembled preview also draws the propulsion effect.*

**Export 4 tiles** saves a new `FourTiles` folder. `tiles.png` contains four rows of eight 32×40 cells. Overlapping pixels stay on their original tiles. `preview.png` shows the eight assembled views. For a loaded unit, `frames.csv` records the zero-based direction, tile, source sheet, frame and draw offsets for the current pose and tick. Use an ordinary body pose without shooting effects for this export.

**File → New 2x2** starts a blank body. To reopen `tiles.png`, choose **Use as 2x2 body** in the layout panel. To try the artwork on an existing unit, select that unit in **2x2**, return via **File → Document**, then choose **Mod / Apply**. Verify the target name. **Apply in memory** resolves the unit’s actual **Idle** hull cells across all directions. Use **Full sheet** only when all 32 cells are intended. Conflicting edits to a shared source are blocked. Undo on any affected source cell reverses the group. In **Sheets** use **Changed cells only** to export at the original frame numbers. New unit rules, movement routines and turret bindings remain the mod author’s responsibility.

## Layers and selections

In **Units** or **Guns**, press **L** for the resolved draw order, source paths, dimensions, indices and offsets. **Count uses** checks the current model, weapon and hand across the available poses and eight facings. It does not scan other units. Switch hands, adjust the death preview length or open Classic height settings here.

**Ctrl/Cmd+click** a painted part to isolate its visible source, then click again to edit that cell. Alternatively choose **Edit source** in Layers. Press **R** to return. Raw edits update dependent poses. A flat pose edit takes precedence until you **Reset** it. Scripted colour changes and transformations are shown in the preview. Edit the underlying indices in the source.

- Press **S** and drag a box, or choose colour, connected area or lasso in **Edit**. Drag inside the selection or use arrows to move it. **Esc** returns to painting.
- **Ctrl/Cmd+C**, **X** and **V** copy, cut and paste indexed pixels. Choose the top-left paste point with a selection or the pointer. Transparent pixels leave the destination intact. **Delete** clears and **Insert** fills. **Edit** also offers Mirror and Flip. With no selection these operations use the full cell.
- Add **Shift** to Copy or Paste for system PNG exchange. On Linux this uses `wl-copy` and `wl-paste` under Wayland or `xclip` under X11. The internal clipboard works without them. On paste, compare palette matches and choose indices or nearest RGB. The internal clipboard also retains firing-effect masks.

### Edit parts in context

In **Parts**, you can work on a single source frame while watching the assembled unit. Try adjusting a sleeve while the soldier walks.

1. In **Units**, choose **Walk** and press **D** or click **Parts**. For a particular layer in **Units** or **Guns**, press **L**, select it and choose **Edit parts**.
2. Choose **Right arm** in the left list. The frame number identifies the cell in the sheet named above the canvas. An asterisk marks an edited cell. Click a row, scroll over the list or use **Up / Down**. A hidden arm is still selectable.
3. Paint the sleeve. The solid pixels belong to the selected cell. **Guide** shows the rest of the pose through its transparent pixels. The inset shows how the game layers the pieces, including anything that covers the sleeve. Press **I** to inspect the source.
4. Use **Left / Right** to turn, **, / .** to step or **Space** to play. Clear any selection with **Esc** first. Spriter follows the part by its role as the drawing order changes. **O** shows that part on the previous tick while paused. If a part disappears, playback stops on the last valid cell.
5. Press **R** or **D** to inspect the assembled pose at the current facing and tick. Press **L** for **Count uses** before changing a shared frame. A flat pose edit can hide a source fix. Keep a session copy before using **Reset** on that pose.

Spriter uses the pieces the game actually draws. Some units have one **Legs** frame for both legs. Some combine the head and torso. For a dedicated FPS atlas cell use **L → Edit source**. A single flattened image has no separate limbs to select.

**File → Save All** preserves your edits across sheets. **Export** in Parts saves the selected cell without the guide. To export the whole pose, return with **R** first. For mod output check [the shared and private frame rules](#save-all-and-mod-exports).

## Sequence tools

Press **M**. For raw artwork mark a range with **B** and **N** first. FPS art uses the current row. A unit sequence uses the active pose, one or eight directions, and a selected layer, all layers or flat pictures. To adjust death frames, select Death first.

- **Align** changes X and Y. Click **Preview**, then click a filmstrip cell to adjust that slot. Check the centre and ground guides. Clipping blocks Apply.
- **Clone** or **Mirror** copies one facing or cell to another. Check any asymmetric equipment. **Swap arms** exchanges matching left and right sources.
- **Ramp** edits a 16-colour group. An asterisk selects all source groups or keeps each destination group. Negative Shade brightens. Zero stays transparent.

Review the count of changed cells. Shared cells change once. A conflicting operation needs a narrower selection. **Apply** makes one undo step. Use **J** to find another affected source.

## Save All and mod exports

**File → Save All** (**Ctrl/Cmd+Alt+S**) writes a fresh session folder with the loose original, changed frames, equipment pictures, item rules, effect masks, palette adjustments, armour shapes, model and hand bindings and death preview lengths. Keep `session.spriter` and its siblings together. Open it from File with the same game and mod order. Undo history starts fresh.

**File → Save As** writes a new PNG or static GIF. Check the displayed destination. Relative names go under `SpriteExports`. Existing names are refused. Quick exports of composed poses make flat images.

For a loose image or raw range open **File → Mod / Apply**. Verify the target set and absolute start frame. **Apply in memory** updates the current session from a loose image. **Export mod** writes indexed art and `Sprites.rul`. **Changed cells only** emits numbered PNGs, leaving neighbours intact. **Full sheet** also replaces blank cells. Select it to import a complete unedited file. Use a smaller range if the cells cross mod offsets.

- **Replacement** folders for shared frames include metadata for the active master. Copy the folder into a disposable profile’s `mods` directory and enable it after the source mod.
- **Owner-fragment** folders contain `OWNER.txt`. Apply these to a working copy of that mod at its own offset. A separate submod would allocate different private numbers.
- **FPS** targets use the atlas. Apply to the desired absolute cell (row × 8 + facing), then use **FPS art → Sheet**. Keep the atlas mapping and Classic armour rules separate.

## Compare frames

- **Speed** — click the rate beside Play to cycle through **0.5×**, **1×** and **2×**. Right-click cycles backwards. Changing the rate leaves the source files and frame order alone.
- **O** or **Onion** — in Art or Ground, pause to see a dotted guide wherever the previous frame extends past the current one. It follows the previous animation tick for a unit, the previous facing in FPS art and the previous slot in a sheet. At the start of a loop it wraps to the end. Edited frames take precedence. An empty or differently sized reference gives no overlay.
- **Hold Tab** — pause and show the original pixels in the current palette. Release Tab to return. In Art, hover over a pixel to read its coordinates, index, RGB colour and original index if it changed.
- **J** or **Edits** — jump to the next changed picture. This clears the filter and opens the corresponding FPS art, Unit or Sheet. A small square marks changed atlas thumbnails. The asterisk beside a frame, palette or Classic button marks a session change. **Info** lists the totals for all three.

![A Sentinel with the previous facing visible through transparent pixels](review.png)

*The blue guide makes it easier to check where the legs and feet move between facings.*

## Ground and hitboxes

The tools beneath the palette work in Pixels and on all three stages. **H** cycles through the available tools. **Art** restores normal painting and navigation. **Space** pauses or resumes playback.

### Align the feet

**Ground** shows a fixed cross at the reference point. Click the intended contact pixel, such as the centre between a pair of planted feet, to move that pixel to the cross. Use the arrow keys for one-pixel nudges. A move stops if it would crop a non-transparent pixel. **Z** undoes a move. The position is baked into the current frame’s pixels, so exporting it requires no offset file.

The cross is a registration guide. Composed units use the engine’s floor reference at row 40 or 48. Atlas cells start 16 rows into that buffer. Guides at the bottom edge sit on the final editable row. Raw 32×40 unit frames use the floor diamond at row 32. Other loose frames use a bottom-centre reference. For hovering units keep the intended clearance, and check several steps and facings before exporting. A move operates on the whole current picture, including any effects in a flattened shot. Use Frames for the underlying pieces.

![The ground reference on a UFO soldier](ground.png)

*The white cross marks the registration point. Nudge the artwork until the planted feet sit there.*

### Classic armour

Select **Units** or **Guns**, then **Classic**. The square at upper left is the top-down game footprint. For a large unit, click a quadrant or cycle **Part**. The numbering follows OXCE’s four-tile order. The highlighted volume on the stage approximates the projection of that footprint at the displayed pose. The top-down inset is the precise template data.

- **Loft** selects a 16×16 footprint from the loaded LOFTEMPS table for the chosen part. Editing the selection leaves the shared template file untouched.
- **Stand** and **Kneel** set the height in voxels. Select the corresponding pose to inspect it. **Lift** sets the bottom offset. Keep height plus lift within 25 voxels.
- Left-click a value to increase it and right-click to decrease it. **Undo** backs out Classic changes on this armour. **Reset** clears its overrides.
- **Rules** writes a numbered `.rul` file to `SpriteExports`. After editing, it contains the changed height fields and the entire template list if a footprint changed. Without edits it exports the displayed dimensions and footprint. Check inherited values on soldier-only armour before using them.

Classic edits apply to all views of the same armour during the session. An exported override affects every unit wearing that armour if you install it. Review it in a separate test mod loaded after the original. The editor never writes into the source ruleset. A raw sheet on its own has no armour, so it has no Classic controls.

### Realistic sprite hits

**Realistic** highlights opaque pixels. In sprite mode OpenXcom3D derives a hit from a visible pixel in the displayed facing. Left-drag to fill holes with the selected index. Existing solid pixels retain their colour. Right-drag clears pixels. The alpha change is visible when you return to Art. Pick colours in Art or from the palette. Each frame has its own edits.

**Export** saves the changed picture and **Sheet** includes those edits in a sequence. **Export mask** writes a binary indexed PNG for inspection. The game takes the silhouette from the installed artwork, so the mask file is a reference. Use FPS art or the original Frames and Sheets pieces when preparing a replacement. A composed preview is a working copy. A projectile or impact in a firing preview is excluded from the mask. Voxel-unit bodies use separate 3D geometry which this tool does not edit.

![The cyan Realistic silhouette on the same soldier](realistic.png)

*The gap between the legs remains open. Colour zero leaves that part of the mask clear.*

## Pixel ruler

Press **G** or click **Grid** on any editable sprite, including a unit, an individual vehicle tile, a HandOb, an effect or an equipment picture. **Shift+G**, the **…** beside Grid or a right-click on **Grid** opens the controls below the palette. **Done** or **Esc** returns to the drawing controls.

- **Spacing** starts at 1×1 source pixels. Click **1**, **4**, **8** or **16** for a square mesh. Adjust X or Y from 1 to 256 pixels with **−** and **+**. Hold **Shift** to step by eight. Turn off **Link X + Y** to set each axis independently. Relinking copies X to Y.
- **Colour and opacity**. Choose White, Black or Cyan, or pick a visible palette colour and click **Use ink**. The percentage controls line opacity in 5% steps. Colours are approximated in the current game palette. The ruler never edits that palette.
- **Numbers** toggles the two scales. They start at zero in the upper left of the frame and follow the artwork as you zoom and pan. At low zoom, the ruler skips closely spaced lines to keep the picture legible. Zoom in to see every pixel.
- **Slot grid** is independent. It uses the engine's 16×16 cells. The Slots and Hand previews use the item's actual footprint. Change that footprint with `invWidth` and `invHeight` in **Items**. Changing the pixel ruler never changes those values.

![TFTD equipment canvas showing both the 4 by 2 pixel ruler and the inventory slot grid](grid.png)

*TFTD · The gauss rifle with a 4×2 mesh at 50% opacity. The pale lines over empty space mark the separate 16×16 inventory cells.*

Hold **Tab** to compare the original without either guide. **Save all** remembers both guide settings in the session. Exported images and rules contain no guides.

## Editing and recovery

| Action | Control |
| --- | --- |
| Inspect the source file, dimensions and palette | **I** or **Info** |
| Pick an index | Click the palette or right-click a pixel |
| Paint, erase, replace all matching indices in this frame | Left drag, **E** then paint, **Shift+click** |
| Move the pixels by one step | **Shift+arrow**. Pixels crossing the edge are clipped. |
| Inspect fine detail | Wheel to zoom around the pointer, middle drag to pan, **Fit** to recenter, **G** for the pixel ruler, **Shift+G** for its settings |
| Undo / redo | **Z** / **Y** or left / right click **Undo**. **Shift+Z** also redoes a change. |
| Restore the current frame or Classic override | **Reset**. You can undo a reset. |
| Export the frame or sheet | In the profile, **Ctrl/Cmd+S** for one frame or **Ctrl/Cmd+Shift+S** for the sheet. In a loose document these open Save As. |
| Cycle palettes | **P** / **Shift+P** |
| Change R, G or B for the selected index | Left / right click its number to add / subtract one. Hold **Shift** for eight. Right-click **Palette** to reset that palette. |

**Undo follows the selection.** Spriter keeps up to 32 pixel changes across the session and a separate 32 changes for Classic armour. Each drag counts as one change. Undo and redo act on the current picture or the selected armour. Watching the animation and browsing other pictures leave the history intact. Palette adjustments have their own reset.

**What shares an edit?** Frames, Effects and Sheets share edits to the same underlying sheet and frame number. Guns and the unit’s Fire pose share a picture for the same model, weapon, facing, tick and rendering mode. Pixels and FPS use the eye-level composition. Classic and 3DIso share the isometric composition. Edits to a source cell appear wherever the renderer uses it. Direct painting on a composed picture makes a flat override for that pose.

Palette changes apply to all pictures using that palette. Index zero is transparent. Zoom, panning, the floor, the grid, hitbox guides and the previous-frame overlay stay out of exported artwork.

**Backup** copies resolved source bytes, including ZIP members and paired PCK/TAB files, once per source per session. Look under `SpriteExports/Backups/<session>/`. The numeric prefix distinguishes files with the same name. The editor automatically takes this step before painting, moving pixels or changing colours. A failed backup blocks the edit. For generated art with no source file Spriter saves an original-frame PNG in `SpriteExports`. A composed preview may draw from several files. Back up the specific source in Frames or Sheets before using it elsewhere.

**Export** saves a single 8-bit indexed PNG. **Sheet** exports every edited FPS atlas cell in the original 512-pixel-wide layout, or a sequence of up to eight columns for other tabs. Pose exports use one facing. Raw sheet filenames include the first and last source frame numbers. Empty slots stay transparent, even at the start of a sequence. For a very large sheet, set a shorter range first. The exported PNG is a working copy, with no automatic PCK conversion, ruleset rewrite or mod installation.

To discard a change, use Undo or Reset. To start over, close and reopen the editor. Original files stay in place. If you manually replaced a loose source file outside the editor, restore a copy of the matching backup under its original name, including the matching TAB for a PCK. Keep archived mods intact. Restore a damaged archive from its own original distribution. Use **Save All** before closing to keep the entire session. A single-frame export saves just that picture.

## Preview limits and troubleshooting

The stage is a simplified practice room. It shows the selected sprite, with a projected floor and a fixed viewing distance. It does not render a mission, trace bullets, reproduce combat timing or simulate damage. Guns uses the first compatible ammunition in slot zero, or the weapon’s own effects. Melee uses the configured strike. For other ammunition, search its ID in Effects. The FPS stage shows the actor from eye level. It does not recreate a first-person HUD or held-weapon overlay.

Unit previews use a stand-in for soldier-only armour. A script that needs a specific campaign, equipment or mission may behave differently. Some poses repeat a frame or have no artwork. Missing unit parts are reported on the status line. Check **Frames** for raw pieces and **Sheets** for sparse frame numbers, special sequences and mod-defined effects. A whole sheet can contain many independent animations. Select a smaller loop when their boundaries are not described by a rule.

If startup fails, check `OXCE3Dspriter.log` in the user folder. Verify the selected profile, original files, mod dependencies and configuration. Try a fresh profile with just one game to isolate an incompatible mod. For a useful report, include the release, platform, mod versions, tab, ID, facing, pose and tick. Remove personal paths before sharing a log.
