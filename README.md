# OXCE3Dspriter

A standalone, indexed-colour sprite editor for OpenXcom Extended and OpenXcom3D. Step through a Sentinel’s walk, watch a rifle round leave the muzzle, or find the frame where a falling unit loses a limb. Pause, paint a pixel and play the sequence again.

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

Spriter opens its own window. There is no game-menu entry. The editor reads the chosen campaign’s active mod list. It keeps changes in memory until you export a new indexed PNG.

## A quick tour

| Tab | What to try |
| --- | --- |
| **FPS art** | Browse all 549 atlas rows and eight facings. Click a thumbnail to examine that direction. |
| **Units** | Search by unit, armour or sheet. Press **A** to cycle through idle, walk, turn, kneel, aim, fire, death and burning. |
| **Frames** | See the original pieces of the selected unit’s sheet. **Info** shows the file, dimensions and active palette. |
| **Effects** | Inspect smoke, fire, explosions, projectiles, impacts, misses, melee and psi effects where defined. |
| **Sheets** | Explore loaded sprite sets, including mod-specific sequences. Use **B** and **N** to mark a loop. |
| **Guns** | Select a unit first, then choose a weapon. Step through raising, firing, projectile travel, impact and recovery. |

**Space** plays or pauses. **,** and **.** step through the animation. **V** switches between Pixels, Classic ISO, 3DIso and FPS. **[** and **]** orbit the 3DIso stage. All tabs work in all four views.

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

Before the first change, Spriter copies the identifiable original sprite files to `SpriteExports/Backups/` in the selected user folder. **Backup** also works on demand. **Export** writes the displayed frame. **Sheet** writes the full FPS atlas or the current sequence. Existing exports get a new numbered filename. Export before closing.

[Read about editing, backups and preview limits](docs/guide.md#editing-and-recovery). Unit and firing previews are flattened pictures. Use **Frames** or **Sheets** to edit the underlying artwork.

## Credits and licence

Built on OpenXcom, OpenXcom Extended and [OXCE3D](https://github.com/b0realis/OXCE3D). Thank you to the mod authors and players who helped spot missing poses, mismatched weapons and awkward animation. The examples show UFO and ROSIGMA with locally installed data. Original games and third-party mod packages are supplied by the player.

[GNU GPL version 3 or later](LICENSE) · [Release notes](docs/v1.0.0.md)
