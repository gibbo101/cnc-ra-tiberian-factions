#ifndef TF_TS_HEIGHT_H
#define TF_TS_HEIGHT_H

// Live TS terrain probe: TS heights on a TS Theatres map, read from Documents/CnCRemastered/tf_ts_height.bin.

// True on a TS map whose height file is loaded; loads it, and sets the cells' land, when the scenario changes.
bool TF_TS_Height_Active();

// The ground's lift at a point in classic pixels and in leptons; 0 off a TS height map.
int TF_TS_Lift_Pixels(COORDINATE coord);
int TF_TS_Lift_Leptons(COORDINATE coord);

// A height of `levels` TS levels in classic pixels on this map.
int TF_TS_Levels_Pixels(float levels);

// Notes where a bullet was launched from and aimed at, so it draws at the height of the line between them.
void TF_TS_Bullet_Launched(BulletClass const* bullet, COORDINATE from, COORDINATE to);

// The classic pixels a draw of object rises by: its ground's TS height, a bullet's or sonic band's on the line from
// firer to target, an attached anim's its host's; 0 for aircraft and off a TS height map.
int TF_TS_Object_Lift(ObjectClass const* object);

// Raises a beam's two ends, drawn at y and y1, by the TS ground under source and dest.
void TF_TS_Lift_Line(COORDINATE source, COORDINATE dest, int& y, int& y1);

// TS's ramp type (0 to 20, OpenTS numbering) of the TS cell under a point.
int TF_Height_Ramp_Type(COORDINATE coord);

// Whether a ground unit may step into `cell` moving in direction `face`, by TS's step rule.
bool TF_TS_Can_Step(CELL cell, FacingType face);

// The cell whose raised ground is drawn where `cell` would be drawn flat: the cell a placement there really means.
CELL TF_TS_Cell_Drawn_At(CELL cell);

// Moves a click's pixel from where raised ground is drawn to the ground the cell itself is on.
void TF_TS_Unlift(int x, int& y);

// A point's TS draw depth (x + y in TS cells) and ground height in TS levels; false off a TS height map.
bool TF_TS_Depth_Height(COORDINATE coord, float& depth, float& height);

// The level of TS cell (x, y); 0 outside the map.
int TF_TS_Level(int x, int y);

// Collapses the destroyable cliff `cell` belongs to, as a heavy hit there does in TS; nothing elsewhere.
void TF_TS_Cliff_Hit(CELL cell);

// Whether destroyable cliff `cliff` of the TS height map has collapsed.
bool TF_TS_Cliff_Down(int cliff);

// True on a TS height map, for zone filling: a height file loaded from here leaves the zone reset to its caller.
bool TF_TS_Zones_Active();

// Fills `zone` from `cell` across cells a unit of that zone type can enter, by TS's step rule; returns cells filled.
int TF_TS_Zone_Fill(CELL cell, int zone, MZoneType check);

// Whether `obj` placed in `cell` can drive to `home` on a TS height map; always true elsewhere.
bool TF_TS_Start_Reaches(ObjectClass const* obj, CELL cell, CELL home);

#endif
