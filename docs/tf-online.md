# Tiberian Factions Online

**Status:** Design. A probe has run the Steam half from inside the launcher; nothing else is built.
**Open:** whether a vanilla client's online browser stays clear of TF lobbies; direct or relay-only
connections; the main menu's room for an eleventh button; the online browser and the relay.

With a mod enabled the base game turns its online play off, so today a TF match is LAN only
(`lan-over-internet.md` carries LAN to friends over a private network). TF Online is the mod's own online
play: public games any player with the same mods can find and join, carried by Steam. EA's online service,
its buttons and its handlers are never used.

## What the player sees

- **The main menu.** SKIRMISH & ONLINE reads SKIRMISH, and a new **TIBERIAN FACTIONS ONLINE** button sits
  beside TIBERIAN FACTIONS ADD-ONS and SETTINGS. The menu already fills its panel, so the eleventh button
  needs a taller panel or a merged entry.
- **The skirmish screen** opens straight into skirmish setup: its tab bar (Skirmish, Quickmatch, Join, Host)
  is gone. Our loose copy of the screen's BUI drops it, so the game without TF is untouched; hiding the
  widgets from the DLL as the screen opens is the fallback.
- **TIBERIAN FACTIONS ONLINE** is our own screen, built as the ADD-ONS, encyclopedia and Settings screens are
  (`bui-front-end-modding.md`): a list of public TF games whose mods match the player's, each with its host,
  map, player count and mods, and **Host**, **Join**, **Refresh** and **Back**.
- **Host** and **Join** lead into the launcher's own lobby screen for slots, factions, map, ready and Start:
  the one screen that can launch a match. The LAN screen lists only games on the player's own network.

## How it works

- **A public Steam lobby per game.** Hosting opens one, tagged as a TF game with the host's mod list and
  versions in its data. The browser asks Steam only for that tag and shows only lobbies whose mods match.
  The game's own online browser filters on its own tags, so TF lobbies stay out of it.
- **Steam's relay carries the game.** The launcher's lobby messages (UDP 24298) and the match connection
  (UDP 16000) go through Steam's networking to each player. Each remote player appears to the launcher as
  its own loopback address (`127.0.0.N`), so the launcher runs its LAN flow unchanged: it answers that
  address, and the DLL forwards both ways. No VPN and no port forwarding. Steam connects players directly
  when it can, which shows each their public IP; relay-only keeps them hidden, a choice still open.
- **Same mods only.** The browser lists matching lobbies only, and the launcher's own MODS REQUIRED check
  still runs on Join.
- **Steam version only.** Without `steam_api.dll` loaded and a logged-in user in the launcher (the EA app or
  Epic copies), the TIBERIAN FACTIONS ONLINE button is hidden.

The launcher already links Steam's lobby and networking interfaces (`SteamMatchMaking009`,
`SteamNetworkingMessages002`), and `steam_api.dll` in the game folder exports their flat API.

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
- **Messages cross both ways.** `SendMessageToUser` on a channel of our own (77) reached the other player in
  each direction, and the launcher left that channel alone. Each side sends before it expects to receive,
  which opens the session without handling Steam's session-request callback.
- **Across two networks too.** With the joiner on a phone's mobile hotspot and the host on a home network,
  the joiner found and joined the lobby within a second, and messages crossed both ways after about 7 s.
  `GetSessionConnectionInfo` showed Steam connecting the two directly first (`P2P ICE`, the joiner's public
  address), then moving the session to its relay (`P2P SDR`, flag 16, POP `lhr`) without a dropped message.
- **Layout trap:** in this SDK's `SteamNetworkingMessage_t` the sender's identity starts at byte 12, not 16.
- **Not yet checked:** whether a vanilla client's online browser lists a TF lobby.
