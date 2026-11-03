Tiberian Sun Hand of Nod (NAHAND; NTHAND, NTHAND_A, NTHAND_B, NTHANDMK) rebuilt for Red Alert Remastered (HD).

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials.

WHAT IT IS (read from TS's frames)
  A giant gauntleted left hand gripping the ground, the Nod barracks:
  - the cuff: the west half of the foundation is the gauntlet's cuff spread on the ground, a low cone round the
    wrist (its edge on the foundation's west and north edges, a point at the north-west corner, a diagonal edge from
    the south-west corner in to the thumb); a wide house-green band round its edge, black inside with two green rings
    round the wrist, a thin black line inside the band along the south edge, the rings running together at the top;
  - the hand: palm down and raised on its fingertips; four long fingers fan out east and arch down so their steel
    claws dig in along the east side; the thumb bends down to the south edge; black, with house-green bones along the
    back of the hand, a green line along the top of every finger and the thumb, and green rings at the last joints;
  - the opening under the palm between the thumb and the index finger (dark), where infantry come out;
  - the spire: a black needle on a collar behind the wrist, two lamps on it.
  TS's tan patches (on the cuff's south-west and on the knuckles) are desert sand: left out, as asked.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north (the camera of
             the GDI buildings, walls and tower). TS's way round: the fingers east, the opening under the palm facing
             south (the camera), so the plot stays 3x2, as TS's foundation.
             CANVAS 448x384: the 3x2 plot (384x256) at x 32-416, y 64-320, so its centre is the canvas centre (224,
             192) and the game's centre-on-plot anchoring puts it right. Grown from the 384x384 start by 32 px left
             and right for the shadow off the fingers (the spire fits in the 64 px above the plot). The cuff's and
             the claws' feet sit on the plot's edges; everything (shadow too) stays inside the canvas.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per
             unit = TS's frame x3.77; TS px (0, 0) at canvas (0, 0)). CANVAS 544x464. Optional (the mod uses the
             RA grid): the building, its overlays and the build-up.
COLOUR     Green = house colour, exactly the yard's green (same colour and grain on every building). Every frame has
           a -trim.png (white = house colour, antialiased). The lamps and the sparkle are lights, not house colour:
           their trims are empty.

WHERE INFANTRY COME OUT
  The doorway is the opening under the palm between the thumb and the index finger, facing south. On the ra-grid
  canvas its mouth is on the ground at about (319, 285): in the plot's south-east cell (the east column, the south
  row), 31 px east of that cell's west edge and 30 px north of the plot's south edge. Infantry walk out south from
  there, past the plot's south edge below the east column. (TS / OpenRA's NAHAND: the spawn point ~0.8 cell east and
  ~0.27 cell south of the building's centre, exit cells south of the east column and its south-east corner.) In the
  3D model it is the marker "doorway".

FOLDERS (each view has the same)
  building/hand-of-nod-00.png    healthy
  building/hand-of-nod-01.png    damaged, as TS's NTHAND 1: the spire snapped above its collar, its top bent over
                                 towards the east-north-east; the back of the hand blasted open in three places
                                 (craters through the bones, the broken metal inside), soot and cracks round them;
                                 the thumb blown off past its first joint and the index finger's claw snapped off,
                                 their pieces and black steel rubble in front; a bite out of the cuff's band on the
                                 south edge. Greys and browns only (and a few green pieces of the green parts).
                                 No destroyed frame: RA has healthy and damaged only.
  A-sparkle/hand-of-nod-sparkle-00..19.png
                                 NTHAND_A, the twinkle on the wrist: a small four-pointed blue-white star, bright on
                                 00, 04, 05, 09 and dim between, wandering a pixel or two, as TS's (10-frame loop).
                                 00-09 healthy, 10-19 the same on the damaged building (TS has one set).
  B-lamps/hand-of-nod-lamps-00..23.png
                                 NTHAND_B, the spire's lamps: 12-frame cycle off, white, blue; off, white, yellow;
                                 off, white, green; off, white, red, as TS's. 00-11 healthy (two lamps: the spire's
                                 tip and two-thirds of the way down), 12-23 damaged (one lamp on the snapped top).
                                 TS's green there is 0,202,0, not one of its house-colour shades, so it stays green.
  build-up/hand-of-nod-build-00..19.png
                                 20 frames in NTHANDMK's order (TS draws 15): the hand comes up out of the ground
                                 fingers first, standing straight up in plain black, its fingertips in a row along
                                 the foundation's middle (00-07); it tips over east, the green coming on (08-11); it
                                 lies down and its fingers curl into claws, and the cuff rises round its wrist
                                 (12-14); the spire grows out of the ground (09-18). 19 is the finished building
                                 (exactly hand-of-nod-00).
  Each overlay holds only the pixels it changes against its state's building frame, on the same canvas, in place
  (see-through pixels solved, so building + overlay = the straight render). DRAW ORDER: the building, A, B (they
  don't overlap). The idle animation is A and B playing together (60 frames until they line up again).

previews/  the building on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTHANDMK; the idle loop (healthy and damaged) against TS's own animations. The GIFs are
           built from this package's frames and overlays, drawn the way the game draws them.
src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer (walls2.py gives the
           light and materials), brender.py the views. hand.py is the model, handmat.py the materials, handdamage.py
           the damage, handbuild.py the build-up, handanim.py the lamps and the sparkle, handrender.py the views.
           python3 handfinal.py states|build ra|iso [ss]   makes the frames (ss 4 = supersampling used here)
           python3 handexport.py                            makes the 3D model
3D         ts-nod-hand-of-nod-hd-3d/ (zipped on its own): hand-of-nod.glb, see its README.

JUDGEMENT CALLS
  - TS's tan patches are desert sand (your note): left out of both states; the band and the black under them
    continue as round them.
  - The cuff's pattern is fitted to TS's frame through the model: the band's inner edge is a circle round the middle
    of the hand, the two rings are circles round the wrist; where TS's 8-bit pattern wobbles a pixel the HD keeps the
    smooth curve.
  - TS draws no lamp bulbs on the spire (the lamps are only light): the HD spire is plain black between flashes too.
  - NTHAND_A sits on the wrist where TS draws it; the star is redrawn as a small sharp four-pointed star of TS's
    blue-whites, no glow added.
