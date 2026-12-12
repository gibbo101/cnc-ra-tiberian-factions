/*
**	TF Online's relay: each Steam player in the lobby stands at a loopback address of its own, and the launcher's
**	LAN game to that address travels over Steam (docs/tf-online.md).
*/
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "tf_build.h"
#include "tf_online.h"
#include "tf_lan_bridge.h"
#include "tf_settings.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

typedef unsigned long long u64;

typedef SOCKET(WSAAPI* SocketFn)(int af, int type, int protocol);
typedef int(WSAAPI* BindFn)(SOCKET s, const sockaddr* name, int len);
typedef int(WSAAPI* SetsockoptFn)(SOCKET s, int level, int name, const char* value, int len);
typedef int(WSAAPI* SendtoFn)(SOCKET s, const char* buf, int len, int flags, const sockaddr* to, int tolen);
typedef int(WSAAPI* RecvfromFn)(SOCKET s, char* buf, int len, int flags, sockaddr* from, int* fromlen);
typedef int(WSAAPI* SelectFn)(int n, fd_set* r, fd_set* w, fd_set* e, const timeval* t);
typedef int(WSAAPI* ConnectFn)(SOCKET s, const sockaddr* name, int len);
typedef int(WSAAPI* FdIsSetFn)(SOCKET s, fd_set* set);
typedef int(WSAAPI* ClosesocketFn)(SOCKET s);

typedef void*(__cdecl* AccessorFn)(void);
typedef u64(__cdecl* CreateLobbyFn)(void* mm, int type, int max_members);
typedef bool(__cdecl* SetLobbyDataFn)(void* mm, u64 lobby, const char* key, const char* value);
typedef void(__cdecl* StringFilterFn)(void* mm, const char* key, const char* value, int comparison);
typedef void(__cdecl* DistanceFilterFn)(void* mm, int filter);
typedef u64(__cdecl* RequestLobbyListFn)(void* mm);
typedef u64(__cdecl* LobbyByIndexFn)(void* mm, int index);
typedef u64(__cdecl* JoinLobbyFn)(void* mm, u64 lobby);
typedef int(__cdecl* MemberCountFn)(void* mm, u64 lobby);
typedef u64(__cdecl* MemberByIndexFn)(void* mm, u64 lobby, int index);
typedef u64(__cdecl* GetSteamIdFn)(void* user);
typedef bool(__cdecl* CallDoneFn)(void* utils, u64 call, bool* failed);
typedef bool(__cdecl* CallResultFn)(void* utils, u64 call, void* out, int size, int expected, bool* failed);
typedef int(__cdecl* SendToUserFn)(void* msgs, const void* identity, const void* data, unsigned size, int flags, int channel);
typedef int(__cdecl* ReceiveFn)(void* msgs, int channel, void** out, int max);
typedef bool(__cdecl* AcceptFn)(void* msgs, const void* identity);
typedef void(__cdecl* ReleaseFn)(void* message);
typedef void(__cdecl* InitRelayFn)(void* utils);
typedef bool(__cdecl* SetGlobalIntFn)(void* utils, int config, int value);
typedef int(__cdecl* SessionInfoFn)(void* msgs, const void* identity, void* info, void* status);
typedef bool(__cdecl* LoggedOnFn)(void* user);
typedef const char*(__cdecl* PersonaNameFn)(void* friends);
typedef const char*(__cdecl* FriendNameFn)(void* friends, u64 id);
typedef const char*(__cdecl* GetLobbyDataFn)(void* mm, u64 lobby, const char* key);
typedef void(__cdecl* LeaveLobbyFn)(void* mm, u64 lobby);
typedef u64(__cdecl* LobbyOwnerFn)(void* mm, u64 lobby);
typedef bool(__cdecl* SetJoinableFn)(void* mm, u64 lobby, bool joinable);
typedef void(__cdecl* ResultCountFn)(void* mm, int max);

const WORD CONNECT_ORDINAL = 4;
const unsigned short LOBBY_PORT = 24298;
const int CHANNEL_LOBBY = 78;
const int CHANNEL_MATCH = 79;
const int CHANNEL_HELLO = 80;
const int SEND_FLAGS = 1 | 32; // unreliable, no Nagle, restart a broken session
const int LOBBY_PUBLIC = 2;
const int DISTANCE_WORLDWIDE = 3;
const int CB_LOBBY_ENTER = 504;
const int CB_LOBBY_MATCH_LIST = 510;
const int CB_LOBBY_CREATED = 513;
const int MAX_REMOTES = 16;
const int FIRST_LOOPBACK = 2; // remotes take 127.0.0.2 upward; the launcher itself is 127.0.0.1
const int LAST_LOOPBACK = 254;
const int MAX_LISTENERS = 4;
const int MAX_FLOWS = 8;
const int MESSAGE_SENDER = 20; // the sender's SteamID64 in SteamNetworkingMessage_t
const int MATCH_HEADER = 6;
const char PROTOCOL[] = "2";
const char KEY_PROTOCOL[] = "tf_online_proto";
const char KEY_HOST[] = "tf_host";
const char KEY_PLAYERS[] = "tf_players";
const char KEY_VERSION[] = "tf_version";
const char KEY_MAP[] = "tf_map";
const char KEY_ADDONS[] = "tf_addons";
const char KEY_STATE[] = "tf_state";
const char KEY_CODE[] = "tf_code"; // a private game's lobby code; empty for a public game
const int CODE_SIZE = 8;
const int GAME_MAX_MEMBERS = 8;
const DWORD LIST_MS = 10000;
const DWORD MEMBERS_MS = 2000;
const DWORD PLAYING_MS = 5000;
const DWORD IDLE_MS = 45000;
const DWORD JOIN_GRACE_MS = 60000;
const DWORD BIND_RETRY_MS = 2000;
const DWORD LOG_LIMIT = 1024 * 1024;
const unsigned short SERVER_PORT_FIRST = 16000; // the launcher's instance servers, InstanceLog_<port>.txt
const unsigned short SERVER_PORT_LAST = 16031;
const int CONFIG_ICE_ENABLE = 104; // k_ESteamNetworkingConfig_P2P_Transport_ICE_Enable
const int ICE_DISABLE = 0;         // no direct connections: no player sees another's IP address

enum
{
    COMMAND_NONE = 0,
    COMMAND_HOST = 1,
    COMMAND_JOIN = 2,
    COMMAND_LEAVE = 4,
    COMMAND_REFRESH = 8,
    COMMAND_JOIN_CODE = 16
};

#pragma pack(push, 8)
struct Identity
{
    int Type;
    int Size;
    union
    {
        u64 SteamId;
        char Raw[128];
    };
};
struct LobbyCreated
{
    int Result;
    u64 Lobby;
};
struct LobbyEnter
{
    u64 Lobby;
    unsigned Permissions;
    bool Locked;
    unsigned Response;
};
#pragma pack(pop)

/*
**	A launcher socket on this machine that stands in for a Steam player's server port, and the local client using it.
*/
struct Listener
{
    unsigned short Port;
    SOCKET Sock;
    sockaddr_in Client;
    bool HasClient;
};

/*
**	A socket that carries a Steam player's client to a server port on this machine.
*/
struct Flow
{
    unsigned short ServerPort;
    unsigned short ClientPort;
    SOCKET Sock;
    DWORD Used;
};

struct Remote
{
    u64 Id;
    ULONG Address;
    SOCKET Lobby;
    Listener Listeners[MAX_LISTENERS];
    int ListenerCount;
    DWORD BindFailedAt;
    Flow Flows[MAX_FLOWS];
    int FlowCount;
#if TF_DEV_BUILD || TF_BETA_BUILD
    int Route;     // the route last logged: 0 none yet, 1 direct, 2 relayed
    int SpikePeak; // the highest ping of the spike in progress; 0 outside one
    DWORD SpikeFrom;
#endif
};

SocketFn OpenSocket;
BindFn Bind;
SetsockoptFn SetOption;
SendtoFn RealSendto;
RecvfromFn Receive;
SelectFn Select;
ConnectFn RealConnect;
FdIsSetFn IsSet;
ClosesocketFn CloseSocket;

void* Mm;
void* Utils;
void* Msgs;
CallDoneFn CallDone;
CallResultFn CallResult;
SendToUserFn SendToUser;
ReceiveFn ReceiveMessages;
AcceptFn Accept;
ReleaseFn Release;
MemberCountFn MemberCount;
MemberByIndexFn MemberByIndex;
SessionInfoFn SessionInfo;
CreateLobbyFn CreateLobby;
SetLobbyDataFn SetLobbyData;
GetLobbyDataFn LobbyData;
StringFilterFn StringFilter;
DistanceFilterFn DistanceFilter;
ResultCountFn ResultCount;
RequestLobbyListFn RequestLobbyList;
LobbyByIndexFn LobbyByIndex;
JoinLobbyFn JoinLobby;
LeaveLobbyFn LeaveLobby;
LobbyOwnerFn LobbyOwner;
SetJoinableFn SetJoinable;
GetSteamIdFn GetSteamId;
LoggedOnFn LoggedOn;
PersonaNameFn PersonaName;
FriendNameFn FriendName;
void* User_;
void* Friends;

volatile bool Ready = false;
volatile bool OnSteam = false;
volatile bool InGame = false;
volatile bool PageOpen = false;
volatile LONG Command = COMMAND_NONE;
volatile u64 CommandLobby = 0;
char CommandCode[CODE_SIZE] = "";
char Code[CODE_SIZE] = "";
char PublishedCode[CODE_SIZE] = "";
char JoinedHost[64] = "";
volatile LONG Generation = 0;
volatile LONG Completed = 0;
volatile bool CompletedOk = false;
u64 HostId = 0;
volatile DWORD LastActivity = 0;
volatile DWORD LastMatch = 0;
volatile bool MatchPlayed = false; // match traffic seen since this player last hosted or joined
bool Hosting = false;
u64 Self = 0;
u64 Lobby = 0;
DWORD JoinedAt = 0;
DWORD MembersRead = 0;
int PublishedCount = -1;
char MapInfo[TF_ONLINE_MAP_SIZE] = "";
char PublishedMap[TF_ONLINE_MAP_SIZE] = "";
bool PublishedPlaying = false;
char Version[32] = "?";
char Addons[256] = "";
char Status[160] = "";
TF_Online_Game Games[TF_ONLINE_MAX_GAMES];
int GameCount = 0;
SOCKET LobbySocket = INVALID_SOCKET;
CRITICAL_SECTION Lock;
Remote Remotes[MAX_REMOTES];
int RemoteCount = 0;
int NextLoopback = FIRST_LOOPBACK;

#if TF_DEV_BUILD || TF_BETA_BUILD
long Counts[6]; // lobby out/in, match out/in, dropped, injected
FILE* Log = NULL;

/*
**	Counts a relayed or dropped datagram for the log's stats line.
*/
void Count(int what)
{
    InterlockedIncrement(&Counts[what]);
}

/*
**	A timestamped line in tf_online.log, written whole so lines from two threads never mix.
*/
void Note(const char* format, ...)
{
    if (Log == NULL) {
        return;
    }
    char line[512];
    SYSTEMTIME t;
    GetLocalTime(&t);
    int used = snprintf(line, sizeof(line), "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list args;
    va_start(args, format);
    vsnprintf(line + used, sizeof(line) - used - 1, format, args);
    va_end(args);
    strcat(line, "\n");
    fputs(line, Log);
    fflush(Log);
}

/*
**	Opens the log for appending, first moving one over 1 MB to tf_online.old.log, so old sessions never pile up.
*/
void Start_Log(const char* path)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (GetFileAttributesExA(path, GetFileExInfoStandard, &data)
        && (data.nFileSizeHigh != 0 || data.nFileSizeLow > LOG_LIMIT)) {
        char old[MAX_PATH];
        if (TF_Documents_Path("tf_online.old.log", old, sizeof(old))) {
            MoveFileExA(path, old, MOVEFILE_REPLACE_EXISTING);
        }
    }
    Log = fopen(path, "a");
}
#else
void Count(int)
{
}

void Note(const char*, ...)
{
}
#endif

/*
**	Logs one lobby datagram (where it went, its size and bytes, all of a short one), the first 3000 of a session.
*/
void Note_Datagram(const char* what, ULONG address, unsigned short port, const char* buf, int len)
{
#if TF_DEV_BUILD || TF_BETA_BUILD
    static LONG noted = 0;
    if (InterlockedIncrement(&noted) > 3000) {
        return;
    }
    int shown = len <= 120 ? len : 16;
    char bytes[3 * 120 + 1] = "";
    for (int i = 0; i < shown; ++i) {
        snprintf(bytes + 3 * i, 4, "%02X ", (unsigned char)buf[i]);
    }
    Note("%s %lu.%lu.%lu.%lu:%u len %d: %s", what, address & 0xFF, (address >> 8) & 0xFF, (address >> 16) & 0xFF,
         address >> 24, port, len, bytes);
#else
    (void)what, (void)address, (void)port, (void)buf, (void)len;
#endif
}

/*
**	Milliseconds from `then` to `now`; a `then` stamped a moment later on another thread counts as no time.
*/
LONG Elapsed(DWORD now, DWORD then)
{
    LONG gap = (LONG)(now - then);
    return gap > 0 ? gap : 0;
}

/*
**	A port between host and network byte order.
*/
unsigned short Swap(unsigned short v)
{
    return (unsigned short)((v >> 8) | (v << 8));
}

/*
**	An IPv4 address and host-order port as a sockaddr.
*/
sockaddr_in Address_Of(ULONG address, unsigned short port)
{
    sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = address;
    a.sin_port = Swap(port);
    return a;
}

/*
**	The loopback address 127.0.0.n.
*/
ULONG Loopback(int n)
{
    return 127u | ((ULONG)n << 24);
}

/*
**	A Steam networking identity for a SteamID.
*/
Identity User(u64 id)
{
    Identity who;
    memset(&who, 0, sizeof(who));
    who.Type = 16;
    who.Size = 8;
    who.SteamId = id;
    return who;
}

/*
**	Sends one unreliable Steam message to a player on a relay channel.
*/
void Send(u64 to, int channel, const void* data, int size)
{
    Identity who = User(to);
    SendToUser(Msgs, &who, data, size, SEND_FLAGS, channel);
}

/*
**	A UDP socket bound to address:port, SO_REUSEADDR set; INVALID_SOCKET when the bind fails.
*/
SOCKET Bound_Socket(ULONG address, unsigned short port)
{
    SOCKET s = OpenSocket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        return s;
    }
    BOOL yes = TRUE;
    SetOption(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));
    sockaddr_in local = Address_Of(address, port);
    if (Bind(s, (const sockaddr*)&local, sizeof(local)) != 0) {
        CloseSocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

/*
**	The remote standing at a loopback address; NULL for none. Caller holds Lock.
*/
Remote* Remote_At(ULONG address)
{
    for (int i = 0; i < RemoteCount; ++i) {
        if (Remotes[i].Address == address) {
            return &Remotes[i];
        }
    }
    return NULL;
}

/*
**	The remote for a Steam player already mapped; NULL for none. Caller holds Lock.
*/
Remote* Remote_Of(u64 id)
{
    for (int i = 0; i < RemoteCount; ++i) {
        if (Remotes[i].Id == id) {
            return &Remotes[i];
        }
    }
    return NULL;
}

/*
**	The remote for a Steam player, given the next unused loopback address the first time, so a departed player's
**	address isn't reused within a game; caller holds Lock.
*/
Remote* Remote_For(u64 id)
{
    for (int i = 0; i < RemoteCount; ++i) {
        if (Remotes[i].Id == id) {
            return &Remotes[i];
        }
    }
    if (RemoteCount == MAX_REMOTES) {
        return NULL;
    }
    Remote* r = &Remotes[RemoteCount];
    memset(r, 0, sizeof(*r));
    r->Id = id;
    while (r->Address == 0) {
        NextLoopback = NextLoopback > LAST_LOOPBACK ? FIRST_LOOPBACK : NextLoopback;
        r->Address = Remote_At(Loopback(NextLoopback)) == NULL ? Loopback(NextLoopback) : 0;
        ++NextLoopback;
    }
    r->Lobby = Bound_Socket(r->Address, LOBBY_PORT);
    bool lobby_port = r->Lobby != INVALID_SOCKET;
    if (!lobby_port) {
        r->Lobby = Bound_Socket(r->Address, 0);
    }
    ++RemoteCount;
    Note("remote %llu = 127.0.0.%lu, lobby socket %s", id, r->Address >> 24, lobby_port ? "on 24298" : "on a spare port");
    return r;
}

/*
**	Binds the stand-in for a remote's server port before the launcher first sends to it; caller holds Lock.
*/
Listener* Listener_For(Remote* r, unsigned short port, bool create)
{
    for (int i = 0; i < r->ListenerCount; ++i) {
        if (r->Listeners[i].Port == port) {
            return &r->Listeners[i];
        }
    }
    if (!create || r->ListenerCount == MAX_LISTENERS
        || (r->BindFailedAt != 0 && Elapsed(GetTickCount(), r->BindFailedAt) < (LONG)BIND_RETRY_MS)) {
        return NULL;
    }
    Listener* l = &r->Listeners[r->ListenerCount];
    memset(l, 0, sizeof(*l));
    l->Port = port;
    l->Sock = Bound_Socket(r->Address, port);
    Note("listener for %llu port %u: %s", r->Id, port, l->Sock != INVALID_SOCKET ? "bound" : "BIND FAILED");
    if (l->Sock == INVALID_SOCKET) {
        r->BindFailedAt = GetTickCount() | 1;
        return NULL;
    }
    ++r->ListenerCount;
    return l;
}

/*
**	The socket that carries a remote's client to a local server port; caller holds Lock.
*/
Flow* Flow_For(Remote* r, unsigned short server_port, unsigned short client_port)
{
    for (int i = 0; i < r->FlowCount; ++i) {
        if (r->Flows[i].ServerPort == server_port && r->Flows[i].ClientPort == client_port) {
            return &r->Flows[i];
        }
    }
    Flow* f = &r->Flows[r->FlowCount];
    if (r->FlowCount == MAX_FLOWS) {
        f = &r->Flows[0];
        for (int i = 1; i < r->FlowCount; ++i) {
            f = (LONG)(r->Flows[i].Used - f->Used) < 0 ? &r->Flows[i] : f;
        }
        CloseSocket(f->Sock);
        --r->FlowCount;
        *f = r->Flows[r->FlowCount];
        f = &r->Flows[r->FlowCount];
    }
    f->ServerPort = server_port;
    f->ClientPort = client_port;
    f->Sock = Bound_Socket(r->Address, 0);
    f->Used = GetTickCount();
    Note("flow for %llu: client port %u to local %u: %s", r->Id, client_port, server_port,
         f->Sock != INVALID_SOCKET ? "open" : "FAILED");
    if (f->Sock == INVALID_SOCKET) {
        return NULL;
    }
    ++r->FlowCount;
    return f;
}

/*
**	Sends a match datagram over Steam with its direction and the two ports it belongs to.
*/
void Send_Match(u64 to, int kind, unsigned short server_port, unsigned short client_port, const char* data, int size)
{
    static char packet[2048];
    if (size > (int)sizeof(packet) - MATCH_HEADER) {
        Count(4);
        return;
    }
    packet[0] = (char)kind;
    packet[1] = 0;
    memcpy(packet + 2, &server_port, 2);
    memcpy(packet + 4, &client_port, 2);
    memcpy(packet + MATCH_HEADER, data, size);
    Send(to, CHANNEL_MATCH, packet, MATCH_HEADER + size);
    Count(2);
    LastMatch = LastActivity = GetTickCount();
    MatchPlayed = true;
}

/*
**	Hands each Steam message on the relay's channels to the launcher or a local server.
*/
void Take_Messages(void)
{
    static const int channels[3] = {CHANNEL_LOBBY, CHANNEL_MATCH, CHANNEL_HELLO};
    for (int c = 0; c < 3; ++c) {
        void* messages[32];
        int count = ReceiveMessages(Msgs, channels[c], messages, 32);
        for (int i = 0; i < count; ++i) {
            const char* data = *(const char**)messages[i];
            int size = *(int*)((char*)messages[i] + 4);
            u64 from;
            memcpy(&from, (char*)messages[i] + MESSAGE_SENDER, sizeof(from));
            EnterCriticalSection(&Lock);
            Remote* r = InGame ? Remote_Of(from) : NULL;
            if (r != NULL && channels[c] == CHANNEL_LOBBY) {
                Note_Datagram("lobby in from", r->Address, LOBBY_PORT, data, size);
                sockaddr_in launcher = Address_Of(Loopback(1), LOBBY_PORT);
                RealSendto(r->Lobby, data, size, 0, (const sockaddr*)&launcher, sizeof(launcher));
                Count(1);
            } else if (r != NULL && channels[c] == CHANNEL_MATCH && size >= MATCH_HEADER) {
                unsigned short server_port;
                unsigned short client_port;
                memcpy(&server_port, data + 2, 2);
                memcpy(&client_port, data + 4, 2);
                Count(3);
                LastMatch = LastActivity = GetTickCount();
                MatchPlayed = true;
                if (data[0] == 0 && (server_port < SERVER_PORT_FIRST || server_port > SERVER_PORT_LAST)) {
                    Count(4);
                } else if (data[0] == 0) {
                    Flow* f = Flow_For(r, server_port, client_port);
                    if (f != NULL) {
                        f->Used = GetTickCount();
                        sockaddr_in server = Address_Of(Loopback(1), server_port);
                        RealSendto(f->Sock, data + MATCH_HEADER, size - MATCH_HEADER, 0, (const sockaddr*)&server,
                                   sizeof(server));
                        Count(5);
                    }
                } else {
                    Listener* l = Listener_For(r, server_port, false);
                    if (l != NULL && l->HasClient) {
                        sockaddr_in client = l->Client;
                        client.sin_port = Swap(client_port);
                        RealSendto(l->Sock, data + MATCH_HEADER, size - MATCH_HEADER, 0, (const sockaddr*)&client,
                                   sizeof(client));
                        Count(5);
                    } else {
                        Count(4);
                    }
                }
            }
            LeaveCriticalSection(&Lock);
            Release(messages[i]);
        }
    }
}

/*
**	Forwards what the launcher's local sockets received from listeners (its client) and flows (its server).
*/
void Pump_Sockets(void)
{
    fd_set ready;
    FD_ZERO(&ready);
    EnterCriticalSection(&Lock);
    for (int i = 0; i < RemoteCount; ++i) {
        for (int l = 0; l < Remotes[i].ListenerCount; ++l) {
            FD_SET(Remotes[i].Listeners[l].Sock, &ready);
        }
        for (int f = 0; f < Remotes[i].FlowCount; ++f) {
            FD_SET(Remotes[i].Flows[f].Sock, &ready);
        }
    }
    LeaveCriticalSection(&Lock);
    if (ready.fd_count == 0) {
        Sleep(2);
        return;
    }
    timeval wait = {0, 2000};
    if (Select(0, &ready, NULL, NULL, &wait) <= 0) {
        return;
    }
    static char buf[2048];
    EnterCriticalSection(&Lock);
    for (int i = 0; i < RemoteCount; ++i) {
        Remote* r = &Remotes[i];
        for (int l = 0; l < r->ListenerCount; ++l) {
            Listener* li = &r->Listeners[l];
            if (IsSet(li->Sock, &ready)) {
                sockaddr_in from;
                int size = sizeof(from);
                int got = Receive(li->Sock, buf, sizeof(buf), 0, (sockaddr*)&from, &size);
                if (got > 0) {
                    li->Client = from;
                    li->HasClient = true;
                    Send_Match(r->Id, 0, li->Port, Swap(from.sin_port), buf, got);
                }
            }
        }
        for (int f = 0; f < r->FlowCount; ++f) {
            Flow* fl = &r->Flows[f];
            if (IsSet(fl->Sock, &ready)) {
                sockaddr_in from;
                int size = sizeof(from);
                int got = Receive(fl->Sock, buf, sizeof(buf), 0, (sockaddr*)&from, &size);
                if (got > 0) {
                    fl->Used = GetTickCount();
                    Send_Match(r->Id, 1, fl->ServerPort, fl->ClientPort, buf, got);
                }
            }
        }
    }
    LeaveCriticalSection(&Lock);
}

/*
**	Waits up to 30 s for a Steam call's result, relaying the game meanwhile; false on failure or timeout.
*/
bool Wait_For(u64 call, void* out, int size, int expected)
{
    DWORD start = GetTickCount();
    while (Elapsed(GetTickCount(), start) < 30000) {
        bool failed = false;
        if (CallDone(Utils, call, &failed)) {
            return CallResult(Utils, call, out, size, expected, &failed) && !failed;
        }
        Take_Messages();
        Pump_Sockets();
    }
    return false;
}

/*
**	Sets the page's status line, logging it when it changes.
*/
void Set_Status(const char* format, ...)
{
    EnterCriticalSection(&Lock);
    va_list args;
    va_start(args, format);
    char was[sizeof(Status)];
    memcpy(was, Status, sizeof(was));
    vsnprintf(Status, sizeof(Status), format, args);
    va_end(args);
    bool changed = strcmp(was, Status) != 0;
    LeaveCriticalSection(&Lock);
    InterlockedIncrement(&Generation);
    if (changed) {
        Note("status: %s", Status);
    }
}

/*
**	A Steam user's display name: this player's own, or one Steam knows from a shared lobby.
*/
const char* Name_Of(u64 id)
{
    return id == Self ? PersonaName(Friends) : FriendName(Friends, id);
}

/*
**	Closes a remote's sockets.
*/
void Close_Remote(Remote* r)
{
    CloseSocket(r->Lobby);
    for (int l = 0; l < r->ListenerCount; ++l) {
        CloseSocket(r->Listeners[l].Sock);
    }
    for (int f = 0; f < r->FlowCount; ++f) {
        CloseSocket(r->Flows[f].Sock);
    }
}

/*
**	Closes every remote's sockets; the next game starts from 127.0.0.2 again. Caller holds Lock.
*/
void Clear_Remotes(void)
{
    for (int i = 0; i < RemoteCount; ++i) {
        Close_Remote(&Remotes[i]);
    }
    RemoteCount = 0;
    NextLoopback = FIRST_LOOPBACK;
}

/*
**	Leaves the game lobby and closes its relay sockets; `why` becomes the status line.
*/
void Leave_Game(const char* why)
{
    if (Lobby == 0) {
        return;
    }
    LeaveLobby(Mm, Lobby);
    Note("left game lobby %llu: %s", Lobby, why);
    InGame = false;
    EnterCriticalSection(&Lock);
    Clear_Remotes();
    LobbySocket = INVALID_SOCKET;
    LeaveCriticalSection(&Lock);
    Lobby = 0;
    HostId = 0;
    Hosting = false;
    InterlockedIncrement(&Generation);
    Set_Status("%s", why);
}

/*
**	The player names in the game lobby, as the host publishes them.
*/
void Publish_Players(void)
{
    char names[192] = "";
    int count = MemberCount(Mm, Lobby);
    for (int i = 0; i < count; ++i) {
        const char* name = Name_Of(MemberByIndex(Mm, Lobby, i));
        if (strlen(names) + strlen(name) + 3 < sizeof(names)) {
            if (names[0] != 0) {
                strcat(names, ", ");
            }
            strcat(names, name);
        }
    }
    SetLobbyData(Mm, Lobby, KEY_PLAYERS, names);
}

/*
**	Marks the page's last Host or Join done, and whether it worked.
*/
void Complete(bool ok)
{
    CompletedOk = ok;
    InterlockedIncrement(&Completed);
}

/*
**	Opens a public game lobby described by this player's name, TF version and add-ons.
*/
void Host_Game(void)
{
    Leave_Game("Left the last game.");
    Set_Status("Opening your game on Steam...");
    LobbyCreated created;
    memset(&created, 0, sizeof(created));
    if (!Wait_For(CreateLobby(Mm, LOBBY_PUBLIC, GAME_MAX_MEMBERS), &created, sizeof(created), CB_LOBBY_CREATED)
        || created.Result != 1) {
        Set_Status("Steam couldn't open a game lobby. Try again.");
        Complete(false);
        return;
    }
    Lobby = created.Lobby;
    Hosting = true;
    MatchPlayed = false;
    EnterCriticalSection(&Lock);
    SetLobbyData(Mm, Lobby, KEY_PROTOCOL, PROTOCOL);
    SetLobbyData(Mm, Lobby, KEY_HOST, PersonaName(Friends));
    SetLobbyData(Mm, Lobby, KEY_VERSION, Version);
    SetLobbyData(Mm, Lobby, KEY_ADDONS, Addons);
    SetLobbyData(Mm, Lobby, KEY_STATE, "lobby");
    SetLobbyData(Mm, Lobby, KEY_CODE, "");
    PublishedMap[0] = 0;
    MapInfo[0] = 0;
    Code[0] = 0;
    PublishedCode[0] = 0;
    LeaveCriticalSection(&Lock);
    Publish_Players();
    JoinedAt = GetTickCount();
    LastActivity = JoinedAt;
    InGame = true;
    InterlockedIncrement(&Generation);
    Note("hosting game lobby %llu", Lobby);
    Set_Status("");
    Complete(true);
}

/*
**	Joins a game lobby whose code is `code` (empty for a public game); the relay then carries the launcher's LAN game
**	to its members.
*/
void Join_Game(u64 id, const char* code)
{
    Leave_Game("Left the last game.");
    if (strcmp(LobbyData(Mm, id, KEY_CODE), code) != 0) {
        Set_Status("That game has just been made private.");
        Complete(false);
        return;
    }
    Set_Status("Joining...");
    LobbyEnter entered;
    memset(&entered, 0, sizeof(entered));
    if (!Wait_For(JoinLobby(Mm, id), &entered, sizeof(entered), CB_LOBBY_ENTER) || entered.Response != 1) {
        LeaveLobby(Mm, id);
        Set_Status("Couldn't join that game: it may have just closed.");
        Complete(false);
        return;
    }
    Lobby = id;
    HostId = LobbyOwner(Mm, id);
    Hosting = false;
    MatchPlayed = false;
    EnterCriticalSection(&Lock);
    snprintf(JoinedHost, sizeof(JoinedHost), "%s", LobbyData(Mm, id, KEY_HOST));
    LeaveCriticalSection(&Lock);
    JoinedAt = GetTickCount();
    LastActivity = JoinedAt;
    InGame = true;
    InterlockedIncrement(&Generation);
    Note("joined game lobby %llu, host %s", Lobby, Name_Of(LobbyOwner(Mm, Lobby)));
    Set_Status("");
    Complete(true);
}

/*
**	True when the semicolon list holds the item.
*/
bool Has_Item(const char* list, const char* item, int length)
{
    for (const char* p = list; *p != 0;) {
        const char* end = strchr(p, ';');
        int n = end != NULL ? (int)(end - p) : (int)strlen(p);
        if (n == length && strncmp(p, item, length) == 0) {
            return true;
        }
        p += n + (end != NULL ? 1 : 0);
    }
    return false;
}

/*
**	Why a game's add-ons stop this player joining: the first add-on one side has and the other lacks.
*/
bool Addons_Differ(const char* theirs, char* why, int size)
{
    for (int pass = 0; pass < 2; ++pass) {
        const char* from = pass == 0 ? theirs : Addons;
        const char* other = pass == 0 ? Addons : theirs;
        for (const char* p = from; *p != 0;) {
            const char* end = strchr(p, ';');
            int n = end != NULL ? (int)(end - p) : (int)strlen(p);
            if (n > 0 && !Has_Item(other, p, n)) {
                snprintf(why, size, pass == 0 ? "Needs %.*s" : "Host doesn't have %.*s", n, p);
                return true;
            }
            p += n + (end != NULL ? 1 : 0);
        }
    }
    return false;
}

/*
**	Fills a game from its lobby's data and marks it joinable or not, with the reason.
*/
void Describe_Game(u64 id, TF_Online_Game* g)
{
    memset(g, 0, sizeof(*g));
    g->Lobby = id;
    snprintf(g->Host, sizeof(g->Host), "%s", LobbyData(Mm, id, KEY_HOST));
    snprintf(g->Players, sizeof(g->Players), "%s", LobbyData(Mm, id, KEY_PLAYERS));
    snprintf(g->Version, sizeof(g->Version), "%s", LobbyData(Mm, id, KEY_VERSION));
    snprintf(g->Map, sizeof(g->Map), "%s", LobbyData(Mm, id, KEY_MAP));
    snprintf(g->Addons, sizeof(g->Addons), "%s", LobbyData(Mm, id, KEY_ADDONS));
    g->PlayerCount = MemberCount(Mm, id);
    g->Mine = Hosting && id == Lobby;
    bool playing = strcmp(LobbyData(Mm, id, KEY_STATE), "playing") == 0;
    EnterCriticalSection(&Lock);
    if (g->Mine) {
        snprintf(g->Why, sizeof(g->Why), "Your game");
    } else if (playing) {
        snprintf(g->Why, sizeof(g->Why), "Match in progress");
    } else if (g->PlayerCount >= GAME_MAX_MEMBERS) {
        snprintf(g->Why, sizeof(g->Why), "Game is full");
    } else if (strcmp(g->Version, Version) != 0) {
        snprintf(g->Why, sizeof(g->Why), "Needs Tiberian Factions %s", g->Version);
    } else if (!Addons_Differ(g->Addons, g->Why, sizeof(g->Why))) {
        g->Joinable = true;
    }
    LeaveCriticalSection(&Lock);
}

/*
**	Fetches the public TF game lobbies, each marked joinable or not; private games stay off the list.
*/
void List_Games(void)
{
    StringFilter(Mm, KEY_PROTOCOL, PROTOCOL, 0);
    DistanceFilter(Mm, DISTANCE_WORLDWIDE);
    ResultCount(Mm, TF_ONLINE_MAX_GAMES);
    unsigned found = 0;
    if (!Wait_For(RequestLobbyList(Mm), &found, sizeof(found), CB_LOBBY_MATCH_LIST)) {
        Set_Status("Steam didn't answer. Refresh to try again.");
        return;
    }
    static TF_Online_Game games[TF_ONLINE_MAX_GAMES];
    int count = 0;
    for (unsigned i = 0; i < found && count < TF_ONLINE_MAX_GAMES; ++i) {
        u64 id = LobbyByIndex(Mm, i);
        if (LobbyData(Mm, id, KEY_CODE)[0] == 0 || (Hosting && id == Lobby)) {
            Describe_Game(id, &games[count++]);
        }
    }
    EnterCriticalSection(&Lock);
    memcpy(Games, games, sizeof(games[0]) * count);
    GameCount = count;
    LeaveCriticalSection(&Lock);
    InterlockedIncrement(&Generation);
    if (!InGame) {
        Set_Status("");
    }
}

/*
**	Finds the private game with this lobby code and joins it when this player can.
*/
void Join_Code(const char* code)
{
    Set_Status("Looking for that game...");
    StringFilter(Mm, KEY_PROTOCOL, PROTOCOL, 0);
    StringFilter(Mm, KEY_CODE, code, 0);
    DistanceFilter(Mm, DISTANCE_WORLDWIDE);
    ResultCount(Mm, 1);
    unsigned found = 0;
    if (!Wait_For(RequestLobbyList(Mm), &found, sizeof(found), CB_LOBBY_MATCH_LIST) || found == 0) {
        Set_Status("No game has the code %s.", code);
        Complete(false);
        return;
    }
    TF_Online_Game game;
    Describe_Game(LobbyByIndex(Mm, 0), &game);
    if (!game.Joinable) {
        Set_Status("Can't join %s's game: %s.", game.Host, game.Why);
        Complete(false);
        return;
    }
    Join_Game(game.Lobby, code);
}

/*
**	Keeps a remote and an open Steam session for every other member of the game lobby; the host keeps the
**	lobby's player names and state current, and an idle lobby is left.
*/
void Game_Step(DWORD now)
{
    if (!InGame || Elapsed(now, MembersRead) < (LONG)MEMBERS_MS) {
        return;
    }
    MembersRead = now;
    int count = MemberCount(Mm, Lobby);
    u64 members[GAME_MAX_MEMBERS];
    int known = 0;
    for (int i = 0; i < count && known < GAME_MAX_MEMBERS; ++i) {
        members[known++] = MemberByIndex(Mm, Lobby, i);
    }
    EnterCriticalSection(&Lock);
    for (int i = RemoteCount - 1; i >= 0; --i) {
        bool member = false;
        for (int m = 0; m < known; ++m) {
            member = member || members[m] == Remotes[i].Id;
        }
        if (!member) {
            Note("remote %llu left the game", Remotes[i].Id);
            Close_Remote(&Remotes[i]);
            Remotes[i] = Remotes[--RemoteCount];
        }
    }
    LeaveCriticalSection(&Lock);
    for (int i = 0; i < known; ++i) {
        u64 who = members[i];
        if (who == Self || who == 0) {
            continue;
        }
        EnterCriticalSection(&Lock);
        Remote_For(who);
        LeaveCriticalSection(&Lock);
        Identity id = User(who);
        Accept(Msgs, &id);
        Send(who, CHANNEL_HELLO, "hi", 2);
    }
    if (Hosting) {
        char map[sizeof(MapInfo)];
        EnterCriticalSection(&Lock);
        memcpy(map, MapInfo, sizeof(map));
        LeaveCriticalSection(&Lock);
        if (strcmp(map, PublishedMap) != 0) {
            memcpy(PublishedMap, map, sizeof(map));
            SetLobbyData(Mm, Lobby, KEY_MAP, map);
            Note("published map: %s", map);
        }
        char code[CODE_SIZE];
        EnterCriticalSection(&Lock);
        memcpy(code, Code, sizeof(code));
        LeaveCriticalSection(&Lock);
        if (strcmp(code, PublishedCode) != 0) {
            memcpy(PublishedCode, code, sizeof(code));
            SetLobbyData(Mm, Lobby, KEY_CODE, code);
            Note("game is %s", code[0] != 0 ? "private" : "public");
        }
        bool playing = Elapsed(now, LastMatch) < (LONG)PLAYING_MS;
        if (count != PublishedCount || playing != PublishedPlaying) {
            PublishedCount = count;
            PublishedPlaying = playing;
            Publish_Players();
            SetLobbyData(Mm, Lobby, KEY_STATE, playing ? "playing" : "lobby");
            SetJoinable(Mm, Lobby, !playing);
        }
    }
    if (!Hosting && LobbyOwner(Mm, Lobby) != HostId) {
        Leave_Game("The host closed the game.");
    } else if (Elapsed(now, JoinedAt) > (LONG)JOIN_GRACE_MS && Elapsed(now, LastActivity) > (LONG)IDLE_MS) {
        Leave_Game("Left the online game: the LAN screen was closed.");
    }
}

#if TF_DEV_BUILD || TF_BETA_BUILD
const int SESSION_PING = 4;            // the ping in ms within the session status
const int SESSION_FLAGS = 440;         // the connection flags within the session info
const int SESSION_RELAYED = 16;        // the flag set while Steam routes through its relay
const int SPIKE_MS = 250;              // a ping at or over this starts a logged spike
const DWORD ROUTE_CHECK_MS = 1000;
const int SESSION_CONNECTED = 3;

/*
**	A remote's current ping and whether Steam relays its traffic; false, with ping -1, until its session connects.
*/
bool Route_Of(const Remote* r, int* ping, bool* relayed)
{
    static char info[2048];
    static char status[2048];
    memset(info, 0, sizeof(info));
    memset(status, 0, sizeof(status));
    Identity who = User(r->Id);
    *ping = -1;
    *relayed = false;
    if (SessionInfo(Msgs, &who, info, status) != SESSION_CONNECTED) {
        return false;
    }
    int flags;
    memcpy(ping, status + SESSION_PING, sizeof(*ping));
    memcpy(&flags, info + SESSION_FLAGS, sizeof(flags));
    *relayed = (flags & SESSION_RELAYED) != 0;
    return true;
}

/*
**	Logs the relay's counts and each player's ping and route.
*/
void Note_Stats(void)
{
    Note("lobby out %ld in %ld; match out %ld in %ld; injected %ld dropped %ld", Counts[0], Counts[1], Counts[2],
         Counts[3], Counts[5], Counts[4]);
    for (int i = 0; i < RemoteCount; ++i) {
        int ping;
        bool relayed;
        if (Route_Of(&Remotes[i], &ping, &relayed)) {
            Note("route to %llu: ping %d ms, %s", Remotes[i].Id, ping, relayed ? "relayed" : "direct");
        }
    }
}

/*
**	Once a second: logs each player's route when it changes, and each ping spike with its peak and length.
*/
void Watch_Routes(DWORD now)
{
    static DWORD checked = 0;
    if (now - checked < ROUTE_CHECK_MS) {
        return;
    }
    checked = now;
    for (int i = 0; i < RemoteCount; ++i) {
        Remote* r = &Remotes[i];
        int ping;
        bool relayed;
        if (!Route_Of(r, &ping, &relayed)) {
            continue;
        }
        int route = relayed ? 2 : 1;
        if (ping >= 0 && route != r->Route) {
            Note("route to %llu now %s, ping %d ms", r->Id, relayed ? "relayed" : "direct", ping);
            r->Route = route;
        }
        if (ping >= SPIKE_MS && r->SpikePeak == 0) {
            r->SpikeFrom = now;
            Note("spike to %llu: ping %d ms", r->Id, ping);
        }
        if (ping >= SPIKE_MS && ping > r->SpikePeak) {
            r->SpikePeak = ping;
        } else if (ping >= 0 && ping < SPIKE_MS && r->SpikePeak != 0) {
            Note("spike to %llu over after %lu ms, peak %d ms, now %d ms", r->Id, now - r->SpikeFrom, r->SpikePeak, ping);
            r->SpikePeak = 0;
        }
    }
}
#else
void Note_Stats(void)
{
}

void Watch_Routes(DWORD)
{
}
#endif

/*
**	Resolves the Steam calls the relay uses and makes every session go through Steam's relays, so no player sees
**	another's IP address; false when this steam_api lacks a call or refuses relay-only.
*/
bool Find_Steam(HMODULE api)
{
#define STEAM_FN(var, name) (var = (decltype(var))GetProcAddress(api, name)) != NULL
    bool ok = STEAM_FN(CallDone, "SteamAPI_ISteamUtils_IsAPICallCompleted")
              && STEAM_FN(CallResult, "SteamAPI_ISteamUtils_GetAPICallResult")
              && STEAM_FN(SendToUser, "SteamAPI_ISteamNetworkingMessages_SendMessageToUser")
              && STEAM_FN(ReceiveMessages, "SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel")
              && STEAM_FN(Accept, "SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser")
              && STEAM_FN(Release, "SteamAPI_SteamNetworkingMessage_t_Release")
              && STEAM_FN(SessionInfo, "SteamAPI_ISteamNetworkingMessages_GetSessionConnectionInfo")
              && STEAM_FN(MemberCount, "SteamAPI_ISteamMatchmaking_GetNumLobbyMembers")
              && STEAM_FN(MemberByIndex, "SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex")
              && STEAM_FN(CreateLobby, "SteamAPI_ISteamMatchmaking_CreateLobby")
              && STEAM_FN(SetLobbyData, "SteamAPI_ISteamMatchmaking_SetLobbyData")
              && STEAM_FN(LobbyData, "SteamAPI_ISteamMatchmaking_GetLobbyData")
              && STEAM_FN(StringFilter, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListStringFilter")
              && STEAM_FN(DistanceFilter, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListDistanceFilter")
              && STEAM_FN(ResultCount, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListResultCountFilter")
              && STEAM_FN(RequestLobbyList, "SteamAPI_ISteamMatchmaking_RequestLobbyList")
              && STEAM_FN(LobbyByIndex, "SteamAPI_ISteamMatchmaking_GetLobbyByIndex")
              && STEAM_FN(JoinLobby, "SteamAPI_ISteamMatchmaking_JoinLobby")
              && STEAM_FN(LeaveLobby, "SteamAPI_ISteamMatchmaking_LeaveLobby")
              && STEAM_FN(LobbyOwner, "SteamAPI_ISteamMatchmaking_GetLobbyOwner")
              && STEAM_FN(SetJoinable, "SteamAPI_ISteamMatchmaking_SetLobbyJoinable")
              && STEAM_FN(GetSteamId, "SteamAPI_ISteamUser_GetSteamID")
              && STEAM_FN(LoggedOn, "SteamAPI_ISteamUser_BLoggedOn")
              && STEAM_FN(PersonaName, "SteamAPI_ISteamFriends_GetPersonaName")
              && STEAM_FN(FriendName, "SteamAPI_ISteamFriends_GetFriendPersonaName");
#undef STEAM_FN
    if (!ok) {
        return false;
    }
    AccessorFn matchmaking = (AccessorFn)GetProcAddress(api, "SteamAPI_SteamMatchmaking_v009");
    AccessorFn user = (AccessorFn)GetProcAddress(api, "SteamAPI_SteamUser_v023");
    AccessorFn utils = (AccessorFn)GetProcAddress(api, "SteamAPI_SteamUtils_v010");
    AccessorFn messages = (AccessorFn)GetProcAddress(api, "SteamAPI_SteamNetworkingMessages_SteamAPI_v002");
    AccessorFn friends = (AccessorFn)GetProcAddress(api, "SteamAPI_SteamFriends_v017");
    AccessorFn net_utils = (AccessorFn)GetProcAddress(api, "SteamAPI_SteamNetworkingUtils_SteamAPI_v004");
    InitRelayFn init_relay = (InitRelayFn)GetProcAddress(api, "SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess");
    SetGlobalIntFn set_global =
        (SetGlobalIntFn)GetProcAddress(api, "SteamAPI_ISteamNetworkingUtils_SetGlobalConfigValueInt32");
    if (matchmaking == NULL || user == NULL || utils == NULL || messages == NULL || friends == NULL
        || net_utils == NULL || init_relay == NULL || set_global == NULL) {
        return false;
    }
    Mm = matchmaking();
    User_ = user();
    Utils = utils();
    Msgs = messages();
    Friends = friends();
    void* nu = net_utils();
    if (Mm == NULL || User_ == NULL || Utils == NULL || Msgs == NULL || Friends == NULL || nu == NULL) {
        return false;
    }
    if (!set_global(nu, CONFIG_ICE_ENABLE, ICE_DISABLE)) {
        return false;
    }
    init_relay(nu);
    return true;
}

/*
**	The Steam thread: waits for Steam, then runs the page's commands, the lobbies and the relay.
*/
DWORD WINAPI Relay(void*)
{
    HMODULE api = NULL;
    while ((api = GetModuleHandleA("steam_api.dll")) == NULL || !Find_Steam(api)) {
        Sleep(2000);
    }
    Self = GetSteamId(User_);
    DWORD start = GetTickCount();
    LastMatch = start - PLAYING_MS;
    MembersRead = start - MEMBERS_MS;
    Ready = true;
    Note("steam ready, user %llu", Self);
    DWORD last_logon = 0;
    DWORD last_list = 0;
    DWORD last_stats = GetTickCount();
    for (;;) {
        DWORD now = GetTickCount();
        if (now - last_logon >= 5000) {
            last_logon = now;
            OnSteam = LoggedOn(User_);
        }
        LONG command = InterlockedExchange(&Command, COMMAND_NONE);
        if (command & COMMAND_LEAVE) {
            Leave_Game("");
        }
        if (command & COMMAND_HOST) {
            Host_Game();
        } else if (command & COMMAND_JOIN) {
            Join_Game(CommandLobby, "");
        } else if (command & COMMAND_JOIN_CODE) {
            char code[CODE_SIZE];
            EnterCriticalSection(&Lock);
            memcpy(code, CommandCode, sizeof(code));
            LeaveCriticalSection(&Lock);
            Join_Code(code);
        } else if ((command & COMMAND_REFRESH) || (PageOpen && now - last_list >= LIST_MS)) {
            last_list = now;
            List_Games();
        }
        now = GetTickCount();
        Game_Step(now);
        if (InGame && now - last_stats >= 10000) {
            last_stats = now;
            Note_Stats();
        }
        if (InGame) {
            Watch_Routes(now);
        }
        if (!PageOpen && !InGame) {
            Sleep(100);
            continue;
        }
        Take_Messages();
        Pump_Sockets();
    }
}

/*
**	The launcher's connect: a socket aimed at a Steam player's address gets that address's stand-in first.
*/
int WSAAPI Online_Connect(SOCKET s, const sockaddr* name, int len)
{
    if (InGame && name != NULL && len >= (int)sizeof(sockaddr_in) && name->sa_family == AF_INET) {
        const sockaddr_in* to = (const sockaddr_in*)name;
        EnterCriticalSection(&Lock);
        Remote* r = Remote_At(to->sin_addr.s_addr);
        if (r != NULL) {
            Listener_For(r, Swap(to->sin_port), true);
        }
        LeaveCriticalSection(&Lock);
    }
    return RealConnect(s, name, len);
}

/*
**	Hands a command from the page to the Steam thread; commands posted before it wakes all run.
*/
void Post(LONG command)
{
    InterlockedOr(&Command, command);
}

} // namespace

bool TF_Online_Sendto(SOCKET s, const char* buf, int len, const sockaddr_in* to)
{
    if (to->sin_port == Swap(LOBBY_PORT) || s == LobbySocket) {
        Note_Datagram(InGame ? "send to" : "lan send to", to->sin_addr.s_addr, Swap(to->sin_port), buf, len);
    }
    if (!InGame) {
        return false;
    }
    if (to->sin_addr.s_addr == INADDR_BROADCAST && to->sin_port == Swap(LOBBY_PORT)) {
        LobbySocket = s;
        LastActivity = GetTickCount();
        EnterCriticalSection(&Lock);
        for (int i = 0; i < RemoteCount; ++i) {
            Send(Remotes[i].Id, CHANNEL_LOBBY, buf, len);
            Count(0);
        }
        LeaveCriticalSection(&Lock);
        sockaddr_in self = Address_Of(Loopback(1), LOBBY_PORT);
        RealSendto(s, buf, len, 0, (const sockaddr*)&self, sizeof(self));
        return true;
    }
    EnterCriticalSection(&Lock);
    Remote* r = Remote_At(to->sin_addr.s_addr);
    bool taken = false;
    if (r != NULL && s == LobbySocket) {
        Send(r->Id, CHANNEL_LOBBY, buf, len);
        Count(0);
        LastActivity = GetTickCount();
        taken = true;
    } else if (r != NULL) {
        Listener_For(r, Swap(to->sin_port), true);
    }
    LeaveCriticalSection(&Lock);
    return taken;
}

bool TF_Online_Available(void)
{
    return Ready && OnSteam;
}

void TF_Online_Set_Identity(const char* version, const char* addons)
{
    EnterCriticalSection(&Lock);
    snprintf(Version, sizeof(Version), "%s", version);
    snprintf(Addons, sizeof(Addons), "%s", addons);
    LeaveCriticalSection(&Lock);
}

void TF_Online_Page_Open(void)
{
    PageOpen = true;
    Post(COMMAND_REFRESH);
}

void TF_Online_Page_Close(void)
{
    PageOpen = false;
}

void TF_Online_Refresh(void)
{
    Post(COMMAND_REFRESH);
}

void TF_Online_Host(void)
{
    Post(COMMAND_HOST);
}

void TF_Online_Join(unsigned long long lobby)
{
    CommandLobby = lobby;
    Post(COMMAND_JOIN);
}

void TF_Online_Join_Code(const char* code)
{
    EnterCriticalSection(&Lock);
    snprintf(CommandCode, sizeof(CommandCode), "%s", code);
    LeaveCriticalSection(&Lock);
    Post(COMMAND_JOIN_CODE);
}

void TF_Online_Set_Code(const char* code)
{
    EnterCriticalSection(&Lock);
    snprintf(Code, sizeof(Code), "%s", code);
    LeaveCriticalSection(&Lock);
}

void TF_Online_Code(char* out, int size)
{
    EnterCriticalSection(&Lock);
    snprintf(out, size, "%s", Code);
    LeaveCriticalSection(&Lock);
}

void TF_Online_Joined_Host(char* out, int size)
{
    EnterCriticalSection(&Lock);
    snprintf(out, size, "%s", JoinedHost);
    LeaveCriticalSection(&Lock);
}

void TF_Online_Leave(void)
{
    InterlockedAnd(&Command, ~(COMMAND_HOST | COMMAND_JOIN | COMMAND_JOIN_CODE));
    Post(COMMAND_LEAVE);
}

int TF_Online_Games(TF_Online_Game* out, int max)
{
    EnterCriticalSection(&Lock);
    int count = GameCount < max ? GameCount : max;
    memcpy(out, Games, sizeof(Games[0]) * count);
    LeaveCriticalSection(&Lock);
    return count;
}

void TF_Online_Status(char* out, int size)
{
    EnterCriticalSection(&Lock);
    if (!Ready) {
        snprintf(out, size, "Connecting to Steam...");
    } else if (!OnSteam) {
        snprintf(out, size, "Steam is offline: TF Online needs Steam online.");
    } else {
        snprintf(out, size, "%s", Status);
    }
    LeaveCriticalSection(&Lock);
}

bool TF_Online_In_Game(void)
{
    return InGame;
}

bool TF_Online_Match_Played(void)
{
    return MatchPlayed;
}

bool TF_Online_Hosting(void)
{
    return InGame && Hosting;
}

void TF_Online_Set_Map(const char* info)
{
    EnterCriticalSection(&Lock);
    snprintf(MapInfo, sizeof(MapInfo), "%s", info);
    LeaveCriticalSection(&Lock);
}

long TF_Online_Completed(bool* ok)
{
    if (ok != NULL) {
        *ok = CompletedOk;
    }
    return Completed;
}

long TF_Online_Generation(void)
{
    return Generation;
}

const char* TF_Online_Install(void)
{
    HMODULE ws2 = GetModuleHandleA("ws2_32.dll");
    if (ws2 == NULL) {
        return "online: no ws2_32, off";
    }
    OpenSocket = (SocketFn)GetProcAddress(ws2, "socket");
    Bind = (BindFn)GetProcAddress(ws2, "bind");
    SetOption = (SetsockoptFn)GetProcAddress(ws2, "setsockopt");
    RealSendto = (SendtoFn)GetProcAddress(ws2, "sendto");
    Receive = (RecvfromFn)GetProcAddress(ws2, "recvfrom");
    Select = (SelectFn)GetProcAddress(ws2, "select");
    IsSet = (FdIsSetFn)GetProcAddress(ws2, "__WSAFDIsSet");
    CloseSocket = (ClosesocketFn)GetProcAddress(ws2, "closesocket");
    ConnectFn stock = (ConnectFn)GetProcAddress(ws2, "connect");
    void** slot = TF_Launcher_Import_Slot("WS2_32.dll", CONNECT_ORDINAL);
    if (OpenSocket == NULL || Bind == NULL || SetOption == NULL || RealSendto == NULL || Receive == NULL
        || Select == NULL || IsSet == NULL || CloseSocket == NULL || stock == NULL || slot == NULL
        || *slot != (void*)stock) {
        return "online: unknown launcher imports, off";
    }
#if TF_DEV_BUILD || TF_BETA_BUILD
    char path[MAX_PATH];
    if (TF_Documents_Path("tf_online.log", path, sizeof(path))) {
        Start_Log(path);
    }
#endif
    InitializeCriticalSection(&Lock);
    snprintf(Status, sizeof(Status), "Looking for games...");
    RealConnect = stock;
    DWORD old;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        return "online: could not patch, off";
    }
    *slot = (void*)&Online_Connect;
    VirtualProtect(slot, sizeof(*slot), old, &old);
    HANDLE thread = CreateThread(NULL, 0, &Relay, NULL, 0, NULL);
    if (thread != NULL) {
        CloseHandle(thread);
    }
    return "online: waiting for Steam";
}
