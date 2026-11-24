#include "function.h"
#include "tf_grid.h"
#include "tf_ts_maps.h"

#include <vector>

// Layouts in the TIBTS and TIBTSBLUE art, 12 growth stages each (scripts/ts_official_maps.py).
static const int TS_TIBERIUM_LAYOUTS = 8;

// Ticks a unit spends per TS cell of tunnel; a tunnel is taken to a dest its far end could also be driven to when it
// is no more than TS_TUBE_SLACK cells longer by straight line; a unit waits this long at a blocked far mouth before it
// comes out beside it.
static const int TS_TUBE_TICKS_PER_STEP = 15;
static const int TS_TUBE_SLACK = 4;
static const int TS_TUBE_EXIT_WAIT = 30;

// Vehicles this strong crack TS ice (TS Weight 2 and up); cracked ice refreezes after TS's IceSolidifyFrameTime.
static const int TS_ICE_HEAVY = 400;
static const int TS_ICE_REFREEZE = 1000;
static const int TS_ICE_VARIANTS = 8;

// A hut repairs a bridge whose fallen cells come this near; a tunnel's cursor shows this near its mouth, which its
// roof covers.
static const int TS_HUT_REACH = 12;
static const int TS_MOUTH_REACH = 2;

struct TsTubeType
{
    CELL Enter;
    CELL Exit;
    int Steps;
    CELL Out; // the cell past the far mouth, where a unit sent into the tunnel heads
};

struct TsTravellerType
{
    TARGET Unit;
    int Tube;
    CELL NavCell; // where it was heading, 0 for nowhere
    TeamClass* Team;
    MissionType Mission;
    long Arrival; // frame it reaches the far mouth; 0 while it waits to go in
};

// A cell of a TS bridge's picture or of a destroyable cliff: it falls with its bridge or cliff, to the overlay Fallen,
// and a bridge's comes back when the bridge is repaired.
struct TsPieceType
{
    CELL Cell;
    OverlayType Fallen;
    int Group;
};

static std::vector<TsTubeType> TsTubes;
static std::vector<TsTravellerType> TsTravellers;
static std::vector<TsPieceType> TsSpans;
static std::vector<TsPieceType> TsCliffs;
static std::vector<CELL> TsHuts;
static std::vector<TARGET> TsRepairers;             // engineers that reached a hut, repairing next tick
static std::vector<unsigned char> TsIce;            // per cell: 1 for TS ice; empty on maps without
static std::vector<std::pair<CELL, long>> TsCracks; // cracked ice and the frame it refreezes
static std::vector<CELL> TsIceHits;                 // ice a heavy vehicle drove onto, cracked next tick
static bool TsZonesDirty = false;                   // land changed this tick; zones are rebuilt once, next tick
static char TsSpanArt[16];
static char TsCliffArt[16];
static char TsIceArt[16];

#if TF_DEV_BUILD
#include <stdarg.h>
// Dev log of TS map mechanics, tf_ts_tubes.log, at most 600 lines a session.
static void Ts_Log(const char* fmt, ...)
{
    static int lines = 0;
    const char* home = getenv("USERPROFILE");
    if (home == NULL || lines >= 600) {
        return;
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_ts_tubes.log", home);
    FILE* f = fopen(path, "a");
    if (f == NULL) {
        return;
    }
    lines++;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

// Whether the dev flag file Documents/CnCRemastered/<name> exists; number, if given, takes the number it holds.
static bool Dev_Flag(char const* name, int* number = NULL)
{
    const char* home = getenv("USERPROFILE");
    char path[512];
    snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/%s", home ? home : ".", name);
    FILE* f = fopen(path, "r");
    if (f == NULL) {
        return false;
    }
    if (number != NULL && fscanf(f, "%d", number) != 1) {
        *number = -1;
    }
    fclose(f);
    return true;
}
#endif

int TF_Ts_Tiberium_Frame(CELL cell, int stage)
{
    unsigned hash = (unsigned)cell * 2654435761u;
    return stage + 12 * (int)((hash >> 16) % TS_TIBERIUM_LAYOUTS);
}

// Reads "n=a,b,..." entries of a section as rows of integers.
static std::vector<std::vector<int>> Read_Rows(CCINIClass& ini, char const* section)
{
    std::vector<std::vector<int>> rows;
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char buffer[64];
        ini.Get_String(section, ini.Get_Entry(section, i), "", buffer, sizeof(buffer));
        std::vector<int> row;
        for (char* token = strtok(buffer, ","); token != NULL; token = strtok(NULL, ",")) {
            row.push_back(atoi(token));
        }
        rows.push_back(row);
    }
    return rows;
}

// Reads a section of "cell,kind,group" pieces; kind picks the overlay a piece falls to from fallen[].
static void Read_Pieces(CCINIClass& ini, char const* section, OverlayType const* fallen, int kinds,
                        std::vector<TsPieceType>& pieces)
{
    for (std::vector<int> const& row : Read_Rows(ini, section)) {
        if (row.size() == 3 && (unsigned)TF_File_Cell(row[0]) < MAP_CELL_TOTAL) {
            TsPieceType piece = {TF_File_Cell(row[0]), fallen[row[1] < 0 || row[1] >= kinds ? 0 : row[1]], row[2]};
            pieces.push_back(piece);
        }
    }
}

void TF_Ts_Maps_Clear(void)
{
    TsTubes.clear();
    TsTravellers.clear();
    TsSpans.clear();
    TsCliffs.clear();
    TsHuts.clear();
    TsRepairers.clear();
    TsIce.clear();
    TsCracks.clear();
    TsIceHits.clear();
    TsZonesDirty = false;
    TsSpanArt[0] = TsCliffArt[0] = TsIceArt[0] = '\0';
}

void TF_Ts_Maps_Read(CCINIClass& ini)
{
    TF_Ts_Maps_Clear();
    for (std::vector<int> const& row : Read_Rows(ini, "TFTubes")) {
        if (row.size() < 3) {
            continue;
        }
        TsTubeType tube = {
            TF_File_Cell(row[0]), TF_File_Cell(row[1]), row[2], TF_File_Cell(row.size() > 3 ? row[3] : row[1])};
        if ((unsigned)tube.Enter < MAP_CELL_TOTAL && (unsigned)tube.Exit < MAP_CELL_TOTAL
            && (unsigned)tube.Out < MAP_CELL_TOTAL) {
            TsTubes.push_back(tube);
        }
    }

    static OverlayType const _span_fallen[3] = {OVERLAY_TSSPANC, OVERLAY_TSSPANW, OVERLAY_TSSPANR};
    static OverlayType const _cliff_fallen[2] = {OVERLAY_TSSPANC, OVERLAY_TSCLIFF};
    ini.Get_String("TFBridgeArt", "Name", "", TsSpanArt, sizeof(TsSpanArt));
    Read_Pieces(ini, "TFBridges", _span_fallen, 3, TsSpans);
    ini.Get_String("TFCliffArt", "Name", "", TsCliffArt, sizeof(TsCliffArt));
    Read_Pieces(ini, "TFCliffs", _cliff_fallen, 2, TsCliffs);
    for (std::vector<int> const& row : Read_Rows(ini, "TFBridgeHuts")) {
        if (row.size() == 1 && (unsigned)TF_File_Cell(row[0]) < MAP_CELL_TOTAL) {
            TsHuts.push_back(TF_File_Cell(row[0]));
        }
    }

    ini.Get_String("TFIceArt", "Name", "", TsIceArt, sizeof(TsIceArt));
    std::vector<std::vector<int>> ice = Read_Rows(ini, "TFIce");
    if (!ice.empty()) {
        TsIce.assign(MAP_CELL_TOTAL, 0);
    }
    for (std::vector<int> const& row : ice) {
        for (int k = 0; row.size() == 2 && k < row[1]; k++) {
            CELL cell = TF_File_Cell(row[0] + k);
            if ((unsigned)cell < MAP_CELL_TOTAL) {
                TsIce[cell] = 1;
            }
        }
    }
#if TF_DEV_BUILD
    if (!TsTubes.empty() || !TsSpans.empty() || !TsCliffs.empty() || !TsIce.empty()) {
        Ts_Log("read %d tunnels, %d bridge cells, %d cliff cells, %s", (int)TsTubes.size(), (int)TsSpans.size(),
               (int)TsCliffs.size(), TsIce.empty() ? "no ice" : "ice");
    }
#endif
}

void TF_Ts_Maps_Reload(void)
{
    CCFileClass file(Scen.ScenarioName);
    CCINIClass ini;
    if (file.Is_Available() && ini.Load(file, false)) {
        TF_Ts_Maps_Read(ini);
    } else {
        TF_Ts_Maps_Clear();
    }
}

// Kills every techno standing on cell, whose land just turned to water or a drop.
static void Kill_Occupiers(CELL cell)
{
    TARGET victims[16];
    int count = 0;
    for (ObjectClass* obj = Map[cell].Cell_Occupier(); obj != NULL && count < 16; obj = obj->Next) {
        if (obj->Is_Techno()) {
            victims[count++] = obj->As_Target();
        }
    }
    for (int i = 0; i < count; i++) {
        TechnoClass* techno = As_Techno(victims[i]);
        if (techno != NULL && !techno->IsInLimbo && Coord_Cell(techno->Coord) == cell) {
            int damage = techno->Strength;
            techno->Take_Damage(damage, 0, WARHEAD_HE, NULL, true);
        }
    }
}

// Lays a piece's fallen overlay on its cell, or lifts it.
static void Set_Piece(TsPieceType const& piece, bool fallen)
{
    CellClass& cell = Map[piece.Cell];
    cell.Overlay = fallen ? piece.Fallen : OVERLAY_NONE;
    cell.OverlayData = 0;
    cell.Recalc_Attributes();
    cell.Redraw_Objects();
    TsZonesDirty = true;
}

// Cracks TS ice at cell, or breaks it when already cracked: broken ice is water and drowns what stands on it.
static void Crack_Ice(CELL cell)
{
    CellClass& ice = Map[cell];
    if (ice.Overlay == OVERLAY_NONE) {
        ice.Overlay = OVERLAY_TSICEC;
        ice.OverlayData = 0;
        ice.Recalc_Attributes();
        ice.Redraw_Objects();
        TsCracks.push_back(std::make_pair(cell, (long)Frame + TS_ICE_REFREEZE));
    } else if (ice.Overlay == OVERLAY_TSICEC) {
        ice.Overlay = OVERLAY_TSICEB;
        ice.Recalc_Attributes();
        ice.Redraw_Objects();
        TsZonesDirty = true;
        Kill_Occupiers(cell);
    }
}

// Brings down every piece of group in pieces that still stands, killing what stands on a bridge's cells over water
// or a drop, with a burst over every few of them.
static void Fall_Group(std::vector<TsPieceType> const& pieces, int group, bool kill, AnimType anim)
{
    int index = 0;
    for (TsPieceType const& piece : pieces) {
        if (piece.Group != group || Map[piece.Cell].Overlay == piece.Fallen) {
            continue;
        }
        Set_Piece(piece, true);
        if (kill && piece.Fallen != OVERLAY_TSSPANC) {
            Detach_This_From_All(::As_Target(piece.Cell), true);
            Kill_Occupiers(piece.Cell);
        }
        if (piece.Fallen != OVERLAY_TSSPANC && index++ % 3 == 0) {
            new AnimClass(anim, Cell_Coord(piece.Cell));
        }
    }
}

void TF_Ts_Explosion(CELL cell, int damage, WarheadType warhead)
{
    if (warhead != WARHEAD_AP && warhead != WARHEAD_HE) {
        return;
    }
    if (!TsIce.empty() && TsIce[cell]) {
        Crack_Ice(cell);
    }
    for (TsPieceType const& piece : TsCliffs) {
        if (piece.Cell == cell && Map[cell].Overlay != piece.Fallen) {
            Fall_Group(TsCliffs, piece.Group, false, ANIM_NAPALM2);
            break;
        }
    }
    for (TsPieceType const& piece : TsSpans) {
        if (piece.Cell == cell && Map[cell].Overlay != piece.Fallen) {
            if (Random_Pick(1, Rule.BridgeStrength) < damage) {
                Fall_Group(TsSpans, piece.Group, true, ANIM_NAPALM3);
                Shake_The_Screen(3);
            }
            break;
        }
    }
}

// The art name and frame of the piece of pieces at cell whose fallen overlay lies there; false for none.
static bool Piece_Art(std::vector<TsPieceType> const& pieces, char const* name, CELL cell, char const*& art, int& frame)
{
    for (size_t i = 0; i < pieces.size(); i++) {
        if (pieces[i].Cell == cell && Map[cell].Overlay == pieces[i].Fallen) {
            art = name;
            frame = (int)i;
            return true;
        }
    }
    return false;
}

bool TF_Ts_Span_Art(CELL cell, char const*& art, int& frame)
{
    return Piece_Art(TsSpans, TsSpanArt, cell, art, frame) || Piece_Art(TsCliffs, TsCliffArt, cell, art, frame);
}

bool TF_Ts_Ice_Art(CELL cell, char const*& art, int& frame)
{
    if (TsIce.empty() || !TsIce[cell] || (Map[cell].Overlay != OVERLAY_TSICEC && Map[cell].Overlay != OVERLAY_TSICEB)) {
        return false;
    }
    unsigned hash = (unsigned)cell * 2654435761u;
    art = TsIceArt;
    frame = (Map[cell].Overlay == OVERLAY_TSICEB ? TS_ICE_VARIANTS : 0) + (int)((hash >> 16) % TS_ICE_VARIANTS);
    return true;
}

// The bridge a hut at cell repairs: the nearest with a fallen cell within TS_HUT_REACH; -1 when none.
static int Bridge_To_Repair(CELL hut)
{
    int best = -1;
    int best_distance = 0;
    for (TsPieceType const& span : TsSpans) {
        if (Map[span.Cell].Overlay != span.Fallen) {
            continue;
        }
        int distance = ::Distance(Cell_Coord(hut), Cell_Coord(span.Cell)) / CELL_LEPTON_W;
        if (distance <= TS_HUT_REACH && (best < 0 || distance < best_distance)) {
            best = span.Group;
            best_distance = distance;
        }
    }
    return best;
}

// Whether two cells are the same or touch.
static bool Beside(CELL a, CELL b)
{
    return ABS(Cell_X(a) - Cell_X(b)) <= 1 && ABS(Cell_Y(a) - Cell_Y(b)) <= 1;
}

// The tube to take first from source towards dest for a mover in mzone; -1 when none or none is needed. Across zones:
// among the tubes out of source's zone into a zone fewer tunnel hops from dest's, the one with the shortest way in.
// Within a zone: a tube whose far end dest is at, when the tube is the shorter way by straight line.
static int Tube_Toward(CELL source, CELL dest, MZoneType mzone)
{
    if (TsTubes.empty() || mzone == MZONE_WATER || (unsigned)source >= MAP_CELL_TOTAL
        || (unsigned)dest >= MAP_CELL_TOTAL) {
        return -1;
    }
    int from = Map[source].Zones[mzone];
    int to = Map[dest].Zones[mzone];
    if (from == 0 || to == 0) {
        return -1;
    }
    int best = -1;
    int best_cost = 0;
    if (from == to) {
        int straight = ::Distance(Cell_Coord(source), Cell_Coord(dest)) / CELL_LEPTON_W;
        for (size_t i = 0; i < TsTubes.size(); i++) {
            TsTubeType const& tube = TsTubes[i];
            if (!Beside(tube.Out, dest) || Map[tube.Enter].Zones[mzone] != from) {
                continue;
            }
            int cost = ::Distance(Cell_Coord(source), Cell_Coord(tube.Enter)) / CELL_LEPTON_W + tube.Steps * 7 / 10;
            if (cost <= straight + TS_TUBE_SLACK && (best < 0 || cost < best_cost)) {
                best = (int)i;
                best_cost = cost;
            }
        }
        return best;
    }

    static std::vector<std::pair<int, int>> hops;
    hops.assign(1, std::make_pair(to, 0));
    for (size_t i = 0; i < hops.size(); i++) {
        for (TsTubeType const& tube : TsTubes) {
            int a = Map[tube.Enter].Zones[mzone];
            if (Map[tube.Exit].Zones[mzone] != hops[i].first || a == 0) {
                continue;
            }
            bool known = false;
            for (auto const& h : hops) {
                known = known || h.first == a;
            }
            if (!known) {
                hops.push_back(std::make_pair(a, hops[i].second + 1));
            }
        }
    }
    auto hops_from = [](int zone) {
        for (auto const& h : hops) {
            if (h.first == zone) {
                return h.second;
            }
        }
        return -1;
    };
    int own = hops_from(from);
    if (own < 0) {
        return -1;
    }
    for (size_t i = 0; i < TsTubes.size(); i++) {
        TsTubeType const& tube = TsTubes[i];
        int far_hops = hops_from(Map[tube.Exit].Zones[mzone]);
        if (Map[tube.Enter].Zones[mzone] != from || far_hops < 0 || far_hops >= own) {
            continue;
        }
        int cost = ::Distance(Cell_Coord(source), Cell_Coord(tube.Enter)) / CELL_LEPTON_W + tube.Steps;
        if (best < 0 || cost < best_cost) {
            best = (int)i;
            best_cost = cost;
        }
    }
    return best;
}

// Queues foot to go into tube next tick, keeping where it was heading, its mission and its team.
static void Queue_Traveller(FootClass* foot, int tube)
{
    for (TsTravellerType const& t : TsTravellers) {
        if (t.Unit == foot->As_Target()) {
            return;
        }
    }
    CELL nav = Target_Legal(foot->NavCom) ? As_Cell(foot->NavCom) : 0;
    TsTravellerType traveller = {foot->As_Target(), tube, nav, foot->Team, foot->Get_Mission(), 0};
    TsTravellers.push_back(traveller);
#if TF_DEV_BUILD
    Ts_Log("t%ld %s at %d goes into tunnel %d", (long)Frame, foot->Class_Of().IniName, (int)Coord_Cell(foot->Coord),
           tube);
#endif
}

CELL TF_Ts_Tube_Detour(FootClass const* foot, CELL source, CELL dest)
{
    int tube = Tube_Toward(source, dest, foot->Techno_Type_Class()->MZone);
    if (tube < 0) {
        return dest;
    }
    if (TsTubes[tube].Enter == source) {
        Queue_Traveller((FootClass*)foot, tube);
        return dest;
    }
    return TsTubes[tube].Enter;
}

bool TF_Ts_Tube_Reaches(MZoneType mzone, CELL source, CELL dest)
{
    return Map[source].Zones[mzone] != Map[dest].Zones[mzone] && Tube_Toward(source, dest, mzone) >= 0;
}

bool TF_Ts_In_Tube(TechnoClass const* techno)
{
    for (TsTravellerType const& t : TsTravellers) {
        if (t.Unit == techno->As_Target() && t.Arrival != 0) {
            return true;
        }
    }
    return false;
}

// The tunnel whose mouth is within TS_MOUTH_REACH cells of cell, nearest first; -1 when none.
static int Tube_At(CELL cell)
{
    int best = -1;
    int best_distance = 0;
    for (size_t i = 0; i < TsTubes.size(); i++) {
        int distance = MAX(ABS(Cell_X(TsTubes[i].Enter) - Cell_X(cell)), ABS(Cell_Y(TsTubes[i].Enter) - Cell_Y(cell)));
        if (distance <= TS_MOUTH_REACH && (best < 0 || distance < best_distance)) {
            best = (int)i;
            best_distance = distance;
        }
    }
    return best;
}

ActionType TF_Ts_Tube_Action(FootClass const* foot, CELL cell, ActionType action)
{
    if (TsTubes.empty() || (action != ACTION_MOVE && action != ACTION_NOMOVE) || !foot->House->IsPlayerControl) {
        return action;
    }
    int tube = Tube_At(cell);
    if (tube < 0) {
        return action;
    }
    MZoneType mzone = foot->Techno_Type_Class()->MZone;
    CELL here = Coord_Cell(foot->Center_Coord());
    return (mzone != MZONE_WATER && Map[TsTubes[tube].Enter].Zones[mzone] == Map[here].Zones[mzone]) ? ACTION_ENTER
                                                                                                     : action;
}

bool TF_Ts_Tube_Order(FootClass* foot, CELL cell)
{
    int tube = Tube_At(cell);
    if (tube < 0) {
        return false;
    }
    foot->Player_Assign_Mission(MISSION_MOVE, TARGET_NONE, ::As_Target(TsTubes[tube].Out));
    return true;
}

void TF_Ts_Cell_Entered(FootClass* foot)
{
    if (foot->IsInLimbo) {
        return;
    }
    CELL cell = Coord_Cell(foot->Coord);
    if (!TsIce.empty() && TsIce[cell] && foot->What_Am_I() == RTTI_UNIT
        && (int)foot->Techno_Type_Class()->MaxStrength >= TS_ICE_HEAVY) {
        TsIceHits.push_back(cell);
    }
    CELL nav = Target_Legal(foot->NavCom) ? As_Cell(foot->NavCom) : 0;
    if (!TsHuts.empty() && nav != 0 && foot->What_Am_I() == RTTI_INFANTRY
        && ((InfantryClass*)foot)->Class->IsCapture) {
        for (CELL hut : TsHuts) {
            if (Beside(hut, cell) && Beside(hut, nav) && Bridge_To_Repair(hut) >= 0) {
                TsRepairers.push_back(foot->As_Target());
                return;
            }
        }
    }
    if (TsTubes.empty() || nav == 0) {
        return;
    }
    int tube = Tube_Toward(cell, nav, foot->Techno_Type_Class()->MZone);
    if (tube >= 0 && TsTubes[tube].Enter == cell) {
        Queue_Traveller(foot, tube);
    }
}

// Repairs the bridges engineers reached huts for this tick; each engineer is used up.
static void Repair_Bridges(void)
{
    for (TARGET target : TsRepairers) {
        TechnoClass* engineer = As_Techno(target);
        if (engineer == NULL || engineer->IsInLimbo) {
            continue;
        }
        CELL cell = Coord_Cell(engineer->Coord);
        for (CELL hut : TsHuts) {
            int bridge = Bridge_To_Repair(hut);
            if (bridge < 0 || !Beside(hut, cell)) {
                continue;
            }
            for (TsPieceType const& span : TsSpans) {
                if (span.Group == bridge) {
                    Set_Piece(span, false);
                }
            }
#if TF_DEV_BUILD
            Ts_Log("hut at %d: engineer repaired bridge %d", (int)hut, bridge);
#endif
            delete engineer;
            break;
        }
    }
    TsRepairers.clear();
}

// Moves the tick's travellers: into their tunnel, and out at the far mouth once through, or beside it when it stays
// blocked; a defeated house's travellers are deleted.
static void Move_Travellers(void)
{
    for (size_t i = 0; i < TsTravellers.size();) {
        TsTravellerType& t = TsTravellers[i];
        TsTubeType const& tube = TsTubes[t.Tube];
        TechnoClass* techno = As_Techno(t.Unit);
        FootClass* foot = (techno != NULL && techno->Is_Foot()) ? (FootClass*)techno : NULL;
        if (foot == NULL) {
            TsTravellers.erase(TsTravellers.begin() + i);
            continue;
        }
        if (t.Arrival == 0) {
            if (foot->IsInLimbo || Coord_Cell(foot->Coord) != tube.Enter || !foot->Limbo()) {
                TsTravellers.erase(TsTravellers.begin() + i);
                continue;
            }
            t.Arrival = Frame + tube.Steps * TS_TUBE_TICKS_PER_STEP;
        } else if (Frame >= t.Arrival) {
            if (foot->House->IsDefeated) {
                TsTravellers.erase(TsTravellers.begin() + i);
                delete foot;
                continue;
            }
            CELL exit = tube.Exit;
            if (Frame >= t.Arrival + TS_TUBE_EXIT_WAIT && foot->Can_Enter_Cell(exit) != MOVE_OK) {
                MZoneType mzone = foot->Techno_Type_Class()->MZone;
                exit = Map.Nearby_Location(tube.Exit, foot->Techno_Type_Class()->Speed, Map[tube.Exit].Zones[mzone], mzone);
            }
            if (exit != 0 && foot->Unlimbo(Cell_Coord(exit), DIR_N)) {
                foot->Assign_Mission(t.Mission);
                foot->Assign_Destination(t.NavCell != 0 ? ::As_Target(t.NavCell) : TARGET_NONE);
                if (t.Team != NULL && t.Team->IsActive && !foot->Team) {
                    t.Team->Add(foot);
                }
                TsTravellers.erase(TsTravellers.begin() + i);
                continue;
            }
        }
        i++;
    }
}

#if TF_DEV_BUILD
// Dev test, tf_ts_breaks.flag: 150 ticks in, every bridge and cliff falls and all ice cracks, at 160 every other ice
// cell breaks, and at 600 an engineer is put by the first hut with a bridge to repair.
static void Dev_Break_Test(void)
{
    if ((Frame != 150 && Frame != 160 && Frame != 600) || !Dev_Flag("tf_ts_breaks.flag")) {
        return;
    }
    if (Frame == 150) {
        for (TsPieceType const& piece : TsSpans) {
            Fall_Group(TsSpans, piece.Group, true, ANIM_NAPALM3);
        }
        for (TsPieceType const& piece : TsCliffs) {
            Fall_Group(TsCliffs, piece.Group, false, ANIM_NAPALM2);
        }
    }
    for (CELL cell = 0; Frame != 600 && !TsIce.empty() && cell < MAP_CELL_TOTAL; cell++) {
        if (TsIce[cell] && (Frame == 150 || (cell & 1))) {
            Crack_Ice(cell);
        }
    }
    for (CELL hut : TsHuts) {
        if (Frame == 600 && Bridge_To_Repair(hut) >= 0) {
            InfantryClass* engineer = new InfantryClass(INFANTRY_RENOVATOR, PlayerPtr->Class->House);
            if (engineer != NULL && engineer->Unlimbo(Cell_Coord(hut), DIR_N)) {
                TsRepairers.push_back(engineer->As_Target());
            } else if (engineer != NULL) {
                delete engineer;
            }
            break;
        }
    }
    Ts_Log("t%ld: break test", (long)Frame);
}

// Dev test, tf_ts_group.flag holding a tunnel number: 150 ticks in a mixed group is put by its mouth and sent through
// to the far end, and at 2400 sent back; every 150 ticks each one's cell is logged, "(in)" while underground.
static void Dev_Group_Test(void)
{
    static std::vector<TARGET> group;
    static int tube = -1;
    if (Frame < 150) {
        group.clear();
    }
    int number = -1;
    if ((Frame == 150 || Frame == 2400) && Dev_Flag("tf_ts_group.flag", &number) && number >= 0
        && number < (int)TsTubes.size()) {
        if (Frame == 150) {
            tube = number;
            CELL mouth = TsTubes[tube].Enter;
            static int const _infantry[] = {INFANTRY_E1, INFANTRY_E1, INFANTRY_E1, INFANTRY_RENOVATOR};
            static int const _units[] = {UNIT_LTANK, UNIT_LTANK, UNIT_HTANK};
            for (int r = 2; r <= 6 && group.size() < 7; r++) {
                for (int dy = -r; dy <= r && group.size() < 7; dy++) {
                    for (int dx = -r; dx <= r && group.size() < 7; dx++) {
                        CELL cell = XY_Cell(Cell_X(mouth) + dx, Cell_Y(mouth) + dy);
                        if (MAX(ABS(dx), ABS(dy)) != r
                            || Map[cell].Zones[MZONE_NORMAL] != Map[mouth].Zones[MZONE_NORMAL]
                            || Map[cell].Cell_Occupier() != NULL) {
                            continue;
                        }
                        size_t k = group.size();
                        FootClass* foot =
                            k < 4 ? (FootClass*)new InfantryClass((InfantryType)_infantry[k], PlayerPtr->Class->House)
                                  : (FootClass*)new UnitClass((UnitType)_units[k - 4], PlayerPtr->Class->House);
                        if (foot != NULL && foot->Unlimbo(Cell_Coord(cell), DIR_N)) {
                            group.push_back(foot->As_Target());
                        } else if (foot != NULL) {
                            delete foot;
                        }
                    }
                }
            }
        }
        CELL to = Frame == 150 ? TsTubes[tube].Out : TsTubes[tube].Enter;
        for (TARGET t : group) {
            TechnoClass* techno = As_Techno(t);
            if (techno != NULL && techno->Is_Foot() && !techno->IsInLimbo) {
                techno->Assign_Mission(MISSION_MOVE);
                techno->Assign_Destination(::As_Target(to));
            }
        }
        Ts_Log("t%ld: group of %d sent to %d", (long)Frame, (int)group.size(), (int)to);
    }
    if (!group.empty() && Frame % 150 == 0 && Frame <= 4500) {
        char line[256] = "";
        for (TARGET t : group) {
            TechnoClass* techno = As_Techno(t);
            char item[32];
            snprintf(item, sizeof(item), " %s:%d%s", techno ? techno->Class_Of().IniName : "dead",
                     techno ? (int)Coord_Cell(techno->Coord) : -1, techno && techno->IsInLimbo ? "(in)" : "");
            strncat(line, item, sizeof(line) - strlen(line) - 1);
        }
        Ts_Log("t%ld%s", (long)Frame, line);
    }
}
#endif

void TF_Ts_Maps_AI(void)
{
    if (TsTubes.empty() && TsSpans.empty() && TsCliffs.empty() && TsIce.empty()) {
        return;
    }
#if TF_DEV_BUILD
    Dev_Break_Test();
    Dev_Group_Test();
#endif
    for (CELL cell : TsIceHits) {
        Crack_Ice(cell);
    }
    TsIceHits.clear();
    for (size_t i = 0; i < TsCracks.size();) {
        CellClass& ice = Map[TsCracks[i].first];
        if (ice.Overlay != OVERLAY_TSICEC) {
            TsCracks.erase(TsCracks.begin() + i);
        } else if (Frame >= TsCracks[i].second) {
            ice.Overlay = OVERLAY_NONE;
            ice.Recalc_Attributes();
            ice.Redraw_Objects();
            TsCracks.erase(TsCracks.begin() + i);
        } else {
            i++;
        }
    }
    Repair_Bridges();
    if (TsZonesDirty) {
        TsZonesDirty = false;
        Map.Zone_Reset(MZONEF_ALL);
    }
    Move_Travellers();
}
