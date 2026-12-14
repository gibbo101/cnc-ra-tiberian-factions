# A client of our own

**Status:** Design. Nothing is built: this is the agreed shape, its requirements, the risks to settle first and the
first spikes.
**Open:** the Deck baseline, spike A (one HD frame from our own program), spike B (the hand-off from ClientG), the
determinism audit, and how Remastered's Bink 2 movies are played.

An open-source client that replaces ClientG. The player starts C&C Remastered and picks Red Alert with the mod
ticked, as today; ClientG loads the mod's DLL once, the DLL starts our client, and ClientG closes. From then on the
menus, the match, sound, input and networking are ours, and no launcher patch or write into ClientG's memory is
left. The same client also runs on its own: classic Red Alert with its own art, or Remastered's HD art from the
player's own install, for players who own Remastered.

## Why

Everything TF does past EA's DLL interface today goes through ClientG: code patches matched byte for byte against
ClientG 1.153, rewrites of its memory from the host's sim, and a pinned copy of the DLL inside it
(`launcher-vs-dll-ownership.md` lists every one). Each new feature fights a launcher that knows only Allied and
Soviet, accepts 13 kinds of event, caps the shapes drawn a frame, can't rotate a sprite and draws no lines for RA.
A client of our own does the launcher's jobs with none of those limits, and runs any DLL mod, not only TF.

## How a game starts

| Step | Today | With the client |
|---|---|---|
| 1 | Steam starts `ClientLauncherG.exe` (the game tiles) | the same |
| 2 | It starts `ClientG.exe`, which loads the ticked mod's DLL to call `CNC_Version` | the same |
| 3 | TF's `DllMain` pins the DLL and patches ClientG (`TF_Patch_Launcher_At_Load`) | `DllMain` starts the client from the mod folder, with the install's path, and ClientG closes |
| 4 | A match start spawns `InstanceServerG.exe`, which loads the DLL on the host and runs the sim | the client runs the engine in its own process |
| 5 | The server sends the game state to ClientG over an encrypted socket on port 16000; ClientG draws it | the client draws straight from the engine; no socket |
| 6 | LAN joiners get the host's state over the network | every machine simulates; only orders cross (lockstep) |

Run standalone, the client starts at step 4.

## Requirements

### Performance: a gate, not a goal
It must match today on every measure, and beat it where it can. Nothing replaces ClientG until it does. The
measures, taken on the Steam Deck first and the desktop second: frames per second and frame time in a busy match,
start-up to the main menu, match load, click-to-response delay, and the start of a 253x253 megamap.

Today's known costs that the client removes:
- **Start-up:** ClientG sleeps a fixed 4 s before any mod loads, spends about 4 s starting graphics, runs a 1.2 s GPU
  benchmark and opens every save for its preview, every launch. TF reaches its menu in about 28 s on the desktop
  and 40 s on the Deck.
- **The socket:** the whole game state is serialized, encrypted and decoded every frame between two processes.
- **Host-only simulation:** the host streams state to every joiner, and a Deck joiner's ClientG main thread sits
  near 95% at max speed. In lockstep only orders cross: a few bytes a player.
- **Memory scans of ClientG** at match start, and the cross-process patching behind them.

Its own budget: sprites batched into a few draws from the BC7 art pack (`sprite-memory.md`), and a 64-bit build,
which lifts the 32-bit ceiling the TS theatres and megamaps run into. Lockstep makes a recorded match replay
exactly, so a recorded megamap match replayed on the Deck is the benchmark, and CI runs it on every merge.

### Open source, and for other modders
- **GPL v3:** it runs Red Alert's GPL engine. Its own repo; TF is its first user, not a special case.
- **Any DLL mod runs unchanged:** stock RA and TD, TF, and other mods that speak EA's DLL interface.
- **The UI and identity come from data.** Screens, sidebar themes, per-faction crests, EVA, music and cursors are
  declared in a mod's files; a mod declares its Settings page and the client draws it.
- **A versioned mod interface** for what ClientG never allowed: optional exports a mod DLL may add (new event kinds,
  per-faction identity, new HUD elements). A mod without them still runs.
- **Asset loading is a library:** MEG, ZIP, TGA, DDS and the XML tilesets and team colours, read from the player's
  install, with loose files overriding packed ones as the launcher does. The Field Manual documents it.

### Security: nothing that compromises players
- **No credentials.** The client never sees a Steam login or token. CnCNet runs accounts and names; owning
  Remastered is shown by the install on the player's disk.
- **No exposed addresses online.** Online games go through CnCNet's relays. Direct connections are LAN only.
- **Stranger input is hostile.** Network packets, maps, INI files and chat get bounds-checked parsers; RA's 1996
  code has fixed buffers in exactly these places. Those parsers are fuzzed, and CI builds run with sanitizers.
- **Nothing phones home.** No telemetry; the client never downloads and runs code. Updates come through the
  Workshop or signed GitHub releases. Logs and crash files carry no Steam IDs, names or user paths.
- **Mods are native code,** as under ClientG. The client loads only the mods the player ticked, shows what is
  loaded, and checks every player in a match runs the same build. Dependencies are pinned; builds are reproducible.
- No process opens another or writes its memory, so nothing looks like malware to antivirus software.

## Architecture

- **Engine:** TF's Red Alert source, built into the client. The state it exposes each frame keeps the shape of EA's
  DLL interface (objects, sidebar, map, shroud, events), so the renderer is the same for every mod.
- **Renderer:** one core, two art sources: Remastered's HD art from the install, or classic RA's 8-bit art from its
  MIX files (`mix-file-format.md`). A full redraw every frame on the GPU.
- **Front end:** menus, lobby for skirmish and LAN, Settings, the CAMPAIGNS page and the encyclopedia, from data.
- **Audio:** the sound events by name, as the DLL sends them today (`td-audio-routing-recipe.md`), mixed by rules
  read from Remastered's sound-event XML.
- **Networking:** lockstep over RA's own network code (Vanilla Conquer's UDP layer in `common/`), with RA's CRC
  check to catch desyncs. **Online:** the game's Online button opens CnCNet's client inside the game, as Dawn of the
  Tiberium Age does; it hosts the lobby, chat, game list and names, and starts the match with a spawn file through
  its relays. CnCNet are interested and want to see what the client can do.
- **Two hosts:** started by the hand-off from ClientG (shipped as a Workshop mod), or on its own.
- **Tiberian Dawn:** Remastered's TD DLL speaks the same interface, so TD is supported from the start.

## Where the knowledge comes from

ClientG is a reference to compare against, never a source of code: EA released the DLL and the map editor, not
ClientG, and a GPL project can't carry a translation of it.
- **The battlefield's art:** the map editor's source, which `cnc-map-editor` is built on, already reads
  Remastered's archives, tilesets and team colours (`MobiusCore/Utility/TeamColor.cs`) and renders maps, tested
  byte for byte against the original editor.
- **The launcher's data:** its screens, sidebar layout, sounds, cursors and hotkeys live in CONFIG.MEG's BUI and XML
  files (`config-meg-lever-audit.md`, `bui-front-end-modding.md`), and the Field Manual covers the formats.
- **What a match looks like:** draw order, shadows, fog and shroud edges, sidebar behaviour, selection rules, camera,
  health bars and sound limits. Run the same scene or recorded match in ClientG and in the client, screenshot both
  and diff them until they match (`launcher-render-contracts.md` holds the rules found so far).
- **Disassembly** only to settle one question, such as the team-colour formula: read for behaviour, then write our
  own code.

## Risks to settle first

- **Determinism.** Lockstep needs every machine's game bit-identical. RA's lockstep queue and CRC check are in the
  source, but the remaster build returns before them (`Queue_AI`, `queue.cpp`), so nothing TF added has had to be
  deterministic. TF's code is audited for floats, `rand()` outside the seeded generator, clock reads, per-machine
  settings and worker threads, and the CRC check is on from the first LAN test.
- **Bink 2 movies.** Remastered's movies are Bink 2, a proprietary format with no open decoder. Classic RA's VQA
  movies are open. Options: load the player's own `bink2w32.dll` from their install, or convert the movies once
  from the player's files. The licence position of each is checked before either is built.
- **EA's licence for standalone play.** EA licenses its assets to mods; loading them from the player's own install
  is our reading of that licence, not EA's. It is reread for this use, and confirmed, before standalone play is
  promoted. The client's name uses no C&C trademark.
- **The Deck's Game Mode.** The client's window must come up under Gamescope after the hand-off, and Steam Input's
  layouts must keep working.
- **Other mods' launcher data.** Mods that change ClientG's loose XML and BUI files (art lists, sounds, tilesets)
  run unchanged only if the client reads the same data the same way.

## The first spikes

1. **The baseline.** Today's numbers on the Deck and the desktop for every performance measure above, recorded so
   each spike has something to beat.
2. **Spike A: one HD frame.** Our own program runs a TF skirmish in its process and draws one frame with HD art from
   the install, measured against the baseline. The renderer is the largest unknown, so it goes first.
3. **Spike B: the hand-off.** `DllMain` in ClientG starts our program and ClientG closes, on the Deck in Game Mode.
   It answers whether Steam still counts the game as running, whether the hand-off saves ClientG's start-up stretch
   (if the DLL loads before graphics start-up), and whether CnCNet's client opens inside it under Proton.

## Phases, and when ClientG retires

After the spikes: a playable skirmish against the AI, then the front end and Settings, then LAN and CnCNet, then
classic art. TF keeps shipping on ClientG throughout, and a Settings switch picks ClientG or the client. The patch
table in `launcher-vs-dll-ownership.md` is the parity list: when every row works natively and the benchmark beats
the baseline, the switch defaults to the client.

## Not doing

- **Decompiling or cloning ClientG:** it is Petroglyph's own engine, and a rebuild from its code would ship a
  derivative of code EA never opened.
- **OpenRA as a base:** it reimplements the game in its own engine; at most a reference for asset formats.
- **Taking over ClientG's drawing from inside its process:** it keeps every dependency the client exists to drop.
- **ClientG's Steam lobby or InstanceServerG's networking:** online is CnCNet's.
