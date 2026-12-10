# Stealth see-through

**Status:** Reference; ships in 6.0.0.

A cloaked object (a building or unit under a Stealth Generator, a Stealth Tank, a submerged submarine) draws
see-through, at half alpha, for its owner and allies, and is hidden from every other house, as in Tiberian Sun.
Vanilla Red Alert shows the owner a grey shimmer instead. The Settings page's Units > STEALTH switch
(`[Units] SeeThrough`) turns it off; it follows the host in LAN (`player-settings.md`).

## How it draws

The launcher has no half-alpha draw for object art: its cloak modes are the shimmer and nothing. So the DLL asks
for a see-through copy of the art by name, and ClientG makes it from the texture it has already loaded. Every
faction's art works this way, RA's, TD's and TS's, buildings, vehicles, infantry and aircraft alike, with no art
shipped.

- **The export** (`TF_See_Through_Entry`, `dllinterface.cpp`): each draw entry of a cloaked object goes out
  uncloaked, `SHAPE_FADING | SHAPE_GHOST`, visible only to houses allied both ways with its owner, under its asset
  name with `~` in front (`TF_SEE_THROUGH_MARK`). RA's second cloak draw (`SHAPE_PREDATOR` without `SHAPE_FADING`)
  is dropped. A name with no room for the mark stays solid. A Sensor Array's ghost of the object, which an enemy
  sees, is a copy of these entries, so it draws see-through too, without the dropped draw.
- **ClientG** (`tf_see_through.cpp`, ClientG 1.153.745903 only):
  - The tile lookup (`Get_Tile`, 14 call sites) resolves `~NAME` to `NAME`'s tile and hands back our copy of it.
  - The tile texture function is detoured at its entry, since the draw list calls it through a vtable. For a copied
    tile it returns our copy of the texture object, whose shader view is the original drawn once at alpha 136/255
    (TS's 50% translucency, just above the launcher's alpha cutoff).
  - A texture not loaded yet is tried again after 250 ms; until then the copy draws solid.
- **Bibs and TS aprons** are map art, not object art: a cloaked building's show solid, to its own side only
  (`TF_Ground_Art_Shows`). The map export is shared by every player, so it draws them only where one human plays
  (skirmish, campaign). With two or more humans they go out with the building in the object export instead
  (`Add_Cloaked_Ground_Art`): one entry per cell, sorted under everything on the ground, visible to the owner and
  its allies. With STEALTH off, bibs show to their owner and cloaked aprons to nobody, as before.

## Traps

- **The launcher reuses addresses.** A tile or texture freed at a match's end can come back at the same address
  as different art. Each tile copy takes its tile's art words (texture set, anim, frame) on every lookup; its
  other words stay as first copied, since the launcher keeps its own state there. Each texture copy holds a
  reference to the view it was made from and is rebuilt when the texture holds another.
- **A copy is the size of its source block.** ClientG's allocator keeps a magic word and the size just before each
  block; a shorter copy lets the launcher write past it into the next block's header, which crashes the next free.
- **Copies are released when not drawn for 30 seconds.** A replaced copy is kept one sweep (5 seconds) first,
  since a frame already drawing may hold it.
- **Each copy is RGBA8 at its source's full size**, so a BC7 source costs four times its own memory. Only cloaked
  art is copied.
- **No shader compiler** (`d3dcompiler_47.dll` missing): no copy can be made, so cloaked art draws solid.
- **Another launcher build:** the hooks stay off, a `~` name finds no tile, and the object draws as the launcher's
  missing-art tile. The install line in the dev log says which.
