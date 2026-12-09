Tiberian Sun Nod Helipad (NAHPAD; NTHPAD, NTHPADBB, NTHPADMK, NTHPAD_A) rebuilt for Red Alert Remastered (HD).

VERSION 2 (11 Oct): reworked to the GDI quality bar with your notes: the rock bank is now a concrete ramp up the pad's
east side ("looks like a pile of rubble where a ramp should be"); the two fuel tanks moved just off the pad's
south-west rim so the pad is a full circle ("can we move them so the helipad is 100% round"); the damage made heavier
("needs more visible damage"); plated, riveted, weathered surfaces; a parapet, an air-conditioning unit and a hatch on
the control building's roof, a steel lip round the pad, a fuel pipe along the rack. Both views. v1 is in out/v1/.

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials. Fitted in TS's camera at TS's size: the pad to NTHPADMK
5 (the bare pad, silhouette overlap 0.92), the bib to NTHPADBB 0 (0.86), the whole to NTHPADBB 0 + NTHPAD 0
(0.85; the control building alone 0.75: TS draws it as a clutter of small parts, the model keeps its masses).

WHAT IT IS (read from TS's frames; NTHPADMK shows how it goes together)
  - the pad: a round landing platform of concrete, 156 units across and its deck 20 up, over the middle of the
    foundation; the deck dark with faint joints (rings and radial lines), a light grey cross on it along the axes
    (north-south and east-west), twenty lamps set in the cross's arms (five on each), a house-green ring round its
    edge; the platform's side light grey concrete;
  - the ramp: a concrete ramp up the pad's east and south-east side, from its rim down to the ground, curbs along its
    ends, anti-slip ribs, tyre marks (TS's pale mound under the pad's front right, raised white in TS's build-up);
  - the tanks: two house-green fuel tanks just off the pad's south-west rim (the pad a full circle), on grey footings,
    welded seams, a filler cap;
  - the fuel line: a low lattice rack (two rails, zig-zag bracing, rust-brown posts) down the west side from the
    control building's corner, a fuel pipe along its top;
  - the control building: behind the pad on the north, white, two storeys, the upper one overhanging west and south,
    a railed balcony at its west end, a dark window band, a grey band between the floors; a pale radar dish on its
    roof facing south-west, a tall antenna, a thin mast down its east face;
  - the annex: a dark machinery housing at the pad's north-east, its barrel roof seamed, louvres along its sides, a
    house-green stripe.
  TS's tan speckle round the ramp is desert sand: left out, as asked.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. TS's way round
             (its 2x2 foundation, as TS's): the control building at the back, the ramp at the front right, the tanks at
             the front left, the fuel line down the left side.
             PLOT 2x2 (256x256). CANVAS 288x384: the plot at x 16-272, y 64-320, so its centre is the canvas
             centre (144, 192). From the 256x384 start, grown 16 px left and right (1 step of 16): the
             ramp's shadow reaches -11 px past the plot on the east (the damaged state's scattered rubble
             13 px). Up and down the start's 64 px hold. Everything drawn: x 24-284, y 110-317.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per unit
             = TS's frame x3.77; TS px (0, 0) at canvas (0, 0)). CANVAS 368x368 (TS's 96x96 frame is 362x362 at this
             scale). Optional.
LANDING POINT (as on the GDI Helipad: aircraft land in the middle of the pad)
             The pad's centre, which is the plot's centre: 0 leptons from the 2x2 foundation's centre, the deck 40
             leptons (20 units) above the ground. RA grid: the ground point (144.0, 252.2), the deck (144.0, 235.2).
             TS angle: (181.0, 271.5) and (181.0, 254.2). In the .glb: the marker "landing".
COLOUR     Green = house colour, exactly the yard's green: the ring round the deck, the two tanks, the annex's stripe, a
           panel on the building's front. Every frame has a -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  bib/helipad-bib-00, -01      NTHPADBB: the pad, the ramp, the tanks and the fuel line's rack, healthy and damaged.
                                  Drawn under everything (under units: aircraft land on it). No destroyed frame.
  building/helipad-00, -01     NTHPAD: the control building and its annex, healthy and damaged, cut against the bib (its
                                  shadow on the pad and the bib's sky it hides included), so bib + building = the
                                  whole helipad.
                                  Damaged, as TS breaks it (NTHPADBB 1, NTHPAD 1), heavier: two blast craters torn
                                  into the deck (one on the south arm over its dead lamps, one on the north-west
                                  quarter) with bent-up plate edges, scorch rays, cracks and debris; a chunk blown out
                                  of the pad's south rim; the green ring burnt through in three places; a shell hole in
                                  the ramp; the back tank holed and its top torn open; the fuel line's rack broken, a
                                  piece lying on the ground; the radar dish knocked askew, the antenna snapped; the
                                  control building's corner blown off, its walls and roof scorched, windows broken; a
                                  hole in the annex's roof; rubble. Greys and browns only.
  A-lights/helipad-lights-00..91
                                  NTHPAD_A (plays while the building has power: its idle), TS's sequence frame for
                                  frame: five steps, one for each ring of four lamps on the cross's arms, from the
                                  outermost in to the innermost: frame 8k flashes step k's four lamps (a white pool
                                  over the deck round each), 8k+1 they glow, 8k+2 to 8k+4 they fade, 8k+5 to 8k+7
                                  they're dark; 40-45 all dark; then again from the rim: a light running in to where
                                  the aircraft lands. 00-45 healthy, 46-91 damaged (the south arm's lamps at steps 1
                                  and 2 dead, as TS's). TS loops each state's 46 at its rate 350. Each frame holds the
                                  pixels it changes against bib + building; the dark frames are empty, as TS's.
  build-up/helipad-build-00..19
                                  20 frames, one per NTHPADMK frame, in its order: the pad dissolves in as square tiles
                                  (00-01), whole and white, thin, then rising to its height (02-04), the deck laid dark
                                  (05-06); the ramp goes up white against its side (07-08) and gets its finish (09); the
                                  annex, the control building's floors and balcony, the tanks growing by the rim
                                  (09-12); the fuel line's rack runs from the building's corner south and turns to the
                                  tanks, the antenna goes up, the cross is painted out from the middle and the lamps set
                                  in it (12-14); the ring is painted round from the north-east both ways, meeting at the
                                  south-west, and the radar dish goes up (15-18). 19 is the finished helipad (exactly
                                  bib-00 under building-00).
  DRAW ORDER: bib, (units), building, A-lights.

previews/  the helipad on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant, Component
           Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip and a GIF
           against NTHPADMK; the lamps playing (healthy and damaged) against TS's NTHPAD_A; layers.png (bib, building,
           the landing point).
src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the views.
           nhpad.py the model (the pad, the ramp, the tanks, the fuel line's rack, the control building, the
           annex, their build-up and the damaged geometry), nhpadmat.py the materials, nhpadanim.py the lamps,
           nhpaddamage.py the damage, nhpadbuild.py the build-up, nhpadrender.py the views and canvases.
           python3 nhpadfinal.py states|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nhpadexport.py                          the 3D model
3D         ts-nod-helipad-hd-3d/ (zipped on its own): helipad.glb, see its README.

JUDGEMENT CALLS
  - Not turned: a 2x2 pad with no door; TS's way round keeps the control building at the back, out of the way of the
    pad, and fits the plot as it is.
  - TS's sprite can't show depth: the control building's two storeys, overhang and balcony, the annex's barrel roof,
    the dish and the fuel line's rack are read from TS's frames at 96 px; the building's boxes are fitted to NTHPAD 0.
  - TS's pad looks a little taller than round in TS's frames (its ring is 1.72:1 on screen; a circle in TS's camera is
    2:1): kept round, as a landing pad.
  - The pale mound under TS's pad (raised white in TS's build-up as a part of its own) as a concrete ramp (your note);
    its tan speckle is desert sand (your note): left out.
  - The two tanks just off the pad's rim so the pad is a full circle (your note; TS draws them over its edge); the
    lattice along the west side as the fuel line's rack.
  - TS's lamps are a few pixels each: placed on the cross's arms where TS's fall (19, 29.5, 40, 50.5 and 61 units from
    the middle), a little bigger, with a soft glow.
