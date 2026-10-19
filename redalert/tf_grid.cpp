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

CELL TF_File_Cell(int number)
{
    if (number < 0) {
        return number;
    }
    int width = TF_File_Grid_Width();
    return XY_Cell(number % width, number / width);
}
