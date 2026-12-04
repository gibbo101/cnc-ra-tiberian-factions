#ifndef TF_TS_HEIGHT_H
#define TF_TS_HEIGHT_H

// Live TS terrain probe: TS heights on a TS Theatres map, read from Documents/CnCRemastered/tf_ts_height.bin.

// True on a TS map whose height file is loaded; loads it, and sets the cells' land, when the scenario changes.
bool TF_TS_Height_Active();

// The ground's lift at a point in classic pixels and in leptons; 0 off a TS height map.
int TF_TS_Lift_Pixels(COORDINATE coord);
int TF_TS_Lift_Leptons(COORDINATE coord);

// TS's ramp type (0 to 20, OpenTS numbering) of the TS cell under a point.
int TF_Height_Ramp_Type(COORDINATE coord);

// Whether a ground unit may step into `cell` moving in direction `face`, by TS's step rule.
bool TF_TS_Can_Step(CELL cell, FacingType face);

// The cell whose raised ground is drawn where `cell` would be drawn flat: the cell a placement there really means.
CELL TF_TS_Cell_Drawn_At(CELL cell);

// Moves a click's pixel from where raised ground is drawn to the ground the cell itself is on.
void TF_TS_Unlift(int x, int& y);

#endif
