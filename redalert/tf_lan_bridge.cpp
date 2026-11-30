/*
**	LAN games between players on different networks, described in docs/lan-over-internet.md.
*/
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "tf_lan_bridge.h"
#include "tf_settings.h"

#include <cstdio>
#include <cstring>

namespace {

const char PEERS_FILE[] = "tf_lan_peers.txt";
const unsigned short LOBBY_PORT = 24298;
const unsigned short LOBBY_PORT_NET = (unsigned short)((LOBBY_PORT >> 8) | (LOBBY_PORT << 8));
const WORD SENDTO_ORDINAL = 20;
const int MAX_PEERS = 16;
const DWORD RELOAD_MS = 5000;

typedef int(WSAAPI* SendtoFn)(SOCKET s, const char* buf, int len, int flags, const sockaddr* to, int tolen);
typedef int(WSAAPI* GetAddrInfoFn)(const char* node, const char* service, const ADDRINFOA* hints, ADDRINFOA** res);
typedef void(WSAAPI* FreeAddrInfoFn)(ADDRINFOA* res);

SendtoFn RealSendto = NULL;
GetAddrInfoFn ResolveName = NULL;
FreeAddrInfoFn FreeResolved = NULL;

sockaddr_in Peers[MAX_PEERS];
int PeerCount = 0;
FILETIME PeersWritten = {0, 0};
DWORD LastCheck = 0;
CRITICAL_SECTION PeersLock;

/*
**	Rereads the peers file when it has changed: one address or host name per line, '#' starts a
**	comment. A missing file means no peers, so the launcher behaves as stock.
*/
void Reload_Peers(void)
{
    char path[MAX_PATH];
    if (!TF_Documents_Path(PEERS_FILE, path, sizeof(path))) {
        return;
    }
    WIN32_FILE_ATTRIBUTE_DATA info;
    FILETIME written = {0, 0};
    if (GetFileAttributesExA(path, GetFileExInfoStandard, &info)) {
        written = info.ftLastWriteTime;
    }
    if (CompareFileTime(&written, &PeersWritten) == 0) {
        return;
    }
    PeersWritten = written;

    sockaddr_in found[MAX_PEERS];
    int count = 0;
    FILE* f = fopen(path, "r");
    if (f != NULL) {
        char line[256];
        while (count < MAX_PEERS && fgets(line, sizeof(line), f) != NULL) {
            line[strcspn(line, "#\r\n")] = 0;
            char* name = line + strspn(line, " \t");
            name[strcspn(name, " \t")] = 0;
            if (name[0] == 0) {
                continue;
            }
            ADDRINFOA hints;
            memset(&hints, 0, sizeof(hints));
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_DGRAM;
            ADDRINFOA* result = NULL;
            if (ResolveName(name, NULL, &hints, &result) == 0 && result != NULL) {
                found[count] = *(const sockaddr_in*)result->ai_addr;
                found[count].sin_port = LOBBY_PORT_NET;
                ++count;
                FreeResolved(result);
            }
        }
        fclose(f);
    }
    EnterCriticalSection(&PeersLock);
    memcpy(Peers, found, sizeof(found[0]) * count);
    PeerCount = count;
    LeaveCriticalSection(&PeersLock);
}

/*
**	The launcher's sendto: sends as asked, and a lobby broadcast goes to every listed peer too,
**	from the same socket, so peers answer the launcher on the lobby port.
*/
int WSAAPI Bridged_Sendto(SOCKET s, const char* buf, int len, int flags, const sockaddr* to, int tolen)
{
    int sent = RealSendto(s, buf, len, flags, to, tolen);
    if (to == NULL || tolen < (int)sizeof(sockaddr_in) || to->sa_family != AF_INET) {
        return sent;
    }
    const sockaddr_in* dest = (const sockaddr_in*)to;
    if (dest->sin_port != LOBBY_PORT_NET || dest->sin_addr.s_addr != INADDR_BROADCAST) {
        return sent;
    }
    DWORD now = GetTickCount();
    if (now - LastCheck >= RELOAD_MS) {
        LastCheck = now;
        Reload_Peers();
    }
    sockaddr_in peers[MAX_PEERS];
    EnterCriticalSection(&PeersLock);
    int count = PeerCount;
    memcpy(peers, Peers, sizeof(peers[0]) * count);
    LeaveCriticalSection(&PeersLock);
    for (int i = 0; i < count; ++i) {
        RealSendto(s, buf, len, flags, (const sockaddr*)&peers[i], sizeof(peers[i]));
    }
    return sent;
}

/*
**	The launcher's import slot for WS2_32 sendto, which it imports by ordinal; NULL when absent.
*/
void** Sendto_Slot(void)
{
    BYTE* base = (BYTE*)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir.VirtualAddress == 0) {
        return NULL;
    }
    for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); d->Name != 0; ++d) {
        if (_stricmp((const char*)(base + d->Name), "WS2_32.dll") != 0 || d->OriginalFirstThunk == 0) {
            continue;
        }
        IMAGE_THUNK_DATA* names = (IMAGE_THUNK_DATA*)(base + d->OriginalFirstThunk);
        IMAGE_THUNK_DATA* slots = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
        for (; names->u1.AddressOfData != 0; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) && IMAGE_ORDINAL(names->u1.Ordinal) == SENDTO_ORDINAL) {
                return (void**)&slots->u1.Function;
            }
        }
    }
    return NULL;
}

} // namespace

const char* TF_Lan_Bridge_Install(void)
{
    HMODULE ws2 = GetModuleHandleA("ws2_32.dll");
    if (ws2 == NULL) {
        return "lan bridge: no ws2_32, left alone";
    }
    ResolveName = (GetAddrInfoFn)GetProcAddress(ws2, "getaddrinfo");
    FreeResolved = (FreeAddrInfoFn)GetProcAddress(ws2, "freeaddrinfo");
    SendtoFn stock = (SendtoFn)GetProcAddress(ws2, "sendto");
    void** slot = Sendto_Slot();
    if (ResolveName == NULL || FreeResolved == NULL || stock == NULL || slot == NULL || *slot != (void*)stock) {
        return "lan bridge: unknown launcher imports, left alone";
    }
    InitializeCriticalSection(&PeersLock);
    RealSendto = stock;
    DWORD old;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        return "lan bridge: could not patch";
    }
    *slot = (void*)&Bridged_Sendto;
    VirtualProtect(slot, sizeof(*slot), old, &old);
    return "lan bridge: on";
}
