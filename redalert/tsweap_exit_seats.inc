// Seats on the TS war factory's door line, in leptons from its plot's north-west corner; the door's threshold is at
// 490. A walker's art stands below its position, so it waits deeper. Both leave straight south to (384, 640).
#define TSWEAP3_SEAT XY_Coord(384, 362)
#define TSWEAP3_SEAT_MECH XY_Coord(384, 274)
// How far below the plot's north edge a walker must be before it stops drawing under the door; a vehicle does for its
// whole rail.
#define TSWEAP3_WALKER_CLEAR 368

/*
**	The deployed Mobile War Factory on the same 3x3 plot (STRUCT_TSDWEAP): its door on the same centre line,
**	its threshold 20 leptons deeper (510), so its seats and its walker clearance sit 20 deeper.
*/
#define TSDWEAP_SEAT XY_Coord(384, 382)
#define TSDWEAP_SEAT_MECH XY_Coord(384, 294)
#define TSDWEAP_WALKER_CLEAR 388

// The Cyborg Reaper's head and pod stand taller than any walker's, so it clears the roof deeper: the War
// Factory, the deployed Mobile War Factory and TS Nod's War Factory (checked with scripts/wf_bay_sim.py --walk).
#define TSWEAP3_REAPER_CLEAR 532
#define TSDWEAP_REAPER_CLEAR 570
#define TSNWEAP_REAPER_CLEAR 608
