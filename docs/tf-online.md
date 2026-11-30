# Tiberian Factions Online

**Status:** Design. Nothing built; the Steam probe below comes first.
**Open:** the Steam probe; the main menu's room for an eleventh button; the online browser and the relay.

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
  address, and the DLL forwards both ways. No VPN, no port forwarding, and no player sees another's IP.
- **Same mods only.** The browser lists matching lobbies only, and the launcher's own MODS REQUIRED check
  still runs on Join.

The launcher already links Steam's lobby and networking interfaces (`SteamMatchMaking009`,
`SteamNetworkingMessages002`), and `steam_api.dll` in the game folder exports their flat API.

## The Steam probe

Before anything is built, a test DLL on two machines with different Steam accounts answers:

- Is `steam_api` reachable from our DLL inside the launcher, with the user logged in?
- Can it create a public lobby carrying the TF tag and data?
- Does the other account find it by asking for the tag, and can one message cross Steam's relay between them?
- Does a vanilla client's online browser stay clear of the TF lobby?
