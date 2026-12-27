# Artist’s guide

[Overview](../README.md) · [Build instructions](build.md)

## Using your mod profile

Spriter reads the same mod IDs, load order, dependencies and virtual resource paths as the pinned OXCE3D engine. The user directory normally contains `UFO/` or `TFTD/`, `mods/` and `options.cfg`. A profile can have both games. Copying saves is unnecessary. The profile must be writable for the log, backups and exports.

For portable Windows and Linux installs you can copy those folders and the configuration into the release’s `user` folder. Keep the original game folder names. For instance, `user/UFO/GEODATA` is correct. If your installation stores mods in the game’s `data/standard` directory, copy any required third-party mods into the editor profile’s `mods` directory. Spriter already has its own FPS atlas.

To read an existing profile directly, set `SPRITER_USER` to an absolute user directory. Set `SPRITER_CFG` only if the folder containing `options.cfg` is different. The editor never writes back the game’s options. Exit and relaunch after changing mods. A mod must be enabled in the chosen configuration for its units to appear. Only load mods you trust.

**Linux** — run from the unpacked folder. For an AppImage profile you might use

```sh
SPRITER_USER="$HOME/.local/share/openxcom3d" SPRITER_CFG="$HOME/.config/openxcom3d" ./spriter.sh
```

**Windows** — in PowerShell, from the unpacked folder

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

1. Open **Units**. Press **/**, type part of a name such as `SENTINEL`, then press **Enter**. Backspace removes characters. Use **Up/Down** or the wheel over the list to select a result.
2. Cycle the pose with **A** or click its name. Right-click the pose or use **Shift+A** to step back. **Left/Right** change facing. **Space** plays the selected pose. Use **,** and **.** to stop and move one tick. Directions and raw frames start at zero. The pose counter starts at one.
3. Switch stages with **V** or the labelled buttons. Classic uses the isometric unit renderer. 3DIso rotates in 45-degree steps with **[** and **]**. FPS uses dedicated eye-level artwork where it exists and the normal unit renderer elsewhere. The status line names the renderer. The pose tick survives a switch. Atlas and raw frames show the selected artwork directly.
4. Switch between **Units** and **Frames** to inspect the same model. **Guns** uses the last unit. Choose a weapon there, then return to Units to see the equipped pose. Press **U** on Units to clear the weapon. Some designs have a built-in weapon or no hand animation.
5. In **Effects**, **Frames** or **Sheets**, use **Left/Right** for single frames and **Page Up/Down** for ten. Set **B** at the beginning and **N** at the inclusive end of a custom sequence. Play or export that range. Selecting a different row resets the range. **Home/End** select the first or last list entry.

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

## Editing and recovery

| Action | Control |
| --- | --- |
| Inspect the source file, dimensions and palette | **I** or **Info** |
| Pick an index | Click the palette or right-click a pixel |
| Paint, erase, replace all matching indices in this frame | Left drag, **E** then paint, **Shift+click** |
| Move the pixels by one step | **Shift+arrow**. Pixels crossing the edge are clipped. |
| Inspect fine detail | Wheel to zoom, middle drag to pan, **Fit** to recenter, **G** for grid at 4× or larger |
| Undo / redo | **Z** / **Y** or left / right click **Undo**. History holds 32 changes on the current frame. Switching frames clears history and retains edits. |
| Restore the current frame | **Reset** |
| Cycle palettes | **P** / **Shift+P** |
| Change R, G or B for the selected index | Left / right click its number to add / subtract one. Hold **Shift** for eight. Right-click **Palette** to reset that palette. |

An edit changes the selected picture in memory. Pixel edits are scoped to that tab, facing and tick. A composed unit in FPS and its Classic counterpart can be edited independently. Palette changes apply to all pictures using that palette. Index zero is transparent. Zoom, panning, the practice floor and the grid never appear in a PNG.

**Backup** copies resolved source bytes, including ZIP members and paired PCK/TAB files, once per source per session. Look under `SpriteExports/Backups/<session>/`. The numeric prefix distinguishes files with the same name. The editor automatically takes this step before painting, moving pixels or changing colours. A failed backup blocks the edit. For generated art with no source file Spriter saves an original-frame PNG in `SpriteExports`. A composed preview may draw from several files. Back up the specific source in Frames or Sheets before using it elsewhere.

**Export** saves a single 8-bit indexed PNG. **Sheet** exports every edited FPS atlas cell in the original 512-pixel-wide layout, or a sequence of up to eight columns for other tabs. Pose exports use one facing. Empty slots are transparent. For a very large sheet, set a shorter range first. The exported PNG is a working copy, with no automatic PCK conversion, ruleset rewrite or mod installation.

To discard a change, use Undo or Reset. To start over, close and reopen the editor. Original files stay in place. If you manually replaced a loose source file outside the editor, restore a copy of the matching backup under its original name, including the matching TAB for a PCK. Keep archived mods intact. Restore a damaged archive from its own original distribution. Session edits disappear on exit, even after exporting just one frame.

## Preview limits and troubleshooting

The stage is a simplified practice room. It shows the selected sprite, with a projected floor and a fixed viewing distance. It does not render a mission, trace bullets, reproduce combat timing or simulate damage. Guns uses the first compatible ammunition in slot zero, or the weapon’s own effects. Melee uses the configured strike. For other ammunition, search its ID in Effects. The FPS stage shows the actor from eye level. It does not recreate a first-person HUD or held-weapon overlay.

Unit previews use a stand-in for soldier-only armour. A script that needs a specific campaign, equipment or mission may behave differently. Some poses repeat a frame or have no artwork. Missing unit parts are reported on the status line. Check **Frames** for raw pieces and **Sheets** for sparse frame numbers, special sequences and mod-defined effects. A whole sheet can contain many independent animations. Select a smaller loop when their boundaries are not described by a rule.

If startup fails, check `OXCE3Dspriter.log` in the user folder. Verify the selected profile, original files, mod dependencies and configuration. Try a fresh profile with just one game to isolate an incompatible mod. For a useful report, include the release, platform, mod versions, tab, ID, facing, pose and tick. Remove personal paths before sharing a log.
