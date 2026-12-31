/*
**	What our buildings draw besides EA's body: the TD and TS buildings' layers and the rally line. Each layer names
**	its own art, which the launcher finds by that name.
*/
#include "function.h"
#include "tf_grid.h"
#include "tf_smoke.h"

#include <cmath>

extern void DLL_Draw_Intercept(int shape_number,
                               int x,
                               int y,
                               int width,
                               int height,
                               int flags,
                               const ObjectClass* object,
                               DirType rotation,
                               long scale,
                               const char* shape_file_name,
                               char override_owner);

namespace
{
    /*
    **	Which wall's art a layer joins: 0 the TS GDI wall, 1 the TS Nod wall, 2 concrete, -1 no wall.
    */
    int Wall_Kind(OverlayType overlay)
    {
        switch (overlay) {
        case OVERLAY_TSWALL:
            return 0;
        case OVERLAY_TSNWALL:
            return 1;
        case OVERLAY_BRICK_WALL:
            return 2;
        default:
            return -1;
        }
    }

    /*
    **	A long rally line skips dots in the middle: too many shapes crash the launcher.
    */
    bool Rally_Dot_Skipped(int dot, int dots)
    {
        int togo = dots - dot - 1;
        if (dots <= 32) {
            return false;
        }
        for (int reach = 16, gap = 2; reach <= 128; reach *= 2, gap *= 2) {
            if (dot > reach && togo > reach && dot % gap != 0) {
                return true;
            }
        }
        return false;
    }
} // namespace

/*
**	Draws one layer of the building over what is drawn so far.
*/
void BuildingClass::TF_Draw_Layer(void const* shape, int frame, int x, int y, WindowNumberType window, char const* name)
    const
{
    Techno_Draw_Object_Virtual(shape, frame, x, y, window, DIR_N, 0x0100, name);
}

/*
**	Is the building worn enough to show its damaged art?
*/
bool BuildingClass::TF_Shows_Damage(void) const
{
    return Health_Ratio() <= Rule.ConditionYellow;
}

/*
**	The TS EMP cannon's turret rides on the dome, turning with PrimaryFacing. It appears from build-up frame 10 and
**	goes as soon as the building is sold.
*/
void BuildingClass::TF_Draw_Pulse_Cannon(int x, int y, WindowNumberType window) const
{
    static const int SEAT_Y = 10; // classic px: the cannon's seat on the dome
    bool up = BState != BSTATE_CONSTRUCTION || (Mission != MISSION_DECONSTRUCTION && Fetch_Stage() >= 10);
    if (*this == STRUCT_TSPULS && Strength > 0 && up) {
        int facing = UnitClass::BodyShape[Dir_To_32(PrimaryFacing.Current())];
        TF_Draw_Layer(Class->TsPulseTurret, facing, x, y + SEAT_Y, window, "TSPULST");
    }
}

/*
**	Draws the layers a finished TD or TS building has over its body; other buildings have none.
*/
void BuildingClass::TF_Draw_Layers(int x, int y, WindowNumberType window) const
{
    if (Strength <= 0) {
        return;
    }
    void const* body = Get_Image_Data();
    bool damaged = TF_Shows_Damage();
    char layer[16];

    // TD's weapons factory loses its roof and door at 1 strength, as in TD.
    if (*this == STRUCT_TDWEAP && Strength > 1) {
        TF_Draw_Layer(Class->WarFactoryOverlayTd, Door_Stage() + (damaged ? 10 : 0), x, y, window, "TDWEAP2");
    }

    // The TS refinery's front sorts south of a docked truck, so the truck backs in under the deck. The flare stack's
    // fire shows while a burst plays.
    if (*this == STRUCT_TSPROC && Strength > 1) {
        TF_Draw_Layer(Class->TsRefineryFront, Shape_Number(), x, y, window, "TSPROCNF");
        if (TsFlameStage >= 0) {
            TF_Draw_Layer(Class->TsRefineryFlame, TsFlameStage, x, y, window, "TSPROCFR");
        }
    }

    // The Upgrade Centre's plugs, the first on the right.
    if (*this == STRUCT_TSPLUG) {
        for (int socket = 0; socket < UpgradeLevel && socket < 2; socket++) {
            int frame = TF_Plug_Layer_Frame(UpgradeTypes[socket], socket, damaged);
            if (frame >= 0) {
                TF_Draw_Layer(body, frame, x, y, window, "TSPLUGP");
            }
        }
    }

    // The turret of the dug-in Tick Tank, deployed Artillery, TS Nod laser turret and SAM site, by its facing's frame.
    if (Is_Dug_In_Tank() || *this == STRUCT_TSNLASR || *this == STRUCT_TSNSAM) {
        snprintf(layer, sizeof(layer), "%sT", Class->IniName);
        TF_Draw_Layer(body, Shape_Number(), x, y, window, layer);
    }

    // The TS Obelisk's crystal lights over its charge: 12 stages healthy, then 12 damaged.
    if (TF_Is_TS_Obelisk(Class->Type) && (IsCharging || IsCharged)) {
        snprintf(layer, sizeof(layer), "%sB", Class->IniName);
        TF_Draw_Layer(body, (IsCharged ? 11 : TsChargeStage) + (damaged ? 12 : 0), x, y, window, layer);
    }

    TF_Draw_Tower(x, y, window);
    TF_Draw_Gate(x, y, window);

    // A TS Service Depot's pad glows while it repairs (TS [GADEPT] ProductionAnim, AnimActive=0,7,2).
    if (*this == STRUCT_TSDEPT && BState == BSTATE_ACTIVE) {
        TF_Draw_Layer(body, ((int)Frame / 2) % 7 + (damaged ? 7 : 0), x, y, window, "TSDEPTRP");
    }

    TF_Draw_TS_War_Factory(x, y, window);

    TFSmokeStruct smoke[TF_MOST_CHIMNEYS];
    int const plumes = TF_Smoke(*this, smoke);
    for (int i = 0; i < plumes; i++) {
        TF_Draw_Layer(smoke[i].Stub, smoke[i].Frame, x + smoke[i].X, y + smoke[i].Y, window, smoke[i].Art);
    }
}

/*
**	Draws a component tower's wall ends, its connectors to other towers and gates, its turret and, while the house has
**	power, its door lamp (frames: scripts/ts_pack_ctwr_hd.py).
*/
void BuildingClass::TF_Draw_Tower(int x, int y, WindowNumberType window) const
{
    if (!TF_Is_Wall_Tower(Class->Type)) {
        return;
    }
    static const FacingType sides[4] = {FACING_N, FACING_E, FACING_S, FACING_W};
    static char const* const LAYER = "TSCTWRX";
    void const* body = Get_Image_Data();
    int damaged = TF_Shows_Damage() ? 1 : 0;
    int kind[4];
    int link[4];
    bool gate_end[4];
    CELL cell = (CELL)(Coord_Cell(Coord) + *Class->Occupy_List());
    for (int i = 0; i < 4; i++) {
        CELL adj = Adjacent_Cell(cell, sides[i]);
        bool on_map = Map.In_Radar(adj);
        kind[i] = on_map ? Wall_Kind(Map[adj].Overlay) : -1;
        gate_end[i] = on_map && Map[adj].Has_Gate_Along(i == 1 || i == 3);
        link[i] = -1;
        BuildingClass const* other = on_map ? Map[adj].Cell_Building() : NULL;
        if (other != NULL && other != this && other->Strength > 0 && TF_Is_Wall_Tower(other->Class->Type)
            && other->BState != BSTATE_CONSTRUCTION && other->Mission != MISSION_DECONSTRUCTION) {
            link[i] = other->TF_Shows_Damage() ? 1 : 0;
        }
    }

    if (kind[0] >= 0) {
        TF_Draw_Layer(body, 14 + kind[0] * 2 + damaged, x, y, window, LAYER);
    }
    for (int i = 0; i < 4; i++) {
        if (link[i] >= 0) {
            TF_Draw_Layer(body, 26 + i * 4 + damaged * 2 + link[i], x, y, window, LAYER);
        } else if (gate_end[i]) {
            TF_Draw_Layer(body, 42 + i * 2 + damaged, x, y, window, LAYER);
        } else if (kind[i] >= 0) {
            TF_Draw_Layer(body, i * 2 + damaged, x, y, window, LAYER);
        }
    }
    if (kind[2] >= 0) {
        TF_Draw_Layer(body, 8 + kind[2] * 2 + damaged, x, y, window, LAYER);
    }

    char const* turret = (*this == STRUCT_TSVULC)   ? "TSVULCT"
                         : (*this == STRUCT_TSROCK) ? "TSROCKT"
                         : (*this == STRUCT_TSCSAM) ? "TSCSAMT"
                                                    : NULL;
    if (turret != NULL) {
        TF_Draw_Layer(body, Shape_Number(), x, y, window, turret);
    }
    if (TF_Has_Power()) {
        TF_Draw_Layer(body, 20 + 1 + (Frame / 4) % 5, x, y, window, LAYER);
    }
}

/*
**	Draws the end of a wall running into each end of a gate, or its part of a finished tower's connector. A north-south
**	gate carries its north end under each gate frame (frames: scripts/ts_pack_gates.py).
*/
void BuildingClass::TF_Draw_Gate(int x, int y, WindowNumberType window) const
{
    TFGateInfo const* gate = TF_Gate_Info(Class->Type);
    if (gate == NULL) {
        return;
    }
    char wall_layer[16];
    char tower_layer[16];
    snprintf(wall_layer, sizeof(wall_layer), "%sX", Class->IniName);
    snprintf(tower_layer, sizeof(tower_layer), "%sL", Class->IniName);
    void const* body = Get_Image_Data();
    int damaged = TF_Shows_Damage() ? 1 : 0;
    int frames = 2 * gate->Stages + 2 * gate->IdleFrames;
    CELL origin = Coord_Cell(Coord);
    CELL ends[2] = {gate->Horizontal ? Adjacent_Cell(origin, FACING_W) : Adjacent_Cell(origin, FACING_N),
                    gate->Horizontal ? (CELL)(origin + 3) : (CELL)(origin + 3 * MAP_CELL_W)};
    for (int e = 0; e < 2; e++) {
        if (!Map.In_Radar(ends[e])) {
            continue;
        }
        BuildingClass const* tower = Map[ends[e]].Cell_Building();
        if (tower != NULL && tower->Strength > 0 && TF_Is_Wall_Tower(tower->Class->Type)
            && tower->BState != BSTATE_CONSTRUCTION) {
            int tower_damaged = tower->TF_Shows_Damage() ? 1 : 0;
            if (gate->Horizontal) {
                TF_Draw_Layer(body, e * 2 + tower_damaged, x, y, window, tower_layer);
            } else if (e == 0) {
                TF_Draw_Layer(body, tower_damaged * frames + Shape_Number(), x, y, window, tower_layer);
            }
            continue;
        }
        int kind = Wall_Kind(Map[ends[e]].Overlay);
        if (kind < 0) {
            continue;
        }
        int frame = gate->Horizontal ? (kind * 4 + e * 2 + damaged)
                                     : (e == 0 ? 6 + kind * frames + Shape_Number() : kind * 2 + damaged);
        TF_Draw_Layer(body, frame, x, y, window, wall_layer);
    }
}

/*
**	Draws a TS war factory's under-door floor while unloading, the hangar's near face, its door frame in front of a
**	vehicle in the bay, then the shutter.
*/
void BuildingClass::TF_Draw_TS_War_Factory(int x, int y, WindowNumberType window) const
{
    if (!Is_TS_War_Factory() || Strength <= 1) {
        return;
    }
    struct BayArt
    {
        char const* Name;
        void const* UnderDoor;
        void const* FrontOpen;
        void const* Front;
        void const* DoorFrame;
        void const* Shutter;
    };
    BayArt art = {"TSWEAP",
                  Class->TsWeapUnderDoor,
                  Class->TsWeapFrontOpen,
                  Class->TsWeapFront,
                  Class->TsWeapDoorFrame,
                  Class->TsWeapShutter};
    if (*this == STRUCT_TSNWEAP) {
        art = {"TSNWEAP",
               Class->TsNweapUnderDoor,
               Class->TsNweapFrontOpen,
               Class->TsNweapFront,
               Class->TsNweapDoorFrame,
               Class->TsNweapShutter};
    } else if (*this == STRUCT_TSDWEAP) {
        art = {"TSDWEAP",
               Class->TsDweapUnderDoor,
               Class->TsDweapFrontOpen,
               Class->TsDweapFront,
               Class->TsDweapDoorFrame,
               Class->TsDweapShutter};
    }

    char layer[16];
    int damaged = TF_Shows_Damage() ? 1 : 0;
    if (Mission == MISSION_UNLOAD) {
        snprintf(layer, sizeof(layer), "%sUD", art.Name);
        TF_Draw_Layer(art.UnderDoor, damaged, x, y, window, layer);
        snprintf(layer, sizeof(layer), "%sNU", art.Name);
        TF_Draw_Layer(art.FrontOpen, Shape_Number(), x, y, window, layer);
    } else {
        snprintf(layer, sizeof(layer), "%sNF", art.Name);
        TF_Draw_Layer(art.Front, Shape_Number(), x, y, window, layer);
    }
    snprintf(layer, sizeof(layer), "%sNP", art.Name);
    TF_Draw_Layer(art.DoorFrame, Shape_Number(), x, y, window, layer);
    snprintf(layer, sizeof(layer), "%sDR", art.Name);
    int stage = Bound((int)Door_Stage(), 0, TS_Door_Stages() - 1);
    TF_Draw_Layer(art.Shutter, stage + damaged * TS_Door_Stages(), x, y, window, layer);
}

/*
**	Shows the owner a selected building's rally line, ending in its faction's emblem (CFE Patch Redux port).
*/
void BuildingClass::TF_Draw_Rally_Line(WindowNumberType window) const
{
    if (!Can_Have_Rally_Point() || !Is_Selected_By_Player(House) || !RallyPoint || !Target_Legal(RallyPoint)) {
        return;
    }
    int startX, startY, endX, endY;
    Map.Coord_To_Pixel(Center_Coord(), startX, startY);
    Map.Coord_To_Pixel(As_Coord(RallyPoint), endX, endY);
    if (window != WINDOW_VIRTUAL) {
        CC_Draw_Line(startX, startY, endX, endY, LTGREEN, 1, window);
        return;
    }

    int acrossX = endX - startX;
    int acrossY = endY - startY;
    int dots = (int)(sqrtf((float)(acrossX * acrossX + acrossY * acrossY)) / 10.0f);
    for (int i = 0; i < dots; i++) {
        if (Rally_Dot_Skipped(i, dots)) {
            continue;
        }
        int dotX = startX + (int)((float)i * ((float)acrossX / (float)dots));
        int dotY = startY + (int)((float)i * ((float)acrossY / (float)dots));
        DLL_Draw_Intercept(
            0, dotX, dotY, 4, 4, SHAPE_WIN_REL | SHAPE_CENTER, this, DIR_N, 0x0100, "DOTSML", HOUSE_NONE);
    }

    // The TS sides come first: the countries they play as would get the Allied emblem.
    HousesType owner = Owner();
    HousesType act = House->ActLike;
    char const* emblem = "DOTALLY";
    if (Is_TS_GDI(owner) || Is_TS_GDI(act)) {
        emblem = "DOTTSGDI";
    } else if (Is_TS_Nod(owner) || Is_TS_Nod(act)) {
        emblem = "DOTTSNOD";
    } else if (owner == HOUSE_GOOD || act == HOUSE_GOOD) {
        emblem = "DOTGDI";
    } else if (owner == HOUSE_BAD || act == HOUSE_BAD) {
        emblem = "DOTNOD";
    } else if (owner == HOUSE_USSR || owner == HOUSE_UKRAINE || act == HOUSE_USSR || act == HOUSE_UKRAINE) {
        emblem = "DOTUSSR";
    }
    DLL_Draw_Intercept(0, endX, endY, 8, 8, SHAPE_WIN_REL | SHAPE_CENTER, this, DIR_N, 0x0100, emblem, HOUSE_NONE);
}
