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
