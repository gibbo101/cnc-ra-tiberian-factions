# Sprite memory

**Status:** Design, partly shipped: a DDS UI atlas, and the splash preload always on. Sprites ship as their ZIPs
(Sprites as DDS). Compressed sprites (below) are built, proven in game on the Linux desktop and a Steam Deck.
**Open:** compressed sprites on Windows.

The launcher holds every texture it draws in video memory. Tiberian Factions and its asset packs carry far more art
than the base game, so how that art is stored, and when it loads, decides whether the mod fits on a 4 GB card.

## Measured

ClientG's video memory on one desktop (RTX 5070), Tiberium Garden, TS GDI, the same scripted start each time, for
TF with TS-HD-Assets: base game, TGA sprites and whole-canvas DDS sprites with the preload on, and DDS sprites with
it off (534 MB at the menu, 700 MB in play). The table is in the field manual's
[Sprite memory and DDS](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/sprite-memory-and-dds.md#everything-loads-at-start-up).

With the preload off, a match where the AI builds a full TS GDI base, all of it on screen, peaks at 972 MB. The UI
atlas as DDS takes a further 116 MB off every screen: Docklands, TS GDI, 534 to 418 MB at the menu and 972 to 856 MB
in play.

The shipped builds on the same desktop, a played Tiberium Garden skirmish, TS GDI against one Medium AI:

| Build | Main menu | In play |
|---|---|---|
| DDS sprites and DDS UI atlas | 4,402 MB | 4,476 MB |
| ZIP sprites and DDS UI atlas | 4,658 MB | 4,712 MB |

## The splash preload

See the field manual's [Sprite memory and DDS](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/sprite-memory-and-dds.md#everything-loads-at-start-up)
for the preload, the `NOSPLASHPRELOAD` test and why art drops to the frog without it. TF's shared art
(`share_tileset_zips.py`) and opener tiles (`td-base-art.md`) need it, so `Keep_Splash_Preload` (`tf_launcher.cpp`)
patches the test and the preload always runs.

## Compressed sprites

The launcher unzips every frame of every ZIP at start-up and uploads it as uncompressed RGBA (the field manual's
[Sprite memory and DDS](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/sprite-memory-and-dds.md#what-a-zip-frame-costs)).
TF ships its art, its required asset packs' art and, with `TF_THEATRES` on, the map add-ons' object art
(`scripts/addon_object_art.sh`: the RA2 Theatres tech buildings and garrison flashes, which the add-on holds and the
mod's lists name) a second time as
BC7 in `Data/TFBC7.PAK`, and the DLL (`tf_compressed_art.cpp`) hands those frames to the graphics card compressed. The ZIPs ship unchanged, so map
editors and other mods read them as before. Base-game art is never touched. The pack costs 383 MB on disk (TS-HD-Assets'
art 266 MB, TF's own 117 MB), about 150 MB of download once Steam compresses it.

Measured on the same scripted setups, TF with TS-HD-Assets:

| | Today's loading | Compressed sprites |
|---|---|---|
| Desktop, video memory at the menu (1080p) | 5.47 GB | 3.44 GB |
| Desktop, click to front end | 28.5 s | 23.7 s |
| Steam Deck, graphics memory in a match | 4.8 GB | 3.4 GB |
| Steam Deck, click to front end | 40 s | 34 s |

Frame times in play are the same with either (a played Deck match, 90 fps). Every frame was compared with its
source: a median error of 1.2 in 255, and the encoder penalises a grey pixel leaning towards team green, so no
measured frame drew team-colour speckle.

**The pack** (`scripts/bc7_pack.py`, run by `deploy.sh` and the packager): a 16-byte header (`TFB7`, version 1,
index bytes, data offset), a text index with one line per frame, `KEY W H OFFSET SIZE CRC TGA_SIZE [X0 Y0 X1 Y1]`,
then the blocks. The key is the frame's path under `SRGB`, upper case. Each frame is the RGBA the launcher would
upload (top-down, BGRA to RGBA), padded with transparent pixels to a multiple of 4 on the side its canvas has room
for, since Direct3D 11 needs BC7 sizes in whole blocks; the padded frame's crop is the last four fields. A frame
with no room stays out and loads as before. Identical frames are stored once. The encoder
(`scripts/bc7_encode.cpp`, BC7 modes 1, 3, 5, 6 and 7) is built from source on first use, and encoded frames are
cached in `build/bc7_cache`, so a rebuild encodes only new art.

**In the launcher** (ClientG.exe 1.153.745903):

- **At the mount.** The mount loop (`0xB40CF0`) fills a minizip `unz_file_info` at `ebp-0x9D0` before unzipping
  each member at `0xB4130B` (`.tga`) and `0xB413CA` (`.meta`). For a `.tga` the pack holds with the same CRC
  (`ebp-0x9BC`) and size, the hook writes an 18-byte TGA header with the padded size instead of unzipping, and
  sets the entry's size (`esi+0x20`) to 18; the header carries `TFB7` in its unused origin fields. Its `.meta`,
  read next into one shared buffer (`0x2001C90`), has its crop rewritten in place to the padded one. A frame whose
  CRC differs, such as an asset pack newer than the pack, or whose `.meta` comes first, unzips as before.
- **At the load.** The TGA dispatcher's calls of the uncompressed loader (`0xFC6FC4`, `0xFC70CD`) are hooked: a
  header marked `TFB7` loads header-only with blank pixels, and the texture made from those pixels takes the
  pack's blocks.
- **On the device.** The hook on `D3D11CreateDevice` (ClientG's import slot `0x1BEB02C`) first makes a 4 x 4 BC7
  texture and view. Only if both succeed are `CreateTexture2D` and `CreateShaderResourceView` hooked and any frame
  skipped; the device exists before the first mount. A texture made from the pack is BC7; the launcher names
  RGBA8 for every sprite's view, so a BC7 texture's view takes BC7. If the device refuses one frame, that frame is
  decoded from the pack (`tf_bc7.cpp`) and made as RGBA. The pack's index is checked against its file size when
  the DLL loads, so a damaged pack's frames load as before.
- **No switch.** It changes nothing the player sees, so it is always on (`player-settings.md`).

## Sprites as DDS

TF ships sprites as their ZIPs: loose whole-canvas DDS frames saved about 250 MB in play, but DXT's colour rounding
speckled the Allied Construction Yard's concrete pad. The rules and the measurement are in the field manual's
[Sprite memory and DDS](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/art/sprite-memory-and-dds.md#dds-frames-and-their-rules).
Staging (`stage_asset_packs.py`) and the asset-pack builds (`workshop_packs.py`) delete any DDS frame folder an
earlier build left (`sprite_dds.drop_frames`).

## The UI atlas

`MT_COMMANDBAR_COMMON` holds the sidebar, the crests, the cameos and every front-end region. Staging writes it as a
padded DXT5 DDS (`sprite_dds.convert_atlas`), and the radar crest records the DLL writes (`radar-crest-ram-spike.md`)
take the atlas's size from the shipped DDS. See the field manual's
[The UI atlas](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/front-end/the-ui-atlas.md#shipping-a-repainted-atlas)
for the sizes and why the UVs follow the loaded texture. `deploy.sh` and the packager check the locked atlas in `resources/`, the TGA the DDS is
made from.
