# Lobby colours

**Status:** Reference. Ships in 6.0.0.

In a LAN or TF Online lobby hosted by a launcher running TF, a joiner can pick a colour an AI holds, and the two swap, as the host always could. A
colour another human holds is refused, as in stock: the pick reverts on every screen.

## How it works
- The host's launcher decides every colour change. A joiner's pick reaches it as a `BC_PLAYER_COLOR_MESSAGE`
  (host, requester and target Steam IDs, then the colour 0 to 7). The host applies it and broadcasts the lobby,
  or refuses by broadcasting the lobby unchanged.
- In stock ClientG 1.153 (`LANMultiplayerManagerClass`'s handler at `0x79CFD0`) a free colour is applied for a player
  picking their own, but a held one swaps only when the requester is the host.
- `tf_lobby_colours.cpp` rewrites that check (35 bytes at `0x79D0F8`): a holder whose player entry has the AI flag
  (`+0x5C`) swaps for anyone, and otherwise only the host swaps. The swap and the broadcast are the launcher's own
  code.
- The patch goes in once, at ClientG's load of the DLL (`TF_Launcher_Install`), on every machine. Only the host's
  copy matters, as only the host handles colour requests. On another launcher build it leaves the bytes alone.
- TF Online carries the LAN lobby through its relay (`tf-online.md`), so the same handler serves it; the patch is
  play-tested in a LAN lobby only. The stock
  Steam-lobby handler (`CoordinatorMultiplayerManagerClass`) keeps the stock rule; neither LAN nor TF Online uses it.
- When the host lets players set others' colours (a lobby flag the stock handler checks first), a joiner can also
  move another human into an AI's colour, as stock already lets them give another player a free colour.

## Not a switch
It is a bug fix: players took the revert for a fault. It has no Settings row (`player-settings.md`).
