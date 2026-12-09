Tiberian Sun Nod SAM Site (NASAM; art NTSAM, NTSAMMK; its launcher GACTWR_D, the GDI Component Tower's SAM top)
rebuilt for Red Alert Remastered (HD).

VERSION 2 (11 Oct): the dome and its launcher centred on the triangular pad (your note: "almost good enough, just
centre the circular pad the turret sits on"; TS draws them 13 units north-west of that, toward the pad's north-west
corner). Both views. v1 is in out/v1/.

One 3D model fitted to TS's own sprites, rendered with the GDI buildings' renderer (hd.py): the same light, shadow
(baked in at ~75% black), outline, house colour and materials. The base fitted to NTSAM 0 in TS's camera at TS's size
(silhouette overlap 0.95). The launcher is the GDI SAM top's own model (gdi-sam-top: sam.py with sam-fit5.json, its
damage tdamage.py), drawn by that delivery's renderer made general (nsamlauncher.py), seated on the Nod base, now
centred on the pad (v1 sat it where TS's offsets put it: base and launcher together against TS's NTSAM 0 + GACTWR_D in
TS's camera, overlap 0.88 over 8 facings).

WHAT IT IS (read from TS's frames)
  - the pad: a flat triangular platform 13 units high, its top painted in amber and black hazard stripes (TS's amber
    and near-black: paint, not desert sand, so kept), its sides house green (TS shows the south-east one), a dark
    steel lip round its top; a small orange marker light on the middle of its front edge (TS's two orange pixels);
  - the dome: a squat dark steel dome in panels rising out of the middle of the pad (TS's NTSAMMK pushes it up through
    the pad), a ring of small dull-red lamps round its foot (TS's reddish pixels there), a bearing collar on its
    crown;
  - the launcher (the GDI SAM top): a low khaki missile box on trunnions, its launch face sloped back with two rows of
    four cells, a missile nose in each; the top falls to a short back with four vents; set back and to the left on the
    top, the green collar carrying the slotted radar plate; here on its own small khaki turntable with a steel bearing
    band, turning on the dome's crown.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. TS's way round.
             CANVAS 176x320: the walls' canvas, as the Component Tower and the walls: the cell at x 24-152, y 96-224,
             its ground centre at (88, 160). Everything, shadow included, stays inside it at every launcher facing, in
             both states: x 35-174, y 77-204 (the building alone x 35-165, y 118-202).
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per
             unit = TS's frame x3.77); the cell's ground centre at (120, 196). CANVAS 240x256 (the Laser Turret's).
             Optional.

COLOUR     Green = house colour, exactly the yard's green: the pad's sides and the launcher's collar under its radar
           plate. Every frame has a -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/sam-site-00, -01  healthy and damaged (TS's NTSAM 0 and 1; RA has no destroyed state), without the
      launcher. Damaged, as TS breaks it: a chunk knocked out of the pad's front edge left of the middle (broken
      concrete and steel showing, pieces of it fallen in front), a crack split up the green side to the right, the
      dome holed low on its front and chipped, two of its lamps smashed, soot round the breaks, cracks and scorch
      across the stripes, dust. Greys and browns only.
  launcher/sam-site-launcher-00..31  the launcher at the mod's 32 facings, counter-clockwise from north (00 north, 08
      west, 16 south, 24 east), drawn in place on the dome, for building-00.
  launcher/sam-site-launcher-damaged-00..31  the same, damaged (the GDI SAM top's damaged set: soot, scorch, cracks,
      chips knocked out of its edges; the green collar only darkened), for building-01.
      Each holds the launcher and its shadow: on the base as black at the darkening's alpha, on the ground only what
      the building frame's own shadow doesn't already cover; the dome hides the turntable's foot where it should. 64
      frames, within the 128 a set can hold. Facings as the GDI SAM top's (TS's facing f as it lands on screen,
      carried through the camera change: within 1.7 degrees of f x 11.25), the same world bearing in both views.
  build-up/sam-site-build-00..15  16 frames in NTSAMMK's order (TS has 8): the striped pad rises from the ground, a
      flat striped plate first as in TS (00-05), its marker light on once it is up (06); the dome pushes up out of its
      middle (07-12); the bearing collar (13); the lamps light (14). 15 is the finished building (exactly sam-site-00,
      no launcher: the launcher is drawn by its own layer once built).
  muzzle.txt, aim-points.json  the launch points per launcher frame (as the GDI SAM top's aim points: the launch
      face's middle, then its eight cells): canvas px on both views and leptons from the cell's centre; the launcher's
      pivot (-18, 0, 60 leptons east, south, up).
  DRAW ORDER: the building, then the launcher frame for the state (healthy or damaged).

previews/  the site on its own (launcher east); both states next to TS's (NTSAM with GACTWR_D at TS's offset); next to
           the GDI Construction Yard, Power Plant, Component Tower and a Nod wall run (RA grid); the house colour next
           to the yard's; the build-up as a strip and a GIF against NTSAMMK; the launcher turning over both states
           against TS's (healthy and damaged GIFs); launcher-32-facings.png and launcher-damaged-32-facings.png (all
           32 over the building, the launch points marked); launcher-vs-gdi-sam-top.png (the same launcher on the GDI
           tower, as that delivery drew it, and here); ts-camera-check.png (TS's sprites against the model in TS's
           camera at TS's size).

src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the
           views. nsam.py the model (the pad, the dome, the build-up), nsammat.py the materials, nsamdamage.py the
           damage, nsambuild.py the build-up, nsamrender.py the views, nsamlauncher.py the launcher (with
           gdi-sam-top/, the GDI SAM top's model and damage code as delivered).
           python3 nsamfinal.py states|launcher|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nsamexport.py                                    the 3D model
3D         ts-nod-sam-site-hd-3d/ (zipped on its own): sam-site.glb, see its README.

JUDGEMENT CALLS (each easy to change)
  - The dome and launcher centred on the pad (your note), 2 units west of the triangle's centre: the launcher's shadow
    then just reaches the canvas's east edge when it faces west (8-14), where its faint tip (about a tenth of the
    shadow's strength) fades out at the edge, as the Laser Fence's mast shadow does (nsam.py P['dome']['c']).
  - The launcher at x 0.90 of the GDI SAM top and the dome 17 units high instead of TS's 24, so the launcher and its
    shadow stay on the walls' canvas (it can't grow for a 1x1 defence); at full size its shadow ran about 16 px past
    the canvas's east edge (nsam.py P['launcher'], P['dome']).
  - The stripes: TS's 48 px sprite can't tell two stripe directions apart (both alias to the same pixels): the one
    that reads as diagonal hazard striping on the RA grid (bands running north-north-east, 17 units apart), TS's amber
    a little wider than its black.
  - The launcher's house colour is (0, 214, 0) x (1 + 1.1 grain), as on every Nod building here (the GDI SAM top uses
    0.5 grain).
  - Its own small turntable (the fitted one, x 0.90) instead of the big plug that fills the tower's ring.
  - The bearing collar on the dome's crown (hidden under the launcher in TS) and the lamps round its foot.
  - Not turned: TS's way round; the pad's long green side faces south-east, so the RA camera sees it from the front.
