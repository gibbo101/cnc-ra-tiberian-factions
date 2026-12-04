/*
**	A stand-in for the TS height model's ramp lookup, for testing tilt on flat maps (docs/units-drawn-live.md). The
**	merge with the TS height model replaces this file.
*/
#include "function.h"

#if TF_DEV_BUILD
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

const int RAMPS = 16;
const int BAND_CELLS = 2;

/*
**	Reads tf_tilt_stub.txt once: a ramp type for every cell, or "band" for ramp types 1 to 16 in two-cell bands
**	west to east; -1 when there's no file.
*/
int Stub_Setting(void)
{
    static int setting = -2;
    if (setting != -2) {
        return setting;
    }
    setting = -1;
    const char* up = getenv("USERPROFILE");
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_tilt_stub.txt", up != NULL ? up : ".");
    FILE* f = fopen(path, "r");
    if (f != NULL) {
        char word[16] = "";
        if (fscanf(f, "%15s", word) == 1) {
            setting = strcmp(word, "band") == 0 ? 0 : atoi(word);
        }
        fclose(f);
    }
    return setting;
}

} // namespace

int TF_Height_Ramp_Type(COORDINATE coord)
{
    int setting = Stub_Setting();
    if (setting < 0) {
        return 0;
    }
    if (setting > 0) {
        return setting;
    }
    return 1 + (Cell_X(Coord_Cell(coord)) / BAND_CELLS) % RAMPS;
}

#endif
