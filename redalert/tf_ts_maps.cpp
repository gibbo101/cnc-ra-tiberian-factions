#include "function.h"
#include "tf_grid.h"
#include "tf_ts_maps.h"
#include "tf_ts_height.h"
#include "tf_ts_ice.h"
#include "tf_garrison.h"

#include <algorithm>
#include <vector>

// Layouts in the TIBTS and TIBTSBLUE art, 12 growth stages each (scripts/ts_official_maps.py).
static const int TS_TIBERIUM_LAYOUTS = 8;

// Ticks a unit spends per TS cell of tunnel; a tunnel is taken to a dest its far end could also be driven to when it
// is no more than TS_TUBE_SLACK cells longer by straight line; a unit waits this long at a blocked far mouth before it
// comes out beside it.
static const int TS_TUBE_TICKS_PER_STEP = 15;
static const int TS_TUBE_SLACK = 4;
static const int TS_TUBE_EXIT_WAIT = 30;

// A vehicle of this TS Weight cracks TS ice (TS IceCrackingWeight); cracked ice refreezes after TS's
// IceSolidifyFrameTime.
static const float TS_ICE_CRACKING_WEIGHT = 2.0f;
static const int TS_ICE_REFREEZE = 1000;
static const int TS_ICE_VARIANTS = 8;

// A vehicle that falls through TS ice sinks this many frames and this deep, drifting along its facing (TS: 9 leptons
// down and 3 ahead a frame, until 400 leptons under).
static const int TS_SINK_FRAMES = 45;
static const float TS_SINK_LEVELS = 400.0f / 104.0f;
static const int TS_SINK_DRIFT = 8;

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
    TechnoTypeClass const* Type; // a deleted unit's slot can hold another unit; its type tells them apart
    int Tube;
    CELL NavCell; // where it was heading, 0 for nowhere
    TARGET Team;  // its team, TARGET_NONE for none
    MissionType Mission;
    long Arrival; // frame it reaches the far mouth; 0 while it waits to go in
};

// A tunnel traveller as a saved game stores it.
struct TsSavedTravellerType
{
    TARGET Unit;
    int Tube;
    CELL NavCell;
    TARGET Team;
    int Mission;
    long Arrival;
};

// An AP or HE hit on a TS map's ice, bridge or cliff cell, applied next tick.
struct TsBlastType
{
    CELL Cell;
    int Damage;
    bool Ice;
    bool Span;
};

// A cell of a TS bridge's picture or of a destroyable cliff: it falls with its bridge or cliff, to the overlay Fallen,
// and a bridge's comes back when the bridge is repaired.
struct TsPieceType
{
    CELL Cell;
    OverlayType Fallen;
    int Group;
};

// A converted RA2 map's wall cell and the group of cells it falls with.
struct TsWallType
{
    CELL Cell;
    int Group;
};

// A cell an RA2 wall's picture covers: its first art frame and the wall groups it shows; frame = Base + the mask of
// its fallen groups - 1.
static const int TS_WALL_GROUPS = 3;
struct TsWallPieceType
{
    CELL Cell;
    int Base;
    int Groups[TS_WALL_GROUPS];
    int Count;
};

static std::vector<TsTubeType> TsTubes;
static std::vector<TsTravellerType> TsTravellers;
static std::vector<TsPieceType> TsSpans;
static std::vector<TsPieceType> TsCliffs;
static std::vector<CELL> TsHuts;
static std::vector<TARGET> TsRepairers;             // engineers that reached a hut, repairing next tick
static std::vector<unsigned char> TsIce;            // per cell: 1 for TS ice; empty on maps without
static std::vector<std::pair<CELL, long>> TsCracks; // cracked ice and the frame it refreezes
static std::vector<std::pair<CELL, FacingType>> TsIceHits; // ice a heavy vehicle drove onto, and its facing
static std::vector<std::pair<TARGET, int>> TsSinkers;     // vehicles sinking through broken ice, and frames sunk
static std::vector<TsBlastType> TsBlasts;
static std::vector<int> TsSpanAt;                   // per cell: its index in TsSpans plus one, 0 for none
static std::vector<int> TsCliffAt;                  // per cell: its index in TsCliffs plus one, 0 for none
static std::vector<int> TsMouthAt;                  // per cell: the nearest tunnel within TS_MOUTH_REACH plus one
static std::vector<TsSavedTravellerType> TsLoadedTravellers; // a loading save's travellers, until its map is read
static std::vector<std::pair<CELL, long>> TsLoadedCracks;
static bool TsZonesDirty = false;                   // land changed this tick; zones are rebuilt once, next tick
static std::vector<TsWallType> TsWalls;
static std::vector<CELL> TsWallGroupCell;  // per group: one of its cells, which holds its wall while the group stands
static std::vector<TsWallPieceType> TsWallPieces;
static std::vector<int> TsWallAt;      // per cell: its index in TsWalls plus one, 0 for none
static std::vector<int> TsWallPieceAt; // per cell: its index in TsWallPieces plus one, 0 for none
static char TsWallArt[16];

// Cells a converted RA2 map's building occupies at most: MapClass::Place_Down copies 31 of an occupy list.
static const int RA2_BUILDING_CELLS = 31;

// Muzzle-flash points an RA2 garrison has at most: one per occupant, RA2 reads ten.
static const int RA2_MUZZLES = 10;

// Classic pixels right of and below the x, y it is handed where the launcher centres an RA2CIV's art: half a cell.
static const int RA2_ART_CENTRE = CELL_PIXEL_W / 2;

// A converted RA2 map's civilian building: its plot, first art frame and draw rectangle from the plot's top-left in
// classic pixels, and the cells it occupies as offsets from the plot, ended by REFRESH_EOL.
struct Ra2CivilianType
{
    CELL Plot;
    int Frame;
    int X, Y, Width, Height;
    int Phases, Ticks; // its animation's phases, each this many game ticks
    int Garrison;      // the soldiers it holds, 0 for none
    int HeldFrames;    // its garrisoned pictures after its damaged phases, one per house colour; 0 for none
    char ObjectArt[16]; // the object art a tech building draws from in place of the map's, coloured by owner
    int RangeBonus;     // cells its garrison reaches past RA2's OccupyWeaponRange: half its shorter side
    int Muzzles;       // its muzzle-flash points, classic pixels from the plot's top-left
    short Muzzle[RA2_MUZZLES][2];
    char Name[16];
    short Occupy[RA2_BUILDING_CELLS + 1];
};
static std::vector<Ra2CivilianType> Ra2Civilians;
static std::vector<std::pair<TARGET, HousesType>> Ra2TechOwners; // each tech building's owner when last seen

// A Tech Outpost's fire: its target, the missiles left in its burst and the ticks until the next one.
struct Ra2OutpostFireType
{
    TARGET Outpost;
    TARGET Target;
    int Shots;
    int Arm;
};
static std::vector<Ra2OutpostFireType> Ra2OutpostFires;
static char Ra2CivilianArt[16];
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
#endif

int TF_Ts_Tiberium_Frame(CELL cell, int stage)
{
    unsigned hash = (unsigned)cell * 2654435761u;
    return stage + 12 * (int)((hash >> 16) % TS_TIBERIUM_LAYOUTS);
}

bool TF_Is_Ts_Map(void)
{
    return TF_Is_TS_Theater(Scen.Theater) || _strnicmp(Scen.ScenarioName, "TFTS", 4) == 0;
}

OverlayType TF_Tiberium_To_Plant(CELL cell)
{
    if (TF_Is_Tiberium(Map[cell].Overlay)) {
        return Map[cell].Overlay;
    }
    for (FacingType facing = FACING_N; facing < FACING_COUNT; facing++) {
        CellClass const* near_cell = Map[cell].Adjacent_Cell(facing);
        if (near_cell != NULL && TF_Is_Tiberium(near_cell->Overlay)) {
            return near_cell->Overlay;
        }
    }
    if (_strnicmp(Scen.ScenarioName, "TFR2", 4) == 0) {
        return OVERLAY_RA2ORE;
    }
    return _strnicmp(Scen.ScenarioName, "TFTS", 4) == 0 ? OVERLAY_TSTIB : OVERLAY_TIB01;
}

// Reads "n=a,b,..." entries of a section as rows of integers.
// The comma-separated numbers of one entry of a section; empty when it has none.
static std::vector<int> Read_Row(CCINIClass& ini, char const* section, char const* key)
{
    char buffer[256];
    ini.Get_String(section, key, "", buffer, sizeof(buffer));
    std::vector<int> row;
    for (char* token = strtok(buffer, ","); token != NULL; token = strtok(NULL, ",")) {
        row.push_back(atoi(token));
    }
    return row;
}

static std::vector<std::vector<int>> Read_Rows(CCINIClass& ini, char const* section)
{
    std::vector<std::vector<int>> rows;
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        rows.push_back(Read_Row(ini, section, ini.Get_Entry(section, i)));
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
    TF_Garrison_Clear();
    TsTubes.clear();
    TsTravellers.clear();
    TsSpans.clear();
    TsCliffs.clear();
    TsHuts.clear();
    TsRepairers.clear();
    TsIce.clear();
    TsCracks.clear();
    TF_Ts_Ice_Clear();
    TsIceHits.clear();
    TsSinkers.clear();
    TsBlasts.clear();
    TsSpanAt.clear();
    TsCliffAt.clear();
    TsMouthAt.clear();
    TsWalls.clear();
    TsWallGroupCell.clear();
    TsWallPieces.clear();
    TsWallAt.clear();
    TsWallPieceAt.clear();
    Ra2Civilians.clear();
    Ra2CivilianArt[0] = '\0';
    Ra2TechOwners.clear();
    Ra2OutpostFires.clear();
    TsZonesDirty = false;
    TsSpanArt[0] = TsCliffArt[0] = TsIceArt[0] = TsWallArt[0] = '\0';
}

// Fills the per-cell lookups of bridge and cliff pieces and of the cells that show a tunnel's cursor.
static void Build_Lookups(void)
{
    if (!TsSpans.empty() || !TsCliffs.empty()) {
        TsSpanAt.assign(MAP_CELL_TOTAL, 0);
        TsCliffAt.assign(MAP_CELL_TOTAL, 0);
    }
    for (size_t i = 0; i < TsSpans.size(); i++) {
        TsSpanAt[TsSpans[i].Cell] = (int)i + 1;
    }
    for (size_t i = 0; i < TsCliffs.size(); i++) {
        TsCliffAt[TsCliffs[i].Cell] = (int)i + 1;
    }
    if (!TsWalls.empty()) {
        TsWallAt.assign(MAP_CELL_TOTAL, 0);
        TsWallPieceAt.assign(MAP_CELL_TOTAL, 0);
    }
    for (size_t i = 0; i < TsWalls.size(); i++) {
        TsWallAt[TsWalls[i].Cell] = (int)i + 1;
    }
    for (size_t i = 0; i < TsWallPieces.size() && !TsWallPieceAt.empty(); i++) {
        TsWallPieceAt[TsWallPieces[i].Cell] = (int)i + 1;
    }
    if (TsTubes.empty()) {
        return;
    }
    TsMouthAt.assign(MAP_CELL_TOTAL, 0);
    std::vector<unsigned char> nearest(MAP_CELL_TOTAL, TS_MOUTH_REACH + 1);
    for (size_t i = 0; i < TsTubes.size(); i++) {
        int mx = Cell_X(TsTubes[i].Enter);
        int my = Cell_Y(TsTubes[i].Enter);
        for (int y = MAX(0, my - TS_MOUTH_REACH); y <= MIN(MAP_CELL_W - 1, my + TS_MOUTH_REACH); y++) {
            for (int x = MAX(0, mx - TS_MOUTH_REACH); x <= MIN(MAP_CELL_W - 1, mx + TS_MOUTH_REACH); x++) {
                int distance = MAX(ABS(x - mx), ABS(y - my));
                CELL cell = XY_Cell(x, y);
                if (distance < nearest[cell]) {
                    nearest[cell] = (unsigned char)distance;
                    TsMouthAt[cell] = (int)i + 1;
                }
            }
        }
    }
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

    ini.Get_String("TFWallArt", "Name", "", TsWallArt, sizeof(TsWallArt));
    for (std::vector<int> const& row : Read_Rows(ini, "TFWalls")) {
        if (row.size() == 2 && (unsigned)TF_File_Cell(row[0]) < MAP_CELL_TOTAL && row[1] >= 0 && row[1] < 65536) {
            TsWallType wall = {TF_File_Cell(row[0]), row[1]};
            TsWalls.push_back(wall);
            if ((int)TsWallGroupCell.size() <= row[1]) {
                TsWallGroupCell.resize(row[1] + 1, -1);
            }
            if (TsWallGroupCell[row[1]] < 0) {
                TsWallGroupCell[row[1]] = wall.Cell;
            }
        }
    }
    for (std::vector<int> const& row : Read_Rows(ini, "TFWallPieces")) {
        if (row.size() >= 3 && (unsigned)TF_File_Cell(row[0]) < MAP_CELL_TOTAL) {
            TsWallPieceType piece = {TF_File_Cell(row[0]), row[1], {-1, -1, -1}, 0};
            for (size_t i = 2; i < row.size() && piece.Count < TS_WALL_GROUPS; i++) {
                piece.Groups[piece.Count++] = row[i];
            }
            TsWallPieces.push_back(piece);
        }
    }

    ini.Get_String("TFCivilianArt", "Name", "", Ra2CivilianArt, sizeof(Ra2CivilianArt));
    // Each building's entries in the other sections share its [TFCivilians] key.
    for (int e = 0; e < ini.Entry_Count("TFCivilians"); e++) {
        char const* entry = ini.Get_Entry("TFCivilians", e);
        std::vector<int> row = Read_Row(ini, "TFCivilians", entry);
        if ((row.size() != 6 && row.size() != 8) || (unsigned)TF_File_Cell(row[0]) >= MAP_CELL_TOTAL) {
            continue;
        }
        int phases = row.size() == 8 ? std::max(1, row[6]) : 1;
        int ticks = row.size() == 8 ? std::max(1, row[7]) : 1;
        Ra2CivilianType civilian = {TF_File_Cell(row[0]), row[1], row[2], row[3], row[4], row[5], phases, ticks, 0,
                                    0, "", 0, 0, {{0}}, "", {0, REFRESH_EOL}};
        ini.Get_String("TFCivilianNames", entry, "", civilian.Name, sizeof(civilian.Name));
        char garrison[32];
        int capacity = 0, held = 0, bonus = 0;
        ini.Get_String("TFGarrisons", entry, "0,0,0", garrison, sizeof(garrison));
        sscanf(garrison, "%d,%d,%d", &capacity, &held, &bonus);
        civilian.Garrison = capacity;
        civilian.HeldFrames = std::max(0, held);
        civilian.RangeBonus = std::max(0, bonus);
        ini.Get_String("TFObjectArt", entry, "", civilian.ObjectArt, sizeof(civilian.ObjectArt));
        std::vector<int> occupied = Read_Row(ini, "TFCivilianCells", entry);
        int count = 0;
        for (size_t k = 0; k + 1 < occupied.size() && count < RA2_BUILDING_CELLS; k += 2) {
            civilian.Occupy[count++] = (short)(occupied[k + 1] * MAP_CELL_W + occupied[k]);
        }
        if (count == 0) {
            civilian.Occupy[count++] = 0;
        }
        civilian.Occupy[count] = REFRESH_EOL;
        std::vector<int> muzzles = Read_Row(ini, "TFMuzzles", entry);
        for (size_t k = 0; k + 1 < muzzles.size() && civilian.Muzzles < RA2_MUZZLES; k += 2) {
            civilian.Muzzle[civilian.Muzzles][0] = (short)muzzles[k];
            civilian.Muzzle[civilian.Muzzles][1] = (short)muzzles[k + 1];
            civilian.Muzzles++;
        }
        Ra2Civilians.push_back(civilian);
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
    if (!TsIce.empty()) {
        TF_Ts_Ice_Load();
    }
    Build_Lookups();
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
        // The format sets the grid width every cell number in the sections is read on.
        NewINIFormat = ini.Get_Int("Basic", "NewINIFormat", 0);
        TF_Ts_Maps_Read(ini);
    } else {
        TF_Ts_Maps_Clear();
    }
    for (TsSavedTravellerType const& saved : TsLoadedTravellers) {
        TechnoClass* techno = As_Techno(saved.Unit);
        if (techno != NULL && techno->Is_Foot() && saved.Tube >= 0 && saved.Tube < (int)TsTubes.size()) {
            TsTravellerType traveller = {saved.Unit,
                                         (TechnoTypeClass const*)&techno->Class_Of(),
                                         saved.Tube,
                                         saved.NavCell,
                                         saved.Team,
                                         (MissionType)saved.Mission,
                                         saved.Arrival};
            TsTravellers.push_back(traveller);
        }
    }
    for (auto const& crack : TsLoadedCracks) {
        if ((unsigned)crack.first < MAP_CELL_TOTAL && Map[crack.first].Overlay == OVERLAY_TSICEC) {
            TsCracks.push_back(crack);
        }
    }
    TF_Ts_Ice_Restore();
    TsLoadedTravellers.clear();
    TsLoadedCracks.clear();
}

void TF_Ts_Maps_Save(Pipe& file)
{
    int count = (int)TsTravellers.size();
    file.Put(&count, sizeof(count));
    for (TsTravellerType const& t : TsTravellers) {
        TsSavedTravellerType saved = {t.Unit, t.Tube, t.NavCell, t.Team, (int)t.Mission, t.Arrival};
        file.Put(&saved, sizeof(saved));
    }
    count = (int)TsCracks.size();
    file.Put(&count, sizeof(count));
    for (auto const& crack : TsCracks) {
        file.Put(&crack.first, sizeof(crack.first));
        file.Put(&crack.second, sizeof(crack.second));
    }
}

void TF_Ts_Maps_Load(Straw& file)
{
    TsLoadedTravellers.clear();
    TsLoadedCracks.clear();
    int count = 0;
    file.Get(&count, sizeof(count));
    for (int i = 0; i < count; i++) {
        TsSavedTravellerType saved;
        file.Get(&saved, sizeof(saved));
        TsLoadedTravellers.push_back(saved);
    }
    count = 0;
    file.Get(&count, sizeof(count));
    for (int i = 0; i < count; i++) {
        std::pair<CELL, long> crack;
        file.Get(&crack.first, sizeof(crack.first));
        file.Get(&crack.second, sizeof(crack.second));
        TsLoadedCracks.push_back(crack);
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

// Removes an object lost under the ice: the kill is recorded, with no death explosion.
static void Sink_Under(TechnoClass* techno)
{
    techno->Record_The_Kill(NULL);
    techno->Mark(MARK_UP);
    techno->Limbo();
    delete techno;
}

// Sends what stands on broken TS ice under, as TS does: a vehicle that can't float sinks with a splash, infantry are
// lost at once.
static void Sink_Occupiers(CELL cell)
{
    TARGET victims[16];
    int count = 0;
    for (ObjectClass* obj = Map[cell].Cell_Occupier(); obj != NULL && count < 16; obj = obj->Next) {
        if (obj->Is_Foot()) {
            victims[count++] = obj->As_Target();
        }
    }
    for (int i = 0; i < count; i++) {
        TechnoClass* techno = As_Techno(victims[i]);
        if (techno == NULL || techno->IsInLimbo || Coord_Cell(techno->Coord) != cell) {
            continue;
        }
        COORDINATE surface = Coord_Move(techno->Coord, DIR_N, TF_TS_Lift_Leptons(techno->Coord));
        if (techno->What_Am_I() == RTTI_INFANTRY) {
            new AnimClass(ANIM_WATER_EXP3, surface);
            Sink_Under(techno);
            continue;
        }
        if (techno->What_Am_I() != RTTI_UNIT) {
            continue;
        }
        SpeedType speed = ((UnitClass*)techno)->Class->Speed;
        int dx, dy;
        if (speed == SPEED_HOVER || speed == SPEED_AMPHIBIOUS || TF_Ts_Sink_Offset(techno, dx, dy)) {
            continue;
        }
        ((UnitClass*)techno)->Stun();
        new AnimClass(ANIM_WATER_EXP2, surface);
        TsSinkers.push_back(std::make_pair(techno->As_Target(), 0));
    }
}

bool TF_Ts_Sink_Offset(ObjectClass const* object, int& dx, int& dy)
{
    static const int ahead[FACING_COUNT][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
    for (auto const& sinker : TsSinkers) {
        if (As_Unit(sinker.first) != object) {
            continue;
        }
        float sunk = (float)sinker.second / TS_SINK_FRAMES;
        FacingType facing = Dir_Facing(((TechnoClass const*)object)->PrimaryFacing.Current());
        int drift = (int)(sunk * TS_SINK_DRIFT * ((ahead[facing][0] && ahead[facing][1]) ? 0.7f : 1.0f));
        dx = ahead[facing][0] * drift;
        dy = ahead[facing][1] * drift + TF_TS_Levels_Pixels(sunk * TS_SINK_LEVELS);
        return true;
    }
    return false;
}

// Lays a piece's fallen overlay on its cell, or lifts it; false when the cell is left as it is. A cell whose land
// stays clear keeps an overlay it already holds, such as a wall or Tiberium.
static bool Set_Piece(TsPieceType const& piece, bool fallen)
{
    CellClass& cell = Map[piece.Cell];
    if (fallen ? (piece.Fallen == OVERLAY_TSSPANC && cell.Overlay != OVERLAY_NONE) : cell.Overlay != piece.Fallen) {
        return false;
    }
    cell.Overlay = fallen ? piece.Fallen : OVERLAY_NONE;
    cell.OverlayData = 0;
    cell.Recalc_Attributes();
    cell.Redraw_Objects();
    TsZonesDirty = true;
    return true;
}

// Sets TS ice at cell sound, cracked or broken; broken ice is water and drowns what stands on it.
static void Set_Ice(CELL cell, OverlayType state)
{
    CellClass& ice = Map[cell];
    if (TsIce.empty() || !TsIce[cell] || ice.Overlay == state) {
        return;
    }
    ice.Overlay = state;
    ice.OverlayData = 0;
    ice.Recalc_Attributes();
    ice.Redraw_Objects();
    if (state == OVERLAY_TSICEC) {
        TsCracks.push_back(std::make_pair(cell, (long)Frame + TS_ICE_REFREEZE));
    } else if (state == OVERLAY_TSICEB) {
        TsZonesDirty = true;
        if (TF_Ts_Ice_Active()) {
            Sink_Occupiers(cell);
        } else {
            Kill_Occupiers(cell);
        }
    }
}

// A vehicle's TS Weight: a TS unit's own, else TS's for its kind (tracked 3.5, harvesters and the rest 1).
static float Ts_Weight(UnitClass const& unit)
{
    switch ((UnitType)unit) {
    case UNIT_TSTITN:
    case UNIT_TSHMEC:
    case UNIT_TSMCV:
    case UNIT_TSSONIC:
    case UNIT_TSSUBTANK:
    case UNIT_TSSAPC:
    case UNIT_TS4TNK:
    case UNIT_TSJUGG:
    case UNIT_TSMEMP:
    case UNIT_TSLPST:
    case UNIT_TSMWAR:
    case UNIT_TSTTNK:
        return 3.5f;
    case UNIT_TSHVR:
    case UNIT_TSHARV:
    case UNIT_TSSMEC:
    case UNIT_TSAPC:
    case UNIT_TSLIMP:
        return 1.0f;
    default:
        return unit.Class->Speed == SPEED_TRACK && !unit.Class->IsToHarvest ? 3.5f : 1.0f;
    }
}

// True when a hit by warhead cracks TS ice: TS cracks it with any wall-destroying or fire warhead.
static bool Ts_Cracks_Ice(WarheadType warhead)
{
    WarheadTypeClass const* type = WarheadTypeClass::As_Pointer(warhead);
    return (type != NULL && type->IsWallDestroyer) || warhead == WARHEAD_FIRE || warhead == WARHEAD_TDFIRE
           || warhead == WARHEAD_TSFLAME || warhead == WARHEAD_TSFLAMEHIT;
}

// Cracks TS ice at cell, or breaks it when already cracked. On a live TS map it cracks and breaks by TS cell, a
// vehicle breaking the block ahead of its facing.
static void Crack_Ice(CELL cell, FacingType facing)
{
    if (TF_Ts_Ice_Active()) {
        std::vector<CELL> cracked, broken;
        TF_Ts_Ice_Crack(cell, facing, cracked, broken);
        for (CELL c : cracked) {
            Set_Ice(c, OVERLAY_TSICEC);
        }
        for (CELL c : broken) {
            Set_Ice(c, OVERLAY_TSICEB);
        }
    } else if (Map[cell].Overlay == OVERLAY_NONE) {
        Set_Ice(cell, OVERLAY_TSICEC);
    } else if (Map[cell].Overlay == OVERLAY_TSICEC) {
        Set_Ice(cell, OVERLAY_TSICEB);
    }
}

// Brings down every piece of group in pieces that still stands, killing what stands on a bridge's cells over water
// or a drop, with a burst over every few of them.
static void Fall_Group(std::vector<TsPieceType> const& pieces, int group, bool kill, AnimType anim)
{
    int index = 0;
    for (TsPieceType const& piece : pieces) {
        if (piece.Group != group || Map[piece.Cell].Overlay == piece.Fallen || !Set_Piece(piece, true)) {
            continue;
        }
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
    // Any explosion on a live TS map's destroyable cliff brings it down, as TS's CollapseChance=100 has it.
    TF_TS_Cliff_Hit(cell);
    if ((unsigned)cell >= MAP_CELL_TOTAL) {
        return;
    }
    bool ice = !TsIce.empty() && TsIce[cell] && Ts_Cracks_Ice(warhead);
    bool span = (warhead == WARHEAD_AP || warhead == WARHEAD_HE) && !TsSpanAt.empty() && (TsSpanAt[cell] || TsCliffAt[cell]);
    if (ice || span) {
        TsBlastType blast = {cell, damage, ice, span};
        TsBlasts.push_back(blast);
    }
}

// Applies a queued hit: ice cracks, a cliff collapses, a bridge may fall.
static void Blast(TsBlastType const& blast)
{
    CELL cell = blast.Cell;
    if (blast.Ice) {
        Crack_Ice(cell, FACING_NONE);
    }
    if (!blast.Span) {
        return;
    }
    if (TsCliffAt[cell]) {
        TsPieceType const& piece = TsCliffs[TsCliffAt[cell] - 1];
        if (Map[cell].Overlay != piece.Fallen) {
            Fall_Group(TsCliffs, piece.Group, false, ANIM_NAPALM2);
        }
    }
    if (TsSpanAt[cell]) {
        TsPieceType const& piece = TsSpans[TsSpanAt[cell] - 1];
        if (Map[cell].Overlay != piece.Fallen && Random_Pick(1, Rule.BridgeStrength) < blast.Damage) {
            Fall_Group(TsSpans, piece.Group, true, ANIM_NAPALM3);
            Shake_The_Screen(3);
        }
    }
}

// The art name and frame of the piece at, an index plus one into pieces, when its fallen overlay lies on cell.
static bool Piece_Art(std::vector<TsPieceType> const& pieces, int at, char const* name, CELL cell, char const*& art,
                      int& frame)
{
    if (at == 0 || Map[cell].Overlay != pieces[at - 1].Fallen) {
        return false;
    }
    art = name;
    frame = at - 1;
    return true;
}

bool TF_Ts_Span_Art(CELL cell, char const*& art, int& frame)
{
    if (TsSpanAt.empty() || (unsigned)cell >= MAP_CELL_TOTAL) {
        return false;
    }
    return Piece_Art(TsSpans, TsSpanAt[cell], TsSpanArt, cell, art, frame)
           || Piece_Art(TsCliffs, TsCliffAt[cell], TsCliffArt, cell, art, frame);
}

// True once an RA2 wall group's walls have fallen.
static bool Wall_Group_Fallen(int group)
{
    if (group < 0 || group >= (int)TsWallGroupCell.size() || TsWallGroupCell[group] < 0) {
        return false;
    }
    return Map[TsWallGroupCell[group]].Overlay != OVERLAY_RA2WALL;
}

void TF_Ts_Wall_Fallen(CELL cell)
{
    if (TsWallAt.empty() || (unsigned)cell >= MAP_CELL_TOTAL || TsWallAt[cell] == 0) {
        return;
    }
    int group = TsWalls[TsWallAt[cell] - 1].Group;
    for (TsWallType const& wall : TsWalls) {
        CellClass& other = Map[wall.Cell];
        if (wall.Group == group && other.Overlay == OVERLAY_RA2WALL) {
            other.Owner = HOUSE_NONE;
            other.Overlay = OVERLAY_NONE;
            other.OverlayData = 0;
            other.Recalc_Attributes();
            other.Redraw_Objects();
            Detach_This_From_All(::As_Target(wall.Cell), true);
        }
    }
    for (TsWallPieceType const& piece : TsWallPieces) {
        for (int i = 0; i < piece.Count; i++) {
            if (piece.Groups[i] != group) {
                continue;
            }
            CellClass& shown = Map[piece.Cell];
            if (shown.Overlay == OVERLAY_NONE) {
                shown.Overlay = OVERLAY_TSSPANC;
                shown.OverlayData = 0;
                shown.Recalc_Attributes();
            }
            shown.Redraw_Objects();
        }
    }
    TsZonesDirty = true;
}

void TF_Ts_Wall_Uncovered(CELL cell)
{
    char const* art;
    int frame;
    CellClass& shown = Map[cell];
    if (shown.Overlay == OVERLAY_NONE && TF_Ts_Wall_Art(cell, art, frame)) {
        shown.Overlay = OVERLAY_TSSPANC;
        shown.OverlayData = 0;
    }
}

bool TF_Ts_Wall_Art(CELL cell, char const*& art, int& frame)
{
    if (TsWallPieceAt.empty() || (unsigned)cell >= MAP_CELL_TOTAL || TsWallPieceAt[cell] == 0) {
        return false;
    }
    TsWallPieceType const& piece = TsWallPieces[TsWallPieceAt[cell] - 1];
    int mask = 0;
    for (int i = 0; i < piece.Count; i++) {
        if (Wall_Group_Fallen(piece.Groups[i])) {
            mask |= 1 << i;
        }
    }
    if (mask == 0) {
        return false;
    }
    art = TsWallArt;
    frame = piece.Base + mask - 1;
    return true;
}

char const* TF_Art_Bank(char const* art, int& frame)
{
    static char banked[2][sizeof(TsWallArt)];
    static int next = 0;
    int bank = frame / TF_ART_BANK;
    if (art == NULL || bank == 0) {
        return art;
    }
    char* name = banked[next];
    next ^= 1;
    snprintf(name, sizeof(TsWallArt), "%s%c", art, 'A' + bank);
    frame %= TF_ART_BANK;
    return name;
}

bool TF_Ts_Wall_Hidden(CELL cell)
{
    char const* art = NULL;
    int frame = 0;
    return Map[cell].Overlay == OVERLAY_RA2WALL && !TF_Ts_Wall_Art(cell, art, frame);
}

bool TF_Ra2_Civilian_Draw(CELL plot, bool damaged, int held, int& x, int& y, int& width, int& height, int& frame,
                          char const*& art, bool& object_art)
{
    for (Ra2CivilianType const& civilian : Ra2Civilians) {
        if (civilian.Plot == plot) {
            x += (2 * civilian.X + civilian.Width) / 2 - RA2_ART_CENTRE;
            y += (2 * civilian.Y + civilian.Height) / 2 - RA2_ART_CENTRE;
            width = civilian.Width;
            height = civilian.Height;
            int phase = (damaged ? civilian.Phases : 0) + (int)(Frame / civilian.Ticks) % civilian.Phases;
            object_art = civilian.ObjectArt[0] != '\0';
            if (object_art) {
                frame = phase;
                art = civilian.ObjectArt;
                return true;
            }
            frame = civilian.Frame + phase;
            if (held >= 0 && civilian.HeldFrames > 0) {
                frame = civilian.Frame + 2 * civilian.Phases + std::min(held, civilian.HeldFrames - 1);
            }
            art = TF_Art_Bank(Ra2CivilianArt, frame);
            return true;
        }
    }
    return false;
}

ObjectClass* TF_Ra2_Building_At(COORDINATE coord)
{
    int x = Coord_X(coord);
    int y = Coord_Y(coord);
    for (Ra2CivilianType const& civilian : Ra2Civilians) {
        int left = Cell_X(civilian.Plot) * CELL_LEPTON_W + civilian.X * CELL_LEPTON_W / CELL_PIXEL_W;
        int top = Cell_Y(civilian.Plot) * CELL_LEPTON_H + civilian.Y * CELL_LEPTON_H / CELL_PIXEL_H;
        if (x < left || y < top || x >= left + civilian.Width * CELL_LEPTON_W / CELL_PIXEL_W
            || y >= top + civilian.Height * CELL_LEPTON_H / CELL_PIXEL_H) {
            continue;
        }
        BuildingClass* building = Map[civilian.Plot].Cell_Building();
        if (building != NULL && TF_Is_Ra2_Building(building)) {
            return building;
        }
    }
    return NULL;
}

int TF_Ra2_Garrison_Capacity(CELL plot)
{
    for (Ra2CivilianType const& civilian : Ra2Civilians) {
        if (civilian.Plot == plot) {
            return civilian.Garrison;
        }
    }
    return 0;
}

int TF_Ra2_Garrison_Range_Bonus(CELL plot)
{
    for (Ra2CivilianType const& civilian : Ra2Civilians) {
        if (civilian.Plot == plot) {
            return civilian.RangeBonus;
        }
    }
    return 0;
}

COORDINATE TF_Ra2_Muzzle_Coord(CELL plot, int index)
{
    for (Ra2CivilianType const& civilian : Ra2Civilians) {
        if (civilian.Plot == plot && civilian.Muzzles > 0) {
            short const* at = civilian.Muzzle[index % civilian.Muzzles];
            return XY_Coord(Cell_X(plot) * CELL_LEPTON_W + Pixel_To_Lepton(at[0]),
                            Cell_Y(plot) * CELL_LEPTON_H + Pixel_To_Lepton(at[1]));
        }
    }
    return Cell_Coord(plot);
}

short const* TF_Ra2_Occupy_List(CELL plot)
{
    for (Ra2CivilianType const& civilian : Ra2Civilians) {
        if (civilian.Plot == plot) {
            return civilian.Occupy;
        }
    }
    return NULL;
}

COORDINATE TF_Ra2_Range_Coord(ObjectClass const* object, COORDINATE from, COORDINATE coord)
{
    if (!TF_Is_Ra2_Building(object)) {
        return coord;
    }
    CELL plot = Coord_Cell(object->Coord);
    int best_distance = -1;
    for (short const* offset = TF_Ra2_Occupy_List(plot); offset != NULL && *offset != REFRESH_EOL; offset++) {
        COORDINATE centre = Cell_Coord((CELL)(plot + *offset));
        int distance = ::Distance(from, centre);
        if (best_distance < 0 || distance < best_distance) {
            coord = centre;
            best_distance = distance;
        }
    }
    return coord;
}

bool TF_Ra2_Dimensions(CELL plot, int& width, int& height)
{
    for (Ra2CivilianType const& civilian : Ra2Civilians) {
        if (civilian.Plot == plot) {
            int across = std::max(CELL_PIXEL_W / 2 - civilian.X, civilian.X + civilian.Width - CELL_PIXEL_W / 2);
            int down = std::max(CELL_PIXEL_H / 2 - civilian.Y, civilian.Y + civilian.Height - CELL_PIXEL_H / 2);
            width = 2 * across;
            height = 2 * down;
            return true;
        }
    }
    return false;
}

bool TF_Is_Ra2_Building(ObjectClass const* object)
{
    if (object == NULL || object->What_Am_I() != RTTI_BUILDING) {
        return false;
    }
    StructType type = ((BuildingTypeClass const&)object->Class_Of()).Type;
    return type == STRUCT_RA2CIV || type == STRUCT_RA2TECH;
}

bool TF_Is_Ra2_Tech(ObjectClass const* object)
{
    return object != NULL && object->What_Am_I() == RTTI_BUILDING
           && ((BuildingTypeClass const&)object->Class_Of()).Type == STRUCT_RA2TECH;
}

// RA2's tech bonuses ([CAOILD] ProduceCash*, [General] SelfHeal*): a derrick's startup cash on capture, then its
// trickle; a hospital or machine shop heals its owner's infantry or vehicles by RA2's share of their strength.
static const int RA2_CASH_STARTUP = 1000;
static const int RA2_CASH_AMOUNT = 20;
static const int RA2_CASH_DELAY = 100;
static const int RA2_HEAL_INFANTRY_FRAMES = 50;
static const int RA2_HEAL_UNIT_FRAMES = 75;
static const int RA2_HEAL_INFANTRY_SHARE[2] = {20, 125}; // [General] SelfHealInfantryAmount over RA2's infantry strength
static const int RA2_HEAL_UNIT_SHARE[2] = {5, 400};      // [General] SelfHealUnitAmount over RA2's tank strength

// Heals every infantry (or vehicle) of house by share (numerator, denominator) of its strength.
static void Ra2_Heal(HouseClass* house, bool infantry, int numerator, int denominator)
{
    if (infantry) {
        for (int i = 0; i < Infantry.Count(); i++) {
            InfantryClass* inf = Infantry.Ptr(i);
            int max = inf->Class->MaxStrength;
            if (inf->House == house && !inf->IsInLimbo && inf->Strength < max) {
                inf->Strength = (short)MIN(max, inf->Strength + MAX(1, max * numerator / denominator));
            }
        }
        return;
    }
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass* unit = Units.Ptr(i);
        int max = unit->Class->MaxStrength;
        if (unit->House == house && !unit->IsInLimbo && unit->Strength < max) {
            unit->Strength = (short)MIN(max, unit->Strength + MAX(1, max * numerator / denominator));
        }
    }
}

// RA2's [CAOUTP] Primary=HoverMissile: Damage=25 ROF=50 Range=6 MinimumRange=1 Burst=2, HE, on AAHeatSeeker2
// (Image=DRAGON, AA and AG), which RA's Dragon fires as its HeatSeeker. Ticks between a burst's missiles.
static const int RA2_OUTPOST_DAMAGE = 25;
static const int RA2_OUTPOST_ROF = 50;
static const int RA2_OUTPOST_RANGE = 6;
static const int RA2_OUTPOST_MIN_RANGE = 1;
static const int RA2_OUTPOST_BURST = 2;
static const int RA2_OUTPOST_BURST_GAP = 4;
static const int RA2_OUTPOST_RETARGET = 15;

// RA2's [CAOUTP] UnitRepair=yes at [General] URepairRate=.016 minutes, RepairStep=8 and RepairPercent=15%, for the
// owner's vehicles stopped within this many leptons of its nearest cell.
static const int RA2_REPAIR_FRAMES = TICKS_PER_MINUTE * 16 / 1000;
static const int RA2_REPAIR_STEP = 8;
static const int RA2_REPAIR_PERCENT = 15;
static const int RA2_REPAIR_REACH = CELL_LEPTON_W * 3 / 2;

// True when outpost may fire on object: an enemy unit, soldier, ship or aircraft from one RA2 cell out to six.
static bool Ra2_Outpost_Can_Target(BuildingClass const* outpost, ObjectClass const* object)
{
    if (object == NULL || !object->Is_Techno() || !object->IsActive || object->IsInLimbo || object->Strength <= 0) {
        return false;
    }
    TechnoClass const* techno = (TechnoClass const*)object;
    RTTIType rtti = techno->What_Am_I();
    if (rtti != RTTI_INFANTRY && rtti != RTTI_UNIT && rtti != RTTI_VESSEL && rtti != RTTI_AIRCRAFT) {
        return false;
    }
    if (outpost->House->Is_Ally(techno) || techno->Owner() == HOUSE_NEUTRAL || techno->Cloak == CLOAKED) {
        return false;
    }
    int distance = Distance(outpost->Center_Coord(), techno->Center_Coord());
    return distance >= RA2_OUTPOST_MIN_RANGE * TF_RA2_CELL && distance <= RA2_OUTPOST_RANGE * TF_RA2_CELL;
}

// The nearest target outpost may fire on, or NULL.
static TechnoClass* Ra2_Outpost_Target(BuildingClass const* outpost)
{
    TechnoClass* best = NULL;
    int best_distance = 0;
    for (int i = 0; i < Logic.Count(); i++) {
        ObjectClass* object = Logic[i];
        if (!Ra2_Outpost_Can_Target(outpost, object)) {
            continue;
        }
        int distance = Distance(outpost->Center_Coord(), object->Center_Coord());
        if (best == NULL || distance < best_distance) {
            best = (TechnoClass*)object;
            best_distance = distance;
        }
    }
    return best;
}

// A Tech Outpost's missile fire at its owner's enemies, a burst of two from its muzzle points in turn.
static void Ra2_Outpost_Fire(BuildingClass* outpost)
{
    TARGET self = outpost->As_Target();
    auto it = std::find_if(Ra2OutpostFires.begin(), Ra2OutpostFires.end(),
                           [self](Ra2OutpostFireType const& f) { return f.Outpost == self; });
    if (it == Ra2OutpostFires.end()) {
        Ra2OutpostFires.push_back({self, TARGET_NONE, RA2_OUTPOST_BURST, 0});
        it = Ra2OutpostFires.end() - 1;
    }
    Ra2OutpostFireType& fire = *it;
    if (fire.Arm > 0) {
        fire.Arm--;
    }
    TechnoClass* target = As_Techno(fire.Target);
    if (!Ra2_Outpost_Can_Target(outpost, target)) {
        fire.Target = TARGET_NONE;
        target = NULL;
        if (Frame % RA2_OUTPOST_RETARGET == outpost->ID % RA2_OUTPOST_RETARGET) {
            target = Ra2_Outpost_Target(outpost);
            if (target != NULL) {
                fire.Target = target->As_Target();
            }
        }
    }
    if (target == NULL || fire.Arm > 0) {
        return;
    }
    WeaponTypeClass const* dragon = WeaponTypeClass::As_Pointer(WEAPON_DRAGON);
    if (dragon == NULL || dragon->Bullet == NULL) {
        return;
    }
    COORDINATE from = TF_Ra2_Muzzle_Coord(Coord_Cell(outpost->Coord), RA2_OUTPOST_BURST - fire.Shots);
    BulletClass* bullet = new BulletClass(dragon->Bullet->Type, target->As_Target(), outpost, RA2_OUTPOST_DAMAGE,
                                          WARHEAD_HE, dragon->MaxSpeed);
    if (bullet != NULL && !bullet->Unlimbo(from, Direction(from, target->Center_Coord()))) {
        delete bullet;
    }
    Sound_Effect(dragon->Sound, from);
    if (--fire.Shots > 0) {
        fire.Arm = RA2_OUTPOST_BURST_GAP;
    } else {
        fire.Shots = RA2_OUTPOST_BURST;
        fire.Arm = RA2_OUTPOST_ROF;
    }
}

// A Tech Outpost's repair: each of its owner's stopped, damaged vehicles beside it gains RA2's step of strength for
// RA2's share of its cost, while the owner can pay.
static void Ra2_Outpost_Repair(BuildingClass* outpost)
{
    HouseClass* owner = outpost->House;
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass* unit = Units.Ptr(i);
        int max = unit->Class->MaxStrength;
        if (!(unit->House == owner) || unit->IsInLimbo || unit->IsDriving || unit->Strength >= max) {
            continue;
        }
        COORDINATE at = unit->Center_Coord();
        if (Distance(at, TF_Ra2_Range_Coord(outpost, at, outpost->Center_Coord())) > RA2_REPAIR_REACH) {
            continue;
        }
        int step = MIN(RA2_REPAIR_STEP, max - unit->Strength);
        int cost = MAX(1, unit->Class->Raw_Cost() * RA2_REPAIR_PERCENT * step / (100 * max));
        if (owner->Available_Money() < cost) {
            return;
        }
        owner->Spend_Money(cost);
        unit->Strength = (short)(unit->Strength + step);
    }
}

// Once a tick: each captured RA2 tech building gives its owner RA2's bonus.
static void Ra2_Tech_AI(void)
{
    if (Ra2Civilians.empty()) {
        return;
    }
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass* building = Buildings.Ptr(i);
        if (!TF_Is_Ra2_Tech(building) || building->IsInLimbo) {
            continue;
        }
        HouseClass* owner = building->House;
        TARGET target = building->As_Target();
        auto seen = std::find_if(Ra2TechOwners.begin(), Ra2TechOwners.end(),
                                 [target](std::pair<TARGET, HousesType> const& o) { return o.first == target; });
        HousesType before = (seen == Ra2TechOwners.end()) ? owner->Class->House : seen->second;
        if (seen == Ra2TechOwners.end()) {
            Ra2TechOwners.push_back(std::make_pair(target, owner->Class->House));
        } else {
            seen->second = owner->Class->House;
        }
        if (owner->Class->House == HOUSE_NEUTRAL) {
            continue;
        }
        char const* name = TF_Ra2_Civilian_Name(Coord_Cell(building->Coord));
        if (name == NULL) {
            continue;
        }
        if (strcmp(name, "RA2CAOILD") == 0) {
            if (before != owner->Class->House) {
                owner->Refund_Money(RA2_CASH_STARTUP);
            }
            if (Frame % RA2_CASH_DELAY == 0) {
                owner->Refund_Money(RA2_CASH_AMOUNT);
            }
        } else if ((strcmp(name, "RA2CAHOSP") == 0 || strcmp(name, "RA2CATHOSP") == 0)
                   && Frame % RA2_HEAL_INFANTRY_FRAMES == 0) {
            Ra2_Heal(owner, true, RA2_HEAL_INFANTRY_SHARE[0], RA2_HEAL_INFANTRY_SHARE[1]);
        } else if (strcmp(name, "RA2CAMACH") == 0 && Frame % RA2_HEAL_UNIT_FRAMES == 0) {
            Ra2_Heal(owner, false, RA2_HEAL_UNIT_SHARE[0], RA2_HEAL_UNIT_SHARE[1]);
        } else if (strcmp(name, "RA2CAOUTP") == 0) {
            Ra2_Outpost_Fire(building);
            if (Frame % RA2_REPAIR_FRAMES == 0) {
                Ra2_Outpost_Repair(building);
            }
        }
    }
}

bool TF_Ra2_Owns_Tech_Airport(HouseClass const* house)
{
    if (Ra2Civilians.empty()) {
        return false;
    }
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const* building = Buildings.Ptr(i);
        if (building->House == house && TF_Is_Ra2_Tech(building) && !building->IsInLimbo) {
            char const* name = TF_Ra2_Civilian_Name(Coord_Cell(building->Coord));
            if (name != NULL && strcmp(name, "RA2CAAIRP") == 0) {
                return true;
            }
        }
    }
    return false;
}

int TF_Ra2_Tech_Power(BuildingClass const* building)
{
    if (Ra2Civilians.empty() || !TF_Is_Ra2_Tech(building)) {
        return 0;
    }
    char const* name = TF_Ra2_Civilian_Name(Coord_Cell(building->Coord));
    return (name != NULL && strcmp(name, "RA2CAPOWR") == 0) ? BuildingTypeClass::As_Reference(STRUCT_POWER).Power : 0;
}

char const* TF_Ra2_Civilian_Name(CELL plot)
{
    for (Ra2CivilianType const& civilian : Ra2Civilians) {
        if (civilian.Plot == plot && civilian.Name[0] != '\0') {
            return civilian.Name;
        }
    }
    return NULL;
}

bool TF_Ts_Ice_Art(CELL cell, char const*& art, int& frame)
{
    if (TsIce.empty() || !TsIce[cell] || TF_Ts_Ice_Active()
        || (Map[cell].Overlay != OVERLAY_TSICEC && Map[cell].Overlay != OVERLAY_TSICEB)) {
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
    TARGET team = foot->Team.Is_Valid() ? foot->Team->As_Target() : TARGET_NONE;
    TsTravellerType traveller = {foot->As_Target(), (TechnoTypeClass const*)&foot->Class_Of(), tube, nav, team,
                                 foot->Get_Mission(), 0};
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

// The tunnel whose mouth is nearest cell, within TS_MOUTH_REACH cells; -1 when none.
static int Tube_At(CELL cell)
{
    return (TsMouthAt.empty() || (unsigned)cell >= MAP_CELL_TOTAL) ? -1 : TsMouthAt[cell] - 1;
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
        && Ts_Weight(*(UnitClass*)foot) >= TS_ICE_CRACKING_WEIGHT) {
        TsIceHits.push_back(std::make_pair(cell, Dir_Facing(((TechnoClass*)foot)->PrimaryFacing.Current())));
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
        FootClass* foot = (techno != NULL && techno->Is_Foot() && &techno->Class_Of() == (ObjectTypeClass const*)t.Type
                           && (t.Arrival == 0 || techno->IsInLimbo))
                              ? (FootClass*)techno
                              : NULL;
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
                TeamClass* team = As_Team(t.Team, true);
                if (team != NULL && !foot->Team) {
                    team->Add(foot);
                }
                TsTravellers.erase(TsTravellers.begin() + i);
                continue;
            }
        }
        i++;
    }
}

void TF_Ts_Maps_AI(void)
{
    Ra2_Tech_AI();
    TF_Garrison_AI();
    if (TsTubes.empty() && TsSpans.empty() && TsCliffs.empty() && TsIce.empty()) {
        return;
    }
    for (TsBlastType const& blast : TsBlasts) {
        Blast(blast);
    }
    TsBlasts.clear();
    for (auto const& hit : TsIceHits) {
        Crack_Ice(hit.first, hit.second);
    }
    TsIceHits.clear();
    for (size_t i = 0; i < TsSinkers.size();) {
        UnitClass* unit = As_Unit(TsSinkers[i].first);
        if (unit == NULL || unit->IsInLimbo) {
            TsSinkers.erase(TsSinkers.begin() + i);
        } else if (++TsSinkers[i].second >= TS_SINK_FRAMES) {
            TsSinkers.erase(TsSinkers.begin() + i);
            Sink_Under(unit);
        } else {
            unit->Assign_Target(TARGET_NONE);
            unit->Assign_Destination(TARGET_NONE);
            unit->Unselect_All_Players();
            i++;
        }
    }
    for (size_t i = 0; i < TsCracks.size();) {
        CellClass& ice = Map[TsCracks[i].first];
        if (ice.Overlay != OVERLAY_TSICEC) {
            TsCracks.erase(TsCracks.begin() + i);
        } else if (Frame >= TsCracks[i].second) {
            CELL cell = TsCracks[i].first;
            TsCracks.erase(TsCracks.begin() + i);
            std::vector<CELL> refrozen(1, cell);
            TF_Ts_Ice_Refreeze(cell, refrozen);
            for (CELL c : refrozen) {
                if (Map[c].Overlay == OVERLAY_TSICEC) {
                    Set_Ice(c, OVERLAY_NONE);
                }
            }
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
