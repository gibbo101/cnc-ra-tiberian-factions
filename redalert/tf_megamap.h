#ifndef TF_MEGAMAP_H
#define TF_MEGAMAP_H

#include "dllinterface.h"

// Probe for maps past 128x128: exports a fake bigger map, the real map tiled over it (docs/megamaps-feasibility.md).
// Off unless Documents/CnCRemastered/tf_megamap.flag holds the fake side length.

// At DLL load inside InstanceServerG: points the server's static-map and action-list copies at the probe's arrays.
void TF_Megamap_Patch_Server(void);

// The static-map cell array the patched server reads, or NULL when the probe is off.
CNCStaticCellStruct* TF_Megamap_Cells(void);

// The per-cell action list the patched server reads (any length), or NULL when the probe is off.
DllActionTypeEnum* TF_Megamap_Actions(void);

// Grows an export's cell rectangle to the fake size; returns false (rectangle unchanged) when the probe is off.
bool TF_Megamap_Area(int& x, int& y, int& width, int& height);

// The playable rectangle inside the last grown export area (its one-cell border dropped); false when off.
bool TF_Megamap_Playable(int& x, int& y, int& width, int& height);

// True when export cell (x, y) of the grown rectangle lies past the real map.
bool TF_Megamap_Is_Fake(int x, int y);

// The real cell a fake cell copies its terrain from.
CELL TF_Megamap_Real_Cell(int x, int y);

void TF_Megamap_Log(const char* fmt, ...);

#endif
