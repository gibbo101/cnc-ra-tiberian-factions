Tiberian Sun Nod Radar (NARADR; NTRADR, NTRADR_A, NTRADRMK) rebuilt for Red Alert Remastered (HD).

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials. The dish is fitted to TS's NTRADR_A turn (its
silhouettes over the frames at once).

VERSION 2 (9 Oct 2026), after your review against the five finished GDI buildings (the quality bar):
  - the bell cast in 14 flat facets (TS's shading shows panels, not a smooth cone), in courses with seams and bolts,
    each panel its own tone, in TS's darker concrete; deeper terraces with rust bleeding from under their lips, rain
    streaks from the rim, grime at the foot (TS's tan there is sand, so grime instead)
  - a bolted steel rim round the pit, sooted at its inner edge
  - the front (your note): two doorways in the flat face with a block between them, as TS draws them (v1 had one
    painted doorway): each a recess with a lintel over it, a steel frame and a dark inside; the block stands proud
  - the wing ribbed along its slope with a hatch on top, stained; the box at its foot lighter, with a lit top; the
    antennas banded

WHAT IT IS (read from TS's frames)
  - the bell: a round, faceted concrete bunker a little east of the foundation's centre: a wide skirt rising from the ground,
    a shelf, then a steeper upper tier in terraces up to a pale rim round a black pit; its axis leans a little to the
    west; the skirt's front-left cut flat, two dark doorways in the flat face with a block between them, a green lamp above (house colour);
  - the wing: a sloped wing running out from the bell's foot to the south-west, a dark box at its foot;
  - two thin lavender-grey antennas with dark tops, one on the wing, one at the back;
  - NTRADR_A: a dark pedestal rising out of the pit, a house-green collar round its foot on the rim, a thinner mast
    on it carrying the dish: a cream dish (seams, a little grime; grey ribs behind) with a long dark feed along its
    axis, a pale horn at its end. The dish turns a full circle in 24 frames, as TS's (anticlockwise seen from above).
  TS's tan patches at the foot are desert sand: left out, as asked.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. TS's way round
             (round, with no exit for units to face south: the wing, the lamp and the doorway come to the front
             left). The dish turns relative to the camera as TS's does (its azimuths + 45 degrees: RA's camera looks
             north, TS's north-west), so frame 00 shows its face to the camera as TS's 00 does.
             PLOT 2x2 (256x256). CANVAS 512x384: the plot at x 128-384, y 64-320, so its centre is the canvas
             centre (256, 192). From the 256x384 start (the plot with 64 px above and below), grown 128 px
             left and right (8 steps of 16): the dish's shadow is long (the dish stands high) and reaches 113 px
             east of the plot when the dish turns edge-on to the light. Up and down the start's 64 px hold: the
             dish's top comes 32 px above the plot's top edge. Everything drawn: x 115-497, y 32-343.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per unit
             = TS's frame x3.77; TS px (0, 0) at canvas (0, 0)). CANVAS 480x544 (TS's 96x144 frame is 362x543 at this
             scale; widened for the dish's shadow). Optional.
COLOUR     Green = house colour, exactly the yard's green: the lamp on the bell's face and the pedestal's collar.
           Every frame has a -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/nod-radar-00, -01      healthy and damaged, as NTRADR 0 and 1: the building without the pedestal and the
                                  dish (TS's NTRADR_A draws those): the pit shows empty and black. No destroyed frame.
                                  Damaged, as TS breaks it (NTRADR 1): the bell cracked all over into plates, its rim
                                  broken in two places with soot round them; the wing's tip cracked off; the west
                                  antenna knocked down, lying on the ground south of the wing; the back one bent over
                                  a little to the east, pieces scattered east of the bell. Greys and browns only.
  A-dish/nod-radar-dish-00..47    NTRADR_A (plays while the building has power: its idle): the pedestal, its collar,
                                  the mast and the dish turning, a full turn in 24 frames: 00-23 healthy, 24-47
                                  damaged (the same turn: a big jagged piece broken out of the dish's rim, a bite out
                                  of its other side, the collar bent down in a V at its front, the pedestal
                                  scorched), as TS's 48. TS loops each state's 24 at its rate 220. Each frame holds
                                  the pixels it changes against its state's building frame (the dish, the pedestal,
                                  and the shadows they cast).
  build-up/nod-radar-build-00..19 20 frames, one per NTRADRMK frame, in its order: the bell rises out of the ground
                                  with the green collar on its top (00-06); the pedestal grows up out of the pit
                                  (06-10); the dish comes up on its mast small, its axis straight up (TS draws its rim
                                  as a white ring round the mast, the feed pointing up) (09); the wing (10), the lamp
                                  (11); the dish tilts over to its place (12-16) while the antennas grow (14-16); its
                                  skin fills in from the rim (15-17); it grows to its size (17-18). 19 is the
                                  finished building (exactly nod-radar-00 with A-dish 00).
  DRAW ORDER: the building, then A-dish.

previews/  the building on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTRADRMK; the dish's turn (healthy and damaged) against TS's NTRADR_A.
src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the views.
           nradr.py the model (the bell, the wing, the dish and its build-up, the damaged geometry; the dish's shell
           from radr.py, the GDI radar's), nradrmat.py the materials, nradrdamage.py the damage, nradrbuild.py the
           build-up, nradrrender.py the views and canvases.
           python3 nradrfinal.py states|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nradrexport.py                          the 3D model
3D         ts-nod-radar-hd-3d/ (zipped on its own): nod-radar.glb, see its README.

JUDGEMENT CALLS
  - Not turned: round with no exit for units, so TS's way round (the wing, the lamp and the doorway at the front
    left).
  - The RA canvas grows to 512 wide for the dish's long shadow (the rule: everything, shadow included, inside).
  - The dish turns camera-relative on the RA grid (TS's azimuths + 45 degrees), as the GDI radar's does.
  - TS's pit: drawn as a black hole whose front part is lit; here a round pit inside a thin pale rim (its inner wall
    and floor black).
  - TS's sprite can't show depth: the flat cut on the skirt's front-left with its doorway, the lamp above it, and the
    box at the wing's foot are read from TS's dark marks and the notch in its outline.
  - The pedestal carries a thinner mast for the dish (TS's build-up shows it); the dish hides it once it is up.
  - The build-up: TS's bell grows with its collar full size from the start; here it rises out of the ground under it.
  - TS's tan patches are desert sand (your note): left out of both states.

FIXED (Tiberian Factions): the damaged dish (A-dish 24-47) re-rendered with this renderer, keeping only the dish
shell joined to the dish: the ragged break had cut a loose panel off it that floated beside the dish.
