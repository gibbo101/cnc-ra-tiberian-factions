#ifndef TF_UNIT_RENDER_H
#define TF_UNIT_RENDER_H

/*
**	Hooks ClientG's tile lookup, through which every HD sprite passes, so units can be drawn live from
**	their models (docs/units-drawn-live.md). Runs at DLL load; returns a one-line result for the dev log.
*/
const char* TF_Unit_Render_Install(void);

class ObjectClass;
/*
**	The shape a live unit draws at on a TS ramp: its flat shape, or that plus its frame count times the ramp type when
**	the unit is drawn live and tilts. Called from the export; `asset` is its art name, or NULL for the type's own.
*/
int TF_Tilt_Shape(const ObjectClass* object, int shape, const char* asset);

/*
**	Moves a live unit's turret draw by how its seat, `seat_x`, `seat_y` classic pixels from the hull on flat ground,
**	shifts when the hull tilts on a TS ramp.
*/
void TF_Tilt_Seat(const ObjectClass* object, int seat_x, int seat_y, int& x, int& y);

#endif
