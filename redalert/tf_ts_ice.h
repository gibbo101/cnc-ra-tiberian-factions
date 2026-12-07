#ifndef TF_TS_ICE_H
#define TF_TS_ICE_H

#include "defines.h"

#include <vector>

// A TS ice cell drawn as the tile it has now: the RA cell it is anchored at, the offset to its centre, its frame.
struct TFTsIceDraw
{
    unsigned char CellX;
    unsigned char CellY;
    short OffX;
    short OffY;
    unsigned short Width;
    unsigned short Height;
    char const* Name;
    unsigned char Shape;
};

// Reads the scenario's live TS ice (Documents/CnCRemastered/tf_ts_ice.bin): every TS cell's ice tile and the cells
// TS's ice rules redress. A scenario without one, or a public build, leaves TS ice off.
void TF_Ts_Ice_Load(void);

void TF_Ts_Ice_Clear(void);

bool TF_Ts_Ice_Active(void);

// Cracks the TS cell over cell, or, when it is already cracked, breaks the 2x2 block ahead of facing as TS does
// (FACING_NONE breaks that cell alone). Adds the RA cells over the cells that crack and break.
void TF_Ts_Ice_Crack(CELL cell, FacingType facing, std::vector<CELL>& cracked, std::vector<CELL>& broken);

// Refreezes the TS cell over cell and its cracked neighbours; adds the RA cells over them.
void TF_Ts_Ice_Refreeze(CELL cell, std::vector<CELL>& refrozen);

// Redresses the TS cells over cracked and broken RA cells, after a saved game loads.
void TF_Ts_Ice_Restore(void);

// True when the cracked or broken ice at RA cell `cell` is drawn by its TS cell's tile, not as an overlay.
bool TF_Ts_Ice_Drawn(CELL cell);

// True when TS cell (x, y) has an ice tile other than the map's, drawn in place of the map's own.
bool TF_Ts_Ice_Redressed(int x, int y);

// The TS ice cells, and the draw of one whose tile differs from the map's; false when it shows the map's own.
int TF_Ts_Ice_Draw_Count(void);
bool TF_Ts_Ice_Draw(int index, TFTsIceDraw& draw);

// The draw of TS cell (x, y)'s ice when its tile differs from the map's; false otherwise.
bool TF_Ts_Ice_Draw_At(int x, int y, TFTsIceDraw& draw);

#endif
