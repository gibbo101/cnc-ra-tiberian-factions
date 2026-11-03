Tiberian Sun Nod Laser Turret (NALASR; art NTLASR, NTLASRMK; its gun TS's LASER.VXL) rebuilt for Red Alert
Remastered (HD).

VERSION 2 (10 Oct): rebuilt on Westwood's cinematics (your call: "follow the FMV version of the laser turret rather
than the sprite"; your references: the FMV stills, TS's cameo and in-game screenshots). Rendered with the GDI buildings'
renderer (hd.py) to their standard: the same light, baked shadow, outline, house colour; plated, bolted, weathered.
Both views: the RA grid and TS's angle. v1 (the leaning claw read off TS's 48 px sprite) is in out/v1/.

WHAT IT IS (the FMV turret)
  - the pedestal: a low dark steel plinth bolted round its rim, a gunmetal drum in vertical panels with a silver band
    near its top, a flared house-colour collar;
  - the neck: a dark plated column rising from the collar, leaning back a little, three small red lights down its back;
  - the gun (turning on the neck's top): a gunmetal housing with a ridge along its top, big hub discs on its sides at
    the pivot and smaller ones ahead (light, a dark ring, bright caps), a long barrel in a light sleeve with two
    house-colour bands and a house-colour emitter tip (a dark lens at its front), two rails along it, a counterweight
    tail sweeping back and down, two cables looping from the tail to the neck.

VIEWS
  ra-grid/   On RA's square grid: an orthographic camera 32 degrees above the ground, looking north. TS's way round.
             CANVAS 176x320: the walls' canvas, as the Component Tower and the walls: the cell at x 24-152, y 96-224,
             its ground centre at (88, 160). Everything, shadow included, stays inside it at every gun facing: x 23-173,
             y 86-209 (the building alone x 23-141, y 119-202).
  ts-angle/  TS's own camera (30 degrees, looking north-west), lit from TS's side, at the RA view's scale (1 px per unit
             = TS's frame x3.77); the cell's ground centre at (120, 196). CANVAS 240x256. Optional.
COLOUR     Green = house colour, exactly the yard's green: the collar, the barrel's two bands and its emitter tip. Every frame
           has a -trim.png (white = house colour, antialiased).

FOLDERS (each view has the same; every frame on the view's full canvas, in place, with a -trim.png)
  building/laser-turret-00, -01   healthy and damaged (TS's NTLASR 0 and 1; RA has no destroyed state), without the gun.
                                  Damaged: holes punched into the neck (charred, bright torn edges, soot above
                                  them), its top chipped under the gun, the collar split and scorched, the drum dented,
                                  cracks, a light smashed, rubble round the foot. Greys and browns only.
  gun/laser-turret-gun-00..31     the gun at the mod's 32 facings, counter-clockwise from north (00 north, 08 west, 16 south,
                                  24 east), drawn in place on the neck's top, each cut against the healthy building:
                                  the gun's pixels solid, the shadow it casts (and the sky it hides) as black at the
                                  darkening's alpha, so it darkens whichever state it is laid over. One set over both
                                  states. The layer holds only the gun and its own shadow.
  build-up/laser-turret-build-00..20
                                  21 frames, one per NTLASRMK frame (TS's timing): the plinth goes down, pale, then
                                  dark (00-04); the drum comes up (05-11); the house-colour collar goes on (12-13); the
                                  neck rises out of it with its lights (13-19). 20 is the finished building (exactly
                                  laser-turret-00, no gun: the gun is drawn by its own layer once built).
  muzzle.txt                      the laser's exit per gun facing: canvas px on both views, and leptons from the cell's
                                  centre; the gun's pivot (-12, 6, 96 leptons east, south, up).
  DRAW ORDER: the building, then gun/ (any facing).

previews/  the turret on its own (gun east); both states next to TS's; next to the GDI Construction Yard, Power Plant,
           Component Tower and a Nod wall run (RA grid); the house colour next to the yard's; the build-up as a strip
           and a GIF against NTLASRMK; the gun turning over both states (TS draws its gun from a voxel: TS's column
           stays still); gun-32-facings.png (all 32 over the building, the exit marked).
src/       Python 3 (numpy, scipy, Pillow, scikit-image for the 3D export). hd.py is the renderer, brender.py the views.
           nlasr.py the model (the pedestal, the neck, the gun, the build-up and the damaged geometry),
           nlasrmat.py the materials, nlasrdamage.py the damage, nlasrbuild.py the build-up, nlasrrender.py the views.
           python3 nlasrfinal.py states|gun|build ra|iso [ss]   the frames (ss 4 used; states first)
           python3 nlasrexport.py                              the 3D model
3D         ts-nod-laser-turret-hd-3d/ (zipped on its own): laser-turret.glb, see its README.

JUDGEMENT CALLS (each easy to change)
  - The FMV design, not TS's sprite (your call). Its previews still show TS's sprite beside it for scale and place.
  - The neck leans one way only (the gun turns through 32 facings on top of it, so the FMV's tall curved neck would
    point away from the gun half the time).
  - The gun at x1.60: its tip reaches 57 units from the pivot; with its
    shadow, facing east it comes within 3 px of the walls' canvas edge, so it is a little shorter beside its pedestal
    than in the cinematics (nlasr.py P['gun']['scale']).
  - The FMV's red is the house colour here (collar, bands, emitter tip).
