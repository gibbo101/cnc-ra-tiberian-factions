#ifndef TF_MEGAMAP_H
#define TF_MEGAMAP_H

#include "dllinterface.h"

class HouseClass;

// Maps past the launcher ABI's 128x128 export arrays: InstanceServerG is patched to read the static map and the
// per-cell action list from arrays sized for the 256x256 grid (docs/megamaps.md).

// At DLL load inside InstanceServerG: points the server's static-map and action-list copies at our arrays.
void TF_Megamap_Patch_Server(void);

// At DLL unload: puts the server's stock code back, since the server outlives this DLL and our arrays.
void TF_Megamap_Unpatch_Server(void);

// Where the static map's cells go for a map of width x height cells. Shrinks height to fit the struct's own
// array when the server could not be patched.
CNCStaticCellStruct* TF_Megamap_Static_Cells(CNCMapDataStruct* map_data, int width, int& height);

// Where the per-cell action list goes for count cells, or NULL when it fits neither array.
DllActionTypeEnum* TF_Megamap_Actions(CNCPlayerInfoStruct* player_info, int count);

// A cell offset on the engine's grid, re-encoded on the 128-wide grid the launcher decodes offset lists with.
short TF_Megamap_Launcher_Offset(int offset);

// Dev builds, while Documents/CnCRemastered/tf_megamap_stress.flag exists: keeps the human player's units and
// buildings under an Iron Curtain with every AI treating it as an ally and its defeat cancelled, so an AI stress
// match runs unattended.
void TF_Megamap_Stress_Tick(void);

// Dev builds under the stress switch: true, after logging why, when the human would be defeated, so it isn't.
bool TF_Megamap_Stress_Spares(HouseClass* house);

// Times its scope into a slot: 0 is a game tick, 1-8 a GameStateRequestEnum export, 9-13 parts of a tick (objects,
// map logic, one house's AI, a zone rebuild, teams), 14 an A* search, 15 a whole Find_Path, 16-18 a coarse route, an
// unreachable verdict and a coarse rebuild. Dev builds log each slot every 10 s to tf_megamap.log; Workshop builds don't.
class TF_Megamap_Timer
{
public:
    explicit TF_Megamap_Timer(int slot, const char* label = NULL);
    ~TF_Megamap_Timer();

private:
    int Slot;
    const char* Label; // Static text naming the timed call; the log names the label of each slot's worst call.
    long long Start;
};

#endif
