# OXCE3Dspriter

**[Download the latest release](https://github.com/b0realis/OXCE3Dspriter/releases/latest)** · [Artist’s guide](docs/guide.md) · [Build from source](docs/build.md) · [Report a problem](https://github.com/b0realis/OXCE3Dspriter/issues)

OXCE3Dspriter is a standalone sprite, item and terrain editor for **OpenXcom Extended** and **OpenXcom3D**. Load your campaign’s mods, pause a walk or a rifle shot, and trace the picture back to the exact frame that drew it. Paint a correction and replay the same moment in Classic ISO, 3DIso or FPS.

![A ROSIGMA Sentinel mid-stride in the FPS preview, with the unit list on the left and the campaign palette on the right](docs/spriter.png)

*ROSIGMA · A Sentinel on the second tick of its walk. Switch views without losing the pose.*

**[New in 1.3.0](docs/v1.3.0.md)** · The [Terrain tab](#terrain-in-130) lets you play a door animation, line up adjoining walls and compare an intact tile with the rubble it leaves behind.

[Get started](#get-started) · [Find a frame](#find-and-fix-a-frame) · [Parts](#edit-a-unit-piece-by-piece) · [Items and weapons](#items-and-weapons) · [Large units and hitboxes](#large-units-and-hitboxes) · [Terrain](#terrain-in-130) · [Save and export](#save-and-export)

## Get started

Unpack the complete archive. You need your own copy of **UFO: Enemy Unknown** or **X-COM: Terror From the Deep**. Spriter starts in its own window, outside the game.

| Platform | First launch |
| --- | --- |
| Windows x64 | Put the original `UFO` or `TFTD` folder inside `user` and double-click `spriter.bat`. |
| Linux x86-64 | Put `UFO` or `TFTD` inside `user/` and run `./spriter.sh`. Requires glibc 2.34 or newer. |
| macOS 11+, Apple silicon and Intel | Open `OXCE3Dspriter.app`. It looks for game data in `~/Library/Application Support/OpenXcom3D/`, then `~/Library/Application Support/OpenXcom/`. |

**Window too large?** Press **F10** to fit it to your desktop. Drag an edge to resize, or open **File → Display** to pick a size. **F11** toggles fullscreen. On a Mac you can also press **Option+Return**. [Window controls](docs/guide.md#window-and-fullscreen)

**Already playing with mods?** Point `SPRITER_USER` at your existing user folder. If `options.cfg` lives elsewhere, set `SPRITER_CFG` to its directory. Spriter reads the enabled mods in load order. Restart it after changing the list. You can leave your saves where they are.

[Profile instructions for Windows Setup, portable ZIPs, Linux AppImage and macOS](docs/guide.md#using-your-mod-profile)

## Find and fix a frame

1. Open **Units**, press **/**, type part of a name and press **Enter**. Try **A** to cycle through idle, walking, turning, kneeling, aiming, firing, death and burning.
2. Press **Space** to play or pause. Step with **,** and **.**. Change facing with **Left** and **Right**. Press **V** to switch views or **[** and **]** to orbit in 3DIso.
3. Press **L** to see the layers. **Ctrl/Cmd+click** a visible part to isolate it, then click again to edit its source. Press **I** for the file, dimensions and palette. **R** returns to the pose.
4. Right-click a pixel to pick its colour and drag with the left button to paint. Hold **Tab** to compare the original. **Z** undoes an edit, **Y** redoes it and **J** jumps to the next edited picture.

**Choose where the fix belongs.** Painting a composed pose gives you a flat picture of that moment. Editing a source frame changes every pose that uses it. [Inspect layers and selections](docs/guide.md#layers-and-selections)

### Edit a unit piece by piece

**Available on main after 1.3.0.** Open **Units → Walk** and press **D** for **Parts**. Choose an arm, the torso or the legs on the left. Paint the source frame while the assembled unit updates below the list. Turn with **Left / Right** or play with **Space**. Spriter follows the same arm even when it passes behind the body.

![TFTD aquanaut with Right arm selected in the parts list, a stippled guide on the canvas and the assembled walker below](docs/parts.png)

*Terror From the Deep · The solid green glove belongs to right arm frame 121. The dotted body is a guide and stays out of the exported pixels.*

[Editing parts and shared frames](docs/guide.md#edit-parts-in-context) · In the [1.3.0 release](https://github.com/b0realis/OXCE3Dspriter/releases/tag/v1.3.0), use **L → Edit source** and **R** to check the assembled pose.

### Start from the whole sheet

Press **F** or click **Overview**. Hover over a cell to see its frame ID, row, column and source coordinates. Click to edit it. On a unit, press **R** to return to the assembled pose. In **FPS art**, the supplied atlas has 549 rows of eight facings. **Sheets** also shows mod images with their own cell sizes and packed sets with numbered frames.

![Eight Sentinel facings per row in the FPS atlas, with the hovered frame enlarged on the right](docs/overview.png)

*ROSIGMA · The blue outline marks the starting frame. The white outline follows the pointer.*

![X-Piratez MUT_4.png subdivided into 16 columns and 9 rows of 32 by 40 pixel frames](docs/overview-slices.png)

*X-Piratez · Frame 73 starts at pixel (288, 160). The preview lets you identify a small body part before opening the cell.*

Use **B** and **N** to mark the first and last frames of a loop in **Frames**, **Effects** or **Sheets**. Pause and press **O** to see where the previous frame extends past the current one. **M** previews changes across a sequence, including alignment, mirroring, arm swaps and palette adjustments.

![A Sentinel with a dotted outline from the previous facing and an edited frame marked in the strip](docs/review.png)

*ROSIGMA · The blue dots reveal how the foot shifts between facings. The guides stay out of exported artwork.*

[Sheet overview](docs/guide.md#sheet-overview) · [Sequence tools](docs/guide.md#sequence-tools) · [Compare frames](docs/guide.md#compare-frames)

## Items and weapons

An item can have three different pictures. Choose the one you want to change.

| Where it appears | Where to edit it |
| --- | --- |
| Equipment screen and inventory | **Items → Inventory art** edits the `BIGOBS.PCK` picture. Start blank or use **Copy art** and **Paste art** to adapt another item’s design. |
| In a soldier’s hands | **HandObs** edits the eight directional drawings. Choose a soldier in **Units** first, then check both hands while standing, aiming or kneeling. |
| On the ground | Use the **Floor** link in **Items** to inspect the referenced floor sprite where available. |

![A TFTD Gauss Rifle with a cyan measuring grid, separate inventory slots and previews at left](docs/grid.png)

*Terror From the Deep · A 4×2 pixel ruler over a Gauss Rifle. The separate 16×16 slot grid shows how much inventory space the weapon occupies.*

Press **G** on any sprite canvas to toggle the ruler. **Shift+G** changes spacing, colour, opacity and numbering. Equipment has its own **Slot grid** switch. [Pixel ruler](docs/guide.md#pixel-ruler)

![A rifle in the HandObs editor, with the left-hand aiming preview and eight facings](docs/handobs.png)

*UFO · The equipped soldier on the left shows how the rifle sits in the hand as you paint. **New strip → Register → Register new strip** gives one item eight private frames.*

### Change a rule and test the pose

Open **Items** with **K**. Search by name or ID, select a property such as `weight` or `confAuto.shots`, enter the value and press **Set**. **Write .rul** creates a separate mod with the changed properties and any edited inventory pictures. A changed picture gets its own frame even when several items shared the original.

![The item editor showing a rifle’s original weight, edited value and source line](docs/items.png)

*UFO · The rifle’s original weight is 8. The proposed value is 16. Asterisks mark pending changes.*

Choose a soldier in **Units**, then choose a weapon in **Guns**. Step through its firing sequence. **Effects** lets you inspect individual projectiles, impacts, explosions, smoke and other effects defined by the active profile.

![A rifle round in flight on the FPS practice stage](docs/rifle.png)

*UFO · A shot paused in flight. The preview uses the weapon’s first compatible ammunition. Test damage and other combat rules in a battle.*

[Item properties](docs/guide.md#items) · [Equipment artwork](docs/guide.md#equipment-artwork) · [HandObs](docs/guide.md#handobs)

## Large units and hitboxes

Choose **2x2** to list large units. Pick a facing and press **1–4** to edit a body tile while seeing the assembled unit. **R** returns to the pose. **File → New 2x2** starts a blank body. **Export 4 tiles** saves the cells, an assembled preview and, for loaded units, their source mapping.

![An editable Cyberdisc quadrant and the complete unit with its propulsion artwork](docs/four-tiles.png)

*UFO · Tile 4 contributes the front edge of the Cyberdisc. The propulsion effect is a separate layer.*

Press **H** to cycle through alignment and hitbox tools.

| Tool | What you can change |
| --- | --- |
| **Ground** | Click a sole to place it at the ground marker or nudge the artwork. Spriter checks for clipping before moving it. |
| **Classic** | Pick a footprint tile, assign a LOFTEMPS collision template and adjust standing, kneeling and floating heights. **Rules** writes an armour override. |
| **Realistic** | Paint or erase opaque pixels in the sprite silhouette. **Export mask** saves a separate reference image. |

![A four-tile Sentinel with its Classic hit volume and top-down footprint](docs/classic-hitbox.png)

*ROSIGMA · Select a quadrant in the footprint at the upper left to inspect its collision template.*

[Four-tile units](docs/guide.md#four-tile-units) · [Ground and hitboxes](docs/guide.md#ground-and-hitboxes)

## Terrain in 1.3.0

The **Terrain** tab connects each object’s artwork to its MCD record. Play a swinging door, step through a sliding door or check animated scenery. Switch between Classic ISO, 3DIso and FPS to examine the joins.

To reproduce the barn below, open **BARN** in UFO. Select wall **#6** and click **A Auto** and **B Auto** to pin it on both sides. Select door **#17**, choose the **Y** axis, then **3DIso → Compare**.

![The same two barn walls flanking an intact door on the left and its destroyed replacement on the right](docs/terrain-barn.png)

*UFO · The door changes to record #25. The two neighbouring walls stay in place, making gaps easy to spot.*

![A UFO door partway through its sliding animation in FPS, with the eight frame slots below](docs/terrain-ufo.png)

*UFO · U_WALL02 in FPS. Repeated frame numbers share one picture. **Paint frame** opens the selected picture in Sheets.*

Use **Collision** to inspect the occupied volume. Each of the 12 layers uses a 16×16 template covering two voxel heights. Adjust template assignments, movement costs, armour and destruction links, then export **Rules** for the current set. The preview follows one destruction link on an isolated stage. [Terrain walkthrough and field reference](docs/guide.md#terrain-workbench)

**Working with individual pictures?** Choose **Sheets → Terrain** to paint floors, walls, doors and scenery. **Sheets → Images** opens individual pictures such as backgrounds, portraits and interface art.

![Forest terrain shown in the sheet browser with a magnified tree beside the grid](docs/terrain.png)

*UFO · FOREST.PCK has 59 frames. A terrain export keeps them in order so the original MCD references still point to the right artwork.*

## Save and export

Spriter keeps edits in memory and copies identifiable source files to `SpriteExports/Backups/` before the first change. **Backup** also works on demand. The original game files stay in place.

| Goal | Command and result |
| --- | --- |
| Resume work later | **File → Save All** (**Ctrl/Cmd+Alt+S**) creates a new session folder. Keep its files together and open `session.spriter` with the same mod order. |
| Share one picture or a sheet | **Export** (**Ctrl/Cmd+S**) or **Sheet** (**Ctrl/Cmd+Shift+S**) writes an indexed PNG from the profile. **Save As** writes a new indexed PNG or static GIF for a loose document. |
| Replace sprite frames | **File → Mod / Apply** exports replacement art and rules. Choose **Changed cells only** to keep neighbouring frames intact. |
| Replace terrain artwork | In **Sheets**, use **File → Mod / Apply → Export PCK + TAB** for a complete terrain pair. Export edited MCD rules separately in 1.3.0. |

**File → Open** accepts indexed PNGs, single-image GIFs and Spriter sessions. **Convert RGB** maps opaque PNG colours to the game palette. Animated GIFs, APNGs and partially transparent conversions are unsupported.

Test exports in a separate profile. Enable a generated submod after its source. If an export includes `OWNER.txt`, follow its instructions on a working copy of the owning mod. A full terrain export can include original game or mod artwork, so check what you can share before distributing it.

[Formats and templates](docs/guide.md#open-or-create-artwork) · [Mod exports](docs/guide.md#save-all-and-mod-exports) · [Backups and recovery](docs/guide.md#editing-and-recovery)

## Compatibility and feedback

Local checks covered UFO, TFTD and ten mod profiles, including X-Piratez, The X-Com Files, The World of (Terrifying) Silence, Final Mod Pack, UNEXCOM, UNEXCOM Bureau 11, Warhammer 40,000, ROSIGMA, Area 51 and the Community Map Pack. The [validation notes](docs/authoring-roadmap.md#validation) describe the checks, the UNEXCOM compatibility fix and known ROSIGMA exceptions.

**Voxel unit editing** is under study in [issue #1](https://github.com/b0realis/OXCE3Dspriter/issues/1). The Terrain tab uses OXCE3D’s voxel builder for map objects. Spriter cannot yet edit generated unit bodies or import `.vox` files.

When [reporting a problem](https://github.com/b0realis/OXCE3Dspriter/issues), include your Spriter version, platform, active mods, tab, unit or item ID, facing, pose and frame. A screenshot helps. [Troubleshooting](docs/guide.md#preview-limits-and-troubleshooting)

## Credits and licence

Built on OpenXcom, OpenXcom Extended and [OXCE3D](https://github.com/b0realis/OXCE3D). Thank you to the mod authors and players who helped spot missing poses, mismatched weapons and awkward animation. Thanks to bohemond-of-antioch for [UnitSpriteStudio](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio), a useful reference for the authoring workflow. Original games and third-party mod packages are supplied by the player.

[GNU GPL version 3 or later](LICENSE) · [1.3.0 release notes](docs/v1.3.0.md) · [1.2.0 release notes](docs/v1.2.0.md)
