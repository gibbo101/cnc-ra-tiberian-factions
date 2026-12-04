// TF: live TS terrain probe: TS heights, step rule and land on a TS Theatres map (docs/theatres-ra-style.md).

#include "function.h"
#include "tf_ts_height.h"
#include "tf_settings.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#if TF_DEV_BUILD

namespace {

struct HeightMap
{
    float HalfW, HalfH, LevelPx, OriginX, OriginY, Left, Top, RaPx;
    int MapX, MapY, TsW, TsH, Grid;
    std::vector<unsigned char> Corners;
    std::vector<unsigned char> Level;
    std::vector<unsigned char> Ramp;
    std::vector<unsigned char> Land;
    std::vector<unsigned char> Exits;
};

HeightMap Heights;
bool Loaded = false;
bool ZoneFilling = false;

bool Read(FILE* file, void* out, size_t size)
{
    return fread(out, size, 1, file) == 1;
}

bool Load()
{
    char path[MAX_PATH];
    if (!TF_Documents_Path("tf_ts_height.bin", path, sizeof(path))) {
        return false;
    }
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    char magic[4];
    float f[8];
    int n[5];
    unsigned int corners = 0;
    bool ok = Read(file, magic, 4) && memcmp(magic, "TSH1", 4) == 0 && Read(file, f, sizeof(f)) && Read(file, n, sizeof(n))
              && Read(file, &corners, 4);
    if (ok) {
        HeightMap& h = Heights;
        h.HalfW = f[0];
        h.HalfH = f[1];
        h.LevelPx = f[2];
        h.OriginX = f[3];
        h.OriginY = f[4];
        h.Left = f[5];
        h.Top = f[6];
        h.RaPx = f[7];
        h.MapX = n[0];
        h.MapY = n[1];
        h.TsW = n[2];
        h.TsH = n[3];
        h.Grid = n[4];
        h.Corners.resize(corners * 4);
        h.Level.resize(h.TsW * h.TsH);
        h.Ramp.resize(h.TsW * h.TsH);
        h.Land.resize(h.Grid * h.Grid);
        h.Exits.resize(h.Grid * h.Grid);
        ok = Read(file, &h.Corners[0], h.Corners.size()) && Read(file, &h.Level[0], h.Level.size())
             && Read(file, &h.Ramp[0], h.Ramp.size()) && Read(file, &h.Land[0], h.Land.size())
             && Read(file, &h.Exits[0], h.Exits.size());
    }
    fclose(file);
    return ok;
}

void Apply_Land()
{
    static const LandType kinds[4] = {LAND_NONE, LAND_CLEAR, LAND_WATER, LAND_ROCK};
    for (int y = 0; y < Heights.Grid; y++) {
        for (int x = 0; x < Heights.Grid; x++) {
            unsigned char kind = Heights.Land[y * Heights.Grid + x];
            CellClass& cell = Map[XY_Cell(x, y)];
            cell.Override_Land_Type(LAND_NONE);
            LandType own = cell.Land_Type();
            // Clear TS ground only clears blocking land, so Tiberium keeps the land harvesters look for.
            if (kind != 0 && (kind != 1 || own == LAND_ROCK || own == LAND_WATER)) {
                cell.Override_Land_Type(kinds[kind]);
            }
        }
    }
}

// The TS world position under a coordinate: (wx, wy) in TS cells.
void World(COORDINATE coord, float& wx, float& wy)
{
    float px = Coord_X(coord) * (float)CELL_PIXEL_W / 256.0f;
    float py = Coord_Y(coord) * (float)CELL_PIXEL_H / 256.0f;
    float sx = Heights.Left + (px - Heights.MapX * CELL_PIXEL_W) * Heights.RaPx / CELL_PIXEL_W;
    float sy = Heights.Top + (py - Heights.MapY * CELL_PIXEL_H) * Heights.RaPx / CELL_PIXEL_H;
    float a = (sx - Heights.OriginX) / Heights.HalfW;
    float b = (sy - Heights.OriginY) / Heights.HalfH;
    wx = (a + b) * 0.5f;
    wy = (b - a) * 0.5f;
}

// The ground's height in TS levels at a coordinate: its cell's level plus its ramp's corners, blended.
float Height_At(COORDINATE coord)
{
    float wx, wy;
    World(coord, wx, wy);
    int cx = (int)floorf(wx);
    int cy = (int)floorf(wy);
    if (cx < 0 || cy < 0 || cx >= Heights.TsW || cy >= Heights.TsH) {
        return 0.0f;
    }
    float fx = wx - cx;
    float fy = wy - cy;
    int index = cy * Heights.TsW + cx;
    float level = Heights.Level[index];
    int ramp = Heights.Ramp[index];
    if (ramp > 0 && ramp * 4 + 3 < (int)Heights.Corners.size()) {
        unsigned char const* c = &Heights.Corners[ramp * 4];
        level += c[0] * (1 - fx) * (1 - fy) + c[1] * fx * (1 - fy) + c[2] * fx * fy + c[3] * (1 - fx) * fy;
    }
    return level;
}

} // namespace

bool TF_TS_Height_Active()
{
    static char loaded_for[_MAX_FNAME + _MAX_EXT] = "";
    if (strcmp(loaded_for, Scen.ScenarioName) != 0) {
        strncpy(loaded_for, Scen.ScenarioName, sizeof(loaded_for) - 1);
        Loaded = _strnicmp(Scen.ScenarioName, "TFTS", 4) == 0 && Load();
        if (Loaded) {
            Apply_Land();
            if (!ZoneFilling) {
                Map.Zone_Reset(MZONEF_ALL);
            }
        }
    }
    return Loaded;
}

int TF_TS_Lift_Pixels(COORDINATE coord)
{
    if (!TF_TS_Height_Active()) {
        return 0;
    }
    return (int)(Height_At(coord) * Heights.LevelPx * CELL_PIXEL_H / Heights.RaPx + 0.5f);
}

int TF_TS_Lift_Leptons(COORDINATE coord)
{
    if (!TF_TS_Height_Active()) {
        return 0;
    }
    return (int)(Height_At(coord) * Heights.LevelPx * 256.0f / Heights.RaPx + 0.5f);
}

int TF_Height_Ramp_Type(COORDINATE coord)
{
    if (!TF_TS_Height_Active()) {
        return 0;
    }
    float wx, wy;
    World(coord, wx, wy);
    int cx = (int)floorf(wx);
    int cy = (int)floorf(wy);
    if (cx < 0 || cy < 0 || cx >= Heights.TsW || cy >= Heights.TsH) {
        return 0;
    }
    return Heights.Ramp[cy * Heights.TsW + cx];
}

bool TF_TS_Can_Step(CELL cell, FacingType face)
{
    if (face < FACING_N || face > FACING_NW || !TF_TS_Height_Active()) {
        return true;
    }
    CELL from = Adjacent_Cell(cell, (FacingType)((face + 4) & 7));
    int x = Cell_X(from);
    int y = Cell_Y(from);
    if (x < 0 || y < 0 || x >= Heights.Grid || y >= Heights.Grid) {
        return true;
    }
    return (Heights.Exits[y * Heights.Grid + x] & (1 << face)) != 0;
}

CELL TF_TS_Cell_Drawn_At(CELL cell)
{
    if (!TF_TS_Height_Active()) {
        return cell;
    }
    int rows = (int)(12 * Heights.LevelPx * CELL_PIXEL_H / Heights.RaPx) / CELL_PIXEL_H + 1;
    for (int k = rows; k > 0; k--) {
        CELL below = cell + k * MAP_CELL_W;
        if (Map.In_Radar(below) && TF_TS_Lift_Pixels(Cell_Coord(below)) >= k * CELL_PIXEL_H - CELL_PIXEL_H / 2) {
            return below;
        }
    }
    return cell;
}

void TF_TS_Unlift(int x, int& y)
{
    if (!TF_TS_Height_Active()) {
        return;
    }
    int reach = (int)(12 * Heights.LevelPx * CELL_PIXEL_H / Heights.RaPx) + 2;
    for (int d = reach; d > 0; d--) {
        COORDINATE coord = Map.Pixel_To_Coord(x, y + d);
        if (coord && TF_TS_Lift_Pixels(coord) >= d) {
            y += d;
            return;
        }
    }
}

bool TF_TS_Depth_Height(COORDINATE coord, float& depth, float& height)
{
    if (!TF_TS_Height_Active()) {
        return false;
    }
    float wx, wy;
    World(coord, wx, wy);
    depth = wx + wy;
    height = Height_At(coord);
    return true;
}

int TF_TS_Level(int x, int y)
{
    if (!TF_TS_Height_Active() || x < 0 || y < 0 || x >= Heights.TsW || y >= Heights.TsH) {
        return 0;
    }
    return Heights.Level[y * Heights.TsW + x];
}

bool TF_TS_Zones_Active()
{
    ZoneFilling = true;
    bool active = TF_TS_Height_Active();
    ZoneFilling = false;
    return active;
}

int TF_TS_Zone_Fill(CELL cell, int zone, MZoneType check)
{
    SpeedType speed = check == MZONE_WATER ? SPEED_FLOAT : (check == MZONE_HOVER ? SPEED_HOVER : SPEED_TRACK);
    static std::vector<CELL> pending;
    pending.clear();
    CellClass& start = Map[cell];
    if (!Map.In_Radar(cell) || start.Zones[check] != 0 || !start.Is_Clear_To_Move(speed, true, true, -1, check)) {
        return 0;
    }
    start.Zones[check] = zone;
    pending.push_back(cell);
    int filled = 0;
    while (!pending.empty()) {
        CELL from = pending.back();
        pending.pop_back();
        filled++;
        for (int face = FACING_N; face <= FACING_NW; face++) {
            CELL next = Adjacent_Cell(from, (FacingType)face);
            if (!Map.In_Radar(next) || !TF_TS_Can_Step(next, (FacingType)face)) {
                continue;
            }
            CellClass& cellptr = Map[next];
            if (cellptr.Zones[check] == 0 && cellptr.Is_Clear_To_Move(speed, true, true, -1, check)) {
                cellptr.Zones[check] = zone;
                pending.push_back(next);
            }
        }
    }
    return filled;
}

#else

bool TF_TS_Height_Active()
{
    return false;
}
int TF_TS_Lift_Pixels(COORDINATE)
{
    return 0;
}
int TF_TS_Lift_Leptons(COORDINATE)
{
    return 0;
}
int TF_Height_Ramp_Type(COORDINATE)
{
    return 0;
}
bool TF_TS_Can_Step(CELL, FacingType)
{
    return true;
}
CELL TF_TS_Cell_Drawn_At(CELL cell)
{
    return cell;
}
void TF_TS_Unlift(int, int&)
{
}
bool TF_TS_Depth_Height(COORDINATE, float&, float&)
{
    return false;
}
int TF_TS_Level(int, int)
{
    return 0;
}
bool TF_TS_Zones_Active()
{
    return false;
}
int TF_TS_Zone_Fill(CELL, int, MZoneType)
{
    return 0;
}

#endif
