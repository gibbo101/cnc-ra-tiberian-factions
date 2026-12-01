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
typedef int(__cdecl* SessionInfoFn)(void* msgs, const void* identity, void* info, void* status);
typedef bool(__cdecl* LoggedOnFn)(void* user);
typedef const char*(__cdecl* PersonaNameFn)(void* friends);
typedef const char*(__cdecl* FriendNameFn)(void* friends, u64 id);
typedef const char*(__cdecl* GetLobbyDataFn)(void* mm, u64 lobby, const char* key);
typedef void(__cdecl* LeaveLobbyFn)(void* mm, u64 lobby);
typedef u64(__cdecl* LobbyOwnerFn)(void* mm, u64 lobby);
typedef bool(__cdecl* SetJoinableFn)(void* mm, u64 lobby, bool joinable);
typedef void(__cdecl* SetMemberDataFn)(void* mm, u64 lobby, const char* key, const char* value);
typedef const char*(__cdecl* GetMemberDataFn)(void* mm, u64 lobby, u64 user, const char* key);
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
const int MAX_LISTENERS = 4;
const int MAX_FLOWS = 8;
const int MESSAGE_SENDER = 20; // the sender's SteamID64 in SteamNetworkingMessage_t
const int MATCH_HEADER = 6;
const char PROTOCOL[] = "2";
const char KEY_PROTOCOL[] = "tf_online_proto";
const char KEY_HUB[] = "tf_online_hub";
const char KEY_HOST[] = "tf_host";
const char KEY_PLAYERS[] = "tf_players";
const char KEY_VERSION[] = "tf_version";
const char KEY_MAP[] = "tf_map";
const char KEY_ADDONS[] = "tf_addons";
const char KEY_STATE[] = "tf_state";
const char KEY_DOING[] = "tf_doing";
const int GAME_MAX_MEMBERS = 8;
const int HUB_MAX_MEMBERS = 250;
const DWORD LIST_MS = 10000;
const DWORD HUB_CHECK_MS = 30000;
const DWORD PEOPLE_MS = 3000;
const DWORD MEMBERS_MS = 2000;
const DWORD PLAYING_MS = 5000;
const DWORD IDLE_MS = 45000;
const DWORD HUB_RETRY_MS = 10000;
const DWORD JOIN_GRACE_MS = 60000;
const DWORD BIND_RETRY_MS = 2000;
const DWORD LOG_LIMIT = 1024 * 1024;
const unsigned short SERVER_PORT_FIRST = 16000; // the launcher's instance servers, InstanceLog_<port>.txt
const unsigned short SERVER_PORT_LAST = 16031;

enum
{
    COMMAND_NONE = 0,
    COMMAND_HOST = 1,
    COMMAND_JOIN = 2,
    COMMAND_LEAVE = 4,
    COMMAND_REFRESH = 8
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
SetMemberDataFn SetMemberData;
GetMemberDataFn MemberData;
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
volatile LONG Generation = 0;
volatile LONG Completed = 0;
volatile bool CompletedOk = false;
u64 HostId = 0;
char Published[32] = "";
volatile DWORD LastActivity = 0;
volatile DWORD LastMatch = 0;
bool Hosting = false;
u64 Self = 0;
u64 Lobby = 0;
u64 Hub = 0;
DWORD JoinedAt = 0;
DWORD HubChecked = 0;
DWORD PeopleRead = 0;
DWORD MembersRead = 0;
int PublishedCount = -1;
char MapInfo[256] = "";
char PublishedMap[256] = "";
bool PublishedPlaying = false;
char Version[32] = "?";
char Addons[256] = "";
char Status[160] = "";
TF_Online_Game Games[TF_ONLINE_MAX_GAMES];
int GameCount = 0;
TF_Online_Person People[TF_ONLINE_MAX_PEOPLE];
int PeopleCount = 0;
SOCKET LobbySocket = INVALID_SOCKET;
CRITICAL_SECTION Lock;
Remote Remotes[MAX_REMOTES];
int RemoteCount = 0;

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
**	The remote for a Steam player, given the lowest free loopback address the first time; caller holds Lock.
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
    for (int n = 2; r->Address == 0; ++n) {
        r->Address = Remote_At(Loopback(n)) == NULL ? Loopback(n) : 0;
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
    EnterCriticalSection(&Lock);
    SetLobbyData(Mm, Lobby, KEY_PROTOCOL, PROTOCOL);
    SetLobbyData(Mm, Lobby, KEY_HOST, PersonaName(Friends));
    SetLobbyData(Mm, Lobby, KEY_VERSION, Version);
    SetLobbyData(Mm, Lobby, KEY_ADDONS, Addons);
    SetLobbyData(Mm, Lobby, KEY_STATE, "lobby");
    PublishedMap[0] = 0;
    LeaveCriticalSection(&Lock);
    Publish_Players();
    JoinedAt = GetTickCount();
    LastActivity = JoinedAt;
    InGame = true;
    InterlockedIncrement(&Generation);
    Note("hosting game lobby %llu", Lobby);
    Set_Status("Your game is open on Steam. Host it on the LAN screen.");
    Complete(true);
}

/*
**	Joins a listed game lobby; the relay then carries the launcher's LAN game to its members.
*/
void Join_Game(u64 id)
{
    Leave_Game("Left the last game.");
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
    JoinedAt = GetTickCount();
    LastActivity = JoinedAt;
    InGame = true;
    InterlockedIncrement(&Generation);
    Note("joined game lobby %llu, host %s", Lobby, Name_Of(LobbyOwner(Mm, Lobby)));
    Set_Status("Joined %s's game. Find it on the LAN screen's Join tab.", Name_Of(HostId));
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
**	Fetches the TF game lobbies and marks each joinable or not, with the reason.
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
    TF_Online_Game games[TF_ONLINE_MAX_GAMES];
    int count = 0;
    for (unsigned i = 0; i < found && count < TF_ONLINE_MAX_GAMES; ++i) {
        u64 id = LobbyByIndex(Mm, i);
        TF_Online_Game* g = &games[count];
        memset(g, 0, sizeof(*g));
        g->Lobby = id;
        snprintf(g->Host, sizeof(g->Host), "%s", LobbyData(Mm, id, KEY_HOST));
        snprintf(g->Players, sizeof(g->Players), "%s", LobbyData(Mm, id, KEY_PLAYERS));
        snprintf(g->Version, sizeof(g->Version), "%s", LobbyData(Mm, id, KEY_VERSION));
        snprintf(g->Map, sizeof(g->Map), "%s", LobbyData(Mm, id, KEY_MAP));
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
        } else if (!Addons_Differ(LobbyData(Mm, id, KEY_ADDONS), g->Why, sizeof(g->Why))) {
            g->Joinable = true;
        }
        LeaveCriticalSection(&Lock);
        ++count;
    }
    EnterCriticalSection(&Lock);
    memcpy(Games, games, sizeof(games[0]) * count);
    GameCount = count;
    LeaveCriticalSection(&Lock);
    InterlockedIncrement(&Generation);
    if (!InGame) {
        Set_Status(count == 0 ? "No games yet. Host one, or wait for a friend." : "%d game%s online.", count,
                   count == 1 ? "" : "s");
    }
}

/*
**	What this player is doing, as the who's-online list shows it.
*/
const char* Doing(void)
{
    if (!InGame) {
        return "Browsing";
    }
    if (Elapsed(GetTickCount(), LastMatch) < (LONG)PLAYING_MS) {
        return "In a match";
    }
    return Hosting ? "Hosting a game" : "In a game lobby";
}

/*
**	Joins the who's-online lobby with the lowest id, opening one when there is none.
*/
void Find_Hub(void)
{
    StringFilter(Mm, KEY_HUB, PROTOCOL, 0);
    DistanceFilter(Mm, DISTANCE_WORLDWIDE);
    ResultCount(Mm, 8);
    unsigned found = 0;
    u64 best = 0;
    if (Wait_For(RequestLobbyList(Mm), &found, sizeof(found), CB_LOBBY_MATCH_LIST)) {
        for (unsigned i = 0; i < found; ++i) {
            u64 id = LobbyByIndex(Mm, i);
            best = (best == 0 || id < best) ? id : best;
        }
    }
    if (Hub != 0 && (best == 0 || best >= Hub)) {
        return;
    }
    if (Hub != 0) {
        LeaveLobby(Mm, Hub);
        Hub = 0;
    }
    if (best != 0) {
        LobbyEnter entered;
        memset(&entered, 0, sizeof(entered));
        Published[0] = 0;
        if (Wait_For(JoinLobby(Mm, best), &entered, sizeof(entered), CB_LOBBY_ENTER) && entered.Response == 1) {
            Hub = best;
        } else {
            LeaveLobby(Mm, best);
        }
    } else {
        LobbyCreated created;
        memset(&created, 0, sizeof(created));
        if (Wait_For(CreateLobby(Mm, LOBBY_PUBLIC, HUB_MAX_MEMBERS), &created, sizeof(created), CB_LOBBY_CREATED)
            && created.Result == 1) {
            Hub = created.Lobby;
            Published[0] = 0;
            SetLobbyData(Mm, Hub, KEY_HUB, PROTOCOL);
        }
    }
    Note("who's-online lobby %llu", Hub);
}

/*
**	Publishes what this player is doing and reads everyone in the who's-online lobby.
*/
void Read_People(void)
{
    if (strcmp(Published, Doing()) != 0) {
        snprintf(Published, sizeof(Published), "%s", Doing());
        SetMemberData(Mm, Hub, KEY_DOING, Published);
    }
    TF_Online_Person people[TF_ONLINE_MAX_PEOPLE];
    memset(people, 0, sizeof(people));
    int count = MemberCount(Mm, Hub);
    count = count < TF_ONLINE_MAX_PEOPLE ? count : TF_ONLINE_MAX_PEOPLE;
    for (int i = 0; i < count; ++i) {
        u64 id = MemberByIndex(Mm, Hub, i);
        snprintf(people[i].Name, sizeof(people[i].Name), "%s", Name_Of(id));
        const char* doing = id == Self ? Doing() : MemberData(Mm, Hub, id, KEY_DOING);
        snprintf(people[i].Doing, sizeof(people[i].Doing), "%s", doing[0] != 0 ? doing : "Browsing");
    }
    EnterCriticalSection(&Lock);
    bool changed = count != PeopleCount || memcmp(People, people, sizeof(people[0]) * count) != 0;
    memcpy(People, people, sizeof(people[0]) * count);
    PeopleCount = count;
    LeaveCriticalSection(&Lock);
    if (changed) {
        InterlockedIncrement(&Generation);
    }
}

/*
**	Keeps this player in the who's-online lobby while the page is open or a game is on, and out of it otherwise.
*/
void Hub_Step(DWORD now)
{
    bool wanted = PageOpen || InGame;
    if (!wanted) {
        if (Hub != 0) {
            LeaveLobby(Mm, Hub);
            Hub = 0;
            EnterCriticalSection(&Lock);
            PeopleCount = 0;
            LeaveCriticalSection(&Lock);
        }
        return;
    }
    bool playing = Elapsed(now, LastMatch) < (LONG)PLAYING_MS;
    if (!playing && Elapsed(now, HubChecked) >= (LONG)(Hub == 0 ? HUB_RETRY_MS : HUB_CHECK_MS)) {
        HubChecked = now;
        Find_Hub();
    }
    if (Hub != 0 && now - PeopleRead >= PEOPLE_MS) {
        PeopleRead = now;
        Read_People();
    }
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
/*
**	Logs the relay's counts and each player's ping and route.
*/
void Note_Stats(void)
{
    Note("lobby out %ld in %ld; match out %ld in %ld; injected %ld dropped %ld", Counts[0], Counts[1], Counts[2],
         Counts[3], Counts[5], Counts[4]);
    static char info[2048];
    static char status[2048];
    for (int i = 0; i < RemoteCount; ++i) {
        memset(info, 0, sizeof(info));
        memset(status, 0, sizeof(status));
        Identity who = User(Remotes[i].Id);
        SessionInfo(Msgs, &who, info, status);
        int ping;
        int flags;
        memcpy(&ping, status + 4, sizeof(ping));
        memcpy(&flags, info + 440, sizeof(flags));
        Note("route to %llu: ping %d ms, %s", Remotes[i].Id, ping, (flags & 16) ? "relayed" : "direct");
    }
}
#else
void Note_Stats(void)
{
}
#endif

/*
**	Resolves the Steam calls the relay uses; false when this steam_api lacks one.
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
              && STEAM_FN(SetMemberData, "SteamAPI_ISteamMatchmaking_SetLobbyMemberData")
              && STEAM_FN(MemberData, "SteamAPI_ISteamMatchmaking_GetLobbyMemberData")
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
    if (matchmaking == NULL || user == NULL || utils == NULL || messages == NULL || friends == NULL
        || net_utils == NULL || init_relay == NULL) {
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
    HubChecked = start - HUB_RETRY_MS;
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
            Leave_Game("Left the online game.");
        }
        if (command & COMMAND_HOST) {
            Host_Game();
        } else if (command & COMMAND_JOIN) {
            Join_Game(CommandLobby);
        } else if ((command & COMMAND_REFRESH) || (PageOpen && now - last_list >= LIST_MS)) {
            last_list = now;
            List_Games();
        }
        now = GetTickCount();
        Hub_Step(now);
        Game_Step(now);
        if (InGame && now - last_stats >= 10000) {
            last_stats = now;
            Note_Stats();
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

void TF_Online_Leave(void)
{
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

int TF_Online_People(TF_Online_Person* out, int max)
{
    EnterCriticalSection(&Lock);
    int count = PeopleCount < max ? PeopleCount : max;
    memcpy(out, People, sizeof(People[0]) * count);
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

bool TF_Online_In_Match(void)
{
    return InGame && Elapsed(GetTickCount(), LastMatch) < (LONG)PLAYING_MS;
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
