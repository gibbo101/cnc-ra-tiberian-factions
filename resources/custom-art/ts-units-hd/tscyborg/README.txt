Cyborg (TS [CYBORG], Nod) in HD for Tiberian Factions: TSCYBORG
==============================================================

This version (v6, 10 Dec 2026) - from your play-test ("a scurry"):
- The run: a longer, heavier stride. The feet spread about twice as far, and the foot carrying his weight stays planted
  (it slid the whole distance he travelled before; now about 2 canvas px a step). Same 6 steps at the same timing.
  Built by placing the feet on the ground and solving the legs to reach them (src/walkik.py: stride 38.4 TS px a
  cycle, from your clip, stance 0.45 of the cycle).
- His head faces the way his body is heading in every pose (it was about 45 degrees off: facing south he looked
  south-west) - standing, run, fire, fire prone, idles and deaths (src/headfix.py).
- The eye lamp is bigger and brighter, with a red glow on the face that reads at game size.
- Everything else as delivered: the same frames, frame order and canvas.

frames/     tscyborg-0000.png ... tscyborg-0291.png: 292 frames on the infantry canvas (267 x 208), each
            with a -trim.png (white = house colour, antialiased), numbered as TS's own sequence (E1Sequence, which
            the mod keeps):
              0-7      standing, one a facing; facings counter-clockwise from north (0 N, 1 NW, 2 W, 3 SW, 4 S, 5 SE,
                       6 E, 7 NE)
              8-55     the run: 6 steps a facing (frame = 8 + facing x 6 + step), 2 ticks a step, looping
              56-70    idle 1 (TS draws it facing south-west);  71-84  idle 2 (facing south-east);  85 (unused) = 84
              86-133   the crawl: a crippled cyborg (TS: no legs) dragging itself along on its arms, 6 steps a facing,
                       looping; its first step is the prone pose
              134-148  death 1 (facing south-west);  149-163  death 2 (facing south-east); it bursts apart in both, the
                       pieces lying on the ground at the end
              164-211  fire: 6 frames a facing, 1 tick a frame, the flash where TS has it
              212-259  fire prone, the same (legless, as the crawl)
              260-275  lying down and 276-291 getting up: empty, as TS's are (a single stray pixel each)
previews/   run-8-facings.gif, crawl-8-facings.gif, fire-8-facings.gif, fire-prone-8-facings.gif
                                  every facing at once, TS's sprite above HD
            run-west.gif, run-south.gif, crawl-west.gif, crawl-south.gif, fire-west.gif, fire-south.gif
                                  TS's sprite | TS's sprite scaled onto the canvas | HD, at the game's speed
            idle-1.gif, idle-2.gif, death-1.gif, death-2.gif      the same for the one-facing sequences
            standing-8-facings.png    TS's sprite and HD, each facing
            animation-sheet.png, death-1-sheet.png, death-2-sheet.png, crawl-sheet.png, fire-sheet.png
                                  the frame-by-frame check sheets: each frame as the mod draws it now (TS's sprite
                                  scaled onto the canvas) beside HD
            shape-run.png, shape-crawl.png    TS's frames as colour classes beside the model's, in TS's own camera
            run-west-game-speed.gif, run-south-game-speed.gif
                                  TS beside HD, each moving across the ground at the game's speed
            head-eye-lamp.png         the head and eye lamp close up
ts-cyborg-hd-3d/   the 3D model in its own zip (ts-cyborg-hd-3d.zip) next to this folder
src/        the model, its fits, the renderer and the checks (see Rebuilding below)

Nod never had frames in the mod, so where the GDI infantry's previews show the mod's current frame, these show TS's
sprite scaled onto the canvas the way the mod scales the GDI Light Infantry's (3.068 times, nearest pixel, at the same
place).


What it is
----------
The posable soldier the six GDI infantry are made from (inf.py), with the Cyborg's own sizes, gear and colours
(infunit.py), fitted to TS's own CYBORG frames in TS's camera (silhouette and colour classes, TS's flash and blood left
out) and drawn the way the GDI infantry are.
- The look (your makeover, 8 Oct, from the two Cyborg cutscene stills; the notes below are TS's sprite as the fit
  first read it, kept for the record): his bald head with a cybernetic eyepiece across his eyes, its lamp glowing red;
  big layered shoulder armour, upper chest and thighs in house colour (TS's green areas); hoses from his collar down
  his chest to his hips and from the back of his skull into his collar; a ringed grey belly; dark mechanical upper arms
  with pistons, heavy grey gauntlets, the gun in his right forearm with a dark shroud; near-white knee caps with TS's
  red lights, dark mechanical shins behind grey greaves with a piston down the back, heavy feet with toe plates; a
  power unit with two exhausts on his back.  The metal TS's light grey with near-white highlights and darker gaps (a
  polished sheen: infrender.SHINE) (inflook_cyborg.py, its colours infunit.MAT_CYB_LOOK2).
- The legless crawl (your review: "flat to the ground using 1 arm to drag himself and gun arm ready to shoot"): face
  down on his shadow, the stumps straight back, the head up a little; the gun arm straight out ahead along the ground;
  the free arm reaching out, planting and dragging him forward, then coming back over low.  The hands are placed on
  the ground (the arms solved to reach them), the elbows kept off the floor; how far the arms reach and the head's
  lift fitted to TS's 48 crawl outlines (wrig/crawlflat.py; checked frame by frame by wrig/crawlcheck.py).
- A third bigger than the soldiers all over (TS: 26-29 px tall to their 20), heavier built: a bone-pale skull with
  a dark face; a house green armour plate over its chest and back and big green shoulder pads, a grey plate on its
  chest's front, a dark waist; grey metal arms; house green thighs, grey metal shins, dark feet; TS's red lights at its
  knees and ankles, drawn glowing red.
- Its gun is built into its right forearm (TS: a grey barrel out past the elbow where the hand would be, 4.2 TS px
  long, 2.0 thick), a dark ring at its muzzle; its left arm is free.
- Crawling and firing prone it has no legs: TS draws a crippled cyborg dragging itself along on its arms (TS's crawl
  frames are a torso and arms, no legs), so the HD one has only stumps of its thighs there.
- Standing: one pose fitted to the 8 standing frames together, then each facing's arms, gun arm and head to its own
  frame.  Overlap with TS's frames in TS's camera: 0.80.
- The run is one smooth loop: every joint follows a short smooth curve (a Fourier series) through the 6 steps, so step 5
  runs into step 0 like any step into the next.  The loop is fitted to TS's 48 run frames together; each facing's arms,
  gun arm and head then get their own smooth loop on top, held close to the shared one.  Overlap 0.69; the furthest any
  landmark (the gun's muzzle and back end, the free hand, head, feet) moves from one step to the next is 9.1 TS px.
- The crawl is legless, as TS's (a crippled cyborg drags itself along): flat on its front, its chest up a little,
  its head up, the free arm reaching ahead along the ground and pulling it on, the gun arm out ahead, worked forward a
  little with each pull.  Every joint follows one smooth loop, fitted to TS's crawl frames in all 8 facings together,
  then each facing's own turn of the head and shoulders.  Overlap 0.61, landmarks at most 3.8 TS px a step.
- Fire and fire prone: TS's own poses in each facing, fitted to its frames, the gun arm on TS's outline and its
  muzzle where TS's flash starts.  Overlap 0.78 and 0.65.
- Lying down and getting up: empty, as TS's are (a single stray pixel each).
- The idles: each frame fitted to its TS frame starting from the one before, then the whole run relaxed together
  (every frame pulled towards the middle of its neighbours), starting from the standing pose and coming back to it.
- The deaths: it bursts apart, as TS's does - its body as rigid pieces (the gun arm, the free arm, the head, the torso,
  each leg, the hips), each frame fitted to TS's from the one before carried on at the speed the pieces had; no piece
  under the ground, and every piece lying on it once TS has them all down (see the calls).  Overlap: idles 0.88 and
  0.81, deaths 0.40 and 0.33.
- Effects, frame by frame from TS's own pixels: the flash (TS's yellows and reds, its shape kept, drawn
  smooth and hot) at the HD gun arm's muzzle, hidden where it stands in front of it; the blood in TS's red
  (255,0,0), each red pixel drawn on the ground it covers in TS's view, so a pool stays put as the body
  falls on it.
Against TS's sprite scaled onto the canvas the silhouettes overlap by 0.64 (standing 0.74, run
0.66, crawl 0.58, fire 0.74): the scaled sprite is TS's own camera above, blown up, so this is
that difference scaled up with it (a soldier's limbs are a few TS pixels wide, so a pixel counts for a lot), plus the
32-degree camera.


Keep (from the hand-off README)
-------------------------------
- The 267 x 208 canvas; every frame of E1Sequence (292 frames, 85 unused included) in TS's order.
- The feet: on the GDI infantry's feet point; standing, the boots' lowest pixel is on canvas row 105-114
  by facing (the README: (133.5, 111), EA's Minigunner's).
- The size: the GDI infantry's scale (3.068 canvas px a TS px, the soldier drawn 8% bigger about the feet: 3.31), so it
  stands beside them as TS has it beside the Light Infantry, and as tall as EA's HD infantry (your note: "standard
  infantry should match the RA / TD inf for size"): standing it is 82-91 px from its feet to the top of its head by
  facing (the hand-off README: 26-29 TS px, about 85-94 px at its 3.25).  standing-8-facings.png has EA's TD Minigunner
  beside it.
- The shadow baked in at alpha 128 (50% black, blurred), as the GDI infantry's.  TS's decoded sprite has no shadow
  frames, so it is the HD soldier's own, cast by the buildings' light.  In the deaths it draws in under it and fades
  as it goes down, as the GDI infantry's do (your note on them: "on the og's the shadow disappears as the unit falls"):
  with no TS shadow to read, how much it shows in each frame is how much shadow the fitted body casts under TS's own
  light (read off the GDI units' frames), against the standing frames (deathshadow.py; the lengths and strengths are
  in src/cyborg_shadow_w.json).
- House colour pure green on its chest and back plate, its shoulder pads and its thighs; the -trim masks cover exactly
  those.
- The bright yellow flash on the fire frames where TS has it, standing and prone, and nothing else in those
  frames as bright, so the muzzle can be measured from it.


Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north, as the GDI infantry's.
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the units' camera fill (EA's HD
  infantry are lit from the front), as bright as the GDI infantry; each part as light as TS draws it under that light
  (infcalib.py).
- House colour: exactly 0,214,0 x (1 + 1.1 grain) on its chest and back plate, its shoulder pads and its thighs.


3D model (ts-cyborg-hd-3d/)
--------------------------
tscyborg.glb   the soldier in vertex colours, every sequence as a glTF animation, the mod's camera
- Nodes: Cyborg > pelvis, belt, abdomen, chest, vest, helmet (its skull), mask (its face), jaw, gun, gun_muzzle,
  and left_/right_ thigh, shin, knee, boot, knee_light, ankle_light, shoulder_pad, upper_arm, forearm,
  left_hand.
  Marker "muzzle": a marker on the gun where the flash comes from.
  Each part is one rigid solid, posed per frame by its node's translation and rotation.
  In the crawl and fire prone its legs are scaled away as the frames have them: the shins, knees, boots and
  lights to nothing, the thighs to stumps (a scale channel on those nodes).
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
    "fire"       frames 200-205, 1 tick a frame, loops
    "prone_fire" frames 248-253, 1 tick a frame, loops
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (30.3 TS px, as the other TS units' models).
  Origin: the soldier's position on the ground.  It faces east (the mod's facing 6).
- Camera "camera_mod": orthographic, 32 degrees above the ground, looking north; it frames the 267 x 208 canvas
  exactly (checked by drawing the mesh through it over frame 6: overlap 0.933).
- The file passes Khronos's glTF validator: errors 0 warnings 0 infos 1 hints 0.
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- No TS shadow: Nod never made it into the mod, so its units have no in-mod frames with TS's shadow in them (the
  GDI infantry's ground poses were fitted to TS's shadow as well as its outline).  These are fitted to TS's outline
  and colours alone, with the ground holding the body down.
- Its deaths are TS's: it bursts apart.  Its arms fly off either side, its head pops up, its torso bursts into
  TS's red and its legs fold where it stood; the pieces come down and lie there.  The body is cut into pieces (the gun
  arm, the free arm, the head, the torso, each leg, the hips), each a rigid piece with its own motion, fitted frame by
  frame to TS's death frames, each frame from the one before carried on at the speed the pieces had; no piece goes
  under the ground and, once TS has them all down, every piece lies on it.  The torso shrinks away as TS's turns to
  red (cybdeath.py).
- Its crawl and fire prone are legless, as TS's: the arms pull it along, the gun arm out ahead.
- Its gun arm is placed by TS's outline and colours alone.  The GDI pipeline's passes that lay the gun along TS's own
  find it as the longest straight run of the gun's colour, and TS draws its gun the same grey as its metal limbs, so
  that run is a leg as often as the gun.
- Its lying down and getting up (260-291) are empty: TS's are a single stray pixel each (the hand-off README: leave
  them empty).  TS's optional frames past 291 (a burning death, being blown apart, running on fire) are not made.
- TS draws idle 1 and death 1 facing south-west, idle 2 and death 2 facing south-east (their first frames match those
  standing frames); the hand-off README says west and east.  They're drawn as TS's frames are.
- Frame 85 (unused) is a copy of 84.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy, Pillow and cma.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included.  The scripts read the GDI hand-off's folder layout:
nodmirror.py lays the Nod hand-off out that way (TS's sprite, the sprite scaled onto the canvas, EA's reference
strips): NOD_HANDOFF=<the Nod hand-off> EA_UNITS=<RA + TD HD Units> TS_HANDOFF=<out> python3 nodmirror.py cyborg, then
the rest with TS_HANDOFF=<out>.
  inf.py                 the posable soldier (shape S, pose Q) as convex solids (the gun arm, red lights, legless crawl
                         and bursting: kit 'cyborg');  rc.py  the ray caster
  infunit.py             each unit's own data (the Cyborg: its kit, colour classes, sizes, colours)
  inffit.py              the fit's loss in TS's camera, and the shape + standing fit (cyborg_shape.json); infrefine.py
                         each facing's own arms, gun arm and head (cyborg_stand_frames.json); infcalib.py  the colours
                         read off TS's frames
  infcycle.py            the run as a smooth loop: the shared cycle (cyborg_walk_cyc.json), each facing's own loop
                         (cyborg_walk_faces.json) and every frame's pose (cyborg_walk_frames.json); infphase.py  each
                         facing's start step; gunpass.py  a weapon laid along TS's, frame by frame
  crawlbio.py            the crawl, a real prone crawl fitted to TS's crawl frames (cyborg_crawlfit.json,
                         cyborg_crawl_frames.json); crawlfit.py  every crawl frame
  infstatic.py, firepair.py   fire and fire prone (cyborg_fire_frames.json, cyborg_prone_fire_frames.json)
  infliedown.py          lying down and getting up;  infsmooth.py, deathfit2.py  the idles and deaths
  infrender.py           an HD frame;  infx.py  the flash;  infall.py  all 292 frames with flash and blood;
                         deathshadow.py  the deaths' shadows
  infexport.py           the .glb;  infpreview.py  the previews;  infreport.py  the numbers above
  infcheck.py, infmasks.py, checksheet.py, animsheet.py, cyclesheet.py, motion.py   the checks
  infpackage.py, nodreadme.py   this package (frames, previews, model, src, this README)
  walkik.py              v6: the run with planted feet (feet placed on the ground, the legs solved to reach them)
  headfix.py             v6: the head turned to face the heading
  movegif.py, grid8.py, sheet.py, footslip.py   the game-speed previews, 8-facing grids, still sheets, foot-slide numbers
  stlmake.py             the .stl from the .glb's standing pose
e.g.  python3 infall.py cyborg cyborg_shape.json out/          (every frame; or a list: out/ 8,9,10)
