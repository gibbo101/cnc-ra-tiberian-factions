#ifndef TF_TS_MAPS_H
#define TF_TS_MAPS_H

#include "defines.h"

// The frame the launcher draws for a cell of TS Tiberium: its growth stage in one of the art's layouts, picked by
// the cell so a field doesn't repeat cell by cell (docs/ts-theatres.md).
int TF_Ts_Tiberium_Frame(CELL cell, int stage);

// The classic-pixel size of TS Tiberium's art canvas: 320 HD pixels, 2.5 cells, so clumps overlap their neighbours.
#define TF_TS_TIBERIUM_CANVAS 60

#endif
