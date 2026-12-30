/*
**	How vehicles make way for each other and for infantry in a one-wide lane (docs/chokepoint-reservation-design.md).
**	All of it runs in the lockstep sim, so none of it uses Random_Pick.
*/
#include "function.h"
#include "tf_settings.h"
#include "tf_log.h"

// The nearest free cell, up to 3 cells out, that takes this vehicle further from the oncoming blocker; 0 when
// boxed in. Runs in the lockstep sim, so no Random_Pick.
CELL DriveClass::Find_Give_Way_Cell(TechnoClass const* blocker) const
{
    if (blocker == NULL) {
        return (0);
    }

    const int GIVEWAY_MAX_RADIUS = 3;
    CELL here = Coord_Cell(Center_Coord());
    int here_dist = ::Distance(Cell_Coord(here), blocker->Center_Coord());

    CELL best = 0;
    int best_dist = here_dist; // candidate must beat this (strictly move away from the blocker)

    for (int radius = 1; radius <= GIVEWAY_MAX_RADIUS && best == 0; radius++) {
        for (FacingType face = FACING_N; face < FACING_COUNT; face++) {
            CELL c = here;
            bool ok = true;
            for (int step = 0; step < radius; step++) {
                CELL nc = Adjacent_Cell(c, face);
                if (!Map.In_Radar(nc)) {
                    ok = false;
                    break;
                }
                c = nc;
            }
            if (!ok) {
                continue;
            }

            if (Can_Enter_Cell(c, face) != MOVE_OK) {
                continue;
            }
            int d = ::Distance(Cell_Coord(c), blocker->Center_Coord());
            if (d > best_dist) {
                best_dist = d;
                best = c;
            }
        }
    }

    return (best);
}

// Whether this vehicle yields a 1-wide corridor on its route: 0 proceed (and claim it), 1 hold, 2 step aside.
// Runs in the lockstep sim, so no Random_Pick. See docs/chokepoint-reservation-design.md.
int DriveClass::Give_Way_Decision(TechnoClass** winner_out) const
{
    if (winner_out != NULL) {
        *winner_out = NULL;
    }
    if (!Target_Legal(NavCom)) {
        return (0);
    }

    CELL here = Coord_Cell(Center_Coord());

    // Scan toward NavCom but judge oncoming traffic by the queued order (my_intent). With one direction for both,
    // a unit stepping aside reads its own followers as oncoming and the lane wedges.
    CELL navcell = As_Cell(NavCom);
    if (here == navcell) {
        return (0);
    }
    TARGET my_intent = Target_Legal(NavQueue[0]) ? NavQueue[0] : NavCom;

    const int SCAN_MAX = 28;         // scan far enough to read a claim ACROSS a long single-file lane
    const int COMMIT_DIST = 18;      // a unit this many cells from the mouth starts claiming the corridor
    const int CHOKE_CLAIM_TTL = 75;  // frames a claim stays active after its last stamp
    FacingType myface = Dir_Facing(::Direction(Cell_Coord(here), Cell_Coord(navcell)));
    FacingType myintentface = (my_intent != NavCom && Target_Legal(my_intent))
                                  ? Dir_Facing(::Direction(Cell_Coord(here), Cell_Coord(As_Cell(my_intent))))
                                  : myface;

    CELL lh = Adjacent_Cell(here, (FacingType)((myface - 2) & 0x07));
    CELL rh = Adjacent_Cell(here, (FacingType)((myface + 2) & 0x07));
    bool here_narrow = (!Map.In_Radar(lh) || Can_Enter_Cell(lh) == MOVE_NO)
                       && (!Map.In_Radar(rh) || Can_Enter_Cell(rh) == MOVE_NO);

    CELL ahead_cell = Adjacent_Cell(here, myface);
    TechnoClass* front_unit = Map.In_Radar(ahead_cell) ? Map[ahead_cell].Cell_Techno() : NULL;
    bool head_on_ahead = false;
    if (front_unit != NULL && front_unit != this && front_unit->What_Am_I() == RTTI_UNIT
        && House->Is_Ally(front_unit)) {
        FootClass const* ff = (FootClass const*)front_unit;
        TARGET fi = Target_Legal(ff->NavQueue[0]) ? ff->NavQueue[0] : ff->NavCom;
        if (Target_Legal(fi)) {
            FacingType frontface = Dir_Facing(::Direction(ff->Center_Coord(), As_Coord(fi)));
            int fdiff = (myintentface - frontface) & 0x07;
            head_on_ahead = (fdiff >= 3 && fdiff <= 5);
        }
    }

    CELL c = here;
    int corridor_start = -1; // scan index where the narrow run begins (~ our distance to the near mouth)
    int corridor_end = -1;   // scan index of the first open cell after the narrow run (the far mouth)
    TechnoClass* yield_to = NULL;
    bool yield = false;
    bool opposing_claim = false;      // an active reservation is held against us by an oncoming column
    bool own_claim = false;           // our own column already owns this corridor -- claim is authoritative

    CELL corridor_cells[SCAN_MAX];        // the narrow cells on our route, to stamp our claim onto
    FacingType corridor_faces[SCAN_MAX];  // the LOCAL step direction through each (handles a bent pinch)
    int corridor_count = 0;

    const int FAR_APPROACH = 6; // how far past the corridor to keep watching for a rival heading in

    for (int i = 0; i < SCAN_MAX; i++) {
        FacingType f = (i < (int)ARRAY_SIZE(Path) && Path[i] != FACING_NONE)
                           ? Path[i]
                           : Dir_Facing(::Direction(Cell_Coord(c), Cell_Coord(navcell)));
        CELL nc = Adjacent_Cell(c, f);
        if (!Map.In_Radar(nc)) {
            break;
        }

        CELL lc = Adjacent_Cell(nc, (FacingType)((f - 2) & 0x07));
        CELL rc = Adjacent_Cell(nc, (FacingType)((f + 2) & 0x07));
        bool narrow = (!Map.In_Radar(lc) || Can_Enter_Cell(lc) == MOVE_NO)
                      && (!Map.In_Radar(rc) || Can_Enter_Cell(rc) == MOVE_NO);
        if (narrow && corridor_start < 0) {
            corridor_start = i;
        }
        if (!narrow && corridor_start >= 0 && corridor_end < 0) {
            corridor_end = i; // first open cell after the narrow run = far mouth
        }

        if (narrow && corridor_count < SCAN_MAX) {
            corridor_cells[corridor_count] = nc;
            corridor_faces[corridor_count] = f; // local step direction through this pinch cell
            corridor_count++;
        }
        {
            CellClass const& ccell = Map[nc];
            int age = Frame - (int)ccell.ChokeClaimFrame;
            if (ccell.ChokeClaimFrame != 0 && age >= 0 && age <= CHOKE_CLAIM_TTL) {
                int cdiff = (f - (FacingType)ccell.ChokeClaimDir) & 0x07;
                if (cdiff >= 3 && cdiff <= 5) {
                    if (here_narrow) {
                        // Both leads head-on in the pinch: one must give or neither moves, so the lower id backs out.
                        if (head_on_ahead && As_Target() < front_unit->As_Target()) {
                            opposing_claim = true; // we lose the tiebreak -> back out so the higher id passes
                            yield_to = front_unit;
                            break;
                        }
                        own_claim = true;
                    } else {
                        opposing_claim = true;
                        TechnoClass* owner = Map[nc].Cell_Techno();
                        if (owner != NULL && owner != this && owner->What_Am_I() == RTTI_UNIT
                            && House->Is_Ally(owner)) {
                            yield_to = owner; // best-effort blocker for the retreat back-off target
                        }
                        break;
                    }
                }
                if (cdiff <= 1 || cdiff == 7) {
                    // Our own column's claim overrides the id tiebreak below: with interleaved ids the two pick
                    // opposite winners and both columns hold forever.
                    own_claim = true;
                }
            }
        }

        TechnoClass* t = own_claim ? NULL : Map[nc].Cell_Techno();
        if (t != NULL && t != this && t->What_Am_I() == RTTI_UNIT && House->Is_Ally(t)) {
            FootClass const* ft = (FootClass const*)t;
            TARGET t_intent = Target_Legal(ft->NavQueue[0]) ? ft->NavQueue[0] : ft->NavCom;
            if (Target_Legal(t_intent)) {
                FacingType tf = Dir_Facing(::Direction(ft->Center_Coord(), As_Coord(t_intent)));
                int diff = (myintentface - tf) & 0x07;
                bool opposing = (diff >= 3 && diff <= 5);
                if (opposing && narrow) {
                    yield = true;
                    yield_to = t;
                    break;
                }
                if (opposing && corridor_end >= 0) {
                    if (As_Target() < t->As_Target()) {
                        yield = true;
                        yield_to = t;
                    }
                    break; // the nearest far-side rival settles it
                }
            }
        }

        if ((corridor_end >= 0 && (i - corridor_end) >= FAR_APPROACH) || nc == navcell) {
            break; // looked far enough past the corridor, or arrived
        }
        c = nc;
    }

    if (opposing_claim || (yield && !own_claim)) {
        if (head_on_ahead && front_unit != NULL) {
            yield_to = front_unit;
        }
        if (winner_out != NULL) {
            *winner_out = yield_to;
        }
#if TF_DEV_BUILD
        if (House && House->IsHuman) {
            TF_Log("tf_astar.log",
                   "%s: %s pos=(%d,%d) intentface=%d here_narrow=%d myid=%d",
                   opposing_claim ? "HOLD-claim" : "HOLD-unit",
                   TF_Log_Name(this),
                   (int)Cell_X(here),
                   (int)Cell_Y(here),
                   (int)myintentface,
                   (int)here_narrow,
                   (int)As_Target());
        }
#endif
        return ((here_narrow || head_on_ahead) ? 2 : 1);
    }

    if (head_on_ahead && !own_claim && front_unit != NULL && As_Target() < front_unit->As_Target()) {
        if (winner_out != NULL) {
            *winner_out = front_unit;
        }
#if TF_DEV_BUILD
        if (House && House->IsHuman) {
            TF_Log("tf_astar.log",
                   "SIDESTEP-headon: %s pos=(%d,%d) intentface=%d myid=%d vsid=%d",
                   TF_Log_Name(this),
                   (int)Cell_X(here),
                   (int)Cell_Y(here),
                   (int)myintentface,
                   (int)As_Target(),
                   (int)front_unit->As_Target());
        }
#endif
        return (2); // step aside so the higher-id unit can pass, then resume our route
    }

    // Stamp only on entering a new cell: a stalled unit re-stamping every tick keeps its claim alive forever and
    // locks the column behind it.
    if (corridor_count > 0
        && here != LastClaimCell
        && (here_narrow || own_claim || (corridor_start >= 0 && corridor_start <= COMMIT_DIST))) {
        LastClaimCell = here;
        for (int k = 0; k < corridor_count; k++) {
            Map[corridor_cells[k]].ChokeClaimFrame = (unsigned int)Frame;
            Map[corridor_cells[k]].ChokeClaimDir = (unsigned char)corridor_faces[k];
        }
        CELL near_mouth = Adjacent_Cell(corridor_cells[0], (FacingType)((corridor_faces[0] + 4) & 0x07));
        if (Map.In_Radar(near_mouth)) {
            Map[near_mouth].ChokeClaimFrame = (unsigned int)Frame;
            Map[near_mouth].ChokeClaimDir = (unsigned char)corridor_faces[0];
        }
        CELL exit_mouth = Adjacent_Cell(corridor_cells[corridor_count - 1], corridor_faces[corridor_count - 1]);
        if (Map.In_Radar(exit_mouth)) {
            Map[exit_mouth].ChokeClaimFrame = (unsigned int)Frame;
            Map[exit_mouth].ChokeClaimDir = (unsigned char)corridor_faces[corridor_count - 1];
        }
#if TF_DEV_BUILD
        if (House && House->IsHuman) {
            TF_Log("tf_astar.log",
                   "CLAIM: %s cells=%d dir0=%d dirN=%d frame=%d start=%d own=%d myid=%d",
                   TF_Log_Name(this),
                   corridor_count,
                   (int)corridor_faces[0],
                   (int)corridor_faces[corridor_count - 1],
                   (int)Frame,
                   corridor_start,
                   (int)own_claim,
                   (int)As_Target());
        }
#endif
    }
    return (0);
}

// Moves friendly infantry out of the 1-wide pinch ahead of this vehicle (1), or, from the mouth, reports a friendly
// column on foot crossing it so the vehicle waits (2). 0 when there is nothing to do.
int DriveClass::Infantry_Give_Way(void)
{
    if (!Target_Legal(NavCom)) {
        return (0);
    }

    CELL here = Coord_Cell(Center_Coord());

    FacingType navface = (Path[0] != FACING_NONE) ? Path[0] : Dir_Facing(Direction(NavCom));
    CELL ahead = Adjacent_Cell(here, navface);
    if (!Map.In_Radar(ahead)) {
        return (0);
    }

    CELL lc = Adjacent_Cell(ahead, (FacingType)((navface - 2) & 0x07));
    CELL rc = Adjacent_Cell(ahead, (FacingType)((navface + 2) & 0x07));
    bool narrow = (!Map.In_Radar(lc) || Can_Enter_Cell(lc) == MOVE_NO)
                  && (!Map.In_Radar(rc) || Can_Enter_Cell(rc) == MOVE_NO);
    if (!narrow) {
        return (0);
    }

    const int CORRIDOR_SCAN_MAX = 8;

    CELL lh = Adjacent_Cell(here, (FacingType)((navface - 2) & 0x07));
    CELL rh = Adjacent_Cell(here, (FacingType)((navface + 2) & 0x07));
    bool here_narrow = (!Map.In_Radar(lh) || Can_Enter_Cell(lh) == MOVE_NO)
                       && (!Map.In_Radar(rh) || Can_Enter_Cell(rh) == MOVE_NO);
    if (!here_narrow) {
        CELL s = here;
        for (int i = 0; i < CORRIDOR_SCAN_MAX; i++) {
            CELL nc = Adjacent_Cell(s, navface);
            if (!Map.In_Radar(nc)) {
                break;
            }
            for (ObjectClass* o = Map[nc].Cell_Occupier(); o != NULL; o = o->Next) {
                if (o->Is_Techno() && o->What_Am_I() == RTTI_INFANTRY && House->Is_Ally(o)
                    && ((FootClass*)o)->IsDriving) {
                    return (2); // a friendly column is traversing the pinch -- hold at the mouth, don't butt in
                }
            }
            CELL l2 = Adjacent_Cell(nc, (FacingType)((navface - 2) & 0x07));
            CELL r2 = Adjacent_Cell(nc, (FacingType)((navface + 2) & 0x07));
            bool ncn = (!Map.In_Radar(l2) || Can_Enter_Cell(l2) == MOVE_NO)
                       && (!Map.In_Radar(r2) || Can_Enter_Cell(r2) == MOVE_NO);
            if (!ncn) {
                break; // past the far mouth
            }
            s = nc;
        }
    }

    bool shoved = Drain_Infantry_Along(here, navface, CORRIDOR_SCAN_MAX, true);

#if TF_DEV_BUILD
    if (shoved && House && House->IsHuman) {
        TF_Log("tf_astar.log",
               "INFGIVEWAY: %s pos=(%d,%d) shoved-man-at=(%d,%d) myid=%d",
               TF_Log_Name(this),
               (int)Cell_X(here),
               (int)Cell_Y(here),
               (int)Cell_X(ahead),
               (int)Cell_Y(ahead),
               (int)As_Target());
    }
#endif

    return (shoved ? 1 : 0);
}

// Orders each untethered friendly infantryman in the next maxcells cells along navface one cell further from
// this vehicle, unless he is already walking away. corridor_only stops at the pinch's first open cell.
bool DriveClass::Drain_Infantry_Along(CELL start, FacingType navface, int maxcells, bool corridor_only)
{
    bool shoved = false;
    CELL scan = start;
    for (int i = 0; i < maxcells; i++) {
        CELL nc = Adjacent_Cell(scan, navface);
        if (!Map.In_Radar(nc)) {
            break;
        }

        ObjectClass* occ = Map[nc].Cell_Occupier();
        while (occ != NULL) {
            ObjectClass* nextocc = occ->Next; // an Assign_Destination may relink the cell chain
            if (occ->Is_Techno() && occ->What_Am_I() == RTTI_INFANTRY && House->Is_Ally(occ)) {
                FootClass* man = (FootClass*)occ;
                if (!man->IsTethered) {
                    CELL mcell = Coord_Cell(man->Center_Coord());
                    FacingType awayface = Dir_Facing(::Direction(Center_Coord(), man->Center_Coord()));

                    bool already_clearing = false;
                    if (man->IsDriving && Target_Legal(man->NavCom)) {
                        FacingType movedir = Dir_Facing(::Direction(man->Center_Coord(), As_Coord(man->NavCom)));
                        int d = (movedir - awayface) & 0x07;
                        already_clearing = (d <= 1 || d == 7);
                    }

                    if (!already_clearing) {
                        static const int fwd_arc[3] = {0, 1, -1}; // straight, then the two forward diagonals
                        for (int k = 0; k < 3; k++) {
                            FacingType ff = (FacingType)((awayface + fwd_arc[k]) & 0x07);
                            CELL fwd = Adjacent_Cell(mcell, ff);
                            if (Map.In_Radar(fwd) && man->Can_Enter_Cell(fwd) == MOVE_OK) {
                                TARGET fwdtgt = ::As_Target(fwd);
                                if (man->NavCom != fwdtgt) {
                                    man->Assign_Mission(MISSION_MOVE);
                                    man->Assign_Destination(fwdtgt);
                                }
                                shoved = true;
                                break;
                            }
                        }
                    }
                }
            }
            occ = nextocc;
        }

        if (corridor_only) {
            CELL lc2 = Adjacent_Cell(nc, (FacingType)((navface - 2) & 0x07));
            CELL rc2 = Adjacent_Cell(nc, (FacingType)((navface + 2) & 0x07));
            bool nc_narrow = (!Map.In_Radar(lc2) || Can_Enter_Cell(lc2) == MOVE_NO)
                             && (!Map.In_Radar(rc2) || Can_Enter_Cell(rc2) == MOVE_NO);
            if (!nc_narrow) {
                break;
            }
        }
        scan = nc;
    }

    return (shoved);
}

#if TF_DEV_BUILD
// Logs a unit that finds no path: the branch it will take, its distance to go, and what blocks the cell ahead and the
// one towards its goal. Read before any Assign_Destination.
void DriveClass::TF_Log_No_Path(void)
{
    static const char* const move_names[MOVE_COUNT] = {"OK", "CLOAK", "MOVING_BLOCK", "DESTROYABLE", "TEMP", "NO"};
    CELL here = Coord_Cell(Center_Coord());
    CELL navcell = As_Cell(NavCom);
    int distance = (int)Distance(NavCom);
    FacingType navface = Dir_Facing(Direction(NavCom));
    CELL towardnav = Adjacent_Cell(here, navface);
    MoveType navmove = Map.In_Radar(towardnav) ? Can_Enter_Cell(towardnav, navface) : MOVE_NO;
    FacingType aheadface = Dir_Facing(PrimaryFacing);
    CELL ahead = Adjacent_Cell(here, aheadface);
    MoveType aheadmove = Map.In_Radar(ahead) ? Can_Enter_Cell(ahead, aheadface) : MOVE_NO;
    bool close = !Is_On_Priority_Mission() && distance < Rule.CloseEnoughDistance
                 && (Mission == MISSION_MOVE || Mission == MISSION_GUARD_AREA);
    TF_Log("tf_astar.log",
           "CHOKE: unit=%s pos=(%d,%d) nav=(%d,%d) dist=%d(cell %d) closeenough=%d "
           "towardNav=%s aheadFacing=%s try=%d mission=%d status=%d -> %s",
           TF_Log_Name(this),
           (int)Cell_X(here),
           (int)Cell_Y(here),
           (int)Cell_X(navcell),
           (int)Cell_Y(navcell),
           distance,
           Lepton_To_Cell((LEPTON)distance),
           (int)Rule.CloseEnoughDistance,
           move_names[navmove],
           move_names[aheadmove],
           TryTryAgain,
           (int)Mission,
           (int)Status,
           close ? "ABANDON-close" : (TryTryAgain > 0 ? "RETRY" : "ABANDON-giveup"));
}
#endif

// Counts one blocked cycle. After STUCK_SCATTER_TRIES in a row it scatters friendly infantry from the cell toward
// NavCom, or else steps this vehicle to a free neighbour picked by its id; true when it acted. No Random_Pick.
bool DriveClass::Try_Deadlock_Scatter(void)
{
    const int STUCK_SCATTER_TRIES = 8;

    if (StuckFrames < 0xFFFF) {
        StuckFrames++;
    }
    if (StuckFrames < STUCK_SCATTER_TRIES || !Target_Legal(NavCom)) {
        return (false);
    }

    CELL hc = Coord_Cell(Center_Coord());

    FacingType navface = Dir_Facing(Direction(NavCom));
    CELL navcell = Adjacent_Cell(hc, navface);
    bool shoved = false;
    if (Map.In_Radar(navcell)) {
        ObjectClass* occ = Map[navcell].Cell_Occupier();
        while (occ != NULL) {
            ObjectClass* nextocc = occ->Next; // Scatter may relink the chain
            if (occ->Is_Techno() && occ->What_Am_I() == RTTI_INFANTRY && House->Is_Ally(occ)) {
                occ->Scatter(Center_Coord(), true, true);
                shoved = true;
            }
            occ = nextocc;
        }
    }
    if (shoved) {
        StuckFrames = 0; // gave the infantry a beat to clear; re-path next cycle
        Stop_Driver();
        TrackNumber = -1;
        return (true);
    }

    CELL escape = 0;
    int seed = As_Target() & 0x07;
    for (int n = 0; n < FACING_COUNT; n++) {
        FacingType nf = (FacingType)((seed + n) & 0x07);
        CELL ncell = Adjacent_Cell(hc, nf);
        if (Map.In_Radar(ncell) && Can_Enter_Cell(ncell, nf) == MOVE_OK) {
            escape = ncell;
            break;
        }
    }
    if (escape != 0) {
        TARGET original = NavCom;
#if TF_DEV_BUILD
        if (House && House->IsHuman) {
            TF_Log("tf_astar.log",
                   "SCATTER-deadlock: %s pos=(%d,%d) -> escape=(%d,%d) stuck=%d myid=%d",
                   TF_Log_Name(this),
                   (int)Cell_X(hc),
                   (int)Cell_Y(hc),
                   (int)Cell_X(escape),
                   (int)Cell_Y(escape),
                   (int)StuckFrames,
                   (int)As_Target());
        }
#endif
        Assign_Destination(::As_Target(escape));
        Queue_Navigation_List(original);
        StuckFrames = 0;
        Stop_Driver();
        TrackNumber = -1;
        return (true);
    }

    return (false);
}
