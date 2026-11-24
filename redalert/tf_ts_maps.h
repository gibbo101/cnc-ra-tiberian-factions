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

// An AP or HE hit on a TS bridge's cell may bring the whole bridge down, by RA's bridge rule (Rule.BridgeStrength);
// on TS ice it cracks the ice, or breaks it when already cracked; on a destroyable cliff it collapses it to a slope.
void TF_Ts_Bridge_Hit(CELL cell, int damage, WarheadType warhead);

// The art name and frame the launcher draws for a fallen bridge's or collapsed cliff's cell; false for any other.
bool TF_Ts_Span_Art(CELL cell, char const*& art, int& frame);

// The art name and frame the launcher draws for cracked or broken TS ice at cell; false when cell has neither.
bool TF_Ts_Ice_Art(CELL cell, char const*& art, int& frame);

// Whether a mover in mzone at source reaches dest's zone only through tunnels.
bool TF_Ts_Tube_Reaches(MZoneType mzone, CELL source, CELL dest);

// Whether techno is travelling through a tunnel, off the map until it comes out.
bool TF_Ts_In_Tube(TechnoClass const* techno);

// Called as foot finishes entering a cell: on a tunnel mouth along its way it enters the tunnel, a heavy vehicle on
// TS ice cracks it, and an engineer beside a repair hut repairs its nearest fallen bridge, each next tick.
void TF_Ts_Tube_Arrived(FootClass* foot);

// Once a tick: moves units into tunnels and brings them out at the far mouth after the tunnel's travel time.
void TF_Ts_Tubes_AI(void);

#endif
