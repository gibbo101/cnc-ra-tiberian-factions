#include "function.h"
#include "tf_grid.h"
#include "tf_ts_maps.h"

#include <vector>

// Layouts in the TIBTS and TIBTSBLUE art, 12 growth stages each (scripts/ts_official_maps.py).
static const int TS_TIBERIUM_LAYOUTS = 8;

// Ticks a unit spends per TS cell of tunnel.
static const int TS_TUBE_TICKS_PER_STEP = 15;

struct TsTubeType
{
    CELL Enter;
    CELL Exit;
    int Steps;
};

struct TsTravellerType
{
    TARGET Unit;
    int Tube;
    TARGET NavCom;
    TARGET TarCom;
    MissionType Mission;
    long Arrival; // frame it leaves the far mouth; 0 while it waits to go in
};

// A cell of a TS bridge's picture: it falls with its bridge, to water, a drop or land, and comes back when the bridge
// is repaired.
struct TsSpanType
{
    CELL Cell;
    OverlayType Fallen;
    int Bridge;
};

static std::vector<TsTubeType> TsTubes;
static std::vector<TsTravellerType> TsTravellers;
static std::vector<TsSpanType> TsSpans;
static std::vector<TsSpanType> TsCliffs; // collapsed: Fallen is OVERLAY_TSCLIFF where a slope opens, else art only
static char TsCliffArt[16];
static std::vector<CELL> TsHuts;
static std::vector<TARGET> TsRepairers; // engineers that reached a hut, repairing next tick
static char TsSpanArt[16];
static std::vector<unsigned char> TsIce;           // per cell: 1 for TS ice
static std::vector<std::pair<CELL, long>> TsCracks; // cracked ice and the frame it refreezes
static std::vector<CELL> TsIceHits;                 // ice a heavy vehicle drove onto, cracked next tick
static char TsIceArt[16];

// Vehicles this strong crack TS ice (TS Weight 2 and up); cracked ice refreezes after TS's IceSolidifyFrameTime.
static const int TS_ICE_HEAVY = 400;
static const int TS_ICE_REFREEZE = 1000;
static const int TS_ICE_VARIANTS = 8;

// A hut repairs a bridge whose fallen cells come this near.
static const int TS_HUT_REACH = 12;

#if TF_DEV_BUILD
#include <stdarg.h>
// Dev log of tunnel decisions, tf_ts_tubes.log, at most 600 lines a session.
static void Tube_Log(const char* fmt, ...)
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
#endif

int TF_Ts_Tiberium_Frame(CELL cell, int stage)
{
    unsigned hash = (unsigned)cell * 2654435761u;
    return stage + 12 * (int)((hash >> 16) % TS_TIBERIUM_LAYOUTS);
}

// Reads "n=a,b,c" entries of a section as integer triples.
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

void TF_Ts_Maps_Read(CCINIClass& ini)
{
    TsTubes.clear();
    TsTravellers.clear();
    TsSpans.clear();
    TsHuts.clear();
    TsRepairers.clear();
    TsIce.assign(MAP_CELL_TOTAL, 0);
    TsCracks.clear();
    TsIceHits.clear();
    ini.Get_String("TFIceArt", "Name", "", TsIceArt, sizeof(TsIceArt));
    for (std::vector<int> const& row : Read_Rows(ini, "TFIce")) {
        for (int k = 0; row.size() == 2 && k < row[1]; k++) {
            CELL cell = TF_File_Cell(row[0] + k);
            if ((unsigned)cell < MAP_CELL_TOTAL) {
                TsIce[cell] = 1;
            }
        }
    }
    TsCliffs.clear();
    ini.Get_String("TFCliffArt", "Name", "", TsCliffArt, sizeof(TsCliffArt));
    for (std::vector<int> const& row : Read_Rows(ini, "TFCliffs")) {
        if (row.size() == 3 && (unsigned)TF_File_Cell(row[0]) < MAP_CELL_TOTAL) {
            TsSpanType piece = {TF_File_Cell(row[0]), row[1] == 1 ? OVERLAY_TSCLIFF : OVERLAY_TSSPANC, row[2]};
            TsCliffs.push_back(piece);
        }
    }
    ini.Get_String("TFBridgeArt", "Name", "", TsSpanArt, sizeof(TsSpanArt));
    for (std::vector<int> const& row : Read_Rows(ini, "TFBridges")) {
        if (row.size() == 3 && (unsigned)TF_File_Cell(row[0]) < MAP_CELL_TOTAL) {
            static OverlayType const _fallen[3] = {OVERLAY_TSSPANC, OVERLAY_TSSPANW, OVERLAY_TSSPANR};
            TsSpanType span = {TF_File_Cell(row[0]), _fallen[row[1] < 0 || row[1] > 2 ? 0 : row[1]], row[2]};
            TsSpans.push_back(span);
        }
    }
    for (std::vector<int> const& row : Read_Rows(ini, "TFBridgeHuts")) {
        if (row.size() == 1 && (unsigned)TF_File_Cell(row[0]) < MAP_CELL_TOTAL) {
            TsHuts.push_back(TF_File_Cell(row[0]));
        }
    }
    static char const* const SECTION = "TFTubes";
    int count = ini.Entry_Count(SECTION);
    for (int i = 0; i < count; i++) {
        char buffer[64];
        ini.Get_String(SECTION, ini.Get_Entry(SECTION, i), "", buffer, sizeof(buffer));
        int enter = 0, exit = 0, steps = 0;
        if (sscanf(buffer, "%d,%d,%d", &enter, &exit, &steps) == 3) {
            TsTubeType tube = {TF_File_Cell(enter), TF_File_Cell(exit), steps};
            if ((unsigned)tube.Enter < MAP_CELL_TOTAL && (unsigned)tube.Exit < MAP_CELL_TOTAL) {
                TsTubes.push_back(tube);
            }
        }
    }
#if TF_DEV_BUILD
    Tube_Log("read %d tubes", (int)TsTubes.size());
#endif
}

// Drops or restores a bridge's span cells: fallen, a cell takes its overlay and anything standing on it is killed.
static void Set_Span(TsSpanType const& span, bool fallen)
{
    CellClass& cell = Map[span.Cell];
    cell.Overlay = fallen ? span.Fallen : OVERLAY_NONE;
    cell.OverlayData = 0;
    cell.Recalc_Attributes();
    cell.Redraw_Objects();
    if (fallen) {
        Detach_This_From_All(::As_Target(span.Cell), true);
        ObjectClass* obj = cell.Cell_Occupier();
        while (obj != NULL) {
            ObjectClass* next = obj->Next;
            if (obj->Is_Techno()) {
                int damage = obj->Strength;
                obj->Take_Damage(damage, 0, WARHEAD_HE, NULL, true);
            }
            obj = next;
        }
    }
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
        ObjectClass* obj = ice.Cell_Occupier();
        while (obj != NULL) {
            ObjectClass* next = obj->Next;
            if (obj->Is_Techno()) {
                int damage = obj->Strength;
                obj->Take_Damage(damage, 0, WARHEAD_HE, NULL, true);
            }
            obj = next;
        }
        Map.Zone_Reset(MZONEF_ALL);
    }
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

void TF_Ts_Bridge_Hit(CELL cell, int damage, WarheadType warhead)
{
    if (warhead != WARHEAD_AP && warhead != WARHEAD_HE) {
        return;
    }
    if (!TsIce.empty() && TsIce[cell]) {
        Crack_Ice(cell);
    }
    for (TsSpanType const& hit : TsCliffs) {
        if (hit.Cell != cell || Map[cell].Overlay != OVERLAY_NONE) {
            continue;
        }
        int index = 0;
        for (TsSpanType const& piece : TsCliffs) {
            if (piece.Bridge == hit.Bridge && Map[piece.Cell].Overlay == OVERLAY_NONE) {
                Map[piece.Cell].Overlay = piece.Fallen;
                Map[piece.Cell].OverlayData = 0;
                Map[piece.Cell].Recalc_Attributes();
                Map[piece.Cell].Redraw_Objects();
                if (index++ % 4 == 0) {
                    new AnimClass(ANIM_NAPALM2, Cell_Coord(piece.Cell));
                }
            }
        }
        Map.Zone_Reset(MZONEF_ALL);
        break;
    }
    if (TsSpans.empty()) {
        return;
    }
    int bridge = -1;
    for (TsSpanType const& span : TsSpans) {
        if (span.Cell == cell && Map[cell].Overlay == OVERLAY_NONE) {
            bridge = span.Bridge;
        }
    }
    if (bridge < 0 || Random_Pick(1, Rule.BridgeStrength) >= damage) {
        return;
    }
    int index = 0;
    for (TsSpanType const& span : TsSpans) {
        if (span.Bridge == bridge && Map[span.Cell].Overlay == OVERLAY_NONE) {
            Set_Span(span, true);
            if (span.Fallen != OVERLAY_TSSPANC && index++ % 3 == 0) {
                new AnimClass(ANIM_NAPALM3, Cell_Coord(span.Cell));
            }
        }
    }
    Shake_The_Screen(3);
    Map.Zone_Reset(MZONEF_ALL);
}

bool TF_Ts_Span_Art(CELL cell, char const*& art, int& frame)
{
    for (size_t i = 0; i < TsSpans.size(); i++) {
        if (TsSpans[i].Cell == cell && Map[cell].Overlay == TsSpans[i].Fallen) {
            art = TsSpanArt;
            frame = (int)i;
            return true;
        }
    }
    for (size_t i = 0; i < TsCliffs.size(); i++) {
        if (TsCliffs[i].Cell == cell && Map[cell].Overlay == TsCliffs[i].Fallen) {
            art = TsCliffArt;
            frame = (int)i;
            return true;
        }
    }
    return false;
}

// The bridge a hut at cell repairs: the nearest with a fallen span within TS_HUT_REACH; -1 when none.
static int Bridge_To_Repair(CELL hut)
{
    int best = -1;
    int best_distance = 0;
    for (TsSpanType const& span : TsSpans) {
        if (Map[span.Cell].Overlay != span.Fallen) {
            continue;
        }
        int distance = ::Distance(Cell_Coord(hut), Cell_Coord(span.Cell)) / CELL_LEPTON_W;
        if (distance <= TS_HUT_REACH && (best < 0 || distance < best_distance)) {
            best = span.Bridge;
            best_distance = distance;
        }
    }
    return best;
}

// The tube to take first from source towards dest for a mover in mzone: among the tubes out of source's zone into
// a zone fewer tunnel hops from dest's, the one with the shortest way in; -1 when none or none is needed.
static int Tube_Toward(CELL source, CELL dest, MZoneType mzone)
{
    if (TsTubes.empty() || mzone == MZONE_WATER || (unsigned)source >= MAP_CELL_TOTAL
        || (unsigned)dest >= MAP_CELL_TOTAL) {
        return -1;
    }
    int from = Map[source].Zones[mzone];
    int to = Map[dest].Zones[mzone];
    if (from == to || from == 0 || to == 0) {
        return -1;
    }

    // Tunnel hops from each zone to dest's zone, found backwards from it.
    std::vector<std::pair<int, int>> hops(1, std::make_pair(to, 0));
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
    auto hops_from = [&hops](int zone) {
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

    int best = -1;
    int best_cost = 0;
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

CELL TF_Ts_Tube_Detour(FootClass const* foot, CELL source, CELL dest)
{
    MZoneType mzone = foot->Techno_Type_Class()->MZone;
    int tube = Tube_Toward(source, dest, mzone);
#if TF_DEV_BUILD
    if (!TsTubes.empty()) {
        Tube_Log("detour %s %d->%d zones %d->%d tube %d", foot->Class_Of().IniName, (int)source, (int)dest,
                 Map[source].Zones[mzone], Map[dest].Zones[mzone], tube);
    }
#endif
    return (tube < 0 || TsTubes[tube].Enter == source) ? dest : TsTubes[tube].Enter;
}

bool TF_Ts_Tube_Reaches(MZoneType mzone, CELL source, CELL dest)
{
    return Tube_Toward(source, dest, mzone) >= 0;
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

void TF_Ts_Tube_Arrived(FootClass* foot)
{
    if (foot->IsInLimbo) {
        return;
    }
    CELL cell = Coord_Cell(foot->Coord);
    if (!TsIce.empty() && TsIce[cell] && foot->What_Am_I() == RTTI_UNIT
        && (int)foot->Techno_Type_Class()->MaxStrength >= TS_ICE_HEAVY) {
        TsIceHits.push_back(cell);
    }
    if (!TsHuts.empty() && foot->What_Am_I() == RTTI_INFANTRY && ((InfantryClass*)foot)->Class->IsCapture) {
        for (CELL hut : TsHuts) {
            if (ABS(Cell_X(hut) - Cell_X(cell)) <= 1 && ABS(Cell_Y(hut) - Cell_Y(cell)) <= 1
                && Bridge_To_Repair(hut) >= 0) {
                TsRepairers.push_back(foot->As_Target());
                return;
            }
        }
    }
    if (TsTubes.empty()) {
        return;
    }
    CELL dest = Target_Legal(foot->NavCom) ? As_Cell(foot->NavCom) : 0;
    if (dest == 0) {
        return;
    }
    int tube = Tube_Toward(cell, dest, foot->Techno_Type_Class()->MZone);
    if (tube < 0 || TsTubes[tube].Enter != cell) {
        return;
    }
    for (TsTravellerType const& t : TsTravellers) {
        if (t.Unit == foot->As_Target()) {
            return;
        }
    }
    TsTravellerType traveller = {foot->As_Target(), tube, foot->NavCom, foot->TarCom, foot->Get_Mission(), 0};
#if TF_DEV_BUILD
    Tube_Log("arrived %s at %d, tube %d", foot->Class_Of().IniName, (int)cell, tube);
#endif
    TsTravellers.push_back(traveller);
}

void TF_Ts_Tubes_AI(void)
{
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
    for (TARGET target : TsRepairers) {
        TechnoClass* engineer = As_Techno(target);
        if (engineer == NULL || engineer->IsInLimbo) {
            continue;
        }
        CELL cell = Coord_Cell(engineer->Coord);
        for (CELL hut : TsHuts) {
            int bridge = Bridge_To_Repair(hut);
            if (bridge < 0 || ABS(Cell_X(hut) - Cell_X(cell)) > 1 || ABS(Cell_Y(hut) - Cell_Y(cell)) > 1) {
                continue;
            }
            for (TsSpanType const& span : TsSpans) {
                if (span.Bridge == bridge) {
                    Set_Span(span, false);
                }
            }
            Map.Zone_Reset(MZONEF_ALL);
#if TF_DEV_BUILD
            Tube_Log("hut at %d: engineer repaired bridge %d", (int)hut, bridge);
#endif
            delete engineer;
            break;
        }
    }
    TsRepairers.clear();

#if TF_DEV_BUILD
    // Dev test: tf_bridge_test.flag breaks the map's first bridge span 150 ticks in and repairs it at 450.
    if ((!TsSpans.empty() || !TsCliffs.empty()) && (Frame == 150 || Frame == 9000)) {
        const char* home = getenv("USERPROFILE");
        char path[512];
        snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_bridge_test.flag", home ? home : ".");
        FILE* f = fopen(path, "r");
        if (f != NULL) {
            fclose(f);
            for (TsSpanType const& span : TsSpans) {
                if (Frame == 150) {
                    TF_Ts_Bridge_Hit(span.Cell, 100000, WARHEAD_HE);
                } else {
                    Set_Span(span, false);
                }
            }
            for (size_t i = 0; Frame == 150 && i < TsCliffs.size(); i++) {
                TF_Ts_Bridge_Hit(TsCliffs[i].Cell, 100000, WARHEAD_HE);
            }
            Map.Zone_Reset(MZONEF_ALL);
            Tube_Log("test: all spans %s", Frame == 150 ? "fallen" : "repaired");
        }
    }
    if (!TsIce.empty() && (Frame == 150 || Frame == 160)) {
        const char* home = getenv("USERPROFILE");
        char path[512];
        snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_bridge_test.flag", home ? home : ".");
        FILE* f = fopen(path, "r");
        if (f != NULL) {
            fclose(f);
            int count = 0;
            for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
                if (TsIce[cell] && (Frame == 150 || (cell & 1))) {
                    Crack_Ice(cell);
                    count++;
                }
            }
            Tube_Log("test: ice %s on %d cells", Frame == 150 ? "cracked" : "broken", count);
        }
    }
    if (!TsHuts.empty() && Frame == 600) {
        const char* home = getenv("USERPROFILE");
        char path[512];
        snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_bridge_test.flag", home ? home : ".");
        FILE* f = fopen(path, "r");
        if (f != NULL) {
            fclose(f);
            for (CELL hut : TsHuts) {
                if (Bridge_To_Repair(hut) >= 0) {
                    InfantryClass* engineer = new InfantryClass(INFANTRY_RENOVATOR, PlayerPtr->Class->House);
                    if (engineer != NULL && engineer->Unlimbo(Cell_Coord(hut), DIR_N)) {
                        Tube_Log("test: engineer at hut %d", (int)hut);
                        TF_Ts_Tube_Arrived(engineer);
                    }
                    break;
                }
            }
        }
    }
    // Dev test: tf_tube_test.flag holds "x,y"; 150 ticks in, the player's units are sent to that map cell.
    static bool tested = false;
    if (!tested && Frame > 150 && !TsTubes.empty()) {
        tested = true;
        const char* home = getenv("USERPROFILE");
        char path[512];
        snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_tube_test.flag", home ? home : ".");
        FILE* f = fopen(path, "r");
        int x = 0, y = 0;
        if (f != NULL && fscanf(f, "%d,%d", &x, &y) == 2) {
            CELL target = XY_Cell(Map.MapCellX + x, Map.MapCellY + y);
            for (int i = 0; i < Units.Count(); i++) {
                if (Units.Ptr(i)->House == PlayerPtr) {
                    Units.Ptr(i)->Assign_Mission(MISSION_MOVE);
                    Units.Ptr(i)->Assign_Destination(::As_Target(target));
                    Tube_Log("test: %s to %d", Units.Ptr(i)->Class->IniName, (int)target);
                }
            }
        }
        if (f != NULL) {
            fclose(f);
        }
    }
#endif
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
        } else if (Frame >= t.Arrival && foot->Unlimbo(Cell_Coord(tube.Exit), DIR_N)) {
            foot->Assign_Mission(t.Mission);
            foot->Assign_Target(t.TarCom);
            foot->Assign_Destination(t.NavCom);
            TsTravellers.erase(TsTravellers.begin() + i);
            continue;
        }
        i++;
    }
}
