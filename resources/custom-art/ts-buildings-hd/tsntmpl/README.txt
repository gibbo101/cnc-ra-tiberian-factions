Tiberian Sun Nod Temple of Nod (NATMPL; art NTTMPL, NTTMPLMK, NTTMPL_A) rebuilt for Red Alert Remastered (HD).

VERSION 4 (13 Oct): rebuilt from scratch with you. The body is Allen's free 3D rebuild of TS's temple ("I don't care
what you do with the model and/or texture"; Command & Conquer Customs), placed by fitting it to NTTMPL 0 in TS's
camera and edited toward TS's sprite: his spire and cap taken off and our own launch tube put on (the temple's tail is
a missile launch tube: upright, ringed, an open muzzle), our own faceted head round its foot with spikes, bold
house-colour bands along every layer's edge, the eyes as house rings, two house straps over the tube's foot. Turned on
the RA grid so its mouth (its front) faces south, as you asked.

Rendered with the GDI buildings' renderer (hd.py): the same light, shadow (baked in at ~75% black), outline and house
colour as the Construction Yard; the glossy black plates take the same sheen as the Montauk's hull (a highlight from
the scene's own light, no extra lights). Silhouette overlap with NTTMPL 0 in TS's camera 0.84 (the tube 0.90, the head
0.88).

WHAT IT IS
  - the body: a wide, low shell of glossy black plates stepping down in layers from the back to the front, its wings
    ending in curved claws at the sides, panel seams across the plates; every layer's edge a bold house-colour band
    (TS's three arcs and the bars across its top); an eye on each wing (a house ring and dot round a dark socket in a
    house frame);
  - the front: the layers come down over a dome with an arched, ribbed mouth under it, a house block over the mouth;
  - the tail: a black launch tube rising from the back to 259 units, ringed, two arched house straps over its foot, an
    open muzzle with a chrome lip; a slot under the muzzle where NTTMPL_A's scanner runs; a faceted pale stone head
    round its foot with spikes pointing back.

SCANNER (NTTMPL_A's slot, middle)
  RA grid (284.3, 164.2) on the 576 x 704 canvas; TS angle (265.5, 202.9) on the 756 x 634 canvas (pixel-edge
  coordinates).

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. TURNED a quarter
             from TS's way round so the mouth (the front) faces south, to the camera: TS's 4x3 foundation becomes a
             3x4 plot (384 x 512 px), centred, the foundation's south edge on the plot's: the plot at x 96-480, y
             96-608. CANVAS 576x704: grown 96 px each side and 96 px top and bottom for the wings, the tube and the
             shadow. Everything, shadow included, stays inside it: x 67-534, y 123-625.
             Then turned 25 degrees further, the mouth towards the south-east (as the Construction Yard is turned,
             not straight on), with the Nod logo on both wing plates (the plate house, its raised rim and the scorpion dark; the
             west wing's emblem turned 90 degrees clockwise, the east wing's counter-clockwise), re-rendered with
             this package's renderer (TMPL_TURN=25, TMPL_LOGO=scripts/tab_emblems/tsnod.png, TMPL_LOGO_ROT=-1,-1).
  ts-angle/  TS's own camera (30 degrees, looking north-west), TS's way round (the mouth east, as TS draws it), at the
             RA view's scale (1 px per unit = TS's frame x3.77, TS px (0, 0) at canvas (16, 0)): CANVAS 756x634. These
             tile on TS's diamond grid, not on RA's square one. Optional.

COLOUR     Green = house colour, exactly the yard's green: the bands along the layers' edges, the eyes, the block over
           the mouth, the straps on the tube. Every frame has a -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/temple-00, -01  healthy and damaged (TS's NTTMPL 0 and 1; RA has no destroyed state). Damaged, as TS breaks
      it, on the side TS shows: the eye torn out of its wing, a bite out of the head beside the tube, a hole in the
      front dome by the mouth, a hole in the top, the front claw's tip broken off (in pieces on the ground); soot
      round the breaks, scorch and cracks, rubble. Greys and browns only (the house colour only darkened).
  A-scanner/temple-A-00..31  NTTMPL_A, played while it has power: TS's blue-white light scanning back and forth along
      the slot under the launch tube's muzzle (left to right, dim at the end, and back), 16 frames: 00-15 for
      building-00, 16-31 for building-01 (it flickers). Each frame holds only the pixels it changes on its state's
      frame (08 and some damaged ones change nothing).
  build-up/temple-build-00..17  18 frames in NTTMPLMK's order (TS has 17, one each): the tube's muzzle low over the
      ground from the first frame, the tube telescoping up under it all through, as TS's spire; the shell coming up
      from the front (the mouth first) and sweeping back, rising (00-09); the head rising round the tube's foot
      (09-12); the house colour on with the last plates (10-). 17 is the finished temple (exactly temple-00).
  DRAW ORDER: the building, then A-scanner (looping while powered).

previews/  the temple on its own; both states next to TS's; next to the GDI Construction Yard, Power Plant, Component
           Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip and a GIF
           against NTTMPLMK; the scanner playing over both states against TS's NTTMPL_A.

src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the
           views. tmplmesh.py rasterises Allen's mesh (TS_NATMPL.obj, included) with our edits, ntmpl4.py the model
           (the mesh placed, our tube and head, the damage cuts, the build-up), ntmpl4mat.py the materials and the
           scanner's light, ntmpl4damage.py the damage, ntmpl4build.py the build-up, ntmpl4anim.py the scanner's
           timing, ntmplrender.py the views. Set TMPL_MODEL=ntmpl4 RA_HEAD=96 (and tmplmesh.SRC to the .obj's path).
           python3 ntmplfinal.py states|animwin|build ra|iso [ss]   the frames (ss 4 on the RA grid, 3 at TS's angle;
                                                                   states first)
           python3 ntmpl4export.py                               the 3D model
3D         ts-nod-temple-of-nod-hd-3d/ (zipped on its own): temple.glb, see its README.

JUDGEMENT CALLS (each easy to change)
  - Built on Allen's rebuild (your pick: "use the model and add/remove bits to move it closer to the sprite"); his
    spire is replaced by our launch tube, and our head fills TS's grey head at the back.
  - Turned on the RA grid so the mouth faces south (your note), so the foundation there is 3 wide by 4 deep; the
    TS-angle frames stay TS's way round.
  - The colour scheme is glossy black with pale stone (your pick over a TS-matched grey); house colour on every layer
    edge, bolder than TS's thin lines, to read at RA's scale.
  - The lighting is the shared renderer's only, with the Montauk's sheen on the black (your note).
  - TS's tan specks along the foot are sand: left out.
