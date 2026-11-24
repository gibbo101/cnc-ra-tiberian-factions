#ifndef TF_TS_MAPS_H
#define TF_TS_MAPS_H

#include "defines.h"

class CCINIClass;
class FootClass;
class TechnoClass;

// The frame the launcher draws for a cell of TS Tiberium: its growth stage in one of the art's layouts, picked by
// the cell so a field doesn't repeat cell by cell (docs/ts-theatres.md).
int TF_Ts_Tiberium_Frame(CELL cell, int stage);

// The classic-pixel size of TS Tiberium's art canvas: 320 HD pixels, 2.5 cells, so clumps overlap their neighbours.
#define TF_TS_TIBERIUM_CANVAS 60

// Reads a scenario's TS tunnels ([TFTubes]: enter cell, exit cell, length in TS cells); none on other maps.
void TF_Ts_Maps_Read(CCINIClass& ini);

// Where foot should path to reach dest: the mouth of the tunnel that leads on towards it when dest lies in a zone
// only tunnels reach, otherwise dest.
CELL TF_Ts_Tube_Detour(FootClass const* foot, CELL source, CELL dest);

// Whether a mover in mzone at source reaches dest's zone only through tunnels.
bool TF_Ts_Tube_Reaches(MZoneType mzone, CELL source, CELL dest);

// Whether techno is travelling through a tunnel, off the map until it comes out.
bool TF_Ts_In_Tube(TechnoClass const* techno);

// Called as foot finishes entering a cell: on a tunnel mouth along its way, it enters the tunnel next tick.
void TF_Ts_Tube_Arrived(FootClass* foot);

// Once a tick: moves units into tunnels and brings them out at the far mouth after the tunnel's travel time.
void TF_Ts_Tubes_AI(void);

#endif
