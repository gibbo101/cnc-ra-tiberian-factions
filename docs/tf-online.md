# Tiberian Factions Online

**Status:** Reference. Ships in 5.8.0: the online page, the main menu's TIBERIAN FACTIONS ONLINE button, SKIRMISH
without its online tabs, and the Steam relay.
**Open:** Invite.

With a mod enabled the base game turns its online play off, so a TF match was LAN only
(`lan-over-internet.md` carries LAN to friends over a private network). TF Online is the mod's own online
play: public games any player with the same mods can find and join, carried by Steam. EA's online service,
its buttons and its handlers are never used.

## What the player sees

- **The main menu.** SKIRMISH & ONLINE reads SKIRMISH, and **TIBERIAN FACTIONS ONLINE** sits under LAN MODE.
  The menu was full, so its box and button column grow by one row downwards and every button keeps its size
  (`scripts/bui_mainmenu_pack_notice.py`).
- **The skirmish lobby** has no tab bar: with a mod loaded Quickmatch, Join and Host were greyed out. A loose
  copy of the lobby hides `TopTabButtons_Group` (`scripts/bui_skirmish_tabs.py`), so the game without TF is
  untouched.
- **The online page** (`TF_ONLINE.BUI`, `scripts/bui_online_build.py`) is a copy of the launcher's LAN Join
  screen run by the mod (`bui-front-end-modding.md`), so it looks like the game's own JOIN MATCH screen:
  - the title, **Join** and **Host** tabs (Host hosts a game), and a status line shown only while something is
    happening or has gone wrong ("Joining...", "Steam didn't answer...");
  - the Join list in its stock rows: host, map, players (`1/6`), the padlock on a game this player can't join.
    The list is refilled only when the games change, so it keeps its scroll while the page redraws;
  - the selected game's map preview, its start positions as plain white rings (the page's own copy of the
    preview, `TF_ON_MINIMAP.BUI`), and its map, mode, players, climate and size in the stock map details;
  - **ADD-ONS | RULES**: each of the host's add-ons with a green tick when this player has the same one, a red
    cross when not (missing, another version, or one the host doesn't have), and on any cross the amber note
    "All add-ons must match." with **GO TO ADD-ONS**, which opens the ADD-ONS screen. Every add-on must match:
    add-ons change game mechanics. Or the stock rules panel, view-only, with the host's rules;
  - **BACK**, **JOIN WITH CODE**, and **JOIN** once a joinable game is selected whose map the player has;
  - for a Workshop map the player lacks, the stock missing-map picture and **Download**, which fetches it through
    the launcher's own Syncing Map dialog; the preview and JOIN follow once it is in.
- **Private games.** The online lobby's host has the stock **PRIVATE LOBBY** box and its CODE in the bottom bar.
  Ticking it opens the stock "Setting lobby to private" dialog with a random four-digit code to keep or type
  over; CONFIRM makes the game private, unticking makes it public again. A private game stays off every list.
  **JOIN WITH CODE** opens the stock "Chosen game is private" dialog: the right code joins the game like a
  listed one, a wrong one says no game has it.
- **HOST GAME** opens the game on Steam, closes the page, opens LAN MODE and presses its Host tab, so the player
  lands in a hosted lobby. **JOIN GAME** joins the game on Steam, opens LAN MODE and joins the host's game from
  its Join list, so the player lands in the host's lobby. The launcher's own lobby does the rest: slots,
  factions, map, ready and Start.
- **The online lobby** is the launcher's LAN lobby titled TIBERIAN FACTIONS ONLINE, without its Join and Host tabs
  or User Maps, keeping its stock map download. Once it closes outside a match, by Back or at a match's end, the
  online page opens again and the player leaves the game.
- **Without Steam** (the EA app or Epic copies, or Steam offline) the button opens a message saying TF Online
  needs the Steam version, signed in to Steam.
- **With other mods loaded** the button opens a message naming them: online play is Tiberian Factions and its
  add-ons only (TS-HD Assets, the Theatres add-ons, and the Red Alert 2 and C&C3 asset packs), so the player
  switches the rest off and restarts.

## Still to build on the page

- Invite: a Steam invite into a TF game needs its own handling; the launcher's is for its own lobbies.

## How it works

- **A public Steam lobby per game.** Hosting opens one carrying `tf_online_proto` (the relay's protocol,
  `2`), the host's name, TF version, add-ons and player names, and whether a match is on. The page asks Steam
  for lobbies with this protocol only. Lobbies are listed per Steam app, so TF's sit beside the game's own;
  the game's browser filters on its own keys.
- **Version matching.** A player's version is TF's `ccmod.json` version, with " beta" on the beta item's build
  (`beta-channel.md`); their add-ons are TF's add-ons and packs loaded this session, `Name high.low`, sorted and
  joined by `;`. A game is joinable when both match exactly, it has fewer than eight players and no match is on.
  The launcher's MODS REQUIRED check still runs on Join.
- **Steam's networking carries the game.** The launcher's lobby messages (UDP 24298) and the match connection
  (UDP 16000) go through Steam to each player. Each remote player appears to the launcher as its own loopback
  address (`127.0.0.N`), so the launcher runs its LAN flow unchanged. No VPN and no port forwarding.
- **Relay-only: no player sees another's IP address.** Before any session the relay sets Steam's
  `P2P_Transport_ICE_Enable` (104) to 0, so Steam never connects players directly and every session runs through
  Valve's relays; if Steam refuses the setting, online stays off. The base game's online play is the same for
  players: every packet of a vanilla match goes to one EA server on Amazon, never to another player.
- **An online game stays off the real LAN.** While the player is in a game lobby, the launcher's lobby
  broadcasts go only to the lobby's members over Steam, so two players on one network never hear a game twice
  (the two-path hazard in `lan-over-internet.md`); Steam carries them through its relay like any other pair.
- **Private games.** The host's code sits in its lobby as `tf_code` (empty for a public game). Lists skip a
  lobby with a code; JOIN WITH CODE asks Steam for the lobby with this protocol and that code, checks its version
  and add-ons as for a listed game, and joins it. The code keeps a game off the list: anyone reading Steam's
  lobby data for the app could still see it.
- **Leaving.** A game lobby is left when its LAN screen goes quiet: nothing sent from the lobby socket and no match
  traffic for 45 s, after a minute's grace to reach the LAN screen. Opening the online page leaves it at once. A
  joiner leaves when the host does: Steam hands a lobby to another member rather than closing it, so the joiner
  watches for the owner changing. A player whose Steam client loses its connection to Steam leaves the lobby, and
  the others stop relaying to them: they are out of the match, as in the game's own online play. A member who leaves
  loses their relay sockets; a later member gets the next unused loopback address, so the launcher never takes them
  for the one who left.
- **The relay never stalls.** While it waits on Steam (creating, listing or joining a lobby) it keeps relaying.

The launcher already links Steam's lobby and networking interfaces (`SteamMatchMaking009`,
`SteamNetworkingMessages002`), and `steam_api.dll` in the game folder exports their flat API.

## The relay

`redalert/tf_online.cpp` runs a thread in the launcher. It waits for `steam_api.dll` and a logged-in user,
then runs the page's commands (host, join, leave, refresh), the two lobbies and the relay. The page in
`tf_launcher.cpp` only posts commands and draws the relay's lists.

- **Each game lobby member gets a loopback address** of its own, `127.0.0.2` upward, and a socket bound there on
  24298 that hands the member's lobby messages (Steam channel 78) to the launcher at `127.0.0.1:24298`. The
  launcher logs them as `From: 127.0.0.2:24298`.
- **The `sendto` hook** (`tf_lan_bridge.cpp`) asks the relay first. It sends the launcher's lobby broadcast to
  every member instead of the LAN, and takes any datagram the lobby socket (the one that broadcasts) sends to
  a member's address, sending it over Steam. It also hands each lobby broadcast back to the launcher at
  `127.0.0.1:24298`, as a LAN broadcast reaches its sender.
- **The match connection.** The `connect` hook (WS2_32 ordinal 4) and the `sendto` hook bind a stand-in socket
  at the member's address and port (`127.0.0.2:16000`) before the launcher's first datagram reaches it. What
  the stand-in hears travels on channel 79 with a 6-byte header (direction, server port, client port); on the
  host, a socket at the joiner's address carries it to the local match server, and the server's replies go
  back the same way. The host forwards only to the instance servers' ports, 16000 to 16031.
- **It needs the LAN bridge's `sendto` hook.** On a launcher build whose imports the bridge doesn't recognise,
  TF Online stays off too.
- Steam sends are unreliable and unbuffered: the launcher's own protocol does the rest.
- **The game's details.** The host publishes its lobby's map, mode, players, climate and size, then its rules
  (the five values and seven checkboxes of the stock rules panel), then its map key and each rules slider's
  `position/maximum`, and for a Workshop map its `custom_map_hash`, tab-separated in `tf_map`. A slider (cast
  `0x610140`) keeps its maximum at `+0x200` and its position at `+0x208`, and is set with `0xF8AC70`
  (position, notify), so the page's sliders match the host's; values outside sane bounds are ignored.
  The key is the LAN session's current map (`0x7BFF10` on the session from `0x5F7200`, a `std::string`); the
  page looks it up in the player's own maps (`0x14FE6C0` on `0x20E8300`) and hands it to its minimap
  (`0x6D09D0`, the sub-scene's object, vtable `0x1C19C64`), as the Join screen does. It reads them from
  its lobby's own sub-screens, `Map_Preview_Scene` and `MatchDetails_Scene`: a sub-scene widget (kind 6) holds
  its scene at `+0x1F4`, a text widget its string at `+0x1B4`, a button its toggled state at `+0x1B4`. The page
  fills the same stock widgets in its own copies. The host's `BC_UPDATE_MATCH_DATA_MESSAGE_ID` broadcast carries
  the rules too, as JSON at bit 3 of a bitstream split over two packets, but the labels are simpler to read.
- **Workshop maps.** A Workshop map's key is `UGC_<owner>_<file id>_MAPDATA`, both in hex. The host reads the
  map's `custom_map_hash` from its session's settings (`0x7C00F0` on the session, its value table at `+0xB0`,
  read with `0x9A4790`). The page's Download calls the launcher's Workshop manager (`0x5C5310`) with the file
  id and that hash (`0x7500F0`, `__thiscall`, id low, id high, hash, 0), as the LAN Join screen's Download does;
  the manager subscribes the player to the map and checks it against the hash, and its dialog is closed with
  `0x5C3EC0` once the map is in the player's list. Its "?" is the launcher's own map
  `Mobius_Red_Alert_Multiplayer_Placeholder_Missing_Map`.
- **The private-game dialog** is the stock one (`UI_PRIVATEGAME_DIALOG.BUI`) built hidden into both the online
  lobby and the page and drawn last: opened as a scene of its own it sits under the LAN lobby. Its code box is
  an edit box (cast `0x5F45C0`) whose text is a wide string at `+0x1F0`, shown from the character at `+0x290`,
  and set with `0xF63D80`. The lobby's PRIVATE LOBBY box and the dialog's buttons are bound with the lobby's
  own bind (`0x684340`), the page's with its screen's.
- **The page's hand-off** calls the main menu's LAN MODE handler (`0x6B2E60`, `__stdcall`, argument ignored),
  then, once the LAN screen is open (holder `0x1FA8040`, screen `+4`, behaviour object `+0x330`), its Host tab
  handler (`0x691D30`, `__thiscall`). A joiner's goes through the Join list instead: the call at `0x6947A4` that
  fills each entry (`0x6BBBB0`, `__thiscall`, eleven arguments, the first the host's name as a wide string) is
  redirected so the page remembers each entry, and the host's is selected (`0x695E00`, `__thiscall`, the
  entry) and joined (`0x693410`, the Join button's handler).
- **The online lobby** is held at `0x1FA57B0` (same screen and object offsets); the page restyles it four times a
  second through its widgets (`Title_Text`, `TopTabButtons_Group`, `Icon_Button_BrowseWorkshop`), and the host's
  PRIVATE LOBBY box. Its Back is bound to the mod's own handler (the push of `0x686CE0` at `0x689494`), which runs
  the stock one and reopens the page at once. During a match every front-end screen is closed, and at a match's end
  the launcher returns to the LAN screen: once the lobby is closed and the LAN screen is open, the page closes it
  (its Back handler, `0x6916A0`, `__stdcall`) and opens. A host who cancels before a match sends joiners to the main
  menu instead; when the Steam game has ended with no match played, the page opens straight away. Relay traffic
  plays no part, so a stall or an AI-only match never looks like leaving.
- **Busy.** While a Host or Join waits on Steam the page ignores the other buttons; Back or GO TO ADD-ONS
  abandons it and leaves any game it opens. A hand-off whose LAN screen never shows the game within 30 s
  returns to the page with a message.
- Every handler is checked against its first bytes first; on another launcher build the page says to open LAN
  MODE by hand instead.
- The dev and beta builds (`beta-channel.md`) log to `Documents/CnCRemastered/tf_online.log`: the lobbies, status
  changes, each player's ping and route every 10 s, and the relay's counts. Past 1 MB it moves to
  `tf_online.old.log` at the next launch.

## What the Steam probe showed

A test DLL on two machines with different Steam accounts, one hosting and one joining:

- **Steam is reachable.** `steam_api.dll` is loaded in the launcher, and a thread of ours gets the flat API's
  interfaces (`SteamAPI_SteamMatchmaking_v009`, `SteamUser_v023`, `SteamUtils_v010`,
  `SteamNetworkingMessages_SteamAPI_v002`, `SteamNetworkingUtils_SteamAPI_v004`) with the player logged in.
- **Call results can be polled.** `IsAPICallCompleted` and `GetAPICallResult` return each call's result to
  our thread, though the launcher runs Steam's callbacks itself.
- **Lobbies work under the game's app.** A public lobby was created and tagged with `SetLobbyData`; the other
  account found it at once with a string filter and the worldwide distance filter, read its data, joined it
  and read its owner.
- **Messages cross both ways.** `SendMessageToUser` on a channel of our own reached the other player in each
  direction, and the launcher left that channel alone. Each side sends before it expects to receive, which
  opens the session without handling Steam's session-request callback.
- **Across two networks too.** With the joiner on a phone's mobile hotspot and the host on a home network,
  the joiner found and joined the lobby within a second, and messages crossed both ways after about 7 s.
  `GetSessionConnectionInfo` reports a relayed session as `P2P SDR` with flag 16 and the relay's POP (`lhr`).
- **Layout trap:** in this SDK's `SteamNetworkingMessage_t` the sender's identity starts at byte 12, not 16.

## How it was verified

- **Two networks.** A home-network host and a joiner on a phone's mobile hotspot, no other path between them:
  the joiner listed the host's LAN game, joined, readied, connected to the match server (which accepted it
  from `127.0.0.2`), and its MCV deployed on the host's simulation, with about 2,600 match packets each way in
  the first minute and none dropped.
- **Relay-only.** A PC on a home network and a Deck on a phone's mobile hotspot played a match each way round.
  Both route logs showed every check relayed and none direct (pings 47 to 73 ms with the PC hosting, 72 to 110 ms
  with the Deck hosting), about 11,000 match packets each way, none dropped, and the player felt no lag. A packet
  capture on the PC found the game's UDP going only to Valve relay addresses.
- **Played.** A player played a match from the joining side (host on the phone hotspot, joiner on a home
  network) and found it no different from LAN. Steam's ping over two minutes: 48 to 77 ms, average 62 ms,
  direct for most of it and through Valve's London relay for the rest; about 4,500 match packets each way,
  none dropped.
- **The page, end to end, on one network.** The host pressed HOST GAME and landed in a hosted LAN lobby; the
  joiner's page listed the game; JOIN GAME opened LAN MODE with the game in the Join list; every lobby message the
  joiner heard came from `127.0.0.2`, none over the LAN; the match ran over Steam's direct path (6 to 10 ms) and the
  joiner's MCV deployed.
- **Straight into the lobby and back.** A PC joined a Deck's game from the page and landed in its lobby, titled
  TIBERIAN FACTIONS ONLINE without the tabs or User Maps; Back from it returned to the page at once, out of the
  game. A match started from it and quit by the host returned both players to the page.
- **Private games.** A Deck hosted, ticked PRIVATE LOBBY and confirmed the random code: the game left the PC's
  list. The PC typed the code under JOIN WITH CODE and landed in the Deck's lobby; a wrong code said no game had
  it, and unticking listed the game again.
- **Workshop maps.** With the Deck hosting Workshop maps the PC lacked, the page showed the missing-map picture
  and Download without JOIN; Download fetched each map, the dialog closed itself, and the preview and JOIN
  appeared.
- **The base game's browser stays clear.** With a Deck hosting a TF game, an unmodded copy's Join list showed
  the base game's own online games and not the TF one.
- **More games than the list shows.** With seven games in the list, the wheel scrolled it, a click selected one row
  at a time, and JOIN GAME showed only for a joinable game; the scroll held through the page's redraws.
