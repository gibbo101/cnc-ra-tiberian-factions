// Test shim: the parts of the engine tf_hpath.cpp reads.
#pragma once
#include <cstdlib>
#include <cstring>
typedef long CELL;
enum MZoneType { MZONE_NORMAL, MZONE_CRUSHER, MZONE_DESTROYER, MZONE_WATER, MZONE_HOVER, MZONE_COUNT, MZONE_FIRST = 0 };
#define MAP_CELL_W 256
#define MAP_CELL_H 256
#define MAP_CELL_TOTAL (MAP_CELL_W * MAP_CELL_H)
#define MZONEF_ALL 0x1F
inline int Cell_X(CELL c) { return (int)(c & 0xFF); }
inline int Cell_Y(CELL c) { return (int)((c >> 8) & 0xFF); }
struct FakeCell { unsigned short Zones[MZONE_COUNT]; };
struct FakeMap {
    int MapCellX, MapCellY, MapCellWidth, MapCellHeight;
    FakeCell cells[MAP_CELL_TOTAL];
    FakeCell& operator[](CELL c) { return cells[c]; }
};
extern FakeMap Map;
int TF_Grid_Scan_Side(void);
