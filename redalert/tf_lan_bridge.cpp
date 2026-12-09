/*
**	LAN games between players on different networks, described in docs/lan-over-internet.md.
*/
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>

#include "tf_lan_bridge.h"
#include "tf_online.h"
#include "tf_settings.h"

#include <cstdio>
#include <cstring>

namespace {

const char PEERS_FILE[] = "tf_lan_peers.txt";
const char SWITCH_SECTION[] = "Lan";
const char SWITCH_KEY[] = "Internet";
const unsigned short LOBBY_PORT = 24298;
const unsigned short HELLO_PORT = 24299;
const unsigned short LOBBY_PORT_NET = (unsigned short)((LOBBY_PORT >> 8) | (LOBBY_PORT << 8));
const unsigned short HELLO_PORT_NET = (unsigned short)((HELLO_PORT >> 8) | (HELLO_PORT << 8));
const char HELLO_MAGIC[4] = {'T', 'F', 'L', 'B'};
const int HELLO_HEADER = 9; // magic, id, address count
const WORD SENDTO_ORDINAL = 20;
const int MAX_PEERS = 16;
const int MAX_OWN = 16;
const int MAX_NEIGHBOURS = 64;
const DWORD RELOAD_MS = 5000;
const DWORD NEIGHBOUR_MS = 30000;

typedef int(WSAAPI* SendtoFn)(SOCKET s, const char* buf, int len, int flags, const sockaddr* to, int tolen);
typedef int(WSAAPI* RecvfromFn)(SOCKET s, char* buf, int len, int flags, sockaddr* from, int* fromlen);
typedef SOCKET(WSAAPI* SocketFn)(int af, int type, int protocol);
typedef int(WSAAPI* BindFn)(SOCKET s, const sockaddr* name, int namelen);
typedef int(WSAAPI* SetsockoptFn)(SOCKET s, int level, int name, const char* value, int len);
typedef int(WSAAPI* ClosesocketFn)(SOCKET s);
typedef int(WSAAPI* GetAddrInfoFn)(const char* node, const char* service, const ADDRINFOA* hints, ADDRINFOA** res);
typedef void(WSAAPI* FreeAddrInfoFn)(ADDRINFOA* res);
typedef ULONG(WINAPI* GetAdaptersFn)(ULONG family, ULONG flags, void* reserved, IP_ADAPTER_ADDRESSES* out, ULONG* size);

SendtoFn RealSendto = NULL;
RecvfromFn Receive = NULL;
SocketFn OpenSocket = NULL;
BindFn Bind = NULL;
SetsockoptFn SetOption = NULL;
ClosesocketFn CloseSocket = NULL;
GetAddrInfoFn ResolveName = NULL;
FreeAddrInfoFn FreeResolved = NULL;

CRITICAL_SECTION Lock;
sockaddr_in Peers[MAX_PEERS];
int PeerCount = 0;
FILETIME PeersWritten = {0, 0};

volatile LONG Ticking = 0;
volatile LONG Resolving = 0;
bool Checked = false;
bool Enabled = false;
bool Hooked = false;
DWORD LastCheck = 0;

/*
**	An address a launcher on this network listed in its hello, and when.
*/
struct Neighbour
{
    ULONG Address;
    DWORD Heard;
};

DWORD HelloId = 0;
SOCKET HelloSocket = INVALID_SOCKET;
Neighbour Neighbours[MAX_NEIGHBOURS];
int NeighbourCount = 0;

/*
**	Reads the peers file on a thread of its own, since a host name can take seconds to resolve: one address or host
**	name per line, '#' starts a comment. A name that doesn't resolve is tried again at the next reload.
*/
DWORD WINAPI Resolve_Peers(void* written_at)
{
    FILETIME written = *(FILETIME*)written_at;
    delete (FILETIME*)written_at;
    char path[MAX_PATH];
    bool failed = !TF_Documents_Path(PEERS_FILE, path, sizeof(path));
    sockaddr_in found[MAX_PEERS];
    int count = 0;
    FILE* f = failed ? NULL : fopen(path, "r");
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
            } else {
                failed = true;
            }
        }
        fclose(f);
    }
    EnterCriticalSection(&Lock);
    memcpy(Peers, found, sizeof(found[0]) * count);
    PeerCount = count;
    PeersWritten = failed ? FILETIME{0, 0} : written;
    LeaveCriticalSection(&Lock);
    InterlockedExchange(&Resolving, 0);
    return 0;
}

/*
**	Starts a reread of the peers file when it has changed or a name failed last time. A missing file means no
**	peers, so the launcher behaves as stock.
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
    EnterCriticalSection(&Lock);
    bool same = CompareFileTime(&written, &PeersWritten) == 0;
    LeaveCriticalSection(&Lock);
    if (same || InterlockedCompareExchange(&Resolving, 1, 0) != 0) {
        return;
    }
    HANDLE thread = CreateThread(NULL, 0, &Resolve_Peers, new FILETIME(written), 0, NULL);
    if (thread != NULL) {
        CloseHandle(thread);
    } else {
        InterlockedExchange(&Resolving, 0);
    }
}

/*
**	This machine's IPv4 addresses on every adapter, a private network's such as Tailscale's included and
**	loopback left out. Returns how many it wrote.
*/
int Own_Addresses(ULONG* out, int max)
{
    static GetAdaptersFn list_adapters = NULL;
    if (list_adapters == NULL) {
        HMODULE iphlp = LoadLibraryA("iphlpapi.dll");
        list_adapters = iphlp != NULL ? (GetAdaptersFn)GetProcAddress(iphlp, "GetAdaptersAddresses") : NULL;
        if (list_adapters == NULL) {
            return 0;
        }
    }
    static char fixed[32768];
    char* buffer = fixed;
    ULONG size = sizeof(fixed);
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG result = list_adapters(AF_INET, flags, NULL, (IP_ADAPTER_ADDRESSES*)buffer, &size);
    if (result == ERROR_BUFFER_OVERFLOW && (buffer = (char*)malloc(size)) != NULL) {
        result = list_adapters(AF_INET, flags, NULL, (IP_ADAPTER_ADDRESSES*)buffer, &size);
    }
    if (result != NO_ERROR) {
        if (buffer != fixed) {
            free(buffer);
        }
        return 0;
    }
    IP_ADAPTER_ADDRESSES* adapters = (IP_ADAPTER_ADDRESSES*)buffer;
    int count = 0;
    for (IP_ADAPTER_ADDRESSES* a = adapters; a != NULL; a = a->Next) {
        for (IP_ADAPTER_UNICAST_ADDRESS* u = a->FirstUnicastAddress; u != NULL && count < max; u = u->Next) {
            const sockaddr_in* in = (const sockaddr_in*)u->Address.lpSockaddr;
            if (in->sin_family == AF_INET && (in->sin_addr.s_addr & 0xFF) != 127) {
                out[count++] = in->sin_addr.s_addr;
            }
        }
    }
    if (buffer != fixed) {
        free(buffer);
    }
    return count;
}

/*
**	Notes an address as heard on this network now, replacing the stalest entry when the table is full.
*/
void Remember_Neighbour(ULONG address, DWORD now)
{
    int slot = -1;
    for (int n = 0; n < NeighbourCount && slot < 0; ++n) {
        if (Neighbours[n].Address == address) {
            slot = n;
        }
    }
    if (slot < 0 && NeighbourCount < MAX_NEIGHBOURS) {
        slot = NeighbourCount++;
    }
    if (slot < 0) {
        slot = 0;
        for (int n = 1; n < NeighbourCount; ++n) {
            if (now - Neighbours[n].Heard > now - Neighbours[slot].Heard) {
                slot = n;
            }
        }
    }
    Neighbours[slot].Address = address;
    Neighbours[slot].Heard = now;
}

/*
**	Takes another launcher's hello: every address it lists is on this network.
*/
void Take_Hello(const char* packet, int length)
{
    if (length < HELLO_HEADER || memcmp(packet, HELLO_MAGIC, sizeof(HELLO_MAGIC)) != 0) {
        return;
    }
    DWORD id;
    memcpy(&id, packet + 4, sizeof(id));
    int count = (unsigned char)packet[8];
    if (id == HelloId || count > MAX_OWN || length != HELLO_HEADER + count * 4) {
        return;
    }
    DWORD now = GetTickCount();
    EnterCriticalSection(&Lock);
    for (int i = 0; i < count; ++i) {
        ULONG address;
        memcpy(&address, packet + HELLO_HEADER + i * 4, sizeof(address));
        Remember_Neighbour(address, now);
    }
    LeaveCriticalSection(&Lock);
}

/*
**	The hello socket's thread: takes every hello for the life of the launcher.
*/
DWORD WINAPI Hello_Listen(void*)
{
    char packet[256];
    for (;;) {
        sockaddr_in from;
        int size = sizeof(from);
        int got = Receive(HelloSocket, packet, sizeof(packet), 0, (sockaddr*)&from, &size);
        if (got == SOCKET_ERROR) {
            Sleep(1000);
            continue;
        }
        Take_Hello(packet, got);
    }
}

/*
**	Opens the hello socket and its thread the first time; false when the port can't be had.
*/
bool Open_Hello(void)
{
    if (HelloSocket != INVALID_SOCKET) {
        return true;
    }
    SOCKET s = OpenSocket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        return false;
    }
    BOOL yes = TRUE;
    SetOption(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));
    SetOption(s, SOL_SOCKET, SO_BROADCAST, (const char*)&yes, sizeof(yes));
    sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_port = HELLO_PORT_NET;
    if (Bind(s, (const sockaddr*)&local, sizeof(local)) != 0) {
        CloseSocket(s);
        return false;
    }
    HelloId = GetTickCount() ^ (GetCurrentProcessId() << 16);
    HelloSocket = s;
    HANDLE thread = CreateThread(NULL, 0, &Hello_Listen, NULL, 0, NULL);
    if (thread != NULL) {
        CloseHandle(thread);
    }
    return true;
}

/*
**	Broadcasts this launcher's hello, its own addresses, on its own network.
*/
void Send_Hello(void)
{
    if (!Open_Hello()) {
        return;
    }
    ULONG own[MAX_OWN];
    int count = Own_Addresses(own, MAX_OWN);
    char packet[HELLO_HEADER + MAX_OWN * 4];
    memcpy(packet, HELLO_MAGIC, sizeof(HELLO_MAGIC));
    memcpy(packet + 4, &HelloId, sizeof(HelloId));
    packet[8] = (char)count;
    memcpy(packet + HELLO_HEADER, own, count * 4);
    sockaddr_in everyone;
    memset(&everyone, 0, sizeof(everyone));
    everyone.sin_family = AF_INET;
    everyone.sin_port = HELLO_PORT_NET;
    everyone.sin_addr.s_addr = INADDR_BROADCAST;
    RealSendto(HelloSocket, packet, HELLO_HEADER + count * 4, 0, (const sockaddr*)&everyone, sizeof(everyone));
}

/*
**	True while a hello on this network has listed the address within NEIGHBOUR_MS; the caller holds Lock.
*/
bool Is_Neighbour(ULONG address, DWORD now)
{
    for (int n = 0; n < NeighbourCount; ++n) {
        if (Neighbours[n].Address == address && now - Neighbours[n].Heard < NEIGHBOUR_MS) {
            return true;
        }
    }
    return false;
}

/*
**	At most every RELOAD_MS while the launcher broadcasts: reads the Settings switch and, while it is on, the
**	peers file, then sends a hello. One thread at a time; another caller skips it.
*/
void Tick(DWORD now)
{
    if (InterlockedCompareExchange(&Ticking, 1, 0) != 0) {
        return;
    }
    if (!Checked || now - LastCheck >= RELOAD_MS) {
        Checked = true;
        LastCheck = now;
        Enabled = TF_Setting_On(SWITCH_SECTION, SWITCH_KEY);
        if (Enabled) {
            Reload_Peers();
            Send_Hello();
        }
    }
    InterlockedExchange(&Ticking, 0);
}

/*
**	The launcher's sendto: sends as asked, and while the switch is on a lobby broadcast also goes to every
**	listed peer not on this network, from the same socket, so peers answer the launcher on the lobby port.
*/
int WSAAPI Bridged_Sendto(SOCKET s, const char* buf, int len, int flags, const sockaddr* to, int tolen)
{
    if (to == NULL || tolen < (int)sizeof(sockaddr_in) || to->sa_family != AF_INET) {
        return RealSendto(s, buf, len, flags, to, tolen);
    }
    if (TF_Online_Sendto(s, buf, len, (const sockaddr_in*)to)) {
        return len;
    }
    int sent = RealSendto(s, buf, len, flags, to, tolen);
    const sockaddr_in* dest = (const sockaddr_in*)to;
    if (dest->sin_port != LOBBY_PORT_NET || dest->sin_addr.s_addr != INADDR_BROADCAST) {
        return sent;
    }
    DWORD now = GetTickCount();
    Tick(now);
    if (!Enabled) {
        return sent;
    }
    sockaddr_in peers[MAX_PEERS];
    int count = 0;
    EnterCriticalSection(&Lock);
    for (int i = 0; i < PeerCount; ++i) {
        if (!Is_Neighbour(Peers[i].sin_addr.s_addr, now)) {
            peers[count++] = Peers[i];
        }
    }
    LeaveCriticalSection(&Lock);
    for (int i = 0; i < count; ++i) {
        RealSendto(s, buf, len, flags, (const sockaddr*)&peers[i], sizeof(peers[i]));
    }
    return sent;
}

} // namespace

void** TF_Launcher_Import_Slot(const char* dll, unsigned short ordinal)
{
    BYTE* base = (BYTE*)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir.VirtualAddress == 0) {
        return NULL;
    }
    for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); d->Name != 0; ++d) {
        if (_stricmp((const char*)(base + d->Name), dll) != 0 || d->OriginalFirstThunk == 0) {
            continue;
        }
        IMAGE_THUNK_DATA* names = (IMAGE_THUNK_DATA*)(base + d->OriginalFirstThunk);
        IMAGE_THUNK_DATA* slots = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
        for (; names->u1.AddressOfData != 0; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) && IMAGE_ORDINAL(names->u1.Ordinal) == ordinal) {
                return (void**)&slots->u1.Function;
            }
        }
    }
    return NULL;
}

const char* TF_Lan_Bridge_Install(void)
{
    HMODULE ws2 = GetModuleHandleA("ws2_32.dll");
    if (ws2 == NULL) {
        return "lan bridge: no ws2_32, left alone";
    }
    ResolveName = (GetAddrInfoFn)GetProcAddress(ws2, "getaddrinfo");
    FreeResolved = (FreeAddrInfoFn)GetProcAddress(ws2, "freeaddrinfo");
    Receive = (RecvfromFn)GetProcAddress(ws2, "recvfrom");
    OpenSocket = (SocketFn)GetProcAddress(ws2, "socket");
    Bind = (BindFn)GetProcAddress(ws2, "bind");
    SetOption = (SetsockoptFn)GetProcAddress(ws2, "setsockopt");
    CloseSocket = (ClosesocketFn)GetProcAddress(ws2, "closesocket");
    SendtoFn stock = (SendtoFn)GetProcAddress(ws2, "sendto");
    void** slot = TF_Launcher_Import_Slot("WS2_32.dll", SENDTO_ORDINAL);
    if (ResolveName == NULL || FreeResolved == NULL || Receive == NULL || OpenSocket == NULL || Bind == NULL
        || SetOption == NULL || CloseSocket == NULL || stock == NULL || slot == NULL || *slot != (void*)stock) {
        return "lan bridge: unknown launcher imports, left alone";
    }
    InitializeCriticalSection(&Lock);
    RealSendto = stock;
    DWORD old;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        return "lan bridge: could not patch";
    }
    *slot = (void*)&Bridged_Sendto;
    VirtualProtect(slot, sizeof(*slot), old, &old);
    Hooked = true;
    return "lan bridge: on";
}

bool TF_Lan_Bridge_Hooked(void)
{
    return Hooked;
}
