#include "function.h"
#include "tf_settings.h"
#include "tf_ts_ice.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

// The tiles of a TS ice set (OpenTS isotype.hh), and the codes tf_ts_ice.bin gives cells that aren't ice.
static const int ICE_CRACKED = 16;
static const int ICE_EDGE = 17;
static const int ICE_COUNT = 64;
static const unsigned char ICE_WATER = 64;
static const unsigned char ICE_SHORE = 65;
static const unsigned char ICE_OTHER = 255;
static const unsigned short ICE_NO_DRAW = 0xFFFF;

// TS's edge tile for each set of solid neighbours (OpenTS IceSetLut): -1 open water, -2 the tile before cracked ice.
static const signed char IceSetLut[256] = {
    -1, 33,  2,  2, 34, 37,  2,  2,  4, 26,  6,  6,  4, 26,  6,  6,
    35, 45, 17, 17, 38, 41, 17, 17,  4, 26,  6,  6,  4, 26,  6,  6,
     8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
     8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
    32, 36, 25, 25, 44, 40, 25, 25, 19, 30, 20, 20, 19, 30, 20, 20,
    39, 43, 29, 29, 42, 46, 29, 29, 19, 30, 20, 20, 19, 30, 20, 20,
     8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
     8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
     1,  1,  3,  3, 16, 16,  3,  3,  5,  5,  7,  7,  5,  5,  7,  7,
    24, 24, 18, 18, 28, 28, 18, 18,  5,  5,  7,  7,  5,  5,  7,  7,
     9,  9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
     9,  9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
     1,  1,  3,  3, 16, 16,  3,  3,  5,  5,  7,  7,  5,  5,  7,  7,
    24, 24, 18, 18, 28, 28, 18, 18,  5,  5,  7,  7,  5,  5,  7,  7,
     9,  9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
     9,  9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2};

// The neighbours TS's ice rules read: four for full ice and refreezing, eight for edges, with their LUT bits.
static const int FullSides[4][3] = {{0, -1, 1}, {1, 0, 2}, {0, 1, 4}, {-1, 0, 8}};
static const int EdgeSides[8][3] = {
    {1, -1, 1}, {1, 0, 2}, {1, 1, 4}, {0, 1, 8}, {-1, 1, 16}, {-1, 0, 32}, {-1, -1, 64}, {0, -1, 128}};
static const int Adjacent[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

// The way a broken 2x2 block lies from the cell broken, by TS facing; the last is a hit with no facing.
static const int BreakWay[9][2] = {{1, -1}, {1, -1}, {1, 1}, {1, 1}, {1, 1}, {-1, 1}, {-1, 1}, {-1, -1}, {0, 0}};

struct TsIceFramesType
{
    char Name[12];
    unsigned short Size[ICE_COUNT][2];
};

struct TsIceCellType
{
    unsigned short X;
    unsigned short Y;
    unsigned char CellX;
    unsigned char CellY;
    short OffX;
    short OffY;
    unsigned short Frames;
    unsigned char Original;
    std::vector<CELL> Over;
};

static int IceW;
static int IceH;
static std::vector<unsigned char> IceCode;  // per TS cell: its ice tile, or ICE_WATER / ICE_SHORE / ICE_OTHER
static std::vector<short> IceCellAt;        // per TS cell: its index in IceCells, or -1
static std::vector<short> IceOver;          // per RA cell: the index of the TS ice cell over its ground, or -1
static std::vector<TsIceFramesType> IceFrames;
static std::vector<TsIceCellType> IceCells;

static unsigned char Code_At(int x, int y)
{
    return (x < 0 || y < 0 || x >= IceW || y >= IceH) ? ICE_OTHER : IceCode[y * IceW + x];
}

static void Set_Code(int x, int y, unsigned char code)
{
    if (x >= 0 && y >= 0 && x < IceW && y < IceH) {
        IceCode[y * IceW + x] = code;
    }
}

static bool Water_Like(unsigned char code)
{
    return code == ICE_WATER || code == ICE_SHORE || (code >= ICE_EDGE && code < ICE_COUNT);
}

// Gives a cell of full ice the variant that suits which of its sides are full ice too (OpenTS Smoothen_Full_Ice).
static void Smooth_Full(int x, int y)
{
    unsigned char old = Code_At(x, y);
    if (old >= ICE_CRACKED) {
        return;
    }
    int index = 0;
    for (int k = 0; k < 4; k++) {
        if (Code_At(x + FullSides[k][0], y + FullSides[k][1]) >= ICE_CRACKED) {
            index |= FullSides[k][2];
        }
    }
    if (index > 0 && old != index + 1) {
        Set_Code(x, y, (unsigned char)(index + 1));
    } else if (index == 0 && old > 1) {
        Set_Code(x, y, 0);
    }
}

// Gives a cell of water or ice edge the edge tile that suits its solid neighbours (OpenTS Smoothen_Ice_Edge).
static void Smooth_Edge(int x, int y)
{
    unsigned char old = Code_At(x, y);
    if (old != ICE_WATER && (old < ICE_EDGE || old >= ICE_COUNT)) {
        return;
    }
    int index = 0;
    for (int k = 0; k < 8; k++) {
        if (!Water_Like(Code_At(x + EdgeSides[k][0], y + EdgeSides[k][1]))) {
            index |= EdgeSides[k][2];
        }
    }
    int tile = IceSetLut[index];
    if (tile == -2) {
        tile = ICE_CRACKED - 1;
    }
    if (tile < 0) {
        Set_Code(x, y, ICE_COUNT - 1);
    } else if (old != tile + ICE_CRACKED) {
        Set_Code(x, y, (unsigned char)(tile + ICE_CRACKED));
        for (int k = 0; k < 4; k++) {
            Smooth_Full(x + FullSides[k][0], y + FullSides[k][1]);
        }
    }
}

// Redresses a changed cell and the ice round it (OpenTS Smoothen_Ice, shores left as they are).
static void Smooth(int x, int y)
{
    unsigned char tile = Code_At(x, y);
    if (tile == 0) {
        for (int k = 0; k < 4; k++) {
            if (Code_At(x + Adjacent[k * 2][0], y + Adjacent[k * 2][1]) == ICE_SHORE) {
                tile = ICE_EDGE;
                Set_Code(x, y, tile);
                break;
            }
        }
    }
    if (tile == 0) {
        for (int k = 0; k < 4; k++) {
            Smooth_Full(x + FullSides[k][0], y + FullSides[k][1]);
        }
    }
    if (tile <= ICE_CRACKED) {
        Smooth_Full(x, y);
    } else if (tile < ICE_COUNT) {
        Smooth_Edge(x, y);
    }
    if (tile != 0) {
        for (int k = 0; k < 4; k++) {
            Smooth_Full(x + FullSides[k][0], y + FullSides[k][1]);
        }
    }
    for (int k = 0; k < 8; k++) {
        Smooth_Edge(x + Adjacent[k][0], y + Adjacent[k][1]);
    }
}

static void Add_Over(int x, int y, std::vector<CELL>& cells)
{
    if (x < 0 || y < 0 || x >= IceW || y >= IceH || IceCellAt[y * IceW + x] < 0) {
        return;
    }
    for (CELL cell : IceCells[IceCellAt[y * IceW + x]].Over) {
        if (std::find(cells.begin(), cells.end(), cell) == cells.end()) {
            cells.push_back(cell);
        }
    }
}

void TF_Ts_Ice_Clear(void)
{
    IceW = IceH = 0;
    IceCode.clear();
    IceCellAt.clear();
    IceOver.clear();
    IceFrames.clear();
    IceCells.clear();
}

bool TF_Ts_Ice_Active(void)
{
    return !IceCells.empty();
}

void TF_Ts_Ice_Load(void)
{
    TF_Ts_Ice_Clear();
#if TF_DEV_BUILD
    char path[MAX_PATH];
    if (!TF_Documents_Path("tf_ts_ice.bin", path, sizeof(path))) {
        return;
    }
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return;
    }
    char head[4];
    char scenario[8];
    unsigned short w = 0;
    unsigned short h = 0;
    unsigned short sets = 0;
    unsigned short count = 0;
    bool ok = fread(head, 4, 1, file) == 1 && memcmp(head, "TSI1", 4) == 0 && fread(&w, 2, 1, file) == 1
              && fread(&h, 2, 1, file) == 1 && fread(scenario, 8, 1, file) == 1
              && _strnicmp(scenario, Scen.ScenarioName, 8) == 0;
    if (ok) {
        IceW = w;
        IceH = h;
        IceCode.resize(w * h);
        ok = w * h > 0 && fread(&IceCode[0], w * h, 1, file) == 1 && fread(&sets, 2, 1, file) == 1;
    }
    for (int i = 0; ok && i < sets; i++) {
        TsIceFramesType frames;
        ok = fread(frames.Name, 12, 1, file) == 1 && fread(frames.Size, sizeof(frames.Size), 1, file) == 1;
        frames.Name[11] = '\0';
        IceFrames.push_back(frames);
    }
    ok = ok && fread(&count, 2, 1, file) == 1;
    for (int i = 0; ok && i < count; i++) {
        unsigned char raw[13];
        ok = fread(raw, sizeof(raw), 1, file) == 1;
        TsIceCellType ice;
        memcpy(&ice.X, raw, 2);
        memcpy(&ice.Y, raw + 2, 2);
        ice.CellX = raw[4];
        ice.CellY = raw[5];
        memcpy(&ice.OffX, raw + 6, 2);
        memcpy(&ice.OffY, raw + 8, 2);
        memcpy(&ice.Frames, raw + 10, 2);
        for (int k = 0; ok && k < raw[12]; k++) {
            unsigned char xy[2];
            ok = fread(xy, 2, 1, file) == 1;
            ice.Over.push_back(XY_Cell(xy[0], xy[1]));
        }
        ok = ok && ice.X < w && ice.Y < h && (ice.Frames == ICE_NO_DRAW || ice.Frames < IceFrames.size());
        ice.Original = ok ? IceCode[ice.Y * w + ice.X] : ICE_OTHER;
        IceCells.push_back(ice);
    }
    fclose(file);
    if (!ok) {
        TF_Ts_Ice_Clear();
        return;
    }
    IceCellAt.assign(w * h, -1);
    IceOver.assign(MAP_CELL_TOTAL, -1);
    for (size_t i = 0; i < IceCells.size(); i++) {
        IceCellAt[IceCells[i].Y * w + IceCells[i].X] = (short)i;
        for (CELL cell : IceCells[i].Over) {
            if ((unsigned)cell < MAP_CELL_TOTAL) {
                IceOver[cell] = (short)i;
            }
        }
    }
#endif
}

void TF_Ts_Ice_Crack(CELL cell, FacingType facing, std::vector<CELL>& cracked, std::vector<CELL>& broken)
{
    if (IceOver.empty() || (unsigned)cell >= IceOver.size() || IceOver[cell] < 0) {
        return;
    }
    int x = IceCells[IceOver[cell]].X;
    int y = IceCells[IceOver[cell]].Y;
    unsigned char tile = Code_At(x, y);
    if (tile < ICE_CRACKED) {
        Set_Code(x, y, ICE_CRACKED);
        Smooth(x, y);
        Add_Over(x, y, cracked);
        return;
    }
    if (tile != ICE_CRACKED) {
        return;
    }
    // TS facings run from its own north, a cell up and to the right of an RA facing's.
    int way = (facing == FACING_NONE) ? 8 : ((int)facing + 7) & 7;
    int dx = BreakWay[way][0];
    int dy = BreakWay[way][1];
    for (int a = 0; a < 2; a++) {
        for (int b = 0; b < 2; b++) {
            if (Code_At(x + a * dx, y + b * dy) > ICE_WATER) {
                return;
            }
        }
    }
    for (int a = 0; a < 2; a++) {
        for (int b = 0; b < 2; b++) {
            Set_Code(x + a * dx, y + b * dy, ICE_EDGE + 1);
            Smooth(x + a * dx, y + b * dy);
            Add_Over(x + a * dx, y + b * dy, broken);
        }
    }
}

void TF_Ts_Ice_Refreeze(CELL cell, std::vector<CELL>& refrozen)
{
    if (IceOver.empty() || (unsigned)cell >= IceOver.size() || IceOver[cell] < 0) {
        return;
    }
    int x = IceCells[IceOver[cell]].X;
    int y = IceCells[IceOver[cell]].Y;
    unsigned char tile = Code_At(x, y);
    if (tile == 0 || tile >= ICE_EDGE) {
        return;
    }
    Set_Code(x, y, 0);
    Add_Over(x, y, refrozen);
    for (int k = 0; k < 4; k++) {
        int nx = x + Adjacent[k * 2][0];
        int ny = y + Adjacent[k * 2][1];
        if (Code_At(nx, ny) == ICE_CRACKED) {
            Set_Code(nx, ny, 0);
            Add_Over(nx, ny, refrozen);
        }
    }
    Smooth(x, y);
    for (int k = 0; k < 4; k++) {
        Smooth(x + Adjacent[k * 2][0], y + Adjacent[k * 2][1]);
    }
}

void TF_Ts_Ice_Restore(void)
{
    std::vector<int> changed;
    for (size_t i = 0; i < IceCells.size(); i++) {
        TsIceCellType const& ice = IceCells[i];
        bool cracked = false;
        bool broken = false;
        for (CELL cell : ice.Over) {
            cracked |= Map[cell].Overlay == OVERLAY_TSICEC;
            broken |= Map[cell].Overlay == OVERLAY_TSICEB;
        }
        if (broken || cracked) {
            Set_Code(ice.X, ice.Y, broken ? ICE_EDGE + 1 : ICE_CRACKED);
            changed.push_back((int)i);
        }
    }
    for (int i : changed) {
        Smooth(IceCells[i].X, IceCells[i].Y);
    }
}

bool TF_Ts_Ice_Drawn(CELL cell)
{
    return (unsigned)cell < IceOver.size() && IceOver[cell] >= 0
           && (Map[cell].Overlay == OVERLAY_TSICEC || Map[cell].Overlay == OVERLAY_TSICEB);
}

bool TF_Ts_Ice_Redressed(int x, int y)
{
    if (IceCellAt.empty() || x < 0 || y < 0 || x >= IceW || y >= IceH || IceCellAt[y * IceW + x] < 0) {
        return false;
    }
    TsIceCellType const& ice = IceCells[IceCellAt[y * IceW + x]];
    return ice.Frames != ICE_NO_DRAW && IceCode[y * IceW + x] != ice.Original;
}

int TF_Ts_Ice_Draw_Count(void)
{
    return (int)IceCells.size();
}

bool TF_Ts_Ice_Draw(int index, TFTsIceDraw& draw)
{
    TsIceCellType const& ice = IceCells[index];
    unsigned char tile = Code_At(ice.X, ice.Y);
    if (ice.Frames == ICE_NO_DRAW || tile == ice.Original || tile >= ICE_COUNT) {
        return false;
    }
    TsIceFramesType const& frames = IceFrames[ice.Frames];
    draw.CellX = ice.CellX;
    draw.CellY = ice.CellY;
    draw.OffX = ice.OffX;
    draw.OffY = ice.OffY;
    draw.Width = frames.Size[tile][0];
    draw.Height = frames.Size[tile][1];
    draw.Name = frames.Name;
    draw.Shape = tile;
    return true;
}

bool TF_Ts_Ice_Draw_At(int x, int y, TFTsIceDraw& draw)
{
    if (IceCellAt.empty() || x < 0 || y < 0 || x >= IceW || y >= IceH || IceCellAt[y * IceW + x] < 0) {
        return false;
    }
    return TF_Ts_Ice_Draw(IceCellAt[y * IceW + x], draw);
}
