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

/*
**	What a vehicle sees of the one-wide lanes on its route: the lane's cells with the direction it takes through each,
**	and who holds it.
*/
struct TFLaneStruct
{
    enum
    {
        SCAN = 28 // far enough to read a claim across a long lane
    };
    CELL Cells[SCAN];
    FacingType Faces[SCAN];
    int Count;
    int Near;             // steps to the lane's near mouth, -1 when the route has no lane
    bool IsInside;        // the vehicle itself stands in a narrow cell
    bool IsOurs;          // our own column holds it: its claim overrides the id tiebreak
    bool IsTheirs;        // an oncoming column holds it
    bool IsRival;         // an oncoming vehicle has the better right to it
    TechnoClass* YieldTo; // who to back away from
};

/*
**	Did a column claim the lane at this cell within the last `frames`?
*/
bool CellClass::Is_Lane_Claimed(int frames) const
{
    int age = Frame - (int)ChokeClaimFrame;
    return ChokeClaimFrame != 0 && age >= 0 && age <= frames;
}

/*
**	Claims the lane at this cell for a column travelling along `face`.
*/
void CellClass::Claim_Lane(FacingType face)
{
    ChokeClaimFrame = (unsigned int)Frame;
    ChokeClaimDir = (unsigned char)face;
}

/*
**	Is the cell a one-wide lane for this vehicle travelling along `face`: no way past on either side?
*/
bool DriveClass::Is_Narrow_At(CELL cell, FacingType face) const
{
    CELL left = Adjacent_Cell(cell, (FacingType)((face - 2) & 0x07));
    CELL right = Adjacent_Cell(cell, (FacingType)((face + 2) & 0x07));
    return (!Map.In_Radar(left) || Can_Enter_Cell(left) == MOVE_NO)
           && (!Map.In_Radar(right) || Can_Enter_Cell(right) == MOVE_NO);
}

/*
**	Where a vehicle was ordered to go. One stepping aside has its order queued behind the sidestep.
*/
static TARGET Order_Of(FootClass const* foot)
{
    return Target_Legal(foot->NavQueue[0]) ? foot->NavQueue[0] : foot->NavCom;
}

/*
**	Do two directions of travel meet head-on, give or take one eighth?
*/
static bool Is_Opposed(int face, int other)
{
    int turn = (face - other) & 0x07;
    return turn >= 3 && turn <= 5;
}

/*
**	Is `techno` an ally's vehicle ordered to go against `heading`?
*/
bool DriveClass::Is_Oncoming(TechnoClass const* techno, FacingType heading) const
{
    if (techno == NULL || techno == this || techno->What_Am_I() != RTTI_UNIT || !House->Is_Ally(techno)) {
        return false;
    }
    TARGET order = Order_Of((FootClass const*)techno);
    return Target_Legal(order) && Is_Opposed(heading, Dir_Facing(::Direction(techno->Center_Coord(), As_Coord(order))));
}

/*
**	Reads the route ahead up to a few cells past its first lane. `heading` is where the order leads, `head_on` the
**	oncoming vehicle right in front, or NULL.
*/
void DriveClass::Scan_Lane(TFLaneStruct& lane, FacingType heading, TechnoClass* head_on) const
{
    int const CLAIM_FRAMES = 75; // a claim lapses this long after its last stamp
    int const FAR_APPROACH = 6;  // cells past the lane still watched for a rival heading in

    lane.Count = 0;
    lane.Near = -1;
    lane.IsOurs = lane.IsTheirs = lane.IsRival = false;
    lane.YieldTo = NULL;

    CELL here = Coord_Cell(Center_Coord());
    CELL goal = As_Cell(NavCom);
    lane.IsInside = Is_Narrow_At(here, Dir_Facing(::Direction(Cell_Coord(here), Cell_Coord(goal))));
    CELL cell = here;
    int far_mouth = -1;
    for (int i = 0; i < TFLaneStruct::SCAN; i++) {
        FacingType face = (i < (int)ARRAY_SIZE(Path) && Path[i] != FACING_NONE)
                              ? Path[i]
                              : Dir_Facing(::Direction(Cell_Coord(cell), Cell_Coord(goal)));
        cell = Adjacent_Cell(cell, face);
        if (!Map.In_Radar(cell)) {
            return;
        }

        bool narrow = Is_Narrow_At(cell, face);
        if (narrow) {
            if (lane.Near < 0) {
                lane.Near = i;
            }
            lane.Cells[lane.Count] = cell;
            lane.Faces[lane.Count] = face;
            lane.Count++;
        } else if (lane.Near >= 0 && far_mouth < 0) {
            far_mouth = i;
        }

        CellClass const& at = Map[cell];
        if (at.Is_Lane_Claimed(CLAIM_FRAMES)) {
            int turn = (face - (FacingType)at.ChokeClaimDir) & 0x07;
            if (Is_Opposed(face, at.ChokeClaimDir)) {
                if (!lane.IsInside) {
                    lane.IsTheirs = true;
                    TechnoClass* owner = at.Cell_Techno();
                    if (owner != NULL && owner != this && owner->What_Am_I() == RTTI_UNIT && House->Is_Ally(owner)) {
                        lane.YieldTo = owner;
                    }
                    return;
                }
                // Two leads head-on in the lane: one must give or neither moves, so the lower id backs out.
                if (head_on != NULL && As_Target() < head_on->As_Target()) {
                    lane.IsTheirs = true;
                    lane.YieldTo = head_on;
                    return;
                }
                lane.IsOurs = true;
            } else if (turn <= 1 || turn == 7) {
                lane.IsOurs = true;
            }
        }

        // The nearest rival settles it: inside the lane it has the right of way, beyond it the higher id does.
        TechnoClass* rival = lane.IsOurs ? NULL : at.Cell_Techno();
        if ((narrow || far_mouth >= 0) && Is_Oncoming(rival, heading)) {
            if (narrow || As_Target() < rival->As_Target()) {
                lane.IsRival = true;
                lane.YieldTo = rival;
            }
            return;
        }

        if ((far_mouth >= 0 && i - far_mouth >= FAR_APPROACH) || cell == goal) {
            return;
        }
    }
}

/*
**	Stamps this vehicle's direction on every cell of the lane and on both mouths. Only on entering a new cell: a stalled
**	vehicle stamping every tick would keep its claim alive for good and lock the column behind it.
*/
void DriveClass::Claim_Lane(TFLaneStruct const& lane) const
{
    CELL here = Coord_Cell(Center_Coord());
    if (lane.Count == 0 || here == LastClaimCell) {
        return;
    }
    LastClaimCell = here;
    int last = lane.Count - 1;
    for (int i = 0; i < lane.Count; i++) {
        Map[lane.Cells[i]].Claim_Lane(lane.Faces[i]);
    }
    CELL near_mouth = Adjacent_Cell(lane.Cells[0], (FacingType)((lane.Faces[0] + 4) & 0x07));
    if (Map.In_Radar(near_mouth)) {
        Map[near_mouth].Claim_Lane(lane.Faces[0]);
    }
    CELL far_mouth = Adjacent_Cell(lane.Cells[last], lane.Faces[last]);
    if (Map.In_Radar(far_mouth)) {
        Map[far_mouth].Claim_Lane(lane.Faces[last]);
    }
#if TF_DEV_BUILD
    if (House && House->IsHuman) {
        TF_Log("tf_astar.log",
               "CLAIM: %s cells=%d dir0=%d dirN=%d frame=%d start=%d own=%d myid=%d",
               TF_Log_Name(this),
               lane.Count,
               (int)lane.Faces[0],
               (int)lane.Faces[last],
               (int)Frame,
               lane.Near,
               (int)lane.IsOurs,
               (int)As_Target());
    }
#endif
}

/*
**	Whether this vehicle yields a one-wide lane on its route: go (and claim it), hold, or step aside for `winner`.
*/
TFGiveWayType DriveClass::Give_Way_Decision(TechnoClass*& winner) const
{
    int const COMMIT_DISTANCE = 18; // cells from the mouth at which a vehicle starts claiming the lane

    winner = NULL;
    if (!Target_Legal(NavCom)) {
        return TF_WAY_GO;
    }
    CELL here = Coord_Cell(Center_Coord());
    CELL goal = As_Cell(NavCom);
    if (here == goal) {
        return TF_WAY_GO;
    }

    // The scan goes toward NavCom, but oncoming traffic is judged by the order: with one direction for both, a vehicle
    // stepping aside reads its own followers as oncoming and the lane wedges.
    FacingType face = Dir_Facing(::Direction(Cell_Coord(here), Cell_Coord(goal)));
    TARGET order = Order_Of(this);
    FacingType heading =
        (order != NavCom) ? Dir_Facing(::Direction(Cell_Coord(here), Cell_Coord(As_Cell(order)))) : face;

    CELL ahead = Adjacent_Cell(here, face);
    TechnoClass* head_on = Map.In_Radar(ahead) ? Map[ahead].Cell_Techno() : NULL;
    if (!Is_Oncoming(head_on, heading)) {
        head_on = NULL;
    }

    TFLaneStruct lane;
    Scan_Lane(lane, heading, head_on);

    char const* why = NULL;
    TFGiveWayType way = TF_WAY_GO;
    if (lane.IsTheirs || (lane.IsRival && !lane.IsOurs)) {
        why = lane.IsTheirs ? "HOLD-claim" : "HOLD-unit";
        winner = (head_on != NULL) ? head_on : lane.YieldTo;
        way = (lane.IsInside || head_on != NULL) ? TF_WAY_ASIDE : TF_WAY_HOLD;
    } else if (head_on != NULL && !lane.IsOurs && As_Target() < head_on->As_Target()) {
        why = "SIDESTEP-headon";
        winner = head_on;
        way = TF_WAY_ASIDE;
    } else if (lane.IsInside || lane.IsOurs || (lane.Near >= 0 && lane.Near <= COMMIT_DISTANCE)) {
        Claim_Lane(lane);
    }
#if TF_DEV_BUILD
    if (why != NULL && House && House->IsHuman) {
        TF_Log("tf_astar.log",
               "%s: %s pos=(%d,%d) intentface=%d here_narrow=%d myid=%d",
               why,
               TF_Log_Name(this),
               (int)Cell_X(here),
               (int)Cell_Y(here),
               (int)heading,
               (int)lane.IsInside,
               (int)As_Target());
    }
#endif
    return way;
}

/*
**	Is a friendly column on foot walking the lane ahead of this vehicle's mouth?
*/
bool DriveClass::Is_Lane_Walked(CELL cell, FacingType face, int cells) const
{
    for (int i = 0; i < cells; i++) {
        cell = Adjacent_Cell(cell, face);
        if (!Map.In_Radar(cell)) {
            return false;
        }
        for (ObjectClass* o = Map[cell].Cell_Occupier(); o != NULL; o = o->Next) {
            if (o->Is_Techno() && o->What_Am_I() == RTTI_INFANTRY && House->Is_Ally(o) && ((FootClass*)o)->IsDriving) {
                return true;
            }
        }
        if (!Is_Narrow_At(cell, face)) {
            return false;
        }
    }
    return false;
}

/*
**	Moves friendly infantry out of the one-wide lane ahead of this vehicle. True when it must wait at the mouth instead,
**	for a friendly column on foot to come through.
*/
bool DriveClass::Infantry_Give_Way(void)
{
    int const SCAN = 8;

    if (!Target_Legal(NavCom)) {
        return false;
    }
    CELL here = Coord_Cell(Center_Coord());
    FacingType face = (Path[0] != FACING_NONE) ? Path[0] : Dir_Facing(Direction(NavCom));
    CELL ahead = Adjacent_Cell(here, face);
    if (!Map.In_Radar(ahead) || !Is_Narrow_At(ahead, face)) {
        return false;
    }
    if (!Is_Narrow_At(here, face) && Is_Lane_Walked(here, face, SCAN)) {
        return true;
    }

    bool shoved = Drain_Infantry_Along(here, face, SCAN, true);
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
    return false;
}

/*
**	Orders a man one cell further from this vehicle, unless he is already walking away; true when there was room.
*/
bool DriveClass::Shove_Infantryman(FootClass* man) const
{
    if (man->IsTethered) {
        return false;
    }
    FacingType away = Dir_Facing(::Direction(Center_Coord(), man->Center_Coord()));
    if (man->IsDriving && Target_Legal(man->NavCom)) {
        FacingType going = Dir_Facing(::Direction(man->Center_Coord(), As_Coord(man->NavCom)));
        int turn = (going - away) & 0x07;
        if (turn <= 1 || turn == 7) {
            return false;
        }
    }

    static int const forward[3] = {0, 1, -1}; // straight, then the two forward diagonals
    for (int i = 0; i < 3; i++) {
        CELL cell = Adjacent_Cell(Coord_Cell(man->Center_Coord()), (FacingType)((away + forward[i]) & 0x07));
        if (Map.In_Radar(cell) && man->Can_Enter_Cell(cell) == MOVE_OK) {
            if (man->NavCom != ::As_Target(cell)) {
                man->Assign_Mission(MISSION_MOVE);
                man->Assign_Destination(::As_Target(cell));
            }
            return true;
        }
    }
    return false;
}

/*
**	Shoves the friendly infantry in the next `maxcells` cells along `navface`; true when any had room to go.
**	corridor_only stops at the lane's first open cell.
*/
bool DriveClass::Drain_Infantry_Along(CELL start, FacingType navface, int maxcells, bool corridor_only)
{
    bool shoved = false;
    CELL cell = start;
    for (int i = 0; i < maxcells; i++) {
        cell = Adjacent_Cell(cell, navface);
        if (!Map.In_Radar(cell)) {
            break;
        }
        ObjectClass* next = NULL;
        for (ObjectClass* o = Map[cell].Cell_Occupier(); o != NULL; o = next) {
            next = o->Next; // an order can relink the cell's chain
            if (o->Is_Techno() && o->What_Am_I() == RTTI_INFANTRY && House->Is_Ally(o)
                && Shove_Infantryman((FootClass*)o)) {
                shoved = true;
            }
        }
        if (corridor_only && !Is_Narrow_At(cell, navface)) {
            break;
        }
    }
    return shoved;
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

/*
**	Makes way at a one-wide lane before a move starts: true when the vehicle stops here, to hold or to step aside.
*/
bool DriveClass::Give_Way_At_Lane(void)
{
    int const HOLD_TIMEOUT = 60; // holds in a row before pathing around, as a stalled blocker never clears

    // Stepping aside comes back through Assign_Destination; the nested pass skips this, or a jammed lane overflows
    // the stack. TD's hovercraft never gives way, so nothing turns it off its lane.
    static int stepping_aside = 0;
    if (stepping_aside != 0 || !TF_Units_Give_Way()
        || (What_Am_I() == RTTI_VESSEL && *((VesselClass*)this) == VESSEL_TDLST)) {
        return false;
    }

    if (Infantry_Give_Way()) {
        Stop_Driver();
        return true;
    }
    if (!Target_Legal(NavCom)) {
        return false;
    }

    TechnoClass* winner = NULL;
    TFGiveWayType way = Give_Way_Decision(winner);
    if (way == TF_WAY_HOLD) {
        if (HoldFrames < 0xFFFF) {
            HoldFrames++;
        }
        if (HoldFrames < HOLD_TIMEOUT) {
            Stop_Driver();
            return true;
        }
        return false;
    }
    HoldFrames = 0;
    if (way == TF_WAY_GO) {
        return false;
    }

    CELL aside = Find_Give_Way_Cell(winner);
    if (aside != 0) {
#if TF_DEV_BUILD
        TF_Log_Step_Aside("GIVEWAY-retreat", aside, winner);
#endif
        TARGET order = NavCom;
        stepping_aside++;
        Assign_Destination(::As_Target(aside));
        stepping_aside--;
        Queue_Navigation_List(order);
    }
    Stop_Driver();
    return true;
}

/*
**	With no path, a vehicle head-on with an ally of higher id steps aside to let it pass, then resumes its order. True
**	when it did.
*/
bool DriveClass::Step_Aside_Head_On(void)
{
    if (!TF_Units_Give_Way() || !Target_Legal(NavCom)) {
        return false;
    }
    FacingType face = Dir_Facing(Direction(NavCom));
    CELL ahead = Adjacent_Cell(Coord_Cell(Center_Coord()), face);
    if (!Map.In_Radar(ahead) || Can_Enter_Cell(ahead, face) != MOVE_NO) {
        return false;
    }
    TechnoClass* blocker = Map[ahead].Cell_Techno();
    if (!Is_Oncoming(blocker, Dir_Facing(Direction(Order_Of(this)))) || As_Target() >= blocker->As_Target()) {
        return false;
    }
    CELL aside = Find_Give_Way_Cell(blocker);
    if (aside == 0) {
        return false;
    }
#if TF_DEV_BUILD
    TF_Log_Step_Aside("GIVEWAY", aside, blocker);
#endif
    TARGET order = NavCom;
    Assign_Destination(::As_Target(aside));
    Queue_Navigation_List(order);
    Stop_Driver();
    TrackNumber = -1;
    return true;
}

/*
**	Is the vehicle hemmed in only by allied traffic or a live lane claim, so waiting beats giving up?
*/
bool DriveClass::Is_Traffic_Blocked(void) const
{
    int const CLAIM_FRAMES = 40;

    if (!TF_Units_Give_Way()) {
        return false;
    }
    CELL here = Coord_Cell(Center_Coord());
    for (FacingType face = FACING_N; face < FACING_COUNT; face++) {
        CELL cell = Adjacent_Cell(here, face);
        if (!Map.In_Radar(cell)) {
            continue;
        }
        CellClass const& at = Map[cell];
        if (at.Is_Lane_Claimed(CLAIM_FRAMES)) {
            return true;
        }
        MoveType move = Can_Enter_Cell(cell, face);
        if (move == MOVE_TEMP) {
            return true;
        }
        TechnoClass const* blocker = at.Cell_Techno();
        if (move == MOVE_NO && blocker != NULL && blocker != this && blocker->What_Am_I() == RTTI_UNIT
            && House->Is_Ally(blocker)) {
            return true;
        }
    }
    return false;
}

#if TF_DEV_BUILD
void DriveClass::TF_Log_Step_Aside(char const* what, CELL aside, TechnoClass const* winner) const
{
    if (House && House->IsHuman) {
        CELL here = Coord_Cell(Center_Coord());
        CELL there = Coord_Cell(winner->Center_Coord());
        TF_Log("tf_astar.log",
               "%s: loser=%s pos=(%d,%d) -> aside=(%d,%d) winnerpos=(%d,%d) myid=%d theirid=%d",
               what,
               TF_Log_Name(this),
               (int)Cell_X(here),
               (int)Cell_Y(here),
               (int)Cell_X(aside),
               (int)Cell_Y(aside),
               (int)Cell_X(there),
               (int)Cell_Y(there),
               (int)As_Target(),
               (int)winner->As_Target());
    }
}
#endif
