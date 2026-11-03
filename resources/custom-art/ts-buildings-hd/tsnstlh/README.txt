Tiberian Sun Nod Stealth Generator (NASTLH; art NTSTLH, NTSTLHMK, NTSTLH_A) rebuilt for Red Alert Remastered
(HD): TS's own design. (A second design, in Tiberian Dawn Nod's style, is its own package.)

VERSION 2 (12 Oct): rebuilt to follow TS's sprite exactly, by your notes ("same pattern and animation in the ball, the
same tail"). The ball's pattern is now read off TS's sprite onto the sphere and its light is TS's own NTSTLH_A frame
by frame; the tail is now TS's: three house-colour ARCHES hooping over a grey spine, a grey drum between each pair
with a black arch at its south end, a lump of rock at the end (v1 had three blocks under cowls). Damage moved to where
TS tears the sphere.

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials. Fitted to NTSTLH 0 in TS's camera at TS's size
(silhouette overlap 0.87; the sphere also against NTSTLHMK 8's clean grey one, 0.93), the build-up against NTSTLHMK.

WHAT IT IS (read from TS's frames)
  - the cone: a squat cone of grey rock at the foundation's west end, its top a rim round a crater (TS's tan on it is
    desert sand, left out);
  - the sphere: dark metal, 110 units across, sitting in the crater, carrying TS's own pattern in the house colour's
    dark shade: TS's rings round its top (at TS's latitudes), its grid of studs (4 rows of 6) and its traces, placed
    where TS draws them (read off NTSTLH 0 onto the sphere); the far side carries the same pattern turned round;
  - the tail: a dark pipe out of the cone's east side through a grey collar into a grey spine running east along the
    foundation's north half; three house-colour arches hooping over it (each a band of one width from the ground on
    its south side to the ground on its north side, a shallow groove along it, the south leg lit brightest as TS's);
    between each pair a grey drum lying across the spine, its south end a black arch round a grey door; a lump of the
    cone's rock at the end.

TURNED (in the mod): the ra-grid building, A-traces and build-up are rendered with the model turned 45 degrees about
the plot centre (nstlh.py STLH_TURN=45), so RA's camera sees it from TS's own angle, as the cameo shows it.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. TS's way round
             (the sphere west, the arm east). The 3x2 plot (384 x 256 px) centred, the foundation's south edge on the
             plot's: the plot at x 32-416, y 64-320. CANVAS 448x384: the 384x384 start grown 32 px each side (two 16
             px steps), because the cone overhangs the foundation's west edge as TS draws it (it reaches 29 px west of
             the plot); nothing needed above or below. Everything, shadow included, stays inside it: x 3-405, y
             134-311.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per
             unit = TS's frame x3.77, TS px (0, 0) at canvas (0, 0)): CANVAS 544x368, TS's 144x96 frame. These tile on
             TS's diamond grid, not on RA's square one. Optional.

COLOUR     Green = house colour, exactly the yard's green: the sphere's rings, traces and studs, and the three arches.
           Every frame has a -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/stealth-generator-00, -01  healthy and damaged (TS's NTSTLH 0 and 1; RA has no destroyed state). Damaged,
      as TS breaks it: a ragged tear in the sphere's front, low and centre below the studs, where TS's is (torn panels
      bright round a dark inside, the pattern cut); the cone's rim broken with rubble below it; a hole through the
      middle arch; soot, cracks, dust. Greys and browns only (the house colour only darkened).
  A-traces/stealth-generator-A-00..07  NTSTLH_A, played while it has power: TS's own light, frame by frame (each
      frame's light read off TS's NTSTLH_A onto the sphere), running up the two streaks on the sphere's lower right
      and catching the rings dimly; damaged, also a V of light up through the tear. Still house colour, so it takes
      the player's colour: 00-03 for building-00, 04-07 for building-01. Play them as TS does, there and back: 0 1 2 3
      2 1 ... Each frame holds only the pixels it changes on its state's frame.
  build-up/stealth-generator-build-00..19  20 frames in NTSTLHMK's order (TS has 19, one each): the cone goes up as a
      ring of pale concrete sweeping round from the west, its lining orange (00-02); the sphere's shell of petals
      closes round a copper core while the pipe grows out of the cone (03-07); the sphere closed, light grey, the
      spine and drums rise along the pipe and the cone gets its rock (08-12); the arches roll on from the cone's end
      while the sphere darkens and its pattern comes on (12-18). 19 is the finished building (exactly
      stealth-generator-00). The orange (the lining, the petals' insides) is TS's, build-up only.
  DRAW ORDER: the building, then A-traces (looping while powered).

previews/  the generator on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTSTLHMK; the traces' light playing over both states against TS's NTSTLH_A.

src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the
           views. nstlh.py the model (the cone, the sphere and its build-up shell, the pipe, the tail), stlhdecal.py
           the sphere's pattern and light read off TS's frames (it reads NTSTLH and NTSTLH_A from the TS handoff
           folder), nstlhmat.py the materials, nstlhdamage.py the damage, nstlhbuild.py the build-up, nstlhanim.py the
           overlay's timing, nstlhrender.py the views.
           python3 nstlhfinal.py states|anim|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nstlhexport.py                                the 3D model
3D         ts-nod-stealth-generator-hd-3d/ (zipped on its own): stealth-generator.glb, see its README.

JUDGEMENT CALLS (each easy to change)
  - Where TS puts it: TS's art stands on the foundation's north half, the cone at the west end overhanging the west
    edge a little, the arm along the north row; kept, so the RA canvas grew 32 px each side for the cone and the south
    row of the plot is open ground.
  - The sphere sits off the crater's middle, toward the north-east, as TS draws it (its outline is centred about 4 TS
    px right of the crater's); from the RA camera that puts it a little right of the cone's middle.
  - The cone grey rock (TS's tan on it is sand by your note); it goes up pale and gets its rock, as TS's.
  - The sphere's pattern all the way round: TS shows only the side facing its camera; the far side carries the same
    pattern turned round.
  - The arches rounder, fuller and taller than a strict fit to TS's pixels (your pick, option B, closer to the in-game
    look).
  - The tail's grey drums and black arches read from TS's black arches at the ground between the house-colour arches;
    TS doesn't show the north side, so the drums run right across.
