Mutant Hijacker (TS [MHIJACK], Nod) in HD for Tiberian Factions: TSMHIJACK
==============================================================

frames/     tsmhijack-0000.png ... tsmhijack-0291.png: 292 frames on the infantry canvas (267 x 208), each
            with a -trim.png (white = house colour, antialiased), numbered as TS's own sequence (E1Sequence, which
            the mod keeps):
              0-7      standing, one a facing; facings counter-clockwise from north (0 N, 1 NW, 2 W, 3 SW, 4 S, 5 SE,
                       6 E, 7 NE)
              8-55     the run: 6 steps a facing (frame = 8 + facing x 6 + step), 2 ticks a step, looping
              56-70    idle 1 (TS draws it facing south);  71-84  idle 2 (facing south);  85 (unused) = 84
              86-133   the crawl: 6 steps a facing, looping; its first step is the prone pose
              134-148  death 1 (facing south);  149-163  death 2 (facing south); both end lying flat
              164-211  fire: empty (unarmed: TS's frames there are a single pixel and the game never shows them)
              212-259  fire prone, the same
              260-275  lying down, 2 frames a facing;  276-291  getting up: the same two backwards (TS's are)
previews/   run-8-facings.gif, crawl-8-facings.gif, fire-8-facings.gif, fire-prone-8-facings.gif
                                  every facing at once, TS's sprite above HD
            run-west.gif, run-south.gif, crawl-west.gif, crawl-south.gif, fire-west.gif, fire-south.gif
                                  TS's sprite | TS's sprite scaled onto the canvas | HD, at the game's speed
            idle-1.gif, idle-2.gif, death-1.gif, death-2.gif      the same for the one-facing sequences
            lie-down-get-up-W.gif, lie-down-get-up-SE.gif         standing -> down -> prone -> up -> standing
            standing-8-facings.png    TS's sprite, scaled, HD and EA's Thief, each facing
            masks.png                 the head close up in 8 facings: TS, scaled, HD
            animation-sheet.png, death-1-sheet.png, death-2-sheet.png, crawl-sheet.png, fire-sheet.png
                                  the frame-by-frame check sheets: each frame as the mod draws it now (TS's sprite
                                  scaled onto the canvas) beside HD
            shape-run.png, shape-crawl.png    TS's frames as colour classes beside the model's, in TS's own camera
ts-mhijack-hd-3d/   the 3D model in its own zip (ts-mhijack-hd-3d.zip) next to this folder
src/        the model, its fits, the renderer and the checks (see Rebuilding below)

Nod never had frames in the mod, so where the GDI infantry's previews show the mod's current frame, these show TS's
sprite scaled onto the canvas the way the mod scales the GDI Light Infantry's (3.068 times, nearest pixel, at the same
place).


What it is
----------
The posable soldier the six GDI infantry are made from (inf.py), with the Mutant Hijacker's own sizes, gear and colours
(infunit.py), fitted to TS's own MHIJACK frames in TS's camera (silhouette and colour classes, TS's flash and blood left
out) and drawn the way the GDI infantry are.
- The look (your review, 8 Oct; the notes below are TS's sprite as the fit first read it, kept for the record):
  not bald and no hood - long dark brown hair over his crown, falling past his ears to his shoulders either side of
  his face and down his upper back (TS's dark down both sides of his face), his face clear between; the Light
  Infantry's shoulder plates in place of round pads (inf.py: short_hair, long_hair, lipads).
- His head: bald (TS's flesh tones on his crown, from behind too), an olive hood down round its back and sides.
- A long olive coat (TS's olive darks and greys) over his body and arms and down past his knees, its tails hanging
  round each leg, so they swing as he runs; house green shoulder pads (TS's only remap areas); his bare hands.
- Dark trousers, grey lower legs, dark boots.  He carries nothing.
- Standing: one pose fitted to the 8 standing frames together, then each facing's arms, hands and head to its own
  frame.  Overlap with TS's frames in TS's camera: 0.89.
- The run is one smooth loop: every joint follows a short smooth curve (a Fourier series) through the 6 steps, so
  step 5 runs into step 0 like any step into the next.  The loop is fitted to TS's 48 run frames together; each
  facing's arms, hands and head then get their own smooth loop on top, held close to the shared one.  Overlap
  0.65; the furthest any landmark (hands, head, feet) moves from one step to the next is 5.8 TS px.
- The crawl is a real prone crawl, as the GDI infantry's: flat and low on his front, up on his forearms with his head
  up, one forearm going forward with the opposite knee drawn up to the side while the other leg lies straight back, then
  the other pair, the legs pushing against the ground.  All 8 facings are fitted together to TS's crawl frames; one
  stroke drives every joint, so the loop runs on with nothing jumping back.  Overlap 0.63, landmarks at most 4.2 TS px a
  step.
- No fire or fire prone: he is unarmed; TS's frames there are a single pixel and the game never shows them,
  so they are empty.
- Lying down: the two in-betweens fitted to TS's frames on the way down, from the standing pose to the prone one (the
  crawl's first step), so standing, down and prone run as one movement (0.81); getting up is the same two
  poses backwards, as TS's get-up frames are its lie-down frames backwards.
- The idles and deaths: each frame fitted to its TS frame starting from the one before, then the whole run of poses
  relaxed together (every frame pulled towards the middle of its neighbours), so they move smoothly; the idles start
  from the standing pose and come back to it.  Each death is then fitted again from its last frame, lying on the
  ground, back to its first, so he falls the way TS's does.  Overlap: idles 0.90 and 0.93, deaths 0.72 and 0.73.
- Effects, frame by frame from TS's own pixels: the blood in TS's red (255,0,0), each red pixel drawn on the
  ground it covers in TS's view, so a pool stays put as the body falls on it.
Against TS's sprite scaled onto the canvas the silhouettes overlap by 0.70 (standing 0.79, run
0.59, crawl 0.60, fire 0.00): the scaled sprite is TS's own camera above, blown up, so this is
that difference scaled up with it (a soldier's limbs are a few TS pixels wide, so a pixel counts for a lot), plus the
32-degree camera.


Keep (from the hand-off README)
-------------------------------
- The 267 x 208 canvas; every frame of E1Sequence (292 frames, 85 unused included) in TS's order.
- The feet: on the GDI infantry's feet point; standing, the boots' lowest pixel is on canvas row 106-108
  by facing (the README: (133.5, 111), EA's Minigunner's).
- The size: the GDI infantry's scale (3.068 canvas px a TS px, the soldier drawn 8% bigger about the feet: 3.31), so he
  stands beside them as TS has him beside the Light Infantry, and as tall as EA's HD infantry (your note: "standard
  infantry should match the RA / TD inf for size"): standing he is 61-63 px from his feet to the top of his head by
  facing (the hand-off README: about 18 TS px, about 59 px at its 3.25).  standing-8-facings.png has EA's Thief beside
  him.
- The shadow baked in at alpha 128 (50% black, blurred), as the GDI infantry's.  TS's decoded sprite has no shadow
  frames, so it is the HD soldier's own, cast by the buildings' light.  In the deaths it draws in under him and fades
  as he goes down, as the GDI infantry's do (your note on them: "on the og's the shadow disappears as the unit falls"):
  with no TS shadow to read, how much it shows in each frame is how much shadow the fitted body casts under TS's own
  light (read off the GDI units' frames), against the standing frames (deathshadow.py; the lengths and strengths are
  in src/mhijack_shadow_w.json).
- House colour pure green on his shoulder pads; the -trim masks cover exactly those.



Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north, as the GDI infantry's.
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the units' camera fill (EA's HD
  infantry are lit from the front), as bright as the GDI infantry; each part as light as TS draws it under that light
  (infcalib.py), his skin on TS's own flesh ramp.
- House colour: exactly 0,214,0 x (1 + 1.1 grain) on his shoulder pads.


3D model (ts-mhijack-hd-3d/)
--------------------------
tsmhijack.glb   the soldier in vertex colours, every sequence as a glTF animation, the mod's camera
- Nodes: MutantHijacker > pelvis, belt, abdomen, chest, vest, head, hood, and left_/right_ thigh, coat_tail, shin, knee,
  boot, shoulder_pad, upper_arm, forearm, hand. Each part is one rigid solid, posed per frame by its node's translation
  and rotation.
- Animations, facing east (the 8-facing sequences use the east facing's frames; the idles and deaths play facing east
  too), at the game's speed (15 ticks a second); the looping ones end on their first frame again, so they loop without
  a seam:
    "stand"      frame 6
    "walk"       frames 44-49, 2 ticks a frame, loops
    "idle1"      frames 56-70, 2 ticks a frame
    "idle2"      frames 71-84, 2 ticks a frame
    "crawl"      frames 122-127, 2 ticks a frame, loops
    "death1"     frames 134-148, 2 ticks a frame
    "death2"     frames 149-163, 2 ticks a frame
    "lie_down"   frames 272-273, 2 ticks a frame
    "get_up"     frames 288-289, 3 ticks a frame
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (30.3 TS px, as the other TS units' models).
  Origin: the soldier's position on the ground.  He faces east (the mod's facing 6).
- Camera "camera_mod": orthographic, 32 degrees above the ground, looking north; it frames the 267 x 208 canvas
  exactly (checked by drawing the mesh through it over frame 6: overlap 0.919).
- The file passes Khronos's glTF validator: errors 0 warnings 0 infos 0 hints 0.
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- No TS shadow: Nod never made it into the mod, so its units have no in-mod frames with TS's shadow in them (the
  GDI infantry's deaths, crawl and prone were fitted to TS's shadow as well as its outline).  These are fitted to
  TS's outline and colours alone, with the ground holding the body down: wherever TS shows it down, its hips, chest,
  knees and feet lie on the ground (propped on its forearms when prone), and each death is fitted from its last
  frame, lying flat, back to its first.
- He carries nothing: TS's fire and fire-prone frames (164-259) are a single pixel each and the game never shows
  them (the hand-off README), so they are empty.
- His coat is one olive in HD, as light as TS's on average: TS mottles it with its olive darks and greys, which at
  TS's size reads as one worn cloth.
- The coat's tails hang round each thigh to past the knee, so they part as he strides, as TS's coat does in its run.
- TS draws both idles and both deaths facing south (their first frames match that standing frame); the hand-off
  README says west and east.  They're drawn as TS's frames are.
- Frame 85 (unused) is a copy of 84.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy, Pillow and cma.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included.  The scripts read the GDI hand-off's folder layout:
nodmirror.py lays the Nod hand-off out that way (TS's sprite, the sprite scaled onto the canvas, EA's reference
strips): NOD_HANDOFF=<the Nod hand-off> EA_UNITS=<RA + TD HD Units> TS_HANDOFF=<out> python3 nodmirror.py mhijack, then
the rest with TS_HANDOFF=<out>.
  inf.py                 the posable soldier (shape S, pose Q) as convex solids (his coat and hood: kit 'mhijack');
                         rc.py  the ray caster
  infunit.py             each unit's own data (the Mutant Hijacker: its kit, colour classes, sizes, colours)
  inffit.py              the fit's loss in TS's camera, and the shape + standing fit (mhijack_shape.json); infrefine.py
                         each facing's own arms, hands and head (mhijack_stand_frames.json); infcalib.py  the colours
                         read off TS's frames
  infcycle.py            the run as a smooth loop: the shared cycle (mhijack_walk_cyc.json), each facing's own loop
                         (mhijack_walk_faces.json) and every frame's pose (mhijack_walk_frames.json); infphase.py  each
                         facing's start step; gunpass.py  a weapon laid along TS's, frame by frame
  crawlbio.py            the crawl, a real prone crawl fitted to TS's crawl frames (mhijack_crawlfit.json,
                         mhijack_crawl_frames.json); crawlfit.py  every crawl frame
  infstatic.py, firepair.py   fire and fire prone (mhijack_fire_frames.json, mhijack_prone_fire_frames.json)
  infliedown.py          lying down and getting up;  infsmooth.py, deathfit2.py  the idles and deaths
  infrender.py           an HD frame;  infx.py  the flash;  infall.py  all 292 frames with flash and blood;
                         deathshadow.py  the deaths' shadows
  infexport.py           the .glb;  infpreview.py  the previews;  infreport.py  the numbers above
  infcheck.py, infmasks.py, checksheet.py, animsheet.py, cyclesheet.py, motion.py   the checks
  infpackage.py, nodreadme.py   this package (frames, previews, model, src, this README)
e.g.  python3 infall.py mhijack mhijack_shape.json out/          (every frame; or a list: out/ 8,9,10)
