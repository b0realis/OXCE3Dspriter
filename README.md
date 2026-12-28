# OXCE3Dspriter

A standalone item and indexed-colour sprite editor for OpenXcom Extended and OpenXcom3D. Step through a Sentinel’s walk, watch a rifle round leave the muzzle, or find the frame where a falling unit loses a limb. Pause, paint a pixel and play the sequence again. Build an eight-facing HandOb or edit a four-tile vehicle while watching the assembled result.

**[Download the latest release](https://github.com/b0realis/OXCE3Dspriter/releases/latest)** · [Artist’s guide](docs/guide.md) · [Build from source](docs/build.md)

![A ROSIGMA Sentinel on the eye-level preview stage, with the walk cycle selected and the campaign palette on the right](docs/spriter.png)

*ROSIGMA · A Sentinel in FPS view, on the second tick of its walk.*

## First launch

Unpack the complete archive. You need your own UFO or Terror From the Deep game data. For an existing installation, see [using your mod profile](docs/guide.md#using-your-mod-profile).

| Platform | Start here |
| --- | --- |
| Linux x86-64 | Place the original `UFO` or `TFTD` folder in `user/` and run `./spriter.sh`. |
| Windows x64 | Place the original game folder in `user\` and double-click `spriter.bat`. |
| macOS, Apple silicon and Intel | Open `OXCE3Dspriter.app`. The app looks in `~/Library/Application Support/OpenXcom3D/`, then `OpenXcom/`. |

Spriter opens its own window. There is no game-menu entry. The editor reads the chosen campaign’s active mod list. It keeps edits in memory. **File → Save All** creates a reopenable session. **File → Save As** writes a new indexed PNG or static GIF.

**[New in 1.3.0](docs/v1.3.0.md)** · Play animated terrain, check adjoining tiles and compare a wall with its rubble in Classic, 3DIso or FPS.

## A quick tour

| Tab | What to try |
| --- | --- |
| **FPS art** | Browse all 549 atlas rows and eight facings. Click a thumbnail to examine that direction. |
| **Units** | Search by unit, armour or sheet. Press **A** to cycle through idle, walk, turn, kneel, aim, fire, death and burning. |
| **Frames** | See the original pieces of the selected unit’s sheet. **Info** shows the file, dimensions and active palette. |
| **Effects** | Inspect smoke, fire, explosions, projectiles, impacts, misses, melee and psi effects where defined. |
| **Sheets** | Explore loaded sprite sets, including mod-specific sequences. Use **B** and **N** to mark a loop. |
| **Guns** | Select a unit first, then choose a weapon. Step through raising, firing, projectile travel, impact and recovery. |
| **Items** | Press **K** to edit item rules, create an item or paint its equipment picture. Search by name or ID. |
| **HandObs** | Browse held items, paint eight facings and check the grip on an equipped soldier. |
| **2x2** | Filter large units, edit individual hull tiles and inspect the whole vehicle or creature. |

**Space** plays or pauses. **,** and **.** step through the animation. **V** switches between Pixels, Classic ISO, 3DIso and FPS. **[** and **]** orbit the 3DIso stage. Equipment pictures have their own slot and hand previews.

Press **G** on any sprite canvas for the [pixel ruler](docs/guide.md#pixel-ruler). **Shift+G** opens the spacing, colour, opacity and number controls. For equipment, **Slot grid** stays on a separate switch and uses the game's 16×16 inventory cells. You can show either guide, both or neither.

### Find a sprite on the whole sheet

Press **F** or click **Overview** above the canvas. Hover to read the frame number and source coordinates. **Click a cell to edit it** or press **Esc** to return. The [sheet guide](docs/guide.md#sheet-overview) explains how mod images, packed sets and shared frame numbers work.

![The Sentinel walk cycle in the FPS atlas, with eight columns for the eight directions](docs/overview.png)

*The Sentinel’s eight directions sit side by side. The blue outline marks the frame you opened and the white outline follows the pointer.*

### Try a door in its wall

Open **Terrain**. Pick a set and select **Doors**. Press **Space** to play, **Join** to add neighbouring tiles and **Compare** to check what remains after a hit. **Paint frame** opens the exact source picture. Check the collision volume and export edited MCD rules from the same tab.

![A barn doorway in 3DIso beside the same wall with the door destroyed](docs/terrain-barn.png)

*UFO · BARN record 17 between two wall sections. The destroyed view follows record 25. [Try this setup](docs/guide.md#terrain-workbench).*

![A sliding UFO door with a wall on each side and eight animation slots](docs/terrain-ufo.png)

*UFO · U_WALL02 in FPS. The opening is partway through its animation. Click any slot to inspect a frame.*

### Paint a screen or a terrain tile

In **Sheets**, click **Images** for single pictures such as inventory portraits, backgrounds and interface art. Click **Terrain** for tiles, walls, doors and scenery. Click the active filter again to see every set.

![Forest terrain shown in the sheet browser with a magnified tree beside the grid](docs/terrain.png)

*FOREST.PCK · Hover over a tree to inspect it at a larger size. Click to paint. **File → Mod / Apply** writes a new terrain pair with all 59 frames in their original order. See [terrain and image exports](docs/guide.md#screens-and-terrain).*

### Edit an item and its equipment picture

Choose **Items → Inventory art**. Start with the item’s current picture or click **Blank**. To reuse another design, click **Copy art**, choose the destination item on the left, then **Paste art**. Paint the differences and check both previews. **Write .rul** gives the edited item its own image, even if several items shared the original.

![The equipment editor with the rifle picture, slot grid, hand preview and copy controls](docs/equipment.png)

*UFO · A 1×3 rifle on the 32×48 inventory canvas. The small views show the rifle packed into slots and centred in a soldier’s hand.*

Press **K** for properties. Search for a key such as `power` or `confAuto.shots`, enter a value and press **Set**. **Save all** keeps a working session. **Write .rul** creates a new submod under `SpriteExports` with the changed properties and equipment pictures. [Item editor walkthrough](docs/guide.md#items)

### Draw a held item

Choose a soldier in **Units**. Open **HandObs**, select an item and try **Left / Right** and **Idle / Aim / Kneel**. Use **New strip** to start from scratch. **Register → Register new strip** exports eight private frames for one item. The original shared strip stays intact. [HandObs walkthrough](docs/guide.md#handobs)

![A rifle in the HandObs editor, with the left-hand aiming preview and eight facings](docs/handobs.png)

*UFO · The equipped view at left responds as you paint the selected cell.*

### Assemble four tiles

Choose **2x2**, then **1–4** to work on individual body tiles. **R** returns to the unit. **Export 4 tiles** gives you the separate cells, an assembled preview and the source mapping. **File → New 2x2** starts a blank body. [Four-tile workflow](docs/guide.md#four-tile-units)

![An editable Cyberdisc tile and the assembled Cyberdisc with its engine](docs/four-tiles.png)

*UFO · The front quadrant remains independent of the overlapping tiles and propulsion artwork.*

### Fix one facing

1. Choose a unit and a weapon in **Guns**. **Ctrl/Cmd+click** the weapon to isolate it. Click again to edit the source cell. **R** returns to the pose.
2. For a loose weapon strip, use **File → Open** and choose **Weapon strip**. Set the facing, press **S** to select pixels and nudge with the arrows. **File → Mod / Apply → Apply in memory** previews the changed cell on the equipped unit.
3. **L** shows which files and layers supplied the picture. **M** previews alignment, cloning, mirroring, arm swaps and colour changes. Review the affected cells before **Apply**.
4. Save the project with **Ctrl/Cmd+Alt+S**. To prepare a test mod, export the changed cells with **File → Mod / Apply**. Private mod frames get a fragment for their original owner.

![Eight Sentinel directions and the number of cells affected by a shade adjustment](docs/sequence.png)

*ROSIGMA · A brighter ramp preview across eight Sentinel facings. The shared guides help spot a drifting foot.*

[Open artwork, inspect layers and export replacements](docs/guide.md#open-or-create-artwork) · [Scope and validation](docs/authoring-roadmap.md)

### Review a change

Pause a walk at **0.5×**, press **O** and line up a foot against the previous pose. Hold **Tab** to see the original pixels. Release it to see the edit again. The wheel zooms around the pointer.

![A green Sentinel in the FPS atlas with a blue dotted outline from the previous facing, two edited frames and a mark on the selected thumbnail](docs/review.png)

*The blue dots show where the previous facing extends beyond the current one. The small square on the fourth thumbnail marks an edit. Neither guide appears in the PNG.*

Use **J** or **Edits** to cycle through changed pictures. **Z** undoes a change on the selected picture even after you play the animation or browse another tab. When browsing game resources, **Ctrl/Cmd+S** exports that frame. Add **Shift** to export the sheet. In a loose document the shortcut opens Save As. See [editing and recovery](docs/guide.md#editing-and-recovery) for what carries across tabs.

![The original X-COM soldier walking on a rotated isometric practice floor](docs/iso.png)

*UFO · The armour preview uses the active rules and palette.*

![A rifle shot paused in flight with a soldier on the practice range](docs/rifle.png)

*UFO · The rifle preview uses the weapon’s first compatible ammunition. The practice stage illustrates motion without simulating combat.*

## Line up the feet and check a hit

Press **H** or use the controls beneath the palette.

| Tool | What changes |
| --- | --- |
| **Ground** | Click a sole to place it at the cross, or nudge the artwork with the arrow keys. A move that would clip a painted pixel is refused. |
| **Classic** | In Units or Guns, inspect the top-down footprint and projected volume. Pick a tile, change its LOFTEMPS template and adjust standing, kneeling and floating heights. **Rules** writes an OXCE armour override. |
| **Realistic** | Inspect the opaque sprite silhouette. Add solid pixels in the selected colour or clear them with a right drag. **Export** keeps the artwork. **Export mask** makes a separate white-on-transparent reference. |

![A four-tile Sentinel with its Classic hit volume and top-down footprint](docs/classic-hitbox.png)

*ROSIGMA · Click a quadrant of the footprint to select the corresponding armour part. The sloping outline is a visual guide.*

[How alignment, masks and Classic overrides work](docs/guide.md#ground-and-hitboxes)

## Protect your work

Before the first change, Spriter copies the identifiable original sprite files to `SpriteExports/Backups/` in the selected user folder. **Backup** also works on demand. **Export** writes the displayed frame. **Sheet** writes the full FPS atlas or the current sequence. Quick exports get a new numbered filename. Save As refuses an existing filename. Save All creates a new folder under `SpriteExports`. Open its `session.spriter` to resume.

[Read about editing, backups and preview limits](docs/guide.md#editing-and-recovery). Painting directly on a composed preview creates a flat override for that pose. Use **Layers** to edit a part wherever it appears.

## Credits and licence

Built on OpenXcom, OpenXcom Extended and [OXCE3D](https://github.com/b0realis/OXCE3D). Thank you to the mod authors and players who helped spot missing poses, mismatched weapons and awkward animation. The examples show UFO, TFTD and ROSIGMA with locally installed data. Thanks to bohemond-of-antioch for [UnitSpriteStudio](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio), a useful reference for the authoring workflow. Original games and third-party mod packages are supplied by the player.

[GNU GPL version 3 or later](LICENSE) · [Release notes](docs/v1.3.0.md)
