Tiberian Sun Nod Laser Fence (NAPOST, the post: art NTPOST, NTPOSTMK, NTPOST_A, NTPOST_B; NAFNCE, the section
between posts: art NTFNCE) rebuilt for Red Alert Remastered (HD).

VERSION 2 (12 Oct): the GDI quality pass (plated, bolted steel; the hazard paint worn back at its edges; ringed armour
plates and bolts on the dome; soot and rain streaks; grime at the feet; the head's ring a soft lamp) and, your pick D,
the buildings' 32 degree RA camera instead of the walls' near-overhead view ("looks like I'm viewing it birdseye"). v1
is in out/v1/.

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, materials,
~75% baked shadow and outline. The post fitted to NTPOST 0 in TS's camera (silhouette overlap 0.74, TS's sand left
out; its masts are too thin to count). The beams and the post's crackle are light: drawn over the frames
(nfencefx.py), no shadow.

WHAT IT IS (read from TS's frames)
  - the post: a plus-shaped steel plate, its four arms to the cell's edges painted in house-green and black hazard
    stripes (TS's tan between the arms is sand, left out); a squat dark dome in its middle; a column out of the dome,
    ribbed, then a bulbous head with a dark slot down its front and a bright white ring round it, two prongs on top
    (north-east and south-west, as TS draws them side by side); four masts at the arms' ends, the beam emitters, dark
    collars at the beams' heights;
  - the section: a low steel floor strip along the run, house-green rungs between light rails, and three red beams
    over it at the masts' collars (26, 44 and 63 units up), with yellow-white end glows where a post's mast takes
    them.

VIEWS
  ra-grid/   The post and the east-west sections through the buildings' RA camera (as the Laser Turret, the SAM Site
             and the Obelisk): orthographic, 32 degrees above the ground, looking north. East-west runs join edge to
             edge (the ground isn't foreshortened across). The north-south sections are that view stretched
             north-south so they bridge the posts on RA's square grid: the strip by 1.470 (it reaches the posts' plate
             ends), the beams by 1.366 (they meet the posts' masts where the posts draw them); heights as the 32
             degree camera's (cos 32 = 0.848 px per unit). CANVAS 176x320: the walls' canvas, the cell's ground centre
             at (88, 160). Everything stays inside it: x 3-173, y 2-262 (the north-south beams' top end glow fades out
             over the canvas's top 7 rows).
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per
             unit = TS's frame x3.77); the cell's ground centre at (104, 184). CANVAS 256x256. These tile on TS's
             diamond grid (a cell east = +96, +48 px), not on RA's square one. Optional.

COLOUR     Green = house colour, exactly the yard's green: the plate's hazard stripes and the strip's rungs. Every
           frame has a -trim.png (white = house colour, antialiased; the light frames' are black).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/laser-post-00, -01  the post, healthy and damaged (TS's NTPOST 0 and 1; RA has no destroyed state).
      Damaged: the west mast snapped halfway (its top lying on the plate), a hole in the dome's south-west side, a
      bite out of the head and a gap in its white ring, soot, cracks, the hazard paint chipped. Greys and browns only.
  A-crackle/laser-post-A-00..23  NTPOST_A, played while the post has power, TS's 24 frames: 00-11 over building-00, an
      arc jumping between the prongs and a blue ring climbing the column's ribs (01-05); 12-23 over building-01, only
      sparks flicking at the prongs and once down the column (TS's damaged half).
  B-sparks/laser-post-B-00..27  NTPOST_B, played with A (14 frames): sparks at the four masts' tips (01-04), then
      faint glints; 00-13 over building-00, 14-27 over building-01 (no spark on the snapped mast).
  build-up/laser-post-build-00..12  13 frames in NTPOSTMK's order (TS has 12, one each): the plate in its hazard paint
      (00); the dome rises out of it (01-03); the masts grow at the arms' ends (03-09); the column telescopes up out
      of the dome with the head and ring on top, the prongs last (04-11). 12 is the finished post (exactly
      building-00).
  fence/laser-fence-00..15  the section, its own 1x1 piece between posts, in NTFNCE's order: 00-03 an east-west
      section with its beams (end glows: none, at the west end, at the east end, both), 04-07 a north-south one (none,
      south, north, both): put a glow on each end that meets a post. 08 the east-west strip with the beams off, 09-11
      damaged (holed with its pieces round it; cracked and scuffed, two rungs dark; broken up), 12 north-south, 13-15
      damaged. Seen from the RA camera a north-south fence is edge-on, so its three beams lie on one line (as a
      north-south wall's faces do).
  DRAW ORDER: the post, then A-crackle and B-sparks for its state; sections as walls are drawn.

previews/  the post on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant, Component
           Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip and a GIF
           against NTPOSTMK; the crackle (A and B) over both states against TS's; fence-sections-vs-original.png (TS's
           16 NTFNCE frames | HD TS angle | HD RA grid); fence-runs-ra-grid.png (posts and sections in lines and an L,
           beams on and off, damaged, next to a Nod wall run).

src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the
           views. nfence.py the model (the post and the strip), nfencemat.py the materials, nfencedamage.py the
           damage, nfencebuild.py the build-up, nfencefx.py the light (beams, crackle, sparks), nfencerender.py the
           views (FENCE_CAM: 'hybrid' as delivered; 'wall' gives v1's walls' view).
           python3 nfencefinal.py states|anim|fence|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nfenceexport.py                                       the 3D model
3D         ts-nod-laser-fence-hd-3d/ (zipped on its own): laser-fence.glb, see its README.

JUDGEMENT CALLS (each easy to change)
  - The post (and the beams with it) at 0.85 of TS's heights, as v1.
  - Your D: the posts drawn as the other Nod defences are; beside a Nod wall (still the walls' view) the two are drawn
    at different angles. The north-south sections are stretched to join (a true 32 degree view foreshortens the ground
    and would leave gaps on RA's square grid).
  - The masts on the arms' centre lines, so the beams run straight from post to post (TS staggers them a little to
    show all four in its view); in the TS-angle view two of them stand one behind the other.
  - The beams red, the crackle blue-white, as TS's (light, not house colour); the end glows reach the mast of the post
    next door, 8 units into its cell.
  - The head's dark slot faces south, toward the RA camera (TS's faces its own camera, south-east); the white ring
    goes all the way round the head (TS's frame shows only its front half).
  - TS's tan round the plate is sand by your note: left out.
