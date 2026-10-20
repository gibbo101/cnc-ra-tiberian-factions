#include "function.h"
#include "tf_grid.h"

int TF_File_Grid_Width(void)
{
    return (NewINIFormat >= TF_GRID_INI_FORMAT) ? MAP_CELL_W : 128;
}

int TF_File_Cell_Count(void)
{
    return TF_File_Grid_Width() * TF_File_Grid_Width();
}

bool TF_Coord_Wrapped(COORDINATE from, COORDINATE to)
{
    int x = (int)Coord_X(from) + (short)(Coord_X(to) - Coord_X(from));
    int y = (int)Coord_Y(from) + (short)(Coord_Y(to) - Coord_Y(from));
    return x < 0 || x > 0xFFFF || y < 0 || y > 0xFFFF;
}

int TF_Grid_Scan_Side(void)
{
    int side = max(Map.MapCellX + Map.MapCellWidth, Map.MapCellY + Map.MapCellHeight) + 1;
    return Bound(side, 128, (int)MAP_CELL_W);
}

CELL TF_Grid_Scan_End(void)
{
    return (CELL)TF_Grid_Scan_Side() * MAP_CELL_W;
}

CELL TF_Grid_Scan_Next(CELL cell)
{
    // Trap: the next row is counted, not built with XY_Cell, whose 8-bit Y wraps row 256 to cell 0 and never ends.
    return (Cell_X(cell) + 1 < TF_Grid_Scan_Side()) ? cell + 1 : (CELL)(Cell_Y(cell) + 1) * MAP_CELL_W;
}

bool TF_Map_Past_Internal_View(void)
{
    return Map.MapCellWidth * CELL_PIXEL_W > SeenBuff.Get_Width() || Map.MapCellHeight * CELL_PIXEL_H > SeenBuff.Get_Height();
}

CELL TF_File_Cell(int number)
{
    if (number < 0) {
        return number;
    }
    int width = TF_File_Grid_Width();
    return XY_Cell(number % width, number / width);
}
