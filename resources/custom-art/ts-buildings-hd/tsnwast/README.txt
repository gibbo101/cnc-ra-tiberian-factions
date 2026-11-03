Tiberian Sun Nod Tiberium Waste Facility (NAWAST; art NTWAST, NTWASTMK, NTWASTBB, NTWAST_A, NTWAST_B) rebuilt for
Red Alert Remastered (HD).

VERSION 2.1 (13 Oct), by your notes: the dock added, TS's ribbed hood on the east side, its mouth square onto the
striped ramp so the Weed Eater lines up and backs straight in (v1 had only a pit and a curb there); the dock point on
the ramp straight in front of the mouth. On the RA grid the building is turned a quarter so the dock and its stripes
face south (the 3x3 plot unchanged; the canvas back to 384x512). v2's pale bar leaning on the hood is gone.

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials as the Construction Yard. Fitted in TS's own camera at
TS's size, each part to the TS frame that shows it best: the pad to NTWASTMK 0-6 (overlap 0.95); the three wings as
one shape, the north one alone to NTWASTMK 5 where it has just settled (0.80), the west to NTWASTMK 8 (0.84), the
south to NTWAST 0 (0.75), their green rims scored against TS's; the hub, the dock hood and the tower to NTWAST 0 (the
whole silhouette 0.88, TS's sand left out; the tower 0.71; all the house green 0.38); the bib traced from NTWASTBB 0
(0.95). TS's own light and dark detail is carried onto the surfaces TS's camera sees.

WHAT IT IS (read from TS's frames)
  - a low concrete pad off the foundation's middle, orange and black hazard paint along its east edge (TS's tan on it
    is sand: left out);
  - three long wings lying out from the hub to the west, north and south (TS's four-pointed star, the east point being
    the dock side): wide at the hub, narrowing to a blunt rounded tip; each a shallow tray whose edges curl up into a
    rim, house green along the side away from TS's camera and round the tip, as TS draws them; dark olive grey;
  - the hub: a low round basin round the tower's foot full of the waste (dark, with pale green-white bubbles NTWAST_A
    swells and bursts);
  - the dock (the star's east point): a ribbed hood off the hub's east side, a broad half-tube rounded off at its
    back, three heavy ribs, as dark as the wings; its black mouth square onto the striped ramp, where the Weed Eater
    backs straight in to unload;
  - the tower: a pale pole west of the middle with a near-black block on it (three house-green bands, green corner
    edges), a grey tapered head and a thin antenna;
  - the bib (NTWASTBB, its own layer, drawn under the building): a C-shaped concrete apron round the east side, a
    house-green and black striped ramp in front of the pad's east edge (TS's stripes, across 39 degrees), two round
    posts with a house-green ring round a blue-white lamp (NTWAST_B blinks them).

DOCK POINT (the Weed Eater unloads here, as a harvester at a refinery)
  On the striped ramp straight in front of the dock hood's mouth (south of it on the RA grid, east of it at TS's
  angle): on the RA grid (turned) (-8, +104) units from the plot's centre (x east, y south; 1 cell = 128), = (-16,
  +208) leptons; in TS's own frame (+104, +8). RA grid (184.0, 400.0) on the 384 x 512 canvas; TS angle (355.4, 445.5)
  on the 576 x 544 canvas (pixel-edge coordinates, on the ramp). TS has no unloading overlay for it; the .glb marks it
  (dock) with the two post lamps.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. Turned a quarter
             from TS's way round (TS's east to the south) so the dock and its striped ramp face south: the Weed Eater
             backs straight up into it. The 3x3 plot (384 x 384 px) centred, the foundation's south edge on the
             plot's: the plot at x 0-384, y 64-448. CANVAS 384x512: the 384x512 start. Everything, shadow included,
             stays inside it: x 12-381, y 182-455.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per
             unit = TS's frame x3.77, TS px (0, 0) at canvas (16, 0)): CANVAS 576x544. These tile on TS's diamond
             grid, not on RA's square one. Optional.

COLOUR     Green = house colour, exactly the yard's green: the wings' rims, the tower's bands and edges, the ramp's
           stripes and the posts' rings. Every frame has a -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  bib/waste-bib-00, -01  NTWASTBB: the apron, its ramp and posts, healthy and damaged (the north-east post blown into
      a scorched crater with rubble, the south-west end broken, cracks). Drawn under the building, as TS draws a bib.
  building/waste-00, -01  NTWAST, healthy and damaged (RA has no destroyed state), cut against the bib: its own pixels
      solid, its shadow on the apron as black alpha, so bib + building = the whole facility. Damaged, as TS breaks it:
      the north wing's outer half burnt and holed (its rim broken there), the south wing's tip broken off jaggedly
      (the piece on the ground), the tower's head gone and its block's top torn (the antenna left standing), soot,
      cracks, rubble. Greys and browns only (TS's dark red burns as soot and rust; the house colour only darkened).
  A-waste/waste-A-00..39  NTWAST_A, while it has power: the waste in the hub bubbling, bubbles swelling and bursting
      at their own phases through a 20-frame loop (00-19 healthy, 20-39 damaged: dimmer). Each frame holds only the
      pixels it changes on bib + building.
  B-lamps/waste-B-00..15  NTWAST_B, played with it: the two post lamps blinking in turn, blue-white, at TS's
      brightness frame by frame (the north-east one, then the south one; 8 frames per state; damaged: the south one
      flickers, the north-east one gone with its post). Each frame holds only the pixels it changes.
  build-up/waste-build-00..19  20 frames in NTWASTMK's order (TS has 19, one each): the pad grows round the hub
      (00-02); the north wing stands up out of the hub, pale underside to the camera, and swings down (03-05), then
      the west (05-08), then the south (07-10); the dock hood rises (10-12); the bib spreads round the east side, its
      stripes and posts coming on, while the tower rises out of the hub (13-18). 19 is the finished facility (bib-00
      under building-00).
  DRAW ORDER: the bib, the building, then A-waste and B-lamps (both looping while powered).

previews/  the facility on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTWASTMK; both overlays playing over both states against NTWAST_A + _B.

src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the
           views. nwast.py the model, nwastmat.py the materials, lamps and bubbles, nwastdamage.py the damage,
           nwastbuild.py the build-up, nwastanim.py the overlays' timing, nwastrender.py the views, tsproj.py TS's
           detail.
           python3 nwastfinal.py states|waste|lamps|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nwastexport.py                                      the 3D model
3D         ts-nod-waste-facility-hd-3d/ (zipped on its own): waste.glb, see its README.

JUDGEMENT CALLS (each easy to change)
  - The wings' 3D shape: TS's frames give their outlines, their shading and where their green lies. A shallow tray
    with curled-up edges is the shape that fits all three at once (the green rims TS draws on the far edges are the
    curled edges seen from the camera); TS's 48-pixel cell can't settle the exact curl, so their tops are cleaner than
    TS's.
  - The rims are house green only where TS shows green (the side away from TS's camera and the tip), so on the RA grid
    the west wing's green runs along its north side and the south wing's along its west side.
  - The dock hood: TS's pixels there are too muddy to fit it by silhouette, so it is placed by eye against NTWAST 0,
    NTWASTMK 11 (where its front hoop first stands) and your wiki shot; it could sit a little bigger or further over
    the ramp's north-west corner.
  - The damage keeps TS's layout (north wing burnt, south wing's tip off, tower's head gone, the bib's north-east post
    blown away) in greys and browns; TS's dark red burns become soot and rust.
  - TS's tan round the pad and at the apron's edges is sand by your note: left out.
