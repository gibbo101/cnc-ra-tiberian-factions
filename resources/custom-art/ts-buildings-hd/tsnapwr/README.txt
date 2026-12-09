Tiberian Sun Nod Advanced Power Plant (NAAPWR; NTAPWR, NTAPWR_A, NTAPWRMK) rebuilt for Red Alert Remastered (HD).

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials.

VERSION 2 (9 Oct 2026), after your review against the five finished GDI buildings (the quality bar), with the Nod
Power Plant's version 2 (the plant is its model):
  - the big tower and both small towers built in plated panels: recessed course joints, raised bolted ribs, sunken
    louvred vents under their bands, a bolted steel band round each foot; each panel its own tone, soot and rain
    streaks, a muted oxidised bleed under the joints, grime at the feet
  - the deck and the pad in plates with seams, rivets, hatches, a worn rim lip, oil and grime; the fins clamped by
    bolted shoes, with a raised spine and a riveted rib; bolts and seams on the collars, bands and lids
  - the machine: v1's tall black housing (not on TS's sprite) replaced by a small valve post at the big tower's foot,
    the white pipe looping from it into the pump; the build-up's strut comes in last, down to the post
  - the damage: the big lid smashed into a charred crater with bright torn edges (its lens gone with it), the big
    hole moved to the tower's west flank where TS blows it (and one by the pump, on the side RA's camera sees), the
    holes dented in with the frame showing
  - both views: the RA grid (the mod's) and TS's own angle, so you can pick per building (your note, 9 Oct)

WHAT IT IS (read from TS's frames)
  - the plant: TS draws the Nod Power Plant itself, pixel for pixel (NTPOWR moved 24 px left and 24 down), on the
    foundation's south two rows: the same model as the Nod Power Plant package (tower, collar and lid, deck, fins,
    machine, lamps), so it matches that building exactly;
  - on the north row: a round pale pad and two small cooling towers on it, side by side west and east: each a light
    grey plinth, a dark flared cone in plated panels (ribs, joints, vents under its top), a gunmetal band, a house-green ring with the
    lid's green wall inside it and a grey lid on top (as the big tower's collar); a short pipe joins them under
    their collars.
  TS's tan patches (the deck, the pad, the small towers' feet) are desert sand: left out, as asked.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north (the camera of
             the GDI buildings, walls and tower). TURNED: TS's 2x3 foundation is turned a quarter clockwise (seen
             from above) so the long side TS shows (its east) faces the camera: the plant on the west two cells (its
             machine towards you, the deck round the tower's west side), the small towers on the east cell. TS has
             the small towers side by side west-east, so after the turn they stand one behind the other.
             PLOT 3x2 (384x256). CANVAS 448x384: the plot at x 32-416, y 64-320, so its centre is the canvas centre
             (224, 192) and the game's centre-on-plot anchoring puts it right. Turned, the 256x512 start (for the 2x3)
             becomes a 384x384 start (the 3x2 plot with the same 64 px above and below), grown 32 px left and right
             for the west fin's tip and the small towers' shadow; the big tower's lid is 21 px below the plot's top edge.
             Everything (shadow and the damaged state's rubble too) stays inside the canvas.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, TS's way round, at the RA view's scale (1 px
             per unit = TS's frame x3.77; TS px (0, 0) at canvas (0, 0)). CANVAS 544x464: the building, its overlay and the
             build-up, the same folders and frame numbers as ra-grid/.
COLOUR     Green = house colour, exactly the yard's green (same colour and grain on every building). Every frame has
           a -trim.png (white = house colour, antialiased). The lamps (white on the big tower, blue on the deck) and
           the blue lens are lights, not house colour.

FOLDERS (each view has the same)
  building/nod-advanced-power-plant-00.png   healthy (the deck's four blue lamps lit)
  building/nod-advanced-power-plant-01.png   damaged, as TS's NTAPWR 1: the big tower's top broken open (its lid
                                   smashed into a charred crater, its lens gone, its collar's ring blown away on the
                                   east side, a broken green piece on the band), a crack down from the break, a hole
                                   under it, a bigger one in the tower's west flank and one by the pump (dented in,
                                   the frame inside showing, bright torn edges); the deck's west rim chipped (the blue lamps there gone, the
                                   other two dead: TS's damaged frame has no blue); the west fin broken past the rim,
                                   its pieces on the ground; both small towers' collars cracked through at the front,
                                   a crack and a hole in the east one's side under its collar, a green piece of its
                                   collar on the pad; soot, cracks and dust; deck pieces and black steel scattered.
                                   Greys and browns only (and the green pieces). No destroyed frame.
  A-lights/nod-advanced-power-plant-lights-00..17.png
                                   NTAPWR_A (plays while the building has power: its idle). 00-08 healthy, 09-17
                                   damaged, as TS's 18 frames (TS loops 0-8, at its rate 220): the plant's NTPOWR_A
                                   (a flash up the big tower's three rings of lamps; each lamp white 255, 198, 161,
                                   129, 97 then off for four frames: the bottom ring at 00, the middle at 03, the top
                                   at 06) and all three collars throbbing darker and back together (TS steps their
                                   green down the house ramp by 0-4 steps: here albedo x 1, .90, .82, .72, .62, ...).
                                   The collars stay house colour, so these overlays carry their trim; the lamps have
                                   none. Damaged: the top ring's east lamp and the middle ring's front one gone, as
                                   TS's.
  build-up/nod-advanced-power-plant-build-00..18.png
                                   19 frames, one per NTAPWRMK frame, in its order: the plant goes up exactly as the
                                   Nod Power Plant's (the tower out of the ground 00-04, bare, the fins sliding
                                   into place 04-12, the deck spreading and rising 07-12, the valve post, then the
                                   strut down to it, the pump and the pipe 13-17); meanwhile the pad
                                   spreads out on the north row (01-03), one small tower rises out of its middle on
                                   its plinth (03-06) and splits in two, the west and the east tower sliding apart
                                   (07-09), and the pipe runs across between them (10-11). 18 is the finished building
                                   (exactly nod-advanced-power-plant-00).
  Each overlay holds only the pixels it changes against its state's building frame, on the same canvas, in place
  (see-through pixels solved, so building + overlay = the straight render). DRAW ORDER: the building, then A.

previews/  the building on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTAPWRMK; the idle loop (healthy and damaged) against TS's NTAPWR_A.
src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the
           views. napwr.py is the model (the plant from npowr.py), napwrmat.py the materials (npowrmat.py for the
           plant), napwrdamage.py the damage (npowrdamage.py's machinery), napwrbuild.py the build-up (npowrbuild.py
           for the plant), napwranim.py the overlay (npowranim.py), napwrrender.py the views.
           python3 napwrfinal.py states|build ra|iso [ss]   makes the frames (ss 4 on the RA grid, 3 at TS's angle)
           python3 napwrexport.py                           makes the 3D model
3D         ts-nod-advanced-power-plant-hd-3d/ (zipped on its own): nod-advanced-power-plant.glb, see its README.

JUDGEMENT CALLS
  - The turn: clockwise, so TS's east side (the one TS shows, with the plant's machine and the east small tower)
    faces RA's camera; the plot ends 3x2. The other quarter turn would put the machine behind the big tower and the
    long side TS shows at the back.
  - The plant is the Nod Power Plant's model unchanged (TS's pixels are identical), so its judgement calls apply
    (the fins under the deck, the collar's two rings, the plinth flush with the deck, no lamp bulbs).
  - The small towers are read as a smaller copy of the big tower's design (plinth, cone, band, green ring and lid
    wall, grey lid), sitting on their own pad; TS's build-up shows them as one tower that splits in two.
  - The damage follows TS's NTAPWR 1 (not the Power Plant's): the big top broken open rather than split, the big hole
    in the west flank, the small towers cracked; the holes are dents in the cones' walls painted black with the frame
    showing (the walls are too steep for the heightfield to hollow right through).
  - The panelling, ribs, vents, bolts, rivets, rim lips, shoes and spines are detail TS's few pixels only hint at,
    built in for the HD frame at the GDI buildings' level of detail; the weathering is wear (soot, streaks, oil,
    grime, a muted oxidised bleed), not sand.
  - TS's tan patches are desert sand (your note): left out of both states.
