#include "function.h"
#include "tf_ts_maps.h"

// Layouts in the TIBTS and TIBTSBLUE art, 12 growth stages each (scripts/ts_official_maps.py).
static const int TS_TIBERIUM_LAYOUTS = 8;

int TF_Ts_Tiberium_Frame(CELL cell, int stage)
{
    unsigned hash = (unsigned)cell * 2654435761u;
    return stage + 12 * (int)((hash >> 16) % TS_TIBERIUM_LAYOUTS);
}
