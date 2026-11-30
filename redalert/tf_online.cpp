/*
**	TF Online's relay: each Steam player in the lobby stands at a loopback address of its own, and the launcher's
**	LAN game to that address travels over Steam (docs/tf-online.md).
*/
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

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
};

struct Remote
{
    u64 Id;
    ULONG Address;
    SOCKET Lobby;
    Listener Listeners[MAX_LISTENERS];
    int ListenerCount;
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

volatile bool Active = false;
bool Hosting = false;
u64 Self = 0;
u64 Lobby = 0;
SOCKET LobbySocket = INVALID_SOCKET;
CRITICAL_SECTION Lock;
Remote Remotes[MAX_REMOTES];
int RemoteCount = 0;
long Counts[6]; // lobby out/in, match out/in, dropped, injected
FILE* Log = NULL;

void Note(const char* format, ...)
{
    if (Log == NULL) {
        return;
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(Log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list args;
    va_start(args, format);
    vfprintf(Log, format, args);
    va_end(args);
    fputc('\n', Log);
    fflush(Log);
}

unsigned short Swap(unsigned short v)
{
    return (unsigned short)((v >> 8) | (v << 8));
}

sockaddr_in Address_Of(ULONG address, unsigned short port)
{
    sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = address;
    a.sin_port = Swap(port);
    return a;
}

ULONG Loopback(int n)
{
    return 127u | ((ULONG)n << 24);
}

bool Has_Flag(const char* name)
{
    char path[MAX_PATH];
    return TF_Documents_Path(name, path, sizeof(path)) && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

Identity User(u64 id)
{
    Identity who;
    memset(&who, 0, sizeof(who));
    who.Type = 16;
    who.Size = 8;
    who.SteamId = id;
    return who;
}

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
**	The remote for a Steam player, given the next loopback address the first time; caller holds Lock.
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
    r->Address = Loopback(2 + RemoteCount);
    r->Lobby = Bound_Socket(r->Address, LOBBY_PORT);
    bool lobby_port = r->Lobby != INVALID_SOCKET;
    if (!lobby_port) {
        r->Lobby = Bound_Socket(r->Address, 0);
    }
    ++RemoteCount;
    Note("remote %llu = 127.0.0.%d, lobby socket %s", id, 1 + RemoteCount, lobby_port ? "on 24298" : "on a spare port");
    return r;
}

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
**	Binds the stand-in for a remote's server port before the launcher first sends to it; caller holds Lock.
*/
Listener* Listener_For(Remote* r, unsigned short port, bool create)
{
    for (int i = 0; i < r->ListenerCount; ++i) {
        if (r->Listeners[i].Port == port) {
            return &r->Listeners[i];
        }
    }
    if (!create || r->ListenerCount == MAX_LISTENERS) {
        return NULL;
    }
    Listener* l = &r->Listeners[r->ListenerCount];
    memset(l, 0, sizeof(*l));
    l->Port = port;
    l->Sock = Bound_Socket(r->Address, port);
    Note("listener for %llu port %u: %s", r->Id, port, l->Sock != INVALID_SOCKET ? "bound" : "BIND FAILED");
    if (l->Sock == INVALID_SOCKET) {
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
    if (r->FlowCount == MAX_FLOWS) {
        return NULL;
    }
    Flow* f = &r->Flows[r->FlowCount];
    f->ServerPort = server_port;
    f->ClientPort = client_port;
    f->Sock = Bound_Socket(r->Address, 0);
    Note("flow for %llu: client port %u to local %u: %s", r->Id, client_port, server_port,
         f->Sock != INVALID_SOCKET ? "open" : "FAILED");
    if (f->Sock == INVALID_SOCKET) {
        return NULL;
    }
    ++r->FlowCount;
    return f;
}

void Send_Match(u64 to, int kind, unsigned short server_port, unsigned short client_port, const char* data, int size)
{
    static char packet[2048];
    if (size > (int)sizeof(packet) - MATCH_HEADER) {
        ++Counts[4];
        return;
    }
    packet[0] = (char)kind;
    packet[1] = 0;
    memcpy(packet + 2, &server_port, 2);
    memcpy(packet + 4, &client_port, 2);
    memcpy(packet + MATCH_HEADER, data, size);
    Send(to, CHANNEL_MATCH, packet, MATCH_HEADER + size);
    ++Counts[2];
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
            Remote* r = Remote_For(from);
            if (r != NULL && channels[c] == CHANNEL_LOBBY) {
                sockaddr_in launcher = Address_Of(Loopback(1), LOBBY_PORT);
                RealSendto(r->Lobby, data, size, 0, (const sockaddr*)&launcher, sizeof(launcher));
                ++Counts[1];
            } else if (r != NULL && channels[c] == CHANNEL_MATCH && size >= MATCH_HEADER) {
                unsigned short server_port;
                unsigned short client_port;
                memcpy(&server_port, data + 2, 2);
                memcpy(&client_port, data + 4, 2);
                ++Counts[3];
                if (data[0] == 0) {
                    Flow* f = Flow_For(r, server_port, client_port);
                    if (f != NULL) {
                        sockaddr_in server = Address_Of(Loopback(1), server_port);
                        RealSendto(f->Sock, data + MATCH_HEADER, size - MATCH_HEADER, 0, (const sockaddr*)&server,
                                   sizeof(server));
                        ++Counts[5];
                    }
                } else {
                    Listener* l = Listener_For(r, server_port, false);
                    if (l != NULL && l->HasClient) {
                        sockaddr_in client = l->Client;
                        client.sin_port = Swap(client_port);
                        RealSendto(l->Sock, data + MATCH_HEADER, size - MATCH_HEADER, 0, (const sockaddr*)&client,
                                   sizeof(client));
                        ++Counts[5];
                    } else {
                        ++Counts[4];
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
                    Send_Match(r->Id, 1, fl->ServerPort, fl->ClientPort, buf, got);
                }
            }
        }
    }
    LeaveCriticalSection(&Lock);
}

bool Wait_For(u64 call, void* out, int size, int expected)
{
    for (int i = 0; i < 300; ++i) {
        bool failed = false;
        if (CallDone(Utils, call, &failed)) {
            return CallResult(Utils, call, out, size, expected, &failed) && !failed;
        }
        Sleep(100);
    }
    return false;
}

/*
**	Opens a public TF lobby, or finds and joins one; false when neither worked.
*/
bool Enter_Lobby(HMODULE api)
{
    if (Hosting) {
        LobbyCreated created;
        memset(&created, 0, sizeof(created));
        u64 call = ((CreateLobbyFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_CreateLobby"))(Mm, LOBBY_PUBLIC, 8);
        if (!Wait_For(call, &created, sizeof(created), CB_LOBBY_CREATED) || created.Result != 1) {
            Note("could not create a lobby");
            return false;
        }
        Lobby = created.Lobby;
        ((SetLobbyDataFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_SetLobbyData"))(Mm, Lobby, "tf_online", "1");
        Note("hosting lobby %llu", Lobby);
        return true;
    }
    StringFilterFn filter = (StringFilterFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListStringFilter");
    DistanceFilterFn distance =
        (DistanceFilterFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListDistanceFilter");
    RequestLobbyListFn request = (RequestLobbyListFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_RequestLobbyList");
    LobbyByIndexFn by_index = (LobbyByIndexFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_GetLobbyByIndex");
    JoinLobbyFn join = (JoinLobbyFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_JoinLobby");
    for (int attempt = 0; attempt < 120; ++attempt) {
        filter(Mm, "tf_online", "1", 0);
        distance(Mm, DISTANCE_WORLDWIDE);
        unsigned found = 0;
        if (Wait_For(request(Mm), &found, sizeof(found), CB_LOBBY_MATCH_LIST) && found > 0) {
            u64 id = by_index(Mm, 0);
            LobbyEnter entered;
            memset(&entered, 0, sizeof(entered));
            if (Wait_For(join(Mm, id), &entered, sizeof(entered), CB_LOBBY_ENTER) && entered.Response == 1) {
                Lobby = id;
                Note("joined lobby %llu", Lobby);
                return true;
            }
        }
        Sleep(5000);
    }
    Note("no lobby to join");
    return false;
}

/*
**	Logs Steam's ping to each remote and whether its session goes direct or through Valve's relay.
*/
void Note_Routes(void)
{
    static char info[2048];
    static char status[2048];
    for (int i = 0; i < RemoteCount; ++i) {
        memset(info, 0, sizeof(info));
        memset(status, 0, sizeof(status));
        Identity who = User(Remotes[i].Id);
        int state = SessionInfo(Msgs, &who, info, status);
        int ping;
        int flags;
        memcpy(&ping, status + 4, sizeof(ping));
        memcpy(&flags, info + 440, sizeof(flags));
        char pop[5] = {0};
        for (int c = 0; c < 4; ++c) {
            char ch = info[172 + 3 - c];
            pop[c] = (ch >= 32 && ch < 127) ? ch : '.';
        }
        Note("route to %llu: state %d, ping %d ms, %s %s", Remotes[i].Id, state, ping,
             (flags & 16) ? "relayed via" : "direct", (flags & 16) ? pop : "");
    }
}

/*
**	Keeps a remote for every other lobby member and its Steam session open.
*/
void Refresh_Members(void)
{
    int count = MemberCount(Mm, Lobby);
    for (int i = 0; i < count; ++i) {
        u64 who = MemberByIndex(Mm, Lobby, i);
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
}

DWORD WINAPI Relay(void*)
{
    Sleep(20000);
    HMODULE api = GetModuleHandleA("steam_api.dll");
    if (api == NULL) {
        Note("no steam_api: online off");
        return 0;
    }
    Mm = ((AccessorFn)GetProcAddress(api, "SteamAPI_SteamMatchmaking_v009"))();
    void* user = ((AccessorFn)GetProcAddress(api, "SteamAPI_SteamUser_v023"))();
    Utils = ((AccessorFn)GetProcAddress(api, "SteamAPI_SteamUtils_v010"))();
    Msgs = ((AccessorFn)GetProcAddress(api, "SteamAPI_SteamNetworkingMessages_SteamAPI_v002"))();
    void* net_utils = ((AccessorFn)GetProcAddress(api, "SteamAPI_SteamNetworkingUtils_SteamAPI_v004"))();
    CallDone = (CallDoneFn)GetProcAddress(api, "SteamAPI_ISteamUtils_IsAPICallCompleted");
    CallResult = (CallResultFn)GetProcAddress(api, "SteamAPI_ISteamUtils_GetAPICallResult");
    SendToUser = (SendToUserFn)GetProcAddress(api, "SteamAPI_ISteamNetworkingMessages_SendMessageToUser");
    ReceiveMessages = (ReceiveFn)GetProcAddress(api, "SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel");
    Accept = (AcceptFn)GetProcAddress(api, "SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser");
    Release = (ReleaseFn)GetProcAddress(api, "SteamAPI_SteamNetworkingMessage_t_Release");
    MemberCount = (MemberCountFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_GetNumLobbyMembers");
    MemberByIndex = (MemberByIndexFn)GetProcAddress(api, "SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex");
    SessionInfo = (SessionInfoFn)GetProcAddress(api, "SteamAPI_ISteamNetworkingMessages_GetSessionConnectionInfo");
    if (Mm == NULL || user == NULL || Utils == NULL || Msgs == NULL || net_utils == NULL || CallDone == NULL
        || CallResult == NULL || SendToUser == NULL || ReceiveMessages == NULL || Accept == NULL || Release == NULL
        || MemberCount == NULL || MemberByIndex == NULL || SessionInfo == NULL) {
        Note("steam interfaces missing: online off");
        return 0;
    }
    Self = ((GetSteamIdFn)GetProcAddress(api, "SteamAPI_ISteamUser_GetSteamID"))(user);
    ((InitRelayFn)GetProcAddress(api, "SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess"))(net_utils);
    Note("steam user %llu, %s", Self, Hosting ? "hosting" : "joining");
    if (!Enter_Lobby(api)) {
        return 0;
    }
    Active = true;
    DWORD last_members = 0;
    DWORD last_stats = GetTickCount();
    for (;;) {
        DWORD now = GetTickCount();
        if (now - last_members >= 2000) {
            last_members = now;
            Refresh_Members();
        }
        if (now - last_stats >= 10000) {
            last_stats = now;
            Note("lobby out %ld in %ld; match out %ld in %ld; injected %ld dropped %ld", Counts[0], Counts[1],
                 Counts[2], Counts[3], Counts[5], Counts[4]);
            Note_Routes();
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
    if (Active && name != NULL && len >= (int)sizeof(sockaddr_in) && name->sa_family == AF_INET) {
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

} // namespace

bool TF_Online_Sendto(SOCKET s, const char* buf, int len, const sockaddr_in* to)
{
    if (!Active) {
        return false;
    }
    if (to->sin_addr.s_addr == INADDR_BROADCAST && to->sin_port == Swap(LOBBY_PORT)) {
        LobbySocket = s;
        EnterCriticalSection(&Lock);
        for (int i = 0; i < RemoteCount; ++i) {
            Send(Remotes[i].Id, CHANNEL_LOBBY, buf, len);
            ++Counts[0];
        }
        LeaveCriticalSection(&Lock);
        return false;
    }
    EnterCriticalSection(&Lock);
    Remote* r = Remote_At(to->sin_addr.s_addr);
    bool taken = false;
    if (r != NULL && s == LobbySocket) {
        Send(r->Id, CHANNEL_LOBBY, buf, len);
        ++Counts[0];
        taken = true;
    } else if (r != NULL) {
        Listener_For(r, Swap(to->sin_port), true);
    }
    LeaveCriticalSection(&Lock);
    return taken;
}

const char* TF_Online_Install(void)
{
    bool host = Has_Flag("tf_online_host.flag");
    bool join = Has_Flag("tf_online_join.flag");
    if (!host && !join) {
        return "online: off";
    }
    HMODULE ws2 = GetModuleHandleA("ws2_32.dll");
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
        || Select == NULL || IsSet == NULL || CloseSocket == NULL || stock == NULL || slot == NULL || *slot != (void*)stock) {
        return "online: unknown launcher imports, left alone";
    }
    char path[MAX_PATH];
    if (TF_Documents_Path("tf_online.log", path, sizeof(path))) {
        Log = fopen(path, "a");
    }
    InitializeCriticalSection(&Lock);
    Hosting = host;
    RealConnect = stock;
    DWORD old;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        return "online: could not patch";
    }
    *slot = (void*)&Online_Connect;
    VirtualProtect(slot, sizeof(*slot), old, &old);
    HANDLE thread = CreateThread(NULL, 0, &Relay, NULL, 0, NULL);
    if (thread != NULL) {
        CloseHandle(thread);
    }
    return host ? "online: hosting" : "online: joining";
}
