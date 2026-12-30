/*
**	Cell numbers on the 256-wide grid and in files written on the 128-wide one (docs/megamaps.md).
*/
#include "function.h"
#include "tf_grid.h"
#include "tf_megamap.h"
#include "tf_range_rings.h"
#include "tf_test.h"

namespace
{
    // Gives the map a size for one test, and puts the old one back.
    class MapSize
    {
    public:
        MapSize(int x, int y, int width, int height)
            : X(Map.MapCellX)
            , Y(Map.MapCellY)
            , Width(Map.MapCellWidth)
            , Height(Map.MapCellHeight)
        {
            Set(x, y, width, height);
        }
        ~MapSize()
        {
            Set(X, Y, Width, Height);
        }

    private:
        void Set(int x, int y, int width, int height)
        {
            Map.MapCellX = x;
            Map.MapCellY = y;
            Map.MapCellWidth = width;
            Map.MapCellHeight = height;
        }
        int X, Y, Width, Height;
    };

    // Runs a whole-grid scan; returns the cells it visits, or -1 when it leaves the scanned square or never ends.
    int Scan(void)
    {
        int visited = 0, side = TF_Grid_Scan_Side();
        CELL last = -1;
        for (CELL cell = 0; cell < TF_Grid_Scan_End(); cell = TF_Grid_Scan_Next(cell)) {
            if (cell <= last || Cell_X(cell) >= side || Cell_Y(cell) >= side || visited > MAP_CELL_TOTAL) {
                return -1;
            }
            last = cell;
            visited++;
        }
        return visited;
    }
} // namespace

TF_TEST(Grid_an_old_files_cells_are_read_on_128)
{
    int format = NewINIFormat;
    NewINIFormat = 3;
    CHECK_EQ(TF_File_Grid_Width(), 128);
    CHECK_EQ(TF_File_Cell_Count(), 128 * 128);
    CHECK_EQ(TF_File_Cell(0), 0);
    CHECK_EQ(TF_File_Cell(128 * 5 + 7), XY_Cell(7, 5));
    CHECK_EQ(TF_File_Cell(128 * 128 - 1), XY_Cell(127, 127));
    CHECK_EQ(TF_File_Cell(-1), -1);
    NewINIFormat = format;
}

TF_TEST(Grid_a_megamap_files_cells_are_read_on_256)
{
    int format = NewINIFormat;
    NewINIFormat = TF_GRID_INI_FORMAT;
    CHECK_EQ(TF_File_Grid_Width(), MAP_CELL_W);
    CHECK_EQ(TF_File_Cell(MAP_CELL_W * 200 + 201), XY_Cell(201, 200));
    CHECK_EQ(TF_File_Cell(MAP_CELL_TOTAL - 1), XY_Cell(MAP_CELL_W - 1, MAP_CELL_H - 1));
    CHECK_EQ(TF_File_Cell(-1), -1);
    NewINIFormat = format;
}

TF_TEST(Grid_a_scan_visits_each_cell_once_and_ends)
{
    {
        MapSize small(20, 20, 64, 64);
        CHECK_EQ(TF_Grid_Scan_Side(), 128);
        CHECK_EQ(Scan(), 128 * 128);
    }
    {
        MapSize tall(1, 1, 100, 180);
        CHECK_EQ(TF_Grid_Scan_Side(), 182);
        CHECK_EQ(Scan(), 182 * 182);
    }
    {
        MapSize whole(1, 1, 254, 254);
        CHECK_EQ(TF_Grid_Scan_Side(), 256);
        CHECK_EQ(Scan(), 256 * 256);
    }
}

TF_TEST(Grid_a_move_off_an_edge_is_seen_to_wrap)
{
    COORDINATE corner = XY_Coord(10, 10), far_corner = XY_Coord(0xFFF0, 0xFFF0), middle = XY_Coord(0x8000, 0x8000);
    CHECK(TF_Coord_Wrapped(corner, XY_Coord(0xFFF6, 10)));
    CHECK(TF_Coord_Wrapped(corner, XY_Coord(10, 0xFFF6)));
    CHECK(TF_Coord_Wrapped(far_corner, XY_Coord(5, 0xFFF0)));
    CHECK(!TF_Coord_Wrapped(corner, XY_Coord(200, 10)));
    CHECK(!TF_Coord_Wrapped(far_corner, XY_Coord(0xFF00, 0xFFF0)));
    CHECK(!TF_Coord_Wrapped(middle, XY_Coord(0x7F00, 0x8100)));
}

TF_TEST(Grid_leptons_past_128_cells_stay_positive)
{
    CHECK_EQ(TF_Lepton_To_Pixel_Wide(0), 0);
    CHECK_EQ(TF_Lepton_To_Pixel_Wide(ICON_LEPTON_W), ICON_PIXEL_W);
    CHECK_EQ(TF_Lepton_To_Pixel_Wide(ICON_LEPTON_W * 200), ICON_PIXEL_W * 200);
}

TF_TEST(Grid_a_cell_offset_reaches_the_launcher_on_128)
{
    for (int y = -3; y <= 3; y++) {
        for (int x = -3; x <= 3; x++) {
            CHECK_EQ(TF_Megamap_Launcher_Offset(y * MAP_CELL_W + x), y * 128 + x);
        }
    }
}

TF_TEST(Grid_a_ring_cursor_report_unpacks_as_packed)
{
    const int places[] = {0, 1, 127, 128, 255, 0xFFF};
    for (int x : places) {
        for (int y : places) {
            int state = TF_Ring_Cursor_Pack(TF_RING_CURSOR_EMP, x, y);
            CHECK_EQ(TF_Ring_Cursor_Kind(state), TF_RING_CURSOR_EMP);
            CHECK_EQ(TF_Ring_Cursor_X(state), x);
            CHECK_EQ(TF_Ring_Cursor_Y(state), y);
        }
    }
}

TF_TEST(Grid_the_emp_cannon_reaches_a_circle)
{
    int range = TF_EMP_CANNON_RANGE_CELLS;
    CHECK_EQ(TF_EMP_Reach_Offset(0, 0), 0);
    CHECK_EQ(TF_EMP_Reach_Offset(3, -4), 25);
    CHECK_EQ(TF_EMP_Reach_Offset(range, 0), -1);
    CHECK_EQ(TF_EMP_Reach_Offset(0, -(range - 1)), (range - 1) * (range - 1));
    CHECK_EQ(TF_EMP_Reach_Offset(range - 1, range - 1), -1);
}

TF_TEST(Grid_td_theatres_borrow_the_temperate_one)
{
    CHECK_EQ(TF_Base_Theater(THEATER_TEMPERATE), THEATER_TEMPERATE);
    CHECK_EQ(TF_Base_Theater(THEATER_SNOW), THEATER_SNOW);
    CHECK_EQ(TF_Base_Theater(THEATER_INTERIOR), THEATER_INTERIOR);
    CHECK_EQ(TF_Base_Theater(THEATER_DESERT), THEATER_TEMPERATE);
    CHECK_EQ(TF_Base_Theater(THEATER_TDTEMPERATE), THEATER_TEMPERATE);
    CHECK_EQ(TF_Base_Theater(THEATER_WINTER), THEATER_TEMPERATE);
    CHECK_TEXT(TF_TD_Suffix(THEATER_DESERT), "DES");
    CHECK_TEXT(TF_TD_Suffix(THEATER_WINTER), "WIN");
    CHECK_TEXT(TF_TD_Suffix(THEATER_SNOW), "");
    CHECK_EQ(TF_Terrain_Theater_Flag(TERRAIN_TREE1, THEATER_DESERT), 0);
    CHECK_EQ(TF_Terrain_Theater_Flag(TERRAIN_TREE8, THEATER_DESERT), THEATERF_TEMPERATE);
    CHECK_EQ(TF_Terrain_Theater_Flag(TERRAIN_TREE1, THEATER_WINTER), THEATERF_TEMPERATE);
    CHECK_EQ(TF_Terrain_Theater_Flag(TERRAIN_TREE4, THEATER_WINTER), THEATERF_WINTER);
}
