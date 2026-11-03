Tiberian Sun Nod Obelisk of Light (NAOBEL; art NTOBEL, NTOBELMK, NTOBEL_A, NTOBEL_B) rebuilt for Red Alert
Remastered (HD).

VERSION 2 (12 Oct): rebuilt with you, shape first. v1's model was read wrong from the sprite (a lopsided head and a
blade, the spire leaning sideways): "twisted and distorted" on the RA grid. From your references (the FMV, the C&C3
Tiberian Apocalypse Obelisk) and a top-down sketch: "2 big identical prongs either side wrapping around the central
obelisk tower" (your C: a fork), "2 scorpion pincers with a blast armor protection", a compact front, the green "a
line at the front that has a light going left to right to left (think Cylons)", the tower "quite low profile ... leans
back more" and "more rounded", the crystal "within the tower's diameter" and tilted as TS's, the black spike in line
with it. The shape is yours, not fitted to TS's outline (its silhouette overlap with NTOBEL 0 is 0.52); the size is
TS's (your OK). Rendered with the GDI buildings' renderer (hd.py) to their standard: plated, weathered armour. v1 is
in out/v1/.

LASER EXIT (the crystal's tip)
  RA grid (128.0, 82.7) as delivered, (195.7, 97.6) turned to face south-west, on the 256 x 384 canvas; TS angle (243.7, 100.9) on the 448 x 320 canvas (canvas px,
  pixel-edge coordinates: subtract 0.5 for pixel centres). As an offset from the plot's centre: 0 leptons east, -192
  south, 280 up (the tip is 140 units above the ground).

WHAT IT IS (symmetric about its axis, facing south: the RA camera)
  - the blast shield: a compact angular block of armour at the front, flat-topped, its faces sloping with rounded
    shoulders, its front faces dark plate; across them a slot with the house-green lens in it (the "Cylon" line:
    NTOBEL_A sweeps a light along it);
  - the pincers: two identical scorpion pincers, one each side, from the shield's flanks running back past the tower
    and curving in a little at their pointed tips, jointed in five segments, a sharp crest along each, a light steel
    lip round their edges;
  - the tower: a round armoured spire rising from the top of the shield and leaning back (north) about 49 degrees,
    bowing gently (the lean grows towards the top) and swelling slightly, flared at its foot, in gunmetal plates; 80
    units long;
  - the crystal: house green, a slim smooth cone with a point, inside the tower's top on a thin collar, tilted forward
    as TS's (its left edge upright at TS's angle); NTOBEL_B lights it before each shot; a dark spike from under it
    pointing down and back, in line with it.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. Turned 45 degrees
             to face south-west, as its cameo (the art's renderer with NOBEL_TURN=45): its front (the shield and its
             slot) faces the camera's lower left, the tower leaning away to the north-east; the crystal's tip at
             (195.7, 97.6), shadow included everything inside x 43-253, y 96-293. As delivered, facing south: the front faced the camera, the
             tower leaning away. The 2x2 plot (256 x 256 px) centred, the
             foundation's south edge on the plot's: the plot at x 0-256, y 64-320. CANVAS 256x384: the hand-off's
             256x384 as it is (nothing grown). Everything, shadow included, stays inside it: x 28-251, y 81-300.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per
             unit = TS's frame x3.77); the plot's ground centre at (176, 256). CANVAS 448x320. Optional.

COLOUR     Green = house colour, exactly the yard's green: the crystal and the slot's lens. Every frame has a
           -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/obelisk-00, -01  healthy and damaged (TS's NTOBEL 0 and 1; RA has no destroyed state). Damaged (heavier, as
      TS breaks it): the right pincer broken off halfway (its pieces on the ground beyond the break), the left one's
      tip chipped, two shell holes punched into the shield (its left face and its top right) with torn bright edges
      and soot blown out round them, a chunk bitten out of the tower's front, cracks and scorch over the armour,
      rubble in front of the shield; a section of the slot's lens cracked dark (the house colour only darkened). Greys
      and browns only.
  A-glow/obelisk-A-00..23  NTOBEL_A, played while the Obelisk has power: the eye: a bright light with a fading trail
      sweeping along the slot from its west end to the east and back over 12 frames, its core burning nearly white,
      lighting the slot's lips as it passes; the lens dimmer where it isn't; 00-11 for building-00, 12-23 for
      building-01 (the eye skips the cracked section). Each frame holds only the pixels it changes on its state's
      frame.
  B-charge/obelisk-B-00..23  NTOBEL_B, played before each shot (not a loop): the crystal charges from its own shade to
      fully lit over 12 frames, fast at first and then levelling off, as TS's; 00-11 for building-00, 12-23 for
      building-01. Frame 00 changes nothing.
  build-up/obelisk-build-00..19  20 frames in NTOBELMK's order (TS has 19, one each): the shield and the pincers rise
      from the ground with the slot lit, the crystal and its spike sitting low on the shield (00-04); the tower
      telescopes up out of the shield along its lean with the crystal riding on top (05-18). 19 is the finished
      building (exactly obelisk-00).
  DRAW ORDER: the building, then A-glow (looping while powered), then B-charge when it fires.

previews/  the Obelisk on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant, Component
           Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip and a GIF
           against NTOBELMK; the eye playing over both states against TS's NTOBEL_A; the charge-up over both states
           against TS's NTOBEL_B (charge-*.gif); laser-exit.png (the crystal's tip marked on both views).

src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the
           views. nobel.py the model (P: the axis, the shield, the pincers, the tower, the crystal and its spike;
           sym() places the parts on the axis), nobelmat.py the materials and the overlays' glow, nobeldamage.py the
           damage, nobelbuild.py the build-up, nobelanim.py the overlays' timing, nobelrender.py the views.
           python3 nobelfinal.py states|anim|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nobelexport.py                                the 3D model
3D         ts-nod-obelisk-hd-3d/ (zipped on its own): obelisk.glb, see its README.

JUDGEMENT CALLS (each easy to change)
  - The pincers run back past the tower (your C) rather than closing behind it (A). nobel.py P['prong']['pts'].
  - Not turned: its front faces the RA camera, so from the RA grid the tower leans straight away and reads upright;
    its lean shows from every other side.
  - The shield's face is dark plate (no emblem); the slot's lens is house green, dimmer than the eye so the sweep
    shows.
  - The overlays' glow brightens the house colour itself (no halo), as TS's frames do.
