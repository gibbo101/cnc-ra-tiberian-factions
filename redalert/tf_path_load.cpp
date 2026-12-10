/*
**	The pathfinder's load and the stretched retry delay it sets.
*/
#include "function.h"
#include "tf_path_load.h"

namespace
{
    const long TF_PATH_EXPANSION_BUDGET = 8000; // A* cells expanded per tick before retries stretch
    const int TF_PATH_RETRY_STRETCH_MAX = 8;
    const int TF_PATH_RETRY_TICKS_MAX = 60; // under the 75-tick window that tells a stuck unit from a slow one
    const int TF_PATH_LOAD_SMOOTHING = 16; // ticks: the running average's weight

    long ThisTick;
    long Smoothed; // TF_PATH_LOAD_SMOOTHING times the average
    long LastFrame = -1;
} // namespace

// Counts one A* search's expanded cells toward this tick's load.
void TF_Path_Load_Note(int expansions)
{
    ThisTick += expansions;
}

// Folds the tick's load into the running average once per logic tick; a new match starts from none.
void TF_Path_Load_Tick(long frame)
{
    if (frame <= LastFrame) {
        Smoothed = 0;
    }
    LastFrame = frame;
    Smoothed += ThisTick - Smoothed / TF_PATH_LOAD_SMOOTHING;
    ThisTick = 0;
}

// The average A* cells expanded per tick over recent ticks.
long TF_Path_Load_Average(void)
{
    return Smoothed / TF_PATH_LOAD_SMOOTHING;
}

// The base retry delay, stretched by how far the average load runs over budget: at most eight times, and never
// past TF_PATH_RETRY_TICKS_MAX.
int TF_Path_Retry_Delay(int base_ticks)
{
    long load = TF_Path_Load_Average();
    if (load <= TF_PATH_EXPANSION_BUDGET) {
        return base_ticks;
    }
    long most = (long)base_ticks * TF_PATH_RETRY_STRETCH_MAX;
    if (most > TF_PATH_RETRY_TICKS_MAX) {
        most = (base_ticks > TF_PATH_RETRY_TICKS_MAX) ? base_ticks : TF_PATH_RETRY_TICKS_MAX;
    }
    if (load >= TF_PATH_EXPANSION_BUDGET * TF_PATH_RETRY_STRETCH_MAX) {
        return (int)most;
    }
    long stretched = (long)base_ticks * load / TF_PATH_EXPANSION_BUDGET;
    return (int)(stretched < most ? stretched : most);
}
