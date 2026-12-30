# Chokepoint give-way and corridor claims

**Status:** Reference; shipped in 2.3.0, a switch since 5.7.0 (`player-settings.md`, Give way).
**Open:** a vehicle head-on in a one-cell gap with no escape cell, scatter churn on a unit that
re-paths straight back (`known-issues.md`).

Vehicles crossing a 1-wide pinch in opposite directions no longer deadlock. Three layers, all in
`DriveClass` and deterministic:
- **Give-way** (`Give_Way_Decision`, `Find_Give_Way_Cell`): a vehicle that would meet an opposing
  ally in a corridor holds on open ground, or backs out to a free cell if caught inside.
- **Corridor claims** on `CellClass` (`ChokeClaimFrame`, `ChokeClaimDir`): the first column to
  commit (from `COMMIT_DIST` = 18 cells out) claims the corridor's cells with its direction; the
  opposing column reads the claim and holds. A claim stays active for `CHOKE_CLAIM_TTL` = 75 frames
  after its last assertion, and a unit re-stamps it only when it crosses into a new cell
  (`LastClaimCell`), so a stalled unit's claim ages out. Re-stamping every tick kept one stuck
  unit's claim alive forever and spread into whole-map gridlock.
- **Deadlock-breaker scatter** (`Try_Deadlock_Scatter`, `StuckFrames`): after
  `STUCK_SCATTER_TRIES` = 8 blocked cycles, from either the no-path branch or the head-on branch,
  the unit shoves a friendly idle infantryman off its path (give-way is vehicles only, so infantry
  never yield on their own) or scatters itself to an id-seeded free neighbour, then resumes. The
  head-on case counts only when the blocking cell holds an allied unit, never bare terrain, or
  units would jiggle against cliffs.

## The problem

Two vehicle columns cross a **1-tile-wide × 3-tile-high terrain pinch** (snow map: gap between the
frozen lake/rocks and the map edge, around cell `x126`, `y50-53`) in **opposite directions** at the
same time. Vehicles are one-per-cell and the engine's head-on rule makes them undeadlockable by
threshold escalation, so they jam nose-to-nose. (Infantry are exempt — `InfantryClass::Can_Enter_Cell`
has no head-on rule and they stack 5 sub-cell, so they slip past; this is **vehicles only**.)

### The engine mechanism
The head-on `MOVE_NO` rule and the `MoveType` ratings: see the field manual's [Pathfinding](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/ai/pathfinding.md#vehicles-jam-head-on), Vehicles jam head-on.
In TF the rule sits in `UnitClass::Can_Enter_Cell` (`unit.cpp`; the `HEADON` diagnostic logged thousands of hits). A moving ally
rates `MOVE_MOVING_BLOCK` (2), which TF's A\* routes through; a stationary one `MOVE_TEMP` (4); the head-on case
`MOVE_NO` (5). On a 1-wide pinch the head-on `MOVE_NO` makes A\* fail and the legacy crash-and-turn oscillate for
good. `HEADON:` lines in `tf_astar.log` record it.

---

## The give-way layer (`redalert/tf_give_way.cpp`)

All in `DriveClass`. Vehicles only. Deterministic (`As_Target()` ids, no `Random_Pick`).

- **`Give_Way_Decision(winner)`** → `TF_WAY_GO` / `TF_WAY_HOLD` / `TF_WAY_ASIDE` (retreat). The core
  predictive scan:
  - Walks the unit's **actual `Path[]`** through the terrain (NOT a straight line to NavCom — a route
    to an off-axis/inland goal bends down the pinch first, and a straight-line scan walks diagonally
    off the corridor and misses it).
  - Finds the 1-wide corridor on the route (`narrow` = both perpendicular cells impassable terrain),
    tracks `corridor_start` (our distance to the near mouth) and `corridor_end` (far mouth).
  - **Occupancy rule:** an opposing allied vehicle **inside** the corridor → we yield (it owns it).
  - **Far-approach rule:** an opposing vehicle on the far approach (past `corridor_end`, up to
    `FAR_APPROACH=6` cells) with nobody inside yet → **lower id stands down** so the other claims it.
    (A *distance* tiebreak flapped every tick as columns jostled; the id is a stable owner. A
    column usually shares a contiguous id range and yields together, but with interleaved ids the id
    rule and the claim can pick opposite winners.)
  - **Opposing-direction test uses each unit's QUEUED destination (`NavQueue[0]`), not its momentary
    heading** — otherwise a unit mid-retreat reads its own same-direction followers as oncoming
    traffic (the "APC giving way to the tank behind it" wedge). The **scan direction** uses current
    NavCom (so a retreat actually executes); the **opposing test** uses intent. Conflating these two
    gives a retreat storm (903 events in one match) — they MUST stay separate.
  - **Form:** HOLD on open ground (`!here_narrow`) = "stop before the bridge"; RETREAT if caught
    inside the pinch (`here_narrow`) = back out via `Find_Give_Way_Cell`, then it flips to HOLD on
    open ground. A unit nose-to-nose with the winner (`head_on_ahead`) retreats even on open ground:
    it sits on the cell the winner must move into, so holding would keep blocking it.
  - **Claims:** a claim stamps every pinch cell and the two mouth cells, so an opposing column stops a
    cell back instead of parking on the mouth (which is why the read loop checks every scanned
    cell). Each cell's claim direction is the local step through the pinch, not the direction to the
    goal, so off-axis columns see each other and a bent pinch is followed. A unit already inside the
    pinch pushes through an opposing claim.
  - **Open-ground backstop:** two allies nose-to-nose outside any corridor make the lower id step
    aside (returns 2); corridor owners are exempt.
- **`Infantry_Give_Way`** runs first, because idle men are invisible to the claims. At the mouth the
  vehicle waits while friendly infantry are walking through the pinch (scattering a moving column
  caused a scramble and then a lock), and pushes idle men in the pinch on. **`Drain_Infantry_Along`**
  moves them in the forward arc only (straight away, then the two forward diagonals), skips men
  already walking within an eighth of straight away, never reissues the same destination, and drains
  a packed column front first.
- **`Find_Give_Way_Cell(blocker)`** — nearest **MOVE_OK** cell that increases distance from the
  blocker (radius ≤ 3). Requiring MOVE_OK is what stops the reverted-attempt failure of reversing into
  your own follower; boxed-in → returns 0 → hold.
- **`Start_Of_Move` top:** acts on the decision (hold → Stop_Driver+return; retreat → Assign yield
  cell + `Queue_Navigation_List(original)` to auto-resume). Past `HOLD_TIMEOUT` (60 straight holds)
  a unit stops yielding; `HoldFrames` resets on any non-hold and on a cell advance. The patient queue
  scans all 8 neighbours, because the cell toward an off-axis goal can be terrain while the busy
  pinch is off to the side.
  - ⚠️ **Recursion hazard:** a RETREAT whose nested `Start_Of_Move` again decides RETREAT recurses
    unboundedly (the field manual's
    [Giving up on a hopeless path](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/ai/pathfinding.md#giving-up-on-a-hopeless-path),
    Guard recursion in give-way); it overflowed the stack (`EXCEPTION_STACK_OVERFLOW`) in a fully jammed pinch on Docklands. Guarded by
    `giveway_retreat_depth`: the retreat-triggered nested pass skips give-way evaluation and paths straight to the
    yield cell. Give-way is stateless-per-tick, so the skipped evaluation costs nothing.
- **No-path sidestep (safety net)** lower in the no-path branch, opposing-guarded.
- **Diagnostics (`TF_DEV_BUILD`, → `tf_astar.log`):** `HEADON:` (every head-on MOVE_NO),
  `CHOKE:` (every no-path branch: branch taken + `towardNav`/`aheadFacing` MoveType + try count),
  `GIVEWAY-retreat:`, `CLAIM:`, `HOLD-claim:`, `HOLD-unit:`, `SCATTER-deadlock`.

### Why give-way alone is not enough
Every remaining failure is **near-simultaneous entry → boxed-column reversal**: both leads enter the
pinch before either is established as owner; the losing column must fully reverse, but the front unit
can't back up until its own followers do, cascading from the rear. Stateless units have **no shared
truth about who owns the corridor** at the instant they both commit — so it races. Tuning thresholds
is whack-a-mole. Dead ends: one side yielding on collision is worse than both backing out (it wedges a
boxed loser while the winner shoves), and a distance tiebreak flaps every tick (the id tiebreak is stable).

---

## Why a claim and not a space-time grid

A full WHCA\* space-time grid was rejected for invasiveness and cost (a cell×tick structure, `Find_Path`
rewritten to consult it and emit waits, the legacy fallback, harvesters and production exits all
untangled). OpenRA itself is said to be occupancy plus local avoidance plus repath (not checked against its source). The claim makes corridor
ownership explicit and atomic at the moment of commitment, the one thing per-tick inference lacked, and
the give-way HOLD machinery reads it.

### MP sync is not a blocker
Only the host simulates, so a reservation in the sim reaches every player with no sync step: see the field
manual's [LAN games](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/engine/lan-games.md#one-simulation-on-the-host). The original game ran every client's sim in lockstep, and desynced only from a short,
auditable foot-gun list; the code keeps to it, so it stays deterministic:

1. **No RNG** in the reservation/decision path (`Random_Pick` with unsynced seed). (Already avoided.)
2. **Prefer int over float.** Our A\* uses `float` costs — fine on the identical 32-bit Windows DLL all
   clients run, but the reservation logic should be int to be safe. Original engine used fixed-point
   partly for this.
3. **No dependence on `unordered_map`/hash iteration order** for any synced result. (TF's A\* uses no hash map:
   its visited set is a per-cell table.)
4. **Initialise all memory; no pointer-address-order comparisons.**

Claims are transient: whatever a save holds ages out within the TTL.

---

## The busy-pinch hold (`findpath.cpp`)

When A\* fails and a corridor claim younger than 75 frames lies within 14 cells on the line to the
destination, `Find_Path` returns an empty path, so the unit waits in the patient queue
(`Start_Of_Move`'s `traffic_blocked` scan) instead of taking the legacy edge-follower's detour round
the cliff or lake. It is shared by infantry, harvesters and vehicles, and a clear route never trips
it, because the claim ages out and A\* succeeds on the next pass.

The A\* budget, `ASTAR_MAX_EXPANSIONS` (`findpath.cpp`): see the field manual's [Pathfinding](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/ai/pathfinding.md#a-first-the-edge-follower-as-fallback), A\* first, the edge-follower as fallback.
