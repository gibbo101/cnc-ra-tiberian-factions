Tiberian Sun Nod Missile Silo (NAMISL; art NTMISL, NTMISLMK, NTMISL_A, NTMISL_B) rebuilt for Red Alert Remastered (HD).

VERSION 3 (13 Oct), by your notes: the top is three flaps meeting in a Y at its middle, and all three swing up for the
launch (v2 had a leaf and a sliding cover over a slot); a third crook at the south corner (v2 had only two); the pit
lit warm from inside whenever the flaps are open.

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials as the Construction Yard. Fitted in TS's own camera at
TS's size, each part to the TS frame that shows it best: the bunker and its trims to NTMISL 0 (silhouette overlap 0.85
with TS's sand left out; the house green 0.82); the arms traced along TS's own arm pixels (their centre lines within
0.6 px of TS's on average); the pyramid to NTMISLMK 2; the lamps where NTMISL_B lights them. TS's own light and dark
detail is carried onto the surfaces TS's camera sees.

WHAT IT IS (read from TS's frames)
  - the bunker: low and triangular with sloped sides, its top 32 units up: its long back edge running south-west to
    north-east, its east side north-south, its point to the south; grey plates on its top as three triangular flaps
    meeting in a Y at its middle, each hinged on its outer edge inside the rim (TS's tan on them is sand: left out);
  - the top's edges in grey steel (pale where the light catches them, a little rust), dull rusty copper blocks at its
    corners; house-green strips along its two front slopes;
  - three thin dark arms: the west one straight up from its corner with a small hook to the east and a pale lilac knob
    on its tip, the north-east one rising and curving over to the west, the south one up between its two lamps with a
    small hook and a knob;
  - six blue-white lamps: two at the west corner, two at the north-east corner, two on the south point;
  - the pit under the flaps: NTMISL_A swings all three flaps up to just past upright (their hazard-striped undersides
    inward, their outsides staying grey), the pit lit warm from inside, and the missile (white, pale nose) rises out
    of its middle; hazard stripes round the pit's walls.

LAUNCH POINT (the upright missile's nose, risen in the middle of the pit)
  RA grid (211.4, 176.2) on the 384 x 384 canvas; TS angle (208.1, 200.1) on the 394 x 362 canvas (pixel-edge
  coordinates). The lamps are markers in the .glb.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. TS's way round.
             The 2x2 plot (256 x 256 px) centred, the foundation's south edge on the plot's: the plot at x 64-320, y
             64-320. CANVAS 384x384: the 384x384 start. Everything, shadow and the risen missile included, stays
             inside it: x 66-332, y 149-327.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per
             unit = TS's frame x3.77, TS px (0, 0) at canvas (16, 0)): CANVAS 394x362. These tile on TS's diamond
             grid, not on RA's square one. Optional.

COLOUR     Green = house colour, exactly the yard's green: the strips along the two front slopes. Every frame has a
           -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/silo-00, -01  healthy and damaged (TS's NTMISL 0 and 1; RA has no destroyed state), the flaps shut and the
      lamps dark. Damaged, as TS breaks it: the back of the top blown in (a ragged black hole from near the west
      corner across the back, the flaps there gone, the frame's ribs standing in it, broken plate edges along the
      back), the north-east arm snapped at its foot, the west arm broken halfway, the front plates left pale with soot
      and cracks round the hole, rubble on the top and round the foot. Greys and browns only (the house colour only
      darkened).
  B-lamps/silo-B-00..19  NTMISL_B, played while it has power: the lamps flash in two groups (the west, north-east and
      first south lamps, then the other three), each lit then fading over four frames, as TS's; 10 frames per state
      (00-09 healthy, 10-19 damaged: only the two south lamps still work). Each frame holds only the pixels it
      changes.
  A-launch/silo-A-00..21  NTMISL_A, the launch, pose for pose with TS's frames: all three flaps swing up together (23,
      56, 92, 101% of their 92 degrees), the pit lighting up warm inside as they open, and the missile rises out of
      the middle; 05 is the launch flash (the missile lifted a little, everything inside lit brighter); then back the
      same way, the light fading as the flaps close; every lamp lit. 11 frames per state (00-10 healthy, 11-21
      damaged: the flaps still open as TS's, the one the blast tore a jagged stub, the missile rising lit from
      inside), TS's timing. Each frame holds every pixel it changes on its state's frame (the missile and the flaps
      reach above the building).
  build-up/silo-build-00..18  19 frames in NTMISLMK's order (TS has 18, one each): the dark pyramid at its heart
      (00-02); the frame's beams coming together over it and the arms growing up (03-08); the green trims and the
      sloped sides rising round it, the top still open (09-13); the three flaps coming on one at a time (14-17). 18 is
      the finished silo (exactly silo-00).
  DRAW ORDER: the building, then B-lamps (looping while powered); A-launch when it fires.

previews/  the silo on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant, Component
           Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip and a GIF
           against NTMISLMK; the lamps over both states against NTMISL_B; the launch against NTMISL_A.

src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the
           views. nmisl.py the model, nmislmat.py the materials and lamps, nmisldamage.py the damage, nmislbuild.py
           the build-up, nmislanim.py the overlays' timing, nmislrender.py the views, tsproj.py TS's detail.
           python3 nmislfinal.py states|lamps|launch|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nmislexport.py                                       the 3D model
3D         ts-nod-missile-silo-hd-3d/ (zipped on its own): silo.glb, see its README.

JUDGEMENT CALLS (each easy to change)
  - Held close to TS's sprites: the bunker, its trims, arms and lamps where TS's frames put them. TS's 48-pixel cell
    can't settle every line, so the plates are cleaner than TS's (three big sectors between the frame's beams, as the
    build-up shows them).
  - NTMISL_A: all three flaps open together and the missile rises straight up from the middle (your note; TS's frames
    show the flaps rising at different times and the missile at the back, read as one motion here); the flaps stop
    just past upright, as your reference shows them.
  - The inside light (your note): a warm glow on the pit, its walls and the flaps' undersides, growing as they open,
    with TS's launch flash on top.
  - The build-up keeps TS's order but builds the frame at the top's own size and height (TS's frame in NTMISLMK 3-7 is
    smaller and lower, a shape the finished silo doesn't keep).
  - TS's tan on the plates and the brown rubble round the foot are sand by your note: left out.
