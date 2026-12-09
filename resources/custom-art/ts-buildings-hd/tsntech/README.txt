Tiberian Sun Nod Tech Center (NATECH; NTTECH, NTTECH_A, NTTECHMK) rebuilt for Red Alert Remastered (HD).

VERSION 2 (10 Oct): rebuilt from scratch (v1 was "nothing like the og sprite"). Its forms follow your reference, a 3D
reconstruction of TS's Tech Center (Command & Conquer Customs on The Models Resource, by Allen: "I don't care what
you do with the model"); every part's size and place fitted to TS's NTTECH 0 in TS's own camera at TS's size, each
against its own region of TS's frame: silhouette 0.93 (TS's sand left out), the girder 0.76, the dome 0.82, the
tower and hall 0.91, the tower alone 0.73. (Option B, the reference model itself scaled into place, was 0.80; you
picked A.) Rendered with the GDI buildings' renderer (hd.py) to their standard: plated, bolted, weathered steel,
TS's own light and dark detail carried onto the surfaces TS's camera sees, each part's tone matched to TS's.
Both views: the RA grid and TS's angle.

WHAT IT IS
  - the slab: a wide faceted lens of concrete (14 facets), its rim bevelled, cut lines across it;
  - the dome: on the south-west, a low stepped oval dome of four tiers stretched toward the tower, light bolted lips
    on its steps, ribbed risers;
  - the girder (house colour, square section): two legs splaying from the dome's south-west end to steel shoes on the
    slab (TS's two green legs) and a level beam from their tops back over the dome to a link block by the tower;
  - the tower and the hall: one run of segments with sloped sides and flat tops along one axis, the tower first and
    tallest (slits high on its south face), a link segment, then the long hall in two segments, flanged at each
    joint, its east end hipped;
  - two lamps on the slab's south rim: dark half-domes on house-colour rings (TS's green U under a dark ball).
  TS's tan patches round the slab are desert sand: left out, as asked.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. TS's way round
             (its 2x2 foundation, as TS's): the dome and its arches at the front left, the tower behind them, the
             spine running away to the east.
             PLOT 2x2 (256x256). CANVAS 320x384: the plot at x 32-288, y 64-320, so its centre is the canvas
             centre (160, 192). From the 256x384 start, grown 32 px left and right
             (2 steps of 16): the slab's oval reaches 5 px past the plot on the west, and with the
             spine's and the tower's shadow 14 px past it on the east. Up and down the start's 64 px hold.
             Everything drawn: x 27-302, y 135-314.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per unit
             = TS's frame x3.77; TS px (0, 0) at canvas (0, 0)). CANVAS 368x368 (TS's 96x96 frame is 362x362 at this
             scale). Optional.
COLOUR     Green = house colour, exactly the yard's green: the girder and the lamps' rings. Every frame has a
           -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/tech-center-00, -01   healthy and damaged, as NTTECH 0 and 1. No destroyed frame.
                                  Damaged, as TS breaks it (NTTECH 1): the tower's top blown off, jagged and
                                  charred, soot down its faces; the beam snapped by its south-west end (the tower's end
                                  still hangs on), one leg sprung out flat to the west, the other a stump, the broken
                                  ends charred; a big hole in the dome's south-west face, charred, soot round it; a
                                  burnt-out crater across the hall's east half; the east lamp smashed; cracks; rubble
                                  at the front, by the dome and by the crater. Greys and browns only.
  A-lights/tech-center-lights-00..19
                                  NTTECH_A (plays while the building has power: its idle), TS's lights pixel by pixel,
                                  placed where TS's pixels fall on the model: a running light of three cells on the
                                  hall by the tower (a hot spot runs along them, dark red to yellow, and back, with a
                                  flash at 05); a light on the link block by the tower (05-07: white, pale blue,
                                  blue); two on the dome's face (06-09 white fading blue; 01-04 white fading red); the
                                  rim lamps' lenses (the west one 01-04, the east one 03-06: a white flash fading
                                  blue). 00-09 healthy, 10-19 damaged: the same, but the light by the tower and
                                  the east lamp are dead, as TS's. TS loops each state's 10 at its rate 350. Each
                                  frame holds the pixels it changes against its state's building frame.
  build-up/tech-center-build-00..17
                                  18 frames, one per NTTECHMK frame, in its order: the slab poured (a wedge at its
                                  front still open, 00-01) with the tower's foot; the tower rises (00-06); the dome
                                  comes up dark, unfinished (02-07); the girder's foot (04); the hall grows out from
                                  the tower to the east (06-10); the girder climbs over the dome (06-11) while the
                                  dome's tiers form and it lightens (07-11); the flanges (09-14); the lamps (15-16).
                                  17 is the finished building (exactly tech-center-00).
  DRAW ORDER: the building, then A-lights.

previews/  the building on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTTECHMK; the lights playing (healthy and damaged) against TS's NTTECH_A.
src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the views.
           ntech.py the model (the slab, the dome, the girder, the tower and hall, the link block, the lamps, their build-up and
           the damaged geometry; ntechmesh.py draws the reference model itself, option B, off by default), ntechmat.py the materials, ntechanim.py the lights, ntechdamage.py the damage,
           ntechbuild.py the build-up, ntechrender.py the views and canvases.
           python3 ntechfinal.py states|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 ntechexport.py                          the 3D model
3D         ts-nod-tech-center-hd-3d/ (zipped on its own): tech-center.glb, see its README.

JUDGEMENT CALLS
  - Not turned: TS lays it along the world's diagonals and its slab fits TS's 2x2 foundation as it is, so TS's way
    round.
  - The forms are the reference model's; the sizes are TS's (the reference's own proportions differ from TS's sprite:
    a bigger, taller dome, parallel legs, a longer hall, the lamps further apart).
  - The reference's red bands round the dome's steps are left out (TS's sprite shows no house colour there): light
    steel lips instead. A one-line change if you want them.
  - TS's two green legs splay (one south-west, one south); the reference's are parallel. TS's is followed.
  - TS's lights are a few pixels each: the same TS pixels re-projected onto this model's surfaces, a little bigger,
    with a soft glow.
  - TS's tan patches are desert sand (your note): left out of both states.
