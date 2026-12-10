Cyborg Commando (TS [CYC2], Nod) in HD for Tiberian Factions: TSCYC2
==============================================================

This version (10 Dec 2026: v6 run, v7 legs, v8 arm and feet) - from your play-test ("he shuffles", "skating"):
- The run's knees, ankle roll and lean are back. Two runs, both complete frame sets:
    frames/            IN BETWEEN: halfway to TS's fit - the swing knee to 73 degrees, ankles 0.75, lean 0.8
    frames-full-bend/  FULL BEND: the run exactly as fitted to TS's frames - knee to 113 degrees, full ankle roll, lean
  Only frames 8-79 (the run) differ between the two; use whichever folder you like as frames/.
  (The 8 Oct version had cut the knees to 0.28 of the fit, ankles to half, lean to 0.6.)
- His legs drop straight under him as TS's do: the hips were set 4.3 TS px apart against TS's 6.5, so the legs angled
  in from the feet to a narrow crotch. The hips are now as wide as TS's (the pelvis widened with them) and every pose
  re-solved so each foot stays exactly where it was (src/legfix.py): stride, steps and ground contact are unchanged.
  This is in every frame he stands on his legs; the legless crawl's stumps moved out with the hips.
- v8, both runs: his left (mechanical) arm carried 35 degrees further forward through the whole swing (it trailed
  behind him in every step), and his feet pointing straight along his heading (they were turned in up to 15 degrees):
  each leg turned at the hip, the knee coming round with it, every ankle kept where it was (src/footfix.py).
- Everything else as delivered: the same frames, frame order and canvas.
- At the game's speed (from your clip: about 40 TS px a cycle, 89 ms a step) neither run holds its planted foot dead
  still - the game carries him about 20 TS px a stride and he steps about 10, as TS's own sprite does.

frames/     tscyc2-0000.png ... tscyc2-0307.png: 308 frames on the infantry canvas (267 x 208), each
            with a -trim.png (white = house colour, antialiased), numbered as TS's own sequence (CyborgSequence,
            which the mod keeps):
              0-7      standing, one a facing; facings counter-clockwise from north (0 N, 1 NW, 2 W, 3 SW, 4 S, 5 SE,
                       6 E, 7 NE)
              8-79     the run: 9 steps a facing (frame = 8 + facing x 9 + step), 2 ticks a step, looping
              80-94    idle 1 (TS draws it facing north-west);  95-109  idle 2 (facing south-east)
              110-181  the crawl: a crippled cyborg (TS: no legs) dragging itself along on its arms, 9 steps a facing,
                       looping; its first step is the prone pose
              182-196  death 1 (facing south-west);  197-211  death 2 (facing north-east); each falls flat over its last
                       5 frames (TS's stay standing: see the calls)
              212-259  fire: 6 frames a facing, 1 tick a frame, the flash where TS has it
              260-307  fire prone, the same (legless, as the crawl)
            (no lying down or getting up in CyborgSequence)
previews/   run-8-facings.gif, crawl-8-facings.gif, fire-8-facings.gif, fire-prone-8-facings.gif
                                  every facing at once, TS's sprite above HD
            run-west.gif, run-south.gif, crawl-west.gif, crawl-south.gif, fire-west.gif, fire-south.gif
                                  TS's sprite | TS's sprite scaled onto the canvas | HD, at the game's speed
            idle-1.gif, idle-2.gif, death-1.gif, death-2.gif      the same for the one-facing sequences
            standing-8-facings.png    TS's sprite and HD, each facing
            masks.png                 the head close up in 8 facings: TS, scaled, HD
            animation-sheet.png, death-1-sheet.png, death-2-sheet.png, crawl-sheet.png, fire-sheet.png
                                  the frame-by-frame check sheets: each frame as the mod draws it now (TS's sprite
                                  scaled onto the canvas) beside HD
            shape-run.png, shape-crawl.png    TS's frames as colour classes beside the model's, in TS's own camera
            run-west-game-speed.gif, run-south-game-speed.gif
                                  TS | in between | full bend, each moving across the ground at the game's speed
            close-up.png              TS beside HD at 4x (north-west, south-west, south, east)
            full-bend/run-*.gif       the full-bend run's previews (the rest are the same as frames/)
frames-full-bend/  the full-bend run: all 308 frames (+ trims), as frames/ but for 8-79
ts-cyc2-hd-3d/   the 3D model in its own zip (ts-cyc2-hd-3d.zip) next to this folder
src/        the model, its fits, the renderer and the checks (see Rebuilding below)

Nod never had frames in the mod, so where the GDI infantry's previews show the mod's current frame, these show TS's
sprite scaled onto the canvas the way the mod scales the GDI Light Infantry's (3.068 times, nearest pixel, at the same
place).


What it is
----------
The posable soldier the six GDI infantry are made from (inf.py), with the Cyborg Commando's own sizes, gear and colours
(infunit.py), fitted to TS's own CYC2 frames in TS's camera (silhouette and colour classes, TS's flash and blood left
out) and drawn the way the GDI infantry are.
- The look (your makeover, 8 Oct, from the three Commando references - the C&C wiki painting, C&C Reborn's model,
  Tiberium Essence's; the notes below are TS's sprite as the fit first read it, kept for the record): a dark helmet,
  taller than wide, sunk into a high collar, a house-colour dome cap on its crown, a dark face with a T-shaped visor
  glowing TS's light grey, a thin antenna with a red lamp; huge rounded house shoulder armour (the cannon side's
  bigger) over dark plates; a dark gunmetal chest with house panels up its flanks and a grille of light chevron slats,
  a red lamp under it, segmented hoses over the collar; thin house ribs round a dark spine; a skeletal left arm with
  a piston and a three-clawed hand; the plasma cannon a squared housing round the right forearm with a lighter cowl,
  prongs either side of the muzzle and vent slots; slim armoured legs (your review: "too stocky"), small knee caps
  with house chevrons, thin shins with narrow greaves and a piston behind, slim clawed feet.  Polished metal sheen
  (infrender.SHINE) (inflook_cyc2.py, its colours infunit.MAT_CYC2_LOOK2).
- The walk (your review: "the legs stay straight(er)"): near-straight legs as TS draws them, knees bending about a
  quarter of the fit's, feet near flat (wrig/stiffwalk.py).
- The legless crawl: the Cyborg's, flat on his shadow, the cannon out ahead on the ground, the free arm dragging, fitted
  to TS's 9-step Commando crawl (wrig/crawlflat.py; checked frame by frame by wrig/crawlcheck.py).
- About 27 TS px tall (the hand-off README), lean and long-legged: a dark grey helmet with a light grey faceplate;
  house green over its shoulders, chest and belly (TS's darker remap greens); dark grey metal arms and legs, lighter
  grey shins.
- Its plasma cannon is built into its right forearm (6.2 TS px long, 3.6 thick: TS's dark barrel, held
  level ahead at its chest as it stands), a darker ring at the muzzle; its left arm is free.
- Crawling and firing prone it has no legs, as the Cyborg: TS draws a crippled cyborg dragging itself along on its
  arms.
- Standing: one pose fitted to the 8 standing frames together, then each facing's arms, plasma cannon and head to its
  own frame.  Overlap with TS's frames in TS's camera: 0.69.
- The run is one smooth loop: every joint follows a short smooth curve (a Fourier series) through the 9 steps, so step 8
  runs into step 0 like any step into the next.  The loop is fitted to TS's 72 run frames together; each facing's arms,
  plasma cannon and head then get their own smooth loop on top, held close to the shared one.  Overlap 0.58; the
  furthest any landmark (the cannon's muzzle and back end, the free hand, head, feet) moves from one step to the next is
  4.1 TS px.
- The crawl is legless, as TS's (a crippled cyborg drags itself along): flat on its front, its chest up a little,
  its head up, the free arm reaching ahead along the ground and pulling it on, the gun arm out ahead, worked forward a
  little with each pull.  Every joint follows one smooth loop, fitted to TS's crawl frames in all 8 facings together,
  then each facing's own turn of the head and shoulders.  Overlap 0.59, landmarks at most 5.8 TS px a step.
- Fire and fire prone: TS's own poses in each facing, fitted to its frames, the plasma cannon on TS's outline and its
  muzzle where TS's flash starts.  Overlap 0.66 and 0.60.
- The idles and deaths: each frame fitted to its TS frame starting from the one before, then the whole run relaxed
  together (every frame pulled towards the middle of its neighbours); the idles start from the standing pose and come
  back to it.  TS's deaths stay standing; over their last five frames it falls flat (see the calls).  Overlap: idles
  0.68 and 0.71, deaths 0.59 and 0.52.
- Effects, frame by frame from TS's own pixels: the flash (TS's yellows and reds, its shape kept, drawn
  smooth and hot) at the HD plasma cannon's muzzle, hidden where it stands in front of it; the blood in TS's red
  (255,0,0), each red pixel drawn on the ground it covers in TS's view, so a pool stays put as the body
  falls on it.
Against TS's sprite scaled onto the canvas the silhouettes overlap by 0.58 (standing 0.61, run
0.54, crawl 0.54, fire 0.59): the scaled sprite is TS's own camera above, blown up, so this is
that difference scaled up with it (a soldier's limbs are a few TS pixels wide, so a pixel counts for a lot), plus the
32-degree camera.


Keep (from the hand-off README)
-------------------------------
- The 267 x 208 canvas; every frame of CyborgSequence (308 frames) in TS's order.
- The feet: on the GDI infantry's feet point; standing, the boots' lowest pixel is on canvas row 107-114
  by facing (the README: (133.5, 111), EA's Minigunner's).
- The size: the GDI infantry's scale (3.068 canvas px a TS px, the soldier drawn 8% bigger about the feet: 3.31), so it
  stands beside them as TS has it beside the Light Infantry, and as tall as EA's HD infantry (your note: "standard
  infantry should match the RA / TD inf for size"): standing it is 83-94 px from its feet to the top of its head by
  facing (the hand-off README: about 27 TS px, about 88 px at its 3.25).  standing-8-facings.png has EA's Commando
  beside it.
- The shadow baked in at alpha 128 (50% black, blurred), as the GDI infantry's.  TS's decoded sprite has no shadow
  frames, so it is the HD soldier's own, cast by the buildings' light.  In the deaths it draws in under it and fades
  as it goes down, as the GDI infantry's do (your note on them: "on the og's the shadow disappears as the unit falls"):
  with no TS shadow to read, how much it shows in each frame is how much shadow the fitted body casts under TS's own
  light (read off the GDI units' frames), against the standing frames (deathshadow.py; the lengths and strengths are
  in src/cyc2_shadow_w.json).
- House colour pure green on its shoulder pads, chest and belly; the -trim masks cover exactly those.
- The bright yellow flash on the fire frames where TS has it, standing and prone, and nothing else in those
  frames as bright, so the muzzle can be measured from it.


Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north, as the GDI infantry's.
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the units' camera fill (EA's HD
  infantry are lit from the front), as bright as the GDI infantry; each part as light as TS draws it under that light
  (infcalib.py).
- House colour: exactly 0,214,0 x (1 + 1.1 grain) on its shoulder pads, chest and belly.


3D model (ts-cyc2-hd-3d/)
--------------------------
tscyc2.glb   the soldier in vertex colours, every sequence as a glTF animation, the mod's camera
- Nodes: CyborgCommando > pelvis, belt, abdomen, chest, vest, helmet, mask (its faceplate), jaw, gun (the plasma
  cannon), gun_muzzle, and left_/right_ thigh, shin, knee, boot, shoulder_pad, upper_arm, forearm, left_hand. Marker
  "muzzle": a marker on the cannon where the flash comes from. Each part is one rigid solid, posed per frame by its
  node's translation and rotation. In the crawl and fire prone its legs are scaled away as the frames have them: the
  shins, knees, boots and lights to nothing, the thighs to stumps (a scale channel on those nodes).
- Animations, facing east (the 8-facing sequences use the east facing's frames; the idles and deaths play facing east
  too), at the game's speed (15 ticks a second); the looping ones end on their first frame again, so they loop without
  a seam:
    "stand"      frame 6
    "walk"       frames 62-70, 2 ticks a frame, loops
    "idle1"      frames 80-94, 2 ticks a frame
    "idle2"      frames 95-109, 2 ticks a frame
    "crawl"      frames 164-172, 2 ticks a frame, loops
    "death1"     frames 182-196, 2 ticks a frame
    "death2"     frames 197-211, 2 ticks a frame
    "fire"       frames 248-253, 1 tick a frame, loops
    "prone_fire" frames 296-301, 1 tick a frame, loops
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (30.3 TS px, as the other TS units' models).
  Origin: the soldier's position on the ground.  It faces east (the mod's facing 6).
- Camera "camera_mod": orthographic, 32 degrees above the ground, looking north; it frames the 267 x 208 canvas
  exactly (checked by drawing the mesh through it over frame 6: overlap 0.892).
- The file passes Khronos's glTF validator: errors 0 warnings 0 infos 1 hints 0.
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- No TS shadow: Nod never made it into the mod, so its units have no in-mod frames with TS's shadow in them (the
  GDI infantry's ground poses were fitted to TS's shadow as well as its outline).  These are fitted to TS's outline
  and colours alone, with the ground holding the body down.
- TS's two deaths keep it standing to the end (electrocuted, blue-white arcs crackling over it; burst open on its
  chest), but the hand-off README asks for every death's last frame lying flat, the game's own corpse following it.
  So each death follows TS's frames up to its last five, and over those it goes down onto its back, falling faster
  as it goes (cyc2fall.py); TS's arcs and sparks go on over it as it falls.  Easy to change: without the fall it ends
  standing, as TS's does.
- TS's arcs are drawn as thin blue-white glowing lines where TS has them, frame by frame, moving with its chest; the
  burst in death 2 as the flash is drawn (TS's yellows, oranges and reds), on its chest.
- Its own sequence (CyborgSequence): 9 steps a facing walking and crawling, no lying down or getting up.
- Crawling it lies well behind where it stands, as TS draws it (8-14 TS px back, its cannon reaching back towards its
  position): the whole crawl is moved back along its facing, the same in every facing.
- Its plasma cannon is placed by TS's outline and colours alone.  The GDI pipeline's passes that lay the gun along
  TS's own find it as the longest straight run of the gun's colour, and TS draws its cannon the same dark grey as its
  metal limbs, so that run is a leg as often as the cannon.
- TS draws idle 1 facing north-west, idle 2 south-east, death 1 south-west and death 2 north-east (their first frames
  match those standing frames); the hand-off README says west and east for the idles.  They're drawn as TS's are.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy, Pillow and cma.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included.  The scripts read the GDI hand-off's folder layout:
nodmirror.py lays the Nod hand-off out that way (TS's sprite, the sprite scaled onto the canvas, EA's reference
strips): NOD_HANDOFF=<the Nod hand-off> EA_UNITS=<RA + TD HD Units> TS_HANDOFF=<out> python3 nodmirror.py cyc2, then
the rest with TS_HANDOFF=<out>.
  inf.py                 the posable soldier (shape S, pose Q) as convex solids (the cannon arm and legless crawl: kit
                         'cyc2');  rc.py  the ray caster
  infunit.py             each unit's own data (the Cyborg Commando: its kit, colour classes, sizes, colours)
  inffit.py              the fit's loss in TS's camera, and the shape + standing fit (cyc2_shape.json); infrefine.py
                         each facing's own arms, plasma cannon and head (cyc2_stand_frames.json); infcalib.py  the
                           colours
                         read off TS's frames
  infcycle.py            the run as a smooth loop: the shared cycle (cyc2_walk_cyc.json), each facing's own loop
                         (cyc2_walk_faces.json) and every frame's pose (cyc2_walk_frames.json); infphase.py  each
                         facing's start step; gunpass.py  a weapon laid along TS's, frame by frame
  crawlbio.py            the crawl, a real prone crawl fitted to TS's crawl frames (cyc2_crawlfit.json,
                         cyc2_crawl_frames.json); crawlfit.py  every crawl frame
  infstatic.py, firepair.py   fire and fire prone (cyc2_fire_frames.json, cyc2_prone_fire_frames.json)
  infliedown.py          lying down and getting up;  infsmooth.py, deathfit2.py  the idles and deaths
  infrender.py           an HD frame;  infx.py  the flash;  infall.py  all 292 frames with flash and blood;
                         deathshadow.py  the deaths' shadows
  infexport.py           the .glb;  infpreview.py  the previews;  infreport.py  the numbers above
  infcheck.py, infmasks.py, checksheet.py, animsheet.py, cyclesheet.py, motion.py   the checks
  infpackage.py, nodreadme.py   this package (frames, previews, model, src, this README)
  legfix.py              v7: the hips widened and every pose's hip/knee re-solved so the ankles stay put
  footfix.py             v8: the run's feet turned straight ahead and the left arm carried forward
  regen.py               v6: the run regenerated from the cycle at a chosen knee / ankle / lean strength
                         (cyc2_walk_frames.json = in between; cyc2_walk_frames_full_bend.json = full bend: copy it over
                         cyc2_walk_frames.json to render the full-bend run)
  movegif.py, grid8.py, sheet.py, footslip.py   the game-speed previews, 8-facing grids, still sheets, foot-slide numbers
  stlmake.py             the .stl from the .glb's standing pose
e.g.  python3 infall.py cyc2 cyc2_shape.json out/          (every frame; or a list: out/ 8,9,10)
