#ifndef TF_GRID_H
#define TF_GRID_H

#include "defines.h"

// The NewINIFormat of scenarios written on the 256x256 grid; older files number cells on a 128-wide grid.
#define TF_GRID_INI_FORMAT 4

// The cell stride of the scenario file being read (NewINIFormat).
int TF_File_Grid_Width(void);

// Cells a MapPack or OverlayPack of the file being read holds.
int TF_File_Cell_Count(void);

// A cell number as the file being read stores it, as an engine cell; negative sentinels pass through.
CELL TF_File_Cell(int number);

// Whole-grid scans visit the square from cell 0 that holds the map and its border, at least the old 128x128,
// so a map that fits the old grid is scanned over the same cells in the same order as before:
//   for (CELL cell = 0; cell < TF_Grid_Scan_End(); cell = TF_Grid_Scan_Next(cell))
int TF_Grid_Scan_Side(void);
CELL TF_Grid_Scan_End(void);
CELL TF_Grid_Scan_Next(CELL cell);

// True when the map is wider or taller than the legacy render buffer (SeenBuff, 128 cells). The internal view itself
// is set to the map's size at load, so it can't tell.
bool TF_Map_Past_Internal_View(void);

// Lepton_To_Pixel's rounding without its signed short cast, which turns 128 cells or more negative.
inline int TF_Lepton_To_Pixel_Wide(int lepton)
{
    return (lepton * ICON_PIXEL_W + (ICON_LEPTON_W / 2)) / ICON_LEPTON_W;
}

// True when a short move from one coordinate to the other ran off an edge of the lepton range and wrapped.
bool TF_Coord_Wrapped(COORDINATE from, COORDINATE to);

#endif
