Tiberian Sun Nod Power Plant (NAPOWR; NTPOWR, NTPOWR_A, NTPOWRMK) rebuilt for Red Alert Remastered (HD).

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials.

VERSION 2 (9 Oct 2026), after your review against the five finished GDI buildings (the quality bar):
  - the tower built in plated panels: three courses with recessed joints, raised bolted ribs every 30 degrees (TS's
    pale vertical lines), eight sunken louvred vents under the band, a bolted steel band round its foot; each panel
    its own tone, soot and rain streaks down from the vents, a muted oxidised bleed under the joints, grime at the foot
  - the deck in plates: sunken seams, rivets, recessed hatches, a raised rim lip with worn edges, oil and grime round
    the tower and the pump, scuffs; ribs down the skirt; a bolted steel shoe clamping each fin at the deck's rim; the
    fins with a raised spine along the top edge and a riveted rib low on each side; seams and bolts on the collar,
    the band and the lid; the black band lifted to gunmetal
  - the machine: v1's tall black housing on the deck's edge is gone (it isn't on TS's sprite): a small valve post
    stands against the tower's north-east foot where TS draws the strut's lower end, the white pipe loops from it
    down onto the deck and into the pump
  - the build-up: the tower rises bare (no strut sticking out of it); the strut runs down to the valve post once the
    post is up (15-16); the deck's detail rises with the deck
  - the damage reads as broken structure: the tower's holes are dented in with the frame showing and bright torn
    edges, the collar's split and the deck's bite are bigger (as TS's NTPOWR 1)
  - both views: the RA grid (the mod's) and TS's own angle, so you can pick per building (your note, 9 Oct)

WHAT IT IS (read from TS's frames)
  - the tower: a tall dark grey cone in plated panels (raised ribs, recessed joints, louvred vents under its top)
    on a light grey plinth;
    a black band round its top, the house-green collar over it (an upright ring whose top slopes up and in to the
    lid: TS's two green rings, the dark line between them its rounded edge), a flat grey lid with a dark blue lens
    on its west rim;
  - the deck: a round pale blue-grey plate on a skirt, south-west of the tower (the plinth comes up flush with
    it), dark seams and a few dark hatches on it, a dark hatch in the skirt at the south-east, four small blue
    lamps on its west rim;
  - the fins: house-green fins radiating from the tower's foot, west, south-west, south-east and east-north-east.
    Each rises over the deck as a small knee at the tower's foot, runs under the deck plate and comes out past its
    rim as a blade sloping down to the ground (the south-east one stands over the deck: TS sees it edge on, the
    strip down the front);
  - the machine on the east: a small dark valve post with a pale knob against the tower's north-east foot, a thin
    blue-grey strut from the collar down the tower's flank to it, a white pipe looping from it down onto the deck
    and into a dark brown pump block east of the tower.
  TS's tan patches on the deck are desert sand: left out, as asked (and the brown speckle on the tower with them).

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north (the camera of
             the GDI buildings, walls and tower). TS's way round: the tower at the back (north), the deck in front,
             the machine on the east, so the plot stays 2x2, as TS's foundation.
             CANVAS 384x384: the 2x2 plot (256x256) at x 64-320, y 64-320, so its centre is the canvas centre (192,
             192) and the game's centre-on-plot anchoring puts it right. Grown from the 256x384 start by 64 px left
             and right (4 steps of 16) for the shadows of the tower and the machine, which fall east (RA's
             light is from the north-west); the tower's lid is 1 px under the plot's top, inside the 64 px headroom.
             The deck's skirt and the fins' tips sit on the plot; everything (shadow and the damaged state's rubble
             too) stays inside the canvas.
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px
             per unit = TS's frame x3.77; TS px (0, 0) at canvas (0, 0)). CANVAS 544x368: the building, its overlay and the
             build-up, the same folders and frame numbers as ra-grid/.
COLOUR     Green = house colour, exactly the yard's green (same colour and grain on every building). Every frame has
           a -trim.png (white = house colour, antialiased). The lamps (white on the tower, blue on the deck) and the
           blue lens are lights, not house colour.

FOLDERS (each view has the same)
  building/nod-power-plant-00.png  healthy (its four blue deck lamps lit)
  building/nod-power-plant-01.png  damaged, as TS's NTPOWR 1: the collar split at its east-south-east (a wedge
                                   blown out of the ring and the lid's rim, the lid cracked open there, a broken
                                   green piece of it lying on the band) and a smaller crack through the ring at the
                                   south; a crack running down the tower from the split; two holes blasted in the
                                   tower's side (south-east and south-west: the wall dented in, black inside with
                                   the frame showing, bright torn edges), soot streaking
                                   up from them; a bite out of the deck's west rim (plate and skirt broken away, the
                                   blue lamps there gone, the other two dead: TS's damaged frame has no blue); cracks
                                   and dust on the deck; the west fin snapped off by its knee, the south-west one
                                   broken past the rim, the south-east strip bent east; deck pieces, black steel and
                                   green fin pieces in front. Greys and browns only (and the green pieces).
                                   No destroyed frame: RA has healthy and damaged only.
  A-lights/nod-power-plant-lights-00..17.png
                                   NTPOWR_A (plays while the building has power: its idle). 00-08 healthy, 09-17
                                   damaged, as TS's 18 frames (TS loops 0-8, at its rate 200):
                                   - the tower's lamps: three rings of five, a flash running up them: each lamp goes
                                     white 255, 198, 161, 129, 97 then off for four frames, the bottom ring at 00, the
                                     middle at 03, the top at 06 (a 9-frame loop). Damaged: the east lamps of every
                                     ring and the middle ring's front one gone, as TS's.
                                   - the collar throbs: TS steps its green down the house-colour ramp by 0, 1, 2, 3,
                                     4, 3, 2, 1 steps; here its albedo x 1, .90, .82, .72, .62, .72, .82, .90. It stays
                                     house colour, so these overlays carry the collar's trim; the lamps have none.
                                   00 and 08 hold only lamps (the collar is as the building there).
  build-up/nod-power-plant-build-00..18.png
                                   19 frames, one per NTPOWRMK frame, in its order: the tower rises out of the
                                   ground, its collar's top first, 9 TS px a frame, on its plinth (00-04); the fins come out of the tower's side high up and slide down and out to
                                   their places one after another, west (04-08), south-west (06-10), the south-east
                                   strip down the tower's front (08-11), east (11-12); the deck spreads on the ground
                                   as a thin plate (07) and rises on its skirt round the plinth, over the fins'
                                   middles (08-12), its plates' seams, hatches and rim lip with it, its blue lamps
                                   coming on (12); the machine: the valve post comes up (13-15), the strut runs down
                                   from the collar to it and the pump rises (15-16), then the white pipe loops round
                                   into the pump (16-17). The tower rises bare: nothing sticks out of it.
                                   18 is the finished building (exactly nod-power-plant-00).
  Each overlay holds only the pixels it changes against its state's building frame, on the same canvas, in place
  (see-through pixels solved, so building + overlay = the straight render). DRAW ORDER: the building, then A.

previews/  the building on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTPOWRMK; the idle loop (healthy and damaged) against TS's NTPOWR_A. The GIFs are built
           from this package's frames and overlays, drawn the way the game draws them.
src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer (walls2.py gives the
           light and materials), brender.py the views. npowr.py is the model, npowrmat.py the materials,
           npowrdamage.py the damage, npowrbuild.py the build-up, npowranim.py the lamps and the collar's throb,
           npowrrender.py the views.
           python3 npowrfinal.py states|build ra|iso [ss]   makes the frames (ss 4 on the RA grid, 3 at TS's angle)
           python3 npowrexport.py                           makes the 3D model
3D         ts-nod-power-plant-hd-3d/ (zipped on its own): nod-power-plant.glb, see its README.

JUDGEMENT CALLS
  - TS's tan patches on the deck are desert sand (your note): left out; the brown speckle on the tower too. The
    deck is TS's pale blue-grey, the tower TS's warm dark grey. The weathering (v2) is wear, not sand: soot, rain
    streaks, oil, grime at the feet, and a muted oxidised bleed under the tower's joints.
  - The tower's panelling, ribs, vents, bolts, the deck's rivets, rim lip and hatches, the fins' shoes and spines are
    detail TS's few pixels only hint at (its pale vertical lines, dark marks under the band, dark marks on the deck),
    built in for the HD frame at the GDI buildings' level of detail.
  - The fins: TS shows of each only a knee at the tower's foot and a blade past the deck's rim (and the build-up
    shows them as whole fins sliding into place before the deck rises round them). Modelled as upright fins that
    pass under the deck plate; in the build-up each is a whole triangle until the rising deck covers its middle.
  - The collar: TS's "two green rings" read as one ring whose upright side and sloping top both show, the dark line
    between them its rounded edge; the lid is flat with its lens on the rim (where TS draws the blue pixels).
  - TS draws no bulbs for the tower's lamps (they are only light): the HD tower is plain between flashes too.
  - The plinth: TS's build-up shows a light grey plinth under the tower that the finished building doesn't: the
    deck comes up flush with it (a ring seam marks it).
  - The machine is read from TS's few pixels (a dark fitting with a knob where the strut lands just right of the
    tower's outline, a dark brown block, a white pipe curling round): a small valve post against the tower's foot,
    a rounded pump block, the pipe looping from the post down onto the deck and into the pump.
  - The tower's holes in the damaged state are dents in the cone's wall (pushed in a few units) painted black with
    the inner frame and torn edges: the wall is too steep for the heightfield to hollow right through.
