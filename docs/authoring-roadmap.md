# Spriter authoring priorities

**Authoring pass · 28 December 2026**

Compared [UnitSpriteStudio 1.7.0](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio/releases/tag/1.7.0) at [2d3dccb](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio/tree/2d3dccbf23dd5c6c40ff174afef174a0c169b0c2) with the local OXCE3Dspriter working tree based on `8091391`, including the latest [editing and review controls](guide.md#compare-frames). The table is the starting comparison. The [implemented workflows](#implemented-workflows) and [artist’s guide](guide.md) describe the source build after this pass.

The first milestone is simple. Open a loose weapon strip, correct a hand position, inspect all eight facings on a soldier, save a working copy and load the result in a test mod. The originals stay intact. The artist can see exactly which file, cell and palette will change.

## What each tool reads and writes

| Asset | UnitSpriteStudio | Spriter before this pass |
| --- | --- | --- |
| Indexed PNG | Opens, creates, reloads and saves loose art. Standard unit cells are 32×40. Single images can use custom dimensions. | Reads game and mod resources through the active profile. Exports indexed frames, sequences, the FPS atlas and binary silhouette PNGs. No loose-file Open or Reload. |
| GIF | Reads and writes indexed sheets. Its GIF encoder adds a single bitmap. | Can show GIF artwork loaded by the game. No standalone GIF import or GIF export. |
| Held items | Loads and saves a 256×40 strip separately. Also imports HandObMaker clipboard data. | Guns previews an equipped weapon. Sheets exposes loaded HANDOB frames. There is no separate working strip linked to the preview. |
| Classic game assets | I found no native PCK/TAB or DAT reader or writer in the application. | The engine reads PCK/TAB and some DAT sets. Spriter can back up source bytes. Its edited art exports as PNG. |
| Rules | Copies a sprite registration snippet with cell dimensions, sheet size and a placeholder path. | The Rules button writes Classic armour footprints and heights. It does not register replacement artwork. |
| Palettes and clipboard | Recognises game palettes and the image palette. Can preserve indices or match colours. Supports bitmap paste and an internal indexed clipboard. | Uses the active profile’s palettes and supports RGB changes. Lacks a loose image palette comparison, remap preview and selection clipboard. |

Sources include the reference [file menus](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio/blob/1.7.0/UnitSpriteStudio/MainWindow.xaml#L22-L94), [frame decoder and encoders](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio/blob/1.7.0/UnitSpriteStudio/FrameSource.cs#L26-L105), [item sheet](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio/blob/1.7.0/UnitSpriteStudio/ItemSpriteSheet.cs#L18-L42), [rules snippet](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio/blob/1.7.0/UnitSpriteStudio/UnitSpriteSheet.cs#L101-L113) and [clipboard handling](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio/blob/1.7.0/UnitSpriteStudio/MainWindow.xaml.cs#L529-L607). Compare Spriter’s [library](../src/SpriteLibrary.cpp), [editor](../src/SpriteViewer.cpp), [storage](../src/SpriteStorage.cpp) and [armour rules](../src/SpriteCollision.cpp).

### Which files matter most?

A read-only header scan of nine local ZIPs found the following **256×40 image entries**. This measures a common eight-facing layout. It does not establish that every file is a weapon, unique or loaded by an enabled rule. AppleDouble entries were excluded.

| Local archive | 8-bit indexed PNG | GIF | Other PNG |
| --- | ---: | ---: | ---: |
| 40k | 244 | 8 | 0 |
| Area 51 | 56 | 0 | 0 |
| Bureau 11 | 101 | 0 | 0 |
| Community Map Pack | 0 | 0 | 0 |
| ROSIGMA | 443 | 3 | 1 |
| UNEXCOM | 225 | 31 | 0 |
| X-Piratez | 339 | 32 | 0 |
| The X-Com Files 4.2 | 311 | 0 | 0 |
| TWoTS | 58 | 0 | 0 |
| **Total** | **1,777** | **74** | **1** |

## Implemented workflows

### P0 · Finish a replacement sprite

- [Open, New, Save As and Reload](guide.md#open-or-create-artwork) work with loose indexed PNG and static GIF sheets, custom grids and game-derived templates. The file codec is independent of the mod loader. The editor still launches with a game profile.
- Compare exact RGB values and indices, preserve duplicate colours and review nearest-colour matches. Keep the embedded palette for a round trip or apply a deliberate change. Extra alpha has an explicit PNG-only path.
- [Inspect an equipped item or resolved body part](guide.md#layers-and-selections). A source change updates dependent poses and can be undone. Count uses covers one loadout. Marked flat poses are independent.
- [Export replacement rules or save a session](guide.md#save-all-and-mod-exports). Sparse PNGs protect unedited neighbours. Work on private frames stays tied to the owning mod. FPS mappings and Classic armour overrides are separate.

### P1 · Make repeated edits fast

- Indexed cut, copy, paste, clear, fill, move, mirror and flip support box, connected, colour and lasso selections. System clipboard exchange uses PNG.
- Select an arm, leg, body, mount, turret or held item from the picture or the ordered layer list. Inspect raw offsets and dimensions. Change hands and preview death length. Blank routine templates use actual loaded resources.
- [Sequence tools](guide.md#sequence-tools) review alignment, cloning, mirrored facings, arm swaps and 16-index ramp adjustments. Apply records one undo group and refuses clipped alignments and conflicts between shared sources. GIF output is one indexed image.
- [HandObs](guide.md#handobs) supports a new eight-frame strip with an equipped preview and registration for an existing or new item. [Items](guide.md#items) edits item rules and equipment pictures, including independent copies of shared frames. [Four-tile units](guide.md#four-tile-units) have a dedicated browser, live assembly, independent source editing, a body template, mapped Idle application and separate body and preview exports.

## Validation

Local Apple silicon checks used UFO, TFTD and ten mod profiles. These included X-Piratez, The X-Com Files, The World of (Terrifying) Silence, Final Mod Pack, UNEXCOM, UNEXCOM Bureau 11, Warhammer 40,000, ROSIGMA, Area 51 and the Community Map Pack. The UNEXCOM 1.5 profile used an existing compatibility fix for a missing `STR_REMAN_SMALL_LAUNCHER` reference. Counts include inherited and repeated resources across profiles.

| Check | Result |
| --- | --- |
| 5,407 indexed PNGs and 141 static GIFs sampled from installed mods | All 5,548 decoded, re-encoded and matched on indices, palette RGB and extra alpha where present. |
| 5,588 unit and armour entries, eight facings and two rendering paths | 89,408 walk samples, one tick per facing. 12 unresolved samples on one ROSIGMA armour. Death previews and 3,338 weapon entries were also exercised. |
| Large units in the isometric path | All 5,696 sampled walk poses exposed the four hull cells. Individual quadrant edits, grouped Idle application and undo were exercised in UFO, TFTD and ROSIGMA. |
| 12,185 HandObs entries | All eight directions matched for 10,657 visible entries. 1,528 fixed items were hidden by their rules. This checks frame binding, not artistic quality. |
| 15,682 item entries across the 12 profiles | Validated 240,319 loaded field values. Two pre-existing ROSIGMA values exceed the supported range. |
| Equipment art and item rules | Fresh profiles loaded the exported overrides and private equipment art. The tests compared all 1,536 indexed pixels per edited 32×48 image and checked the changed item properties. |
| Independent rulers | All 12 profiles passed checks for a 4×3 mesh over 16×16 slots, cursor position when zooming, unchanged art and saved guide preferences. |
| Fresh UFO test profiles | A one-frame smoke replacement preserved adjacent art. A new rifle registration resolved all eight private cells with the expected pixel values. |

ROSIGMA’s heat script skips the direction offset during turn zero. The editor uses a turn-one preview so those weapons face the right way. The same profile requests frames beyond the 104 slots in `ELDARDR12S.PCK` for `STR_ELDAR_ARMOR3_P_SHIELD`. The editor reports the missing index and keeps the pose accessible. The source mod is unchanged.

Two ROSIGMA entries, `STR_CHAOSLORD_OVERPOWER` and `STR_DEMONLORD_OVERPOWER`, declare `tuThrow: 99999`. The item editor preserves the source and omits unchanged properties from its exports. Setting this field explicitly requires a value in the signed 16-bit range.

The [build guide](build.md#opt-in-authoring-smoke-test) describes the repeatable tests. The optional `SPRITER_AUDIT=1` scan uses local data and runs separately from CI.

## P2 · Future specialist workflows

9. **Alternate frames for Y-Scripts.** Map a named block of eight facings to another block, optionally copy the original pixels and compare base versus alternate. Save the mapping with the working session. See the reference [alternate-frame model](https://github.com/bohemond-of-antioch/OpenXcom-UnitSpriteStudio/blob/1.7.0/UnitSpriteStudio/AlternateFrame.cs#L33-L48).
10. **Optional interchange.** Consider loose PCK/TAB import with explicit cell and offset settings and folders of numbered PNGs. RGB conversion already has an opt-in path. Consider animated GIF or APNG for sharing reviews independently of sheet export. Prioritise native PCK/TAB writing only if a real workflow requires it and round-trip tests pass.
11. **Specialist tools.** Evaluate splitting a flattened vehicle into inferred parts, Windows HandObMaker integration and optional lighting presets. The existing four-tile tool keeps authored parts separate. Keep standard indexed PNG exchange available on every platform. Avoid dependencies on private serialized clipboard or shader preset formats.

## Keep the interface small

Keep the existing tabs, stage selector, onion skin, hold-Tab comparison, edited-frame navigation, backups and hitbox tools. Put file operations in one File menu and show part and selection controls only when relevant. Retain the current Ctrl/Cmd+S export behaviour for profile browsing. Give loose documents a visible save target. Run comparisons, remaps and part capture on demand so the ordinary playback loop stays inexpensive.
