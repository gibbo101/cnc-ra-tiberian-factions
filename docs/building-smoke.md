# Chimney smoke

**Status:** Reference; built for 6.6.0. The smoke over power plants and refineries: when it shows, its colours, its art.

Smoke is drawn with the building, as a layer over it (`TF_Smoke`, `tf_smoke.cpp`, asked from
`BuildingClass::TF_Draw_Layers`). It isn't an object: it takes no part in the game, and saves don't hold it.

| Building | Smoke |
| --- | --- |
| RA's Power Plant and Advanced Power Plant | a small white plume from each stack |
| TD's Power Plant and Advanced Power Plant | steam from the cooling towers |
| TS GDI's Power Plant | one big white plume |
| RA's Refinery | two big plumes in the colour of what came in lately |
| TD's and TS's Refinery | one small plume in the same colour; TS's tall chimney has its flame instead |

TS Nod's power plants are capped and don't smoke.

- **Colour:** a refinery smokes green when its owner has lately brought in more Tiberium than Ore and gems, else white. It is
  the rule the silos' fill follows (`TF_Fill_Of`, `tiberium-ecosystem.md`), read from a mix of its own
  (`HouseClass::TFBurned`). That mix counts as at least three full loads of Ore (`SMOKE_CREDITS`), so with the store
  spent the smoke doesn't change colour with every load.
- **When:** once the building stands, until it is sold or destroyed. A refinery stops when its owner is short of power,
  and any building stops when it is switched off.
- **Damage:** below half strength RA's power plants keep one stack and TD's Advanced Power Plant one tower, as their
  art shows, and only those smoke on.

## The art

`scripts/smoke_art.py` draws the plumes: three shapes of 48 frames that loop without a seam, each up for two game
frames. The small and big ones come in white and green. `scripts/build_tfassets.sh` packs their stubs. Neighbouring
chimneys play them at different points of the loop.

A chimney's place is a row in `CHIMNEYS` (`tf_smoke.cpp`): the middle of its mouth, in HD pixels from the middle of
the art, healthy and damaged. The green has Tiberium's yellowish hue, since the launcher paints a purer green in
the player's colour.
