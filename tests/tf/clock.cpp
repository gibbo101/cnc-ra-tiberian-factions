/*
**	The match's clock: Windows' tick count as the mod sees it, moved only by the match, so a seed and what
**	waits on it come out the same in each run.
*/
#include "clock.h"

#include <windows.h>

namespace
{
    DWORD Ticks = 0;

    DWORD WINAPI Match_Ticks(void)
    {
        return Ticks;
    }
} // namespace

// The linker takes these for the mod's calls ahead of the system library's own.
extern "C" {
DWORD(WINAPI* Tick_Count_Import)(void) asm("__imp__GetTickCount@0") = Match_Ticks;
DWORD(WINAPI* Time_Import)(void) asm("__imp__timeGetTime@0") = Match_Ticks;
}

void TF_Clock_Set(unsigned ticks)
{
    Ticks = ticks;
}
