Tiberian Sun Nod War Factory (NAWEAP; NTWEAP, NTWEAPMK, NTWEAPBB, NTWEAP_A, _B, _1, _2) rebuilt for Red Alert Remastered (HD).

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials. Laid out and layered like the GDI War Factory (turned so
the door faces the camera; bay, over-units, door stages, doorway, apron, build-up), so the mod's war-factory code can
serve both.

VERSION 2 (9 Oct 2026), after your review against the five finished GDI buildings (the quality bar):
  - the deck in steel plates (staggered rows, each its own shade, riveted, oil and rust in patches) in place of v1's
    flagstones, which read as crazy paving; on it, the machinery TS's busy roof hints at (below), grime round it
  - the door as a riveted blast door: aligned plate columns with a raised stiffener down each (v1's staggered blocks
    read as brick), a heavier band every fourth course, grime up from its foot
  - the hall's walls lifted from near-black to gunmetal: panels each their own tone, bolted seams, the grooves and
    vents cut into the slope, rain streaks from the deck's edge, rust bleed under the grooves, grime at the foot;
    the hood the same, its top in plates; the stacks banded, sooted at the tops
  - the door (your option B): TS's north hip mirrored onto the south side, so the opening narrows evenly to its top
    (TS's lopsided opening, one jamb upright and one leaning, read as the door toppling over); lighter, in smaller,
    denser plates (TS's grid), so it reads in the RA grid's shade
  - the two long walls match (your note): the vents, the green corner strip and the two green door posts on both
    sides (TS has them on one); on the RA grid the east-facing walls' material lifted so both read the same
  - the roof's machinery in fewer, bigger pieces (two housings, a tall vent, a heavier pipe run), the deck darker and
    more varied; the green strips and posts twice as wide (TS's proportions); the tall stack white with its dark ring
  - the apron in slabs, darker, with oil stains and tyre wear in the lane
  - the damage: the door's hole bigger with a torn bright lip and a second hole low down, deeper gouges, so it reads
    as punched through; the rest as before (TS's NTWEAP 1)

WHAT IT IS (read from TS's frames; NTWEAPMK 00 is the roof plan, NTWEAP_B the door, NTWEAP_1 and _2 TS's own layers)
  - the hall: a low bunker on the west three cells, its walls sloping in to a flat deck of steel plates; two black
    grooves round its walls, two dark vents under the deck's south edge, a green strip down its south-west hip;
  - the hood: a taller wedge over the door at the east end, its lighter top carrying three green lamp pads in a row;
    its north side a sloped hip with a green strip, its south side upright with two green posts at the corner; it
    steps down to the deck on the west;
  - the door: the hood's east face, a riveted blast door that slides up its face into the hood (NTWEAP_B). Behind
    it the bay: a dark hall, its floor lit at the mouth, two pale rails;
  - on the deck: two white stacks (the tall one with a dark ring and a cap, a small green box at its foot) and a
    machine at the south-west (a rust frame round a white dome), boxes, vents, a hatch and a conduit;
  - the bib (NTWEAPBB): a concrete apron round the door, the building over its west part; seams fanning out from the
    lane's end and a ring; the house-green and black hazard stripes in the lane in front of the door.
  TS's tan patches on the apron are desert sand: left out, as asked.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north (the camera of
             the GDI buildings, walls and tower). TURNED: TS's 4x3 foundation is turned a quarter clockwise (seen
             from above) so the door faces south, to the camera, as the GDI War Factory. The door is at TS's east end,
             as the GDI one's, so TS's shape doesn't stand in the way of the GDI layering.
             PLOT 3x4 (384x512). CANVAS 480x640: the plot at x 48-432, y 64-576, so its centre is the canvas centre
             (240, 320) and the game's centre-on-plot anchoring puts it right. Turned, the 512x512 start (for the 4x3)
             becomes a 384x640 start (the 3x4 plot with the same 64 px above and below), grown 48 px left and right
             (three 16 px steps) for the tall stack's shadow, which ends 2 px inside the canvas's east edge. The
             tall stack's cap is 98 px below the plot's top edge; the apron's rim reaches the plot's south edge
             (everything drawn: x 42-477, y 162-579). Everything (shadow, and the damaged state's rubble) stays
             inside the canvas.
             RA's camera squashes depth (x0.53), so counting the plot's rows from the back: the stacks reach up into
             row 1 (the tall one's cap 30 px into it), the deck is drawn on row 2, the hood, door and walls on
             row 3, the apron on row 4. The GDI War Factory's 3x3 crop (dropping row 1) would cut the stacks' tops
             here: keep 3x4.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, TS's way round (the door facing
             east), at the RA view's scale (1 px per unit = TS's frame x3.77; TS px (0, 0) at canvas (0, 0)).
             CANVAS 736x640 (TS's 192x168 frame is 724x634 at this scale). Optional.
COLOUR     Green = house colour, exactly the yard's green (same colour and grain on every building): the strips down the
           hips, the posts at the door, the lamp pads, the small box on the deck and the stripes in the lane. Every frame
           has a -trim.png (white = house colour, antialiased). The pads' white flashes are lights, not house colour.

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/nod-war-factory-00, -01   healthy and damaged, as NTWEAP 0 and 1: the whole building, the door shut, the
                                   pads resting; no bib (it is its own layer). No destroyed frame (RA: two states).
                                   Damaged, as TS breaks it (NTWEAP 1): the machine on the deck smashed (its white dome
                                   caved in to a broken heap, the frame's two south posts snapped short and its top
                                   bar gone on that side, pieces round it, soot); the short stack snapped off near its
                                   top (a jagged open end, soot down from it), the broken length lying on the deck east
                                   of it in a black scorch; a scorched dent half-way up the tall stack; tan gouges
                                   across the door's plates, a hole punched through near its top at the north end,
                                   soot low down; the outer green post at the door's corner broken through in its
                                   middle, green pieces at its foot; tan gouges and cracks over the hall's south wall
                                   round the vents; cracks, dust and soot over the deck and the hood; the middle pad a
                                   darker green (TS's damaged frame has it so). Greys and browns only (and the green
                                   pieces and the dimmed pad).
  building-bay/nod-war-factory-bay-00, -01
                                   The part of the building drawn UNDER units, with the building's ground shadow:
                                   RA grid: the door (as the GDI round 2), the ground shadow and the outline round
                                   the building;
                                   TS angle: the door, the hood's face round it and its north hip with the green strip
                                   (TS's NTWEAP_2 leaves them out: a unit leaving passes in front of them).
  2-over-units/nod-war-factory-over-00, -01
                                   NTWEAP_2: the rest of the building, drawn over units while one rolls out. 00 healthy,
                                   01 damaged. building-bay + 2-over-units = building, to the pixel (each pixel is in
                                   one of them).
  1-under-door/nod-war-factory-under-00, -01
                                   NTWEAP_1: the doorway with the door up (the bay's floor, rails, walls and its dark
                                   ceiling sloping down along the north side, as TS's opening does): only the doorway,
                                   the shut door's outline 2 px wider (as the mod cut the GDI one's); the 2 px ring
                                   outside the door carries the shut building's own pixels, so with the door shut the
                                   stack is exactly bib + building. Drawn at ground level, under units.
  B-door/nod-war-factory-door-00..19
                                   NTWEAP_B, the door: 00 shut .. 09 up inside the hood (10 stages, as TS's), 10-19 the
                                   same for the damaged building. The door slides straight up its face (which leans
                                   back 10 degrees), its plates riding up with it, into the hood; 09 is empty (the
                                   door all inside). Every pixel the door touches is solid (the render's own
                                   antialiasing carries its edges). Drawn over everything, as TS's. TS's two sets are
                                   the same door; here 10-19 are the damaged building's door, with its scars, so the
                                   door doesn't heal when it opens.
  A-pads/nod-war-factory-pads-00..31
                                   NTWEAP_A, plays while it builds a unit: the three lamp pads on the hood. A light runs
                                   along them and back, south, middle, north, middle, four frames a pad, as TS's: the
                                   pad flashes white, then glows a bright green round a white core, then bright green,
                                   then rests. 00-15 healthy; 16-31 damaged: the same run, but the middle pad rests a
                                   darker green and after its flash only comes back to the healthy green before it dims
                                   again (TS's). Each frame holds only the pixels it changes against its state's
                                   building frame (so the resting frames 00, 04, 08, 12, 16, ... are empty).
  bib/nod-war-factory-bib-00, -01  NTWEAPBB: the apron, healthy and damaged (cracked into slabs, bites broken out of
                                   its rim, the stripes scuffed). Drawn under everything.
  build-up/nod-war-factory-build-00..21
                                   22 frames, one per NTWEAPMK frame, in its order. TS's building doesn't come out of the
                                   ground: it starts as a low body with its full outline (MK00: the deck's and the
                                   hood's tops on a dark slab) and grows taller while it is fitted out. 00: the low body
                                   (its walls at 45%), the doorway already black; 01-06: the green strips and posts grow
                                   up from their feet, the small green box; 07: the lamp pads; 08-12: the body grows to
                                   its full height while the machine goes up on the deck; 13-17: the stacks grow;
                                   15-17: the apron spreads out under the door (its stripes black, the green not yet);
                                   18-20: the door comes down; 21: the stripes go green: the finished building on its
                                   bib (exactly bib-00 under nod-war-factory-00).

HOW THE LAYERS STACK (TS's order; the ground shadow is in building-bay, so keep it under 1-under-door)
  idle                      bib, building (or bib, building-bay, 2-over-units)
  building a unit           ... then A-pads 00..15 looping (16..31 damaged)
  door going up / down      bib, building-bay, 1-under-door, 2-over-units, B-door 00..09 / 09..00 (10..19 damaged), A
  a unit rolling out        bib, building-bay, 1-under-door, the unit, 2-over-units, B-door 09, A
  With the door shut (B-door 00) that stack is bib + building (previews/layers-*.png shows the check).

EXIT AND JAMBS (the door's foot, canvas px; jambs seen from outside: left = TS's south one)
  ra-grid    CANVAS 480x640 (plot centre (240, 320)):
               exit       (240.0, 463.0)   in leptons from the plot centre (2 per px): +0, +286
               jamb-left  (128.0, 463.0)   in leptons from the plot centre (2 per px): -224, +286
               jamb-right (352.0, 463.0)   in leptons from the plot centre (2 per px): +224, +286
             Units roll out of the door straight down the screen (south), over the apron and off the plot.
             The door is 224 units wide at the floor (jamb to jamb), narrowing to 174 at its top 98 units up; wider than the GDI one's.
  ts-angle   CANVAS 736x640:
               exit       (437.5, 490.3)
               jamb-left  (358.3, 529.9)
               jamb-right (516.7, 450.7)

previews/  the building on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTWEAPMK; the pads' loop (healthy and damaged) against TS's NTWEAP_A; layers-ra-grid.png and
           layers-ts-angle.png (every layer on its own, and the stacks); door-vs-original.gif (the door going up and
           down over the bay, next to TS's own layers doing the same); exit-and-jambs.png.
src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer (an opt-in 'F:' slab
           kind added for the door: a steep face built as a slab's top, shaded as one surface), brender.py the views.
           nweap.py the model (its layouts, the door, the build-up's parts, the damaged geometry), nweapmat.py the
           materials and the pads, nweapdamage.py the damage, nweapbuild.py the build-up, nweapanim.py the overlays'
           timing, nweaprender.py the views and canvases.
           python3 nweapfinal.py states|door|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nweapexport.py                              the 3D model
           python3 nodeliver.py nweapspec previews             the previews
3D         ts-nod-war-factory-hd-3d/ (zipped on its own): nod-war-factory.glb, see its README.

JUDGEMENT CALLS
  - The turn: clockwise, so the door faces south as on the GDI War Factory; the plot ends 3x4. Nod's door is at the
    east end like the GDI's, so the same layers work.
  - The layers: the RA grid's follow the GDI round 2 (only the door under units; 1-under-door only the doorway); the
    TS angle's follow TS's own NTWEAP_2 cut (the door's face and the north hip under units).
  - The door: TS's NTWEAP_B slides it up into the hood; here it slides along its face (leaning back with it). The
    damaged door stages carry the damaged frame's scars (TS repeats the healthy door).
  - The bay: TS's doorway has a slanted north edge (the hip); the bay's ceiling comes down along the north side to
    match, under the hip.
  - The deck: TS's mottled grey (85-161) read as steel plates of mixed shades (v1 had flagstones); the clutter on it is
    detail TS's noisy roof only hints at, built in at the GDI buildings' level of detail.
  - The build-up starts low with its full outline (TS's), not from the ground; the doorway is black until the door
    comes down; the stripes are black first and go green in the last frame (TS's).
  - The damage follows TS's NTWEAP 1; TS's tan scars on the door and the walls are kept tan (browns).
  - TS's tan patches are desert sand (your note): left out of both states.
