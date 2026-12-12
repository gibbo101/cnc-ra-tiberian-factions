/*
**	Joiners' lobby colours, inside ClientG.exe 1.153.745903 (docs/lobby-colours.md). The host's LAN handler for a
**	colour request swaps with the holder only for the host; the patched check also swaps when the holder is an AI.
*/
#include "tf_lobby_colours.h"

#include <cstring>
#include <windows.h>

namespace
{

    // LANMultiplayerManagerClass's BCSetPlayerColorMessage handler, at the branch taken when another player holds the
    // colour: ecx is the holder's colour field, edx the requester's player entry, ebx free.
    const SIZE_T COLOUR_HELD = 0x79D0F8;
    const int COLOUR_HELD_BYTES = 35;

    // Refuse unless the requester is the host; else holder.colour = requester's colour, then on at 0x79D11B.
    const unsigned char STOCK[COLOUR_HELD_BYTES] = {
        0x8B, 0x4D, 0xF8, 0x39, 0x4D, 0xF4, 0x75, 0x34, 0x8B, 0x4D, 0x08, 0x3B, 0x4D, 0xE4, 0x75, 0x2C, 0x8B, 0x9F,
        0xF0, 0x01, 0x00, 0x00, 0x69, 0xC8, 0xA8, 0x00, 0x00, 0x00, 0x8B, 0x42, 0x68, 0x89, 0x44, 0x19, 0x68};

    // cmp byte [holder+0x5C] (is AI),0 / jne swap / the stock host test, ebx for ecx / swap: mov eax,[edx+68h] /
    // mov [ecx],eax / jmp 0x79D11B over six nops.
    const unsigned char SWAP_WITH_AI[COLOUR_HELD_BYTES] = {
        0x80, 0x79, 0xF4, 0x00, 0x75, 0x10, 0x8B, 0x5D, 0xF8, 0x39, 0x5D, 0xF4, 0x75, 0x2E, 0x8B, 0x5D, 0x08, 0x3B,
        0x5D, 0xE4, 0x75, 0x26, 0x8B, 0x42, 0x68, 0x89, 0x01, 0xEB, 0x06, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};

} // namespace

const char* TF_Lobby_Colours_Install(void)
{
    unsigned char* site = (unsigned char*)COLOUR_HELD;
    if (memcmp(site, SWAP_WITH_AI, COLOUR_HELD_BYTES) == 0) {
        return "lobby colours: already patched";
    }
    if (memcmp(site, STOCK, COLOUR_HELD_BYTES) != 0) {
        return "lobby colours: unknown launcher build, left alone";
    }
    DWORD old_protect = 0;
    if (!VirtualProtect(site, COLOUR_HELD_BYTES, PAGE_EXECUTE_READWRITE, &old_protect)) {
        return "lobby colours: could not unprotect, left alone";
    }
    memcpy(site, SWAP_WITH_AI, COLOUR_HELD_BYTES);
    DWORD unused = 0;
    VirtualProtect(site, COLOUR_HELD_BYTES, old_protect, &unused);
    FlushInstructionCache(GetCurrentProcess(), site, COLOUR_HELD_BYTES);
    return "lobby colours: a joiner can take an AI's colour";
}
