# LAN games over the internet

**Status:** Design. A launcher hook carries LAN lobby broadcasts to listed players on other networks; a
two-player match has run between a home network and a phone hotspot over Tailscale. Ships in 5.8.0, idle until a
player writes `tf_lan_peers.txt`; `[Lan] Internet=0` in `tf_settings.ini` turns it off.
**Open:** none.

With a mod enabled the base game turns its online multiplayer off, so a modded match is a LAN match. This
design keeps it a LAN match and carries the LAN traffic to friends elsewhere, over a private network such
as Tailscale or ZeroTier. EA's online service is never involved, and the launcher's own join check, which
needs every player on the same enabled mods, still runs unchanged.

## How a LAN game talks

Every lobby message is a UDP broadcast from port 24298 to `255.255.255.255:24298`, from every player, and
every player hears every message. A message carries no IP address: a receiver takes the sender's address
from the packet. The launcher logs each one in `log/LogFile_0.txt` as `BCMsgID::Dispatch -- Msg: <name>,
From: <address>:24298`.

| Message | Sent by | When |
|---|---|---|
| `BC_FIND_SERVERS_MESSAGE` | a player on the Join tab | every 5 s |
| `BC_ANNOUNCE_SERVER_MESSAGE` | the host | in reply to a search |
| `BC_UPDATE_MATCH_DATA_MESSAGE_ID` | the host | every 3 s: name, map, version, rules and the enabled mods' Workshop IDs, names and versions as JSON |
| `BC_REQUEST_JOIN_SERVER_MESSAGE`, `BC_JOIN_MATCH_RESPONSE_MESSAGE` | joiner, host | on Join |
| `BC_SET_FACTION_MESSAGE`, `BC_SET_READY_MESSAGE`, `BC_CUSTOM_MAP_VERIFY_MESSAGE_ID`, ... | everyone | in the lobby |

When the match starts, each joiner connects to the host's instance server on UDP 16000 (encrypted, keyed
to the player's Steam ID), at the address the host's launch message came from. The host answers at the
joiner's address as it arrives. The host's own launcher connects over `127.0.0.1`.

Broadcasts stop at the router, and private networks like Tailscale don't carry them, so a friend elsewhere
never sees the lobby.

## The bridge

Each launcher loads the mod's DLL at start-up. `tf_lan_bridge.cpp` replaces the launcher's import of
WS2_32 `sendto` (ordinal 20). A send to `255.255.255.255:24298` goes out as normal, and again from the same
socket to each address in `Documents/CnCRemastered/tf_lan_peers.txt` (one address or host name per line,
`#` comments, reread when it changes). The copy leaves from port 24298, so the peer files it under the
sender's private-network address and answers there; the instance connection follows, because it uses the
launch message's source.

No file, or an empty one, sends no copies, though the hellos below still go out. The Settings page's GENERAL > LAN switch, FRIENDS
ELSEWHERE (key `[Lan] Internet` in `tf_settings.ini`, on by default), turns the bridge off: the launcher is
then exactly stock, hellos included. It is each player's own, read every 5 s, so it applies without a restart.

Every player on the far side of the link needs the hook and lists the players across the link, since the
lobby needs everyone's broadcasts, not just the host's. Players on the same network as the host list no
one: they already hear each other.

## Two paths to one player

A player listed in the peers file who also shares the network gets every message twice, once per path.
Whichever copy of the launch message lands last sets the address the joiner connects to. If the
private-network copy lands after the joiner has already connected over the LAN, the joiner reconnects from
the other address, the host rejects a second connection for that Steam ID, and the joiner drops out of the
match.

The bridge guards against it with hellos. Every 5 s while a launcher sends lobby broadcasts, it also
broadcasts a hello on UDP 24299 on its own network: `TFLB`, a random id, then each of its IPv4 addresses
(every adapter's, the private network's included). Each bridged launcher listens on 24299, and while a hello
from its network has listed a peer's address in the last 30 s, it sends that peer nothing. Broadcasts don't
cross a router or Tailscale, so only players who really share the network are left out, and they hear each
other over the LAN as vanilla does.

A player sharing the network who has the switch off sends no hellos, so listing them still doubles their
messages: list only players on other networks.

## Trying it without the DLL

`scripts/lan_relay.py` does the host's half from outside the game: it listens on the broadcast
address beside the launcher (so it never takes a peer's unicast) and resends this machine's own broadcasts
to the listed peers from port 24298. It needs the overlay's address to pin its source (`--via`, Tailscale's
`100.100.100.100` by default).

## How it was verified

A desktop host on a home network and a Steam Deck joiner on a phone's mobile hotspot, each with the hook and
listing the other's Tailscale address; Tailscale found a direct path through both routers (about 80 ms). The
Deck found the lobby, joined and readied; every lobby message from it reached the host from its Tailscale
address. It connected to the instance server at the host's Tailscale address, the host accepted it, and the
match ran on about 2 KB/s each way with no drops; the Deck's MCV deployed on the host's simulation. Both
machines' `LogFile_0.txt` and `InstanceLog_16000.txt` show each address.

The guard: the same two machines on one Wi-Fi network, each listing the other's Tailscale address. Until the
host opened its lobby the Deck's searches arrived over both paths; once the host's hellos began, they came
from the Deck's LAN address alone. The Deck joined, connected once to the host's LAN address and the match ran
with no reconnect.
