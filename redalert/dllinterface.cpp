//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection

/*
** DLLInterfac.cpp
**
**	This is where we implement the API expected by the Instance Server.
**
** The Instance Server will pass in requests for loading and starting maps, control input from players,
** and requests for game simulation and rendering states.
**
**
*/

#include <string>
#include <vector>
#include <set>
#include <cstdio>

#include "function.h"
#include "tsweap_exit_seats.inc"
#include <stdarg.h>
#include <math.h>
#include <tlhelp32.h>
#include "keyframe.h"
#include "utracker.h"
#include "carry.h"
#include "externs.h"
#include "dllinterface.h"
#include "gadget.h"
#include "defines.h" // VOC_COUNT, VOX_COUNT
#include "sidebarglyphx.h"
#include "common/irandom.h"

#include <chrono>

/*
** Externs
*/
extern int DLL_Startup(const char* command_line);
extern void Reallocate_Big_Shape_Buffer(void);
extern bool ProgEndCalled;
extern int Write_PCX_File(char* name, GraphicViewPortClass& pic, unsigned char* palette);
extern void Color_Cycle(void);

bool Debug_Write_Shape_Type(const ObjectTypeClass* type, int shapenum);
bool Debug_Write_Shape(const char* file_name,
                       void const* shapefile,
                       int shapenum,
                       int flags = 0,
                       void const* ghostdata = NULL);

typedef void(__cdecl* CNC_Event_Callback_Type)(const EventCallbackStruct& event);
typedef unsigned __int64 uint64;
typedef __int64 int64;

/*
** Audio defines
**
**
**
**
**
*/
// From RedAlert\Audio.cpp
typedef enum
{
    IN_NOVAR, // No variation or alterations allowed.
    IN_VAR    // Infantry variance response modification.
} ContextType;

extern struct SoundEffectNameStruct
{
    char const* Name;  // Digitized voice file name.
    int Priority;      // Playback priority of this sample.
    ContextType Where; // In what game context does this sample exist.
} SoundEffectName[VOC_COUNT];

// From RedAlert\Audio.cpp
extern char const* Speech[VOX_COUNT];
// Tiberian Factions mod — TD EVA side-conditional table. Filled by
// Init_SpeechTD (audio.cpp). NULL slots fall back to Speech[].
extern char const* SpeechTD[VOX_COUNT];
extern void Init_SpeechTD(void);
#include "tf_ts_maps.h"
#include "tf_garrison.h"
#include "tf_eva_mailbox.h"
#include "tf_campaigns.h"
#include "tf_asset_pack.h"
#include "tf_range_rings.h"
#include "tf_ring_line_art.h"
#include "tf_see_through.h"
#include "tf_launcher.h"
#include "tf_encyclopedia.h"
#include "tf_settings.h"
#include "tf_sidebar_theme.h"
#include "tf_radar_cabal.h"
#include "tf_megamap.h"
#include "tf_music.h"
#include "tf_grid.h"
#include "tf_coop.h"
#include "tf_lobby_layout.h"
// Tiberian Sun GDI's EVA (audio.cpp Init_SpeechTS). A NULL slot is silence.
extern char const* SpeechTS[VOX_COUNT];
extern void Init_SpeechTS(void);
// Tiberian Sun Nod's CABAL (audio.cpp Init_SpeechCABAL): SpeechTS[]'s lines in CABAL's voice.
extern char const* SpeechCABAL[VOX_COUNT];
extern void Init_SpeechCABAL(void);
// RA-voice renames for stub-silenced launcher lines (audio.cpp Init_SpeechRAO).
extern char const* SpeechRAO[VOX_COUNT];
extern void Init_SpeechRAO(void);

/*
** Misc defines
**
**
**
**
**
*/
#define GAME_TO_PLAY      Session.Type
#define MULTIPLAYER_COUNT Session.Players.Count()
#define KEYBOARD          Keyboard

#define RANDOM_START_POSITION 0x7f

#define KILL_PLAYER_ON_DISCONNECT 1

/*
**  DLL Interface
**
**
**
**
**
*/
extern "C" __declspec(dllexport) unsigned int __cdecl CNC_Version(unsigned int version_in);
extern "C" __declspec(dllexport) void __cdecl CNC_Init(const char* command_line,
                                                       CNC_Event_Callback_Type event_callback);
extern "C" __declspec(dllexport) void __cdecl CNC_Config(const CNCRulesDataStruct& rules);
extern "C" __declspec(dllexport) void __cdecl CNC_Add_Mod_Path(const char* mod_path);
extern "C" __declspec(dllexport) bool __cdecl CNC_Get_Visible_Page(unsigned char* buffer_in,
                                                                   unsigned int& width,
                                                                   unsigned int& height);
extern "C" __declspec(dllexport) bool __cdecl CNC_Get_Palette(unsigned char (&palette_in)[256][3]);
extern "C" __declspec(dllexport) bool __cdecl CNC_Start_Instance(int scenario_index,
                                                                 int build_level,
                                                                 const char* faction,
                                                                 const char* game_type,
                                                                 const char* content_directory,
                                                                 int sabotaged_structure,
                                                                 const char* override_map_name);
extern "C" __declspec(dllexport) bool __cdecl CNC_Start_Instance_Variation(int scenario_index,
                                                                           int scenario_variation,
                                                                           int scenario_direction,
                                                                           int build_level,
                                                                           const char* faction,
                                                                           const char* game_type,
                                                                           const char* content_directory,
                                                                           int sabotaged_structure,
                                                                           const char* override_map_name);
extern "C" __declspec(dllexport) bool __cdecl CNC_Start_Custom_Instance(const char* content_directory,
                                                                        const char* directory_path,
                                                                        const char* scenario_name,
                                                                        int build_level,
                                                                        bool multiplayer);
extern "C" __declspec(dllexport) bool __cdecl CNC_Advance_Instance(uint64 player_id);
extern "C" __declspec(dllexport) bool __cdecl CNC_Get_Game_State(GameStateRequestEnum state_type,
                                                                 uint64 player_id,
                                                                 unsigned char* buffer_in,
                                                                 unsigned int buffer_size);
extern "C" __declspec(dllexport) bool __cdecl CNC_Read_INI(int scenario_index,
                                                           int scenario_variation,
                                                           int scenario_direction,
                                                           const char* content_directory,
                                                           const char* override_map_name,
                                                           char* ini_buffer,
                                                           int _ini_buffer_size);
extern "C" __declspec(dllexport) void __cdecl CNC_Set_Home_Cell(int x, int y, uint64 player_id);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Game_Request(GameRequestEnum request_type);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Game_Settings_Request(int health_bar_display_mode,
                                                                               int resource_bar_display_mode);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Input(InputRequestEnum mouse_event,
                                                               unsigned char special_key_flags,
                                                               uint64 player_id,
                                                               int x1,
                                                               int y1,
                                                               int x2,
                                                               int y2);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Structure_Request(StructureRequestEnum request_type,
                                                                           uint64 player_id,
                                                                           int object_id);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Unit_Request(UnitRequestEnum request_type, uint64 player_id);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Sidebar_Request(SidebarRequestEnum request_type,
                                                                         uint64 player_id,
                                                                         int buildable_type,
                                                                         int buildable_id,
                                                                         short cell_x,
                                                                         short cell_y);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_SuperWeapon_Request(SuperWeaponRequestEnum request_type,
                                                                             uint64 player_id,
                                                                             int buildable_type,
                                                                             int buildable_id,
                                                                             int x1,
                                                                             int y1);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_ControlGroup_Request(ControlGroupRequestEnum request_type,
                                                                              uint64 player_id,
                                                                              unsigned char control_group_index);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Debug_Request(DebugRequestEnum debug_request_type,
                                                                       uint64 player_id,
                                                                       const char* object_name,
                                                                       int x,
                                                                       int y,
                                                                       bool unshroud,
                                                                       bool enemy);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Beacon_Request(BeaconRequestEnum beacon_request_type,
                                                                        uint64 player_id,
                                                                        int pixel_x,
                                                                        int pixel_y);
extern "C" __declspec(dllexport) bool __cdecl CNC_Set_Multiplayer_Data(int scenario_index,
                                                                       CNCMultiplayerOptionsStruct& game_options,
                                                                       int num_players,
                                                                       CNCPlayerInfoStruct* player_list,
                                                                       int max_players);
extern "C" __declspec(dllexport) bool __cdecl CNC_Clear_Object_Selection(uint64 player_id);
extern "C" __declspec(dllexport) bool __cdecl CNC_Select_Object(uint64 player_id,
                                                                int object_type_id,
                                                                int object_to_select_id);
extern "C" __declspec(dllexport) bool __cdecl CNC_Save_Load(bool save,
                                                            const char* file_path_and_name,
                                                            const char* game_type);
extern "C" __declspec(dllexport) void __cdecl CNC_Set_Difficulty(int difficulty);
extern "C" __declspec(dllexport) void __cdecl CNC_Restore_Carryover_Objects(const CarryoverObjectStruct* objects);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Player_Switch_To_AI(uint64 player_id);
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Human_Team_Wins(uint64 player_id);
extern "C" __declspec(dllexport) void __cdecl CNC_Start_Mission_Timer(int time);
extern "C" __declspec(dllexport) bool __cdecl CNC_Get_Start_Game_Info(uint64 player_id,
                                                                      int& start_location_waypoint_index);

/*
** Class to implement the interface, and contain additional game state required by the conversion from peer/peer to
*client/server
**
**
**
**
**
*/
class DLLExportClass
{
public:
    static void Init(void);
    static void Shutdown(void);
    static void Config(const CNCRulesDataStruct& rules);
    static void Add_Mod_Path(const char* mod_path);
    static void Set_Home_Cell(int x, int y, uint64 player_id);
    static void Set_Content_Directory(const char* dir);

    static bool Get_Layer_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size);
    static bool Get_Sidebar_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size);
    static bool Start_Construction(uint64 player_id, int buildable_type, int buildable_id);
    static bool Hold_Construction(uint64 player_id, int buildable_type, int buildable_id);
    static bool Cancel_Construction(uint64 player_id, int buildable_type, int buildable_id);
    static bool Start_Placement(uint64 player_id, int buildable_type, int buildable_id);
    static BuildingClass* Get_Pending_Placement_Object(uint64 player_id, int buildable_type, int buildable_id);
    static bool Get_Placement_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size);
    static void Convert_Type(const ObjectClass* object, CNCObjectStruct& object_out);
    static void Add_Sensor_Ghosts(ObjectClass const* object, unsigned int buffer_size);
    static void Add_Cloaked_Ground_Art(ObjectClass const* object, unsigned int buffer_size); // TF: cloaked bibs online
    static void Gather_Range_Rings(void);                                                    // TF: range rings
    static void Add_Range_Ring(ObjectClass const* object, unsigned int buffer_size);         // TF: range rings
    static void Take_Ring_Cursor(int state);                                                 // TF: range rings
    static bool Add_Ring_Piece(ObjectClass const* carrier,
                               int ring,
                               int x,
                               int y,
                               int vx,
                               int vy,
                               unsigned int buffer_size); // TF: range rings
    static bool Add_Ring_Run(ObjectClass const* carrier,
                             int ring,
                             int& x,
                             int& y,
                             int sx,
                             int sy,
                             int count,
                             int longest,
                             unsigned int buffer_size);                                           // TF: range rings
    static void Add_Ring_Outline(ObjectClass const* carrier, int ring, unsigned int buffer_size); // TF: range rings
    static void Add_Power_Off_Sign(ObjectClass const* object, unsigned int buffer_size);     // TF: power button
    static bool Add_Owner_Overlay(ObjectClass const* object,
                                  char const* shape,
                                  int frame,
                                  int x,
                                  int y,
                                  int size,
                                  HousesType colour,
                                  HousesType owner,
                                  unsigned int sort,
                                  unsigned int buffer_size); // TF: range rings and the power-off sign
    static void DLL_Draw_Intercept(int shape_number,
                                   int x,
                                   int y,
                                   int width,
                                   int height,
                                   int flags,
                                   const ObjectClass* object,
                                   DirType rotation,
                                   long scale,
                                   const char* shape_file_name = NULL,
                                   char override_owner = HOUSE_NONE);
    static void DLL_Draw_Pip_Intercept(const ObjectClass* object, int pip);
    // TF: line drawing, ported from TD's DLL: the launcher reads CNCObjectStruct's Lines[] for RA too. Beam
    // weapons such as the Obelisk's laser draw through it.
    static void DLL_Draw_Line_Intercept(int x, int y, int x1, int y1, unsigned char color, int frame);
    static bool Place(uint64 player_id, int buildable_type, int buildable_id, short cell_x, short cell_y);
    static bool Cancel_Placement(uint64 player_id, int buildable_type, int buildable_id);
    static bool Place_Super_Weapon(uint64 player_id, int buildable_type, int buildable_id, int x, int y);
    static bool Create_Control_Group(unsigned char control_group_index);
    static bool Add_To_Control_Group(unsigned char control_group_index);
    static bool Toggle_Control_Group_Selection(unsigned char control_group_index);
    static bool
    Construction_Action(SidebarRequestEnum construction_action, uint64 player_id, int buildable_type, int buildable_id);
    static bool MP_Construction_Action(SidebarRequestEnum construction_action,
                                       uint64 player_id,
                                       int buildable_type,
                                       int buildable_id);
    static bool
    Passes_Proximity_Check(CELL cell_in, BuildingTypeClass* placement_type, unsigned char* placement_distance);
    static void Calculate_Start_Positions(void);
    static void Computer_Message(bool last_player_taunt);

    static void Repair_Mode(uint64 player_id);
    static void Repair(uint64 player_id, int object_id);
    static void Sell_Mode(uint64 player_id);
    static void Sell(uint64 player_id, int object_id);
    static void Repair_Sell_Cancel(uint64 player_id);

    static void Scatter_Selected(uint64 player_id);
    static void Select_Next_Unit(uint64 player_id);
    static void Select_Previous_Unit(uint64 player_id);
    static void Selected_Guard_Mode(uint64 player_id);
    static void Selected_Stop(uint64 player_id);
    static void Team_Units_Formation_Toggle_On(uint64 player_id);
    static void Units_Queued_Movement_Toggle(uint64 player_id, bool toggle);

    static void Cell_Class_Draw_It(CNCDynamicMapStruct* dynamic_map,
                                   int& entry_index,
                                   CellClass* cell_ptr,
                                   int xpixel,
                                   int ypixel,
                                   bool debug_output);
    static bool Get_Dynamic_Map_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size);
    static bool Get_Shroud_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size);
    static bool Get_Occupier_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size);
    static bool Get_Player_Info_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size);

    static void Set_Event_Callback(CNC_Event_Callback_Type event_callback)
    {
        EventCallback = event_callback;
    }
    static void Debug_Spawn_Unit(const char* object_name, int x, int y, bool enemy = false);
    static void Debug_Spawn_All(int x, int y);
    static bool Try_Debug_Spawn_Unlimbo(TechnoClass* techno, int& cell_x, int& cell_y);
    static void Debug_Kill_Unit(int x, int y);
    static void Debug_Heal_Unit(int x, int y);

    static void On_Play_Movie(const char* movie_name, ThemeType theme, bool immediate);
    static void On_Display_Briefing_Text();

    static void On_Sound_Effect(const HouseClass* player_ptr,
                                int sound_effect_index,
                                const char* extension,
                                int variation,
                                COORDINATE coord);
    static void On_Speech(const HouseClass* player_ptr, int speech_index);
    static void On_Message(const HouseClass* player_ptr,
                           const char* message,
                           float timeout_seconds,
                           EventCallbackMessageEnum message_type,
                           int64 message_id);
    static void On_Update_Map_Cell(int cell_x, int cell_y, const char* template_type_name);
    static void On_Special_Weapon_Targetting(const HouseClass* player_ptr, SpecialWeaponType weapon_type);
    static void On_Ping(const HouseClass* player_ptr, COORDINATE coord);

    static void On_Game_Over(uint64 glyphx_player_id, bool player_wins);
    static void On_Multiplayer_Game_Over(int coop_humans_win = -1); // TF: co-op outcome
    static void On_Coop_Game_Over(bool humans_win);                 // TF: co-op game over

    static void On_Debug_Output(const char* debug_text);

    static void
    On_Achievement(const HouseClass* player_ptr, const char* achievement_type, const char* achievement_reason);

    static void On_Center_Camera(const HouseClass* player_ptr, int coord_x, int coord_y);

    static void Glyphx_Queue_AI();

    static void Store_Carryover_Objects();

    static void Force_Human_Team_Wins(uint64 quitting_player_id);

    /*
    ** Player context switching for input/output
    */
    static bool Set_Player_Context(uint64 glyphx_player, bool force = false);
    static void Reset_Player_Context(void);
    static void Adjust_Internal_View(bool force_ignore_view_constraints = false);
    static void Logic_Switch_Player_Context(ObjectClass* object);
    static void Logic_Switch_Player_Context(HouseClass* house);
    static void Refresh_Player_Control_Flags(void);
    static __int64 Get_GlyphX_Player_ID(const HouseClass* house);

    static void Recalculate_Placement_Distances();

    static void Reset_Sidebars(void);

    static SidebarGlyphxClass* Get_Current_Context_Sidebar(HouseClass* player_ptr = NULL);

    static uint64 GlyphxPlayerIDs[MAX_PLAYERS];

    static const void* Get_Shadow_Shapes(void)
    {
        return Map.ShadowShapes;
    }
    static const unsigned char* Get_Shadow_Trans(void)
    {
        return &Map.ShadowTrans[0];
    }

    static bool Legacy_Render_Enabled(void);

    static bool Get_Input_Key_State(KeyNumType key);

    static void Set_Special_Key_Flags(unsigned char special_key_flags);
    static void Clear_Special_Key_Flags();

    static bool Load(Straw& file);
    static bool Save(Pipe& file);
    static void Code_Pointers(void);
    static void Decode_Pointers(void);

    static bool Get_Game_Over()
    {
        return GameOver;
    }

private:
    static void Calculate_Single_Player_Score(EventCallbackStruct&);

    static int RA_Calculate_Leadership(HousesType player_house, int units_lost, int buildings_lost);
    static int RA_Calculate_Economy(long available_money,
                                    int stolen_buildings_credits,
                                    unsigned harvested_credits,
                                    long initial_credits);
    static int RA_Calculate_Score(int uspoints, int leadership, int economy);

    static void Convert_Action_Type(ActionType type, ObjectClass* object, TARGET target, DllActionTypeEnum& dll_type);
    static void Convert_Special_Weapon_Type(SpecialWeaponType weapon_type,
                                            DllSuperweaponTypeEnum& dll_weapon_type,
                                            char* weapon_name);
    static void Fill_Sidebar_Entry_From_Special_Weapon(CNCSidebarEntryStruct& sidebar_entry_out,
                                                       SuperClass*& super_weapon_out,
                                                       SpecialWeaponType weapon_type);

    static void Calculate_Placement_Distances(BuildingTypeClass* placement_type, unsigned char* placement_distance);

    static int CurrentDrawCount;
    static int TotalObjectCount;
    static int SortOrder;
    static int ExportLayer;

    static CNCObjectListStruct* ObjectList;

    static CNC_Event_Callback_Type EventCallback;

    static int CurrentLocalPlayerIndex;

    static bool GameOver;

    static std::set<int64> MessagesSent;

    /*
    ** Pseudo sidebars for players in multiplayer
    */
    static SidebarGlyphxClass MultiplayerSidebars[MAX_PLAYERS];

    static CELL MultiplayerStartPositions[MAX_PLAYERS];

    static BuildingTypeClass* PlacementType[MAX_PLAYERS];

    static unsigned char PlacementDistance[MAX_PLAYERS][MAP_CELL_TOTAL];

    static unsigned char SpecialKeyFlags[MAX_PLAYERS];

    /*
    ** Mod directories
    */
    static DynamicVectorClass<char*> ModSearchPaths;
};

/*
** DLLExportClass static data
**
**
**
**
**
*/
int DLLExportClass::CurrentDrawCount = 0;
int DLLExportClass::TotalObjectCount = 0;
int DLLExportClass::SortOrder = 0;
int DLLExportClass::ExportLayer = 0;
CNCObjectListStruct* DLLExportClass::ObjectList = NULL;
SidebarGlyphxClass DLLExportClass::MultiplayerSidebars[MAX_PLAYERS];
uint64 DLLExportClass::GlyphxPlayerIDs[MAX_PLAYERS] = {0xffffffffl};
int DLLExportClass::CurrentLocalPlayerIndex = -1;
CELL DLLExportClass::MultiplayerStartPositions[MAX_PLAYERS];
BuildingTypeClass* DLLExportClass::PlacementType[MAX_PLAYERS];
unsigned char DLLExportClass::PlacementDistance[MAX_PLAYERS][MAP_CELL_TOTAL];
unsigned char DLLExportClass::SpecialKeyFlags[MAX_PLAYERS] = {0U};
DynamicVectorClass<char*> DLLExportClass::ModSearchPaths;
std::set<int64> DLLExportClass::MessagesSent;
bool DLLExportClass::GameOver = false;

/*
** Global variables
**
**
**
**
**
*/
int DLLForceMouseX = 0;
int DLLForceMouseY = 0;

CNC_Event_Callback_Type DLLExportClass::EventCallback = NULL;

// Needed to accomodate Glyphx client sidebar. ST - 4/12/2019 5:29PM
int GlyphXClientSidebarWidthInLeptons = 0;

bool MPlayerIsHuman[MAX_PLAYERS];
int MPlayerTeamIDs[MAX_PLAYERS];
int MPlayerStartLocations[MAX_PLAYERS];

#if TF_DEV_BUILD
// Shared AI diagnostic log handle (defined with C++ linkage in house.cpp). Declared at
// file scope so references from the extern "C" export functions below resolve to the
// C++ symbol rather than picking up C linkage from the enclosing linkage-specification.
extern FILE* TF_AI_Diag_File(void);
#endif

// Human players in this match, set by CNC_Set_Multiplayer_Data. The ambiguity resolver sizes the lobby array
// by it and finds the array's base by it, as human records precede the AI ones.
int TF_HumanPlayerCount = 1;

// Lobby AI slot n (from "AIPLAYERn") per multiplayer house, index house - HOUSE_MULTI1, 0 = none. Captured in
// GlyphX_Assign_Houses before IniName becomes "Computer"; the per-slot difficulty keys off it.
static int TF_AILobbySlotByHouse[MAX_PLAYERS];

// Per-slot lobby AI difficulty: ClientG's AIPLAYERn records (tf_lobby_layout.h), one per AI slot.
#define TF_LOBBY_MAX_AI_SLOTS 16

// Bit n set = this lobby has an AI named AIPLAYERn; the client's AI numbering runs on across lobbies. Captured
// at CNC_Set_Multiplayer_Data; anchors the lobby scan.
static unsigned TF_LobbyAIRosterMask = 0;

// Lobby colour per AI slot for the CURRENT match, captured alongside the roster mask.
// -1 = unknown, in which case the scan falls back to a plain range check.
static int TF_LobbyAIColorBySlot[TF_LOBBY_MAX_AI_SLOTS + 1];

// Lobby country per AI slot for the current match, taken before the Spain/Greece hijack rewrites it, to check
// against the record's +0x54. -1 = unknown, which skips that gate.
static int TF_LobbyAIHouseBySlot[TF_LOBBY_MAX_AI_SLOTS + 1];

// Bit c set = a human in this lobby plays colour c; lets the scan step over a human's record between AIs.
static unsigned TF_LobbyHumanColorMask = 0;

#if TF_DEV_BUILD
// Which call site invoked the forensic scan: 0 = CNC_Set_Difficulty (the shipped
// scan site, post-consolidation), 1 = CNC_Set_Multiplayer_Data (earlier in the
// match-start sequence; DontCryJustDie's scan site). Printed in the scan log so the
// ambiguity present at each site can be compared directly.
static int TF_LobbyProbeTag = 0;
static int TF_Read_Lobby_AI_Difficulties(int* diff_by_slot); // fwd decl for the early probe
#endif

// Deferred re-scan state: the match-start read can land while the client rebuilds its records, so a failed
// read is retried (TF_Lobby_Difficulty_Retry, docs/lobby-difficulty-ram-spike.md).
#define TF_LOBBY_RETRY_ATTEMPTS 4
#define TF_LOBBY_RETRY_FRAME_GAP 90
static DiffType TFLobbyGlobalDiff = DIFF_HARD;
static int TFLobbyRetriesLeft = 0;
static long TFLobbyRetryFrame = 0;
static int TFLobbyPrevSlots[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
static int TFLobbyPrevRead = 0;
static void TF_Lobby_Scan_Wait(void);

bool MPSuperWeaponDisable = false;
bool ShareAllyVisibility = true;
bool UseGlyphXStartLocations = true;

SpecialClass* SpecialBackup = NULL;

int GetRandSeed()
{
#if 0
    using namespace std::chrono;
    time_point<system_clock> time_since_epoch = system_clock::now();
    auto microseconds_since_epoch = floor<std::chrono::microseconds>(time_since_epoch);

    return abs(static_cast<int>(microseconds_since_epoch.time_since_epoch().count()));
#endif
    // for mingw compatility
    return GetTickCount();
}

void Play_Movie_GlyphX(const char* movie_name, ThemeType theme, bool immediate = false)
{
    if ((movie_name[0] == 'x' || movie_name[0] == 'X') && movie_name[1] == 0) {
        return;
    }

    DLLExportClass::On_Play_Movie(movie_name, theme, immediate);
}

void Display_Briefing_Text_GlyphX()
{
    DLLExportClass::On_Display_Briefing_Text();
}

// Plays a sound for one player's launcher, whichever player the game loop runs as.
void TF_Sound_Effect_For(HouseClass const* player, VocType voc, COORDINATE coord)
{
    if (voc != VOC_NONE) {
        DLLExportClass::On_Sound_Effect(player, (int)voc, "", 0, coord);
    }
}

void On_Sound_Effect(int sound_index, int variation, COORDINATE coord, int house)
{
    int voc = sound_index;
    if (voc == VOC_NONE) {
        return;
    }

// Borrowed from RedAlert\AUDIO.CPP Sound_Effect()
//
#if 1
    /*
    **	Fetch a pointer to the sound effect data. Modify the sound as appropriate and desired.
    */
    char const* ext = ""; // ".AUD";
    if (SoundEffectName[voc].Where == IN_VAR) {

        /*
        **	If there is no forced  house, then use the current player
        **	act like house.
        */
        if (house == HOUSE_NONE) {
            house = PlayerPtr->ActLike;
        }

        /*
        **	Change the extension based on the variation and house accent requested.
        */
        if (((1 << house) & HOUSEF_ALLIES) != 0 || Is_TS_Era(house)) {

            /*
            **	For infantry, use a variation on the response. For vehicles, always
            **	use the vehicle response table.
            */
            if (variation < 0) {
                if (ABS(variation) % 2) {
                    ext = ".V00";
                } else {
                    ext = ".V02";
                }
            } else {
                if (variation % 2) {
                    ext = ".V01";
                } else {
                    ext = ".V03";
                }
            }
        } else {
            if (variation < 0) {
                if (ABS(variation) % 2) {
                    ext = ".R00";
                } else {
                    ext = ".R02";
                }
            } else {
                if (variation % 2) {
                    ext = ".R01";
                } else {
                    ext = ".R03";
                }
            }
        }
    }
#endif
    // END MBL

    DLLExportClass::On_Sound_Effect(PlayerPtr, sound_index, ext, variation, coord);

#if 0
	int voc = sound_index;
	if (voc == VOC_NONE)
	{
		return;
	}

	// Borrowed from AUDIO.CPP Sound_Effect()
	//
	char const * ext = ""; // ".AUD";
#ifdef TIBERIAN_DAWN
	if (Special.IsJuvenile && SoundEffectName[voc].Where == IN_JUV) {
		ext = ".JUV";
	} else {
#endif
		if (SoundEffectName[voc].Where == IN_VAR) {
			/*
			**	For infantry, use a variation on the response. For vehicles, always
			**	use the vehicle response table.
			*/
			if (variation < 0) {
				if (ABS(variation) % 2) {
					ext = ".V00";
				} else {
					ext = ".V02";
				}
			} else {
				if (variation % 2) {
					ext = ".V01";
				} else {
					ext = ".V03";
				}
			}
		}
#ifdef TIBERIAN_DAWN
	}
#endif
	// END MBL 

	DLLExportClass::On_Sound_Effect(PlayerPtr, sound_index, ext, variation, coord);
#endif
}

void On_Speech(int speech_index, HouseClass* house)
{
    if (house == NULL) {
        DLLExportClass::On_Speech(PlayerPtr, speech_index);
    } else {
        DLLExportClass::On_Speech(house, speech_index);
    }
}

void On_Message(const char* message, float timeout_seconds, int64 id)
{
    DLLExportClass::On_Message(PlayerPtr, message, timeout_seconds, MESSAGE_TYPE_DIRECT, id);
}

void On_Update_Map_Cell(int cell_x, int cell_y, const char* template_type_name)
{
    DLLExportClass::On_Update_Map_Cell(cell_x, cell_y, template_type_name);
}

void On_Special_Weapon_Targetting(const HouseClass* player_ptr, SpecialWeaponType weapon_type)
{
    DLLExportClass::On_Special_Weapon_Targetting(player_ptr, weapon_type);
}

void On_Ping(const HouseClass* player_ptr, COORDINATE coord)
{
    DLLExportClass::On_Ping(player_ptr, coord);
}

void On_Defeated_Message(const char* message, float timeout_seconds)
{
    DLLExportClass::On_Message(PlayerPtr, message, timeout_seconds, MESSAGE_TYPE_PLAYER_DEFEATED, -1);
}

void GlyphX_Debug_Print(const char* debug_text)
{
    DLLExportClass::On_Debug_Output(debug_text);
}

void On_Achievement_Event(const HouseClass* player_ptr, const char* achievement_type, const char* achievement_reason)
{
    DLLExportClass::On_Achievement(player_ptr, achievement_type, achievement_reason);
}

/**************************************************************************************************
 * CNC_Version -- Check DLL/Server version
 *
 * In:		Version expected
 *
 * Out:	Actual version
 *
 *
 *
 * History: 4/9/2020 2:12PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) unsigned int __cdecl CNC_Version(unsigned int version_in)
{
    // Unreferenced, but potentially useful to know which version the server is expecting
    version_in;

    return CNC_DLL_API_VERSION;
}

/**************************************************************************************************
 * CNC_Init -- Initialize the .DLL
 *
 * In:   Command line
 *
 * Out:
 *
 *
 *
 * History: 1/3/2019 11:33AM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Init(const char* command_line, CNC_Event_Callback_Type event_callback)
{
    DLLExportClass::Set_Content_Directory(NULL);

    DLL_Startup(command_line);

    DLLExportClass::Set_Event_Callback(event_callback);

    DLLExportClass::Init();
}

/**************************************************************************************************
 * DLL_Shutdown -- Shutdown the .DLL
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/20/2020 1:58PM - ST
 **************************************************************************************************/
void DLL_Shutdown(void)
{
    DLLExportClass::Shutdown();
}

/**************************************************************************************************
 * CNC_Config -- Configure the plugin
 *
 * In:   Configuration data
 *
 * Out:
 *
 *
 *
 * History: 10/03/2019 - SKY
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Config(const CNCRulesDataStruct& rules)
{
    DLLExportClass::Config(rules);
}

/**************************************************************************************************
 * CNC_Add_Mod_Path -- Add a path to load mod files from
 *
 * In:   Path to load mods from
 *
 * Out:
 *
 *
 *
 * History: 2/20/2020 2:04PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Add_Mod_Path(const char* mod_path)
{
    DLLExportClass::Add_Mod_Path(mod_path);
}

/**************************************************************************************************
 * CNC_Get_Visible_Page -- Get the screen buffer 'SeenBuff' from the game
 *
 * In:   If buffer_in is null, just return info about page
 *
 * Out:  false if not changed since last call
 *
 *
 *
 * History: 1/3/2019 11:33AM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) bool __cdecl CNC_Get_Visible_Page(unsigned char* buffer_in,
                                                                   unsigned int& width,
                                                                   unsigned int& height)
{
    if (!DLLExportClass::Legacy_Render_Enabled() || (buffer_in == NULL)) {
        return false;
    }

    // TF: the classic page is never shown (classic mode is off), so it is neither drawn nor copied. The launcher
    // asks every frame and switches to an empty classic view on false, so the page's size still goes back.
    if (Map.MapCellWidth > 0 && Map.MapCellHeight > 0) {
        width = Map.MapCellWidth * CELL_PIXEL_W;
        height = Map.MapCellHeight * CELL_PIXEL_H;
        return true;
    }

    /*
    ** Assume the seen page viewport is the same size as the page
    */

    GraphicBufferClass* gbuffer = HidPage.Get_Graphic_Buffer();
    if (gbuffer == NULL) {
        return false;
    }

    int view_port_width = Map.MapCellWidth * CELL_PIXEL_W;
    int view_port_height = Map.MapCellHeight * CELL_PIXEL_H;

    if (view_port_width == 0 || view_port_height == 0) {
        return false;
    }

    unsigned char* raw_buffer = (unsigned char*)gbuffer->Get_Buffer();
    long raw_size = gbuffer->Get_Size();
    if (raw_buffer == NULL || gbuffer->Get_Width() < view_port_width || gbuffer->Get_Height() < view_port_height) {
        return false;
    }

    width = view_port_width;
    height = view_port_height;

    int pitch = gbuffer->Get_Width();
    for (int i = 0; i < view_port_height; ++i, buffer_in += view_port_width, raw_buffer += pitch) {
        memcpy(buffer_in, raw_buffer, view_port_width);
    }

    return true;
}

extern "C" __declspec(dllexport) bool __cdecl CNC_Get_Palette(unsigned char (&palette_in)[256][3])
{
    memcpy(palette_in, CurrentPalette, sizeof(palette_in));
    return true;
}

/**************************************************************************************************
 * CNC_Set_Multiplayer_Data -- Set up for a multiplayer match
 *
 * In:   Multiplayer data
 *
 * Out:  false if data is bad
 *
 *
 *
 * History: 1/7/2019 5:20PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) bool __cdecl CNC_Set_Multiplayer_Data(int scenario_index,
                                                                       CNCMultiplayerOptionsStruct& game_options,
                                                                       int num_players,
                                                                       CNCPlayerInfoStruct* player_list,
                                                                       int max_players)
{

    if (num_players <= 0) {
        return false;
    }

    if (num_players > min(MAX_PLAYERS, max_players)) {
        return false;
    }

    DLLExportClass::Init();

    Session.Options.Bases = game_options.MPlayerBases;       // 1 = bases are on for this scenario
    Session.Options.Credits = game_options.MPlayerCredits;   // # credits everyone gets
    Session.Options.Tiberium = game_options.MPlayerTiberium; // 1 = tiberium enabled for this scenario
    Session.Options.Goodies = game_options.MPlayerGoodies;   // 1 = goodies enabled for this scenario
    Session.Options.Ghosts = game_options.MPlayerGhosts;     // 1 = houses with no players will still play
    // MPlayerSolo			= game_options.MPlayerSolo;			// 1 = allows a single-player net game
    Session.Options.UnitCount = game_options.MPlayerUnitCount; // # units for non-base multiplayer scenarios

    Special.IsShadowGrow = game_options.MPlayerShadowRegrow;

    // TF: the lobby's Capture the Flag game type is Unholy Alliance (scripts/loc_work/mastertext.edits.txt). The
    // flag game itself is switched off whole, so none of its parts half-run.
    TF_UnholyAlliance = game_options.CaptureTheFlag;
    Special.IsCaptureTheFlag = false;

    if (Session.Options.Tiberium) {
        Special.IsTGrowth = 1;
        Special.IsTSpread = 1;
    } else {
        Special.IsTGrowth = 0;
        Special.IsTSpread = 0;
    }

    Session.Options.ScenarioIndex = scenario_index;

    Special.IsMCVDeploy = game_options.IsMCVDeploy;
    Special.UseMCVDeploy = true;

    MPSuperWeaponDisable = !game_options.EnableSuperweapons; // Are superweapons available

    // Session.Options.AIPlayers = WWGetPrivateProfileInt("Options", "AI", 0, buffer);		//Number of AI players

    Special.IsEarlyWin = game_options.DestroyStructures;

    Special.ModernBalance = game_options.ModernBalance;

    /*
    ** Enable Counterstrike/Aftermath units
    */
    OverrideNewUnitsEnabled = game_options.MPlayerAftermathUnits;

    while (Session.Players.Count() > 0) {
        delete Session.Players[0];
        Session.Players.Delete(Session.Players[0]);
    }

    // TF: a deferred lobby re-scan reads the roster tables below from its own thread; let it finish first.
    TF_Lobby_Scan_Wait();
    memset(TF_AILobbySlotByHouse, 0, sizeof(TF_AILobbySlotByHouse));
    TF_LobbyAIRosterMask = 0;
    TF_LobbyHumanColorMask = 0;
    for (int slot_index = 0; slot_index <= TF_LOBBY_MAX_AI_SLOTS; slot_index++) {
        TF_LobbyAIColorBySlot[slot_index] = -1;
        TF_LobbyAIHouseBySlot[slot_index] = -1;
    }
    TFLobbyRetriesLeft = 0;
    TFLobbyPrevRead = 0;
    memset(TFLobbyPrevSlots, 0, sizeof(TFLobbyPrevSlots));

    int humans = 0;
    TF_Clear_Pack_Notice(); // TF: a notice left from a match that ended before it showed is dropped.
    // TF: only the host simulates and its messages reach only the host, so the pack notice is for a lone human.
    int tf_lobby_humans = 0;
    for (int i = 0; i < num_players; i++) {
        tf_lobby_humans += player_list[i].IsAI ? 0 : 1;
    }
    for (int i = 0; i < num_players; i++) {
        CNCPlayerInfoStruct& player_info = player_list[i];

        // TF: note this lobby's AIPLAYERn names, colours and countries and the humans' colours for the difficulty
        // scan, the country before the Spain/Greece hijack below, as the client's records hold it as picked.
        if (player_info.IsAI) {
            int roster_n = 0;
            if (sscanf(player_info.Name, "AIPLAYER%d", &roster_n) == 1 && roster_n >= 1
                && roster_n <= TF_LOBBY_MAX_AI_SLOTS) {
                TF_LobbyAIRosterMask |= (1u << roster_n);
                TF_LobbyAIColorBySlot[roster_n] = player_info.ColorIndex;
                TF_LobbyAIHouseBySlot[roster_n] = player_info.House;
            }
        } else if (player_info.ColorIndex >= 0 && player_info.ColorIndex < TF_LOBBY_MAX_COLORS) {
            TF_LobbyHumanColorMask |= (1u << player_info.ColorIndex);
        }

        NodeNameType* who = new NodeNameType;
        strncpy(who->Name, player_info.Name, MPLAYER_NAME_MAX);
        who->Name[MPLAYER_NAME_MAX - 1] = 0; // Make sure it's terminated

        // TF: the lobby's Spain row plays GDI and its Greece row Nod; the launcher orders the rows by country enum
        // (docs/faction-select-identity.md).
        if (player_info.House == HOUSE_SPAIN) {
            player_info.House = HOUSE_GOOD;
        }
        if (player_info.House == HOUSE_GREECE) {
            player_info.House = HOUSE_BAD;
        }
        // TF: without the TS-HD-Assets pack a TS GDI pick plays another side, so no TS art is ever asked for.
        if (Is_TS_Era((HousesType)player_info.House) && !TF_TS_Pack_Present()) {
            static const HousesType _instead[] = {HOUSE_GOOD, HOUSE_BAD, HOUSE_ENGLAND, HOUSE_USSR};
            static const char* const _instead_name[] = {"GDI", "Nod", "Allied", "Soviet"};
            player_info.House = _instead[i % 4];
            if (!player_info.IsAI && tf_lobby_humans == 1) {
                TF_Queue_Pack_Notice(_instead_name[i % 4]);
            }
        }

        who->Player.House = (HousesType)player_info.House;
        who->Player.Color = (PlayerColorType)player_info.ColorIndex;
        Session.Players.Add(who);

        /*
        ** Player IDs are done differently in Red Alert vs. TD.
        ** In TD, the ID is created from the house/color combination
        ** In RA, the ID is HOUSE_MULTI1 + the index into the Session.Players vector
        */
        DLLExportClass::GlyphxPlayerIDs[i] = player_info.GlyphxPlayerID;

        MPlayerIsHuman[i] = !player_info.IsAI;
        MPlayerTeamIDs[i] = player_info.Team;
        MPlayerStartLocations[i] = player_info.StartLocationIndex;
        if (!player_info.IsAI) {
            humans++;
        }

        /*
        ** Temp fix for custom maps that don't have valid start positions set from matchmaking
        */
        if (i > 0 && MPlayerStartLocations[i] == 0 && MPlayerStartLocations[0] == 0) {
            MPlayerStartLocations[i] = i;
        }
    }

    TF_HumanPlayerCount = (humans > 0) ? humans : 1;

#if TF_DEV_BUILD // TF_AI_DIAG -- dump everything the client sends per lobby slot.
    // Hunting a per-slot difficulty channel: the struct has no difficulty field, but the
    // client authors the AI slot Name strings, which may carry the lobby's Easy/Medium/Hard
    // label. Log names both as text and hex so a non-printable encoding can't hide.
    {
        const char* up = getenv("USERPROFILE");
        char p[600];
        snprintf(p, sizeof(p), "%s/MOD_DEBUG_AI.txt", up ? up : ".");
        FILE* f = fopen(p, "a");
        if (f != NULL) {
            fprintf(f, "CNC_Set_Multiplayer_Data: scenario=%d num_players=%d\n", scenario_index, num_players);
            for (int i = 0; i < num_players; i++) {
                CNCPlayerInfoStruct& pi = player_list[i];
                fprintf(f,
                        "  slot[%d] Name='%s' House=%d Color=%d Team=%d StartLoc=%d IsAI=%d GlyphxID=%llu AllyFlags=%08x\n",
                        i,
                        pi.Name,
                        (int)pi.House,
                        pi.ColorIndex,
                        pi.Team,
                        pi.StartLocationIndex,
                        (int)pi.IsAI,
                        (unsigned long long)pi.GlyphxPlayerID,
                        pi.AllyFlags);
                fprintf(f, "  slot[%d] NameHex=", i);
                for (int b = 0; b < 64; b++) {
                    fprintf(f, "%02x", (unsigned char)pi.Name[b]);
                }
                fprintf(f, "\n");
            }
            fclose(f);
        }
    }

    // Forensic probe at DontCryJustDie's earlier scan site: the roster mask, colours
    // and countries are now populated, so run the same read here to see whether the
    // ambiguity he reports at CNC_Set_Multiplayer_Data is present this early, and gone
    // by CNC_Set_Difficulty. Result discarded -- application still happens later.
    {
        int probe[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
        TF_LobbyProbeTag = 1;
        TF_Read_Lobby_AI_Difficulties(probe);
        TF_LobbyProbeTag = 0;
    }
#endif

    /*
    ** Force smart defense always on for multiplayer/skirmish
    */
    Rule.IsSmartDefense = true;

    /*
    ** Backup special
    */
    if (SpecialBackup != NULL) {
        memcpy(SpecialBackup, &Special, sizeof(SpecialClass));
    }

    // Tiberian Factions debug dump (2026-05-16 v0.2.0-alpha investigation).
    // One-shot dump of all BuildingTypeClass Ownable masks + the players'
    // House values. Keep in place until v1.0 per [[feedback-keep-diagnostics-until-v1]].
    // Path uses %USERPROFILE% so it works on both real Windows and Wine/Proton.
    {
        char dbg_path[512];
        const char* profile = getenv("USERPROFILE");
        if (profile != NULL && profile[0] != '\0') {
            snprintf(dbg_path, sizeof(dbg_path),
                     "%s/Documents/CnCRemastered/tiberian_factions_debug.log",
                     profile);
        } else {
            strcpy(dbg_path, "tiberian_factions_debug.log");
        }
        FILE* fp = NULL; // TF DIAG OFF for release (was fopen; restore to re-enable)
        if (fp != NULL) {
            fprintf(fp, "=== Tiberian Factions debug dump (CNC_Set_Multiplayer_Data) ===\n");
            fprintf(fp,
                    "Macros: HOUSEF_ALLIES=0x%08x HOUSEF_SOVIET=0x%08x HOUSEF_GDI=0x%08x HOUSEF_NOD=0x%08x\n",
                    HOUSEF_ALLIES,
                    HOUSEF_SOVIET,
                    HOUSEF_GDI,
                    HOUSEF_NOD);
            fprintf(fp,
                    "Houses: HOUSE_USSR=%d HOUSE_SPAIN=%d HOUSE_TURKEY=%d HOUSE_GOOD=%d HOUSE_BAD=%d\n",
                    (int)HOUSE_USSR,
                    (int)HOUSE_SPAIN,
                    (int)HOUSE_TURKEY,
                    (int)HOUSE_GOOD,
                    (int)HOUSE_BAD);
            fprintf(fp, "\nPlayers (num=%d, after Spain->HOUSE_GOOD / Turkey->HOUSE_BAD swap):\n", num_players);
            for (int pi = 0; pi < num_players; pi++) {
                fprintf(fp, "  [%d] House=%d Color=%d\n", pi, (int)player_list[pi].House, (int)player_list[pi].ColorIndex);
            }
            fprintf(fp, "\nBuildingTypeClass Ownable masks (Struct enum -> Ownable bitmask, IsDoubleOwned):\n");
            for (int t = STRUCT_FIRST; t < STRUCT_COUNT; t++) {
                BuildingTypeClass const& bt = BuildingTypeClass::As_Reference((StructType)t);
                fprintf(fp,
                        "  Struct[%2d] Ownable=0x%08x IsDoubleOwned=%d\n",
                        t,
                        bt.Ownable,
                        bt.IsDoubleOwned ? 1 : 0);
            }
            fprintf(fp, "MARKER-A: after legacy struct loop\n");
            fflush(fp);
            fprintf(fp, "MARKER-B: heap count = %d\n", BuildingTypes.Count());
            fflush(fp);

            fclose(fp);
        }
    }

    // Append heap dump to the legacy log file (which we know is writable
    // because the legacy block above already wrote to it). Reopening in
    // append mode rather than a separate file so any code-path issue is
    // immediately visible as "missing append section" in the existing file.
    // Diagnostic 2026-05-19 for TDNUK2 sidebar invisibility.
    {
        char append_path[512];
        const char* append_profile = getenv("USERPROFILE");
        if (append_profile != NULL && append_profile[0] != '\0') {
            snprintf(append_path, sizeof(append_path),
                     "%s/Documents/CnCRemastered/tiberian_factions_debug.log",
                     append_profile);
        } else {
            strcpy(append_path, "tiberian_factions_debug.log");
        }
        FILE* afp = NULL; // TF DIAG OFF for release (was fopen; restore to re-enable)
        if (afp != NULL) {
            fprintf(afp, "\n=== APPEND PROOF: this line means second-block executed ===\n");
            fflush(afp);
            int heap_count = BuildingTypes.Count();
            fprintf(afp, "BuildingTypes.Count()=%d STRUCT_COUNT=%d\n",
                    heap_count, (int)STRUCT_COUNT);
            fflush(afp);
            for (int i = 0; i < heap_count; i++) {
                BuildingTypeClass const* bt = BuildingTypes.Ptr(i);
                if (bt == NULL) {
                    fprintf(afp, "  [%2d] NULL ptr\n", i);
                } else {
                    fprintf(afp,
                            "  [%2d] IniName=%-8s ID=%d Type=%d Level=%d "
                            "Pre=[%d,%d,%d,%d] Ownable=0x%08x\n",
                            i, bt->IniName, (int)bt->ID, (int)bt->Type, (int)bt->Level,
                            bt->Prerequisite[0], bt->Prerequisite[1],
                            bt->Prerequisite[2], bt->Prerequisite[3],
                            (int)bt->Ownable);
                }
                fflush(afp);
            }
            fprintf(afp, "=== end of append ===\n");
            fclose(afp);
        }
    }

    return true;
}

extern "C" __declspec(dllexport) bool __cdecl CNC_Clear_Object_Selection(uint64 player_id)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    Unselect_All();

    return true;
}

static bool TF_Select_All_Excludes(ObjectClass* object); // defined with the deploy-key code below

extern "C" __declspec(dllexport) bool __cdecl CNC_Select_Object(uint64 player_id,
                                                                int object_type_id,
                                                                int object_to_select_id)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    switch (object_type_id) {
    case INFANTRY: {
        for (int index = 0; index < Infantry.Count(); index++) {
            InfantryClass* obj = Infantry.Ptr(index);

            if (obj && !obj->IsInLimbo && obj->House->IsPlayerControl
                && Infantry.ID((InfantryClass*)obj) == object_to_select_id) {
                if (!obj->Is_Selected_By_Player()) {
                    obj->Select();
                    AllowVoice = false;
                }
                return true;
            }
        }
    } break;
    case UNIT: {
        for (int index = 0; index < Units.Count(); index++) {
            UnitClass* obj = Units.Ptr(index);

            if (obj && !obj->IsInLimbo && obj->House->IsPlayerControl
                && Units.ID((UnitClass*)obj) == object_to_select_id) {
                if (TF_Select_All_Excludes(obj)) {
                    return false;
                }
                if (!obj->Is_Selected_By_Player()) {
                    obj->Select();
                    AllowVoice = false;
                }
                return true;
            }
        }
    } break;
    case AIRCRAFT: {
        for (int index = 0; index < Aircraft.Count(); index++) {
            AircraftClass* obj = Aircraft.Ptr(index);

            if (obj && !obj->IsInLimbo && obj->House->IsPlayerControl
                && Aircraft.ID((AircraftClass*)obj) == object_to_select_id) {
                if (!obj->Is_Selected_By_Player()) {
                    obj->Select();
                    AllowVoice = false;
                }
                return true;
            }
        }
    } break;
    case BUILDING: {
        for (int index = 0; index < Buildings.Count(); index++) {
            BuildingClass* obj = Buildings.Ptr(index);
            if (obj && !obj->IsInLimbo && obj->House->IsPlayerControl
                && Buildings.ID((BuildingClass*)obj) == object_to_select_id) {
                if (!obj->Is_Selected_By_Player()) {
                    obj->Select();
                    AllowVoice = false;
                }
                return true;
            }
        }
    } break;
    case VESSEL: {
        for (int index = 0; index < Vessels.Count(); index++) {
            VesselClass* obj = Vessels.Ptr(index);

            if (obj && !obj->IsInLimbo && obj->House->IsPlayerControl
                && Vessels.ID((VesselClass*)obj) == object_to_select_id) {
                if (!obj->Is_Selected_By_Player()) {
                    obj->Select();
                    AllowVoice = false;
                }
                return true;
            }
        }
    } break;
    }

    return false;
}

static void TF_Coop_Seat_Keys(int* keys);

/**************************************************************************************************
 * GlyphX_Assign_Houses -- Replacement for Assign_Houses in INI.CPP / SCNEARIO.CPP
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 8/8/2019 12:37PM - ST
 **************************************************************************************************/
void GlyphX_Assign_Houses(void)
{
    /*
    ** RA version
    */
    extern int _build_tech[11];

    int assigned[MAX_PLAYERS];
    bool preassigned;
    int i, j, random_start_location;
    HousesType house, house2;
    HouseClass *housep, *housep2;
    int lowest_color;
    int index;

    srand(timeGetTime());

    /*
    ** Use pre-selected start locations as long as at least one has been defined, otherwise let the original code
    ** in SCENARIO.CPP figure it out
    */
    UseGlyphXStartLocations = false;

    /*
    ** Assign random start positions if needed.
    */
    int random_start_locations[26];
    int num_start_locations = 0;
    int num_random_start_locations = 0;
    for (i = 0; i < 26; i++) {
        if (Scen.Waypoint[i] != -1) {
            preassigned = false;
            for (j = 0; !preassigned && (j < Session.Players.Count()); j++) {
                if (MPlayerStartLocations[j] == num_start_locations) {
                    preassigned = true;
                    UseGlyphXStartLocations = true;
                }
            }
            if (!preassigned && i < MAX_PLAYERS) {
                random_start_locations[num_random_start_locations] = num_start_locations;
                num_random_start_locations++;
            }
            num_start_locations++;
        }
    }

    if (num_random_start_locations > 1) {
        for (i = 0; i < num_random_start_locations - 1; i++) {
            j = i + rand() / (RAND_MAX / (num_random_start_locations - i) + 1);
            int t = random_start_locations[j];
            random_start_locations[j] = random_start_locations[i];
            random_start_locations[i] = t;
        }
    }

    //------------------------------------------------------------------------
    // Initialize
    //------------------------------------------------------------------------
    for (i = 0; i < MAX_PLAYERS; i++) {
        assigned[i] = 0;
    }

    random_start_location = 0;
    int seat_key[MAX_PLAYERS];
    TF_Coop_Seat_Keys(seat_key); // TF: a co-op mission seats by lobby slot, not colour

    //	debugprint( "Assign_Houses()\n" );
    //------------------------------------------------------------------------
    // Assign each player in 'Players' to a multiplayer house.  Players will
    // be sorted by their chosen color value (this value must be unique among
    // all the players).
    //------------------------------------------------------------------------
    for (i = 0; i < Session.Players.Count(); i++) {

        //.....................................................................
        // Find the player with the lowest color index
        //.....................................................................
        index = 0;
        lowest_color = 2 * TF_COOP_AI_ORDER; // TF: above any co-op lobby AI's ordering key
        for (j = 0; j < Session.Players.Count(); j++) {
            //..................................................................
            // If we've already assigned this house, skip it.
            //..................................................................
            if (assigned[j]) {
                continue;
            }
            int color = seat_key[j]; // TF: the lobby colour, or a co-op mission's slot order
            if (color < lowest_color) {
                lowest_color = color;
                index = j;
            }
        }

        //.....................................................................
        // Mark this player as having been assigned.
        //.....................................................................
        assigned[index] = 1;

        //.....................................................................
        // Assign the lowest-color'd player to the next available slot in the
        // HouseClass array.
        //.....................................................................
        house = (HousesType)(i + HOUSE_MULTI1);
        housep = HouseClass::As_Pointer(house);
        memset((char*)housep->IniName, 0, MPLAYER_NAME_MAX);
        strncpy((char*)housep->IniName, Session.Players[index]->Name, MPLAYER_NAME_MAX - 1);
#ifdef WOLAPI_INTEGRATION
        //	Make another copy of name, permanent throughout entire game.
        strncpy((char*)housep->InitialName, Session.Players[index]->Name, MPLAYER_NAME_MAX - 1);
#endif
        housep->IsHuman = MPlayerIsHuman[index];
        housep->IsPlayerControl = housep->IsHuman;

        if (!housep->IsHuman) {
            housep->IsStarted = true;
            {
                int slot_number = 0;
                if (sscanf(Session.Players[index]->Name, "AIPLAYER%d", &slot_number) == 1) {
                    TF_AILobbySlotByHouse[i] = slot_number;
                }
            }
            strncpy(housep->IniName, Text_String(TXT_COMPUTER), HOUSE_NAME_MAX);
            // TF: a provisional IQ tier from the last global difficulty; CNC_Set_Difficulty re-tiers each AI from
            // its lobby slot.
            housep->IQ = TF_AI_IQ_From_Difficulty(Scen.CDifficulty);
            // housep->Control.TechLevel = _build_tech[BuildLevel];
        } else {
            housep->IQ = 0;
        }

        // TF: a co-op mission's map may set a player's credits and tech level, and it has no lobby AI.
        housep->Init_Data((PlayerColorType)(Session.Players[index]->Player.Color),
                          Session.Players[index]->Player.House,
                          TF_Coop_Credits(house, Session.Options.Credits));
        housep->IsDefeated = housep->IsDefeated || (TF_Coop_Mission() && !housep->IsHuman);

        /*
        **	Set the start location override
        */
        if (MPlayerStartLocations[index] != RANDOM_START_POSITION) {
            housep->StartLocationOverride = MPlayerStartLocations[index];
        } else {
            if (random_start_location < num_random_start_locations) {
                housep->StartLocationOverride = random_start_locations[random_start_location++];
            } else {
                housep->StartLocationOverride = -1;
            }
        }

        if (index == 0) {
            PlayerPtr = housep;
        }
        /*
        **	Convert the build level into an actual tech level to assign to the house.
        **	There isn't a one-to-one correspondence.
        */
        // TF: a co-op mission's human houses take the map's TechLevel= where it gives one.
        housep->Control.TechLevel = TF_Coop_Tech_Level(house, _build_tech[BuildLevel]);

        housep->Assign_Handicap(Scen.Difficulty);

        //.....................................................................
        // Record where we placed this player
        //.....................................................................
        Session.Players[index]->Player.ID = house;

        //		debugprint( "Assigned ID of %i to %s\n", house, Session.Players[index]->Name );
    }

    for (i = Session.Players.Count(); i < Rule.MaxPlayers; i++) {
        house = (HousesType)(i + HOUSE_MULTI1);
        housep = HouseClass::As_Pointer(house);
        if (housep != NULL) {
            housep->IsDefeated = true;
        }
    }

    for (i = 0; i < Session.Players.Count(); i++) {

        house = Session.Players[i]->Player.ID;
        housep = HouseClass::As_Pointer(house);

        if (housep) {

            int team = MPlayerTeamIDs[i];

            for (int j = 0; j < Session.Players.Count(); j++) {

                if (i != j) {

                    if (team == MPlayerTeamIDs[j]) {

                        house2 = Session.Players[j]->Player.ID;
                        housep2 = HouseClass::As_Pointer(house2);

                        if (housep2) {
                            housep->Make_Ally(house2);
                        }
                    }
                }
            }
        }
    }
    TF_Coop_Ally_Humans(); // TF: a co-op mission's humans are one team

#if TF_DEV_BUILD // TF_AI_DIAG -- resolved alliances, so lobby teams can be checked against the sim.
    {
        FILE* f = TF_AI_Diag_File();
        if (f != NULL) {
            for (i = 0; i < Session.Players.Count(); i++) {
                housep = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
                if (housep == NULL) {
                    continue;
                }
                // Mask over lobby slots, not houses: bit j = this slot counts slot j an ally.
                unsigned ally_mask = 0;
                for (int j = 0; j < Session.Players.Count(); j++) {
                    HouseClass* other = HouseClass::As_Pointer(Session.Players[j]->Player.ID);
                    if (other != NULL && housep->Is_Ally(other)) {
                        ally_mask |= (1u << j);
                    }
                }
                fprintf(f,
                        "  TEAMS slot=%d house=H%d team=%d allyslots=%02x\n",
                        i,
                        (int)housep->Class->House,
                        MPlayerTeamIDs[i],
                        ally_mask);
            }
            fflush(f);
        }
    }
#endif
}

/**************************************************************************************************
 * CNC_Set_Home_Cell -- Allows overriding the start position for the camera
 *
 *
 * History: 2/14/2020 - LLL
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Set_Home_Cell(int x, int y, uint64 player_id)
{
    DLLExportClass::Set_Home_Cell(x, y, player_id);
}

/**************************************************************************************************
 * CNC_Start_Instance -- Load and start a cnc map -> WITHOUT SPECIFYING A SCENARIO VARIATION (SCEN_VAR)
 *
 * In:   Map initialization parameters
 *
 * Out:  false if map load failed
 *
 *
 *
 * History: 7/10/2019 - LLL
 **************************************************************************************************/
extern "C" __declspec(dllexport) bool __cdecl CNC_Start_Instance(int scenario_index,
                                                                 int build_level,
                                                                 const char* faction,
                                                                 const char* game_type,
                                                                 const char* content_directory,
                                                                 int sabotaged_structure,
                                                                 const char* override_map_name)
{
    return CNC_Start_Instance_Variation(scenario_index,
                                        (int)SCEN_VAR_NONE,
                                        (int)SCEN_DIR_EAST,
                                        build_level,
                                        faction,
                                        game_type,
                                        content_directory,
                                        sabotaged_structure,
                                        override_map_name);
}

/**************************************************************************************************
 * CNC_Start_Instance -- Load and start a cnc map
 *
 * In:   Map initialization parameters
 *
 * Out:  false if map load failed
 *
 *
 * Renamed and modified to accept a scenario variation 7/10/2019 - LLL
 *
 * History: 1/7/2019 5:20PM - ST
 **************************************************************************************************/
static void TF_Mailbox_Write_EVA_Voice(void);
static void TF_Lobby_Difficulty_Reset(void);
static void TF_Patch_ClientG_Crest(void);
static void TF_Patch_ClientG_Click_Specials(void);
static void TF_Tell_Launchers_Start(void);
static void TF_Tell_Launchers_Tick(void);
static void TF_Crest_Tick(void);

extern "C" __declspec(dllexport) bool __cdecl CNC_Start_Instance_Variation(int scenario_index,
                                                                           int scenario_variation,
                                                                           int scenario_direction,
                                                                           int build_level,
                                                                           const char* faction,
                                                                           const char* game_type,
                                                                           const char* content_directory,
                                                                           int sabotaged_structure,
                                                                           const char* override_map_name)
{
    // TF: a match starts from the default difficulty; a skirmish's lobby value arrives after this call.
    TF_Lobby_Difficulty_Reset();
    // TF: the player's switches, read once for the match.
    TF_Settings_Load(game_type != NULL && stricmp(game_type, "GAME_NORMAL") == 0);

    if (game_type == NULL) {
        return false;
    }

    if (faction == NULL) {
        return false;
    }

    if (content_directory == NULL) {
        return false;
    }

    ScenarioPlayerType scen_player = SCEN_PLAYER_NONE;

    if (stricmp(faction, "SPAIN") == 0) {
        scen_player = SCEN_PLAYER_SPAIN;
        Whom = HOUSE_GOOD;
    }

    // TF: the Allied missions name England, whose launcher entry has the Allied sidebar (campaigns_instances.py).
    if (stricmp(faction, "GREECE") == 0 || stricmp(faction, "ALLY") == 0 || stricmp(faction, "ENGLAND") == 0) {
        scen_player = SCEN_PLAYER_GREECE;
        Whom = HOUSE_GOOD;
    }

    if (stricmp(faction, "USSR") == 0) {
        scen_player = SCEN_PLAYER_USSR;
        Whom = HOUSE_BAD;
    }

    DLLExportClass::Set_Content_Directory(content_directory);

    BuildLevel = build_level;
    Scen.Scenario = scenario_index;
    ScenarioDirType scen_dir = (ScenarioDirType)scenario_direction;
    if (stricmp(game_type, "GAME_NORMAL") == 0) {
        GAME_TO_PLAY = GAME_NORMAL;
        if (scen_player == SCEN_PLAYER_NONE) {
            return false;
        }
    } else {
        if (stricmp(game_type, "GAME_GLYPHX_MULTIPLAYER") == 0) {
            GAME_TO_PLAY = GAME_GLYPHX_MULTIPLAYER;
            scen_player = SCEN_PLAYER_MPLAYER;
        } else {
            return false;
        }
    }

    /*
    **	Load the scenario.  Specify variation 'A' for the editor; for the game,
    **	don't specify a variation, to make 'Set_Scenario_Name()' pick a random one.
    **	Skip this if we've already loaded a save-game.
    */
    Force_CD_Available(ALWAYS_RELOAD_CD);

    // TF: a carrier launch's own map, taken below
    char carrier_map[_MAX_FNAME + _MAX_EXT];
    if (TF_Launcher_Take_Carrier_Map(
            carrier_map, sizeof(carrier_map), override_map_name, GAME_TO_PLAY == GAME_NORMAL)) {
        // TF: a carrier launch names the mod map, ahead of the carrier instance's own map file
        strcpy(Scen.ScenarioName, carrier_map);
    } else if (override_map_name && strlen(override_map_name)) {
        strcpy(Scen.ScenarioName, override_map_name);
    } else {
        Scen.Set_Scenario_Name(Scen.Scenario, scen_player, scen_dir, (ScenarioVarType)scenario_variation);
    }

    HiddenPage.Clear();
    VisiblePage.Clear();

    /*
    ** Set the mouse to some position where it's not going to scroll, or do something else wierd.
    */
    DLLForceMouseX = 100;
    DLLForceMouseY = 100;
    KEYBOARD->MouseQX = 100;
    KEYBOARD->MouseQY = 100;

    GlyphXClientSidebarWidthInLeptons = 0;

    Seed = GetRandSeed();
    Scen.RandomNumber = Seed;

    if (!Start_Scenario(Scen.ScenarioName)) {
        return (false);
    }

    // TF: a co-op mission's own rules replace the lobby's in the copy every tick restores.
    if (TF_Coop_Mission() && SpecialBackup != NULL) {
        memcpy(SpecialBackup, &Special, sizeof(SpecialClass));
    }

    DLLExportClass::Reset_Sidebars();
    DLLExportClass::Reset_Player_Context();
    DLLExportClass::Calculate_Start_Positions();

    /*
    ** Make sure the scroll constraints are applied. This is important for GDI 1 where the map isn't wide enough for the
    *screen
    */
    COORDINATE origin_coord = Coord_Add(Map.TacticalCoord, XY_Coord(1, 0));
    Map.Set_Tactical_Position(origin_coord);
    origin_coord = Coord_Add(Map.TacticalCoord, XY_Coord(-1, 0));
    Map.Set_Tactical_Position(origin_coord);

    if (GAME_TO_PLAY == GAME_NORMAL) {
        MPSuperWeaponDisable = false;
    } else {
        if (MPSuperWeaponDisable) {
            /*
            ** Write over the tecb level settings we just loaded from the Rules ini
            */
            Rule.GPSTechLevel = 100;
            Rule.ParaInfantryTechLevel = 100;
            Rule.SpyPlaneTechLevel = 100;
            Rule.ParaBombTechLevel = 100;
            Rule.ChronoTechLevel = 100;
        }
    }

    /*
    **	Hide the SeenBuff; force the map to render one frame.  The caller can
    **	then fade the palette in.
    **	(If we loaded a game, this step will fade out the title screen.  If we
    **	started a scenario, Start_Scenario() will have played a couple of VQ
    **	movies, which will have cleared the screen to black already.)
    */

    // Fade_Palette_To(BlackPalette, FADE_PALETTE_MEDIUM, Call_Back);
    HiddenPage.Clear();
    VisiblePage.Clear();
    Set_Logic_Page(SeenBuff);

    /*
    ** Sidebar is always active in hi-res.
    */
    if (!Debug_Map) {
        Map.SidebarClass::Activate(1);
    }

    Map.Flag_To_Redraw(true);

    Set_Palette(GamePalette.Get_Data());
    Map.Render();

    Set_Palette(GamePalette.Get_Data());

    TF_Mailbox_Write_EVA_Voice();
    TF_Patch_ClientG_Crest();
    TF_Patch_ClientG_Click_Specials();
    TF_Tell_Launchers_Start();
    // TF: a campaign's house colours, set before the first export carries them to the launcher.
    TF_Campaign_Mission_Started();

    return true;
}

/**************************************************************************************************
 * CNC_Read_INI -- Load an ini file into the supplied buffer
 *
 * In:   Map initialization parameters
 *
 * Out:  false if ini load failed
 *
 *
 * History: 12/16/2019 11:44AM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) bool __cdecl CNC_Read_INI(int scenario_index,
                                                           int scenario_variation,
                                                           int scenario_direction,
                                                           const char* content_directory,
                                                           const char* override_map_name,
                                                           char* ini_buffer,
                                                           int _ini_buffer_size)
{
    if (content_directory == NULL) {
        return false;
    }

    DLLExportClass::Set_Content_Directory(content_directory);

    Scen.Scenario = scenario_index;
    ScenarioDirType scen_dir = (ScenarioDirType)scenario_direction;

    GAME_TO_PLAY = GAME_GLYPHX_MULTIPLAYER;
    ScenarioPlayerType scen_player = SCEN_PLAYER_MPLAYER;

    Force_CD_Available(ALWAYS_RELOAD_CD);

    if (override_map_name && strlen(override_map_name)) {
        strcpy(Scen.ScenarioName, override_map_name);
    } else {
        Scen.Set_Scenario_Name(Scen.Scenario, scen_player, scen_dir, (ScenarioVarType)scenario_variation);
    }

    if (_ini_buffer_size < _ShapeBufferSize) {
        GlyphX_Debug_Print("INI file buffer may be too small");
        return false;
    }

    if (!ini_buffer) {
        GlyphX_Debug_Print("No INI file buffer");
        return false;
    }

    memset(ini_buffer, _ini_buffer_size, 0);

    CCFileClass file(Scen.ScenarioName);
    if (!file.Is_Available()) {
        GlyphX_Debug_Print("Failed to find scenario file");
        GlyphX_Debug_Print(Scen.ScenarioName);
        return (false);

    } else {

        GlyphX_Debug_Print("Opened scenario file");
        GlyphX_Debug_Print(Scen.ScenarioName);

        int bytes_read = file.Read(ini_buffer, _ini_buffer_size - 1);
        if (bytes_read == _ini_buffer_size - 1) {
            GlyphX_Debug_Print("INI file buffer is too small");
            return false;
        }
    }

    /*
    ** Ini buffer should be zero terminated
    */
    if ((int)strlen(ini_buffer) >= _ini_buffer_size) {
        GlyphX_Debug_Print("INI file buffer overrun");
        return false;
    }

    return true;
}

/**************************************************************************************************
 * CNC_Start_Custom_Instance -- Load and start a custom map
 *
 * In:   Map initialization parameters
 *
 * Out:  false if map load failed
 *
 *
 *
 * History: 2019/10/28 - JAS
 **************************************************************************************************/
extern "C" __declspec(dllexport) bool __cdecl CNC_Start_Custom_Instance(const char* content_directory,
                                                                        const char* directory_path,
                                                                        const char* scenario_name,
                                                                        int build_level,
                                                                        bool multiplayer)
{
    // TF: a match starts from the default difficulty; a skirmish's lobby value arrives after this call.
    TF_Lobby_Difficulty_Reset();
    // TF: the player's switches, read once for the match.
    TF_Settings_Load(!multiplayer);

    DLLExportClass::Set_Content_Directory(content_directory);

    char fullname[_MAX_FNAME + _MAX_EXT];

    snprintf(fullname, _MAX_FNAME + _MAX_EXT, "%s%s.mpr", directory_path, scenario_name);

    char name_buffer[128];
    char digest_buffer[32];

    CCFileClass file(fullname);

    INIClass ini;
    ini.Load(file);

    ini.Get_String("Basic", "Name", "No Name", name_buffer, sizeof(name_buffer));
    ini.Get_String("Digest", "1", "No Digest", digest_buffer, sizeof(digest_buffer));
    Session.Scenarios.Add(
        new MultiMission(fullname, name_buffer, digest_buffer, ini.Get_Bool("Basic", "Official", false), false));

    BuildLevel = build_level;

    ScenarioPlayerType scen_player;
    strncpy(Scen.ScenarioName, fullname, _MAX_FNAME + _MAX_EXT);

    if (multiplayer) {
        GAME_TO_PLAY = GAME_GLYPHX_MULTIPLAYER;
    } else {
        GAME_TO_PLAY = GAME_NORMAL;
    }
    scen_player = SCEN_PLAYER_MPLAYER;

    // Scen.Scenario = scenario_index;
    // ScenarioDirType scen_dir = (ScenarioDirType)scenario_direction;

    // if (stricmp(game_type, "GAME_NORMAL") == 0) {
    //	GAME_TO_PLAY = GAME_NORMAL;
    //}
    // else {
    //	if (stricmp(game_type, "GAME_GLYPHX_MULTIPLAYER") == 0) {
    //		GAME_TO_PLAY = GAME_GLYPHX_MULTIPLAYER;
    //		scen_player = SCEN_PLAYER_MPLAYER;
    //	}
    //	else {
    //		return false;
    //	}
    //}

    ///*
    //**	Load the scenario.  Specify variation 'A' for the editor; for the game,
    //**	don't specify a variation, to make 'Set_Scenario_Name()' pick a random one.
    //**	Skip this if we've already loaded a save-game.
    //*/

    // Force_CD_Available(ALWAYS_RELOAD_CD);

    // if (override_map_name && strlen(override_map_name)) {
    //	strcpy(Scen.ScenarioName, override_map_name);
    //}
    // else {
    //	Scen.Set_Scenario_Name(Scen.Scenario, scen_player, scen_dir, (ScenarioVarType)scenario_variation);
    //}

    HiddenPage.Clear();
    VisiblePage.Clear();

    /*
    ** Set the mouse to some position where it's not going to scroll, or do something else wierd.
    */
    DLLForceMouseX = 100;
    DLLForceMouseY = 100;
    KEYBOARD->MouseQX = 100;
    KEYBOARD->MouseQY = 100;

    GlyphXClientSidebarWidthInLeptons = 0;

    Seed = GetRandSeed();
    Scen.RandomNumber = Seed;

    if (!Start_Scenario(Scen.ScenarioName)) {
        return (false);
    }

    DLLExportClass::Reset_Sidebars();
    DLLExportClass::Reset_Player_Context();
    DLLExportClass::Calculate_Start_Positions();

    /*
    ** Make sure the scroll constraints are applied. This is important for GDI 1 where the map isn't wide enough for the
    *screen
    */
    COORDINATE origin_coord = Coord_Add(Map.TacticalCoord, XY_Coord(1, 0));
    Map.Set_Tactical_Position(origin_coord);
    origin_coord = Coord_Add(Map.TacticalCoord, XY_Coord(-1, 0));
    Map.Set_Tactical_Position(origin_coord);

    if (GAME_TO_PLAY == GAME_NORMAL) {
        MPSuperWeaponDisable = false;
    } else {
        if (MPSuperWeaponDisable) {
            /*
            ** Write over the tecb level settings we just loaded from the Rules ini
            */
            Rule.GPSTechLevel = 100;
            Rule.ParaInfantryTechLevel = 100;
            Rule.SpyPlaneTechLevel = 100;
            Rule.ParaBombTechLevel = 100;
            Rule.ChronoTechLevel = 100;
        }
    }

    /*
    **	Hide the SeenBuff; force the map to render one frame.  The caller can
    **	then fade the palette in.
    **	(If we loaded a game, this step will fade out the title screen.  If we
    **	started a scenario, Start_Scenario() will have played a couple of VQ
    **	movies, which will have cleared the screen to black already.)
    */

    // Fade_Palette_To(BlackPalette, FADE_PALETTE_MEDIUM, Call_Back);
    HiddenPage.Clear();
    VisiblePage.Clear();
    Set_Logic_Page(SeenBuff);
    /*
    ** Sidebar is always active in hi-res.
    */
    if (!Debug_Map) {
        Map.SidebarClass::Activate(1);
    }
    Map.Flag_To_Redraw(true);

    Set_Palette(GamePalette.Get_Data());
    Map.Render();

    Set_Palette(GamePalette.Get_Data());

    TF_Mailbox_Write_EVA_Voice();
    TF_Patch_ClientG_Crest();
    TF_Patch_ClientG_Click_Specials();
    TF_Tell_Launchers_Start();
    // TF: a campaign's house colours, set before the first export carries them to the launcher.
    TF_Campaign_Mission_Started();

    return true;
}

bool Debug_Write_Shape_Type(const ObjectTypeClass* type, int shapenum)
{
    char fullname[_MAX_FNAME + _MAX_EXT];
    char buffer[_MAX_FNAME];
    CCFileClass file;

    if (type->ImageData != NULL) {

        sprintf(buffer, "%s_%d", type->IniName, shapenum);
        _makepath(fullname, NULL, NULL, buffer, ".PCX");

        return Debug_Write_Shape(fullname, type->ImageData, shapenum);
    }

    return false;
}

bool Debug_Write_Shape(const char* file_name, void const* shapefile, int shapenum, int flags, void const* ghostdata)
{
    /*
    ** Build frame returns a pointer now instead of the shapes length
    */
    char* shape_pointer = (char*)Build_Frame(shapefile, shapenum, _ShapeBuffer);
    if (shape_pointer == NULL) {
        return false;
        ;
    }
    if (Get_Last_Frame_Length() > _ShapeBufferSize) {
        return false;
        ;
    }

    int width = Get_Build_Frame_Width(shapefile);
    int height = Get_Build_Frame_Height(shapefile);

    GraphicBufferClass temp_gbuffer(width, height);
    GraphicViewPortClass temp_viewport(&temp_gbuffer, 0, 0, width, height);

    WindowList[WINDOW_CUSTOM][WINDOWX] = 0;
    WindowList[WINDOW_CUSTOM][WINDOWY] = 0;
    WindowList[WINDOW_CUSTOM][WINDOWWIDTH] = width;
    WindowList[WINDOW_CUSTOM][WINDOWHEIGHT] = height;

    static const char _shape_trans = 0x40;

    if (flags == 0) {
        Buffer_Frame_To_Page(0,
                             0,
                             width,
                             height,
                             shape_pointer,
                             temp_viewport,
                             SHAPE_NORMAL | SHAPE_WIN_REL | _shape_trans); //, ghostdata, predoffset);
    } else {
        Buffer_Frame_To_Page(0, 0, width, height, shape_pointer, temp_viewport, flags, ghostdata);
    }
    Write_PCX_File((char*)file_name, temp_viewport, (unsigned char*)GamePalette.Get_Data());
    return true;
}

// Deferred re-scan of the lobby's per-slot AI difficulties; defined with the rest of
// the difficulty code below, driven per-frame from CNC_Advance_Instance.
static void TF_Lobby_Difficulty_Retry();

// The deploy key, read by the DLL: the launcher's own deploy command acts only on a unit named "MCV"
// (docs/launcher-vs-dll-ownership.md).
bool TF_DeployKeyBatch = false; // set while the deploy key runs its selected-object loop (techno.cpp What_Action)

#if TF_DEV_BUILD || TF_BETA_BUILD
// A line in tf_deploy_key.log, the first 300 a process writes: the key patch's result, and each mod command the host
// takes. Each launch of the game moves the last session's log to tf_deploy_key.old.log.
static void TF_Deploy_Key_Log(const char* format, ...)
{
    static int _lines = 0;
    char path[MAX_PATH];
    if (_lines >= 300 || !TF_Documents_Path("tf_deploy_key.log", path, sizeof(path))) {
        return;
    }
    FILE* f = fopen(path, "a");
    if (f == NULL) {
        return;
    }
    _lines++;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d pid %lu ", t.wHour, t.wMinute, t.wSecond, (unsigned long)GetCurrentProcessId());
    va_list args;
    va_start(args, format);
    vfprintf(f, format, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}
#endif

// Runs the self-action of every selected object answering ACTION_SELF, voices held (TS units say one
// "deploying"). Once per press per house: on the host a press also arrives as its launcher's deploy command.
static int TF_Self_Action_Selected(void)
{
    static long last_press[HOUSE_COUNT];
    if (PlayerPtr != NULL) {
        long& last = last_press[PlayerPtr->Class->House];
        if (last != 0 && Frame >= last && Frame - last < TICKS_PER_SECOND / 2) {
            return 0;
        }
        last = Frame;
    }

    int acted = 0;
    bool ts_unit = false;
    TF_DeployKeyBatch = true;
    AllowVoice = false;
    for (int index = 0; index < CurrentObject.Count(); index++) {
        ObjectClass* object = CurrentObject[index];
        if (object == NULL || !object->IsActive) {
            continue;
        }
        ActionType answer = object->What_Action(object);
        if (object->What_Am_I() == RTTI_BUILDING && *(BuildingClass*)object == STRUCT_TSDWEAP
            && ((BuildingClass*)object)->BState != BSTATE_CONSTRUCTION && !((BuildingClass*)object)->In_Radio_Contact()) {
            answer = ACTION_SELF;
        }
        if (answer != ACTION_SELF) {
            continue;
        }
        object->Active_Click_With(ACTION_SELF, object);
        acted++;
        if (object->Is_Techno() && TF_Is_TS_Tree_Type(((TechnoClass*)object)->Techno_Type_Class())) {
            ts_unit = true;
        }
    }
    AllowVoice = true;
    TF_DeployKeyBatch = false;
    if (ts_unit) {
        Sound_Effect(VOC_TS_DEPLOY, fixed(1), 1, 0, HOUSE_NONE);
    }
    return acted;
}

static long TF_SelectAllLatchUntil[HOUSE_COUNT]; // per house: frame until which a select-all order still counts as fresh

// True when at most one human plays. The game loop runs as the lobby's first player, so with two humans the host's
// keys would act for whichever player that is.
static bool TF_Keys_Have_One_Owner(void)
{
    if (GAME_TO_PLAY != GAME_GLYPHX_MULTIPLAYER) {
        return true;
    }
    int humans = 0;
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass const* house = Houses.Ptr(i);
        if (house != NULL && house->IsActive && house->IsHuman) {
            humans++;
        }
    }
    return humans < 2;
}

// True unless another program's window has the keyboard, so keys typed outside the game are ignored; when the
// foreground can't be read, keys count, as they always have.
static bool TF_Game_Has_Keyboard(void)
{
    static DWORD _pid = 0;
    static bool _game = true;
    HWND window = GetForegroundWindow();
    DWORD pid = 0;
    if (window == NULL || GetWindowThreadProcessId(window, &pid) == 0 || pid == 0) {
        return true;
    }
    if (pid != _pid) {
        _pid = pid;
        _game = true;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W pe;
            pe.dwSize = sizeof(pe);
            if (Process32FirstW(snap, &pe)) {
                do {
                    if (pe.th32ProcessID == pid) {
                        _game = _wcsicmp(pe.szExeFile, L"ClientG.exe") == 0;
                        break;
                    }
                } while (Process32NextW(snap, &pe));
            }
            CloseHandle(snap);
        }
    }
    return _game;
}

// Per frame: runs the deploy key on a fresh press of backslash, and holds an 'A' press for ten frames, since
// the launcher's select-all reaches CNC_Select_Object a frame or two after the key goes down.
static void TF_Deploy_Key_Tick(void)
{
    static bool _was_down = false;
    bool down = (GetAsyncKeyState(VK_OEM_5) & 0x8000) != 0 && TF_Game_Has_Keyboard() && TF_Keys_Have_One_Owner();
#if TF_DEV_BUILD
    /*
    **	Dev builds also take the deploy order from a flag file, for headless runs where no
    **	keyboard reaches the game: Documents/CnCRemastered/tf_deploy_now.flag, consumed on sight.
    */
    if ((Frame % 15) == 0) {
        const char* prof = getenv("USERPROFILE");
        if (prof != NULL && prof[0] != '\0') {
            char flag[512];
            snprintf(flag, sizeof(flag), "%s/Documents/CnCRemastered/tf_deploy_now.flag", prof);
            FILE* ff = fopen(flag, "r");
            if (ff != NULL) {
                fclose(ff);
                remove(flag);
                /*
                **	The flag also selects the player's TS MCVs, since the launcher resets the
                **	selection list at match start.
                */
                Unselect_All();
                for (int u = 0; u < Units.Count(); u++) {
                    UnitClass* unit = Units.Ptr(u);
                    if (unit != NULL && unit->IsActive && !unit->IsInLimbo && unit->House == PlayerPtr
                        && (*unit == UNIT_TSMCV || *unit == UNIT_TSNMCV)) {
                        unit->Select();
                    }
                }
                down = true;
            }
        }
    }
#endif
    if (down && !_was_down) {
        int acted = TF_Self_Action_Selected();
#if TF_DEV_BUILD
        if (acted > 0) {
            char msg[80];
            snprintf(msg, sizeof(msg), "Deploy key: %d of %d selected", acted, CurrentObject.Count());
            On_Message(msg, 5.0f, -1);
        }
#endif
    }
    _was_down = down;

    if ((GetAsyncKeyState('A') & 0x8000) != 0 && PlayerPtr != NULL && TF_Game_Has_Keyboard()
        && TF_Keys_Have_One_Owner()) {
        TF_SelectAllLatchUntil[PlayerPtr->Class->House] = (long)Frame + 10;
    }
}

// Centres the camera of the player in context on their next construction yard, once per press: on the host a
// press arrives both from the keyboard and as mod command 3. The launcher's own command looks for FACT only.
static void TF_Home_Camera(void)
{
    static long _pressed[HOUSE_COUNT];
    static int _last[HOUSE_COUNT];
    if (PlayerPtr == NULL) {
        return;
    }
    HousesType me = PlayerPtr->Class->House;
    if (_pressed[me] != 0 && (long)Frame - _pressed[me] < 8 && (long)Frame >= _pressed[me]) {
        return;
    }
    _pressed[me] = (long)Frame;
    int count = Buildings.Count();
    for (int step = 1; step <= count; step++) {
        int index = (_last[me] + step) % count;
        BuildingClass const* building = Buildings.Ptr(index);
        if (building != NULL && building->IsActive && !building->IsInLimbo && building->Owner() == me
            && building->Class->Is_Construction_Yard()) {
            _last[me] = index;
            COORDINATE center = building->Center_Coord();
            DLLExportClass::On_Center_Camera(PlayerPtr, Coord_X(center), Coord_Y(center));
            return;
        }
    }
}

// Per frame: a fresh press of H runs TF_Home_Camera, for the one human; LAN players' presses arrive as mod
// command 3.
static void TF_Home_Key_Tick(void)
{
    static bool _was_down = false;
    bool down = (GetAsyncKeyState('H') & 0x8000) != 0 && TF_Game_Has_Keyboard() && TF_Keys_Have_One_Owner();
    if (down && !_was_down) {
        TF_Home_Camera();
    }
    _was_down = down;
}

#if TF_TEST_KEYS
// Per frame, dev and beta builds, a lone human's Ctrl+Shift with W wins a mission, K loses it, R reveals the map and T
// switches the dev cheats (the launcher has Ctrl+L and Ctrl+C). A beta build has no cheats while two humans play.
static void TF_Test_Keys_Tick(void)
{
    static bool _was_down = false;
    bool ctrl_shift = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 && (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    bool win = ctrl_shift && (GetAsyncKeyState('W') & 0x8000) != 0;
    bool lose = ctrl_shift && (GetAsyncKeyState('K') & 0x8000) != 0;
    bool reveal = ctrl_shift && (GetAsyncKeyState('R') & 0x8000) != 0;
    bool cheats = ctrl_shift && (GetAsyncKeyState('T') & 0x8000) != 0;
    bool alone = TF_Keys_Have_One_Owner();
    bool down = (win || lose || reveal || cheats) && PlayerPtr != NULL && TF_Game_Has_Keyboard() && alone;
    if (down && !_was_down) {
        if (win || lose) {
            if (TF_Scripted()) {
                win ? PlayerPtr->Flag_To_Win() : PlayerPtr->Flag_To_Lose();
            }
        } else if (cheats) {
            TF_Dev_Cheats_Set(!TF_Dev_Cheats());
            On_Message(TF_Dev_Cheats() ? "Test cheats ON" : "Test cheats OFF", 5.0f, -1);
        } else if (!PlayerPtr->IsVisionary) {
            TF_Reveal_Whole_Map(PlayerPtr);
            On_Message("Whole map revealed", 5.0f, -1);
        }
    }
    _was_down = down;
#if TF_BETA_BUILD
    if (!alone) {
        TF_Dev_Cheats_Set(false);
    }
#endif
}
#endif

// For a moment after a house's select-all order (its launcher's mod command 2, or the host's 'A' key), drops
// the harvesters and MCVs its launcher hands over; the launcher itself leaves out only the stock pair.
static bool TF_Select_All_Excludes(ObjectClass* object)
{
    long const until = (PlayerPtr != NULL) ? TF_SelectAllLatchUntil[PlayerPtr->Class->House] : 0;
    if (until == 0 || (long)Frame > until) {
        return false;
    }
    return (object->What_Am_I() == RTTI_UNIT)
           && (((UnitClass*)object)->Class->IsToHarvest || ((UnitClass*)object)->Class->Is_MCV());
}

// The on-screen difficulty announcements, queued when the tiers are applied and shown from CNC_Advance_Instance
// once the match renders.
static char TFHelloPending[MAX_PLAYERS][128];
static int TFHelloPendingCount = 0;

// Player-facing side name for the on-screen difficulty readout.
static const char* TF_Side_Name(HousesType act_like)
{
    switch (act_like) {
    case HOUSE_GERMANY:
        return "TS GDI";
    case HOUSE_GOOD:
        return "GDI";
    case HOUSE_BAD:
        return "Nod";
    case HOUSE_USSR:
    case HOUSE_UKRAINE:
        return "Soviet";
    default:
        return "Allied";
    }
}

// Lobby color name for the on-screen difficulty readout.
static const char* TF_Color_Name(PlayerColorType color)
{
    switch (color) {
    case PCOLOR_GOLD:
        return "Gold";
    case PCOLOR_LTBLUE:
        return "Teal";
    case PCOLOR_RED:
        return "Red";
    case PCOLOR_GREEN:
        return "Green";
    case PCOLOR_ORANGE:
        return "Orange";
    case PCOLOR_GREY:
        return "Grey";
    case PCOLOR_BLUE:
        return "Blue";
    case PCOLOR_BROWN:
        return "Brown";
    default:
        return "Unknown";
    }
}

/**************************************************************************************************
 * CNC_Advance_Instance -- Process one logic frame
 *
 * In:
 *
 * Out:  Is game still playing?
 *
 *
 *
 * History: 1/7/2019 5:20PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) bool __cdecl CNC_Advance_Instance(uint64 player_id)
{
    // DLLExportClass::Set_Event_Callback(event_callback);

    if (Frame <= 10) { // Don't spam forever, but useful to know that we actually started advancing
        GlyphX_Debug_Print("CNC_Advance_Instance - RA");
    }

    /*
    ** Shouldn't really need to do this, but I like the idea of always running the main loop in the context of the same
    *player.
    ** Might make tbe bugs more repeatable and consistent. ST - 3/15/2019 11:58AM
    */
    if (player_id != 0) {
        DLLExportClass::Set_Player_Context(player_id);
    } else {
        DLLExportClass::Set_Player_Context(DLLExportClass::GlyphxPlayerIDs[0]);
    }

    // TF: per-frame mod work. The lobby re-scan runs before the announcement flush so its results show this frame;
    // announcements wait for frame 30, as messages sent before the match renders are dropped.
    TF_Lobby_Difficulty_Retry();

    TF_Crest_Tick();

    TF_Tell_Launchers_Tick();

    TF_Deploy_Key_Tick();

    TF_Home_Key_Tick();

#if TF_TEST_KEYS
    TF_Test_Keys_Tick();
#endif

    TF_Sensor_Tick();

    TF_Pack_Notice_Tick();

    TF_Dev_Tunneller_Tick();

    if (TFHelloPendingCount > 0 && Frame >= 30) {
        for (int hello_index = 0; hello_index < TFHelloPendingCount; hello_index++) {
            On_Message(TFHelloPending[hello_index], 30.0f, -1);
        }
        TFHelloPendingCount = 0;
    }

    /*
    ** Restore special from backup
    */
    if (SpecialBackup != NULL) {
        memcpy(&Special, SpecialBackup, sizeof(SpecialClass));
    }

#ifdef FIXIT_CSII //	checked - ajw 9/28/98
    TimeQuake = PendingTimeQuake;
    PendingTimeQuake = false;
#else
    TimeQuake = false;
#endif

    /*
    ** Allocate extra memory for uncompressed shapes as needed
    */
    Reallocate_Big_Shape_Buffer();

    /*
    **	If there is no theme playing, but it looks like one is required, then start one
    **	playing. This is usually the symptom of there being no transition score.
    */
    // if (SampleType && Theme.What_Is_Playing() == THEME_NONE) {
    //	Theme.Queue_Song(THEME_PICK_ANOTHER);
    //}

    /*
    **	Update the display, unless we're inside a dialog.
    */
    // if (SpecialDialog == SDLG_NONE && GameInFocus) {

    // WWMouse->Erase_Mouse(&HidPage, TRUE);
    // Map.Input(input, x, y);
    // if (input) {
    //	Keyboard_Process(input);
    //}
    /*
    ** The main loop passes these in uninitialized. ST - 2/7/2019 4:36PM
    */
    KeyNumType input = KN_NONE; // Player input.
    int x = 0;
    int y = 0;
    Map.Input(input, x, y);
    // if (input) {
    //	Keyboard_Process(input);
    //}

    if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {
        /*
        ** Process the sidebar. ST - 4/18/2019 11:59AM
        */
        HouseClass* old_player_ptr = PlayerPtr;
        for (int i = 0; i < MULTIPLAYER_COUNT; i++) {
            HouseClass* player_ptr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
            DLLExportClass::Logic_Switch_Player_Context(player_ptr);
            Sidebar_Glyphx_AI(player_ptr, input);
        }
        DLLExportClass::Logic_Switch_Player_Context(old_player_ptr);
    }

    //}

    /*
    ** Sort the map's ground layer by y-coordinate value.  This is done
    ** outside the IsToRedraw check, for the purposes of game sync'ing
    ** between machines; this way, all machines will sort the Map's
    ** layer in the same way, and any processing done that's based on
    ** the order of this layer will sync on different machines.
    */
    Map.Layer[LAYER_GROUND].Sort();

    /*
    **	AI logic operations are performed here.
    */
    // Skip this block of code on first update of single-player games. This helps prevents trigger generated messages on
    // the first update from being lost during loading screen or movie. - LLL
    static bool FirstUpdate = GAME_TO_PLAY != GAME_GLYPHX_MULTIPLAYER;
    ;
    if (!FirstUpdate) {
        HouseClass* old_player_ptr = PlayerPtr;
        Logic.Clear_Recently_Created_Bits();
        Logic.AI();
        DLLExportClass::Logic_Switch_Player_Context(old_player_ptr);
    }
    FirstUpdate = false;

    TimeQuake = false;
#ifdef FIXIT_CSII //	checked - ajw 9/28/98
    if (!PendingTimeQuake) {
        TimeQuakeCenter = 0;
    }
#endif

    /*
    **	Manage the inter-player message list.  If Manage() returns true, it means
    **	a message has expired & been removed, and the entire map must be updated.
    */
    if (Session.Messages.Manage()) {
        HiddenPage.Clear();
        Map.Flag_To_Redraw(true);
    }

    /*
    **	Process all commands that are ready to be processed.
    */
    if (GAME_TO_PLAY == GAME_NORMAL) {
        Queue_AI();
    } else {
        if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {
            DLLExportClass::Glyphx_Queue_AI();

            /*
            ** Process the sidebar. ST - 3/22/2019 2:07PM
            */
            for (int i = 0; i < MULTIPLAYER_COUNT; i++) {
                HouseClass* player_ptr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
                Sidebar_Glyphx_Recalc(player_ptr);
            }
        }
    }

    /*
    **	Keep track of elapsed time in the game.
    */
    // Score.ElapsedTime += TIMER_SECOND / TICKS_PER_SECOND;

    /*
    **	Perform any win/lose code as indicated by the global control flags.
    */
    /*
    **	Check for player wins or loses according to global event flag.
    */
    if (PlayerWins) {

        // WWMouse->Erase_Mouse(&HidPage, TRUE);
        PlayerLoses = false;
        PlayerWins = false;
        PlayerRestarts = false;
        Map.Help_Text(TXT_NONE);
        GlyphX_Debug_Print("PlayerWins = true");

        // TF: a co-op mission ends as a mission, every human player winning or losing together.
        if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER && TF_Coop_Mission()) {
            DLLExportClass::On_Coop_Game_Over(true);
        } else if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {
            DLLExportClass::On_Multiplayer_Game_Over();
        } else {
            DLLExportClass::On_Game_Over(player_id, true);
        }

        // DLLExportClass::Set_Event_Callback(NULL);
        return false;
    }
    if (PlayerLoses) {

        // WWMouse->Erase_Mouse(&HidPage, TRUE);
        PlayerWins = false;
        PlayerLoses = false;
        PlayerRestarts = false;
        Map.Help_Text(TXT_NONE);
        GlyphX_Debug_Print("PlayerLoses = true");

        // TF: a co-op mission ends as a mission, every human player winning or losing together.
        if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER && TF_Coop_Mission()) {
            DLLExportClass::On_Coop_Game_Over(false);
        } else if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {
            DLLExportClass::On_Multiplayer_Game_Over();
        } else {
            DLLExportClass::On_Game_Over(player_id, false);
        }

        // DLLExportClass::Set_Event_Callback(NULL);
        return false;
    }

    /*
    **	The frame logic has been completed. Increment the frame
    **	counter.
    */
    Frame++;

    /*
    ** Very rarely, the human players will get a message from the computer.
    **
    ** This was disabled in the RA source code, so copying over the functionality from TD
    */
    if (GAME_TO_PLAY != GAME_NORMAL && Session.Options.Ghosts && IRandom(0, 10000) == 1) {
        DLLExportClass::Computer_Message(false);
    }

    if (ProgEndCalled) {
        GlyphX_Debug_Print("ProgEndCalled - GameActive = false");
        GameActive = false;
    }

    // TF: the classic page is never drawn; CNC_Get_Visible_Page answers without it.

    // Sync_Delay();
    // DLLExportClass::Set_Event_Callback(NULL);
    Color_Cycle();

    /*
    ** Don't respect GameActive. Game will end in multiplayer on win/loss
    */
    if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {
        return true;
    }

    return (GameActive);
}

/**************************************************************************************************
 * CNC_Save_Load -- Process a save or load game action
 *
 * In:
 *
 * Out:  Success?
 *
 *
 *
 * History: 1/7/2019 5:20PM - ST
 **************************************************************************************************/
// With Classic AI on, every skirmish computer house plays at vanilla's IQ, a loaded save's houses included.
static void TF_Classic_AI_IQ(void)
{
    for (int index = 0; TF_AI_Classic() && index < Houses.Count(); index++) {
        HouseClass* housep = Houses.Ptr(index);
        if (housep != NULL && housep->IsActive && !housep->IsHuman && housep->Class->House >= HOUSE_MULTI1) {
            housep->IQ = Rule.MaxIQ;
        }
    }
}

extern "C" __declspec(dllexport) bool __cdecl CNC_Save_Load(bool save,
                                                            const char* file_path_and_name,
                                                            const char* game_type)
{
    bool result = false;

    if (save) {
        result = Save_Game(file_path_and_name, "internal");
    } else {

        if (game_type == NULL) {
            return false;
        }

        if (stricmp(game_type, "GAME_NORMAL") == 0) {
            GAME_TO_PLAY = GAME_NORMAL;
        } else {
            if (stricmp(game_type, "GAME_GLYPHX_MULTIPLAYER") == 0) {
                GAME_TO_PLAY = GAME_GLYPHX_MULTIPLAYER;
                // ScenPlayer = SCEN_PLAYER_MPLAYER;
            } else {
                return false;
            }
        }

        while (Session.Players.Count() > 0) {
            delete Session.Players[0];
            Session.Players.Delete(Session.Players[0]);
        }

        // TF: a loaded save plays by the player's switches as they stand now.
        TF_Settings_Load(GAME_TO_PLAY == GAME_NORMAL);
        result = Load_Game(file_path_and_name);

        if (result == false) {
            return false;
        }
        // TF: a save keeps each computer house's IQ, so Classic AI sets vanilla's again.
        TF_Classic_AI_IQ();

        DLLExportClass::Set_Player_Context(DLLExportClass::GlyphxPlayerIDs[0], true);
        DLLExportClass::Cancel_Placement(DLLExportClass::GlyphxPlayerIDs[0], -1, -1);
        Set_Logic_Page(SeenBuff);
        VisiblePage.Clear();
        Map.Flag_To_Redraw(true);
        if (DLLExportClass::Legacy_Render_Enabled()) {
            Map.Render();
        }
        Set_Palette(GamePalette.Get_Data());
    }

    return result;
}

// Per-slot lobby AI difficulty, read from ClientG's AIPLAYERn records: the client passes the DLL no per-slot
// value. Read-only; a failed read leaves the global tier (docs/lobby-difficulty-ram-spike.md).

#if TF_DEV_BUILD // TF_AI_DIAG -- raw record dump.
/*
**	Per-scan budget for the raw record dump below. Every candidate the signature scan
**	walks is logged with the gate that rejected it, so an array that is correct but
**	discarded is visible in the log rather than silently dropped. Reset per scan.
*/
static int TF_LobbyDiagBudget = 0;
static int TF_LobbyDiagHits = 0;

static void TF_Log_Lobby_Record(int k, int n, int team, int diff, int color, int rec_house, const char* verdict)
{
    if (TF_LobbyDiagBudget <= 0) {
        return;
    }
    TF_LobbyDiagBudget--;
    FILE* f = TF_AI_Diag_File();
    if (f == NULL) {
        return;
    }
    fprintf(f,
            "  LOBBYREC k=%d n=%d team=%d diff=%d color=%d house=%d expect_color=%d "
            "expect_house=%d -> %s\n",
            k,
            n,
            team,
            diff,
            color,
            rec_house,
            (n >= 1 && n <= TF_LOBBY_MAX_AI_SLOTS) ? TF_LobbyAIColorBySlot[n] : -1,
            (n >= 1 && n <= TF_LOBBY_MAX_AI_SLOTS) ? TF_LobbyAIHouseBySlot[n] : -1,
            verdict);
    fflush(f);
}
#endif

// True when the record at r is a human player's in this lobby, of a colour not in seen_colours: no difficulty, the
// AI flag clear, a team in range and a human's colour. Adds its colour to seen_colours.
static bool TF_Lobby_Record_Is_Human(const unsigned char* r, unsigned* seen_colours)
{
    int team, diff, color;
    memcpy(&team, r + TF_LOBBY_OFF_TEAM, sizeof(team));
    memcpy(&diff, r + TF_LOBBY_OFF_DIFF, sizeof(diff));
    memcpy(&color, r + TF_LOBBY_OFF_COLOR, sizeof(color));
    if (diff != 0 || r[TF_LOBBY_OFF_IS_AI] != 0 || team < 0 || team > TF_LOBBY_MAX_TEAM || color < 0
        || color >= TF_LOBBY_MAX_COLORS || (TF_LobbyHumanColorMask & (1u << color)) == 0
        || (*seen_colours & (1u << color)) != 0) {
        return false;
    }
    *seen_colours |= (1u << color);
    return true;
}

// Validates the records in rec, stopping at the first bad one and stepping over humans' records between AIs, whose
// colours human_colours collects: fills diff_by_n[], found_mask and humans_between, and returns the AI count.
static int TF_Validate_Lobby_Records(const unsigned char* rec,
                                     SIZE_T len,
                                     int* diff_by_n,
                                     unsigned* found_mask,
                                     int* humans_between,
                                     unsigned* human_colours)
{
    int count = 0;
    int prev_n = 0;
    int pending_humans = 0;
    *found_mask = 0;
    *humans_between = 0;
    for (int k = 0; k < TF_LOBBY_MAX_AI_SLOTS; k++) {
        SIZE_T base = (SIZE_T)k * TF_LOBBY_RECORD_STRIDE;
        if (base + TF_LOBBY_RECORD_STRIDE > len) {
            break;
        }
        const unsigned char* r = rec + base;
        char name[16];
        memcpy(name, r, sizeof(name) - 1);
        name[sizeof(name) - 1] = 0;
        int n = 0;
        char tail = 0;
        if (sscanf(name, "AIPLAYER%d%c", &n, &tail) != 1) {
            bool roster_done = (*found_mask & TF_LobbyAIRosterMask) == TF_LobbyAIRosterMask;
            bool human = count > 0 && !roster_done && *humans_between + pending_humans < TF_HumanPlayerCount
                         && TF_Lobby_Record_Is_Human(r, human_colours);
#if TF_DEV_BUILD
            if (count > 0 && !roster_done) {
                TF_Log_Lobby_Record(k, -1, -1, -1, -1, -1, human ? "skip human" : "REJECT name");
            }
#endif
            if (!human) {
                break;
            }
            pending_humans++;
            continue;
        }
        if (n < 1 || n > TF_LOBBY_MAX_AI_SLOTS || n <= prev_n) {
#if TF_DEV_BUILD
            TF_Log_Lobby_Record(k, n, -1, -1, -1, -1, "REJECT name-order");
#endif
            break;
        }
        char expected[16];
        int name_len = snprintf(expected, sizeof(expected), "AIPLAYER%d", n);
        if (memcmp(r, expected, name_len + 1) != 0) {
            break;
        }
        int team, diff, color;
        memcpy(&team, r + TF_LOBBY_OFF_TEAM, sizeof(team));
        memcpy(&diff, r + TF_LOBBY_OFF_DIFF, sizeof(diff));
        memcpy(&color, r + TF_LOBBY_OFF_COLOR, sizeof(color));
        int rec_house = 0;
        memcpy(&rec_house, r + TF_LOBBY_OFF_HOUSE, sizeof(rec_house));
        if (team < 0 || team > TF_LOBBY_MAX_TEAM || diff < 1 || diff > 3 || color < 0
            || color >= TF_LOBBY_MAX_COLORS) {
#if TF_DEV_BUILD
            TF_Log_Lobby_Record(k, n, team, diff, color, rec_house, "REJECT range");
#endif
            break;
        }
        if (TF_LobbyAIColorBySlot[n] >= 0 && TF_LobbyAIColorBySlot[n] != color) {
#if TF_DEV_BUILD
            TF_Log_Lobby_Record(k, n, team, diff, color, rec_house, "REJECT colour-mismatch");
#endif
            break;
        }
        if (TF_LobbyAIHouseBySlot[n] >= 0 && rec_house != TF_LOBBY_HOUSE_RANDOM
            && rec_house >= TF_LOBBY_HOUSE_BIAS
            && rec_house <= TF_LOBBY_HOUSE_BIAS + (int)HOUSE_TURKEY
            && rec_house - TF_LOBBY_HOUSE_BIAS != TF_LobbyAIHouseBySlot[n]) {
#if TF_DEV_BUILD
            TF_Log_Lobby_Record(k, n, team, diff, color, rec_house, "REJECT house-mismatch");
#endif
            break;
        }
#if TF_DEV_BUILD
        TF_Log_Lobby_Record(k, n, team, diff, color, rec_house, "accept");
#endif

        diff_by_n[n] = diff;
        *found_mask |= (1u << n);
        prev_n = n;
        count++;
        *humans_between += pending_humans;
        pending_humans = 0;
    }
    return count;
}

// Every validated full-roster array a scan finds, for the ambiguity resolver (docs/lobby-ambiguity-findings.md).
// pre, rec2 and the region fields feed only the dev-build log.
#define TF_LOBBY_MAX_CANDIDATES 24
#define TF_LOBBY_PRE_BYTES 32
struct TF_LobbyCandRec {
    DWORD pid;
    SIZE_T address; // abs addr of the anchor "AIPLAYERn" signature = candidate base
    SIZE_T region_base;
    SIZE_T region_size;
    DWORD protect;
    int diff[TF_LOBBY_MAX_AI_SLOTS + 1];
    int humans_before; // humans' records directly before the anchor
    bool pre_ok;
    unsigned char pre[TF_LOBBY_PRE_BYTES];
    unsigned char rec2[2 * TF_LOBBY_RECORD_STRIDE]; // anchor record + the one after it
};
static TF_LobbyCandRec TF_LobbyCands[TF_LOBBY_MAX_CANDIDATES];
static int TF_LobbyCandN = 0;
static DWORD TF_LobbyScanPid = 0; // pid of the process currently being scanned

// Counts the aligned 32-bit words in pid's private writable memory that fall in [lo, hi), recording up to
// max_hits of their addresses in hit_addrs. Returns -1 if the process cannot be opened.
static int TF_Count_Referrers(DWORD pid, SIZE_T lo, SIZE_T hi, unsigned char* scratch, SIZE_T scratch_size,
                              SIZE_T* hit_addrs = NULL, int max_hits = 0, int* hit_count = NULL)
{
    HANDLE proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (proc == NULL) {
        return -1;
    }
    unsigned int wlo = (unsigned int)lo;
    unsigned int whi = (unsigned int)hi;
    int refs = 0;
    SIZE_T addr = 0;
    MEMORY_BASIC_INFORMATION mbi;
    while (VirtualQueryEx(proc, (LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
        SIZE_T region_base = (SIZE_T)mbi.BaseAddress;
        SIZE_T region_size = mbi.RegionSize;
        bool scannable = (mbi.State == MEM_COMMIT) && (mbi.Type == MEM_PRIVATE)
                         && (mbi.Protect == PAGE_READWRITE || mbi.Protect == PAGE_EXECUTE_READWRITE)
                         && region_size <= ((SIZE_T)512 << 20);
        if (scannable) {
            for (SIZE_T off = 0; off < region_size; off += scratch_size) {
                SIZE_T want_bytes = region_size - off;
                if (want_bytes > scratch_size) {
                    want_bytes = scratch_size;
                }
                SIZE_T got = 0;
                ReadProcessMemory(proc, (LPCVOID)(region_base + off), scratch, want_bytes, &got);
                for (SIZE_T i = 0; i + 4 <= got; i += 4) {
                    unsigned int v;
                    memcpy(&v, scratch + i, 4);
                    if (v >= wlo && v < whi) {
                        if (hit_addrs != NULL && hit_count != NULL && *hit_count < max_hits) {
                            hit_addrs[(*hit_count)++] = region_base + off + i;
                        }
                        refs++;
                    }
                }
            }
        }
        SIZE_T next = region_base + region_size;
        if (next <= addr) {
            break;
        }
        addr = next;
    }
    CloseHandle(proc);
    return refs;
}

// A vector triple: a referrer to the live lobby array holds its begin, end and capacity pointers, and
// (end - begin) / 0xA8 is the match's player count. A stale copy carries none.
#define TF_LOBBY_MAX_TRIPLES 8
struct TF_VecTriple {
    SIZE_T ref;              // address of the begin-pointer word inside the client
    unsigned int begin;
    unsigned int end;
    unsigned int cap;
    int nplayers;            // (end - begin) / stride; -1 = not stride-aligned
    bool ok;                 // structurally valid AND sized to this match's roster
};

// Reads the 12 bytes at ref as a vector triple over base, filling out even on a reject. True when the triple
// begins at base and spans expected_players records.
static bool TF_Read_Vector_Triple(HANDLE proc, SIZE_T ref, SIZE_T base, int expected_players, TF_VecTriple* out)
{
    out->ref = ref;
    out->begin = 0;
    out->end = 0;
    out->cap = 0;
    out->nplayers = -1;
    out->ok = false;
    unsigned int trip[3];
    SIZE_T got = 0;
    if (!ReadProcessMemory(proc, (LPCVOID)ref, trip, sizeof(trip), &got) || got != sizeof(trip)) {
        return false;
    }
    out->begin = trip[0];
    out->end = trip[1];
    out->cap = trip[2];
    if (out->begin != (unsigned int)base || out->end <= out->begin || out->cap < out->end) {
        return false;
    }
    unsigned int span = out->end - out->begin;
    if (span % TF_LOBBY_RECORD_STRIDE != 0) {
        return false;
    }
    out->nplayers = (int)(span / TF_LOBBY_RECORD_STRIDE);
    out->ok = (out->nplayers == expected_players);
    return out->ok;
}

// Do two registered candidates carry the same difficulty over the roster slots?
static bool TF_Cand_Same_Vec(int a, int b, unsigned roster)
{
    for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) {
        if ((roster & (1u << n)) && TF_LobbyCands[a].diff[n] != TF_LobbyCands[b].diff[n]) {
            return false;
        }
    }
    return true;
}

// Picks the live one of disagreeing candidates: vector triple (V), exact referrer (R), freshness (F), strict
// majority (M), else 'U' and the caller fails closed. Fills out[] (docs/lobby-ambiguity-findings.md).
static char TF_Resolve_Lobby_Ambiguity(const int* vecref, const int* refeq, const int* refwin,
                                       int ncand, unsigned roster, int* out)
{
    int vrep = -1;
    bool vconflict = false;
    for (int c = 0; c < ncand; c++) {
        if (vecref[c] > 0) {
            if (vrep < 0) {
                vrep = c;
            } else if (!TF_Cand_Same_Vec(vrep, c, roster)) {
                vconflict = true;
            }
        }
    }
    if (vrep >= 0 && !vconflict) {
        for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) out[n] = TF_LobbyCands[vrep].diff[n];
        return 'V';
    }

    int rep = -1;
    bool conflict = false;
    for (int c = 0; c < ncand; c++) {
        if (refeq[c] > 0) {
            if (rep < 0) {
                rep = c;
            } else if (!TF_Cand_Same_Vec(rep, c, roster)) {
                conflict = true;
            }
        }
    }
    if (rep >= 0 && !conflict) {
        for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) out[n] = TF_LobbyCands[rep].diff[n];
        return 'R';
    }

    int minrw = 0x7fffffff;
    for (int c = 0; c < ncand; c++) if (refwin[c] < minrw) minrw = refwin[c];
    int thresh = minrw * 4 + 2;
    int frep = -1;
    bool fconf = false;
    for (int c = 0; c < ncand; c++) {
        if (refwin[c] <= thresh) {
            if (frep < 0) {
                frep = c;
            } else if (!TF_Cand_Same_Vec(frep, c, roster)) {
                fconf = true;
            }
        }
    }
    if (frep >= 0 && !fconf) {
        for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) out[n] = TF_LobbyCands[frep].diff[n];
        return 'F';
    }

    int bestc = -1, bestn = 0;
    for (int c = 0; c < ncand; c++) {
        int cnt = 0;
        for (int d = 0; d < ncand; d++) if (TF_Cand_Same_Vec(c, d, roster)) cnt++;
        if (cnt > bestn) { bestn = cnt; bestc = c; }
    }
    if (bestc >= 0) {
        bool tie = false;
        for (int c = 0; c < ncand && !tie; c++) {
            if (TF_Cand_Same_Vec(bestc, c, roster)) continue;
            int cnt = 0;
            for (int d = 0; d < ncand; d++) if (TF_Cand_Same_Vec(c, d, roster)) cnt++;
            if (cnt >= bestn) tie = true;
        }
        if (!tie) {
            for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) out[n] = TF_LobbyCands[bestc].diff[n];
            return 'M';
        }
    }
    return 'U';
}

static bool TF_Read_Remote(HANDLE proc, SIZE_T at, void* out, SIZE_T len);

// Counts the human records directly before the record at anchor in proc, reading back one record at a time, at
// most max_humans; the vector triple's base is that many records before the anchor.
static int TF_Lobby_Humans_Before(HANDLE proc, SIZE_T anchor, int max_humans)
{
    unsigned char rec[TF_LOBBY_RECORD_STRIDE];
    unsigned seen = 0;
    int humans = 0;
    while (humans < max_humans && anchor >= (SIZE_T)(humans + 1) * TF_LOBBY_RECORD_STRIDE
           && TF_Read_Remote(proc, anchor - (SIZE_T)(humans + 1) * TF_LOBBY_RECORD_STRIDE, rec, sizeof(rec))
           && TF_Lobby_Record_Is_Human(rec, &seen)) {
        humans++;
    }
    return humans;
}

// The PE timestamp of ClientG 1.153, whose fixed addresses TF reads, then its lobby managers, each held by a
// fixed pointer, and their player vectors; docs/lobby-difficulty-ram-spike.md.
#define TF_CLIENTG_STAMP 0x6706BD87
struct TF_LobbyVectorSite
{
    SIZE_T manager; // fixed address of the manager pointer
    SIZE_T vector;  // offset of the player vector's begin, end following
    SIZE_T state;   // offset of the lobby state, 0 = none
    int hosting;    // state value when this machine hosts
};
enum
{
    TF_SKIRMISH_SITE,
    TF_LAN_SITE
};
static const TF_LobbyVectorSite TF_LOBBY_VECTOR_SITES[] = {
    {0x1FA5A6C, 0x4C, 0, 0},                                        // SkirmishGameManagerClass
    {TF_LAN_MANAGER, TF_LAN_PLAYERS, TF_LAN_STATE, TF_LAN_HOSTING}, // LANMultiplayerManagerClass
};

// Reads len bytes at another process's address; false unless all of them arrive.
static bool TF_Read_Remote(HANDLE proc, SIZE_T at, void* out, SIZE_T len)
{
    SIZE_T got = 0;
    return ReadProcessMemory(proc, (LPCVOID)at, out, len, &got) && got == len;
}

// True when proc is the ClientG build whose fixed addresses TF reads: its PE timestamp is TF_CLIENTG_STAMP.
static bool TF_ClientG_Is_Known(HANDLE proc)
{
    DWORD pe_offset = 0, stamp = 0;
    return TF_Read_Remote(proc, 0x40003C, &pe_offset, 4) && TF_Read_Remote(proc, 0x400008 + pe_offset, &stamp, 4)
           && stamp == TF_CLIENTG_STAMP;
}

// Reads the AI difficulties straight from one lobby manager's player vector in proc into diff_by_n[], when the
// vector holds exactly this match's players in slot order. Returns false when it doesn't.
static bool TF_Read_Lobby_Vector(HANDLE proc, const TF_LobbyVectorSite& site, int roster_ais, int* diff_by_n)
{
    DWORD manager = 0;
    if (!TF_Read_Remote(proc, site.manager, &manager, sizeof(manager)) || manager == 0) {
        return false;
    }
    if (site.state != 0) {
        int state = 0;
        if (!TF_Read_Remote(proc, manager + site.state, &state, 4) || state != site.hosting) {
            return false;
        }
    }
    DWORD span[2] = {0, 0};
    if (!TF_Read_Remote(proc, manager + site.vector, span, sizeof(span)) || span[1] <= span[0]) {
        return false;
    }
    SIZE_T bytes = span[1] - span[0];
    int players = TF_HumanPlayerCount + roster_ais;
    if (bytes != (SIZE_T)players * TF_LOBBY_RECORD_STRIDE || players > TF_LOBBY_MAX_AI_SLOTS) {
        return false;
    }
    unsigned char rec[TF_LOBBY_MAX_AI_SLOTS * TF_LOBBY_RECORD_STRIDE];
    if (!TF_Read_Remote(proc, span[0], rec, bytes)) {
        return false;
    }
    unsigned seen = 0;
    int first_ai = 0;
    while (first_ai < players && memcmp(rec + first_ai * TF_LOBBY_RECORD_STRIDE, "AIPLAYER", 8) != 0) {
        if (!TF_Lobby_Record_Is_Human(rec + first_ai * TF_LOBBY_RECORD_STRIDE, &seen)) {
            return false;
        }
        first_ai++;
    }
    unsigned mask = 0;
    int humans_between = 0;
    int count = TF_Validate_Lobby_Records(rec + first_ai * TF_LOBBY_RECORD_STRIDE,
                                          bytes - (SIZE_T)first_ai * TF_LOBBY_RECORD_STRIDE,
                                          diff_by_n,
                                          &mask,
                                          &humans_between,
                                          &seen);
    if (count != roster_ais || (mask & TF_LobbyAIRosterMask) != TF_LobbyAIRosterMask) {
        return false;
    }
    for (int k = first_ai + roster_ais + humans_between; k < players; k++) {
        if (!TF_Lobby_Record_Is_Human(rec + k * TF_LOBBY_RECORD_STRIDE, &seen)) {
            return false;
        }
    }
    return true;
}

// The number of AIs in this match's lobby roster.
static int TF_Lobby_Roster_AI_Count(void)
{
    int roster_ais = 0;
    for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) {
        if (TF_LobbyAIRosterMask & (1u << n)) {
            roster_ais++;
        }
    }
    return roster_ais;
}

// Reads the difficulties from whichever lobby manager in proc holds this match, into best[]. Returns false when
// none does, or two disagree, and the caller scans instead.
static bool TF_Read_Lobby_Vectors(HANDLE proc, int* best)
{
    if (!TF_ClientG_Is_Known(proc)) {
        return false;
    }
    int roster_ais = TF_Lobby_Roster_AI_Count();
    bool found = false;
    int read[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
    for (size_t i = 0; i < sizeof(TF_LOBBY_VECTOR_SITES) / sizeof(TF_LOBBY_VECTOR_SITES[0]); i++) {
        int diff[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
        if (!TF_Read_Lobby_Vector(proc, TF_LOBBY_VECTOR_SITES[i], roster_ais, diff)) {
            continue;
        }
        if (found) {
            for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) {
                if ((TF_LobbyAIRosterMask & (1u << n)) && read[n] != diff[n]) {
                    return false;
                }
            }
        }
        memcpy(read, diff, sizeof(diff));
        found = true;
    }
    if (found) {
        memcpy(best, read, sizeof(read));
    }
    return found;
}

// Reads the colours of the humans in the LAN lobby this machine hosts, in slot order, into colors[]. Returns how
// many, or 0 unless the lobby holds this match's humans.
static int TF_Read_Lobby_Human_Colors(HANDLE proc, int* colors, int max)
{
    const TF_LobbyVectorSite& site = TF_LOBBY_VECTOR_SITES[TF_LAN_SITE];
    DWORD manager = 0;
    int state = 0;
    DWORD span[2] = {0, 0};
    if (!TF_ClientG_Is_Known(proc) || !TF_Read_Remote(proc, site.manager, &manager, sizeof(manager)) || manager == 0
        || !TF_Read_Remote(proc, manager + site.state, &state, 4) || state != site.hosting
        || !TF_Read_Remote(proc, manager + site.vector, span, sizeof(span)) || span[1] <= span[0]) {
        return 0;
    }
    SIZE_T bytes = span[1] - span[0];
    unsigned char rec[TF_LOBBY_MAX_AI_SLOTS * TF_LOBBY_RECORD_STRIDE];
    if (bytes % TF_LOBBY_RECORD_STRIDE != 0 || bytes > sizeof(rec) || !TF_Read_Remote(proc, span[0], rec, bytes)) {
        return 0;
    }
    int count = 0;
    for (SIZE_T at = 0; at < bytes; at += TF_LOBBY_RECORD_STRIDE) {
        int color;
        memcpy(&color, rec + at + TF_LOBBY_OFF_COLOR, sizeof(color));
        if (rec[at + TF_LOBBY_OFF_IS_AI] == 0 && count < max && color >= 0 && color < TF_LOBBY_MAX_COLORS) {
            colors[count++] = color;
        }
    }
    return count == TF_HumanPlayerCount ? count : 0;
}

// The colours of this match's humans in lobby slot order, the host's first, from whichever ClientG hosts the LAN
// lobby. Returns how many, or 0 when none can be read.
static int TF_Lobby_Human_Colors(int* colors, int max)
{
    int count = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return 0;
    }
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    for (bool more = Process32FirstW(snap, &pe); more && count == 0; more = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, L"ClientG.exe") != 0) {
            continue;
        }
        HANDLE proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pe.th32ProcessID);
        if (proc != NULL) {
            count = TF_Read_Lobby_Human_Colors(proc, colors, max);
            CloseHandle(proc);
        }
    }
    CloseHandle(snap);
    return count;
}

// The order GlyphX_Assign_Houses seats Session.Players by, lowest first: the lobby colour, or in a co-op mission the
// humans' lobby slots, the host's first, else their lobby colours, then the lobby AI.
static void TF_Coop_Seat_Keys(int* keys)
{
    int slots[MAX_PLAYERS];
    int slot_of[MAX_PLAYERS];
    int humans = TF_Coop_Mission() ? TF_Lobby_Human_Colors(slots, MAX_PLAYERS) : 0;
    bool by_slot = humans > 0;
    for (int j = 0; j < Session.Players.Count(); j++) {
        slot_of[j] = 0;
        while (slot_of[j] < humans && slots[slot_of[j]] != Session.Players[j]->Player.Color) {
            slot_of[j]++;
        }
        by_slot = by_slot && (!MPlayerIsHuman[j] || slot_of[j] < humans);
    }
    for (int j = 0; j < Session.Players.Count(); j++) {
        int color = Session.Players[j]->Player.Color;
        if (!TF_Coop_Mission()) {
            keys[j] = color;
        } else if (!MPlayerIsHuman[j]) {
            keys[j] = TF_COOP_AI_ORDER + color;
        } else {
            keys[j] = by_slot ? slot_of[j] : color;
        }
    }
}

// Scans one ClientG's private writable memory for full-roster record arrays, registering each for the resolver;
// best takes the first one's difficulties and ambiguous is set when a later one disagrees on a roster slot.
static void TF_Scan_Process_For_Lobby_Difficulty(HANDLE proc,
                                                 int* best,
                                                 int* best_count,
                                                 bool* ambiguous,
                                                 unsigned char* scratch,
                                                 SIZE_T scratch_size)
{
    unsigned roster = TF_LobbyAIRosterMask;
    if (roster == 0) {
        return;
    }
    int anchor_n = 1;
    while ((roster & (1u << anchor_n)) == 0 && anchor_n < TF_LOBBY_MAX_AI_SLOTS) {
        anchor_n++;
    }
    char sig[16];
    SIZE_T sig_len = (SIZE_T)snprintf(sig, sizeof(sig), "AIPLAYER%d", anchor_n) + 1; // include NUL
    const SIZE_T overlap = 16; // signature must not straddle a chunk boundary
    SIZE_T addr = 0;
    MEMORY_BASIC_INFORMATION mbi;

    while (VirtualQueryEx(proc, (LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
        SIZE_T region_base = (SIZE_T)mbi.BaseAddress;
        SIZE_T region_size = mbi.RegionSize;
        bool scannable = (mbi.State == MEM_COMMIT) && (mbi.Type == MEM_PRIVATE)
                         && (mbi.Protect == PAGE_READWRITE || mbi.Protect == PAGE_EXECUTE_READWRITE)
                         && region_size <= ((SIZE_T)512 << 20);
        if (scannable) {
            for (SIZE_T off = 0; off < region_size; off += scratch_size - overlap) {
                SIZE_T want = region_size - off;
                if (want > scratch_size) {
                    want = scratch_size;
                }
                SIZE_T got = 0;
                ReadProcessMemory(proc, (LPCVOID)(region_base + off), scratch, want, &got);
                if (got < sig_len) {
                    continue;
                }
                for (SIZE_T i = 0; i + sig_len <= got; i++) {
                    if (memcmp(scratch + i, sig, sig_len) != 0) {
                        continue;
                    }
                    unsigned char rec[TF_LOBBY_MAX_AI_SLOTS * TF_LOBBY_RECORD_STRIDE];
                    SIZE_T rec_got = 0;
                    ReadProcessMemory(proc, (LPCVOID)(region_base + off + i), rec, sizeof(rec), &rec_got);
                    if (rec_got < TF_LOBBY_RECORD_STRIDE) {
                        continue;
                    }
                    int cand[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
                    unsigned cand_mask = 0;
                    int cand_humans_between = 0;
#if TF_DEV_BUILD
                    TF_LobbyDiagHits++;
#endif
                    unsigned cand_colours = 0;
                    int cand_count =
                        TF_Validate_Lobby_Records(rec, rec_got, cand, &cand_mask, &cand_humans_between, &cand_colours);
                    if (cand_count <= 0) {
                        continue;
                    }
                    if ((cand_mask & TF_LobbyAIRosterMask) != TF_LobbyAIRosterMask) {
#if TF_DEV_BUILD
                        TF_Log_Lobby_Record(-1,
                                            cand_count,
                                            (int)cand_mask,
                                            (int)TF_LobbyAIRosterMask,
                                            -1,
                                            -1,
                                            "DROP partial-roster");
#endif
                        continue;
                    }
                    if (TF_LobbyCandN < TF_LOBBY_MAX_CANDIDATES) {
                        TF_LobbyCandRec& c = TF_LobbyCands[TF_LobbyCandN++];
                        c.pid = TF_LobbyScanPid;
                        c.address = region_base + off + i;
                        c.region_base = region_base;
                        c.region_size = region_size;
                        c.protect = mbi.Protect;
                        memcpy(c.diff, cand, sizeof(c.diff));
                        c.humans_before =
                            TF_Lobby_Humans_Before(proc, c.address, TF_HumanPlayerCount - cand_humans_between);
                        memcpy(c.rec2, rec, sizeof(c.rec2));
                        c.pre_ok = false;
                        if (c.address >= TF_LOBBY_PRE_BYTES) {
                            SIZE_T pre_got = 0;
                            if (ReadProcessMemory(proc,
                                                  (LPCVOID)(c.address - TF_LOBBY_PRE_BYTES),
                                                  c.pre,
                                                  TF_LOBBY_PRE_BYTES,
                                                  &pre_got)
                                && pre_got == TF_LOBBY_PRE_BYTES) {
                                c.pre_ok = true;
                            }
                        }
                    }
                    if (*best_count == 0) {
                        memcpy(best, cand, (TF_LOBBY_MAX_AI_SLOTS + 1) * sizeof(int));
                        *best_count = cand_count;
                    } else {
                        for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) {
                            if ((TF_LobbyAIRosterMask & (1u << n)) && best[n] != cand[n]) {
                                *ambiguous = true;
                            }
                        }
                    }
                }
            }
        }
        SIZE_T next = region_base + region_size;
        if (next <= addr) {
            break;
        }
        addr = next;
    }
}

// Reads the lobby's per-slot AI difficulties from ClientG into diff_by_slot[] (1 Easy, 2 Medium, 3 Hard,
// 0 none). Returns the roster slots read; 0 = failed, and the caller keeps the global tier.
static int TF_Read_Lobby_AI_Difficulties(int* diff_by_slot)
{
    int best[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
    int best_count = 0;
    bool ambiguous = false;
#if TF_DEV_BUILD
    bool from_vector = false;
#endif

    // Static: a 1 MB buffer would overflow the game's 1 MB thread stack.
    static unsigned char scratch[1 << 20];

    TF_LobbyCandN = 0;
#if TF_DEV_BUILD
    TF_LobbyDiagBudget = 48;
    TF_LobbyDiagHits = 0;
#endif

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return 0;
    }
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    int procs_seen = 0;
    int procs_opened = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"ClientG.exe") != 0) {
                continue;
            }
            procs_seen++;
            HANDLE proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pe.th32ProcessID);
            if (proc == NULL) {
                continue;
            }
            procs_opened++;
            TF_LobbyScanPid = pe.th32ProcessID;
            if (TF_Read_Lobby_Vectors(proc, best)) {
#if TF_DEV_BUILD
                from_vector = true;
#endif
                best_count = 1;
                ambiguous = false;
                TF_LobbyCandN = 0;
                CloseHandle(proc);
                break;
            }
            TF_Scan_Process_For_Lobby_Difficulty(proc, best, &best_count, &ambiguous, scratch, sizeof(scratch));
            CloseHandle(proc);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);

#if TF_DEV_BUILD // TF_AI_DIAG -- scan outcome, logged whether or not anything was read.
    {
        FILE* f = TF_AI_Diag_File();
        if (f != NULL) {
            fprintf(f,
                    "  LOBBYSCAN site=%d frame=%d procs=%d/%d vector=%d sighits=%d best_count=%d ambiguous=%d "
                    "roster=%08x\n",
                    TF_LobbyProbeTag,
                    (int)Frame,
                    procs_opened,
                    procs_seen,
                    (int)from_vector,
                    TF_LobbyDiagHits,
                    best_count,
                    (int)ambiguous,
                    TF_LobbyAIRosterMask);
            fflush(f);
        }
    }
#endif

    static int cand_vecref[TF_LOBBY_MAX_CANDIDATES];
    static int cand_refeq[TF_LOBBY_MAX_CANDIDATES];
    static int cand_refwin[TF_LOBBY_MAX_CANDIDATES];
    static SIZE_T cand_base[TF_LOBBY_MAX_CANDIDATES];
    static TF_VecTriple cand_trip[TF_LOBBY_MAX_CANDIDATES][TF_LOBBY_MAX_TRIPLES];
    static int cand_ntrip[TF_LOBBY_MAX_CANDIDATES];
    int resolved[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
    char branch = 'U';
    for (int a = 0; a < TF_LOBBY_MAX_CANDIDATES; a++) {
        cand_vecref[a] = -1;
        cand_refeq[a] = -1;
        cand_refwin[a] = -1;
        cand_base[a] = 0;
        cand_ntrip[a] = 0;
    }
    if (ambiguous && TF_LobbyCandN > 0) {
        int expected_players = TF_HumanPlayerCount + TF_Lobby_Roster_AI_Count();
        for (int a = 0; a < TF_LobbyCandN; a++) {
            TF_LobbyCandRec& c = TF_LobbyCands[a];
            SIZE_T back = (SIZE_T)c.humans_before * TF_LOBBY_RECORD_STRIDE;
            cand_vecref[a] = 0;
            if (c.address > back) {
                cand_base[a] = c.address - back;
                SIZE_T hits[TF_LOBBY_MAX_TRIPLES];
                int nhits = 0;
                int base_refs = TF_Count_Referrers(c.pid, cand_base[a], cand_base[a] + 1,
                                                   scratch, sizeof(scratch),
                                                   hits, TF_LOBBY_MAX_TRIPLES, &nhits);
                if (base_refs < 0) {
                    cand_vecref[a] = -1;
                } else if (nhits > 0) {
                    HANDLE tproc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, c.pid);
                    if (tproc != NULL) {
                        for (int h = 0; h < nhits; h++) {
                            TF_VecTriple& t = cand_trip[a][cand_ntrip[a]];
                            if (TF_Read_Vector_Triple(tproc, hits[h], cand_base[a], expected_players, &t)) {
                                cand_vecref[a]++;
                            }
                            cand_ntrip[a]++;
                        }
                        CloseHandle(tproc);
                    }
                }
            }
            cand_refeq[a] = TF_Count_Referrers(c.pid, c.address, c.address + 1, scratch, sizeof(scratch));
            SIZE_T lo = (c.address > (SIZE_T)4 * TF_LOBBY_RECORD_STRIDE)
                            ? c.address - (SIZE_T)4 * TF_LOBBY_RECORD_STRIDE
                            : 0;
            SIZE_T hi = c.address + (SIZE_T)2 * TF_LOBBY_RECORD_STRIDE;
            cand_refwin[a] = TF_Count_Referrers(c.pid, lo, hi, scratch, sizeof(scratch));
        }
        branch = TF_Resolve_Lobby_Ambiguity(cand_vecref, cand_refeq, cand_refwin,
                                            TF_LobbyCandN, TF_LobbyAIRosterMask, resolved);
    }

#if TF_DEV_BUILD // TF_AI_DIAG -- candidate registry + resolution forensics.
    {
        FILE* f = TF_AI_Diag_File();
        if (f != NULL) {
            fprintf(f,
                    "  LOBBYCAND site=%d count=%d disagree=%d roster=%08x frame=%d\n",
                    TF_LobbyProbeTag,
                    TF_LobbyCandN,
                    (int)ambiguous,
                    TF_LobbyAIRosterMask,
                    (int)Frame);
            for (int a = 0; a < TF_LobbyCandN; a++) {
                TF_LobbyCandRec& c = TF_LobbyCands[a];
                char dv[80];
                int p = 0;
                for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS && p < (int)sizeof(dv) - 2; n++) {
                    if (TF_LobbyAIRosterMask & (1u << n)) {
                        p += snprintf(dv + p, sizeof(dv) - p, "%d", c.diff[n]);
                    }
                }
                fprintf(f,
                        "  CAND a=%d addr=%08x region=%08x/%uK prot=%x diff=%s refs=%d refwin=%d base=%08x vecref=%d ntrip=%d\n",
                        a,
                        (unsigned)c.address,
                        (unsigned)c.region_base,
                        (unsigned)(c.region_size >> 10),
                        (unsigned)c.protect,
                        dv,
                        cand_refeq[a],
                        cand_refwin[a],
                        (unsigned)cand_base[a],
                        cand_vecref[a],
                        cand_ntrip[a]);
                for (int t = 0; t < cand_ntrip[a]; t++) {
                    const TF_VecTriple& vt = cand_trip[a][t];
                    fprintf(f,
                            "    TRIPLE ref=%08x begin=%08x end=%08x cap=%08x nplayers=%d ok=%d\n",
                            (unsigned)vt.ref,
                            vt.begin,
                            vt.end,
                            vt.cap,
                            vt.nplayers,
                            (int)vt.ok);
                }
                if (c.pre_ok) {
                    fprintf(f, "    PRE ");
                    for (int b = 0; b < TF_LOBBY_PRE_BYTES; b++) {
                        fprintf(f, "%02x", c.pre[b]);
                    }
                    fprintf(f, "\n");
                }
                for (int rr = 0; rr < 2; rr++) {
                    fprintf(f, "    REC%d ", rr);
                    for (int b = 0; b < TF_LOBBY_RECORD_STRIDE; b++) {
                        fprintf(f, "%02x", c.rec2[rr * TF_LOBBY_RECORD_STRIDE + b]);
                    }
                    fprintf(f, "\n");
                }
            }
            if (ambiguous && TF_LobbyCandN > 0) {
                char rv[80];
                int rp = 0;
                for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS && rp < (int)sizeof(rv) - 2; n++) {
                    if (TF_LobbyAIRosterMask & (1u << n)) {
                        rp += snprintf(rv + rp, sizeof(rv) - rp, "%d", (branch == 'U') ? 0 : resolved[n]);
                    }
                }
                fprintf(f, "  RESOLVE site=%d branch=%c applied=%s\n", TF_LobbyProbeTag, branch, rv);
            }
            fflush(f);
        }
    }
#endif

    if (best_count <= 0) {
        return 0;
    }
    if (ambiguous) {
        if (branch == 'U') {
            return 0;
        }
        for (int n = 1; n <= TF_LOBBY_MAX_AI_SLOTS; n++) {
            best[n] = resolved[n];
        }
    }
    int roster_read = 0;
    for (int s = 1; s <= TF_LOBBY_MAX_AI_SLOTS; s++) {
        diff_by_slot[s] = best[s];
        if (TF_LobbyAIRosterMask & (1u << s)) {
            roster_read++;
        }
    }
    return roster_read;
}

// Sets each AI house's IQ from its lobby slot's difficulty, else the global tier, and queues the on-screen
// announcements. Safe to call again mid-match: the deferred re-scan re-tiers the houses this way.
// Forgets the last match's lobby difficulty, so a campaign after a skirmish doesn't inherit it.
static void TF_Lobby_Difficulty_Reset(void)
{
    TF_Lobby_Scan_Wait();
    TFLobbyAIDifficultySet = false;
    Scen.CDifficulty = DIFF_NORMAL;
}

static void TF_Apply_AI_Difficulties(DiffType global_diff, const int* slot_diff, int slots_read)
{
    Scen.CDifficulty = global_diff;
    TFLobbyAIDifficultySet = true;

    TFHelloPendingCount = 0;
    for (int index = 0; index < Houses.Count(); index++) {
        HouseClass* housep = Houses.Ptr(index);
        if (housep != NULL && housep->IsActive && !housep->IsHuman && housep->Class->House >= HOUSE_MULTI1) {
            DiffType house_diff = global_diff;
            int house_index = (int)housep->Class->House - (int)HOUSE_MULTI1;
            int slot_number = (house_index >= 0 && house_index < MAX_PLAYERS) ? TF_AILobbySlotByHouse[house_index] : 0;
            // TF: Classic AI keeps vanilla's one difficulty for every computer house.
            if (!TF_AI_Classic() && slots_read > 0 && slot_number >= 1 && slot_number <= TF_LOBBY_MAX_AI_SLOTS
                && slot_diff[slot_number] != 0) {
                house_diff = (slot_diff[slot_number] == 1)   ? DIFF_EASY
                             : (slot_diff[slot_number] == 2) ? DIFF_NORMAL
                                                             : DIFF_HARD;
            }
            housep->IQ = TF_AI_IQ_From_Difficulty(house_diff);

            if (TFHelloPendingCount < ARRAY_SIZE(TFHelloPending)) {
                const char* mode_nice =
                    (house_diff == DIFF_EASY) ? "Easy" : (house_diff == DIFF_HARD) ? "Hard" : "Medium";
                snprintf(TFHelloPending[TFHelloPendingCount],
                         sizeof(TFHelloPending[0]),
                         "Enemy AI: %s (%s) - %s",
                         TF_Side_Name(housep->ActLike),
                         TF_Color_Name(housep->RemapColor),
                         mode_nice);
                TFHelloPendingCount++;
            }
        }
    }
}

// Starts fn on a thread holding a reference on this DLL, so an unload mid-scan waits for it to finish. fn
// receives the module and must end with FreeLibraryAndExitThread((HMODULE)param, 0).
static HANDLE TF_Start_Pinned_Worker(LPTHREAD_START_ROUTINE fn)
{
    HMODULE self = NULL;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)fn, &self)) {
        return NULL;
    }
    HANDLE thread = CreateThread(NULL, 0, fn, self, 0, NULL);
    if (thread == NULL) {
        FreeLibrary(self);
    }
    return thread;
}

// Deferred re-scans run on a worker thread, one at a time: each reads hundreds of MB of ClientG and would
// stall the simulation for seconds. The game thread applies the result it posts.
static HANDLE TFLobbyScanThread = NULL;
static int TFLobbyScanSlots[TF_LOBBY_MAX_AI_SLOTS + 1];
static int TFLobbyScanRead = 0;

// Reads the lobby's AI difficulties into TFLobbyScanSlots for the game thread to apply.
static DWORD WINAPI TF_Lobby_Scan_Thread(LPVOID self)
{
    memset(TFLobbyScanSlots, 0, sizeof(TFLobbyScanSlots));
    TFLobbyScanRead = TF_Read_Lobby_AI_Difficulties(TFLobbyScanSlots);
    FreeLibraryAndExitThread((HMODULE)self, 0);
    return 0;
}

// Blocks until any running re-scan ends and drops its result. Called before the lobby tables change or
// another scan starts, as the scan reads both and shares its buffers.
static void TF_Lobby_Scan_Wait(void)
{
    if (TFLobbyScanThread == NULL) {
        return;
    }
    WaitForSingleObject(TFLobbyScanThread, INFINITE);
    CloseHandle(TFLobbyScanThread);
    TFLobbyScanThread = NULL;
}

// Called every frame: starts an owed lobby re-scan, TF_LOBBY_RETRY_FRAME_GAP frames after the last one started,
// and applies a read once two in a row agree, or on the last attempt; running out leaves the global tier.
static void TF_Lobby_Difficulty_Retry()
{
    int slot_diff[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
    int slots_read = 0;
    if (TFLobbyScanThread != NULL) {
        if (WaitForSingleObject(TFLobbyScanThread, 0) != WAIT_OBJECT_0) {
            return;
        }
        memcpy(slot_diff, TFLobbyScanSlots, sizeof(slot_diff));
        slots_read = TFLobbyScanRead;
        CloseHandle(TFLobbyScanThread);
        TFLobbyScanThread = NULL;
    } else {
        if (TFLobbyRetriesLeft <= 0 || Frame < TFLobbyRetryFrame) {
            return;
        }
        TFLobbyRetriesLeft--;
        TFLobbyRetryFrame = Frame + TF_LOBBY_RETRY_FRAME_GAP;
        TFLobbyScanThread = TF_Start_Pinned_Worker(TF_Lobby_Scan_Thread);
        if (TFLobbyScanThread != NULL) {
            return;
        }
        slots_read = TF_Read_Lobby_AI_Difficulties(slot_diff);
    }

    if (slots_read > 0) {
        bool confirmed = (TFLobbyPrevRead == slots_read)
                         && memcmp(TFLobbyPrevSlots, slot_diff, sizeof(TFLobbyPrevSlots)) == 0;
        if (confirmed || TFLobbyRetriesLeft <= 0) {
            TFLobbyRetriesLeft = 0;
            TF_Apply_AI_Difficulties(TFLobbyGlobalDiff, slot_diff, slots_read);
            return;
        }
    }

    memcpy(TFLobbyPrevSlots, slot_diff, sizeof(TFLobbyPrevSlots));
    TFLobbyPrevRead = slots_read;
}

/**************************************************************************************************
 * CNC_Set_Difficulty -- Set game difficulty
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 10/02/2019 - SKY
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Set_Difficulty(int difficulty)
{
    if (GAME_TO_PLAY == GAME_NORMAL) {
        Set_Scenario_Difficulty(difficulty);
        return;
    }

    // TF: skirmish and LAN AI difficulty, per lobby slot from ClientG, else tf_ai_difficulty.txt, else Hard. Only
    // the host simulates, so nothing needs syncing (docs/lobby-difficulty-ram-spike.md).
    DiffType diff = DIFF_HARD;

    {
        const char* up = getenv("USERPROFILE");
        char p[600];
        snprintf(p, sizeof(p), "%s/Documents/CnCRemastered/tf_ai_difficulty.txt", up ? up : ".");
        FILE* f = fopen(p, "r");
        if (f != NULL) {
            char word[32] = {0};
            if (fscanf(f, "%31s", word) == 1) {
                if (stricmp(word, "easy") == 0 || strcmp(word, "0") == 0) {
                    diff = DIFF_EASY;
                } else if (stricmp(word, "normal") == 0 || stricmp(word, "medium") == 0 || strcmp(word, "1") == 0) {
                    diff = DIFF_NORMAL;
                } else if (stricmp(word, "hard") == 0 || strcmp(word, "2") == 0) {
                    diff = DIFF_HARD;
                }
            }
            fclose(f);
        }
    }

    TF_Lobby_Scan_Wait();
    int slot_diff[TF_LOBBY_MAX_AI_SLOTS + 1] = {0};
    int slots_read = TF_Read_Lobby_AI_Difficulties(slot_diff);

    TFLobbyGlobalDiff = diff;
    TFLobbyRetriesLeft = 0;

    TF_Apply_AI_Difficulties(diff, slot_diff, slots_read);

    if (slots_read <= 0 && TF_LobbyAIRosterMask != 0) {
        TFLobbyRetriesLeft = TF_LOBBY_RETRY_ATTEMPTS;
        TFLobbyRetryFrame = Frame + TF_LOBBY_RETRY_FRAME_GAP;
    }
}

/**************************************************************************************************
 * CNC_Restore_Carryover_Objects
 *
 * History: 11/15/2019 - LLL
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Restore_Carryover_Objects(const CarryoverObjectStruct* objects)
{
    // Delete the list
    while (Carryover) {
        CarryoverClass* cptr = (CarryoverClass*)Carryover->Get_Next();
        delete Carryover;
        Carryover = cptr;
    }

    // Populate the list
    const CarryoverObjectStruct* next_object = objects;
    while (next_object) {
        CarryoverClass* cptr = new CarryoverClass();

        cptr->RTTI = (RTTIType)next_object->RTTI;
        cptr->Type.Building = (StructType)next_object->Type; // This works regardless of what the RTTI-type and the enum
                                                             // type, because they're all enums. - LLL
        cptr->Cell = (CELL)next_object->Cell;
        cptr->House = (HousesType)next_object->House;
        cptr->Strength = next_object->Strength;

        next_object = next_object->Next;

        if (Carryover == NULL) {
            Carryover = cptr;
        } else {
            cptr->Add_Tail(*Carryover);
        }
    }
}

/**************************************************************************************************
 * CNC_Handle_Player_Switch_To_AI -- Renamed 3/9/2020 - LLL
 * CNC_Handle_Player_Disconnect -- Handle player disconnected during multiplayer game
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 12/3/2019 1:46PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Player_Switch_To_AI(uint64 player_id)
{
    if (PlayerWins || PlayerLoses || DLLExportClass::Get_Game_Over()) {
        return;
    }

    GlyphX_Debug_Print("CNC_Handle_Player_Switch_To_AI");

    if (GAME_TO_PLAY == GAME_NORMAL) {
        return;
    }

    // TF: a co-op mission plays on without a player who leaves: their forces stay on the map, idle.
    if (TF_Coop_Mission()) {
        if (player_id != 0) {
            DLLExportClass::Set_Player_Context(player_id);
            if (PlayerPtr) {
                TF_Coop_Leave(PlayerPtr);
                for (int index = 0; index < Houses.Count(); index++) {
                    HouseClass* house = Houses.Ptr(index);
                    if (house != NULL && house->IsActive && house->IsHuman) {
                        DLLExportClass::On_Message(
                            house, "An ally has left the mission.", 60.0f, MESSAGE_TYPE_DIRECT, -1);
                    }
                }
            }
        }
        return;
    }

#ifdef KILL_PLAYER_ON_DISCONNECT

    /*
    ** Kill player's units on disconnect.
    */
    if (player_id != 0) {
        DLLExportClass::Set_Player_Context(player_id);

        if (PlayerPtr) {
            PlayerPtr->Flag_To_Die();
        }
    }

#else // KILL_PLAYER_ON_DISCONNECT

    if (player_id != 0) {

        HousesType house;
        HouseClass* ptr;

        DLLExportClass::Set_Player_Context(player_id);

        if (PlayerPtr) {
            PlayerPtr->WasHuman = true;
            PlayerPtr->IsHuman = false;
            PlayerPtr->IQ = Rule.MaxIQ;
            strcpy(PlayerPtr->IniName, Text_String(TXT_COMPUTER));

            PlayerPtr->IsBaseBuilding = true;

            /*
            ** Start the unload mission for MCVs
            */
            for (int index = 0; index < Units.Count(); index++) {
                UnitClass* obj = Units.Ptr(index);

                if (obj && !obj->IsInLimbo && obj->House == PlayerPtr) {
                    if (*obj == UNIT_MCV) {
                        obj->Assign_Mission(MISSION_GUARD);
                        obj->Assign_Target(TARGET_NONE);
                        obj->Assign_Destination(TARGET_NONE);
                        obj->Assign_Mission(MISSION_UNLOAD);
                        obj->Commence();
                    }
                }
            }

            DLLExportClass::On_Message(PlayerPtr, "", 60.0f, MESSAGE_TYPE_PLAYER_DISCONNECTED, -1);

            /*
            ** Send the disconnect taunt message
            */
            int human_count = 0;
            for (house = HOUSE_MULTI1; house < (HOUSE_MULTI1 + MULTIPLAYER_COUNT); house++) {
                ptr = HouseClass::As_Pointer(house);

                if (ptr && ptr->IsHuman && !ptr->IsDefeated) {
                    human_count++;
                }
            }

            if (human_count == 1) {
                DLLExportClass::Computer_Message(true);
            }
        }
    }

#endif // KILL_PLAYER_ON_DISCONNECT
}

/**************************************************************************************************
 * CNC_Handle_Human_Team_Wins
 *
 * History: 3/10/2020 - LLL
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Human_Team_Wins(uint64 quitting_player_id)
{
    GlyphX_Debug_Print("CNC_Handle_Human_Team_Wins");
    // TF: only a co-op mission's triggers end it, so a player leaving hands no one a win.
    if (TF_Coop_Mission()) {
        return;
    }
    DLLExportClass::Force_Human_Team_Wins(quitting_player_id);
}

/**************************************************************************************************
 * CNC_Start_Mission_Timer
 *
 * History: 11/25/2019 - LLL
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Start_Mission_Timer(int time)
{
    if (GameActive) {
        Scen.MissionTimer = time;

        if (!Scen.MissionTimer.Is_Active()) {
            Scen.MissionTimer.Start();
        }

        Map.Redraw_Tab();
    }
}

/**************************************************************************************************
 * CNC_Get_Start_Game_Info
 *
 * History: 8/31/2020 11:37AM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) bool __cdecl CNC_Get_Start_Game_Info(uint64 player_id,
                                                                      int& start_location_waypoint_index)
{
    start_location_waypoint_index = 0;
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    start_location_waypoint_index = PlayerPtr->StartLocationOverride;
    return true;
}

/**************************************************************************************************
 * Is_Legacy_Render_Enabled -- Is the legacy rendering enabled?
 *
 * In:
 *
 * Out: True if only one human player
 *
 *
 *
 * History: 8/25/2020 5:55PM - ST
 **************************************************************************************************/
bool Is_Legacy_Render_Enabled(void)
{
    return DLLExportClass::Legacy_Render_Enabled();
}

/**************************************************************************************************
 * DLLExportClass::Init -- Init the class
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 3/12/2019 10:52AM - ST
 **************************************************************************************************/
void DLLExportClass::Init(void)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
        GlyphxPlayerIDs[i] = 0xffffffffull;
    }

    CurrentLocalPlayerIndex = 0;

    MessagesSent.clear();

    if (SpecialBackup == NULL) {
        SpecialBackup = new SpecialClass;
    }
    memcpy(SpecialBackup, &Special, sizeof(SpecialClass));
}

/**************************************************************************************************
 * DLLExportClass::Shutdown -- Shutdown
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/20/2020 1:59PM - ST
 **************************************************************************************************/
void DLLExportClass::Shutdown(void)
{
    delete SpecialBackup;
    SpecialBackup = NULL;

    for (int i = 0; i < ModSearchPaths.Count(); i++) {
        delete[] ModSearchPaths[i];
    }
    ModSearchPaths.Clear();
}

/**************************************************************************************************
 * DLLExportClass::Add_Mod_Path -- Add a path to load mod files from
 *
 * In: Mod path
 *
 * Out:
 *
 *
 *
 * History: 2/20/2020 2:03PM - ST
 **************************************************************************************************/
static char TF_ModRootPath[MAX_PATH]; // "<mod>\" incl. trailing separator

// The local player's side: in the simulation, the local human house's ActLike; in a launcher, the side the
// host last sent it (TF_Tell_Launchers), HOUSE_NONE until then.
static bool TF_InLauncher = false;
static volatile LONG TF_LauncherActLike = HOUSE_NONE;

// ClientG's flag for a known local player and that player's GlyphX ID.
static const SIZE_T TF_CLIENTG_LOCAL_KNOWN = 0x1FB6D40;
static const SIZE_T TF_CLIENTG_LOCAL_ID = 0x1FB6D48;

static HANDLE TF_Open_ClientG(DWORD access);

// In a multiplayer match, the house of the player at this machine's ClientG; NULL until ClientG knows its player
// and a human house carries that ID.
static const HouseClass* TF_ClientG_Local_House(void)
{
    static unsigned long long local_id = 0;
    for (int pass = 0; pass < 2; pass++) {
        if (local_id != 0) {
            for (int i = 0; i < Houses.Count(); i++) {
                HouseClass* house = Houses.Ptr(i);
                if (house != NULL && house->IsActive && house->IsHuman
                    && (unsigned long long)DLLExportClass::Get_GlyphX_Player_ID(house) == local_id) {
                    return house;
                }
            }
        }
        if (pass == 1) {
            break;
        }
        HANDLE proc = TF_Open_ClientG(PROCESS_VM_READ);
        if (proc == NULL) {
            return NULL;
        }
        unsigned char known = 0;
        unsigned long long id = 0;
        SIZE_T got = 0;
        if (ReadProcessMemory(proc, (LPCVOID)TF_CLIENTG_LOCAL_KNOWN, &known, sizeof(known), &got)
            && got == sizeof(known) && known != 0
            && ReadProcessMemory(proc, (LPCVOID)TF_CLIENTG_LOCAL_ID, &id, sizeof(id), &got) && got == sizeof(id)) {
            local_id = id;
        }
        CloseHandle(proc);
    }
    return NULL;
}

// The faction whose crest, tab icons and EVA this machine's ClientG shows: in a multiplayer match the server's
// PlayerPtr cycles through every player, so the host takes its own player from ClientG.
static HousesType TF_Local_ActLike(void)
{
    if (TF_InLauncher) {
        return (HousesType)TF_LauncherActLike;
    }
    const HouseClass* local = PlayerPtr;
    if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
        const HouseClass* here = TF_ClientG_Local_House();
        if (here != NULL) {
            local = here;
        }
    }
    if (local == NULL) {
        for (int i = 0; i < Houses.Count(); i++) {
            HouseClass* house = Houses.Ptr(i);
            if (house != NULL && house->IsActive && house->IsHuman) {
                local = house;
                break;
            }
        }
    }
    return (local != NULL) ? local->ActLike : HOUSE_NONE;
}

static void TF_Patch_ClientG_Cache(int era);

// The whole file in a malloc'd buffer (the caller frees it), or NULL; at most 1 MB.
static unsigned char* TF_Read_Whole_File(const char* path, long* len_out)
{
    FILE* f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* buf = (len > 0 && len <= (1 << 20)) ? (unsigned char*)malloc(len) : NULL;
    if (buf != NULL && fread(buf, 1, len, f) != (size_t)len) {
        free(buf);
        buf = NULL;
    }
    fclose(f);
    *len_out = len;
    return buf;
}

// Writes correct_path's bytes over a copy of wrong_path at dest, only when the files are one length, the copy's
// known size (0 = unknown) is theirs and every byte there is that copy: a stale needle hit must never be written.
static bool
TF_Replace_File_In_Process(HANDLE proc, SIZE_T dest, SIZE_T dest_size, const char* wrong_path, const char* correct_path)
{
    long wrong_len = 0;
    long correct_len = 0;
    unsigned char* wrong = TF_Read_Whole_File(wrong_path, &wrong_len);
    unsigned char* correct = TF_Read_Whole_File(correct_path, &correct_len);
    unsigned char* live = (wrong != NULL && correct != NULL && wrong_len == correct_len
                           && (dest_size == 0 || dest_size == (SIZE_T)wrong_len))
                              ? (unsigned char*)malloc(wrong_len)
                              : NULL;
    bool ok = false;
    if (live != NULL) {
        SIZE_T got = 0;
        if (ReadProcessMemory(proc, (LPCVOID)dest, live, wrong_len, &got) && got == (SIZE_T)wrong_len
            && memcmp(live, wrong, wrong_len) == 0) {
            SIZE_T wrote = 0;
            ok = WriteProcessMemory(proc, (LPVOID)dest, correct, correct_len, &wrote) && wrote == (SIZE_T)correct_len;
        }
    }
    /*
    **	This DLL also runs inside ClientG, so these buffers live in the heap the scan walks; a
    **	freed one still holding a whole sample would be found as another cached copy next time.
    */
    if (live != NULL) {
        memset(live, 0, wrong_len);
    }
    if (wrong != NULL) {
        memset(wrong, 0, wrong_len);
    }
    if (correct != NULL) {
        memset(correct, 0, correct_len);
    }
    free(live);
    free(wrong);
    free(correct);
    return ok;
}

// The EVA era a side hears: a payload column of TF_EvaMailboxLines, generated by scripts/eva_mailbox_build.py.
static int TF_Eva_Era(HousesType act_like)
{
    if (Is_TS_Nod(act_like)) {
        return TF_EVA_ERA_TSN;
    }
    if (Is_TS_Era(act_like)) {
        return TF_EVA_ERA_TS;
    }
    if (act_like == HOUSE_GOOD || act_like == HOUSE_BAD) {
        return TF_EVA_ERA_TD;
    }
    return TF_EVA_ERA_RA;
}

// ClientG cache patches run on a worker thread, one at a time: each reads hundreds of MB of the launcher and
// would stall the game thread. A request made while one runs is queued; the newest era wins.
static volatile LONG TFEvaScanEra = -1;
static volatile LONG TFEvaScanBusy = 0;

// Patches ClientG's cache for each queued era in turn, and ends once the queue is empty.
static DWORD WINAPI TF_Eva_Scan_Thread(LPVOID self)
{
    for (;;) {
        LONG era = InterlockedExchange(&TFEvaScanEra, -1);
        if (era >= 0) {
            TF_Patch_ClientG_Cache((int)era);
            continue;
        }
        InterlockedExchange(&TFEvaScanBusy, 0);
        // Trap: without this re-check, a request queued after the last take but before busy clears is never scanned.
        if (TFEvaScanEra < 0 || InterlockedCompareExchange(&TFEvaScanBusy, 1, 0) != 0) {
            FreeLibraryAndExitThread((HMODULE)self, 0);
        }
    }
}

// Queues era for the cache patch, starting the worker if none runs.
static void TF_Eva_Request_Scan(int era)
{
    InterlockedExchange(&TFEvaScanEra, era);
    if (InterlockedCompareExchange(&TFEvaScanBusy, 1, 0) != 0) {
        return;
    }
    HANDLE thread = TF_Start_Pinned_Worker(TF_Eva_Scan_Thread);
    if (thread == NULL) {
        InterlockedExchange(&TFEvaScanBusy, 0);
        LONG queued = InterlockedExchange(&TFEvaScanEra, -1);
        if (queued >= 0) {
            TF_Patch_ClientG_Cache((int)queued);
        }
        return;
    }
    CloseHandle(thread);
}

// Copies the local side's era recordings over the launcher-fired EVA samples in <mod>\Data\AUDIO\EN-US and
// over ClientG's cached copies, so the launcher speaks the picked side's voice.
static void TF_Mailbox_Write_EVA_Voice(void)
{
    if (TF_ModRootPath[0] == 0) {
        return;
    }
    HousesType const act_like = TF_Local_ActLike();
    if (act_like == HOUSE_NONE) {
        return;
    }
    int const era = TF_Eva_Era(act_like);

    char dir[MAX_PATH];
    snprintf(dir, sizeof(dir), "%sData\\AUDIO\\EN-US", TF_ModRootPath);
    CreateDirectoryA(dir, NULL);
    for (int i = 0; i < (int)(sizeof(TF_EvaMailboxLines) / sizeof(TF_EvaMailboxLines[0])); i++) {
        char src[MAX_PATH];
        char dst[MAX_PATH];
        snprintf(src, sizeof(src), "%s\\%s", dir, TF_EvaMailboxLines[i].era[era].file);
        snprintf(dst, sizeof(dst), "%s\\%s", dir, TF_EvaMailboxLines[i].dst);
        CopyFileA(src, dst, FALSE);
    }

    TF_Eva_Request_Scan(era);
}

// ClientG 1.153's 2D sample cache, which owns every cached WAV: the AudioClass pointer, its cache, the cache's
// name list (docs/td-audio-routing-recipe.md).
#define TF_AUDIO_PTR       0x1FA3FB0
#define TF_AUDIO_CACHE_2D  0xAC
#define TF_CACHE_LIST      0x10 // the list's sentinel node, its count following
#define TF_CACHE_NODE_DATA 0x20 // a list node's pointer to its entry: the whole WAV's address, its size following

struct TF_CachedSample
{
    SIZE_T data;
    SIZE_T size;
};

// Fills out with every sample in ClientG's 2D cache and returns the count, or -1 when the chain doesn't hold
// (another build, no cache yet, more than max, a list that doesn't close): then only a heap walk finds them.
static int TF_Sample_Cache(HANDLE proc, TF_CachedSample* out, int max)
{
    DWORD audio = 0, cache = 0, list[2] = {0, 0}, node = 0;
    if (!TF_ClientG_Is_Known(proc) || !TF_Read_Remote(proc, TF_AUDIO_PTR, &audio, 4) || audio == 0
        || !TF_Read_Remote(proc, audio + TF_AUDIO_CACHE_2D, &cache, 4) || cache == 0
        || !TF_Read_Remote(proc, cache + TF_CACHE_LIST, list, sizeof(list)) || list[0] == 0 || list[1] > (DWORD)max
        || !TF_Read_Remote(proc, list[0], &node, 4)) {
        return -1;
    }
    for (DWORD i = 0; i < list[1]; i++) {
        DWORD entry = 0, sample[2] = {0, 0};
        if (node == list[0] || !TF_Read_Remote(proc, node + TF_CACHE_NODE_DATA, &entry, 4) || entry == 0
            || !TF_Read_Remote(proc, entry, sample, sizeof(sample)) || !TF_Read_Remote(proc, node, &node, 4)) {
            return -1;
        }
        out[i].data = sample[0];
        out[i].size = sample[1];
    }
    return node == list[0] ? (int)list[1] : -1;
}

// Finds each cached copy of another era's EVA payload in ClientG and writes ours over it where the whole copy
// is still there: from the sample cache when its chain holds, else by walking the heap.
static void TF_Patch_ClientG_Cache(int era)
{
    if (TF_ModRootPath[0] == 0) {
        return;
    }
    char dir[MAX_PATH];
    snprintf(dir, sizeof(dir), "%sData\\AUDIO\\EN-US", TF_ModRootPath);

    struct PatchRow
    {
        const unsigned char* wrong_needle;
        int wrong_fileoff;
        const char* wrong_file;
        const char* correct_file;
    };
    int const line_count = (int)(sizeof(TF_EvaMailboxLines) / sizeof(TF_EvaMailboxLines[0]));
    PatchRow rows[(sizeof(TF_EvaMailboxLines) / sizeof(TF_EvaMailboxLines[0])) * TF_EVA_ERA_COUNT];
    int row_count = 0;
    for (int i = 0; i < line_count; i++) {
        for (int e = 0; e < TF_EVA_ERA_COUNT; e++) {
            if (e == era) {
                continue;
            }
            rows[row_count].wrong_needle = TF_EvaMailboxLines[i].era[e].needle;
            rows[row_count].wrong_fileoff = TF_EvaMailboxLines[i].era[e].fileoff;
            rows[row_count].wrong_file = TF_EvaMailboxLines[i].era[e].file;
            rows[row_count].correct_file = TF_EvaMailboxLines[i].era[era].file;
            row_count++;
        }
    }

    int bucket_start[257];
    int bucket_rows[(sizeof(TF_EvaMailboxLines) / sizeof(TF_EvaMailboxLines[0])) * TF_EVA_ERA_COUNT];
    {
        int counts[256];
        memset(counts, 0, sizeof(counts));
        for (int r = 0; r < row_count; r++) {
            counts[rows[r].wrong_needle[0]]++;
        }
        int total = 0;
        for (int c = 0; c < 256; c++) {
            bucket_start[c] = total;
            total += counts[c];
        }
        bucket_start[256] = total;
        int fill[256];
        memcpy(fill, bucket_start, sizeof(fill));
        for (int r = 0; r < row_count; r++) {
            bucket_rows[fill[rows[r].wrong_needle[0]]++] = r;
        }
    }

    FILE* log = NULL;
#if TF_DEV_BUILD
    const char* up = getenv("USERPROFILE");
    char logpath[512];
    if (up != NULL) {
        snprintf(logpath, sizeof(logpath), "%s/Documents/CnCRemastered/tf_cache_probe.log", up);
        log = fopen(logpath, "a");
    }
    if (log) {
        fprintf(log, "== patch at frame %d era=%d rows=%d ==\n", (int)Frame, era, row_count);
    }
#endif

    auto patch = [&](HANDLE proc, int r, SIZE_T blob, SIZE_T blob_size, SIZE_T hit) -> bool {
        char wrong_path[MAX_PATH];
        char path[MAX_PATH];
        snprintf(wrong_path, sizeof(wrong_path), "%s\\%s", dir, rows[r].wrong_file);
        snprintf(path, sizeof(path), "%s\\%s", dir, rows[r].correct_file);
        bool ok = TF_Replace_File_In_Process(proc, blob, blob_size, wrong_path, path);
        if (log) {
            fprintf(log,
                    "  PATCH %s @blob %08x (hit %08x) -> %s\n",
                    ok ? "OK" : "FAIL",
                    (unsigned int)blob,
                    (unsigned int)hit,
                    rows[r].correct_file);
        }
        return ok;
    };
    SIZE_T needle_end = 0;
    for (int r = 0; r < row_count; r++) {
        SIZE_T const end = (SIZE_T)rows[r].wrong_fileoff + TF_EVA_NEEDLE_LEN;
        needle_end = (rows[r].wrong_fileoff >= 0 && end > needle_end) ? end : needle_end;
    }

    static unsigned char scratch[1 << 20];
    static TF_CachedSample cached[1024];
    static unsigned char head[1 << 16];
    const int overlap = 32;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        if (log) {
            fclose(log);
        }
        return;
    }
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"ClientG.exe") != 0) {
                continue;
            }
            HANDLE proc = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION
                                          | PROCESS_QUERY_INFORMATION,
                                      FALSE, pe.th32ProcessID);
            if (proc == NULL) {
                if (log) {
                    fprintf(log, "  OpenProcess(write) failed\n");
                }
                continue;
            }
            int const cached_count = TF_Sample_Cache(proc, cached, (int)(sizeof(cached) / sizeof(cached[0])));
#if TF_DEV_BUILD
            if (log) {
                fprintf(log, "  sample cache: %d\n", cached_count);
            }
#endif
            for (int c = 0; c < cached_count; c++) {
                SIZE_T want = needle_end < cached[c].size ? needle_end : cached[c].size;
                want = want < sizeof(head) ? want : sizeof(head);
                SIZE_T const got = TF_Read_Remote(proc, cached[c].data, head, want) ? want : 0;
                for (int r = 0; r < row_count; r++) {
                    SIZE_T const off = (SIZE_T)rows[r].wrong_fileoff;
                    unsigned char at[TF_EVA_NEEDLE_LEN];
                    if (rows[r].wrong_fileoff < 0 || off + TF_EVA_NEEDLE_LEN > cached[c].size) {
                        continue;
                    }
                    bool const found = off + TF_EVA_NEEDLE_LEN <= got
                                           ? memcmp(head + off, rows[r].wrong_needle, TF_EVA_NEEDLE_LEN) == 0
                                           : TF_Read_Remote(proc, cached[c].data + off, at, sizeof(at))
                                                 && memcmp(at, rows[r].wrong_needle, sizeof(at)) == 0;
                    if (found && patch(proc, r, cached[c].data, cached[c].size, cached[c].data + off)) {
                        break;
                    }
                }
            }
            SIZE_T addr = 0;
            MEMORY_BASIC_INFORMATION mbi;
            while (cached_count < 0 && VirtualQueryEx(proc, (LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
                SIZE_T region_base = (SIZE_T)mbi.BaseAddress;
                SIZE_T region_size = mbi.RegionSize;
                bool writable = (mbi.State == MEM_COMMIT)
                                && (mbi.Protect == PAGE_READWRITE || mbi.Protect == PAGE_EXECUTE_READWRITE)
                                && region_size <= ((SIZE_T)512 << 20);
                if (writable) {
                    for (SIZE_T off = 0; off < region_size; off += (sizeof(scratch) - overlap)) {
                        SIZE_T want = region_size - off;
                        if (want > sizeof(scratch)) {
                            want = sizeof(scratch);
                        }
                        SIZE_T got = 0;
                        if (!ReadProcessMemory(proc, (LPCVOID)(region_base + off), scratch, want, &got)
                            || got == 0) {
                            continue;
                        }
                        if (got >= (SIZE_T)TF_EVA_NEEDLE_LEN) {
                            for (SIZE_T i = 0; i + TF_EVA_NEEDLE_LEN <= got; i++) {
                                unsigned char const lead = scratch[i];
                                for (int b = bucket_start[lead]; b < bucket_start[lead + 1]; b++) {
                                    int const r = bucket_rows[b];
                                    if (memcmp(scratch + i, rows[r].wrong_needle, TF_EVA_NEEDLE_LEN) != 0) {
                                        continue;
                                    }
                                    SIZE_T hit = region_base + off + i;
                                    patch(proc, r, hit - rows[r].wrong_fileoff, 0, hit);
                                }
                            }
                        }
                    }
                }
                SIZE_T next = region_base + region_size;
                if (next <= addr) {
                    break;
                }
                addr = next;
            }
            CloseHandle(proc);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    if (log) {
        fflush(log);
        fclose(log);
    }
}

// Per-faction radar crest: sides on TD's HUD scene, which picks its crest by RA side, get theirs by re-pointing
// ClientG's cached atlas-region records (docs/radar-crest-ram-spike.md).
struct TF_AtlasRect
{
    int x, y, w, h;
};

// The size of the UI atlas the mod ships: the DDS (sides padded to a multiple of 4) when there is one, else the TGA.
// ClientG divides by the size of the texture it loaded, so the crest records must too.
static void TF_Atlas_Size(double& w, double& h)
{
    static double _w = 0.0, _h = 0.0;
    if (_w == 0.0) {
        _w = 6871.0;
        _h = 6716.0;
        char folder[MAX_PATH], path[MAX_PATH];
        if (TF_Mod_Folder(folder, sizeof(folder))) {
            snprintf(path, sizeof(path), "%s\\Data\\ART\\TEXTURES\\SRGB\\MT_COMMANDBAR_COMMON.DDS", folder);
            FILE* f = fopen(path, "rb");
            if (f != NULL) {
                unsigned int header[5];
                if (fread(header, 4, 5, f) == 5 && header[0] == 0x20534444 && header[3] > 0 && header[4] > 0) {
                    _h = (double)header[3];
                    _w = (double)header[4];
                }
                fclose(f);
            }
        }
    }
    w = _w;
    h = _h;
}

// ClientG's cached UV record for an atlas rect, computed as ClientG does so the bytes match its copies. nudge
// moves u0 a sub-pixel per slot, so slots sharing a target each restore to their own stock rect.
static void TF_Atlas_UV_Record(const TF_AtlasRect& r, float out[4], int nudge = 0)
{
    double W, H;
    TF_Atlas_Size(W, H);
    out[0] = (float)(r.y / H);
    out[1] = (float)(r.x / W + nudge * 1e-6);
    out[2] = (float)(r.w / W);
    out[3] = (float)(r.h / H);
}

enum TFCrestVariant
{
    TF_CREST_STOCK, // the region the launcher points the slot at
    TF_CREST_ALLIES,
    TF_CREST_SOVIETS,
    TF_CREST_GDI,
    TF_CREST_NOD,
    TF_CREST_TSGDI,
    TF_CREST_TSNOD,
    TF_CREST_VARIANTS
};

struct TF_CrestSlot
{
    float rect[TF_CREST_VARIANTS][4]; // each faction's crest as this slot's record
    int want;                         // the variant the local player should see
};

// The TD GDI and Nod logos and the RA Allied and Soviet logos (radar crests, whichever sidebar style draws them),
// then the RA small logos (waypoint and rally marks).
#define TF_CREST_SLOTS 6

// ClientG addresses found holding a crest record, re-pointed by TF_Crest_Reverify without a heap scan. Each
// match makes a fresh record, so each match also runs a burst of full scans (TF_Crest_Tick).
static SIZE_T TF_CrestAddr[512];
static volatile int TF_CrestAddrCount = 0; // appended by the scan thread, read by the per-frame re-verify
static int TF_CrestMatchStartFrame = -100000;
static int TF_CrestScanNext = 0;           // index into the per-match scan schedule

static void TF_Crest_Remember(SIZE_T addr)
{
    int n = TF_CrestAddrCount;
    for (int i = 0; i < n; i++) {
        if (TF_CrestAddr[i] == addr) {
            return;
        }
    }
    if (n < (int)(sizeof(TF_CrestAddr) / sizeof(TF_CrestAddr[0]))) {
        TF_CrestAddr[n] = addr;
        __asm__ __volatile__("" ::: "memory"); // the address lands before the count says it is there
        TF_CrestAddrCount = n + 1;
    }
}

// Build the slots for the current local player: the four radar crests point at its faction's crest, and the two
// small side logos the waypoint and rally markers draw at a TD or TS faction's. False with no local player.
static bool TF_Crest_Slots(TF_CrestSlot slots[TF_CREST_SLOTS])
{
    HousesType const act_like = TF_Local_ActLike();
    if (act_like == HOUSE_NONE) {
        return false;
    }
    static const struct
    {
        const char* Key;
        int Variant;
    } _factions[] = {{"ALLIES", TF_CREST_ALLIES},
                     {"SOVIETS", TF_CREST_SOVIETS},
                     {"GDI", TF_CREST_GDI},
                     {"NOD", TF_CREST_NOD},
                     {"TSGDI", TF_CREST_TSGDI},
                     {"TSNOD", TF_CREST_TSNOD}};
    const char* const key = TF_House_Faction_Key((int)act_like);
    int own = TF_CREST_STOCK;
    for (int f = 0; key != NULL && f < (int)(sizeof(_factions) / sizeof(_factions[0])); f++) {
        own = strcmp(key, _factions[f].Key) == 0 ? _factions[f].Variant : own;
    }

    static const TF_AtlasRect TD_LOGO_GDI = {1, 1875, 718, 706};    // UI_SIDEBAR_FACTIONLOGO_GDI
    static const TF_AtlasRect TD_LOGO_NOD = {3778, 2221, 660, 660}; // UI_SIDEBAR_FACTIONLOGO_NOD
    static const TF_AtlasRect RA_LOGO_ALLIES = {5698, 1706, 794, 713}; // UI_SIDEBAR_FACTIONLOGO_ALLIES
    static const TF_AtlasRect RA_LOGO_SOVIET = {2684, 1709, 794, 713}; // UI_SIDEBAR_FACTIONLOGO_SOVIET
    static const TF_AtlasRect TS_LOGO_GDI = {4220, 2883, 434, 400}; // painted over UI_OBSERVER_MAP_BG
    static const TF_AtlasRect TS_LOGO_NOD = {2154, 1900, 495, 489}; // painted over UI_SIDEBAR_FACTIONLOGO_DINO
    static const TF_AtlasRect RA_SMALL_ALLIED = {1437, 1055, 25, 19}; // RA_UI_ALLIED_LOGO_SMALL
    static const TF_AtlasRect RA_SMALL_SOVIET = {6582, 501, 21, 18};  // RA_UI_SOVIET_LOGO_SMALL
    static const TF_AtlasRect* const _crests[TF_CREST_VARIANTS] = {
        NULL, &RA_LOGO_ALLIES, &RA_LOGO_SOVIET, &TD_LOGO_GDI, &TD_LOGO_NOD, &TS_LOGO_GDI, &TS_LOGO_NOD};
    static const TF_AtlasRect* const _stock[TF_CREST_SLOTS] = {
        &TD_LOGO_GDI, &TD_LOGO_NOD, &RA_LOGO_ALLIES, &RA_LOGO_SOVIET, &RA_SMALL_ALLIED, &RA_SMALL_SOVIET};
    bool const ra_faction = own == TF_CREST_ALLIES || own == TF_CREST_SOVIETS;
    for (int s = 0; s < TF_CREST_SLOTS; s++) {
        TF_Atlas_UV_Record(*_stock[s], slots[s].rect[TF_CREST_STOCK]);
        for (int v = TF_CREST_STOCK + 1; v < TF_CREST_VARIANTS; v++) {
            TF_Atlas_UV_Record(*_crests[v], slots[s].rect[v], s + 1);
        }
        bool const ra_slot = s >= 2;
        slots[s].want = ra_faction && ra_slot ? TF_CREST_STOCK : own;
    }
    return true;
}

// Open ClientG.exe with the access this patch needs. Returns NULL if not found.
static HANDLE TF_Open_ClientG(DWORD access)
{
    static DWORD cached_pid = 0;
    if (cached_pid != 0) {
        HANDLE proc = OpenProcess(access, FALSE, cached_pid);
        if (proc != NULL) {
            return proc;
        }
        cached_pid = 0;
    }
    HANDLE proc = NULL;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return NULL;
    }
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"ClientG.exe") == 0) {
                proc = OpenProcess(access, FALSE, pe.th32ProcessID);
                if (proc != NULL) {
                    cached_pid = pe.th32ProcessID;
                }
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return proc;
}

struct TF_AddrRange
{
    SIZE_T lo;
    SIZE_T hi;
};

struct TF_ThreadBasicInfo
{
    LONG ExitStatus;
    PVOID TebBaseAddress;
    PVOID UniqueProcess;
    PVOID UniqueThread;
    ULONG_PTR AffinityMask;
    LONG Priority;
    LONG BasePriority;
};

typedef LONG(WINAPI* TF_NtQueryInformationThread)(HANDLE, int, PVOID, ULONG, PULONG);

// Fills out with every thread's stack in proc, reservation base to TEB StackBase. Returns the count, or -1
// when a stack could not be read or out is full: then no write to the process is known to be safe.
static int TF_Thread_Stacks(HANDLE proc, TF_AddrRange* out, int max)
{
    static TF_NtQueryInformationThread query =
        (TF_NtQueryInformationThread)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread");
    DWORD pid = GetProcessId(proc);
    if (query == NULL || pid == 0) {
        return -1;
    }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return -1;
    }
    int count = 0;
    bool complete = true;
    THREADENTRY32 te;
    te.dwSize = sizeof(te);
    if (Thread32First(snap, &te)) {
        do {
            if (te.th32OwnerProcessID != pid) {
                continue;
            }
            HANDLE th = OpenThread(THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
            if (th == NULL) {
                continue;
            }
            TF_ThreadBasicInfo tbi;
            DWORD tib[3] = {0, 0, 0}; // NT_TIB: ExceptionList, StackBase, StackLimit
            MEMORY_BASIC_INFORMATION m;
            bool ok = false;
            if (query(th, 0, &tbi, sizeof(tbi), NULL) == 0) {
                for (int t = 0; t < 2 && !ok; t++) {
                    SIZE_T got = 0;
                    ok = ReadProcessMemory(proc, (LPCVOID)((SIZE_T)tbi.TebBaseAddress + t * 0x2000), tib, sizeof(tib), &got)
                         && got == sizeof(tib) && tib[2] != 0 && tib[2] < tib[1] && tib[1] - tib[2] <= (256u << 20);
                }
            }
            ok = ok && VirtualQueryEx(proc, (LPCVOID)(SIZE_T)(tib[1] - 1), &m, sizeof(m)) == sizeof(m);
            CloseHandle(th);
            if (!ok || count == max) {
                complete = false;
                continue;
            }
            out[count].lo = (SIZE_T)m.AllocationBase;
            out[count].hi = (SIZE_T)tib[1];
            count++;
        } while (Thread32Next(snap, &te));
    }
    CloseHandle(snap);
    return complete ? count : -1;
}

// True when [lo, hi) overlaps none of the count stacks.
static bool TF_Outside_Stacks(const TF_AddrRange* stacks, int count, SIZE_T lo, SIZE_T hi)
{
    for (int k = 0; k < count; k++) {
        if (hi > stacks[k].lo && lo < stacks[k].hi) {
            return false;
        }
    }
    return true;
}

// The slot whose stock record or a faction's crest record a 16-byte record holds; -1 for neither.
static int TF_Crest_Slot_Of(const TF_CrestSlot* slots, const void* record)
{
    for (int s = 0; s < TF_CREST_SLOTS; s++) {
        for (int v = 0; v < TF_CREST_VARIANTS; v++) {
            if (memcmp(record, slots[s].rect[v], 16) == 0) {
                return s;
            }
        }
    }
    return -1;
}

// Walks ClientG's private writable heap, remembering every crest record and writing it the wanted rect.
// Thread stacks are skipped, the list re-taken when a region holds a record so a thread started mid-scan is too.
static void TF_Crest_Full_Scan(const TF_CrestSlot* slots)
{
    static unsigned char bloom[8192];
    memset(bloom, 0, sizeof(bloom));
    for (int s = 0; s < TF_CREST_SLOTS; s++) {
        for (int q = 0; q < TF_CREST_VARIANTS; q++) {
            unsigned int u;
            memcpy(&u, slots[s].rect[q], 4);
            unsigned int key = (u ^ (u >> 16)) & 0xFFFF;
            bloom[key >> 3] |= (unsigned char)(1 << (key & 7));
        }
    }
    HANDLE proc = TF_Open_ClientG(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION
                                  | PROCESS_QUERY_INFORMATION);
    if (proc == NULL) {
        return;
    }
    static TF_AddrRange stacks[1024];
    int stack_count = TF_Thread_Stacks(proc, stacks, (int)ARRAY_SIZE(stacks));
    if (stack_count < 0) {
        CloseHandle(proc);
        return;
    }
    const int REC = 16;
    static unsigned char scratch[1 << 20];
    const int overlap = 32;
    SIZE_T addr = 0;
    MEMORY_BASIC_INFORMATION mbi;
    while (VirtualQueryEx(proc, (LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
        SIZE_T region_base = (SIZE_T)mbi.BaseAddress;
        SIZE_T region_size = mbi.RegionSize;
        bool writable = (mbi.State == MEM_COMMIT) && (mbi.Type == MEM_PRIVATE) && (mbi.Protect == PAGE_READWRITE)
                        && region_size <= ((SIZE_T)512 << 20) && stack_count >= 0
                        && TF_Outside_Stacks(stacks, stack_count, region_base, region_base + region_size);
        bool rechecked = false;
        if (writable) {
            for (SIZE_T off = 0; writable && off < region_size; off += (sizeof(scratch) - overlap)) {
                SIZE_T want_bytes = region_size - off;
                if (want_bytes > sizeof(scratch)) {
                    want_bytes = sizeof(scratch);
                }
                SIZE_T got = 0;
                if (!ReadProcessMemory(proc, (LPCVOID)(region_base + off), scratch, want_bytes, &got)
                    || got < (SIZE_T)REC) {
                    continue;
                }
                for (SIZE_T i = 0; i + REC <= got; i += 4) {
                    unsigned int lead;
                    memcpy(&lead, scratch + i, 4);
                    unsigned int lkey = (lead ^ (lead >> 16)) & 0xFFFF;
                    if (!(bloom[lkey >> 3] & (1 << (lkey & 7)))) {
                        continue;
                    }
                    int slot = TF_Crest_Slot_Of(slots, scratch + i);
                    if (slot < 0) {
                        continue;
                    }
                    if (!rechecked) {
                        // Trap: a stack made since the list was taken holds stale rect copies under live frames.
                        rechecked = true;
                        stack_count = TF_Thread_Stacks(proc, stacks, (int)ARRAY_SIZE(stacks));
                        writable = stack_count >= 0
                                   && TF_Outside_Stacks(stacks, stack_count, region_base, region_base + region_size);
                    }
                    if (!writable) {
                        break;
                    }
                    SIZE_T rec_addr = region_base + off + i;
                    TF_Crest_Remember(rec_addr);
                    const float* want = slots[slot].rect[slots[slot].want];
                    if (memcmp(scratch + i, want, REC) == 0) {
                        continue;
                    }
                    SIZE_T wrote = 0;
                    WriteProcessMemory(proc, (LPVOID)rec_addr, want, REC, &wrote);
                }
            }
        }
        SIZE_T next = region_base + region_size;
        if (next <= addr) {
            break;
        }
        addr = next;
    }
    CloseHandle(proc);
}

// Cheap per-frame path: re-point only the already-discovered records. Reads 16 bytes each,
// so it is safe to run every frame; self-heals a record ClientG rewrote back to its side crest.
static void TF_Crest_Reverify(void)
{
    if (TF_CrestAddrCount == 0) {
        return;
    }
    TF_CrestSlot slots[TF_CREST_SLOTS];
    if (!TF_Crest_Slots(slots)) {
        return;
    }
    HANDLE proc = TF_Open_ClientG(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION
                                  | PROCESS_QUERY_INFORMATION);
    if (proc == NULL) {
        return;
    }
    const int REC = 16;
    const DWORD SNAPSHOT_GAP_MS = 1000; // the thread snapshot is system-wide: at most one a second on the game thread
    static TF_AddrRange stacks[1024];
    static DWORD snapshot_at = 0;
    int stack_count = 0;
    // Trap: a remembered record's memory may since be a thread's stack, and writing there crashes ClientG.
    bool listed = false;
    for (int a = 0; a < TF_CrestAddrCount; a++) {
        unsigned char cur[REC];
        SIZE_T got = 0;
        if (!ReadProcessMemory(proc, (LPCVOID)TF_CrestAddr[a], cur, REC, &got) || got != (SIZE_T)REC) {
            continue;
        }
        int slot = TF_Crest_Slot_Of(slots, cur);
        if (slot >= 0 && memcmp(cur, slots[slot].rect[slots[slot].want], REC) != 0) {
            if (!listed) {
                if (GetTickCount() - snapshot_at < SNAPSHOT_GAP_MS) {
                    break;
                }
                listed = true;
                snapshot_at = GetTickCount();
                stack_count = TF_Thread_Stacks(proc, stacks, (int)ARRAY_SIZE(stacks));
            }
            if (stack_count < 0
                || !TF_Outside_Stacks(stacks, stack_count, TF_CrestAddr[a], TF_CrestAddr[a] + (SIZE_T)REC)) {
                continue;
            }
            SIZE_T wrote = 0;
            WriteProcessMemory(proc, (LPVOID)TF_CrestAddr[a], slots[slot].rect[slots[slot].want], REC, &wrote);
        }
    }
    CloseHandle(proc);
}

// Rewrites ClientG's four RA sidebar tab-icon name prefixes to the sidebar style's: TD's, TS Nod's, TS GDI's or back
// to RA's, so the launcher looks up that scene's own tab icons (docs/launcher-vs-dll-ownership.md).
static void TF_Patch_ClientG_Tab_Prefix(TFSidebarStyle style)
{
    static const char* const _ra[4] = {"UI_RA_Sidebar_TabIcon_Structure_",
                                       "UI_RA_Sidebar_TabIcon_Infantry_",
                                       "UI_RA_Sidebar_TabIcon_Vehicles_",
                                       "UI_RA_Sidebar_TabIcon_Supers_"};
    static const char* const _td[4] = {"UI_Sidebar_TabIcon_Structure_",
                                       "UI_Sidebar_TabIcon_Infantry_",
                                       "UI_Sidebar_TabIcon_Vehicles_",
                                       "UI_Sidebar_TabIcon_Supers_"};
    // The TS sides' prefixes are exactly as long as RA's, so they fill the slot with no tail.
    static const char* const _tn[4] = {"TF_TN_Sidebar_TabIcon_Structure_",
                                       "TF_TN_Sidebar_TabIcon_Infantry_",
                                       "TF_TN_Sidebar_TabIcon_Vehicles_",
                                       "TF_TN_Sidebar_TabIcon_Supers_"};
    static const char* const _tg[4] = {"TF_TG_Sidebar_TabIcon_Structure_",
                                       "TF_TG_Sidebar_TabIcon_Infantry_",
                                       "TF_TG_Sidebar_TabIcon_Vehicles_",
                                       "TF_TG_Sidebar_TabIcon_Supers_"};
    // A patched slot holds the TD string with the RA string's tail behind its terminator. Matching that, never
    // the bare TD string, keeps the genuine TD prefix elsewhere in the image from being overwritten.
    SIZE_T where[4] = {0, 0, 0, 0};
    unsigned char patched[4][48];
    size_t patched_len[4];
    for (int k = 0; k < 4; k++) {
        size_t ra_len = strlen(_ra[k]) + 1;
        size_t td_len = strlen(_td[k]) + 1;
        memcpy(patched[k], _td[k], td_len);
        memcpy(patched[k] + td_len, _ra[k] + td_len, ra_len - td_len);
        patched_len[k] = ra_len;
    }

    HANDLE proc = TF_Open_ClientG(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION
                                  | PROCESS_QUERY_INFORMATION);
    if (proc == NULL) {
        return;
    }
    {
        static unsigned char scratch[1 << 20];
        const int overlap = 64;
        SIZE_T addr = 0;
        MEMORY_BASIC_INFORMATION mbi;
        while (VirtualQueryEx(proc, (LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
            SIZE_T region_base = (SIZE_T)mbi.BaseAddress;
            SIZE_T region_size = mbi.RegionSize;
            bool image = (mbi.State == MEM_COMMIT) && (mbi.Type == MEM_IMAGE) && (mbi.Protect & 0xEE) != 0
                         && region_size <= ((SIZE_T)256 << 20);
            if (image) {
                for (SIZE_T off = 0; off < region_size; off += (sizeof(scratch) - overlap)) {
                    SIZE_T want = region_size - off;
                    if (want > sizeof(scratch)) {
                        want = sizeof(scratch);
                    }
                    SIZE_T got = 0;
                    if (!ReadProcessMemory(proc, (LPCVOID)(region_base + off), scratch, want, &got) || got == 0) {
                        continue;
                    }
                    for (int k = 0; k < 4; k++) {
                        size_t n = patched_len[k]; // both forms are this long, terminators included
                        if (where[k] != 0 || got < n) {
                            continue;
                        }
                        for (SIZE_T i = 0; i + n <= got; i++) {
                            if ((scratch[i] == 'U' || scratch[i] == 'T')
                                && (memcmp(scratch + i, _ra[k], n) == 0 || memcmp(scratch + i, patched[k], n) == 0
                                    || memcmp(scratch + i, _tn[k], n) == 0 || memcmp(scratch + i, _tg[k], n) == 0)) {
                                where[k] = region_base + off + i;
                                break;
                            }
                        }
                    }
                }
            }
            SIZE_T next = region_base + region_size;
            if (next <= addr) {
                break;
            }
            addr = next;
        }
    }
    for (int k = 0; k < 4; k++) {
        if (where[k] == 0) {
            continue;
        }
        const char* want = style == TF_STYLE_TS_NOD   ? _tn[k]
                           : style == TF_STYLE_TS_GDI ? _tg[k]
                           : style == TF_STYLE_TD     ? _td[k]
                                                      : _ra[k];
        size_t n = strlen(want) + 1;
        char cur[48];
        SIZE_T got = 0;
        if (ReadProcessMemory(proc, (LPCVOID)where[k], cur, n, &got) && got == n && memcmp(cur, want, n) == 0) {
            continue;
        }
        DWORD old_protect = 0;
        if (!VirtualProtectEx(proc, (LPVOID)where[k], n, PAGE_READWRITE, &old_protect)) {
            continue;
        }
        SIZE_T wrote = 0;
        WriteProcessMemory(proc, (LPVOID)where[k], want, n, &wrote);
        DWORD tmp = 0;
        VirtualProtectEx(proc, (LPVOID)where[k], n, old_protect, &tmp);
    }
    CloseHandle(proc);
}

// Superweapons whose cameo acts on one left click with no targeting cursor: the Firestorm toggles, the
// Hunter Seeker launches. The launcher patch sends their clicks to CNC_Handle_Sidebar_Request as build requests.
static SpecialWeaponType const TF_ClickSpecials[] = {SPC_TS_FIRESTORM, SPC_TS_HUNTSEEK};

static int TF_Click_Special_Index(int buildable_type, int buildable_id)
{
    if (buildable_type == RTTI_SPECIAL) {
        for (int i = 0; i < (int)ARRAY_SIZE(TF_ClickSpecials); i++) {
            if (buildable_id == TF_ClickSpecials[i]) {
                return (i);
            }
        }
    }
    return (-1);
}

/***********************************************************************************************
 * TF_Patch_ClientG_Click_Specials -- A left click on a click special's cameo reaches the DLL. *
 *                                                                                             *
 *    ClientG's cameo left-click handler (0x73E950) forks at 0x73EA39 on "is this entry a      *
 *    superweapon?": a ready superweapon opens the launcher's targeting cursor, any other      *
 *    entry falls through to the build request send at 0x73ECE9. The patch jumps from the      *
 *    fork to a few instructions in the zero-filled tail of ClientG's last code page, which    *
 *    send the entries in TF_ClickSpecials straight to the build send in every state and put   *
 *    every other entry back on the original path.                                             *
 *                                                                                             *
 *    ClientG loads at its fixed base (no relocations), so the addresses hold for the shipped  *
 *    build. Both spots are checked byte for byte first; a launcher that differs is left       *
 *    alone and these superweapons keep the targeting route. The patch lives as long as the   *
 *    launcher process, across matches; an older version of it is replaced with the fork       *
 *    set back to stock while the new instructions go in.                                      *
 *=============================================================================================*/
void TF_Put_Rel32(unsigned char* at, SIZE_T next, SIZE_T target)
{
    int rel = (int)((long long)target - (long long)next);
    memcpy(at, &rel, 4);
}

static const char* TF_Patch_Click_Specials_In(HANDLE proc)
{
    static const SIZE_T FORK = 0x73EA39;
    static const SIZE_T SUPER_PATH = 0x73EA45;
    static const SIZE_T OTHER_TYPES = 0x73EBD7;
    static const SIZE_T BUILD_SEND = 0x73ECE9;
    static const SIZE_T CAVE = 0x1BE91A0;
    static const unsigned char stock[12] = {0x8B, 0x4E, 0x20, 0x83, 0xF9, 0x0B, 0x0F, 0x85, 0x92, 0x01, 0x00, 0x00};

    // Cave: the original fork; jne SUPER_PATH unless [esi+18h] (BuildableType) is RTTI_SPECIAL; per special,
    // je BUILD_SEND when [esi+1Ch] (BuildableID) is its id; then jmp SUPER_PATH.
    enum { HEAD = 22, PER_SPECIAL = 10, TAIL = 5, CAVE_MAX = HEAD + PER_SPECIAL * 8 + TAIL };
    unsigned char cave[CAVE_MAX] = {0x8B, 0x4E, 0x20, 0x83, 0xF9, 0x0B, 0x0F, 0x85, 0, 0, 0, 0,
                                    0x83, 0x7E, 0x18, (unsigned char)RTTI_SPECIAL, 0x0F, 0x85, 0, 0, 0, 0};
    TF_Put_Rel32(cave + 8, CAVE + 12, OTHER_TYPES);
    TF_Put_Rel32(cave + 18, CAVE + 22, SUPER_PATH);
    size_t len = HEAD;
    for (int i = 0; i < (int)ARRAY_SIZE(TF_ClickSpecials) && len + PER_SPECIAL + TAIL <= CAVE_MAX; i++) {
        unsigned char const test[6] = {0x83, 0x7E, 0x1C, (unsigned char)TF_ClickSpecials[i], 0x0F, 0x84};
        memcpy(cave + len, test, sizeof(test));
        TF_Put_Rel32(cave + len + 6, CAVE + len + PER_SPECIAL, BUILD_SEND);
        len += PER_SPECIAL;
    }
    cave[len] = 0xE9;
    TF_Put_Rel32(cave + len + 1, CAVE + len + TAIL, SUPER_PATH);
    len += TAIL;
    unsigned char fork[12] = {0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
    TF_Put_Rel32(fork + 1, FORK + 5, CAVE);

    unsigned char cur_fork[sizeof(fork)];
    unsigned char cur_cave[CAVE_MAX];
    SIZE_T got_fork = 0;
    SIZE_T got_cave = 0;
    ReadProcessMemory(proc, (LPCVOID)FORK, cur_fork, sizeof(cur_fork), &got_fork);
    ReadProcessMemory(proc, (LPCVOID)CAVE, cur_cave, len, &got_cave);
    bool readable = (got_fork == sizeof(cur_fork) && got_cave == len);
    bool cave_current = readable && memcmp(cur_cave, cave, len) == 0;
    bool cave_older = readable && memcmp(cur_cave, cave, 12) == 0;
    bool cave_free = readable;
    for (size_t i = 0; cave_free && i < len; i++) {
        cave_free = (cur_cave[i] == 0);
    }
    bool fork_ours = readable && memcmp(cur_fork, fork, sizeof(fork)) == 0;
    bool fork_stock = readable && memcmp(cur_fork, stock, sizeof(stock)) == 0;

    const char* result = "already patched";
    if (!readable) {
        result = "not readable, left alone";
    } else if (!(fork_ours && cave_current)) {
        if (!(fork_stock || fork_ours) || !(cave_free || cave_older)) {
            result = "unknown launcher build, left alone";
        } else {
            result = "patched";
            SIZE_T spots[3] = {FORK, CAVE, FORK};
            unsigned char const* bytes[3] = {stock, cave, fork};
            SIZE_T sizes[3] = {sizeof(stock), len, sizeof(fork)};
            for (int k = fork_ours ? 0 : 1; k < 3; k++) {
                DWORD old_protect = 0;
                SIZE_T wrote = 0;
                if (!VirtualProtectEx(proc, (LPVOID)spots[k], sizes[k], PAGE_EXECUTE_READWRITE, &old_protect)) {
                    result = "VirtualProtectEx failed";
                    break;
                }
                WriteProcessMemory(proc, (LPVOID)spots[k], bytes[k], sizes[k], &wrote);
                DWORD tmp = 0;
                VirtualProtectEx(proc, (LPVOID)spots[k], sizes[k], old_protect, &tmp);
                FlushInstructionCache(proc, (LPCVOID)spots[k], sizes[k]);
                if (wrote != sizes[k]) {
                    result = "write failed";
                    break;
                }
            }
        }
    }
    return (result);
}

/*
**	Match start, from the simulation process: patches the launcher across processes.
*/
static void TF_Patch_ClientG_Click_Specials(void)
{
    HANDLE proc = TF_Open_ClientG(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION
                                  | PROCESS_QUERY_INFORMATION);
    if (proc == NULL) {
        return;
    }
    TF_Patch_Click_Specials_In(proc);
    CloseHandle(proc);
}

// ClientG loads this DLL briefly at its own startup on every machine, LAN joiners included. That load patches
// the launcher from inside: click specials, event hook and keys (docs/launcher-vs-dll-ownership.md).
static const char* TF_Launcher_Resident_Install(void);
static const char* TF_Patch_Launcher_Keys_In(void);

void TF_Patch_Launcher_At_Load(void)
{
    char exe[MAX_PATH] = "";
    GetModuleFileNameA(NULL, exe, sizeof(exe));
    const char* name = strrchr(exe, '\\');
    name = (name != NULL) ? name + 1 : exe;
    if (_stricmp(name, "ClientG.exe") == 0) {
        TF_Patch_Click_Specials_In(GetCurrentProcess());
        TF_Launcher_Resident_Install();
#if TF_DEV_BUILD || TF_BETA_BUILD
        char log[MAX_PATH], old[MAX_PATH];
        if (TF_Documents_Path("tf_deploy_key.log", log, sizeof(log))
            && TF_Documents_Path("tf_deploy_key.old.log", old, sizeof(old))) {
            MoveFileExA(log, old, MOVEFILE_REPLACE_EXISTING);
        }
        TF_Deploy_Key_Log("launcher: %s", TF_Patch_Launcher_Keys_In());
#else
        TF_Patch_Launcher_Keys_In();
#endif
        TF_Launcher_Install();
    } else {
        TF_Megamap_Patch_Server();
    }
}

static void TF_Patch_ClientG_Crest(void)
{
    TF_CrestMatchStartFrame = (int)Frame;
    TF_CrestScanNext = 0;

    TF_CrestSlot slots[TF_CREST_SLOTS];
    if (TF_Crest_Slots(slots)) {
        const char* const faction = TF_House_Faction_Key((int)TF_Local_ActLike());
        TF_Patch_ClientG_Tab_Prefix(faction != NULL ? TF_Sidebar_Style(faction) : TF_STYLE_RA);
    }
}

// Full scans run on a worker thread, one at a time, from a copy of the slot table: each reads hundreds of MB
// of the launcher's heap and would stall the game thread. A request made while one runs is dropped.
static TF_CrestSlot TF_CrestScanSlots[TF_CREST_SLOTS];
static volatile LONG TF_CrestScanBusy = 0;

static DWORD WINAPI TF_Crest_Scan_Thread(LPVOID self)
{
    TF_Crest_Full_Scan(TF_CrestScanSlots);
    InterlockedExchange(&TF_CrestScanBusy, 0);
    FreeLibraryAndExitThread((HMODULE)self, 0);
    return 0;
}

static void TF_Crest_Request_Scan(void)
{
    TF_CrestSlot slots[TF_CREST_SLOTS];
    if (!TF_Crest_Slots(slots)) {
        return;
    }
    if (InterlockedCompareExchange(&TF_CrestScanBusy, 1, 0) != 0) {
        return;
    }
    for (int s = 0; s < TF_CREST_SLOTS; s++) {
        TF_CrestScanSlots[s] = slots[s];
    }
    HANDLE thread = TF_Start_Pinned_Worker(TF_Crest_Scan_Thread);
    if (thread == NULL) {
        InterlockedExchange(&TF_CrestScanBusy, 0);
        return;
    }
    CloseHandle(thread);
}

// Every fifth frame re-points the known crest records; at widening gaps over a match's opening, requests a
// heap scan for the record ClientG creates on its first radar draw (docs/radar-crest-ram-spike.md).
static void TF_Crest_Tick(void)
{
    if (((int)Frame % 5) == 0) {
        TF_Crest_Reverify();
    }
    static const int _scan_at[] = {0, 6, 12, 24, 48, 96, 192, 384};
    const int count = (int)(sizeof(_scan_at) / sizeof(_scan_at[0]));
    int since = (int)Frame - TF_CrestMatchStartFrame;
    if (since >= 0 && TF_CrestScanNext < count && since >= _scan_at[TF_CrestScanNext]) {
        TF_CrestScanNext++;
        TF_Crest_Request_Scan();
    }
}

// Launcher-resident patches: each launcher's copy of the DLL hooks ClientG's event dispatcher. When the host's @@TFL
// message names its player's house, it patches the crest, tab icons and EVA (docs/launcher-vs-dll-ownership.md).
static volatile LONG TF_LauncherRequest = 0;
static HANDLE TF_LauncherWake = NULL;

// Runs the patches the host runs for itself, in this launcher, each time the event hook wakes it; then keeps
// the crest up for three minutes at 15 ticks a second, through the scan burst and the match opening.
static DWORD WINAPI TF_Launcher_Resident_Thread(LPVOID)
{
    int ticks_left = 0;
    for (;;) {
        WaitForSingleObject(TF_LauncherWake, (ticks_left > 0) ? 1000 / 15 : INFINITE);
        if (InterlockedExchange(&TF_LauncherRequest, 0) != 0) {
            TF_Mailbox_Write_EVA_Voice();
            TF_Patch_ClientG_Crest();
            ticks_left = 15 * 180;
        }
        if (ticks_left > 0) {
            Frame++;
            TF_Crest_Tick();
            ticks_left--;
        }
    }
    return 0;
}

static bool TF_Parse_Hex64(const char* text, unsigned long long& value)
{
    value = 0;
    for (int i = 0; i < 16; i++) {
        char c = text[i];
        int digit = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
        if (digit < 0) {
            return false;
        }
        value = (value << 4) | (unsigned)digit;
    }
    return true;
}

// In ClientG: sends mod command 4 with x and y to the host for this player, built and queued as the launcher's own
// mod-command send at 0x168AC2E builds and queues one. False when nothing was sent.
bool TF_Launcher_Send_Mod_Command_4(int x, int y)
{
    static const SIZE_T INIT_CALL = 0x168ACA0;
    static const SIZE_T SEND_CALL = 0x168ACBA;
    static const SIZE_T EVENT_INIT = 0x12A2AE0;
    static const SIZE_T SESSION = 0x110F6E0;
    static const SIZE_T EVENT_SEND = 0x10F8640;
    static const SIZE_T EVENT_POST = 0x10F82D0;
    static const SIZE_T EVENT_FREE = 0x73BC50;
    static const SIZE_T MOD_COMMANDS_ON = 0x20E39B1;
    static const int MOD_COMMAND_4 = 0x1035 - 0x1026;
    typedef void(__thiscall * EventInitFn)(void* event, int type, int x, int y, int x2, int y2);
    typedef void*(__cdecl * SessionFn)(void);
    typedef void*(__thiscall * SessionPlayerFn)(void* session);
    typedef void(__thiscall * EventSendFn)(void* event, int player, int flags);
    typedef void(__thiscall * EventFn)(void* event);

    // Trap: these calls are ClientG 1.153's; on any other build the call sites differ and nothing is sent.
    if (*(unsigned char const*)INIT_CALL != 0xE8 || INIT_CALL + 5 + *(int const*)(INIT_CALL + 1) != EVENT_INIT
        || *(unsigned char const*)SEND_CALL != 0xE8 || SEND_CALL + 5 + *(int const*)(SEND_CALL + 1) != EVENT_SEND) {
        return false;
    }
    if (*(volatile unsigned char const*)MOD_COMMANDS_ON != 1) {
        return false;
    }
    void* session = ((SessionFn)SESSION)();
    if (session == NULL) {
        return false;
    }
    void* player = ((SessionPlayerFn)(*(void***)session)[0x60 / 4])(session);
    if (player == NULL) {
        return false;
    }
    alignas(16) unsigned char event[0x100] = {};
    ((EventInitFn)EVENT_INIT)(event, MOD_COMMAND_4, x, y, -1, -1);
    ((EventSendFn)EVENT_SEND)(event, *(int const*)((unsigned char const*)player + 0x1E8), 0);
    ((EventFn)EVENT_POST)(event);
    ((EventFn)EVENT_FREE)(event);
    return true;
}

// In ClientG: sends this player's sidebar switches to the host (docs/player-settings.md).
static void TF_Launcher_Send_Sidebar_Choices(void)
{
    TF_Launcher_Send_Mod_Command_4(TF_SIDEBAR_CHOICE_MARK, TF_Settings_Sidebar_Bits());
}

extern "C" void __cdecl TF_Launcher_Event_Hook(unsigned char* event)
{
    static const int MESSAGE_EVENT = 6;
    TF_Music_Launcher_Tick();
    if (*(int*)(event + 0x10) != MESSAGE_EVENT) {
        return;
    }
    unsigned len = *(unsigned*)(event + 0x190);
    unsigned cap = *(unsigned*)(event + 0x194);
    const char* text = (cap >= 16) ? *(const char**)(event + 0x180) : (const char*)(event + 0x180);
    if (text == NULL || len < 24 || memcmp(text, "@@TFL:", 6) != 0 || text[22] != ':') {
        return;
    }
    *(int*)(event + 0x19C) = 0x7F;

    unsigned long long target = 0;
    if (!TF_Parse_Hex64(text + 6, target)) {
        return;
    }
    int house = atoi(text + 23);
    if (target == 0) { // a single-player mission's message carries no player ID
        TF_Music_Resolve_House(house, true);
        return;
    }
    if (*(volatile unsigned char*)TF_CLIENTG_LOCAL_KNOWN == 0) {
        return;
    }
    unsigned long long local = *(volatile unsigned long long*)TF_CLIENTG_LOCAL_ID;
    if (target != local) {
        return;
    }
    InterlockedExchange(&TF_LauncherActLike, house);
    InterlockedExchange(&TF_LauncherRequest, 1);
    TF_Music_Resolve_House(house, false);
    const char* const faction = TF_House_Faction_Key(house);
    TF_Radar_Cabal_Want(faction != NULL && strcmp(faction, "TSNOD") == 0);
    TF_Launcher_Send_Sidebar_Choices();
    if (TF_LauncherWake == NULL) {
        TF_LauncherWake = CreateEventA(NULL, FALSE, FALSE, NULL);
        HANDLE thread = CreateThread(NULL, 0, TF_Launcher_Resident_Thread, NULL, 0, NULL);
        if (thread != NULL) {
            CloseHandle(thread);
        }
    }
    if (TF_LauncherWake != NULL) {
        SetEvent(TF_LauncherWake);
    }
}

bool TF_Write_Own_Code(SIZE_T at, const unsigned char* bytes, size_t len)
{
    DWORD old_protect = 0;
    if (!VirtualProtect((LPVOID)at, len, PAGE_EXECUTE_READWRITE, &old_protect)) {
        return false;
    }
    memcpy((void*)at, bytes, len);
    DWORD tmp = 0;
    VirtualProtect((LPVOID)at, len, old_protect, &tmp);
    FlushInstructionCache(GetCurrentProcess(), (LPCVOID)at, len);
    return true;
}

/*
**	Runs in the launcher's own process at the DLL's startup load: pins the DLL so the hook's
**	target stays, takes the mod folder from the DLL's own path, and hooks the dispatcher.
*/
static const char* TF_Launcher_Resident_Install(void)
{
    static const SIZE_T DISPATCH = 0x783B82;
    static const SIZE_T RESUME = 0x783B91;
    static const SIZE_T UNKNOWN_EVENT = 0x786307;
    static const SIZE_T CAVE = 0x1BE9240;
    static const unsigned char stock[15] = {0x8B, 0x43, 0x10, 0x8D, 0x48, 0xFF, 0x83, 0xF9,
                                            0x0D, 0x0F, 0x87, 0x76, 0x27, 0x00, 0x00};

    unsigned char const* site = (unsigned char const*)DISPATCH;
    if (memcmp(site, stock, sizeof(stock)) != 0) {
        return "dispatcher: unknown launcher build, left alone";
    }
    unsigned char const* cave_now = (unsigned char const*)CAVE;
    for (int i = 0; i < 40; i++) {
        if (cave_now[i] != 0) {
            return "dispatcher: cave in use, left alone";
        }
    }

    HMODULE self = NULL;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            (LPCSTR)&TF_Launcher_Event_Hook,
                            &self)) {
        return "dispatcher: could not pin the DLL";
    }
    char path[MAX_PATH] = "";
    GetModuleFileNameA(self, path, sizeof(path));
    char* data_dir = strrchr(path, '\\');
    if (data_dir != NULL) {
        *data_dir = 0;
        data_dir = strrchr(path, '\\');
    }
    if (data_dir != NULL && _stricmp(data_dir + 1, "Data") == 0) {
        data_dir[1] = 0;
        strncpy(TF_ModRootPath, path, sizeof(TF_ModRootPath));
        TF_ModRootPath[sizeof(TF_ModRootPath) - 1] = 0;
    }

    /*
    **	pushad / push ebx / call TF_Launcher_Event_Hook / add esp,4 / popad, then the
    **	dispatcher's own type check and switch jump.
    */
    unsigned char cave[33] = {0x60, 0x53, 0xB8, 0, 0, 0, 0, 0xFF, 0xD0, 0x83, 0xC4, 0x04, 0x61,
                              0x8B, 0x43, 0x10, 0x8D, 0x48, 0xFF, 0x83, 0xF9, 0x0D,
                              0x0F, 0x87, 0, 0, 0, 0, 0xE9, 0, 0, 0, 0};
    SIZE_T hook = (SIZE_T)&TF_Launcher_Event_Hook;
    memcpy(cave + 3, &hook, 4);
    TF_Put_Rel32(cave + 24, CAVE + 28, UNKNOWN_EVENT);
    TF_Put_Rel32(cave + 29, CAVE + 33, RESUME);
    unsigned char jump[15] = {0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
    TF_Put_Rel32(jump + 1, DISPATCH + 5, CAVE);

    TF_InLauncher = true;
    if (!TF_Write_Own_Code(CAVE, cave, sizeof(cave)) || !TF_Write_Own_Code(DISPATCH, jump, sizeof(jump))) {
        TF_InLauncher = false;
        return "dispatcher: write failed";
    }
    return "dispatcher hooked";
}

// In ClientG at the DLL's startup load: deploy becomes mod command 1 and select-all sends mod command 2
// before its stock handler, so both reach the host for every player (docs/launcher-vs-dll-ownership.md).
static const char* TF_Patch_Launcher_Keys_In(void)
{
    static const SIZE_T DISPATCH = 0x168A1B0;
    static const SIZE_T MOD_SEND = 0x168ABDB;
    static const SIZE_T TABLE = 0x168AD74;
    static const SIZE_T CAVE = 0x1BE9280;
    struct Slot
    {
        int index;
        SIZE_T stock;
        unsigned command;
    };
    static const Slot deploy = {10, 0x168AB18, 0x1020};
    static const Slot home = {5, 0x168AB0C, 0x100B};
    static const Slot selects[2] = {{8, 0x168A830, 0x101B}, {7, 0x168A9E7, 0x101A}};

    SIZE_T const deploy_slot = TABLE + deploy.index * 4;
    SIZE_T const home_slot = TABLE + home.index * 4;
    if (*(SIZE_T const*)deploy_slot != deploy.stock || *(SIZE_T const*)home_slot != home.stock
        || *(SIZE_T const*)(TABLE + selects[0].index * 4) != selects[0].stock
        || *(SIZE_T const*)(TABLE + selects[1].index * 4) != selects[1].stock) {
        return "keys: unknown launcher build, left alone";
    }
    for (int i = 0; i < 0x60; i++) {
        if (((unsigned char const*)CAVE)[i] != 0) {
            return "keys: cave in use, left alone";
        }
    }

    /*
    **	mov ebx,0x1032 / jmp MOD_SEND
    */
    unsigned char deploy_stub[10] = {0xBB, 0x32, 0x10, 0x00, 0x00, 0xE9, 0, 0, 0, 0};
    TF_Put_Rel32(deploy_stub + 6, CAVE + 10, MOD_SEND);
    if (!TF_Write_Own_Code(CAVE, deploy_stub, sizeof(deploy_stub))) {
        return "keys: write failed";
    }
    SIZE_T target = CAVE;
    if (!TF_Write_Own_Code(deploy_slot, (unsigned char const*)&target, 4)) {
        return "keys: write failed";
    }

    /*
    **	Camera to yard: mov ebx,0x1034 / jmp MOD_SEND
    */
    unsigned char home_stub[10] = {0xBB, 0x34, 0x10, 0x00, 0x00, 0xE9, 0, 0, 0, 0};
    TF_Put_Rel32(home_stub + 6, CAVE + 0x10 + 10, MOD_SEND);
    target = CAVE + 0x10;
    if (!TF_Write_Own_Code(CAVE + 0x10, home_stub, sizeof(home_stub))
        || !TF_Write_Own_Code(home_slot, (unsigned char const*)&target, 4)) {
        return "keys: write failed";
    }

    /*
    **	mov [edi+24h],0x1033 / push edi / mov ecx,esi / call DISPATCH /
    **	mov [edi+24h],<command> / jmp <stock handler>
    */
    for (int s = 0; s < 2; s++) {
        SIZE_T const at = CAVE + 0x20 + s * 0x20;
        unsigned char stub[27] = {0xC7, 0x47, 0x24, 0x33, 0x10, 0x00, 0x00, 0x57, 0x8B, 0xCE, 0xE8, 0, 0, 0, 0,
                                  0xC7, 0x47, 0x24, 0, 0, 0, 0, 0xE9, 0, 0, 0, 0};
        TF_Put_Rel32(stub + 11, at + 15, DISPATCH);
        memcpy(stub + 18, &selects[s].command, 4);
        TF_Put_Rel32(stub + 23, at + 27, selects[s].stock);
        target = at;
        if (!TF_Write_Own_Code(at, stub, sizeof(stub))
            || !TF_Write_Own_Code(TABLE + selects[s].index * 4, (unsigned char const*)&target, 4)) {
            return "keys: write failed";
        }
    }
    return "keys routed through mod commands";
}

// Host side: at match start and twice more while joiners load, tells each human player's launcher which
// house its player is. The launcher-resident hook acts on its own player's message and hides them all.
static int TF_TellLaunchersStart = -100000;
static int TF_TellLaunchersNext = 0;

static void TF_Tell_Launchers(void)
{
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass* house = Houses.Ptr(i);
        if (house == NULL || !house->IsActive || !house->IsHuman) {
            continue;
        }
        unsigned long long id = (unsigned long long)DLLExportClass::Get_GlyphX_Player_ID(house);
        char text[48];
        snprintf(text, sizeof(text), "@@TFL:%08x%08x:%d", (unsigned)(id >> 32), (unsigned)id, (int)house->ActLike);
        DLLExportClass::On_Message(house, text, 0.0f, MESSAGE_TYPE_DIRECT, -1);
    }
}

static void TF_Tell_Launchers_Start(void)
{
    TF_TellLaunchersStart = (int)Frame;
    TF_TellLaunchersNext = 0;
}

static void TF_Tell_Launchers_Tick(void)
{
    static const int _tell_at[] = {1, 45, 150};
    int since = (int)Frame - TF_TellLaunchersStart;
    if (since >= 0 && TF_TellLaunchersNext < (int)(sizeof(_tell_at) / sizeof(_tell_at[0]))
        && since >= _tell_at[TF_TellLaunchersNext]) {
        TF_TellLaunchersNext++;
        TF_Tell_Launchers();
    }
}

// Records the mod's root, its DLL's folder where readable, once its CCDATA path registers, and deletes any TD
// map copies an older install of the mod left in Local_Custom_Maps/Red_Alert/.
static void TF_Note_Mod_Root(const char* mod_path)
{
    static bool _noted = false;
    if (_noted || mod_path == NULL) {
        return;
    }
    char root[MAX_PATH];
    strncpy(root, mod_path, sizeof(root));
    root[sizeof(root) - 1] = 0;
    int len = (int)strlen(root);
    while (len > 0 && (root[len - 1] == '\\' || root[len - 1] == '/')) {
        root[--len] = 0;
    }
    // Only the mod's own registration ends in CCDATA; the launcher also
    // registers the base game's COMMUNITY folder through this call.
    if (len < 6 || _stricmp(root + len - 6, "CCDATA") != 0) {
        return;
    }
    root[len - 6] = 0; // now "<mod>\" (keeps the trailing separator)
    _noted = true;
    char own[MAX_PATH];
    if (TF_Mod_Folder(own, sizeof(own) - 1)) {
        snprintf(root, sizeof(root), "%s\\", own);
    }
    strncpy(TF_ModRootPath, root, sizeof(TF_ModRootPath));
    TF_ModRootPath[sizeof(TF_ModRootPath) - 1] = 0;

    const char* profile = getenv("USERPROFILE");
    if (profile == NULL || profile[0] == 0) {
        return;
    }
    char dst_dir[MAX_PATH];
    snprintf(dst_dir, sizeof(dst_dir), "%s\\Documents\\CnCRemastered\\Local_Custom_Maps\\Red_Alert", profile);

    static char const* const exts[] = {"MPR", "TGA", "JSON"};
    for (int map = 1; map <= 0x1F; map++) {
        for (int e = 0; e < (int)(sizeof(exts) / sizeof(exts[0])); e++) {
            char dst[MAX_PATH];
            snprintf(dst,
                     sizeof(dst),
                     "%s\\UGC_F1BE%012X_%016X_MAPDATA.%s",
                     dst_dir,
                     (unsigned)map,
                     (unsigned)map,
                     exts[e]);
            DeleteFileA(dst);
        }
    }
}

void DLLExportClass::Add_Mod_Path(const char* mod_path)
{
    char* copy_path = strdup(mod_path);
    ModSearchPaths.Add(copy_path);

    // TF: the mod's own CCDATA registration records the mod's root.
    TF_Note_Mod_Root(mod_path);
    // TF: an enabled TS-HD-Assets pack registers its CCDATA here, with its marker.
    TF_Note_Mod_Path(mod_path);
}

/**************************************************************************************************
 * DLLExportClass::Set_Content_Directory -- Update the locations that the original code will load from
 *
 * In: Main (official) content directory
 *
 * Out:
 *
 *
 *
 * History: 2/20/2020 2:03PM - ST
 **************************************************************************************************/
void DLLExportClass::Set_Content_Directory(const char* content_directory)
{
    CCFileClass::Clear_Search_Drives();
    CCFileClass::Reset_Raw_Path();

    if ((content_directory == NULL || strlen(content_directory) == 0) && ModSearchPaths.Count() == 0) {
        return;
    }

    char* all_paths = new char[_MAX_PATH * 100];
    *all_paths = 0;

    for (int i = 0; i < ModSearchPaths.Count(); i++) {
        if (i != 0) {
            strcat(all_paths, ";");
        }
        strcat(all_paths, ModSearchPaths[i]);
    }

    if (ModSearchPaths.Count() && content_directory && strlen(content_directory)) {
        strcat(all_paths, ";");
    }
    if (content_directory) {
        strcat(all_paths, content_directory);
    }

    CCFileClass::Set_Search_Drives(all_paths);

    delete[] all_paths;
}

/**************************************************************************************************
 * DLLExportClass::Config
 *
 * History: 1/16/2020 - SKY
 **************************************************************************************************/
void DLLExportClass::Config(const CNCRulesDataStruct& rules)
{
    for (int i = 0; i < 3; ++i) {
        Rule.Diff[i].FirepowerBias = rules.Difficulties[i].FirepowerBias;
        Rule.Diff[i].GroundspeedBias = rules.Difficulties[i].GroundspeedBias;
        Rule.Diff[i].AirspeedBias = rules.Difficulties[i].AirspeedBias;
        Rule.Diff[i].ArmorBias = rules.Difficulties[i].ArmorBias;
        Rule.Diff[i].ROFBias = rules.Difficulties[i].ROFBias;
        Rule.Diff[i].CostBias = rules.Difficulties[i].CostBias;
        Rule.Diff[i].BuildSpeedBias = rules.Difficulties[i].BuildSpeedBias;
        Rule.Diff[i].RepairDelay = rules.Difficulties[i].RepairDelay;
        Rule.Diff[i].BuildDelay = rules.Difficulties[i].BuildDelay;
        Rule.Diff[i].IsBuildSlowdown = rules.Difficulties[i].IsBuildSlowdown ? 1 : 0;
        Rule.Diff[i].IsWallDestroyer = rules.Difficulties[i].IsWallDestroyer ? 1 : 0;
        Rule.Diff[i].IsContentScan = rules.Difficulties[i].IsContentScan ? 1 : 0;
    }
}

/**************************************************************************************************
 * DLLExportClass::Set_Home_Cell
 *
 * History: 2/14/2020 - LLL
 **************************************************************************************************/
void DLLExportClass::Set_Home_Cell(int x, int y, uint64 player_id)
{
    if (GAME_TO_PLAY == GAME_NORMAL) {
        MultiplayerStartPositions[0] = XY_Cell(x, y);
    } else {
        for (int i = 0; i < MAX_PLAYERS && i < 4; i++) {
            if (GlyphxPlayerIDs[i] == player_id) {
                MultiplayerStartPositions[i] = XY_Cell(x, y);
            }
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::On_Play_Movie
 *
 * History: 7/23/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::On_Play_Movie(const char* movie_name, ThemeType theme, bool immediate)
{
    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_MOVIE;
    new_event.Movie.MovieName = movie_name;
    new_event.Movie.Theme = (int)theme;
    new_event.Movie.Immediate = immediate;

    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::On_Display_Briefing_Text
 *
 * Called when Red Alert wants to display the mission breifing screen before a mission.
 *
 * History: 12/04/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::On_Display_Briefing_Text()
{
    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_BRIEFING_SCREEN;
    // TF: a co-op mission sends the briefing to each human player, as a multiplayer launcher needs a player.
    if (TF_Coop_Mission()) {
        for (int index = 0; index < Houses.Count(); index++) {
            HouseClass* house = Houses.Ptr(index);
            if (house != NULL && TF_Coop_Human(house)) {
                new_event.GlyphXPlayerID = Get_GlyphX_Player_ID(house);
                EventCallback(new_event);
            }
        }
        return;
    }
    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::On_Sound_Effect -- Called when C&C wants to play a sound effect
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/20/2019 2:39PM - ST
 **************************************************************************************************/
void DLLExportClass::On_Sound_Effect(const HouseClass* player_ptr,
                                     int sound_effect_index,
                                     const char* extension,
                                     int variation,
                                     COORDINATE coord)
{
    // player_ptr could be NULL

    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_SOUND_EFFECT;
    new_event.SoundEffect.SFXIndex = sound_effect_index;
    new_event.SoundEffect.Variation = variation;

    new_event.GlyphXPlayerID = 0;
    if (player_ptr != NULL) {
        new_event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
    }

    if (coord == 0) {
        new_event.SoundEffect.PixelX = -1;
        new_event.SoundEffect.PixelY = -1;
    } else {
        // Use world pixel coordinates
        // TF: Lepton_To_Pixel's signed cast turns cell 128 and beyond negative.
        new_event.SoundEffect.PixelX = Coord_X(coord) * ICON_PIXEL_W / ICON_LEPTON_W;
        new_event.SoundEffect.PixelY = Coord_Y(coord) * ICON_PIXEL_W / ICON_LEPTON_W;
    }

    if (sound_effect_index >= VOC_FIRST && sound_effect_index < VOC_COUNT) {
        strncpy(new_event.SoundEffect.SoundEffectName, SoundEffectName[sound_effect_index].Name, 16);
        if (extension != NULL) {
            strncat(new_event.SoundEffect.SoundEffectName, extension, 16);
        }
        new_event.SoundEffect.SoundEffectPriority = SoundEffectName[sound_effect_index].Priority;
        new_event.SoundEffect.SoundEffectContext = SoundEffectName[sound_effect_index].Where;

        // TF: radar on/off plays each era's own pair: TD's for GDI and Nod, TS's for TS GDI, RA's for the rest.
        // The launcher's own auto-fire of the stock pair is silenced by stub WAVs (docs/building-sound-routing.md).
        if (sound_effect_index == VOC_RADAR_ON || sound_effect_index == VOC_RADAR_OFF) {
            bool ts_faction = (player_ptr != NULL && Is_TS_Era(player_ptr->ActLike));
            bool td_faction = (player_ptr != NULL
                               && (player_ptr->ActLike == HOUSE_GOOD || player_ptr->ActLike == HOUSE_BAD));
            const char* name;
            if (sound_effect_index == VOC_RADAR_ON) {
                name = ts_faction ? "TSCOMMUP1" : (td_faction ? "TFRADRON" : "RAORADON");
            } else {
                name = ts_faction ? "TSRADARDN1" : (td_faction ? "TFRADROF" : "RAORADOF");
            }
            strncpy(new_event.SoundEffect.SoundEffectName, name, 16);
            new_event.SoundEffect.SoundEffectName[15] = '\0';
        }

        // TF: GDI, Nod and TS GDI answer in their own era's unit voices (docs/ts-gdi-faction.md): infantry on
        // the .V01/.V03 takes, vehicles (negative variation) on the .V00/.V02 radio takes.
        if (player_ptr != NULL
            && (player_ptr->ActLike == HOUSE_GOOD || player_ptr->ActLike == HOUSE_BAD
                || Is_TS_Era(player_ptr->ActLike))) {
            bool const ts_voice = Is_TS_Era(player_ptr->ActLike);
            const char* td_base = NULL;
            switch (sound_effect_index) {
            case VOC_ACKNOWL:    td_base = "TDACKNO";   break;
            case VOC_REPORT:     td_base = "TDREPORT1"; break;
            case VOC_YESSIR:     td_base = "TDYESSIR1"; break;
            case VOC_READY:      td_base = "TDREADY";   break;
            case VOC_AWAIT:      td_base = "TDAWAIT1";  break;
            case VOC_ROGER:      td_base = "TDROGER";   break;
            case VOC_RIGHT_AWAY: td_base = "TDRITAWAY"; break;
            case VOC_UGOTIT:     td_base = "TDUGOTIT";  break;
            case VOC_AFFIRM:     td_base = "TDAFFIRM1"; break;
            case VOC_NO_PROB:    td_base = "TDNOPROB";  break;
            case VOC_TD_MOVEOUT: td_base = "TDMOVOUT1"; break;
            case VOC_VEHIC:      td_base = "TDVEHIC1";  break;
            case VOC_TD_UNIT1:   td_base = "TDUNIT1";   break;
            default:             break;
            }
            if (td_base != NULL && ts_voice) {
                static const struct
                {
                    const char* td;
                    const char* ts;
                } _ts_bases[] = {
                    {"TDACKNO", "TSACKNO"},       {"TDREPORT1", "TSREPORT1"},
                    {"TDYESSIR1", "TSYESSIR1"},   {"TDREADY", "TSREADY"},
                    {"TDAWAIT1", "TSAWAIT1"},     {"TDROGER", "TSROGER"},
                    {"TDRITAWAY", "TSRITAWAY"},   {"TDUGOTIT", "TSUGOTIT"},
                    {"TDAFFIRM1", "TSAFFIRM1"},   {"TDNOPROB", "TSNOPROB"},
                    {"TDMOVOUT1", "TSMOVOUT1"},   {"TDVEHIC1", "TSVEHIC1"},
                    {"TDUNIT1", "TSUNIT1"},
                };
                for (int i = 0; i < (int)(sizeof(_ts_bases) / sizeof(_ts_bases[0])); i++) {
                    if (strcmp(td_base, _ts_bases[i].td) == 0) {
                        td_base = _ts_bases[i].ts;
                        break;
                    }
                }
            }
            if (td_base != NULL) {
                const char* vext;
                if (variation < 0) {
                    vext = (ABS(variation) % 2) ? ".V00" : ".V02";
                } else {
                    vext = (variation % 2) ? ".V01" : ".V03";
                }
                char td_name[16];
                snprintf(td_name, sizeof(td_name), "%s%s", td_base, vext);
                strncpy(new_event.SoundEffect.SoundEffectName, td_name, 16);
                new_event.SoundEffect.SoundEffectName[15] = '\0';
            }
        }
    } else {
        strncpy(new_event.SoundEffect.SoundEffectName, "BADINDEX", 16);
        new_event.SoundEffect.SoundEffectPriority = -1;
        new_event.SoundEffect.SoundEffectContext = -1;
    }

    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::On_Speech -- Called when C&C wants to play a speech line
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/20/2019 2:39PM - ST
 **************************************************************************************************/
void DLLExportClass::On_Speech(const HouseClass* player_ptr, int speech_index)
{
    // player_ptr could be NULL

    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_SPEECH;
    new_event.Speech.SpeechIndex = speech_index;

    new_event.GlyphXPlayerID = 0;
    if (player_ptr != NULL) {
        new_event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
    }

    if (speech_index >= VOX_FIRST && speech_index < VOX_COUNT) {
        // TF: TD and TS houses hear their own era's announcer (SpeechTD, SpeechTS, TS Nod SpeechCABAL), or nothing
        // for a line that era never recorded; RA houses hear Speech[], or SpeechRAO's name for a stub-silenced line.
        Init_SpeechTD();
        Init_SpeechTS();
        Init_SpeechCABAL();
        Init_SpeechRAO();
        char const* name = Speech[speech_index];
        bool ts_era = (player_ptr != NULL && Is_TS_Era(player_ptr->ActLike));
        bool td_era = (player_ptr != NULL
                       && (player_ptr->ActLike == HOUSE_GOOD || player_ptr->ActLike == HOUSE_BAD));
        if (ts_era) {
            char const* const* ts_speech = Is_TS_Nod(player_ptr->ActLike) ? SpeechCABAL : SpeechTS;
            if (ts_speech[speech_index] == NULL) {
                return;
            }
            name = ts_speech[speech_index];
        } else if (td_era && SpeechTD[speech_index] != NULL) {
            name = SpeechTD[speech_index];
        } else if (td_era && strncmp(name, "TD", 2) != 0) {
            return;
        } else if (SpeechRAO[speech_index] != NULL) {
            name = SpeechRAO[speech_index];
        }
        strncpy(new_event.Speech.SpeechName, name, 16);
#if TF_DEV_BUILD
        /*
        **  TF speech-routing diagnostic: every speech event handed to the
        **  launcher, with the routing inputs. If a line plays in the wrong
        **  faction voice while this log shows the TD name was sent, the
        **  launcher resolved by index, not name.
        */
        {
            const char* up = getenv("USERPROFILE");
            if (up != NULL) {
                char path[512];
                snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_speech.log", up);
                FILE* f = fopen(path, "a");
                if (f != NULL) {
                    fprintf(f, "[speech] idx=%d name=%s actlike=%d td_slot=%s\n",
                            speech_index, name,
                            (player_ptr != NULL) ? (int)player_ptr->ActLike : -1,
                            (SpeechTD[speech_index] != NULL) ? SpeechTD[speech_index] : "(null)");
                    fclose(f);
                }
            }
        }
#endif
    } else {
        strncpy(new_event.Speech.SpeechName, "BAD_SPEECH_INDEX", 16);
    }

    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::RA_Calculate_Leadership --
 *
 * History: 10.30.2019 MBL (Based on LLL's Calculate_Single_Player_Score())
 **************************************************************************************************/
int DLLExportClass::RA_Calculate_Leadership(HousesType player_house, int units_lost, int buildings_lost)
{
    int house = (player_house == HOUSE_USSR || player_house == HOUSE_UKRAINE); // 0 or 1

    int leadership = 0;
    for (int index = 0; index < Logic.Count(); index++) {
        ObjectClass* object = Logic[index];
        HousesType owner = object->Owner();
        if ((house) && (owner == HOUSE_USSR || owner == HOUSE_BAD || owner == HOUSE_UKRAINE)) {
            leadership++;
        } else {
            if ((!house) && (object->Owner() == HOUSE_GREECE)) {
                leadership++;
            }
        }
    }
    if (!leadership)
        leadership++;
    leadership = 100 * fixed(leadership, (units_lost + buildings_lost + leadership));
    leadership = min(150, leadership);

    return leadership;
}

/**************************************************************************************************
 * DLLExportClass::RA_Calculate_Economy --
 *
 * History: 10.30.2019 MBL (Based on LLL's Calculate_Single_Player_Score())
 **************************************************************************************************/
int DLLExportClass::RA_Calculate_Economy(long available_money,
                                         int stolen_buildings_credits,
                                         unsigned harvested_credits,
                                         long initial_credits)
{
    int economy = 100
                  * fixed((unsigned)available_money + 1 + stolen_buildings_credits,
                          harvested_credits + (unsigned)initial_credits + 1);
    economy = min(economy, 150);

    return economy;
}

/**************************************************************************************************
 * DLLExportClass::RA_Calculate_Score --
 *
 * History: 10.30.2019 MBL (Based on LLL's Calculate_Single_Player_Score())
 **************************************************************************************************/
int DLLExportClass::RA_Calculate_Score(int uspoints, int leadership, int economy)
{
    int score_total = ((uspoints * leadership) / 100) + ((uspoints * economy) / 100);
    if (score_total < -9999)
        score_total = -9999;
    score_total = min(score_total, 99999);

    return score_total;
}

/**************************************************************************************************
 * DLLExportClass::CalculateScore*
 *
 * History: 10/16/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::Calculate_Single_Player_Score(EventCallbackStruct& event)
{
    // Adapted from Red Alert SCORE.CPP Presentation() - LLL
    // TF: a Nod player is rated on its own side's losses.
    int house = (PlayerPtr->Class->House == HOUSE_USSR || PlayerPtr->Class->House == HOUSE_UKRAINE
                 || PlayerPtr->Class->House == HOUSE_BAD); // 0 or 1

    // TF: the losses start at 0, since the loop below counts GoodGuy and BadGuy too.
    int good_units_lost = 0;
    int bad_units_lost = 0;
    int neutral_units_lost = (HouseClass::As_Pointer(HOUSE_NEUTRAL))->UnitsLost;
    int good_buildings_lost = 0;
    int bad_buildings_lost = 0;
    int neutral_buildings_lost = (HouseClass::As_Pointer(HOUSE_NEUTRAL))->BuildingsLost;
    int good_credits_harvested = (HouseClass::As_Pointer(HOUSE_GOOD))->HarvestedCredits;
    int bad_credits_harvested = (HouseClass::As_Pointer(HOUSE_BAD))->HarvestedCredits;

    int uspoints = 0;

    for (HousesType hous = HOUSE_SPAIN; hous <= HOUSE_BAD; hous++) {
        HouseClass* hows = HouseClass::As_Pointer(hous);
        if (hous == HOUSE_USSR || hous == HOUSE_BAD || hous == HOUSE_UKRAINE) {
            bad_units_lost += hows->UnitsLost;
            bad_buildings_lost += hows->BuildingsLost;
        } else {
            good_units_lost += hows->UnitsLost;
            good_buildings_lost += hows->BuildingsLost;
        }
        if (PlayerPtr->Is_Ally(hous)) {
            uspoints += hows->PointTotal;
        }
    }
    //	if(uspoints < 0) uspoints = 0;
    //	uspoints += 1000; //BG 1000 bonus points for winning mission

    /*
    **	Bias the base score upward according to the difficulty level.
    */
    switch (PlayerPtr->Difficulty) {
    case DIFF_EASY:
        uspoints += 500;
        break;

    case DIFF_NORMAL:
        uspoints += 1500;
        break;

    case DIFF_HARD:
        uspoints += 3500;
        break;
    }

    /*
    **	Determine leadership rating.
    */
    int leadership = 0;
    for (int index = 0; index < Logic.Count(); index++) {
        ObjectClass* object = Logic[index];
        HousesType owner = object->Owner();
        if ((house) && (owner == HOUSE_USSR || owner == HOUSE_BAD || owner == HOUSE_UKRAINE)) {
            leadership++;
        } else {
            // TF: a GDI player's own side is GoodGuy, not Greece.
            if ((!house) && (owner == (PlayerPtr->Class->House == HOUSE_GOOD ? HOUSE_GOOD : HOUSE_GREECE))) {
                leadership++;
            }
        }
    }
    if (!leadership)
        leadership++;
    leadership = 100
                 * fixed(leadership,
                         (house ? bad_units_lost + bad_buildings_lost + leadership
                                : good_units_lost + good_buildings_lost + leadership));
    leadership = min(150, leadership);

    /*
    **	Determine economy rating.
    */
    // int init = PlayerPtr->Control.InitialCredits;
    // int cred = PlayerPtr->Available_Money();

    int economy = 100
                  * fixed((unsigned)PlayerPtr->Available_Money() + 1 + PlayerPtr->StolenBuildingsCredits,
                          PlayerPtr->HarvestedCredits + (unsigned)PlayerPtr->Control.InitialCredits + 1);
    economy = min(economy, 150);

    int score_total = ((uspoints * leadership) / 100) + ((uspoints * economy) / 100);
    if (score_total < -9999)
        score_total = -9999;
    score_total = min(score_total, 99999);

    // Score Stats
    event.GameOver.Leadership = leadership;
    event.GameOver.Efficiency = economy;
    event.GameOver.Score = score_total;
    event.GameOver.CategoryTotal = uspoints;
    event.GameOver.NODKilled = bad_units_lost;
    event.GameOver.GDIKilled = good_units_lost;
    event.GameOver.CiviliansKilled = neutral_units_lost;
    event.GameOver.NODBuildingsDestroyed = bad_buildings_lost;
    event.GameOver.GDIBuildingsDestroyed = good_buildings_lost;
    event.GameOver.CiviliansBuildingsDestroyed = neutral_buildings_lost;
    event.GameOver.RemainingCredits = PlayerPtr->Available_Money();

    if (Scen.IsSkipScore) {
        event.GameOver.Score = -1;
    }
}

/**************************************************************************************************
 * DLLExportClass::On_Message -- Called when the game wants to display a message (ex. tutorial text)
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 10/16/2019 - SKY
 **************************************************************************************************/
void DLLExportClass::On_Message(const HouseClass* player_ptr,
                                const char* message,
                                float timeout_seconds,
                                EventCallbackMessageEnum message_type,
                                int64 message_id)
{
    if (EventCallback == NULL) {
        return;
    }

    const char* p_msg = message;

    std::string localized_text_name;
    if (message_id != -1) {
        if (message_id == TXT_INSUFFICIENT_FUNDS) {
            localized_text_name = "TEXT_INSUFFICIENT_FUNDS_MESSAGE";
        } else if (message_id == TXT_LOW_POWER) {
            localized_text_name = "TEXT_LOW_POWER_MESSAGE_001";
        } else if (message_id == TXT_POWER_TESLA) {
            localized_text_name = "TEXT_LOW_POWER_MESSAGE_002";
        } else if (message_id == TXT_POWER_AAGUN) {
            localized_text_name = "TEXT_LOW_POWER_MESSAGE_003";
        } else {
            // TF: a co-op mission sends each message once to each player.
            int64 sent_key = TF_Coop_Message_Key(message_id, player_ptr);
            if (MessagesSent.find(sent_key) != MessagesSent.end()) {
                return;
            }

            MessagesSent.insert(sent_key);

            localized_text_name = "TEXT_RA_TUTORIAL_MESSAGE_";
            localized_text_name += std::to_string(message_id);
        }
        p_msg = localized_text_name.c_str();

        Sound_Effect(VOC_INCOMING_MESSAGE);
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_MESSAGE;
    new_event.Message.Message = p_msg;
    new_event.Message.TimeoutSeconds = timeout_seconds;
    new_event.Message.MessageType = message_type;
    new_event.Message.MessageParam1 = message_id;

    new_event.GlyphXPlayerID = 0;
    if (player_ptr != NULL) {
        new_event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
    }

    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::On_Update_Map_Cell -- Called when an individual map cell template is updated
 *
 *
 * History: 11/7/2019 - SKY
 **************************************************************************************************/
void DLLExportClass::On_Update_Map_Cell(int cell_x, int cell_y, const char* template_type_name)
{
    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_UPDATE_MAP_CELL;
    new_event.UpdateMapCell.CellX = cell_x;
    new_event.UpdateMapCell.CellY = cell_y;
    strncpy(new_event.UpdateMapCell.TemplateTypeName, template_type_name, 32);
    new_event.UpdateMapCell.TemplateTypeName[31] = '\0';

    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::On_Special_Weapon_Targetting -- Called when the server initiates targetting
 *
 *
 * History: 11/19/2019 - SKY
 **************************************************************************************************/
void DLLExportClass::On_Special_Weapon_Targetting(const HouseClass* player_ptr, SpecialWeaponType weapon_type)
{
    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_SPECIAL_WEAPON_TARGETTING;
    new_event.SpecialWeaponTargetting.Type = RTTI_SPECIAL;
    new_event.SpecialWeaponTargetting.ID = weapon_type;
    Convert_Special_Weapon_Type(
        weapon_type, new_event.SpecialWeaponTargetting.WeaponType, new_event.SpecialWeaponTargetting.Name);

    new_event.GlyphXPlayerID = 0;
    if (player_ptr != NULL) {
        new_event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
    }

    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::On_Ping -- Called when a radar ping is needed
 *
 *
 * History: 05/15/2019 - SKY
 **************************************************************************************************/
void DLLExportClass::On_Ping(const HouseClass* player_ptr, COORDINATE coord)
{
    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_PING;
    new_event.Ping.CoordX = Coord_X(coord);
    new_event.Ping.CoordY = Coord_Y(coord);

    new_event.GlyphXPlayerID = 0;
    if (player_ptr != NULL) {
        new_event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
    }

    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::On_Game_Over -- Called when the C&C campaign game finishes
 *
 *
 * History: 6/19/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::On_Game_Over(uint64 glyphx_Player_id, bool player_wins)
{
    if (EventCallback == NULL) {
        return;
    }

    GameOver = true;

    SaveTanya = IsTanyaDead;
    Scen.CarryOverTimer = Scen.MissionTimer;
    //	int timer = Scen.MissionTimer;

    Scen.CarryOverMoney = PlayerPtr->Credits;

    DLLExportClass::Store_Carryover_Objects();

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_GAME_OVER;
    new_event.GlyphXPlayerID = glyphx_Player_id;
    new_event.GameOver.PlayerWins = player_wins;
    new_event.GameOver.AfterScoreMovieName = "";
    new_event.GameOver.Multiplayer = false;
    new_event.GameOver.MultiPlayerTotalPlayers = 0;

    Calculate_Single_Player_Score(new_event);

    VQType movie = player_wins ? Scen.WinMovie : Scen.LoseMovie;
    if (movie > VQ_NONE && movie < VQ_COUNT) {
        new_event.GameOver.MovieName = VQName[movie];
    } else {
        new_event.GameOver.MovieName = "";
    }

    movie = player_wins ? Scen.WinMovie2 : VQ_NONE;
    if (movie > VQ_NONE && movie < VQ_COUNT) {
        new_event.GameOver.MovieName2 = VQName[movie];
    } else {
        new_event.GameOver.MovieName2 = "";
    }

    movie = player_wins ? Scen.WinMovie3 : VQ_NONE;
    if (movie > VQ_NONE && movie < VQ_COUNT) {
        new_event.GameOver.MovieName3 = VQName[movie];
    } else {
        new_event.GameOver.MovieName3 = "";
    }

    movie = player_wins ? Scen.WinMovie4 : VQ_NONE;
    if (movie > VQ_NONE && movie < VQ_COUNT) {
        new_event.GameOver.MovieName4 = VQName[movie];
    } else {
        new_event.GameOver.MovieName4 = "";
    }

    // Campaign win & credits
    if (Scen.IsEndOfGame) {
        // TF: a TD campaign ends as in TD, GDI's by whether the Ion Cannon took the Temple.
        if (PlayerPtr->ActLike == HOUSE_GOOD) {
            if (player_wins && Scen.IsTempleIoned) {
                new_event.GameOver.MovieName = "TD/GDIFINB";
            }
            new_event.GameOver.AfterScoreMovieName = Scen.IsTempleIoned ? "TD/GDIEND2" : "TD/GDIEND1";
        } else if (PlayerPtr->ActLike == HOUSE_BAD) {
            new_event.GameOver.AfterScoreMovieName = "TD/NODFINAL";
        } else if (PlayerPtr->ActLike == HOUSE_USSR) {
            new_event.GameOver.AfterScoreMovieName = VQName[VQ_SOVFINAL];
        } else {
            new_event.GameOver.AfterScoreMovieName = VQName[VQ_ALLYEND];
        }
    }

    new_event.GameOver.SabotagedStructureType = -1;
    new_event.GameOver.TimerRemaining = Scen.MissionTimer.Was_Started() ? Scen.MissionTimer.Value() : -1;

    EventCallback(new_event);
}

/*
**	Ends a co-op mission through the multiplayer game over, every human player winning or losing together, so each
**	gets Mission Accomplished or Mission Failed and the score screen.
*/
void DLLExportClass::On_Coop_Game_Over(bool humans_win)
{
    On_Multiplayer_Game_Over(humans_win ? 1 : 0);
}

/**************************************************************************************************
 * DLLExportClass::On_Multiplayer_Game_Over -- Called when the C&C multiplayer game finishes
 *
 *
 * History: 6/19/2019 - LLL
 * History: 10/31/2019 - MBL - Adding the multi-player score stats support for debrief
 **************************************************************************************************/
void DLLExportClass::On_Multiplayer_Game_Over(int coop_humans_win) // TF: co-op outcome
{
    if (EventCallback == NULL) {
        return;
    }

    GameOver = true;

    // TF: no endgame EVA is spoken from here: the launcher drops speech sent in the game-over window, so the
    // era mailbox (TF_Mailbox_Write_EVA_Voice) voices those lines (docs/known-issues.md).

    EventCallbackStruct event;

    event.EventType = CALLBACK_EVENT_GAME_OVER;

    // Includes AI's for skirmish
    int player_count = Session.Players.Count();

    // Multiplayer players data for debrief stats

    event.GameOver.Multiplayer = true;
    event.GameOver.MultiPlayerTotalPlayers = player_count;

    for (int player_index = 0; player_index < player_count; player_index++) {
        HouseClass* player_ptr = HouseClass::As_Pointer(Session.Players[player_index]->Player.ID);
        if (player_ptr != NULL) {
            HousesType player_house = PlayerPtr->Class->House;

            int uspoints = 0;
            for (HousesType hous = HOUSE_SPAIN; hous <= HOUSE_BAD; hous++) {
                HouseClass* hows = HouseClass::As_Pointer(hous);
                if (player_ptr->Is_Ally(hous)) {
                    uspoints += hows->PointTotal;
                }
            }
//	if(uspoints < 0) uspoints = 0;
//	uspoints += 1000; //BG 1000 bonus points for winning mission

// N/A for multi-player
#if 0
				// Bias the base score upward according to the difficulty level.
				switch (PlayerPtr->Difficulty) {
					case DIFF_EASY:
					uspoints += 500;
					break;
			
					case DIFF_NORMAL:
					uspoints += 1500;
					break;
			
					case DIFF_HARD:
					uspoints += 3500;
					break;
				}
#endif

            int leadership =
                RA_Calculate_Leadership(player_ptr->Class->House, player_ptr->UnitsLost, player_ptr->BuildingsLost);
            int economy = RA_Calculate_Economy(player_ptr->Available_Money(),
                                               player_ptr->StolenBuildingsCredits,
                                               player_ptr->HarvestedCredits,
                                               player_ptr->Control.InitialCredits);
            int total_score = RA_Calculate_Score(uspoints, leadership, economy);

            int units_killed = 0;
            int structures_killed = 0;
            for (unsigned int house_index = 0; house_index < HOUSE_COUNT; house_index++) {
                units_killed += player_ptr->UnitsKilled[house_index];
                structures_killed += player_ptr->BuildingsKilled[house_index];
            }

            // Populate and copy the multiplayer player data structure

            GameOverMultiPlayerStatsStruct multi_player_data;

            multi_player_data.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
            multi_player_data.IsHuman = (player_ptr->IsHuman || player_ptr->WasHuman);
            multi_player_data.WasHuman = player_ptr->WasHuman;
            multi_player_data.IsWinner = !player_ptr->IsDefeated;
            if (coop_humans_win >= 0) { // TF: a co-op mission's humans win or lose together, every other house losing
                multi_player_data.IsWinner = coop_humans_win == 1 && multi_player_data.IsHuman;
            }
            multi_player_data.Efficiency = economy;
            multi_player_data.Score = total_score;
            multi_player_data.ResourcesGathered = player_ptr->HarvestedCredits;
            multi_player_data.TotalUnitsKilled = units_killed;
            multi_player_data.TotalStructuresKilled = structures_killed;

            if (player_index < GAME_OVER_MULTIPLAYER_MAX_PLAYERS_TRACKED) {
                event.GameOver.MultiPlayerPlayersData[player_index] = multi_player_data;
            }
        }
    }
    for (int player_index = player_count; player_index < GAME_OVER_MULTIPLAYER_MAX_PLAYERS_TRACKED; player_index++) {
        memset(&event.GameOver.MultiPlayerPlayersData[player_index], 0, sizeof(GameOverMultiPlayerStatsStruct));
    }

    // Single-player N/A stuff

    event.GameOver.MovieName = "";
    event.GameOver.MovieName2 = "";
    event.GameOver.MovieName3 = "";
    event.GameOver.MovieName4 = "";
    event.GameOver.AfterScoreMovieName = "";
    event.GameOver.Leadership = 0;
    event.GameOver.Efficiency = 0;
    event.GameOver.Score = 0;
    event.GameOver.NODKilled = 0;
    event.GameOver.GDIKilled = 0;
    event.GameOver.CiviliansKilled = 0;
    event.GameOver.NODBuildingsDestroyed = 0;
    event.GameOver.GDIBuildingsDestroyed = 0;
    event.GameOver.CiviliansBuildingsDestroyed = 0;
    event.GameOver.RemainingCredits = 0;
    event.GameOver.SabotagedStructureType = 0;
    event.GameOver.TimerRemaining = -1;

    // Trigger an event for each human player, winner first (even if it's an AI)
    for (int i = 0; i < player_count; i++) {
        HouseClass* player_ptr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
        if (!player_ptr->IsDefeated) {
            event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
            event.GameOver.IsHuman = player_ptr->IsHuman;
            event.GameOver.PlayerWins = true;
            event.GameOver.RemainingCredits = player_ptr->Available_Money();
            EventCallback(event);
        }
    }

    for (int i = 0; i < player_count; i++) {
        HouseClass* player_ptr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
        if (player_ptr->IsHuman && player_ptr->IsDefeated) {
            event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
            event.GameOver.IsHuman = true;
            event.GameOver.PlayerWins = false;
            event.GameOver.RemainingCredits = player_ptr->Available_Money();
            EventCallback(event);
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::On_Achievement -- Called when something achievement-related happens
 *
 * In:   Type of achievement, reason this happened
 *
 * Out:
 *
 *
 *
 * History: 11/11/2019 11:37AM - ST
 **************************************************************************************************/
void DLLExportClass::On_Achievement(const HouseClass* player_ptr,
                                    const char* achievement_type,
                                    const char* achievement_reason)
{
    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_ACHIEVEMENT;
    new_event.Achievement.AchievementType = achievement_type;
    new_event.Achievement.AchievementReason = achievement_reason;

    new_event.GlyphXPlayerID = 0;
    if (player_ptr != NULL) {
        new_event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
    }

    EventCallback(new_event);
}

void DLLExportClass::On_Center_Camera(const HouseClass* player_ptr, int coord_x, int coord_y)
{
    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_CENTER_CAMERA;
    new_event.CenterCamera.CoordX = coord_x;
    new_event.CenterCamera.CoordY = coord_y;

    new_event.GlyphXPlayerID = 0;
    if (player_ptr != NULL) {
        new_event.GlyphXPlayerID = Get_GlyphX_Player_ID(player_ptr);
    }

    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::On_Debug_Output -- Called when C&C wants to print debug output
 *
 * In:   String to print to GlyphX log system
 *
 * Out:
 *
 *
 *
 * History: 2/20/2019 2:39PM - ST
 **************************************************************************************************/
void DLLExportClass::On_Debug_Output(const char* debug_text)
{
    if (EventCallback == NULL) {
        return;
    }

    EventCallbackStruct new_event;
    new_event.EventType = CALLBACK_EVENT_DEBUG_PRINT;
    new_event.DebugPrint.PrintString = debug_text;
    EventCallback(new_event);
}

/**************************************************************************************************
 * DLLExportClass::Force_Human_Team_Wins
 *
 * History: 3/10/2020 - LL
 **************************************************************************************************/
void DLLExportClass::Force_Human_Team_Wins(uint64 quitting_player_id)
{
    int winning_team = -1;

    // Find the first human's multiplayer team.
    for (int i = 0; i < Session.Players.Count(); i++) {
        if (GlyphxPlayerIDs[i] != quitting_player_id) {
            HousesType house_type = Session.Players[i]->Player.ID;
            HouseClass* house_class = HouseClass::As_Pointer(house_type);
            if (house_class && house_class->IsHuman && !house_class->IsDefeated) {
                winning_team = MPlayerTeamIDs[i];
                break;
            }
        }
    }

    // Mark all players not on that team as defeated.
    for (int i = 0; i < Session.Players.Count(); i++) {
        HousesType house_type = Session.Players[i]->Player.ID;
        HouseClass* house_class = HouseClass::As_Pointer(house_type);
        if (house_class) {
            house_class->IsDefeated = MPlayerTeamIDs[i] != winning_team;
        }
    }

    PlayerWins = true;
}

/**************************************************************************************************
 * CNC_Get_Game_State -- Get game state
 *
 * In:   Type of state requested
 *       Player perspective
 *       Buffer to contain game state
 *       Size of buffer
 *
 * Out:  Game state returned in buffer
 *
 *
 *
 * History: 1/7/2019 5:20PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) bool __cdecl CNC_Get_Game_State(GameStateRequestEnum state_type,
                                                                 uint64 player_id,
                                                                 unsigned char* buffer_in,
                                                                 unsigned int buffer_size)
{
    bool got_state = false;

    switch (state_type) {

    case GAME_STATE_LAYERS: {
        got_state = DLLExportClass::Get_Layer_State(player_id, buffer_in, buffer_size);
        break;
    }

    case GAME_STATE_SIDEBAR: {
        got_state = DLLExportClass::Get_Sidebar_State(player_id, buffer_in, buffer_size);
        break;
    }

    case GAME_STATE_PLACEMENT: {
        got_state = DLLExportClass::Get_Placement_State(player_id, buffer_in, buffer_size);
        break;
    }

    case GAME_STATE_DYNAMIC_MAP:
        got_state = DLLExportClass::Get_Dynamic_Map_State(player_id, buffer_in, buffer_size);
        break;

    case GAME_STATE_SHROUD:
        got_state = DLLExportClass::Get_Shroud_State(player_id, buffer_in, buffer_size);
        break;

    case GAME_STATE_OCCUPIER:
        got_state = DLLExportClass::Get_Occupier_State(player_id, buffer_in, buffer_size);
        break;

    case GAME_STATE_PLAYER_INFO:
        got_state = DLLExportClass::Get_Player_Info_State(player_id, buffer_in, buffer_size);
        break;

    case GAME_STATE_STATIC_MAP: {
        if (buffer_size < sizeof(CNCMapDataStruct)) {
            got_state = false;
            break;
        }

        int map_cell_x = Map.MapCellX;
        int map_cell_y = Map.MapCellY;
        int map_cell_width = Map.MapCellWidth;
        int map_cell_height = Map.MapCellHeight;

        CNCMapDataStruct* map_data = (CNCMapDataStruct*)buffer_in;

        map_data->OriginalMapCellX = map_cell_x;
        map_data->OriginalMapCellY = map_cell_y;
        map_data->OriginalMapCellWidth = map_cell_width;
        map_data->OriginalMapCellHeight = map_cell_height;

        if (map_cell_x > 0) {
            map_cell_x--;
            map_cell_width++;
        }

        if (map_cell_width < MAP_MAX_CELL_WIDTH) {
            map_cell_width++;
        }

        if (map_cell_y > 0) {
            map_cell_y--;
            map_cell_height++;
        }

        if (map_cell_height < MAP_MAX_CELL_HEIGHT) {
            map_cell_height++;
        }

        // TF: past 128x128 cells the struct's array is too small; the patched server reads ours.
        CNCStaticCellStruct* static_cells = TF_Megamap_Static_Cells(map_data, map_cell_width, map_cell_height);

        map_data->MapCellX = map_cell_x;
        map_data->MapCellY = map_cell_y;
        map_data->MapCellWidth = map_cell_width;
        map_data->MapCellHeight = map_cell_height;

        map_data->Theater = (CnCTheaterType)Scen.Theater;

        char* dot_ptr = strchr(Scen.ScenarioName, '.');
        const int count = (dot_ptr != nullptr) ? (dot_ptr - Scen.ScenarioName) : sizeof(Scen.ScenarioName);
        memset(map_data->ScenarioName, 0, sizeof(map_data->ScenarioName));
        strncpy(map_data->ScenarioName, Scen.ScenarioName, min(sizeof(map_data->ScenarioName) - 1, count));

        int cell_index = 0;
        char cell_name[_MAX_PATH];
        char icon_number[32];

        for (int y = 0; y < map_cell_height; y++) {
            for (int x = 0; x < map_cell_width; x++) {
                CELL cell = XY_Cell(map_cell_x + x, map_cell_y + y);
                CellClass* cellptr = &Map[cell];

                cell_name[0] = 0;
                int icon = 0;
                void* image_data = 0;
                if (cellptr->Get_Template_Info(cell_name, icon, image_data)) {
                    itoa(icon, icon_number, 10);
                    strncat(cell_name, "_i", 32);
                    strncat(cell_name, icon_number, 32);
                    strncat(cell_name, ".tga", 32);

                    CNCStaticCellStruct& cell_info = static_cells[cell_index++];
                    strncpy(cell_info.TemplateTypeName, cell_name, 32);
                    cell_info.IconNumber = icon;
                }
            }
        }

        got_state = true;
        break;
    }

    default: {
        got_state = false;
        break;
    }
    }

    return got_state;
}

/**************************************************************************************************
 * CNC_Handle_Game_Request
 *
 * Callback for when the requested movie is done playing.
 *
 * 7/23/2019 - LLL
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Game_Request(GameRequestEnum request_type)
{
    switch (request_type) {
    case INPUT_GAME_MOVIE_DONE:
        break;
    }
}

extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Game_Settings_Request(int health_bar_display_mode,
                                                                               int resource_bar_display_mode)
{
    if (!DLLExportClass::Legacy_Render_Enabled()) {
        return;
    }

    RulesClass::eHealthBarDisplayMode new_hb_mode = (RulesClass::eHealthBarDisplayMode)health_bar_display_mode;
    if (new_hb_mode != Rule.HealthBarDisplayMode) {
        Rule.HealthBarDisplayMode = new_hb_mode;
        Map.Flag_To_Redraw(true);
    }

    RulesClass::eResourceBarDisplayMode new_rb_mode = (RulesClass::eResourceBarDisplayMode)resource_bar_display_mode;
    if (new_rb_mode != Rule.ResourceBarDisplayMode) {
        Rule.ResourceBarDisplayMode = new_rb_mode;
        Map.Flag_To_Redraw(true);
    }
}

void DLL_Draw_Intercept(int shape_number,
                        int x,
                        int y,
                        int width,
                        int height,
                        int flags,
                        const ObjectClass* object,
                        DirType rotation,
                        long scale,
                        const char* shape_file_name,
                        char override_owner)
{
    DLLExportClass::DLL_Draw_Intercept(
        shape_number, x, y, width, height, flags, object, rotation, scale, shape_file_name, override_owner);
}

void DLL_Draw_Pip_Intercept(const ObjectClass* object, int pip)
{
    DLLExportClass::DLL_Draw_Pip_Intercept(object, pip);
}

// TD's line-draw hook, ported: CC_Draw_Line hands each line here for the launcher to draw with the current
// object (beams such as the Obelisk's laser).
void DLL_Draw_Line_Intercept(int x, int y, int x1, int y1, unsigned char color, int frame)
{
    DLLExportClass::DLL_Draw_Line_Intercept(x, y, x1, y1, color, frame);
}

// True when the house sees the owner's cloaked art: it is in play and allied both ways with the owner.
static bool TF_Sees_Cloaked_Art(HouseClass const* owner, HouseClass const* house)
{
    return house != NULL && house->IsActive && owner->Is_Ally(house) && house->Is_Ally(owner);
}

// One draw entry of a cloaked object: see-through for its owner and allies, hidden from every other house, as in
// TS. RA's second cloak draw (PREDATOR without FADING) is dropped (docs/stealth-see-through.md).
static void TF_See_Through_Entry(CNCObjectStruct& entry, HouseClass const* owner)
{
    for (int i = 0; i < Houses.Count(); ++i) {
        HouseClass const* house = Houses.Ptr(i);
        if (house != NULL && house->IsActive && !TF_Sees_Cloaked_Art(owner, house)) {
            entry.VisibleFlags &= ~(1 << house->Class->House);
        }
    }
    entry.Cloak = UNCLOAKED;
    if ((entry.DrawFlags & SHAPE_PREDATOR) && !(entry.DrawFlags & SHAPE_FADING)) {
        entry.VisibleFlags = 0;
        return;
    }
    entry.DrawFlags = (entry.DrawFlags & ~SHAPE_PREDATOR) | SHAPE_FADING | SHAPE_GHOST;
    size_t length = strnlen(entry.AssetName, CNC_OBJECT_ASSET_NAME_LENGTH);
    if (length > 0 && length + 1 < CNC_OBJECT_ASSET_NAME_LENGTH && entry.AssetName[0] != TF_SEE_THROUGH_MARK) {
        memmove(entry.AssetName + 1, entry.AssetName, length + 1);
        entry.AssetName[0] = TF_SEE_THROUGH_MARK;
    }
}

void DLLExportClass::DLL_Draw_Intercept(int shape_number,
                                        int x,
                                        int y,
                                        int width,
                                        int height,
                                        int flags,
                                        const ObjectClass* object,
                                        DirType rotation,
                                        long scale,
                                        const char* shape_file_name,
                                        char override_owner)
{
    // TF: a building with ShapeSize= draws at that size, since without a classic SHP the launcher sizes it by
    // its TGA. Rally-point dots (DOT*), the power-off sign and range ring pieces it carries keep their own size.
    if (object != NULL && object->What_Am_I() == RTTI_BUILDING) {
        bool keeps_own_size = (shape_file_name != NULL
                               && (strncmp(shape_file_name, "DOT", 3) == 0 || strcmp(shape_file_name, "TFPWROFF") == 0
                                   || strcmp(shape_file_name, "TFRLINE") == 0));
        BuildingTypeClass const* btc_for_size = (BuildingTypeClass const*)&object->Class_Of();
        if (!keeps_own_size && btc_for_size->ShapeWidth > 0 && btc_for_size->ShapeHeight > 0) {
            width  = btc_for_size->ShapeWidth;
            height = btc_for_size->ShapeHeight;
        }
    }

    // TF: a converted RA2 map's civilian building draws its map's art over the rectangle the map gives, a tech
    // building its object art.
    bool ra2_object_art = false;
    if (TF_Is_Ra2_Building(object)) {
        BuildingClass const* building = (BuildingClass const*)object;
        int held = TF_Garrison_Held(building) ? std::max(0, (int)building->House->RemapColor) : -1;
        TF_Ra2_Civilian_Draw(Coord_Cell(object->Coord),
                             shape_number > 0,
                             held,
                             x,
                             y,
                             width,
                             height,
                             shape_number,
                             shape_file_name,
                             ra2_object_art);
    }

    CNCObjectStruct& new_object = ObjectList->Objects[TotalObjectCount + CurrentDrawCount];
    memset(&new_object, 0, sizeof(new_object));
    Convert_Type(object, new_object);

    if (new_object.Type == UNKNOWN) {
        return;
    }

    CNCObjectStruct* base_object = NULL;
    char sub_object = 0;
    for (int i = 0; i < CurrentDrawCount; ++i) {
        CNCObjectStruct& draw_object = ObjectList->Objects[TotalObjectCount + i];
        if (draw_object.CNCInternalObjectPointer == object) {
            if (base_object == NULL) {
                base_object = &draw_object;
            }
            sub_object++;
        }
    }

    new_object.CNCInternalObjectPointer = (void*)object;
    new_object.OccupyListLength = 0;
    if (CurrentDrawCount == 0) {
        new_object.SortOrder = (ExportLayer << 29) + (object->Sort_Y() >> 3);
    } else {
        new_object.SortOrder = ObjectList->Objects[TotalObjectCount].SortOrder + CurrentDrawCount;
    }

    strncpy(new_object.TypeName, object->Class_Of().IniName, CNC_OBJECT_ASSET_NAME_LENGTH);
    // TF: a converted RA2 map's building goes out under its RA2 type's name, so its tooltip names it.
    if (TF_Is_Ra2_Building(object)) {
        char const* civilian_name = TF_Ra2_Civilian_Name(Coord_Cell(object->Coord));
        if (civilian_name != NULL) {
            strncpy(new_object.TypeName, civilian_name, CNC_OBJECT_ASSET_NAME_LENGTH);
        }
    }
    // TF: a TD mission's characters and buildings keep TD's names on their tooltips.
    char const* mission_name = TF_Campaign_Type_Name(object->Class_Of().IniName);
    if (mission_name != NULL) {
        strncpy(new_object.TypeName, mission_name, CNC_OBJECT_ASSET_NAME_LENGTH);
    }

    if (shape_file_name != NULL) {
        strncpy(new_object.AssetName, shape_file_name, CNC_OBJECT_ASSET_NAME_LENGTH);
    } else {
        strncpy(new_object.AssetName, object->Class_Of().Graphic_Name(), CNC_OBJECT_ASSET_NAME_LENGTH);
    }

    // TF: the Titan's frames register half a cell south of its coord, so its draw rect moves 12 px north.
    // Keyed on the final AssetName: a unit's hull reaches here with no shape_file_name.
    if (strncmp(new_object.AssetName, "TSTITN", 6) == 0) {
        new_object.PositionY -= 12;
    }

    /*
    **  TS war factories: the door frame and the roll-up door sort south of a
    **  vehicle seated in the bay, so they draw over it while it waits, and north
    **  of anything standing on the concrete in front. The War Factory's sort
    **  point is its 3x3 plot's centre (row 1.5), the frame +192 (row 2.25):
    **  0.34 rows past its door's threshold (row 1.91), the vehicle seat sorting at
    **  the threshold. The deployed Mobile War Factory's door is 20 leptons deeper.
    */
    if (shape_file_name != NULL && strcmp(shape_file_name, "TSDWEAPNP") == 0) {
        new_object.SortOrder =
            (ExportLayer << 29) + (Coord_Add(object->Sort_Y(), XY_Coord(0, 212)) >> 3);
    }
    if (shape_file_name != NULL
        && (strcmp(shape_file_name, "TSWEAPNP") == 0 || strcmp(shape_file_name, "TSNWEAPNP") == 0)) {
        new_object.SortOrder =
            (ExportLayer << 29) + (Coord_Add(object->Sort_Y(), XY_Coord(0, 192)) >> 3);
    }
    /*
    **  The TS refinery's front: a docked truck sits up to 127 leptons south of the building's
    **  centre and sorts 128 further (UnitClass::Sort_Y), so the front sorts at +288 to draw over
    **  it; anything on the lane's mouth or the plate (+384) still draws over the front.
    */
    if (shape_file_name != NULL && strcmp(shape_file_name, "TSPROCNF") == 0) {
        new_object.SortOrder =
            (ExportLayer << 29) + (Coord_Add(object->Sort_Y(), XY_Coord(0, 288)) >> 3);
    }
    if (shape_file_name != NULL && strcmp(shape_file_name, "TSDWEAPDR") == 0) {
        new_object.SortOrder =
            (ExportLayer << 29) + (Coord_Add(object->Sort_Y(), XY_Coord(0, 220)) >> 3);
    }
    if (shape_file_name != NULL
        && (strcmp(shape_file_name, "TSWEAPDR") == 0 || strcmp(shape_file_name, "TSNWEAPDR") == 0)) {
        new_object.SortOrder =
            (ExportLayer << 29) + (Coord_Add(object->Sort_Y(), XY_Coord(0, 200)) >> 3);
    }
    /*
    **  The base (the opening's interior) is the back wall: it sorts 2 rows
    **  north of the building's centre, so a vehicle seated anywhere in the bay
    **  draws over it.
    */
    if (object->What_Am_I() == RTTI_BUILDING
        && (strcmp(new_object.AssetName, "TSWEAP") == 0 || strcmp(new_object.AssetName, "TSDWEAP") == 0
            || strcmp(new_object.AssetName, "TSNWEAP") == 0)) {
        new_object.SortOrder =
            (ExportLayer << 29) + (Coord_Add(object->Sort_Y(), XY_Coord(0, (LEPTON)(short)-512)) >> 3);
    }

    if (object->What_Am_I() == RTTI_UNIT && CurrentDrawCount == 0) {
        DriveClass const* drive = (DriveClass const*)object;

        /*
        **  A unit riding out of a TS war factory's door on its rail sorts just under the door frame
        **  and the door (Sort_Y +192 / +200, 20 deeper for the Mobile War Factory) until its body has
        **  cleared the threshold, so the doorway's frame keeps drawing over the part of it still
        **  inside. Its upper body and turret take their keys from this one.
        */
        TechnoClass const* host = drive->In_Radio_Contact() ? drive->Contact_With_Whom() : NULL;
        if (host != NULL && host->What_Am_I() == RTTI_BUILDING && ((BuildingClass const*)host)->Is_TS_War_Factory()
            && drive->On_Rail()) {
            bool mobile = (*(BuildingClass const*)host == STRUCT_TSDWEAP);
            UnitType ut = *(UnitClass const*)object;
            bool walker = (ut == UNIT_TSTITN || ut == UNIT_TSSMEC || ut == UNIT_TSHMEC || ut == UNIT_TSREAPER);
            int below = (int)Coord_Y(object->Coord) - (int)Coord_Y(host->Coord);
            int clear = mobile ? TSDWEAP_WALKER_CLEAR : TSWEAP3_WALKER_CLEAR;
            // TF: the Reaper's head and pod stand tall, so it stays under the near face until they clear its roof.
            if (ut == UNIT_TSREAPER) {
                clear = mobile ? TSDWEAP_REAPER_CLEAR
                               : ((*(BuildingClass const*)host == STRUCT_TSNWEAP) ? TSNWEAP_REAPER_CLEAR
                                                                                  : TSWEAP3_REAPER_CLEAR);
            }
            if (!walker || below < clear) {
                int clamp =
                    (ExportLayer << 29) + (Coord_Add(host->Sort_Y(), XY_Coord(0, mobile ? 196 : 176)) >> 3);
                if (new_object.SortOrder > clamp) {
                    new_object.SortOrder = clamp;
                }
            }
        }
    }

    /*
    **  Tiberian Factions diag 2026-08-07: the war factory sandwich.
    **
    **  TDWEAP's door overlay draws OVER a vehicle in its bay; TSWEAP's does
    **  not, and neither Sort_Y, the exit coordinate, nor the unload sequence
    **  accounts for the difference. This logs what the launcher is actually
    **  handed -- the sort key of each war factory, of every layer it draws,
    **  and of every vehicle -- so the ordering can be read off rather than
    **  reasoned about. Build a vehicle at each factory and diff the two.
    **
    **  Per [[feedback-keep-diagnostics-until-v1]] this stays in source, off;
    **  flip to #if 1 to trace. It writes a line per draw, every frame.
    */
#if 0 // TF DIAG — war factory sort order.
    {
        bool interesting = false;
        if (object != NULL) {
            if (object->What_Am_I() == RTTI_BUILDING) {
                char const* n = object->Class_Of().IniName;
                interesting = (n != NULL
                               && (strcmp(n, "TSWEAP") == 0 || strcmp(n, "TSDWEAP") == 0 || strcmp(n, "TDWEAP") == 0
                                   || strcmp(n, "TSPROC") == 0));
            } else if (object->What_Am_I() == RTTI_UNIT) {
                interesting = true;
            }
        }
        if (interesting) {
            static FILE* s_sort_log = NULL;
            if (s_sort_log == NULL) {
                char spath[512];
                const char* sprof = getenv("USERPROFILE");
                if (sprof != NULL && sprof[0] != '\0') {
                    snprintf(spath, sizeof(spath), "%s/Documents/CnCRemastered/tf_sort.log", sprof);
                } else {
                    snprintf(spath, sizeof(spath), "tf_sort.log");
                }
                s_sort_log = fopen(spath, "w");
            }
            if (s_sort_log != NULL) {
                COORDINATE sy = object->Sort_Y();
                fprintf(s_sort_log,
                        "%-8s asset=%-10s sub=%d drawcount=%d SortY=%08lX (cellY=%d lepY=%d) Sort=%d\n",
                        object->Class_Of().IniName, new_object.AssetName, (int)sub_object,
                        CurrentDrawCount, (unsigned long)sy, (int)Coord_YCell(sy), (int)Coord_Y(sy),
                        new_object.SortOrder);
                fflush(s_sort_log);
            }
        }
    }
#endif

    new_object.Owner = (base_object != NULL) ? ((override_owner != HOUSE_NONE) ? override_owner : base_object->Owner)
                                             : (char)object->Owner();
    // TF: the launcher leaves a neutral object's house green unpainted; an RA2 tech building goes out as the Special
    // house, which the mod's CNCRATEAMCOLORS.XML paints grey.
    if (ra2_object_art && new_object.Owner == HOUSE_NEUTRAL) {
        new_object.Owner = HOUSE_JP;
    }
    // TF: the dropship is a bullet, which has no house; it takes the bay's, so its trim takes the house colour.
    if (base_object == NULL && object->What_Am_I() == RTTI_BULLET && *(BulletClass const*)object == BULLET_TSDROPPOD
        && ((BulletClass const*)object)->TFPodHouse != HOUSE_NONE) {
        new_object.Owner = (char)((BulletClass const*)object)->TFPodHouse;
    }

    HouseClass* owner_house = nullptr;
    for (int i = 0; i < Houses.Count(); ++i) {
        HouseClass* hptr = Houses.Ptr(i);
        if ((hptr != nullptr) && (hptr->Class->House == new_object.Owner)) {
            owner_house = hptr;
            break;
        }
    }

    new_object.RemapColor = (owner_house != nullptr) ? owner_house->RemapColor : -1;
    // TF: in the mod's missions Nod's MCV and harvester take its buildings' red, as in TD.
    if (owner_house != nullptr && new_object.Type == UNIT) {
        UnitTypeClass const* type = ((UnitClass const*)object)->Class;
        new_object.RemapColor = TF_Campaign_Unit_Remap(owner_house, type->Is_MCV() || type->IsToHarvest);
    }

    if (base_object == NULL) {
        CNCObjectStruct& root_object = ObjectList->Objects[TotalObjectCount];

        if (new_object.Type == BUILDING) {
            BuildingClass* building = (BuildingClass*)object;

            // TF: walls never take the MAKE suffix. No wall has a <name>MAKE asset, and the launcher crashes looking
            // one up for a wall in BSTATE_CONSTRUCTION, such as the placement preview.
            if (building->BState == BSTATE_CONSTRUCTION && !building->Class->IsWall) {
                strncat(new_object.AssetName, "MAKE", CNC_OBJECT_ASSET_NAME_LENGTH);
            }
            const BuildingTypeClass* building_type = building->Class;
            /*
            **	The launcher draws a unit behind a building by the cells it is handed here. The TS
            **	refinery's north row is open ground under its stacks, so it is handed with the
            **	blocking cells: units walking there pass behind the art. The dock pad, the east
            **	column and the lane stay out, so a truck in them draws in front.
            */
            static short const _ts_proc_render[] = {
                0, 1, 2, 3, MAP_CELL_W, MAP_CELL_W + 1, MAP_CELL_W * 2, MAP_CELL_W * 2 + 1, REFRESH_EOL};
            // TF: a converted RA2 map's building hands the cells under its RA2 foundation and its art.
            short const* occupy_list = (building_type->Type == STRUCT_TSPROC) ? _ts_proc_render
                                       : TF_Is_Ra2_Building(building)        ? building->Occupy_List()
                                                                             : building_type->Occupy_List();
            if (occupy_list) {
                while (*occupy_list != REFRESH_EOL && new_object.OccupyListLength < MAX_OCCUPY_CELLS) {
                    // TF: the launcher decodes offsets on a 128-wide grid.
                    new_object.OccupyList[new_object.OccupyListLength] = TF_Megamap_Launcher_Offset(*occupy_list);
                    new_object.OccupyListLength++;
                    occupy_list++;
                }
            }
        }

        COORDINATE coord = object->Render_Coord();
        CELL cell = Coord_Cell(coord);
        int dimx, dimy;
        object->Class_Of().Dimensions(dimx, dimy);

        new_object.PositionX = x;
        new_object.PositionY = y;
        new_object.Width = width;
        new_object.Height = height;
        new_object.Altitude = object->Height;
        new_object.DrawFlags = flags;
        new_object.SubObject = 0;
        new_object.ShapeIndex = (unsigned short)shape_number;
        new_object.IsTheaterSpecific = IsTheaterShape && !ra2_object_art; // TF: a tech building's art is an object's.
        new_object.Rotation = (unsigned char)rotation;
        new_object.Scale = scale;
        new_object.FlashingFlags = 0;
        new_object.Cloak = (CurrentDrawCount > 0) ? root_object.Cloak : UNCLOAKED;

        // TF: the Disruptor's sonic band fades and throbs 12% over a 6-stage cosine, so discs nearer the target
        // pulse in step.
        if (object != NULL && object->What_Am_I() == RTTI_ANIM
            && ((AnimTypeClass const&)object->Class_Of()).Type == ANIM_TS_SONICWAVE) {
            int stage = ((AnimClass const*)object)->Fetch_Stage();
            new_object.DrawFlags |= SHAPE_FADING;
            double phase = (2.0 * 3.14159265) * (double)stage / 6.0;
            int amp = (0x0100 * 12) / 100;
            new_object.Scale = 0x0100 + (int)((double)amp * cos(phase));
        }

        new_object.VisibleFlags = CNCObjectStruct::VISIBLE_FLAGS_ALL;
        new_object.SpiedByFlags = 0U;

        new_object.IsSelectable = object->Class_Of().IsSelectable;
        new_object.IsSelectedMask = object->IsSelectedMask;
        new_object.MaxStrength = object->Class_Of().MaxStrength;
        new_object.Strength = object->Strength;
        new_object.CellX = (CurrentDrawCount > 0) ? root_object.CellX : Cell_X(cell);
        new_object.CellY = (CurrentDrawCount > 0) ? root_object.CellY : Cell_Y(cell);
        new_object.CenterCoordX = Coord_X(object->Center_Coord());
        new_object.CenterCoordY = Coord_Y(object->Center_Coord());
        // TF: an airborne jumpjet is drawn lifted by its height, and its exported centre rises with it so the
        // health bar sits over the body rather than over the shadow.
        if (object->What_Am_I() == RTTI_INFANTRY && ((InfantryClass const*)object)->Is_Airborne_Jumpjet()) {
            new_object.CenterCoordY -= object->Height;
        }

        if (object->What_Am_I() == RTTI_BUILDING) {
            switch (((BuildingTypeClass const&)object->Class_Of()).Type) {
            // SELECTION-BOX CONTRACT (proven over four probe rounds,
            // 2026-08-13, docs/launcher-render-contracts.md): the launcher
            // centres a building's selection box on its plot by its own
            // reckoning and takes ONLY DimensionX/Y from these exports.
            // CenterCoordX/Y, CellX/Y and the OccupyList are all ignored
            // for box position. Do not add position biases here; size is
            // the only dial. A box that must sit off plot-centre is an
            // art-geometry/design problem, not an export problem.
            // TSFACT needs no case since the 3x2 plot (2026-08-13): the
            // default foundation-derived box IS the approved 57x38 on the
            // art rows. TSTECH
            // (3 across the building's row and the dome's row) and TSPROC
            // (4 across and 3 high over the whole plot).
            case STRUCT_TSWEAP:
            case STRUCT_TSDWEAP:
            case STRUCT_TSNWEAP:
                // 3 cells across; from the roof's top down to the concrete in front of the door.
                dimx = 70;
                dimy = 68;
                break;
            case STRUCT_TSDROP:
                // The deck's 3x2 box, 4 classic px further out on every side to take in the hangar.
                dimx = 80;
                dimy = 56;
                break;
            case STRUCT_TSCTWR:
            case STRUCT_TSVULC:
            case STRUCT_TSROCK:
            case STRUCT_TSCSAM:
                // The component tower, from just above a fitted head to the base, with or without one.
                dimx = 26;
                dimy = 34;
                break;
            case STRUCT_TSRADR:
                // Centred on the 2x4 box, tall enough to reach the base's front edge.
                dimy = 88;
                break;
            case STRUCT_TSSILO:
                // From the dome's top to the silo's base: 30 classic px, centred on its plot row.
                dimy = 30;
                break;
            case STRUCT_TSPILE:
                dimy = 38; // 2x2 box, approved 2026-08-13
                break;
            case STRUCT_TSNTECH:
                // Two cells across, from just above the roof to just short of the front lip.
                dimx = 48;
                dimy = 34;
                break;
            case STRUCT_TSNMISL:
                // The silo's sides, from its roof to its front edge on the bib.
                dimx = 42;
                dimy = 34;
                break;
            case STRUCT_TSNOBELE:
            case STRUCT_TSNOBELW:
                // The default box, reaching down to the base's front edge.
                dimy = 43;
                break;
            case STRUCT_TSDPSA:
                // The box hugs the vehicle's sides (14 classic px west of the cell centre to 13
                // east) and its body; the thin mast rises out of its top.
                dimx = 28;
                dimy = 24;
                break;
            case STRUCT_TSTICK:
                // The dug-in tank: as wide as its mound, and tall enough that the bar clears the turret.
                dimx = 24;
                dimy = 23;
                break;
            case STRUCT_TSART2D:
                // The vehicle's own box, broadside, as the deploy sets it down.
                dimx = 32;
                dimy = 27;
                break;
            case STRUCT_TSSGEND:
                // The vehicle's own box, broadside, as the deploy sets it down.
                dimx = 34;
                dimy = 20;
                break;
            default:
                break;
            }
            // TF: a converted RA2 map's building boxes its art.
            if (TF_Is_Ra2_Building(object)) {
                TF_Ra2_Dimensions(Coord_Cell(object->Coord), dimx, dimy);
            }
        }
        new_object.DimensionX = dimx;
        new_object.DimensionY = dimy;
        new_object.SimLeptonX = (CurrentDrawCount > 0) ? root_object.SimLeptonX : 0;
        new_object.SimLeptonY = (CurrentDrawCount > 0) ? root_object.SimLeptonY : 0;
        // TF: the load of TD's hovercraft is tied to it, as in TD, so the launcher moves the two as one.
        bool tied = CurrentDrawCount > 0 && root_object.Type != BUILDING
                    && (root_object.Type != VESSEL || strcmp(root_object.TypeName, "TDLST") == 0);
        new_object.BaseObjectID = tied ? root_object.ID : 0;
        new_object.BaseObjectType = tied ? root_object.Type : UNKNOWN;
        new_object.NumLines = 0;
        new_object.RecentlyCreated = object->IsRecentlyCreated;
        new_object.NumPips = 0;
        new_object.MaxPips = 0;
        new_object.CanDemolish = object->Can_Demolish();
        new_object.CanDemolishUnit = object->Can_Demolish_Unit();
        new_object.CanRepair = object->Can_Repair();
        memset(new_object.CanMove, false, sizeof(new_object.CanMove));
        memset(new_object.CanFire, false, sizeof(new_object.CanFire));
        memset(new_object.ActionWithSelected, DAT_NONE, sizeof(new_object.ActionWithSelected));

        HouseClass* old_player_ptr = PlayerPtr;
        for (int i = 0; i < Houses.Count(); ++i) {
            HouseClass* hptr = Houses.Ptr(i);
            if ((hptr != nullptr) && hptr->IsActive && hptr->IsHuman) {
                HousesType house = hptr->Class->House;
                DynamicVectorClass<ObjectClass*>& selected_objects = CurrentObject.Raw(house);
                if (selected_objects.Count() > 0) {
                    Logic_Switch_Player_Context(hptr);
                    Convert_Action_Type(Best_Object_Action(selected_objects, object),
                                        (selected_objects.Count() == 1) ? selected_objects[0] : NULL,
                                        object->As_Target(),
                                        new_object.ActionWithSelected[house]);
                }
            }
        }
        Logic_Switch_Player_Context(old_player_ptr);

        RTTIType what_is_object = object->What_Am_I();

        new_object.IsRepairing = false;
        new_object.IsDumping = false;
        new_object.IsALoaner = false;
        new_object.IsFactory = false;
        new_object.IsPrimaryFactory = false;
        new_object.IsNominal = false;
        new_object.IsDog = false;
        new_object.IsIronCurtain = false;
        new_object.IsAntiGround = false;
        new_object.IsAntiAircraft = false;
        new_object.IsSubSurface = false;
        new_object.IsFake = false;
        new_object.ProductionAssetName[0] = '\0';
        new_object.OverrideDisplayName = "\0";

        bool is_building = what_is_object == RTTI_BUILDING;
        if (is_building) {
            const BuildingClass* building = static_cast<const BuildingClass*>(object);
            new_object.IsRepairing = building->IsRepairing;
            new_object.IsFactory = building->Class->Is_Factory();
            new_object.IsPrimaryFactory = building->IsLeader;
            new_object.IsFake = building->Class->IsFake;
        }

        if (object->Is_Techno()) {
            const TechnoClass* techno_object = static_cast<const TechnoClass*>(object);
            const TechnoTypeClass* ttype = techno_object->Techno_Type_Class();

            new_object.MaxSpeed = (unsigned char)ttype->MaxSpeed;
            new_object.IsALoaner = techno_object->IsALoaner;
            new_object.IsNominal = ttype->IsNominal;
            new_object.MaxPips = ttype->Max_Pips();
            new_object.IsAntiGround = (ttype->PrimaryWeapon != NULL) && (ttype->PrimaryWeapon->Bullet != NULL)
                                      && ttype->PrimaryWeapon->Bullet->IsAntiGround;
            new_object.IsAntiAircraft = (ttype->PrimaryWeapon != NULL) && (ttype->PrimaryWeapon->Bullet != NULL)
                                        && ttype->PrimaryWeapon->Bullet->IsAntiAircraft;
            new_object.IsSubSurface = (ttype->PrimaryWeapon != NULL) && (ttype->PrimaryWeapon->Bullet != NULL)
                                      && ttype->PrimaryWeapon->Bullet->IsSubSurface;
            new_object.IsIronCurtain = techno_object->IronCurtainCountDown > 0;

            int full_name = techno_object->Full_Name();
            if (full_name < 0) {
                // TF: InstanceServerG copies OverrideDisplayName straight into a std::string, so a NULL crashes it:
                // override only when Text_String resolved.
                const char* override_name = Text_String(full_name);
                if (override_name != NULL) {
                    new_object.OverrideDisplayName = override_name;
                }
            }

            HouseClass* old_player_ptr = PlayerPtr;
            for (int i = 0; i < Houses.Count(); ++i) {
                HouseClass* hptr = Houses.Ptr(i);
                if ((hptr != nullptr) && hptr->IsActive && hptr->IsHuman) {
                    Logic_Switch_Player_Context(hptr);
                    HousesType house = hptr->Class->House;
                    new_object.CanMove[house] = techno_object->Can_Player_Move();
                    new_object.CanFire[house] = techno_object->Can_Player_Fire();
                }
            }
            Logic_Switch_Player_Context(old_player_ptr);
        }

        new_object.ControlGroup = (unsigned char)(-1);
        new_object.IsInFormation = false;
        new_object.CanPlaceBombs = false;

        if (object->Is_Foot()) {
            const FootClass* foot = static_cast<const FootClass*>(object);
            new_object.ControlGroup = foot->Group;
            new_object.IsInFormation = foot->XFormOffset != INVALID_FORMATION;
        }

        bool is_infantry = what_is_object == RTTI_INFANTRY;
        if (is_infantry) {
            const InfantryClass* infantry = static_cast<const InfantryClass*>(object);
            new_object.IsDog = infantry->Class->IsDog;
            new_object.CanPlaceBombs = infantry->Class->IsBomber;
        }

        new_object.CanHarvest = false;
        bool is_unit = what_is_object == RTTI_UNIT;
        if (is_unit) {
            const UnitClass* unit = static_cast<const UnitClass*>(object);
            if (unit->Class->Type == UNIT_HARVESTER || unit->Class->Type == UNIT_TDHARV
                || unit->Class->Type == UNIT_TSHARV) {
                new_object.CanHarvest = true;
            }

            new_object.IsDumping = unit->IsDumping;
        }

        new_object.IsFixedWingedAircraft = false;
        bool is_aircraft = what_is_object == RTTI_AIRCRAFT;
        if (is_aircraft) {
            const AircraftClass* aircraft = static_cast<const AircraftClass*>(object);
            ;
            new_object.IsFixedWingedAircraft = aircraft->Class->IsFixedWing;
        }

        switch (what_is_object) {
        case RTTI_INFANTRY:
        case RTTI_INFANTRYTYPE:
        case RTTI_UNIT:
        case RTTI_UNITTYPE:
        case RTTI_AIRCRAFT:
        case RTTI_AIRCRAFTTYPE:
        case RTTI_BUILDING:
        case RTTI_BUILDINGTYPE:
        case RTTI_VESSEL:
        case RTTI_VESSELTYPE: {
            const TechnoClass* techno_object = static_cast<const TechnoClass*>(object);
            new_object.FlashingFlags = techno_object->Get_Flashing_Flags();
            new_object.Cloak = techno_object->Cloak;
            new_object.SpiedByFlags = techno_object->Spied_By();

            // TF: a tunnelling unit exports CLOAKED, the shimmer its owner and allies see, and is hidden from every
            // other house; a Sensor Array shows it to its own owner as a ghost (docs/subterranean-design.md).
            const bool tf_tunneling = techno_object->Is_Tunneling();
            if (tf_tunneling) {
                new_object.Cloak = CLOAKED;
            }

            // TF: a cloaked object draws see-through for its own side and is hidden from the rest, as in TS.
            if (techno_object->Cloak == CLOAKED && !tf_tunneling && TF_Units_See_Through()) {
                TF_See_Through_Entry(new_object, techno_object->House);
            }

            if (techno_object->Techno_Type_Class()->IsInvisible || tf_tunneling) {
                // Hide for enemy players
                HouseClass* owner = HouseClass::As_Pointer(object->Owner());
                if (owner != nullptr) {
                    for (int i = 0; i < Houses.Count(); ++i) {
                        HouseClass* hptr = Houses.Ptr(i);
                        if ((hptr != nullptr) && hptr->IsActive && !owner->Is_Ally(hptr)) {
                            new_object.VisibleFlags &= ~(1 << hptr->Class->House);
                        }
                    }
                }
            }
        } break;
        case RTTI_ANIM:
        case RTTI_ANIMTYPE: {
            const AnimClass* anim_object = static_cast<const AnimClass*>(object);
            new_object.Owner = anim_object->OwnerHouse;
            new_object.RemapColor = -1;
            new_object.VisibleFlags = anim_object->Get_Visible_Flags();

            const AnimTypeClass& anim_type = static_cast<const AnimTypeClass&>(anim_object->Class_Of());
            if (anim_type.VirtualName != NULL) {
                strncpy(new_object.AssetName, anim_type.VirtualName, CNC_OBJECT_ASSET_NAME_LENGTH);
            }
        } break;
        case RTTI_TERRAIN:
        case RTTI_TERRAINTYPE: {
            if (strncmp(new_object.AssetName, "MINE", CNC_OBJECT_ASSET_NAME_LENGTH) == 0) {
                strncpy(new_object.AssetName, "OREMINE", CNC_OBJECT_ASSET_NAME_LENGTH);
            }
        } break;
        }

    } else {
        new_object.MaxStrength = 0;
        new_object.MaxSpeed = 0;
        new_object.Strength = 0;
        new_object.CellX = base_object->CellX;
        new_object.CellY = base_object->CellY;
        new_object.CenterCoordX = base_object->CenterCoordX;
        new_object.CenterCoordY = base_object->CenterCoordY;
        new_object.DimensionX = base_object->DimensionX;
        new_object.DimensionY = base_object->DimensionY;
        new_object.IsSelectable = false;
        new_object.IsSelectedMask = 0U;
        new_object.SimLeptonX = base_object->SimLeptonX;
        new_object.SimLeptonY = base_object->SimLeptonY;

        new_object.PositionX = x;
        new_object.PositionY = y;
        new_object.Width = width;
        new_object.Height = height;
        new_object.Altitude = base_object->Altitude;
        new_object.DrawFlags = flags;
        new_object.ShapeIndex = (unsigned short)shape_number;
        new_object.IsTheaterSpecific = IsTheaterShape;
        new_object.Rotation = (unsigned char)rotation;
        new_object.Scale = scale;
        new_object.SubObject = sub_object;
        // TF: a turret on the deck of TD's hovercraft is tied to the craft, as the hull it sits on is.
        CNCObjectStruct const& root = ObjectList->Objects[TotalObjectCount];
        CNCObjectStruct const& carrier = strcmp(root.TypeName, "TDLST") == 0 ? root : *base_object;
        new_object.BaseObjectID = carrier.ID;
        new_object.BaseObjectType = carrier.Type;

        new_object.FlashingFlags = base_object->FlashingFlags;
        new_object.Cloak = base_object->Cloak;
        new_object.OccupyListLength = 0;
        new_object.NumPips = 0;
        new_object.MaxPips = 0;
        new_object.NumLines = 0;
        new_object.IsRepairing = false;
        new_object.IsDumping = false;
        new_object.IsALoaner = base_object->IsALoaner;
        new_object.CanDemolish = base_object->CanDemolish;
        new_object.CanDemolishUnit = base_object->CanDemolishUnit;
        new_object.CanRepair = base_object->CanRepair;
        new_object.RecentlyCreated = base_object->RecentlyCreated;
        new_object.IsFactory = base_object->IsFactory;
        new_object.IsPrimaryFactory = base_object->IsPrimaryFactory;
        new_object.IsAntiGround = base_object->IsAntiGround;
        new_object.IsAntiAircraft = base_object->IsAntiAircraft;
        new_object.IsSubSurface = base_object->IsSubSurface;
        new_object.IsNominal = base_object->IsNominal;
        new_object.IsDog = base_object->IsDog;
        new_object.IsIronCurtain = base_object->IsIronCurtain;
        new_object.IsInFormation = false;
        new_object.CanHarvest = base_object->CanHarvest;
        new_object.CanPlaceBombs = base_object->CanPlaceBombs;
        new_object.ControlGroup = base_object->ControlGroup;
        new_object.VisibleFlags = base_object->VisibleFlags;
        new_object.SpiedByFlags = base_object->SpiedByFlags;
        new_object.IsFixedWingedAircraft = base_object->IsFixedWingedAircraft;
        new_object.IsFake = base_object->IsFake;
        new_object.ProductionAssetName[0] = '\0';
        new_object.OverrideDisplayName = "\0";
        memset(new_object.CanMove, false, sizeof(new_object.CanMove));
        memset(new_object.CanFire, false, sizeof(new_object.CanFire));
        memset(new_object.ActionWithSelected, DAT_NONE, sizeof(new_object.ActionWithSelected));

        // TF: each further draw of a cloaked object, its turret or second cloak draw, follows its base entry.
        if (object->Is_Techno() && ((TechnoClass const*)object)->Cloak == CLOAKED
            && !((TechnoClass const*)object)->Is_Tunneling() && TF_Units_See_Through()) {
            TF_See_Through_Entry(new_object, ((TechnoClass const*)object)->House);
        }
    }

    CurrentDrawCount++;
}

void DLLExportClass::DLL_Draw_Pip_Intercept(const ObjectClass* object, int pip)
{
    CNCObjectStruct* base_object = NULL;
    for (int i = 0; i < CurrentDrawCount; ++i) {
        CNCObjectStruct& draw_object = ObjectList->Objects[TotalObjectCount + i];
        if (draw_object.CNCInternalObjectPointer == object) {
            base_object = &draw_object;
            break;
        }
    }

    if ((base_object != NULL) && (base_object->NumPips < MAX_OBJECT_PIPS)) {
        base_object->Pips[base_object->NumPips] = pip;
        base_object->NumPips++;
        base_object->MaxPips = max(base_object->MaxPips, base_object->NumPips);
    }
}

// Appends one line segment to the current object's line list, which the launcher draws each frame.
// Ported from TD's DLL_Draw_Line_Intercept.
void DLLExportClass::DLL_Draw_Line_Intercept(int x, int y, int x1, int y1, unsigned char color, int frame)
{
    CNCObjectStruct& root_object = ObjectList->Objects[TotalObjectCount];
    if (root_object.NumLines < MAX_OBJECT_LINES) {
        root_object.Lines[root_object.NumLines].X = x;
        root_object.Lines[root_object.NumLines].Y = y;
        root_object.Lines[root_object.NumLines].X1 = x1;
        root_object.Lines[root_object.NumLines].Y1 = y1;
        root_object.Lines[root_object.NumLines].Frame = frame;
        root_object.Lines[root_object.NumLines].Color = color;

        SortOrder++;
        root_object.NumLines++;
    }
}

/**************************************************************************************************
 * DLLExportClass::Get_Layer_State -- Get game objects from the layers
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 1/29/2019 11:37AM - ST
 **************************************************************************************************/
// Exports a cloaked or buried object again, uncloaked and translucent, to each enemy house whose sensor
// covers it (TF_Is_Sensed). The copies keep the owner's colour, can't be selected and use spare IDs.
void DLLExportClass::Add_Sensor_Ghosts(ObjectClass const* object, unsigned int buffer_size)
{
    enum
    {
        GHOST_ID_OFFSET = 7000 // clear of the Disruptor disc's 5000
    };
    if (CurrentDrawCount <= 0 || !object->Is_Techno()) {
        return;
    }
    TechnoClass const* techno = (TechnoClass const*)object;
    if ((techno->Cloak != CLOAKED && !techno->Is_Tunneling()) || techno->Techno_Type_Class()->IsInvisible) {
        return;
    }
    int const drawn = CurrentDrawCount;
    for (int h = 0; h < Houses.Count(); h++) {
        HouseClass const* house = Houses.Ptr(h);
        if (house == NULL || !house->IsActive || techno->House->Is_Ally(house)
            || !TF_Is_Sensed(house, techno->Center_Coord())) {
            continue;
        }
        unsigned int memory_needed = sizeof(CNCObjectListStruct);
        memory_needed += (TotalObjectCount + CurrentDrawCount + drawn + 10) * sizeof(CNCObjectStruct);
        if (memory_needed >= buffer_size) {
            return;
        }
        for (int i = 0; i < drawn; i++) {
            // TF: a see-through object's dropped second draw stays dropped in its ghost.
            if (ObjectList->Objects[TotalObjectCount + i].VisibleFlags == 0 && TF_Units_See_Through()) {
                continue;
            }
            CNCObjectStruct& ghost = ObjectList->Objects[TotalObjectCount + CurrentDrawCount];
            memcpy(&ghost, &ObjectList->Objects[TotalObjectCount + i], sizeof(CNCObjectStruct));
            ghost.VisibleFlags = 1U << house->Class->House;
            ghost.IsSelectable = false;
            ghost.IsSelectedMask = 0U;
            ghost.ID += GHOST_ID_OFFSET;
            ghost.Cloak = UNCLOAKED;
            ghost.DrawFlags |= SHAPE_FADING;
            CurrentDrawCount++;
        }
    }
}

bool DLLExportClass::Get_Layer_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size)
{
    player_id;

    Gather_Range_Rings(); // TF: range rings

    static int _export_count = 0;

    bool got_state = false;

    ObjectList = (CNCObjectListStruct*)buffer_in;

    TotalObjectCount = 0;

    /*
    ** Get a reference draw coordinate for cells
    */
    int map_cell_x = Map.MapCellX;
    int map_cell_y = Map.MapCellY;
    if (map_cell_x > 0) {
        map_cell_x--;
    }
    if (map_cell_y > 0) {
        map_cell_y--;
    }

    SortOrder = 0;

    /*
    **	Get the ground layer first and then followed by all the layers in increasing altitude.
    */
    for (int layer = 0; layer < DLL_LAYER_COUNT; layer++) {

        ExportLayer = layer;

        for (int index = 0; index < Map.Layer[layer].Count(); index++) {

            ObjectClass* object = Map.Layer[layer][index];
            if (object->IsActive) {

                unsigned int memory_needed = sizeof(CNCObjectListStruct);
                memory_needed += (TotalObjectCount + 10) * sizeof(CNCObjectStruct);
                if (memory_needed >= buffer_size) {
                    return false;
                }

                if (object->Is_Techno()) {
                    /*
                    **  Skip units tethered to buildings, since the building will draw them itself
                    */
                    TechnoClass* techno_object = static_cast<TechnoClass*>(object);
                    TechnoClass* contact_object =
                        techno_object->In_Radio_Contact() ? techno_object->Contact_With_Whom() : nullptr;
                    if ((object->What_Am_I() != RTTI_BUILDING) && (contact_object != nullptr)
                        && (contact_object->What_Am_I() == RTTI_BUILDING) && contact_object->IsTethered
                        && (*((BuildingClass*)contact_object) == STRUCT_WEAP
                            || *((BuildingClass*)contact_object) == STRUCT_AWEAP
                            || *((BuildingClass*)contact_object) == STRUCT_SWEAP
                            || *((BuildingClass*)contact_object) == STRUCT_TDWEAP)) {
                        continue;
                    }

                    /*
                    **  Skip units tethered to vessels, since the vessel will draw them itself
                    */
                    if ((contact_object != nullptr) && (contact_object->What_Am_I() == RTTI_VESSEL)
                        && !contact_object->Is_Door_Closed() && contact_object->IsTethered
                        && !techno_object->IsInLimbo) {
                        continue;
                    }
                }

                if (Debug_Map || Debug_Unshroud || (object->IsDown && !object->IsInLimbo)) {
                    int x, y;
                    Map.Coord_To_Pixel(object->Render_Coord(), x, y);

                    /*
                    ** Call to Draw_It can result in multiple callbacks to the draw intercept
                    */
                    CurrentDrawCount = 0;
                    object->Draw_It(x, y, WINDOW_VIRTUAL);

                    /*
                    ** If the root object is a factory, then the last base object is the object in production (rendered
                    *after infiltrated buildings when selected).
                    ** The root object is updated with the production asset name, but otherwise a separate object isn't
                    *created.
                    ** This only occurs in skirmish and multiplayer.
                    */
                    if ((GAME_TO_PLAY != GAME_NORMAL) && (CurrentDrawCount > 0)) {
                        CNCObjectStruct& root_object = ObjectList->Objects[TotalObjectCount];
                        if (root_object.IsFactory) {
                            BuildingClass* building = (BuildingClass*)root_object.CNCInternalObjectPointer;
                            FactoryClass* factory = building->House->IsHuman
                                                        ? building->House->Fetch_Factory(building->Class->ToBuild,
                                                                                         *building == STRUCT_TSDROP)
                                                        : (FactoryClass*)building->Factory;
                            if (factory != nullptr) {
                                for (int i = CurrentDrawCount - 1; i > 0; --i) {
                                    CNCObjectStruct& base_object = ObjectList->Objects[TotalObjectCount + i];
                                    if (base_object.SubObject) {
                                        continue;
                                    }
                                    strncpy(root_object.ProductionAssetName,
                                            base_object.TypeName,
                                            CNC_OBJECT_ASSET_NAME_LENGTH);
                                    void* production_object = base_object.CNCInternalObjectPointer;
                                    int new_draw_count = i;
                                    for (int j = i + 1; j < CurrentDrawCount; ++j) {
                                        CNCObjectStruct& cnc_object = ObjectList->Objects[TotalObjectCount + j];
                                        if (cnc_object.CNCInternalObjectPointer != production_object) {
                                            memcpy(ObjectList->Objects + TotalObjectCount + new_draw_count,
                                                   &cnc_object,
                                                   sizeof(CNCObjectStruct));
                                            new_draw_count++;
                                        }
                                    }
                                    memset(ObjectList->Objects + TotalObjectCount + new_draw_count,
                                           0,
                                           (CurrentDrawCount - new_draw_count) * sizeof(CNCObjectStruct));
                                    CurrentDrawCount = new_draw_count;
                                    break;
                                }
                            }
                        }
                    }

                    /*
                    ** Shadows need to be rendered before the base object so they appear underneath,
                    ** even though they get drawn as sub-objects (after the base object)
                    */
                    for (int i = 1; i < CurrentDrawCount; ++i) {
                        CNCObjectStruct& sub_object = ObjectList->Objects[TotalObjectCount + i];
                        if (!sub_object.SubObject) {
                            continue;
                        }
                        static const int shadow_flags = SHAPE_PREDATOR | SHAPE_FADING;
                        if (((sub_object.DrawFlags & shadow_flags) == shadow_flags)
                            || (strncmp(sub_object.AssetName, "WAKE", CNC_OBJECT_ASSET_NAME_LENGTH) == 0)) {
                            if ((strncmp(sub_object.AssetName, "RROTOR", CNC_OBJECT_ASSET_NAME_LENGTH) != 0)
                                && (strncmp(sub_object.AssetName, "LROTOR", CNC_OBJECT_ASSET_NAME_LENGTH) != 0)) {
                                for (int j = i - 1; j >= 0; --j) {
                                    CNCObjectStruct& base_object = ObjectList->Objects[TotalObjectCount + j];
                                    if (!base_object.SubObject
                                        && (base_object.CNCInternalObjectPointer
                                            == sub_object.CNCInternalObjectPointer)) {
                                        int sort_order = base_object.SortOrder;
                                        base_object.SortOrder = sub_object.SortOrder;
                                        sub_object.SortOrder = sort_order;
                                        break;
                                    }
                                }
                            }
                        }
                    }

                    // TF: before the ghosts, so a sensed cloaked building's ghost keeps its bib.
                    Add_Cloaked_Ground_Art(object, buffer_size);
                    Add_Sensor_Ghosts(object, buffer_size);
                    Add_Range_Ring(object, buffer_size); // TF: range rings
                    Add_Power_Off_Sign(object, buffer_size); // TF: power button

                    TotalObjectCount += CurrentDrawCount;
                }
            }
        }
    }

    ObjectList->Count = TotalObjectCount;

    if (ObjectList->Count) {
        _export_count++;
        return true;
    }

    return false;
}

void DLLExportClass::Convert_Type(const ObjectClass* object, CNCObjectStruct& object_out)
{
    object_out.Type = UNKNOWN;
    object_out.ID = -1;

    if (object == NULL) {
        return;
    }

    RTTIType type = object->What_Am_I();

    switch (type) {
    default:
        break;

    case RTTI_VESSEL:
        object_out.Type = VESSEL;
        object_out.ID = Vessels.ID((VesselClass*)object);
        break;

    case RTTI_INFANTRY:
        object_out.Type = INFANTRY;
        object_out.ID = Infantry.ID((InfantryClass*)object);
        break;

    case RTTI_UNIT:
        object_out.Type = UNIT;
        object_out.ID = Units.ID((UnitClass*)object);
        break;

    case RTTI_AIRCRAFT:
        object_out.Type = AIRCRAFT;
        object_out.ID = Aircraft.ID((AircraftClass*)object);
        break;

    case RTTI_BUILDING:
        object_out.Type = BUILDING;
        object_out.ID = Buildings.ID((BuildingClass*)object);
        break;

    case RTTI_BULLET:
        object_out.Type = BULLET;
        object_out.ID = Bullets.ID((BulletClass*)object);
        break;

    case RTTI_ANIM:
        object_out.Type = ANIM;
        object_out.ID = Anims.ID((AnimClass*)object);
        break;

    case RTTI_SMUDGE:
        object_out.Type = SMUDGE;
        object_out.ID = Smudges.ID((SmudgeClass*)object);
        break;

    case RTTI_TERRAIN:
        object_out.Type = TERRAIN;
        object_out.ID = Terrains.ID((TerrainClass*)object);
        break;
    }
}

// Keeps the sidebar switches a launcher sent for the house in context (TF_Launcher_Send_Sidebar_Choices).
static void TF_Take_Sidebar_Choices(int bits)
{
    static_assert(HOUSE_COUNT <= TF_SETTINGS_MAX_HOUSES, "tf_settings.cpp keeps fewer houses than the game has");
    if (PlayerPtr != NULL) {
        TF_Settings_Take_Sidebar(PlayerPtr->Class->House, bits);
    }
}

/**************************************************************************************************
 * CNC_Handle_Input -- Process input to the game
 *
 * In:
 *
 *
 *
 *
 * Out:  Game state returned in buffer
 *
 *
 *
 * History: 1/7/2019 5:20PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Input(InputRequestEnum input_event,
                                                               unsigned char special_key_flags,
                                                               uint64 player_id,
                                                               int x1,
                                                               int y1,
                                                               int x2,
                                                               int y2)
{

    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    switch (input_event) {

    /*
    ** Special keys have changed
    */
    case INPUT_REQUEST_SPECIAL_KEYS: {
        DLLExportClass::Set_Special_Key_Flags(special_key_flags);
        break;
    }

    /*
    ** The mouse is moving
    */
    case INPUT_REQUEST_MOUSE_MOVE: {
        if (!DLLExportClass::Legacy_Render_Enabled()) {
            break;
        }

        DLLForceMouseX = x1;
        DLLForceMouseY = y1;
        KEYBOARD->MouseQX = x1;
        KEYBOARD->MouseQY = y1;

        COORDINATE coord = Map.Pixel_To_Coord(x1, y1);
        CELL cell = Coord_Cell(coord);
        if (coord) {
            // x -= Map.TacPixelX;
            // y -= Map.TacPixelY;

            /*
            ** Cause any displayed cursor to move along with the mouse cursor.
            */
            if (cell != Map.ZoneCell) {
                Map.Set_Cursor_Pos(cell);
            }
        }
        break;
    }

    /*
    ** Player left-clicked
    */
    case INPUT_REQUEST_MOUSE_LEFT_CLICK: {
        DLLExportClass::Adjust_Internal_View();

        DLLForceMouseX = x1;
        DLLForceMouseY = y1;
        KEYBOARD->MouseQX = x1;
        KEYBOARD->MouseQY = y1;

        KeyNumType key = (KeyNumType)(KN_LMOUSE | KN_RLSE_BIT);

        if (Map.Pixel_To_Coord(x1, y1)) {
            // DisplayClass::TacButton.Clicked_On(key, GadgetClass::LEFTRELEASE, x1, y1);
            DisplayClass::TacButton.Clicked_On(key, GadgetClass::LEFTRELEASE, 100, 100);
        }
        break;
    }

    /*
    ** Player right-clicked (on up)
    */
    case INPUT_REQUEST_MOUSE_RIGHT_CLICK: {
        DLLExportClass::Adjust_Internal_View();

        DLLForceMouseX = x1;
        DLLForceMouseY = y1;
        KEYBOARD->MouseQX = x1;
        KEYBOARD->MouseQY = y1;

        KeyNumType key = (KeyNumType)(KN_RMOUSE | KN_RLSE_BIT);

        if (Map.Pixel_To_Coord(x1, y1)) {
            // DisplayClass::TacButton.Clicked_On(key, GadgetClass::RIGHTRELEASE, x1, y1);
            DisplayClass::TacButton.Clicked_On(key, GadgetClass::RIGHTRELEASE, 100, 100);
        }
        break;
    }

    /*
    ** Player right button down
    */
    case INPUT_REQUEST_MOUSE_RIGHT_DOWN: {
        DLLExportClass::Adjust_Internal_View();

        DLLForceMouseX = x1;
        DLLForceMouseY = y1;
        KEYBOARD->MouseQX = x1;
        KEYBOARD->MouseQY = y1;

        KeyNumType key = (KeyNumType)(KN_RMOUSE);

        if (Map.Pixel_To_Coord(x1, y1)) {
            // DisplayClass::TacButton.Clicked_On(key, GadgetClass::RIGHTPRESS, x1, y1);
            DisplayClass::TacButton.Clicked_On(key, GadgetClass::RIGHTPRESS, 100, 100);
        }
        break;
    }

    /*
    ** Player drag selected
    */
    case INPUT_REQUEST_MOUSE_AREA: {
        DLLExportClass::Adjust_Internal_View();
        Map.Select_These(XYP_Coord(x1, y1), XYP_Coord(x2, y2), false);
        break;
    }

    case INPUT_REQUEST_MOUSE_AREA_ADDITIVE: {
        DLLExportClass::Adjust_Internal_View();
        Map.Select_These(XYP_Coord(x1, y1), XYP_Coord(x2, y2), true);
        break;
    }

    case INPUT_REQUEST_SELL_AT_POSITION: {
        DLLExportClass::Adjust_Internal_View();
        DLLForceMouseX = x1;
        DLLForceMouseY = y1;
        KEYBOARD->MouseQX = x1;
        KEYBOARD->MouseQY = y1;

        COORDINATE coord = Map.Pixel_To_Coord(x1, y1);
        CELL cell = Coord_Cell(coord);

        PlayerPtr->Sell_Wall(cell);

        break;
    }

    case INPUT_REQUEST_SELECT_AT_POSITION: {
        DLLExportClass::Adjust_Internal_View();
        DLLForceMouseX = x1;
        DLLForceMouseY = y1;
        Keyboard->MouseQX = x1;
        Keyboard->MouseQY = y1;

        COORDINATE coord = Map.Pixel_To_Coord(x1, y1);
        CELL cell = Coord_Cell(coord);

        if (Map.Pixel_To_Coord(x1, y1)) {
            KeyNumType key = (KeyNumType)(KN_LMOUSE | KN_RLSE_BIT);

            DisplayClass::TacButton.Selection_At_Mouse(GadgetClass::LEFTRELEASE, key);
        }

        break;
    }

    case INPUT_REQUEST_COMMAND_AT_POSITION: {
        DLLExportClass::Adjust_Internal_View();
        DLLForceMouseX = x1;
        DLLForceMouseY = y1;
        Keyboard->MouseQX = x1;
        Keyboard->MouseQY = y1;

        COORDINATE coord = Map.Pixel_To_Coord(x1, y1);
        CELL cell = Coord_Cell(coord);

        if (Map.Pixel_To_Coord(x1, y1)) {
            KeyNumType key = (KeyNumType)(KN_LMOUSE | KN_RLSE_BIT);
            DisplayClass::TacButton.Command_Object(GadgetClass::LEFTRELEASE, key);
        }

        break;
    }

    // MBL 09.08.2020 - Mod Support
    case INPUT_REQUEST_MOD_GAME_COMMAND_1_AT_POSITION:
    case INPUT_REQUEST_MOD_GAME_COMMAND_2_AT_POSITION:
    case INPUT_REQUEST_MOD_GAME_COMMAND_3_AT_POSITION:
    case INPUT_REQUEST_MOD_GAME_COMMAND_4_AT_POSITION: {
        // TF: mod command 4 with the sidebar mark is a launcher's sidebar switches for its own house, not a click.
        if (input_event == INPUT_REQUEST_MOD_GAME_COMMAND_4_AT_POSITION && x1 == TF_SIDEBAR_CHOICE_MARK) {
            TF_Take_Sidebar_Choices(y1);
            break;
        }
        // TF: mod command 4 with the ring mark is a launcher's report of its player placing or aiming the pulse.
        if (input_event == INPUT_REQUEST_MOD_GAME_COMMAND_4_AT_POSITION && x1 == TF_RING_CURSOR_MARK) {
            DLLExportClass::Take_Ring_Cursor(y1);
            break;
        }
        DLLExportClass::Adjust_Internal_View();
        DLLForceMouseX = x1;
        DLLForceMouseY = y1;
        Keyboard->MouseQX = x1;
        Keyboard->MouseQY = y1;

        // TF: mod command 2 comes just before a launcher's select-all hands its objects over, so that house's
        // selection skips harvesters and MCVs (TF_Select_All_Excludes).
        if (input_event == INPUT_REQUEST_MOD_GAME_COMMAND_2_AT_POSITION && PlayerPtr != NULL) {
            TF_SelectAllLatchUntil[PlayerPtr->Class->House] = (long)Frame + 10;
        }

        // TF: mod command 3 is the launcher's camera-to-yard key (H), sent by each player's own launcher.
        if (input_event == INPUT_REQUEST_MOD_GAME_COMMAND_3_AT_POSITION) {
            TF_Home_Camera();
#if TF_DEV_BUILD || TF_BETA_BUILD
            TF_Deploy_Key_Log("host: H from house %d", PlayerPtr != NULL ? (int)PlayerPtr->Class->House : -1);
#endif
        }

        // TF: mod command 1 is the deploy key: each selected object whose self-click answer is ACTION_SELF
        // acts on it, through the queued mission path so multiplayer stays in step (TF_Self_Action_Selected).
        if (input_event == INPUT_REQUEST_MOD_GAME_COMMAND_1_AT_POSITION) {
            int deployed = TF_Self_Action_Selected();
#if TF_DEV_BUILD || TF_BETA_BUILD
            TF_Deploy_Key_Log("host: deploy from house %d, %d selected, %d deployed",
                              PlayerPtr != NULL ? (int)PlayerPtr->Class->House : -1,
                              CurrentObject.Count(),
                              deployed);
#endif

#if TF_DEV_BUILD
            if (deployed > 0) {
                char msg[80];
                snprintf(msg, sizeof(msg), "Deploy key: %d of %d selected", deployed, CurrentObject.Count());
                On_Message(msg, 5.0f, -1);
            }
#endif
        }

        break;
    }

    default:
        break;
    }
}

/**************************************************************************************************
 * CNC_Handle_Structure_Request -- Process requests to repair and sell structures.
 *
 * In:
 *
 *
 * Out:
 *
 *
 *
 * History: 4/29/2019 - LLL
 **************************************************************************************************/

extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Structure_Request(StructureRequestEnum request_type,
                                                                           uint64 player_id,
                                                                           int object_id)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    switch (request_type) {
    case INPUT_STRUCTURE_REPAIR_START:
        DLLExportClass::Repair_Mode(player_id);
        break;
    case INPUT_STRUCTURE_REPAIR:
        DLLExportClass::Repair(player_id, object_id);
        break;
    case INPUT_STRUCTURE_SELL_START:
        DLLExportClass::Sell_Mode(player_id);
        break;
    case INPUT_STRUCTURE_SELL:
        DLLExportClass::Sell(player_id, object_id);
        break;
    case INPUT_STRUCTURE_CANCEL:
        DLLExportClass::Repair_Sell_Cancel(player_id);
        break;
    default:
        break;
    }
}

/**************************************************************************************************
 * CNC_Handle_Unit_Request -- Process requests on selected units.
 *
 * In:
 *
 *
 * Out:
 *
 *
 *
 * History: 10/15/2019 - SKY
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Unit_Request(UnitRequestEnum request_type, uint64 player_id)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    switch (request_type) {
    case INPUT_UNIT_SCATTER:
        DLLExportClass::Scatter_Selected(player_id);
        break;
    case INPUT_UNIT_SELECT_NEXT:
        DLLExportClass::Select_Next_Unit(player_id);
        break;
    case INPUT_UNIT_SELECT_PREVIOUS:
        DLLExportClass::Select_Previous_Unit(player_id);
        break;
    case INPUT_UNIT_GUARD_MODE:
        DLLExportClass::Selected_Guard_Mode(player_id);
        break;
    case INPUT_UNIT_STOP:
        DLLExportClass::Selected_Stop(player_id);
        break;
    case INPUT_UNIT_FORMATION_TOGGLE:
        DLLExportClass::Team_Units_Formation_Toggle_On(player_id);
        break;
    case INPUT_UNIT_QUEUED_MOVEMENT_ON:
        // Red Alert Only
        DLLExportClass::Units_Queued_Movement_Toggle(player_id, true);
        break;
    case INPUT_UNIT_QUEUED_MOVEMENT_OFF:
        // Red Alert Only
        DLLExportClass::Units_Queued_Movement_Toggle(player_id, false);
        break;
    default:
        break;
    }
}

/**************************************************************************************************
 * CNC_Handle_Sidebar_Request -- Process an input request to the sidebar
 *
 * In:
 *
 *
 * Out:
 *
 *
 *
 * History: 1/7/2019 5:20PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Sidebar_Request(SidebarRequestEnum request_type,
                                                                         uint64 player_id,
                                                                         int buildable_type,
                                                                         int buildable_id,
                                                                         short cell_x,
                                                                         short cell_y)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    // TF: a left click on a click special's cameo arrives as a build request: the Firestorm goes on or off,
    // the Hunter Seeker launches. Clicks on one cameo within a third of a second count as one.
    int click_special = TF_Click_Special_Index(buildable_type, buildable_id);
    if (click_special >= 0) {
        if (request_type == SIDEBAR_REQUEST_START_CONSTRUCTION || request_type == SIDEBAR_REQUEST_START_CONSTRUCTION_MULTI) {
            static long last_click[HOUSE_COUNT][ARRAY_SIZE(TF_ClickSpecials)];
            long& last = last_click[PlayerPtr->Class->House][click_special];
            if (last == 0 || Frame - last >= TICKS_PER_SECOND / 3 || Frame < last) {
                last = Frame;
                OutList.Add(EventClass(EventClass::SPECIAL_PLACE, TF_ClickSpecials[click_special], (CELL)0));
            }
        }
        return;
    }

    switch (request_type) {

    // Changing right-click support for first put building on hold, and then subsequenct right-clicks to decrement that
    // queue count for 1x or 5x; Then, 1x or 5x Left click will resume from hold Handle and fall through to start
    // construction (from hold state) below
    case SIDEBAR_REQUEST_START_CONSTRUCTION_MULTI:

    case SIDEBAR_REQUEST_START_CONSTRUCTION:
        DLLExportClass::Start_Construction(player_id, buildable_type, buildable_id);
        break;

    case SIDEBAR_REQUEST_HOLD_CONSTRUCTION:
        DLLExportClass::Hold_Construction(player_id, buildable_type, buildable_id);
        break;

    case SIDEBAR_REQUEST_CANCEL_CONSTRUCTION:
        DLLExportClass::Cancel_Construction(player_id, buildable_type, buildable_id);
        break;

    case SIDEBAR_REQUEST_START_PLACEMENT:
        DLLExportClass::Start_Placement(player_id, buildable_type, buildable_id);
        break;

    case SIDEBAR_REQUEST_PLACE:
        DLLExportClass::Place(player_id, buildable_type, buildable_id, cell_x, cell_y);
        break;

    case SIDEBAR_CANCEL_PLACE:
        DLLExportClass::Cancel_Placement(player_id, buildable_type, buildable_id);
        break;

    default:
        break;
    }
}

/**************************************************************************************************
 * CNC_Handle_SuperWeapon_Request
 *
 * In:
 *
 *
 * Out:
 *
 *
 *
 * History:
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_SuperWeapon_Request(SuperWeaponRequestEnum request_type,
                                                                             uint64 player_id,
                                                                             int buildable_type,
                                                                             int buildable_id,
                                                                             int x1,
                                                                             int y1)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    switch (request_type) {
    case SUPERWEAPON_REQUEST_PLACE_SUPER_WEAPON:
        DLLExportClass::Place_Super_Weapon(player_id, buildable_type, buildable_id, x1, y1);
        break;
    }
}

/**************************************************************************************************
 * CNC_Handle_ControlGroup_Request
 *
 * In:
 *
 *
 * Out:
 *
 *
 *
 * History:
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_ControlGroup_Request(ControlGroupRequestEnum request_type,
                                                                              uint64 player_id,
                                                                              unsigned char control_group_index)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    switch (request_type) {
    case CONTROL_GROUP_REQUEST_CREATE:
        DLLExportClass::Create_Control_Group(control_group_index);
        break;
    case CONTROL_GROUP_REQUEST_TOGGLE:
        DLLExportClass::Toggle_Control_Group_Selection(control_group_index);
        break;
    case CONTROL_GROUP_REQUEST_ADDITIVE_SELECTION:
        DLLExportClass::Add_To_Control_Group(control_group_index);
        break;
    }
}

// Maps an Owner= house mask to the RA and TD faction bits. The badge art is baked from TF_Dump_Faction_Masks'
// output (scripts/cameo_badge_build.py), so a change here needs the art rebuilt.
static int TF_Faction_Mask_From_Ownable(int ownable)
{
    int mask = 0;
    if (ownable & HOUSEF_ALLIES) {
        mask |= TF_FACTION_ALLIES;
    }
    if (ownable & HOUSEF_SOVIET) {
        mask |= TF_FACTION_SOVIET;
    }
    if (ownable & HOUSEF_GDI) {
        mask |= TF_FACTION_GDI;
    }
    if (ownable & HOUSEF_NOD) {
        mask |= TF_FACTION_NOD;
    }
    return mask;
}

// The faction bits an entry is badged with: for TS-tree types the TS sides its Owner= names (TS GDI when it names
// neither), its Owner= factions otherwise.
int TF_Entry_Faction_Mask(TechnoTypeClass const* type)
{
    if (type != NULL && TF_Is_TS_Tree_Type(type)) {
        int const ownable = type->Get_Ownable();
        int const mask =
            ((ownable & HOUSEF_TSGDI) ? TF_FACTION_TSGDI : 0) | ((ownable & HOUSEF_TSNOD) ? TF_FACTION_TSNOD : 0);
        return mask ? mask : TF_FACTION_TSGDI;
    }
    return TF_Faction_Mask_From_Ownable(type != NULL ? type->Get_Ownable() : 0);
}

#if TF_DEV_BUILD
/*
** One-shot dump of every buildable type's faction mask, consumed by
** scripts/cameo_badge_build.py to decide which emblem combinations to bake.
** Ownership for the faction-split types lives in C++ constructor defaults
** rather than rules.ini, so reading it back out of the running engine is the
** only way to get it exactly right.
*/
static void TF_Dump_Faction_Masks(void)
{
    static bool dumped = false;
    if (dumped) {
        return;
    }
    dumped = true;

    const char* h = getenv("USERPROFILE");
    if (h == NULL) {
        h = getenv("HOME");
    }
    if (h == NULL) {
        return;
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/Documents/CnCRemastered/tf_faction_masks.txt", h);
    FILE* fp = fopen(path, "w");
    if (fp == NULL) {
        return;
    }

    for (int i = 0; i < BuildingTypes.Count(); i++) {
        BuildingTypeClass const* t = BuildingTypes.Ptr(i);
        fprintf(fp, "%s\t%d\n", t->IniName, TF_Entry_Faction_Mask(t));
    }
    for (int i = 0; i < UnitTypes.Count(); i++) {
        UnitTypeClass const* t = UnitTypes.Ptr(i);
        fprintf(fp, "%s\t%d\n", t->IniName, TF_Entry_Faction_Mask(t));
    }
    for (int i = 0; i < InfantryTypes.Count(); i++) {
        InfantryTypeClass const* t = InfantryTypes.Ptr(i);
        fprintf(fp, "%s\t%d\n", t->IniName, TF_Entry_Faction_Mask(t));
    }
    for (int i = 0; i < AircraftTypes.Count(); i++) {
        AircraftTypeClass const* t = AircraftTypes.Ptr(i);
        fprintf(fp, "%s\t%d\n", t->IniName, TF_Entry_Faction_Mask(t));
    }
    for (int i = 0; i < VesselTypes.Count(); i++) {
        VesselTypeClass const* t = VesselTypes.Ptr(i);
        fprintf(fp, "%s\t%d\n", t->IniName, TF_Entry_Faction_Mask(t));
    }

    fclose(fp);
}
#endif

// Per production category, the faction bits of the player's factories that make it: barracks for infantry,
// war factories for vehicles, yards for buildings. TS-tree factories count as their TS side. None in a campaign.
struct TF_ProducerMasks
{
    int by_rtti[RTTI_COUNT];
};

// The house's producer masks. A deployed war factory, Mobile War Factory or Fist of Nod, counts as its owner's side.

static TF_ProducerMasks TF_Compute_Producer_Masks(HouseClass const* house)
{
    TF_ProducerMasks masks;
    for (int i = 0; i < RTTI_COUNT; i++) {
        masks.by_rtti[i] = 0;
    }
    if (house == NULL || Session.Type == GAME_NORMAL) {
        return masks;
    }

    for (int index = 0; index < Buildings.Count(); index++) {
        BuildingClass const* building = Buildings.Ptr(index);
        if (building == NULL || building->IsInLimbo || building->House != house) {
            continue;
        }
        RTTIType makes = building->Class->ToBuild;
        if (makes > RTTI_NONE && makes < RTTI_COUNT) {
            bool const ts = (building->Class->Type == STRUCT_TSFACT
                             || (building->Class->Type >= STRUCT_TS_TREE_FIRST && building->Class->Type <= STRUCT_TS_TREE_LAST));
            bool const nod = (building->Class->Type == STRUCT_TSDWEAP) ? Is_TS_Nod(house->ActLike)
                                                                       : TF_Is_TS_Nod_Building(building->Class->Type);
            int const ts_side = nod ? TF_FACTION_TSNOD : TF_FACTION_TSGDI;
            masks.by_rtti[makes] |= ts ? ts_side : TF_Faction_Mask_From_Ownable(building->Class->Get_Ownable());
        }
    }
    return masks;
}

// A TS Nod player's sidebar shows the shared TS types in Nod's own cameos: the key gains an N (TSPROCN).
static void TF_Faction_Cameo_Key(char* asset_name, HouseClass const* house)
{
    static char const* const nod_cameos[] = {"TSPROC", "TSSILO", "TSHARV", "TSPULS", "TSLPST", "TSLIMP"};
    if (asset_name == NULL || house == NULL || !Is_TS_Nod(house->ActLike)) {
        return;
    }
    for (char const* name : nod_cameos) {
        if (strcmp(asset_name, name) == 0) {
            strncat(asset_name, "N", CNC_OBJECT_ASSET_NAME_LENGTH - strlen(asset_name) - 1);
            return;
        }
    }
}

// A badge's key text: a base-32 digit of the RA, TD and TS bits, either TS side setting the TS bit ('G'), then
// N for TS Nod alone or B for both TS sides. Returns its length (1 or 2).
static int TF_Badge_Code(int badge, char* out)
{
    int const ts = TF_FACTION_TSGDI | TF_FACTION_TSNOD;
    out[0] = "0123456789ABCDEFGHIJKLMNOPQRSTUV"[(badge & 0xF) | ((badge & ts) ? TF_FACTION_TSGDI : 0)];
    if (!(badge & TF_FACTION_TSNOD)) {
        return 1;
    }
    out[1] = (badge & TF_FACTION_TSGDI) ? 'B' : 'N';
    return 2;
}

// Shows a special held only in the player's powered-down buildings as On Hold, as it can't fire then.
static void TF_Hold_Special_Entry(CNCSidebarEntryStruct& entry, SpecialWeaponType id)
{
    if (PlayerPtr->TF_Special_On_Hold(id)) {
        entry.Completed = false;
        entry.Constructing = true;
        entry.ConstructionOnHold = true;
    }
}

// Appends _<badge code> to a sidebar asset key: the entry's factions among those the player makes its category
// from; 0 below two such factions.
static void TF_Apply_Cameo_Badge(char* asset_name, int entry_owner_mask, int held_mask, HouseClass const* house)
{
    if (asset_name == NULL || asset_name[0] == '\0') {
        return;
    }

    int badge = 0;
    int held_count = 0;
    int held = house != NULL ? held_mask : 0;
    for (int bit = 0x1; bit <= TF_FACTION_TSNOD; bit <<= 1) {
        if (held & bit) {
            held_count++;
        }
    }
    if (held_count >= 2) {
        badge = entry_owner_mask & held;
    }

    char code[2];
    int const code_length = TF_Badge_Code(badge, code);
    size_t length = strnlen(asset_name, CNC_OBJECT_ASSET_NAME_LENGTH);
    if (length + 2 + code_length <= CNC_OBJECT_ASSET_NAME_LENGTH) {
        asset_name[length] = '_';
        memcpy(asset_name + length + 1, code, code_length);
        asset_name[length + 1 + code_length] = '\0';
    }
}

// The faction bits a special is badged with, from the buildings that grant it. The missile silo takes the
// house's own RA side (both for anyone else), GPS whichever tech centre the house holds, the E.M. Pulse the TS
// sides whose yards the house holds (its own side with neither).
static int TF_Special_Display_Mask(SpecialWeaponType id, HouseClass* house)
{
    switch (id) {
    case SPC_SONAR_PULSE:
    case SPC_CHRONOSPHERE:
        return (TF_FACTION_ALLIES);
    case SPC_PARA_BOMB:
    case SPC_PARA_INFANTRY:
    case SPC_SPY_MISSION:
    case SPC_IRON_CURTAIN:
        return (TF_FACTION_SOVIET);
    case SPC_TD_ION_CANNON:
        return (TF_FACTION_GDI);
    case SPC_TS_ION_CANNON:
    case SPC_TS_DROPPODS:
    case SPC_TS_FIRESTORM:
    case SPC_TS_GDI_SCAN:
        return (TF_FACTION_TSGDI);
    case SPC_TS_HUNTSEEK: {
        int mask = (TF_House_Has_Plug(house, STRUCT_TSSEEK) ? TF_FACTION_TSGDI : 0)
                   | (house->Has_Building_Active(STRUCT_TSNTMPL) ? TF_FACTION_TSNOD : 0);
        return (mask ? mask : (Is_TS_Nod(house->ActLike) ? TF_FACTION_TSNOD : TF_FACTION_TSGDI));
    }
    case SPC_TS_EMP: {
        int mask = (house->Has_Building_Active(STRUCT_TSFACT) ? TF_FACTION_TSGDI : 0)
                   | (house->Has_Building_Active(STRUCT_TSNFACT) ? TF_FACTION_TSNOD : 0);
        return (mask ? mask : (Is_TS_Nod(house->ActLike) ? TF_FACTION_TSNOD : TF_FACTION_TSGDI));
    }
    case SPC_TD_NUKE:
    case SPC_TD_PARA_INFANTRY:
    case SPC_TD_SPY_MISSION:
        return (TF_FACTION_NOD);
    case SPC_TS_MULTIMISSILE:
    case SPC_TS_NOD_SCAN:
        return (TF_FACTION_TSNOD);
    case SPC_NUCLEAR_BOMB: {
        long side = (1L << house->ActLike);
        if (side & HOUSEF_ALLIES) {
            return (TF_FACTION_ALLIES);
        }
        if (side & HOUSEF_SOVIET) {
            return (TF_FACTION_SOVIET);
        }
        return (TF_FACTION_ALLIES | TF_FACTION_SOVIET);
    }
    case SPC_GPS: {
        int mask = 0;
        if (house->Has_Building_Active(STRUCT_ADVANCED_TECH)) {
            mask |= TF_FACTION_ALLIES;
        }
        if (house->Has_Building_Active(STRUCT_TDEYE)) {
            mask |= TF_FACTION_GDI;
        }
        return (mask ? mask : (TF_FACTION_ALLIES | TF_FACTION_GDI));
    }
    default:
        return (0);
    }
}

// Rewrites a special's "SW_" key to "S<badge code>_" (TF_Badge_Code) once the house's specials span two or more
// factions. Specials both TS sides fire carry both TS emblems.
static void TF_Apply_Special_Badge(char* asset_name, SpecialWeaponType id, HouseClass* house)
{
    if (asset_name == NULL || strncmp(asset_name, "SW_", 3) != 0 || house == NULL) {
        return;
    }

    int held = 0;
    for (int s = SPC_FIRST; s < SPC_COUNT; s++) {
        if (house->SuperWeapon[s].Is_Present()) {
            held |= TF_Special_Display_Mask((SpecialWeaponType)s, house);
        }
    }
    int held_count = 0;
    for (int bit = 0x1; bit <= TF_FACTION_TSNOD; bit <<= 1) {
        if (held & bit) {
            held_count++;
        }
    }
    if (held_count < 2) {
        return;
    }

    int badge = TF_Special_Display_Mask(id, house);
    if (id == SPC_TS_EMP || id == SPC_TS_HUNTSEEK) {
        badge = TF_FACTION_TSGDI | TF_FACTION_TSNOD;
    }
    if (badge == 0) {
        return;
    }
    char code[3] = {0};
    TF_Badge_Code(badge, code);
    char rest[CNC_OBJECT_ASSET_NAME_LENGTH];
    strncpy(rest, asset_name + 3, sizeof(rest) - 1);
    rest[sizeof(rest) - 1] = '\0';
    snprintf(asset_name, CNC_OBJECT_ASSET_NAME_LENGTH, "S%s_%s", code, rest);
}

// Sidebar order key: cost, cheapest first. Superweapons, with no cost, sort first.
static int TF_Sidebar_Sort_Key(RTTIType type, int id)
{
    if (type == RTTI_SPECIAL) {
        return 0;
    }
    TechnoTypeClass const* tech = Fetch_Techno_Type(type, id);
    return (tech == NULL || tech->Cost < 0) ? 0 : tech->Cost;
}

// Fills `order` with a strip's slots as `house`'s player sees them: in arrival order, or stably by cost when that
// player sorts by cost. The strip itself keeps arrival order, so a choice arriving mid-match applies at once.
static void TF_Sidebar_Order(SidebarGlyphxClass::StripClass const& strip, int house, int* order)
{
    int key[SidebarGlyphxClass::StripClass::MAX_BUILDABLES];
    bool by_cost = TF_Sidebar_Sorts_By_Price(house);
    for (int slot = 0; slot < strip.BuildableCount; slot++) {
        SidebarGlyphxClass::StripClass::BuildType const& entry = strip.Buildables[slot];
        key[slot] = by_cost ? TF_Sidebar_Sort_Key(entry.BuildableType, entry.BuildableID) : 0;
        int at = slot;
        while (at > 0 && key[order[at - 1]] > key[slot]) {
            order[at] = order[at - 1];
            at--;
        }
        order[at] = slot;
    }
}

/**************************************************************************************************
 * DLLExportClass::Get_Layer_State -- Get a snapshot of the sidebar state
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 1/29/2019 11:37AM - ST
 **************************************************************************************************/
bool DLLExportClass::Get_Sidebar_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    CNCSidebarStruct* sidebar = (CNCSidebarStruct*)buffer_in;

    unsigned int memory_needed =
        sizeof(*sidebar); // Base amount needed. Will need more depending on how many entries there are

    int entry_index = 0;

    // TF: the player's producing factions per category, for the cameo badges.
    TF_ProducerMasks const producer_masks = TF_Compute_Producer_Masks(PlayerPtr);

#if TF_DEV_BUILD
    TF_Dump_Faction_Masks();
#endif

    sidebar->Credits = 0;
    sidebar->CreditsCounter = 0;
    sidebar->Tiberium = 0;
    sidebar->MaxTiberium = 0;
    sidebar->PowerProduced = 0;
    sidebar->PowerDrained = 0;
    sidebar->RepairBtnEnabled = false;
    sidebar->SellBtnEnabled = false;
    sidebar->RadarMapActive = false;
    sidebar->MissionTimer = Scen.MissionTimer.Is_Active() ? (Scen.MissionTimer / TICKS_PER_SECOND) : -1;

    sidebar->UnitsKilled = 0;
    sidebar->BuildingsKilled = 0;
    sidebar->UnitsLost = 0;
    sidebar->BuildingsLost = 0;
    sidebar->TotalHarvestedCredits = 0;

    if (PlayerPtr) {
        sidebar->Credits = PlayerPtr->Credits;
        sidebar->CreditsCounter = PlayerPtr->VisibleCredits.Current; // Timed display
        // sidebar->CreditsCounter = PlayerPtr->VisibleCredits.Credits;	// Actual
        sidebar->Tiberium = PlayerPtr->Tiberium;
        sidebar->MaxTiberium = PlayerPtr->Capacity;
        sidebar->PowerProduced = PlayerPtr->Power;
        sidebar->PowerDrained = PlayerPtr->Drain;

        sidebar->RepairBtnEnabled = PlayerPtr->BScan > 0;
        sidebar->SellBtnEnabled = PlayerPtr->BScan > 0;
        sidebar->RadarMapActive = PlayerPtr->Radar == RADAR_ON;

        // A. Get the DestroyedBuildings and DestroyedInfantry stats if they are available at this point
        for (int index = 0; index < PlayerPtr->DestroyedBuildings.Get_Unit_Count(); index++) {
            unsigned int count = (unsigned int)PlayerPtr->DestroyedBuildings.Get_Unit_Total(index);
            sidebar->BuildingsKilled += count;
        }
        for (int index = 0; index < PlayerPtr->DestroyedInfantry.Get_Unit_Count(); index++) {
            unsigned int count = (unsigned int)PlayerPtr->DestroyedInfantry.Get_Unit_Total(index);
            sidebar->UnitsKilled += count; // Includes Infantry, Vehicles, Aircraft
        }
        for (int index = 0; index < PlayerPtr->DestroyedUnits.Get_Unit_Count(); index++) {
            unsigned int count = (unsigned int)PlayerPtr->DestroyedUnits.Get_Unit_Total(index);
            sidebar->UnitsKilled += count; // Includes Infantry, Vehicles, Aircraft
        }
        for (int index = 0; index < PlayerPtr->DestroyedAircraft.Get_Unit_Count(); index++) {
            unsigned int count = (unsigned int)PlayerPtr->DestroyedAircraft.Get_Unit_Total(index);
            sidebar->UnitsKilled += count; // Includes Infantry, Vehicles, Aircraft
        }

        // B. If the DestroyedBuildings and DestroyedInfantry stats seemed to be unvailable, this is another way to do
        // it Note that we need to do both of these depending on which type of match we are running, as well as for
        // Replays/Observer and live stats reporting We can't just do it this way for everything, as it does not work
        // for all cases
        if (sidebar->BuildingsKilled == 0) {
            for (unsigned int house_index = 0; house_index < HOUSE_COUNT; house_index++) {
                sidebar->BuildingsKilled += PlayerPtr->BuildingsKilled[house_index];
            }
        }
        if (sidebar->UnitsKilled == 0) {
            for (unsigned int house_index = 0; house_index < HOUSE_COUNT; house_index++) {
                sidebar->UnitsKilled += PlayerPtr->UnitsKilled[house_index]; // Includes Infantry, Vehicles, Aircraft
            }
        }

        sidebar->UnitsLost = PlayerPtr->UnitsLost;
        sidebar->BuildingsLost = PlayerPtr->BuildingsLost;
        sidebar->TotalHarvestedCredits = PlayerPtr->HarvestedCredits;
    }

    if (GAME_TO_PLAY == GAME_NORMAL) {

        /*
        ** Get each sidebar column
        */
        for (int c = 0; c < 2; c++) {

            sidebar->EntryCount[c] = Map.Column[c].BuildableCount;

            /*
            ** Each production slot in the column
            */
            for (int b = 0; b < Map.Column[c].BuildableCount; b++) {

                CNCSidebarEntryStruct& sidebar_entry = sidebar->Entries[entry_index++];
                if ((entry_index + 1) * sizeof(CNCSidebarEntryStruct) + memory_needed > buffer_size) {
                    return false;
                }

                memset(&sidebar_entry, 0, sizeof(sidebar_entry));

                sidebar_entry.AssetName[0] = 0;
                sidebar_entry.Type = UNKNOWN;
                sidebar_entry.BuildableID = Map.Column[c].Buildables[b].BuildableID;
                sidebar_entry.BuildableType = Map.Column[c].Buildables[b].BuildableType;
                sidebar_entry.BuildableViaCapture = Map.Column[c].Buildables[b].BuildableViaCapture;
                sidebar_entry.Fake = false;

                TechnoTypeClass const* tech = Fetch_Techno_Type(Map.Column[c].Buildables[b].BuildableType,
                                                                Map.Column[c].Buildables[b].BuildableID);

                sidebar_entry.SuperWeaponType = SW_NONE;

                if (tech) {
                    sidebar_entry.Cost =
                        tech->Cost
                        * PlayerPtr->CostBias; // If this gets modified, also modify below for skirmish and multiplayer
                    sidebar_entry.PowerProvided = 0;
                    sidebar_entry.BuildTime = tech->Time_To_Build(
                        PlayerPtr->Class->House); // sidebar_entry.BuildTime = tech->Time_To_Build() / 60;
                    strncpy(sidebar_entry.AssetName, tech->IniName, CNC_OBJECT_ASSET_NAME_LENGTH);
                    TF_Faction_Cameo_Key(sidebar_entry.AssetName, PlayerPtr); // TF: Nod's cameos for TS Nod.
                } else {
                    sidebar_entry.Cost = 0;
                    sidebar_entry.AssetName[0] = 0;
                }

                SuperClass* super_weapon = nullptr;

                bool isbusy = false;

                switch (Map.Column[c].Buildables[b].BuildableType) {
                case RTTI_INFANTRYTYPE:
                    sidebar_entry.Type = INFANTRY_TYPE;
                    isbusy = (PlayerPtr->InfantryFactory != -1);
                    isbusy |= Infantry.Avail() <= 0;
                    break;

                case RTTI_UNITTYPE:
                    // TF: the dropship bay's deliveries keep their own slot, busy only while the bay builds.
                    isbusy = ((tech != NULL && TF_Bay_Order(RTTI_UNITTYPE, tech->ID)) ? PlayerPtr->DropFactory
                                                                                    : PlayerPtr->UnitFactory)
                             != -1;
                    isbusy |= Units.Avail() <= 0;
                    // TF: through the bay's delivery cooldown the Mk. II entry stays listed, marked busy.
                    isbusy |= (tech != NULL && ((UnitTypeClass const*)tech)->Type == UNIT_TSHMEC
                               && PlayerPtr->TFDropBayTimer != 0);
                    sidebar_entry.Type = UNIT_TYPE;
                    break;

                case RTTI_AIRCRAFTTYPE:
                    isbusy = (PlayerPtr->AircraftFactory != -1);
                    isbusy |= Aircraft.Avail() <= 0;
                    sidebar_entry.Type = AIRCRAFT_TYPE;
                    break;

                case RTTI_BUILDINGTYPE: {
                    isbusy = (PlayerPtr->BuildingFactory != -1);
                    isbusy |= Buildings.Avail() <= 0;
                    sidebar_entry.Type = BUILDING_TYPE;

                    const BuildingTypeClass* build_type = static_cast<const BuildingTypeClass*>(tech);
                    sidebar_entry.PowerProvided = build_type->Power - build_type->Drain;
                    sidebar_entry.Fake = build_type->IsFake;
                } break;

                case RTTI_VESSELTYPE:
                    sidebar_entry.Type = VESSEL_TYPE;
                    isbusy = (PlayerPtr->VesselFactory != -1);
                    isbusy |= Vessels.Avail() <= 0;
                    break;

                default:
                    sidebar_entry.Type = UNKNOWN;
                    break;

                case RTTI_SPECIAL:
                    Fill_Sidebar_Entry_From_Special_Weapon(
                        sidebar_entry, super_weapon, (SpecialWeaponType)Map.Column[c].Buildables[b].BuildableID);
                    TF_Apply_Special_Badge(sidebar_entry.AssetName,
                                           (SpecialWeaponType)Map.Column[c].Buildables[b].BuildableID,
                                           PlayerPtr);
                    break;
                }

                // TF: badge the cameo with the player's producing factions for its category; specials are badged above.
                if (super_weapon == nullptr && tech != NULL) {
                    RTTIType const category = Map.Column[c].Buildables[b].BuildableType;
                    int held = (category > RTTI_NONE && category < RTTI_COUNT)
                                   ? producer_masks.by_rtti[category]
                                   : 0;
                    TF_Apply_Cameo_Badge(sidebar_entry.AssetName,
                                         TF_Entry_Faction_Mask((TechnoTypeClass const*)tech), held, PlayerPtr);
                }

                if (super_weapon != nullptr) {
                    sidebar_entry.Progress = (float)super_weapon->Anim_Stage() / (float)SuperClass::ANIMATION_STAGES;
                    sidebar_entry.Completed = super_weapon->Is_Ready();
                    sidebar_entry.Constructing = super_weapon->Anim_Stage() != SuperClass::ANIMATION_STAGES;
                    sidebar_entry.ConstructionOnHold = false;
                    sidebar_entry.PlacementListLength = 0;
                    sidebar_entry.PowerProvided = 0;
                    sidebar_entry.BuildTime = super_weapon->Get_Recharge_Time();
                    // TF: a special whose every holder is powered down shows On Hold.
                    TF_Hold_Special_Entry(sidebar_entry, (SpecialWeaponType)sidebar_entry.BuildableID);
                } else {

                    int fnumber = Map.Column[c].Buildables[b].Factory;
                    FactoryClass* factory = NULL;
                    if (tech && fnumber != -1) {
                        factory = Factories.Raw_Ptr(fnumber);
                    }

                    sidebar_entry.Completed = false;
                    sidebar_entry.Constructing = false;
                    sidebar_entry.ConstructionOnHold = false;
                    sidebar_entry.Progress = 0.0f;
                    sidebar_entry.Busy = isbusy;
                    sidebar_entry.PlacementListLength = 0;

                    // TF: the launcher has no text channel to a cameo, so the bay's cooldown and the unit caps swap in
                    // the locked art (_LK) by key. An order already in production is never locked.
                    if (tech != NULL && factory == NULL
                        && TF_Delivery_Order_Refused(PlayerPtr,
                                                     Map.Column[c].Buildables[b].BuildableType,
                                                     Map.Column[c].Buildables[b].BuildableID)) {
                        snprintf(sidebar_entry.AssetName, sizeof(sidebar_entry.AssetName), "%s_LK", tech->IniName);
                    }

                    // TF: a reloading bay's units show the time left to reload as their build time.
                    if (tech != NULL && factory == NULL && sidebar_entry.Type == UNIT_TYPE
                        && TF_Is_Dropship_Delivered((UnitTypeClass const*)tech) && PlayerPtr->TFDropBayTimer != 0) {
                        sidebar_entry.BuildTime = (int)PlayerPtr->TFDropBayTimer;
                    }

                    if (factory) {
                        if (factory->Is_Building()) {
                            sidebar_entry.Constructing = true;
                            sidebar_entry.Progress = (float)factory->Completion() / (float)FactoryClass::STEP_COUNT;
                            sidebar_entry.Completed = factory->Has_Completed();
                        } else {
                            sidebar_entry.Completed = factory->Has_Completed();

                            if (!sidebar_entry.Completed) {
                                sidebar_entry.ConstructionOnHold = true;
                                sidebar_entry.Progress = (float)factory->Completion() / (float)FactoryClass::STEP_COUNT;
                            }

                            if (sidebar_entry.Completed && sidebar_entry.Type == BUILDING_TYPE) {
                                if (tech) {
                                    BuildingTypeClass* building_type = (BuildingTypeClass*)tech;
                                    short const* occupy_list = building_type->Occupy_List(true);
                                    // TF: the placement ghost is the ground rows only: headroom rows are
                                    // dropped and the rest re-based on the ghost's top row.
                                    int ghost_shift = building_type->Placement_Ghost_Rows_Above() * MAP_CELL_W;
                                    if (occupy_list) {
                                        while (*occupy_list != REFRESH_EOL
                                               && sidebar_entry.PlacementListLength < MAX_OCCUPY_CELLS) {
                                            if (*occupy_list >= ghost_shift) {
                                                // TF: the launcher decodes offsets on a 128-wide grid.
                                                sidebar_entry.PlacementList[sidebar_entry.PlacementListLength] =
                                                    TF_Megamap_Launcher_Offset(*occupy_list - ghost_shift);
                                                sidebar_entry.PlacementListLength++;
                                            }
                                            occupy_list++;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

    } else {

        if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {

            SidebarGlyphxClass* context_sidebar = DLLExportClass::Get_Current_Context_Sidebar();

            /*
            ** Get each sidebar column
            */
            for (int c = 0; c < 2; c++) {

                sidebar->EntryCount[c] = context_sidebar->Column[c].BuildableCount;

                // TF: each player's strips go out in the order that player chose (TF_Sidebar_Order).
                int order[SidebarGlyphxClass::StripClass::MAX_BUILDABLES];
                TF_Sidebar_Order(context_sidebar->Column[c], PlayerPtr->Class->House, order);

                /*
                ** Each production slot in the column
                */
                for (int slot = 0; slot < context_sidebar->Column[c].BuildableCount; slot++) {
                    int const b = order[slot];

                    CNCSidebarEntryStruct& sidebar_entry = sidebar->Entries[entry_index++];
                    if ((entry_index + 1) * sizeof(CNCSidebarEntryStruct) + memory_needed > buffer_size) {
                        return false;
                    }

                    memset(&sidebar_entry, 0, sizeof(sidebar_entry));

                    sidebar_entry.AssetName[0] = 0;
                    sidebar_entry.Type = UNKNOWN;
                    sidebar_entry.BuildableID = context_sidebar->Column[c].Buildables[b].BuildableID;
                    sidebar_entry.BuildableType = context_sidebar->Column[c].Buildables[b].BuildableType;
                    sidebar_entry.BuildableViaCapture = context_sidebar->Column[c].Buildables[b].BuildableViaCapture;
                    sidebar_entry.Fake = false;

                    TechnoTypeClass const* tech =
                        Fetch_Techno_Type(context_sidebar->Column[c].Buildables[b].BuildableType,
                                          context_sidebar->Column[c].Buildables[b].BuildableID);

                    sidebar_entry.SuperWeaponType = SW_NONE;

                    if (tech) {

                        // Updated to apply and difficulty abd/or faction price modifier; See
                        // https://jaas.ea.com/browse/TDRA-6864 If this gets modified, also modify above for
                        // non-skirmish / non-multiplayer
                        //
                        // sidebar_entry.Cost = tech->Cost;
                        sidebar_entry.Cost = tech->Cost * PlayerPtr->CostBias;

                        sidebar_entry.PowerProvided = 0;
                        sidebar_entry.BuildTime = tech->Time_To_Build(
                            PlayerPtr->Class->House); // sidebar_entry.BuildTime = tech->Time_To_Build() / 60;
                        strncpy(sidebar_entry.AssetName, tech->IniName, CNC_OBJECT_ASSET_NAME_LENGTH);
                        TF_Faction_Cameo_Key(sidebar_entry.AssetName, PlayerPtr); // TF: Nod's cameos for TS Nod.
                    } else {
                        sidebar_entry.Cost = 0;
                        sidebar_entry.AssetName[0] = 0;
                    }

                    SuperClass* super_weapon = nullptr;
                    bool isbusy = false;

                    switch (context_sidebar->Column[c].Buildables[b].BuildableType) {
                    case RTTI_INFANTRYTYPE:
                        sidebar_entry.Type = INFANTRY_TYPE;
                        isbusy = (PlayerPtr->InfantryFactory != -1);
                        isbusy |= Infantry.Avail() <= 0;
                        break;

                    case RTTI_UNITTYPE:
                        // TF: the dropship bay's deliveries keep their own slot, as on the single-player path.
                        isbusy = ((tech != NULL && TF_Bay_Order(RTTI_UNITTYPE, tech->ID)) ? PlayerPtr->DropFactory
                                                                                        : PlayerPtr->UnitFactory)
                                 != -1;
                        isbusy |= Units.Avail() <= 0;
                        // TF: the Mk. II entry is busy through the bay's cooldown, as on the single-player path.
                        isbusy |= (tech != NULL && ((UnitTypeClass const*)tech)->Type == UNIT_TSHMEC
                                   && PlayerPtr->TFDropBayTimer != 0);
                        sidebar_entry.Type = UNIT_TYPE;
                        break;

                    case RTTI_AIRCRAFTTYPE:
                        isbusy = (PlayerPtr->AircraftFactory != -1);
                        isbusy |= Aircraft.Avail() <= 0;
                        sidebar_entry.Type = AIRCRAFT_TYPE;
                        break;

                    case RTTI_BUILDINGTYPE: {
                        isbusy = (PlayerPtr->BuildingFactory != -1);
                        isbusy |= Buildings.Avail() <= 0;
                        sidebar_entry.Type = BUILDING_TYPE;

                        const BuildingTypeClass* build_type = static_cast<const BuildingTypeClass*>(tech);
                        sidebar_entry.PowerProvided = build_type->Power - build_type->Drain;
                        sidebar_entry.Fake = build_type->IsFake;
                        break;
                    }

                    case RTTI_VESSELTYPE:
                        isbusy = (PlayerPtr->VesselFactory != -1);
                        isbusy |= Vessels.Avail() <= 0;
                        sidebar_entry.Type = VESSEL_TYPE;
                        break;

                    default:
                        sidebar_entry.Type = UNKNOWN;
                        break;

                    case RTTI_SPECIAL:
                        Fill_Sidebar_Entry_From_Special_Weapon(
                            sidebar_entry, super_weapon, (SpecialWeaponType)sidebar_entry.BuildableID);
                        TF_Apply_Special_Badge(
                            sidebar_entry.AssetName, (SpecialWeaponType)sidebar_entry.BuildableID, PlayerPtr);
                        break;
                    }

                    // TF: the cameo badge, as on the single-player path.
                    if (super_weapon == nullptr && tech != NULL) {
                        RTTIType const category = context_sidebar->Column[c].Buildables[b].BuildableType;
                        int held = (category > RTTI_NONE && category < RTTI_COUNT)
                                       ? producer_masks.by_rtti[category]
                                       : 0;
                        TF_Apply_Cameo_Badge(sidebar_entry.AssetName,
                                             TF_Entry_Faction_Mask((TechnoTypeClass const*)tech), held, PlayerPtr);
                    }

                    if (super_weapon != nullptr) {
                        sidebar_entry.Progress =
                            (float)super_weapon->Anim_Stage() / (float)SuperClass::ANIMATION_STAGES;
                        sidebar_entry.Completed = super_weapon->Is_Ready();
                        sidebar_entry.Constructing = super_weapon->Anim_Stage() != SuperClass::ANIMATION_STAGES;
                        sidebar_entry.ConstructionOnHold = false;
                        sidebar_entry.PlacementListLength = 0;
                        sidebar_entry.PowerProvided = 0;
                        sidebar_entry.BuildTime = super_weapon->Get_Recharge_Time();
                        // TF: a special whose every holder is powered down shows On Hold.
                        TF_Hold_Special_Entry(sidebar_entry, (SpecialWeaponType)sidebar_entry.BuildableID);
                    } else {

                        int fnumber = context_sidebar->Column[c].Buildables[b].Factory;
                        FactoryClass* factory = NULL;
                        if (tech && fnumber != -1) {
                            factory = Factories.Raw_Ptr(fnumber);
                        }

                        sidebar_entry.Completed = false;
                        sidebar_entry.Constructing = false;
                        sidebar_entry.ConstructionOnHold = false;
                        sidebar_entry.Progress = 0.0f;
                        sidebar_entry.Busy = isbusy;
                        sidebar_entry.PlacementListLength = 0;

                        // TF: the locked cameo keys, as on the single-player path.
                        if (tech != NULL && factory == NULL
                            && TF_Delivery_Order_Refused(PlayerPtr,
                                                         context_sidebar->Column[c].Buildables[b].BuildableType,
                                                         context_sidebar->Column[c].Buildables[b].BuildableID)) {
                            snprintf(sidebar_entry.AssetName, sizeof(sidebar_entry.AssetName), "%s_LK", tech->IniName);
                        }

                        if (tech != NULL && factory == NULL && sidebar_entry.Type == UNIT_TYPE
                            && TF_Is_Dropship_Delivered((UnitTypeClass const*)tech) && PlayerPtr->TFDropBayTimer != 0) {
                            sidebar_entry.BuildTime = (int)PlayerPtr->TFDropBayTimer;
                        }

                        if (factory) {
                            if (factory->Is_Building()) {
                                sidebar_entry.Constructing = true;
                                sidebar_entry.Progress = (float)factory->Completion() / (float)FactoryClass::STEP_COUNT;
                                sidebar_entry.Completed = factory->Has_Completed();
                            } else {
                                sidebar_entry.Completed = factory->Has_Completed();

                                if (!sidebar_entry.Completed) {
                                    sidebar_entry.ConstructionOnHold = true;
                                    sidebar_entry.Progress =
                                        (float)factory->Completion() / (float)FactoryClass::STEP_COUNT;
                                }

                                if (sidebar_entry.Completed && sidebar_entry.Type == BUILDING_TYPE) {
                                    if (tech) {
                                        BuildingTypeClass* building_type = (BuildingTypeClass*)tech;
                                        short const* occupy_list = building_type->Occupy_List(true);
                                        // TF: the placement ghost is the ground rows only: headroom rows
                                        // are dropped and the rest re-based on the ghost's top row.
                                        int ghost_shift = building_type->Placement_Ghost_Rows_Above() * MAP_CELL_W;
                                        if (occupy_list) {
                                            while (*occupy_list != REFRESH_EOL
                                                   && sidebar_entry.PlacementListLength < MAX_OCCUPY_CELLS) {
                                                if (*occupy_list >= ghost_shift) {
                                                    // TF: the launcher decodes offsets on a 128-wide grid.
                                                    sidebar_entry.PlacementList[sidebar_entry.PlacementListLength] =
                                                        TF_Megamap_Launcher_Offset(*occupy_list - ghost_shift);
                                                    sidebar_entry.PlacementListLength++;
                                                }
                                                occupy_list++;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return true;
}

void DLLExportClass::Convert_Action_Type(ActionType type,
                                         ObjectClass* object,
                                         TARGET target,
                                         DllActionTypeEnum& dll_type)
{
    switch (type) {
    case ACTION_NONE:
    default:
        dll_type = DAT_NONE;
        break;
    case ACTION_ATTACKMOVE: // Attack-move (CFE port) -- maps to the move cursor
    case ACTION_MOVE:
        dll_type = DAT_MOVE;
        break;
    case ACTION_NOMOVE:
        dll_type = DAT_NOMOVE;
        break;
    case ACTION_ENTER:
        dll_type = DAT_ENTER;
        break;
    case ACTION_SELF:
        dll_type = DAT_SELF;
        break;
    case ACTION_ATTACK:
        // TF: a garrison's attack action is only offered in its soldiers' reach.
        if (Target_Legal(target) && (object != NULL) && object->Is_Techno()
            && (((TechnoClass*)object)->In_Range(target, 0) || TF_Garrison_Armed(object))) {
            dll_type = DAT_ATTACK;
        } else {
            dll_type = DAT_ATTACK_OUT_OF_RANGE;
        }
        break;
    case ACTION_GUARD_AREA:
        dll_type = DAT_GUARD;
        break;
    case ACTION_HARVEST:
        dll_type = DAT_ATTACK;
        break;
    case ACTION_SELECT:
    case ACTION_TOGGLE_SELECT:
        dll_type = DAT_SELECT;
        break;
    case ACTION_CAPTURE:
        dll_type = DAT_CAPTURE;
        break;
    case ACTION_DAMAGE:
        dll_type = DAT_DAMAGE;
        break;
    case ACTION_SABOTAGE:
        dll_type = DAT_SABOTAGE;
        break;
    case ACTION_HEAL:
        dll_type = DAT_HEAL;
        break;
    case ACTION_TOGGLE_PRIMARY:
        dll_type = DAT_TOGGLE_PRIMARY;
        break;
    case ACTION_NO_DEPLOY:
        dll_type = DAT_CANT_DEPLOY;
        break;
    case ACTION_GREPAIR:
        dll_type = DAT_REPAIR;
        break;
    case ACTION_NO_GREPAIR:
        dll_type = DAT_CANT_REPAIR;
        break;
    }
}

void DLLExportClass::Convert_Special_Weapon_Type(SpecialWeaponType weapon_type,
                                                 DllSuperweaponTypeEnum& dll_weapon_type,
                                                 char* weapon_name)
{
    switch (weapon_type) {
    case SPC_SONAR_PULSE:
        dll_weapon_type = SW_SONAR_PULSE;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_SonarPulse", 16);
        }
        break;
    case SPC_NUCLEAR_BOMB:
        dll_weapon_type = SW_NUKE;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_Nuke", 16);
        }
        break;
    case SPC_CHRONOSPHERE:
        dll_weapon_type = SW_CHRONOSPHERE;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_Chrono", 16);
        }
        break;
    case SPC_PARA_BOMB:
        dll_weapon_type = SW_PARA_BOMB;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_ParaBomb", 16);
        }
        break;
    case SPC_PARA_INFANTRY:
        dll_weapon_type = SW_PARA_INFANTRY;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_ParaInfantry", 16);
        }
        break;
    case SPC_SPY_MISSION:
        dll_weapon_type = SW_SPY_MISSION;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_SpyMission", 16);
        }
        break;
    case SPC_IRON_CURTAIN:
        dll_weapon_type = SW_IRON_CURTAIN;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_IronCurtain", 16);
        }
        break;
    case SPC_GPS:
        dll_weapon_type = SW_GPS;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_GPS", 16);
        }
        break;
    case SPC_CHRONO2:
        dll_weapon_type = SW_CHRONOSPHERE_DESTINATION;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_Chrono2", 16);
        }
        break;
    case SPC_TD_ION_CANNON:
        // TF: the GDI Ion Cannon uses the launcher's TD-side Ion Cannon cameo and targeting cursor.
        dll_weapon_type = SW_ION_CANNON;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_IonCannon", 16);
        }
        break;
    case SPC_TS_ION_CANNON:
        // TF: the TS Ion Cannon uses the same Ion Cannon plumbing; "SW_TSIon" names its own cameo entry.
        dll_weapon_type = SW_ION_CANNON;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TSIon", 16);
        }
        break;
    case SPC_TS_FIRESTORM:
        // TF: the Firestorm Defense takes an Ion Cannon slot in the tab and turns on or off with one click on
        // its cameo; "SW_TSFire" names its own cameo entry.
        dll_weapon_type = SW_ION_CANNON;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TSFire", 16);
        }
        break;
    case SPC_TS_EMP:
        // TF: the EMP Cannon's pulse uses the spy plane's cell targeting, keeping the plain crosshair while the
        // Ion Cannons get theirs; "SW_TSEmp" names its own cameo entry.
        dll_weapon_type = SW_SPY_MISSION;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TSEmp", 16);
        }
        break;
    case SPC_TS_DROPPODS:
        // TF: TS drop pods use the paratroopers' plumbing; "SW_TSPods" names their own cameo entry.
        dll_weapon_type = SW_PARA_INFANTRY;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TSPods", 16);
        }
        break;
    case SPC_TS_HUNTSEEK:
        // TF: the Hunter Seeker takes a Sonar Pulse slot; the sonar ping keys on SPC_SONAR_PULSE, so it stays silent.
        // A player launches it with one click on its cameo, and a computer house launches it once charged.
        dll_weapon_type = SW_SONAR_PULSE;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TSHunt", 16);
        }
        break;
    case SPC_TS_MULTIMISSILE:
        // TF: the Multi-Missile uses the nuke's targeting; "SW_TSMulti" names its own cameo entry.
        dll_weapon_type = SW_NUKE;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TSMulti", 16);
        }
        break;
    case SPC_TD_NUKE:
        // TF: the Nod Nuclear Strike uses the nuke's plumbing; "SW_TDNuke" names its own cameo entry, so its
        // tooltip reads Nuclear Strike rather than the Soviet Atomic Bomb.
        dll_weapon_type = SW_NUKE;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TDNuke", 16);
        }
        break;
    case SPC_TD_PARA_INFANTRY:
        // TF: Nod paratroopers use the paratroopers' plumbing; "SW_TDParaInf" names their Nod cameo entry.
        dll_weapon_type = SW_PARA_INFANTRY;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TDParaInf", 16);
        }
        break;
    case SPC_TD_SPY_MISSION:
        // TF: the Nod recon flight uses the spy plane's plumbing; "SW_TDSpyPlane" names its Nod cameo entry.
        dll_weapon_type = SW_SPY_MISSION;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TDSpyPlane", 16);
        }
        break;
    case SPC_TD_AIR_STRIKE:
        // TF: the TD Airstrike uses the parabomb's cell targeting; "SW_TDAirStrike" names its cameo entry.
        dll_weapon_type = SW_PARA_BOMB;
        if (weapon_name != NULL) {
            strncpy(weapon_name, "SW_TDAirStrike", 16);
        }
        break;
    case SPC_TS_GDI_SCAN:
    case SPC_TS_NOD_SCAN:
        // TF: the TS Radar Scans use the spy plane's targeting; "SW_TSScan" and "SW_TSNScan" name their cameos.
        dll_weapon_type = SW_SPY_MISSION;
        if (weapon_name != NULL) {
            strncpy(weapon_name, weapon_type == SPC_TS_GDI_SCAN ? "SW_TSScan" : "SW_TSNScan", 16);
        }
        break;
    default:
        dll_weapon_type = SW_UNKNOWN;
        if (weapon_name != NULL) {
            weapon_name[0] = '\0';
        }
        break;
    }
}

void DLLExportClass::Fill_Sidebar_Entry_From_Special_Weapon(CNCSidebarEntryStruct& sidebar_entry_out,
                                                            SuperClass*& super_weapon_out,
                                                            SpecialWeaponType weapon_type)
{
    sidebar_entry_out.Type = SPECIAL;

    switch (weapon_type) {
    case SPC_SONAR_PULSE:
    case SPC_NUCLEAR_BOMB:
    case SPC_CHRONOSPHERE:
    case SPC_PARA_BOMB:
    case SPC_PARA_INFANTRY:
    case SPC_SPY_MISSION:
    case SPC_IRON_CURTAIN:
    case SPC_GPS:
    case SPC_CHRONO2:
    case SPC_TD_ION_CANNON:
    case SPC_TD_NUKE:
    case SPC_TD_PARA_INFANTRY:
    case SPC_TD_SPY_MISSION:
    case SPC_TS_ION_CANNON:
    case SPC_TS_DROPPODS:
    case SPC_TS_HUNTSEEK:
    case SPC_TS_EMP:
    case SPC_TS_FIRESTORM:
    case SPC_TS_MULTIMISSILE:
    case SPC_TS_GDI_SCAN:
    case SPC_TS_NOD_SCAN:
    case SPC_TD_AIR_STRIKE:
        Convert_Special_Weapon_Type(weapon_type, sidebar_entry_out.SuperWeaponType, sidebar_entry_out.AssetName);
        break;
    default:
        sidebar_entry_out.SuperWeaponType = SW_UNKNOWN;
        sidebar_entry_out.Type = UNKNOWN;
        super_weapon_out = nullptr;
        return;
    }

    super_weapon_out = &(PlayerPtr->SuperWeapon[weapon_type]);
}

static const int _map_width_shift_bits = 8; // TF: log2 of MAP_CELL_W

void DLLExportClass::Calculate_Placement_Distances(BuildingTypeClass* placement_type, unsigned char* placement_distance)
{
    int map_cell_x = Map.MapCellX;
    int map_cell_y = Map.MapCellY;
    int map_cell_width = Map.MapCellWidth;
    int map_cell_height = Map.MapCellHeight;

    if (map_cell_x > 0) {
        map_cell_x--;
        map_cell_width++;
    }

    if (map_cell_width < MAP_MAX_CELL_WIDTH) {
        map_cell_width++;
    }

    if (map_cell_y > 0) {
        map_cell_y--;
        map_cell_height++;
    }

    if (map_cell_height < MAP_MAX_CELL_WIDTH) {
        map_cell_height++;
    }

    static const FacingType _scan_facings[] = {FACING_E, FACING_S, FACING_W, FACING_N};

    memset(placement_distance, 255U, MAP_CELL_TOTAL);
    for (int y = 0; y < map_cell_height; y++) {
        for (int x = 0; x < map_cell_width; x++) {
            CELL cell = (CELL)map_cell_x + x + ((map_cell_y + y) << _map_width_shift_bits);
            BuildingClass* base = (BuildingClass*)Map[cell].Cell_Find_Object(RTTI_BUILDING);
            if (base == NULL) {
                /*
                **	TSPROC's open cells (the north row under the stacks, the dock
                **	pad, the east column, the lane's mouth and the plate) carry no
                **	building object but ARE part of its 4x3 footprint -- seed them
                **	too, or placement reach ends a square short. Offsets run from
                **	the open cell back to the centre (= the dock pad, so the pad's
                **	own offset is 0 -- counted loop).
                */
                static short const _ts_holes[] = {0,
                                                  1,
                                                  MAP_CELL_W,
                                                  MAP_CELL_W + 1,
                                                  -2 - MAP_CELL_W,
                                                  -1 - MAP_CELL_W,
                                                  0 - MAP_CELL_W,
                                                  1 - MAP_CELL_W};
                for (int h = 0; h < (int)(sizeof(_ts_holes) / sizeof(_ts_holes[0])); h++) {
                    CELL c2 = (CELL)(cell - _ts_holes[h]);
                    /*
                    **	c2 (the would-be pad) is an occupy hole -- resolve the
                    **	building via the occupied cell west of it (as
                    **	Is_TS_Apron_Cell does).
                    */
                    CELL b2cell = (CELL)(c2 - 1);
                    if (!Map.In_Radar(c2) || !Map.In_Radar(b2cell)) {
                        continue;
                    }
                    BuildingClass* b2 = (BuildingClass*)Map[b2cell].Cell_Find_Object(RTTI_BUILDING);
                    if (b2 != NULL && *b2 == STRUCT_TSPROC && Coord_Cell(b2->Center_Coord()) == c2) {
                        base = b2;
                        break;
                    }
                }
            }
            // TF: the TS War Factory's concrete row is in its plot but holds no building; it reaches as the hall
            // does. The deployed Mobile War Factory gives no reach (BaseNormal=no).
            if (base == NULL && Map.In_Radar((CELL)(cell - MAP_CELL_W))) {
                BuildingClass* hall = (BuildingClass*)Map[(CELL)(cell - MAP_CELL_W)].Cell_Find_Object(RTTI_BUILDING);
                if (hall != NULL && (*hall == STRUCT_TSWEAP || *hall == STRUCT_TSNWEAP)) {
                    base = hall;
                }
            }
            // TF: Firestorm Wall Sections also reach out from the player's own sections, as walls reach from
            // walls; nothing else may use a section for its reach.
            bool section_chain = (placement_type->Type == STRUCT_TSFSDF && base != NULL && *base == STRUCT_TSFSDF
                                  && base->House->Class->House == PlayerPtr->Class->House);
            if ((base && base->House->Class->House == PlayerPtr->Class->House && base->Class->IsBase)
                || section_chain
                || ((placement_type->IsWall
                     || ((Map[cell].Smudge != SMUDGE_NONE) && SmudgeTypeClass::As_Reference(Map[cell].Smudge).IsBib))
                    && Map[cell].Owner == PlayerPtr->Class->House)) {
                placement_distance[cell] = 0U;
                CELL startcell = cell;
                for (unsigned char distance = 1U; distance <= (placement_type->Adjacent + 1U); distance++) {
                    startcell = Adjacent_Cell(startcell, FACING_NW);
                    CELL scancell = startcell;
                    for (int i = 0; i < ARRAY_SIZE(_scan_facings); i++) {
                        CELL nextcell = scancell;
                        for (unsigned char scan = 0U; scan <= (distance * 2U); scan++) {
                            scancell = nextcell;
                            if (Map.In_Radar(scancell)) {
                                placement_distance[scancell] = min(placement_distance[scancell], distance);
                            }
                            nextcell = Adjacent_Cell(scancell, _scan_facings[i]);
                        }
                    }
                }
            }
        }
    }
}

void Recalculate_Placement_Distances()
{
    DLLExportClass::Recalculate_Placement_Distances();
}

void DLLExportClass::Recalculate_Placement_Distances()
{
    if (PlacementType[CurrentLocalPlayerIndex] != NULL) {
        Calculate_Placement_Distances(PlacementType[CurrentLocalPlayerIndex],
                                      PlacementDistance[CurrentLocalPlayerIndex]);
    }
}

/**************************************************************************************************
 * DLLExportClass::Get_Placement_State -- Get a snapshot of legal validity of placing a structure on all map cells
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/4/2019 3:11PM - ST
 **************************************************************************************************/
bool DLLExportClass::Get_Placement_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    if (PlacementType[CurrentLocalPlayerIndex] == NULL) {
        return false;
    }

    CNCPlacementInfoStruct* placement_info = (CNCPlacementInfoStruct*)buffer_in;

    unsigned int memory_needed =
        sizeof(*placement_info); // Base amount needed. Will need more depending on how many entries there are

    int map_cell_x = Map.MapCellX;
    int map_cell_y = Map.MapCellY;
    int map_cell_width = Map.MapCellWidth;
    int map_cell_height = Map.MapCellHeight;

    if (map_cell_x > 0) {
        map_cell_x--;
        map_cell_width++;
    }

    if (map_cell_width < MAP_MAX_CELL_WIDTH) {
        map_cell_width++;
    }

    if (map_cell_y > 0) {
        map_cell_y--;
        map_cell_height++;
    }

    if (map_cell_height < MAP_MAX_CELL_WIDTH) {
        map_cell_height++;
    }

    memory_needed += map_cell_width * map_cell_height * sizeof(CNCPlacementCellInfoStruct);

    if (memory_needed + 128 >= buffer_size) {
        return false;
    }

    placement_info->Count = map_cell_width * map_cell_height;

    int index = 0;
    for (int y = 0; y < map_cell_height; y++) {
        for (int x = 0; x < map_cell_width; x++) {

            CELL cell = (CELL)map_cell_x + x + ((map_cell_y + y) << _map_width_shift_bits);

            bool pass = Passes_Proximity_Check(
                cell, PlacementType[CurrentLocalPlayerIndex], PlacementDistance[CurrentLocalPlayerIndex]);

            CellClass* cellptr = &Map[cell];
            bool clear = cellptr->Is_Clear_To_Build(PlacementType[CurrentLocalPlayerIndex]->Speed)
                         || cellptr->Takes_Building_On_Wall(PlacementType[CurrentLocalPlayerIndex]);

            // TF: an addon plug places onto a host building, so the clear-ground test is inverted: legal exactly
            // on the cells of a host the player can still upgrade.
            if (PlacementType[CurrentLocalPlayerIndex]->PowersUpBuilding != STRUCT_NONE) {
                BuildingClass* host = cellptr->Cell_Building();
                bool upgradable =
                    (host != NULL && host->Can_Upgrade(PlacementType[CurrentLocalPlayerIndex], PlayerPtr));
                pass = upgradable;
                clear = upgradable;
            }

            CNCPlacementCellInfoStruct& placement_cell_info = placement_info->CellInfo[index++];
            placement_cell_info.PassesProximityCheck = pass;
            placement_cell_info.GenerallyClear = clear;
        }
    }

    Map.ZoneOffset = 0;

    return true;
}

bool DLLExportClass::Passes_Proximity_Check(CELL cell_in,
                                            BuildingTypeClass* placement_type,
                                            unsigned char* placement_distance)
{

    /*
    **	Scan through all cells that the building foundation would cover. If any adjacent
    **	cells to these are of friendly persuasion, then consider the proximity check to
    **	have been a success.
    */
    // TF: cell_in is the ghost's top-left. A tall building's headroom rows above the ghost are skipped, so
    // reach is measured from the ground the player sees.
    int headroom = placement_type->Placement_Ghost_Rows_Above() * MAP_CELL_W;
    short const* occupy_list = placement_type->Occupy_List(true);

    // TF: a component tower or gate placed onto wall segments is in reach on the player's own walls, never
    // on anyone else's.
    bool own_wall = false;
    for (short const* w = occupy_list; *w != REFRESH_EOL; w++) {
        if (*w < headroom) {
            continue;
        }
        CELL wcell = cell_in + *w - headroom;
        if (Map.In_Radar(wcell) && Map[wcell].Takes_Building_On_Wall(placement_type)) {
            if (Map[wcell].Owner != PlayerPtr->Class->House) {
                return (false);
            }
            own_wall = true;
        }
    }
    if (own_wall) {
        return (true);
    }

    while (*occupy_list != REFRESH_EOL) {

        int offset = *occupy_list++;
        if (offset < headroom) {
            continue;
        }
        CELL center_cell = cell_in + offset - headroom;

        if (!Map.In_Radar(center_cell)) {
            return false;
        }

        if (placement_distance[center_cell] <= (placement_type->Adjacent + 1)) {
            return true;
        }
    }

    return false;
}

/**************************************************************************************************
 * DLLExportClass::Start_Construction -- Start sidebar construction
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 1/29/2019 11:37AM - ST
 **************************************************************************************************/
bool DLLExportClass::Start_Construction(uint64 player_id, int buildable_type, int buildable_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    if (GAME_TO_PLAY == GAME_NORMAL) {
        return Construction_Action(SIDEBAR_REQUEST_START_CONSTRUCTION, player_id, buildable_type, buildable_id);
    }
    return MP_Construction_Action(SIDEBAR_REQUEST_START_CONSTRUCTION, player_id, buildable_type, buildable_id);
}

/**************************************************************************************************
 * DLLExportClass::Hold_Construction -- Pause sidebar construction
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 6/12/2019 JAS
 **************************************************************************************************/
bool DLLExportClass::Hold_Construction(uint64 player_id, int buildable_type, int buildable_id)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    if (GAME_TO_PLAY == GAME_NORMAL) {
        return Construction_Action(SIDEBAR_REQUEST_HOLD_CONSTRUCTION, player_id, buildable_type, buildable_id);
    }
    return MP_Construction_Action(SIDEBAR_REQUEST_HOLD_CONSTRUCTION, player_id, buildable_type, buildable_id);
}

/**************************************************************************************************
 * DLLExportClass::Cancel_Construction -- Stop sidebar construction
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 6/12/2019 JAS
 **************************************************************************************************/
bool DLLExportClass::Cancel_Construction(uint64 player_id, int buildable_type, int buildable_id)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    return Cancel_Placement(player_id, buildable_type, buildable_id)
           && ((GAME_TO_PLAY == GAME_NORMAL)
                   ? Construction_Action(SIDEBAR_REQUEST_CANCEL_CONSTRUCTION, player_id, buildable_type, buildable_id)
                   : MP_Construction_Action(
                       SIDEBAR_REQUEST_CANCEL_CONSTRUCTION, player_id, buildable_type, buildable_id));
}

/**************************************************************************************************
 * DLLExportClass::Construction_Action -- Reproduce actions on the sidebar
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 1/29/2019 11:37AM - ST
 **************************************************************************************************/
bool DLLExportClass::Construction_Action(SidebarRequestEnum construction_action,
                                         uint64 player_id,
                                         int buildable_type,
                                         int buildable_id)
{

    /*
    **
    ** Based on SidebarClass::StripClass::SelectClass::Action
    **
    ** Most of this code is validating that the game is in the correct state to be able to act on a sidebar icon
    **
    */

    for (int c = 0; c < 2; c++) {

        /*
        ** Each production slot in the column
        */
        for (int b = 0; b < Map.Column[c].BuildableCount; b++) {
            if (Map.Column[c].Buildables[b].BuildableID == buildable_id) {
                if (Map.Column[c].Buildables[b].BuildableType == buildable_type) {

                    int fnumber = Map.Column[c].Buildables[b].Factory;
                    int spc = 0;
                    ObjectTypeClass const* choice = NULL;

                    if (buildable_type != RTTI_SPECIAL) {
                        choice = Fetch_Techno_Type((RTTIType)buildable_type, buildable_id);
                    } else {
                        spc = buildable_id;
                    }

                    FactoryClass* factory = PlayerPtr->Fetch_Factory((RTTIType)buildable_type, TF_Bay_Order((RTTIType)buildable_type, buildable_id));
                    if (fnumber != -1) {
                        factory = Factories.Raw_Ptr(fnumber);
                    }

                    if (spc == 0 && choice) {
                        if (fnumber == -1 && factory != NULL) {
                            return (false);
                        }

                        if (factory) {

                            switch (construction_action) {
                            case SIDEBAR_REQUEST_CANCEL_CONSTRUCTION:
                                On_Speech(PlayerPtr, VOX_CANCELED); // Speak(VOX_CANCELED);
                                OutList.Add(EventClass(EventClass::ABANDON, (RTTIType)buildable_type, buildable_id));
                                break;
                            case SIDEBAR_REQUEST_HOLD_CONSTRUCTION:
                                if (factory->Is_Building()) {
                                    On_Speech(PlayerPtr, VOX_SUSPENDED); // Speak(VOX_SUSPENDED);
                                    OutList.Add(
                                        EventClass(EventClass::SUSPEND, (RTTIType)buildable_type, buildable_id));
                                }
                                break;

                            default:
                                /*
                                **	If this object is currently being built, then give a scold sound and text and then
                                **	bail.
                                */
                                if (factory->Is_Building()) {
                                    On_Speech(PlayerPtr, VOX_NO_FACTORY); // Speak(VOX_NO_FACTORY); // "Cannot Comply"
                                    return false;
                                } else {

                                    /*
                                    **	If production has completed, then attempt to have the object exit
                                    **	the factory or go into placement mode.
                                    */
                                    if (factory->Has_Completed()) {

                                        TechnoClass* pending = factory->Get_Object();
                                        if (!pending && factory->Get_Special_Item()) {
                                            // TO_DO
                                            // Map.IsTargettingMode = true;
                                        } else {

                                            BuildingClass* builder = pending->Who_Can_Build_Me(false, false);
                                            if (!builder) {
                                                OutList.Add(EventClass(
                                                    EventClass::ABANDON, (RTTIType)buildable_type, buildable_id));
                                                On_Speech(PlayerPtr,
                                                          VOX_NO_FACTORY); // Speak(VOX_NO_FACTORY); // "Cannot Comply"
                                            } else {

                                                /*
                                                **	If the completed object is a building, then change the
                                                **	game state into building placement mode. This fact is
                                                **	not transmitted to any linked computers until the moment
                                                **	the building is actually placed down.
                                                */
                                                if (pending->What_Am_I() == RTTI_BUILDING) {
                                                    if (construction_action == SIDEBAR_REQUEST_START_PLACEMENT) {
                                                        PlayerPtr->Manual_Place(builder, (BuildingClass*)pending);
                                                    }
                                                } else {

                                                    /*
                                                    **	For objects that can leave the factory under their own
                                                    **	power, queue this event and process through normal house
                                                    **	production channels.
                                                    */
                                                    // OutList.Add(EventClass(EventClass::PLACE, otype, -1));
                                                }
                                            }
                                        }

                                    } else {

                                        /*
                                        **	The factory must have been in a suspended state. Resume construction
                                        **	normally.
                                        */
                                        if (construction_action == SIDEBAR_REQUEST_START_CONSTRUCTION) {
                                            if ((RTTIType)buildable_type == RTTI_INFANTRYTYPE) {
                                                On_Speech(PlayerPtr, VOX_TRAINING); // Speak(VOX_TRAINING);
                                            } else {
                                                On_Speech(PlayerPtr, VOX_BUILDING); // Speak(VOX_BUILDING);
                                            }
                                            OutList.Add(EventClass(
                                                EventClass::PRODUCE, (RTTIType)buildable_type, buildable_id));
                                            return true;
                                        }
                                    }
                                }
                            }
                        } else {

                            switch (construction_action) {
                            case SIDEBAR_REQUEST_CANCEL_CONSTRUCTION:
                            case SIDEBAR_REQUEST_HOLD_CONSTRUCTION:
                                break;

                            default:
                                // TF: an order Begin_Production will refuse (bay reloading, or the Mk. II,
                                // Ghost Stalker, Mobile War Factory or Upgrade Center cap) gets a scold, not "Building".
                                if (TF_Delivery_Order_Refused(
                                        PlayerPtr, (RTTIType)buildable_type, buildable_id)) {
                                    On_Speech(PlayerPtr, VOX_NO_FACTORY); // "Cannot comply"
                                    return false;
                                }

                                /*
                                **	If this side strip is already busy with production, then ignore the
                                **	input and announce this fact.
                                */
                                if ((RTTIType)buildable_type == RTTI_INFANTRYTYPE) {
                                    On_Speech(PlayerPtr, VOX_TRAINING); // Speak(VOX_TRAINING);
                                } else {
                                    On_Speech(PlayerPtr, VOX_BUILDING); // Speak(VOX_BUILDING);
                                }
                                OutList.Add(EventClass(EventClass::PRODUCE, (RTTIType)buildable_type, buildable_id));

                                /*
                                ** Execute immediately so we get the sidebar feedback
                                */
                                Queue_AI();

                                return true;
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

/**************************************************************************************************
 * DLLExportClass::MP_Construction_Action -- Reproduce actions on the sidebar
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 3/26/2019 1:02PM - ST
 **************************************************************************************************/
bool DLLExportClass::MP_Construction_Action(SidebarRequestEnum construction_action,
                                            uint64 player_id,
                                            int buildable_type,
                                            int buildable_id)
{

    /*
    **
    ** Based on SidebarClass::StripClass::SelectClass::Action
    **
    ** Most of this code is validating that the game is in the correct state to be able to act on a sidebar icon
    **
    */

    SidebarGlyphxClass* context_sidebar = DLLExportClass::Get_Current_Context_Sidebar();

    for (int c = 0; c < 2; c++) {

        /*
        ** Each production slot in the column
        */
        for (int b = 0; b < context_sidebar->Column[c].BuildableCount; b++) {
            if (context_sidebar->Column[c].Buildables[b].BuildableID == buildable_id) {
                if (context_sidebar->Column[c].Buildables[b].BuildableType == buildable_type) {

                    int genfactory = -1;
                    switch (buildable_type) {
                    case RTTI_INFANTRYTYPE:
                        genfactory = PlayerPtr->InfantryFactory;
                        break;

                    case RTTI_UNITTYPE:
                        genfactory = TF_Bay_Order(RTTI_UNITTYPE, buildable_id) ? PlayerPtr->DropFactory : PlayerPtr->UnitFactory;
                        break;

                    case RTTI_AIRCRAFTTYPE:
                        genfactory = PlayerPtr->AircraftFactory;
                        break;

                    case RTTI_BUILDINGTYPE:
                        genfactory = PlayerPtr->BuildingFactory;
                        break;

                    default:
                        genfactory = -1;
                        break;
                    }

                    int fnumber = context_sidebar->Column[c].Buildables[b].Factory;
                    int spc = 0;
                    ObjectTypeClass const* choice = NULL;

                    if (buildable_type != RTTI_SPECIAL) {
                        choice = Fetch_Techno_Type((RTTIType)buildable_type, buildable_id);
                    } else {
                        spc = buildable_id;
                    }

                    FactoryClass* factory = NULL;
                    if (fnumber != -1) {
                        factory = Factories.Raw_Ptr(fnumber);
                    }

                    if (spc == 0 && choice) {
                        /*
                        **	If there is already a factory attached to this strip but the player didn't click
                        **	on the icon that has the attached factory, then say that the factory is busy and
                        **	ignore the click.
                        */
                        if (fnumber == -1 && genfactory != -1) {
                            On_Speech(PlayerPtr, VOX_NO_FACTORY); // Speak(VOX_NO_FACTORY); // "Cannot Comply"
                            return (false);
                        }

                        if (factory) {

                            switch (construction_action) {
                            case SIDEBAR_REQUEST_CANCEL_CONSTRUCTION:
                                On_Speech(PlayerPtr, VOX_CANCELED); // Speak(VOX_CANCELED);
                                OutList.Add(EventClass(EventClass::ABANDON, (RTTIType)buildable_type, buildable_id));
                                break;
                            case SIDEBAR_REQUEST_HOLD_CONSTRUCTION:
                                if (factory->Is_Building()) {
                                    On_Speech(PlayerPtr, VOX_SUSPENDED); // Speak(VOX_SUSPENDED);
                                    OutList.Add(
                                        EventClass(EventClass::SUSPEND, (RTTIType)buildable_type, buildable_id));
                                }
                                break;

                            default:
                                /*
                                **	If this object is currently being built, then give a scold sound and text and then
                                **	bail.
                                */
                                if (factory->Is_Building()) {
                                    On_Speech(PlayerPtr, VOX_NO_FACTORY); // Speak(VOX_NO_FACTORY); // "Cannot Comply"
                                    return false;
                                } else {

                                    /*
                                    **	If production has completed, then attempt to have the object exit
                                    **	the factory or go into placement mode.
                                    */
                                    if (factory->Has_Completed()) {

                                        TechnoClass* pending = factory->Get_Object();
                                        if (!pending && factory->Get_Special_Item()) {
                                            // TO_DO
                                            // Map.IsTargettingMode = true;
                                        } else {

                                            BuildingClass* builder = pending->Who_Can_Build_Me(false, false);
                                            if (!builder) {
                                                On_Speech(PlayerPtr,
                                                          VOX_NO_FACTORY); // Speak(VOX_NO_FACTORY); // "Cannot Comply"
                                                OutList.Add(EventClass(
                                                    EventClass::ABANDON, (RTTIType)buildable_type, buildable_id));
                                                // Speak(VOX_NO_FACTORY);
                                            } else {

                                                /*
                                                **	If the completed object is a building, then change the
                                                **	game state into building placement mode. This fact is
                                                **	not transmitted to any linked computers until the moment
                                                **	the building is actually placed down.
                                                */
                                                if (pending->What_Am_I() == RTTI_BUILDING) {
                                                    if (construction_action == SIDEBAR_REQUEST_START_PLACEMENT) {
                                                        if (DLLExportClass::Legacy_Render_Enabled()) {
                                                            PlayerPtr->Manual_Place(builder, (BuildingClass*)pending);
                                                        } else {
                                                            Unselect_All();
                                                        }
                                                    }
                                                } else {

                                                    /*
                                                    **	For objects that can leave the factory under their own
                                                    **	power, queue this event and process through normal house
                                                    **	production channels.
                                                    */
                                                    // OutList.Add(EventClass(EventClass::PLACE, otype, -1));
                                                }
                                            }
                                        }

                                    } else {

                                        /*
                                        **	The factory must have been in a suspended state. Resume construction
                                        **	normally.
                                        */
                                        if (construction_action == SIDEBAR_REQUEST_START_CONSTRUCTION) {
                                            if ((RTTIType)buildable_type == RTTI_INFANTRYTYPE) {
                                                On_Speech(PlayerPtr, VOX_TRAINING); // Speak(VOX_TRAINING);
                                            } else {
                                                On_Speech(PlayerPtr, VOX_BUILDING); // Speak(VOX_BUILDING);
                                            }
                                            OutList.Add(EventClass(
                                                EventClass::PRODUCE, (RTTIType)buildable_type, buildable_id));
                                            return true;
                                        }
                                    }
                                }
                                break;
                            }

                        } else {

                            switch (construction_action) {
                            case SIDEBAR_REQUEST_CANCEL_CONSTRUCTION:
                            case SIDEBAR_REQUEST_HOLD_CONSTRUCTION:
                                break;

                            default:
                                /*
                                **
                                */
                                // TF: refused orders get a scold, as on the single-player path.
                                if (TF_Delivery_Order_Refused(
                                        PlayerPtr, (RTTIType)buildable_type, buildable_id)) {
                                    On_Speech(PlayerPtr, VOX_NO_FACTORY); // "Cannot comply"
                                    return false;
                                }

                                if ((RTTIType)buildable_type == RTTI_INFANTRYTYPE) {
                                    On_Speech(PlayerPtr, VOX_TRAINING); // Speak(VOX_TRAINING);
                                } else {
                                    On_Speech(PlayerPtr, VOX_BUILDING); // Speak(VOX_BUILDING);
                                }
                                OutList.Add(EventClass(EventClass::PRODUCE, (RTTIType)buildable_type, buildable_id));

                                /*
                                ** Execute immediately so we get the sidebar feedback
                                */
                                DLLExportClass::Glyphx_Queue_AI();

                                return true;
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

/**************************************************************************************************
 * DLLExportClass::Start_Placement -- Start placing a completed structure
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 1/29/2019 11:37AM - ST
 **************************************************************************************************/
bool DLLExportClass::Start_Placement(uint64 player_id, int buildable_type, int buildable_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    BuildingClass* building = Get_Pending_Placement_Object(player_id, buildable_type, buildable_id);

    if (building) {

        TechnoTypeClass const* tech = Fetch_Techno_Type((RTTIType)buildable_type, buildable_id);

        if (tech) {
            BuildingTypeClass* building_type = (BuildingTypeClass*)tech;
            // short const *occupy_list = building_type->Get_Occupy_List(true);

            PlacementType[CurrentLocalPlayerIndex] = building_type;
            Recalculate_Placement_Distances();

            if (GAME_TO_PLAY == GAME_NORMAL) {
                return Construction_Action(SIDEBAR_REQUEST_START_PLACEMENT, player_id, buildable_type, buildable_id);
            }
            return MP_Construction_Action(SIDEBAR_REQUEST_START_PLACEMENT, player_id, buildable_type, buildable_id);
        }
    }
    return true;
}

/**************************************************************************************************
 * DLLExportClass::Cancel_Placement -- Cancel placing a completed structure
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/7/2019 10:52AM - ST
 **************************************************************************************************/
bool DLLExportClass::Cancel_Placement(uint64 player_id, int buildable_type, int buildable_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    PlacementType[CurrentLocalPlayerIndex] = NULL;

    Map.PendingObjectPtr = 0;
    Map.PendingObject = 0;
    Map.PendingHouse = HOUSE_NONE;
    Map.IsTargettingMode = SPC_NONE;
    Map.Set_Cursor_Shape(0);

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Place -- Place a completed structure down
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/6/2019 11:51AM - ST
 **************************************************************************************************/
bool DLLExportClass::Place(uint64 player_id, int buildable_type, int buildable_id, short cell_x, short cell_y)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    static const int _map_width_shift_bits = 8; // TF: log2 of MAP_CELL_W

    BuildingClass* building = Get_Pending_Placement_Object(player_id, buildable_type, buildable_id);

    if (building) {

        TechnoTypeClass const* tech = Fetch_Techno_Type((RTTIType)buildable_type, buildable_id);

        if (tech) {
            BuildingTypeClass* building_type = (BuildingTypeClass*)tech;
            // short const *occupy_list = building_type->Get_Occupy_List(true);

            PlacementType[CurrentLocalPlayerIndex] = building_type;

            /*
            ** The cell coordinates passed in will be relative to the playable area that the client knows about
            */

            int map_cell_x = Map.MapCellX;
            int map_cell_y = Map.MapCellY;
            int map_cell_width = Map.MapCellWidth;
            int map_cell_height = Map.MapCellHeight;

            if (map_cell_x > 0) {
                map_cell_x--;
                map_cell_width++;
            }

            if (map_cell_y > 0) {
                map_cell_y--;
                map_cell_height++;
            }

            CELL cell = (CELL)(map_cell_x + cell_x) + ((map_cell_y + cell_y) << _map_width_shift_bits);
            // TF: the launcher sends the ghost's top-left; the plot origin sits any headroom rows above it.
            cell = (CELL)(cell - building_type->Placement_Ghost_Rows_Above() * MAP_CELL_W);

#if TF_DEV_BUILD
            // Placement-anchor diagnostic: the cell the launcher sends, the
            // engine's cursor offset at that instant, and the placement list
            // the ghost was drawn from.
            {
                char dpath[512];
                const char* dprof = getenv("USERPROFILE");
                if (dprof != NULL && dprof[0] != '\0') {
                    snprintf(dpath, sizeof(dpath), "%s/Documents/CnCRemastered/MOD_DEBUG_TSUNITS.txt", dprof);
                } else {
                    strcpy(dpath, "MOD_DEBUG_TSUNITS.txt");
                }
                FILE* dlog = fopen(dpath, "a");
                if (dlog != NULL) {
                    fprintf(dlog, "frame=%d PLACE %s client=(%d,%d) cell=%d (x=%d,y=%d) ZoneOffset=%d ZoneCell=%d list=",
                            Frame, building_type->IniName, (int)cell_x, (int)cell_y, (int)cell, Cell_X(cell),
                            Cell_Y(cell), (int)Map.ZoneOffset, (int)Map.ZoneCell);
                    short const* pl = building_type->Occupy_List(true);
                    while (pl != NULL && *pl != REFRESH_EOL) {
                        fprintf(dlog, "%d,", (int)*pl);
                        pl++;
                    }
                    fprintf(dlog, "\n");
                    fclose(dlog);
                }
            }
#endif
            /*
            ** Call the place directly instead of queueing it, so we can evaluate the return code.
            */
            bool placed = PlayerPtr->Place_Object(building->What_Am_I(), cell + Map.ZoneOffset);
#if TF_DEV_BUILD
            {
                char dpath[512];
                const char* dprof = getenv("USERPROFILE");
                if (dprof != NULL && dprof[0] != '\0') {
                    snprintf(dpath, sizeof(dpath), "%s/Documents/CnCRemastered/MOD_DEBUG_TSUNITS.txt", dprof);
                } else {
                    strcpy(dpath, "MOD_DEBUG_TSUNITS.txt");
                }
                FILE* dlog = fopen(dpath, "a");
                if (dlog != NULL) {
                    fprintf(dlog, "frame=%d PLACE-RESULT %s placed=%d at cell=%d (x=%d,y=%d) bldgcoord=%08lX bldgcell=%d\n",
                            Frame, building_type->IniName, (int)placed, (int)(cell + Map.ZoneOffset),
                            Cell_X((CELL)(cell + Map.ZoneOffset)), Cell_Y((CELL)(cell + Map.ZoneOffset)),
                            (unsigned long)building->Coord, (int)Coord_Cell(building->Coord));
                    fclose(dlog);
                }
            }
#endif
            if (placed) {
                PlacementType[CurrentLocalPlayerIndex] = NULL;
            }
        }
    }
    return true;
}

BuildingClass* DLLExportClass::Get_Pending_Placement_Object(uint64 player_id, int buildable_type, int buildable_id)
{
    /*
    **
    ** Based on SidebarClass::StripClass::SelectClass::Action
    **
    **
    */
    if (GAME_TO_PLAY == GAME_NORMAL) {

        for (int c = 0; c < 2; c++) {

            /*
            ** Each production slot in the column
            */
            for (int b = 0; b < Map.Column[c].BuildableCount; b++) {
                if (Map.Column[c].Buildables[b].BuildableID == buildable_id) {
                    if (Map.Column[c].Buildables[b].BuildableType == buildable_type) {

                        int genfactory = -1;
                        switch (buildable_type) {
                        case RTTI_INFANTRYTYPE:
                            genfactory = PlayerPtr->InfantryFactory;
                            break;

                        case RTTI_UNITTYPE:
                            genfactory = TF_Bay_Order(RTTI_UNITTYPE, buildable_id) ? PlayerPtr->DropFactory : PlayerPtr->UnitFactory;
                            break;

                        case RTTI_AIRCRAFTTYPE:
                            genfactory = PlayerPtr->AircraftFactory;
                            break;

                        case RTTI_BUILDINGTYPE:
                            genfactory = PlayerPtr->BuildingFactory;
                            break;

                        default:
                            genfactory = -1;
                            break;
                        }

                        int fnumber = Map.Column[c].Buildables[b].Factory;
                        int spc = 0;
                        ObjectTypeClass const* choice = NULL;

                        if (buildable_type != RTTI_SPECIAL) {
                            choice = Fetch_Techno_Type((RTTIType)buildable_type, buildable_id);
                        } else {
                            spc = buildable_id;
                        }

                        FactoryClass* factory = NULL;
                        if (fnumber != -1) {
                            factory = Factories.Raw_Ptr(fnumber);
                        }

                        if (spc == 0 && choice) {
                            if (fnumber == -1 && genfactory != -1) {
                                return (NULL);
                            }

                            if (factory) {

                                /*
                                **	If production has completed, then attempt to have the object exit
                                **	the factory or go into placement mode.
                                */
                                if (factory->Has_Completed()) {

                                    TechnoClass* pending = factory->Get_Object();
                                    if (!pending && factory->Get_Special_Item()) {
                                        // Map.IsTargettingMode = true;
                                    } else {
                                        BuildingClass* builder = pending->Who_Can_Build_Me(false, false);
                                        if (!builder) {
                                            OutList.Add(EventClass(EventClass::ABANDON, buildable_type, buildable_id));
                                            On_Speech(PlayerPtr, VOX_NO_FACTORY); // Speak(VOX_NO_FACTORY);
                                        } else {

                                            /*
                                            **	If the completed object is a building, then change the
                                            **	game state into building placement mode. This fact is
                                            **	not transmitted to any linked computers until the moment
                                            **	the building is actually placed down.
                                            */
                                            if (pending->What_Am_I() == RTTI_BUILDING) {
                                                return (BuildingClass*)pending;
                                                // PlayerPtr->Manual_Place(builder, (BuildingClass *)pending);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

    } else {

        if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {

            SidebarGlyphxClass* context_sidebar = DLLExportClass::Get_Current_Context_Sidebar();

            for (int c = 0; c < 2; c++) {

                /*
                ** Each production slot in the column
                */
                for (int b = 0; b < context_sidebar->Column[c].BuildableCount; b++) {
                    if (context_sidebar->Column[c].Buildables[b].BuildableID == buildable_id) {
                        if (context_sidebar->Column[c].Buildables[b].BuildableType == buildable_type) {

                            int genfactory = -1;
                            switch (buildable_type) {
                            case RTTI_INFANTRYTYPE:
                                genfactory = PlayerPtr->InfantryFactory;
                                break;

                            case RTTI_UNITTYPE:
                                genfactory = TF_Bay_Order(RTTI_UNITTYPE, buildable_id) ? PlayerPtr->DropFactory : PlayerPtr->UnitFactory;
                                break;

                            case RTTI_AIRCRAFTTYPE:
                                genfactory = PlayerPtr->AircraftFactory;
                                break;

                            case RTTI_BUILDINGTYPE:
                                genfactory = PlayerPtr->BuildingFactory;
                                break;

                            default:
                                genfactory = -1;
                                break;
                            }

                            int fnumber = context_sidebar->Column[c].Buildables[b].Factory;
                            int spc = 0;
                            ObjectTypeClass const* choice = NULL;

                            if (buildable_type != RTTI_SPECIAL) {
                                choice = Fetch_Techno_Type((RTTIType)buildable_type, buildable_id);
                            } else {
                                spc = buildable_id;
                            }

                            FactoryClass* factory = NULL;
                            if (fnumber != -1) {
                                factory = Factories.Raw_Ptr(fnumber);
                            }

                            if (spc == 0 && choice) {
                                if (fnumber == -1 && genfactory != -1) {
                                    return (NULL);
                                }

                                if (factory) {

                                    /*
                                    **	If production has completed, then attempt to have the object exit
                                    **	the factory or go into placement mode.
                                    */
                                    if (factory->Has_Completed()) {

                                        TechnoClass* pending = factory->Get_Object();
                                        if (!pending && factory->Get_Special_Item()) {
                                            // Map.IsTargettingMode = true;
                                        } else {
                                            BuildingClass* builder = pending->Who_Can_Build_Me(false, false);
                                            if (!builder) {
                                                OutList.Add(
                                                    EventClass(EventClass::ABANDON, buildable_type, buildable_id));
                                                On_Speech(PlayerPtr, VOX_NO_FACTORY); // Speak(VOX_NO_FACTORY);
                                            } else {

                                                /*
                                                **	If the completed object is a building, then change the
                                                **	game state into building placement mode. This fact is
                                                **	not transmitted to any linked computers until the moment
                                                **	the building is actually placed down.
                                                */
                                                if (pending->What_Am_I() == RTTI_BUILDING) {
                                                    return (BuildingClass*)pending;
                                                    // PlayerPtr->Manual_Place(builder, (BuildingClass *)pending);
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return NULL;
}

/**************************************************************************************************
 * DLLExportClass::Place_Super_Weapon
 *
 * History:
 **************************************************************************************************/
bool DLLExportClass::Place_Super_Weapon(uint64 player_id, int buildable_type, int buildable_id, int x, int y)
{
    if (buildable_type != RTTI_SPECIAL) {
        return false;
    }

    COORDINATE coord = Map.Pixel_To_Coord(x, y);
    CELL cell = Coord_Cell(coord);

    SpecialWeaponType weapon_type = (SpecialWeaponType)buildable_id;

    OutList.Add(EventClass(EventClass::SPECIAL_PLACE, weapon_type, cell));

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Create_Control_Group
 *
 * History:
 **************************************************************************************************/
bool DLLExportClass::Create_Control_Group(unsigned char control_group_index)
{
    Handle_Team(control_group_index, 2);

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Add_To_Control_Group
 *
 * History:
 **************************************************************************************************/
bool DLLExportClass::Add_To_Control_Group(unsigned char control_group_index)
{
    Handle_Team(control_group_index, 1);

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Toggle_Control_Group_Selection
 *
 * History:
 **************************************************************************************************/
bool DLLExportClass::Toggle_Control_Group_Selection(unsigned char control_group_index)
{
    Handle_Team(control_group_index, 0);

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Get_Shroud_State -- Get a snapshot of the shroud for the given player
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/12/2019 3:44PM - ST
 **************************************************************************************************/
bool DLLExportClass::Get_Shroud_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    /*
    ** Apply mobile gap generators
    */
    static unsigned int _shroud_bits[UNIT_MAX];

    if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {
        for (int index = 0; index < Units.Count(); index++) {
            UnitClass* obj = Units.Ptr(index);
            if (obj->Class->IsGapper && obj->IsActive && obj->Strength) {
                if (!obj->House->Is_Ally(PlayerPtr)) {
                    _shroud_bits[index] = obj->Apply_Temporary_Jamming_Shroud(PlayerPtr);
                }
            }
        }
    }

    CNCShroudStruct* shroud = (CNCShroudStruct*)buffer_in;

    unsigned int memory_needed =
        sizeof(*shroud) + 256; // Base amount needed. Will need more depending on how many entries there are

    int entry_index = 0;

    /*
    **
    **  Based loosely on DisplayClass::Redraw_Icons
    **
    **
    */
    int map_cell_x = Map.MapCellX;
    int map_cell_y = Map.MapCellY;
    int map_cell_width = Map.MapCellWidth;
    int map_cell_height = Map.MapCellHeight;

    if (map_cell_x > 0) {
        map_cell_x--;
        map_cell_width++;
    }

    if (map_cell_width < MAP_MAX_CELL_WIDTH) {
        map_cell_width++;
    }

    if (map_cell_y > 0) {
        map_cell_y--;
        map_cell_height++;
    }

    if (map_cell_height < MAP_MAX_CELL_HEIGHT) {
        map_cell_height++;
    }

    for (int y = 0; y < map_cell_height; y++) {
        for (int x = 0; x < map_cell_width; x++) {
            CELL cell = XY_Cell(map_cell_x + x, map_cell_y + y);
            COORDINATE coord = Cell_Coord(cell) & 0xFF00FF00;

            memory_needed += sizeof(CNCShroudEntryStruct);
            if (memory_needed >= buffer_size) {
                return false;
            }

            // TF: no pixel position is computed: the shroud entry carries none, and on a 256x256 map the call costs.
            CellClass* cellptr = &Map[Coord_Cell(coord)];

            CNCShroudEntryStruct& shroud_entry = shroud->Entries[entry_index];

            shroud_entry.IsVisible = cellptr->Is_Visible(PlayerPtr);
            shroud_entry.IsMapped = cellptr->Is_Mapped(PlayerPtr);
            shroud_entry.IsJamming = cellptr->Is_Jamming(PlayerPtr);
            // shroud_entry.IsVisible = cellptr->IsVisible;
            // shroud_entry.IsMapped = cellptr->IsMapped;
            shroud_entry.ShadowIndex = -1;

            if (shroud_entry.IsMapped) {
                if (!shroud_entry.IsVisible) {
                    shroud_entry.ShadowIndex = (char)Map.Cell_Shadow(cell, PlayerPtr);
                }
            }

            entry_index++;
        }
    }

    shroud->Count = entry_index;

    if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {
        for (int index = 0; index < Units.Count(); index++) {
            UnitClass* obj = Units.Ptr(index);
            if (obj->Class->IsGapper && obj->IsActive && obj->Strength) {
                if (!obj->House->Is_Ally(PlayerPtr)) {
                    obj->Unapply_Temporary_Jamming_Shroud(PlayerPtr, _shroud_bits[index]);
                }
            }
        }
    }

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Get_Occupier_State -- Get the occupier state for this player
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 10/25/2019 - SKY
 **************************************************************************************************/
bool DLLExportClass::Get_Occupier_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size)
{
    UNREFERENCED_PARAMETER(player_id);

    CNCOccupierHeaderStruct* occupiers = (CNCOccupierHeaderStruct*)buffer_in;
    CNCOccupierEntryHeaderStruct* entry = reinterpret_cast<CNCOccupierEntryHeaderStruct*>(occupiers + 1U);
    occupiers->Count = 0;

    unsigned int memory_needed = sizeof(CNCOccupierHeaderStruct);

    int map_cell_x = Map.MapCellX;
    int map_cell_y = Map.MapCellY;
    int map_cell_width = Map.MapCellWidth;
    int map_cell_height = Map.MapCellHeight;

    if (map_cell_x > 0) {
        map_cell_x--;
        map_cell_width++;
    }

    if (map_cell_width < MAP_MAX_CELL_WIDTH) {
        map_cell_width++;
    }

    if (map_cell_y > 0) {
        map_cell_y--;
        map_cell_height++;
    }

    if (map_cell_height < MAP_MAX_CELL_HEIGHT) {
        map_cell_height++;
    }

    for (int y = 0; y < map_cell_height; y++) {
        for (int x = 0; x < map_cell_width; x++, occupiers->Count++) {
            CELL cell = XY_Cell(map_cell_x + x, map_cell_y + y);
            CellClass* cellptr = &Map[cell];

            int occupier_count = 0;
            ObjectClass* optr = cellptr->Cell_Occupier();
            while (optr != NULL) {
                occupier_count++;
                optr = optr->Next;
            }

            memory_needed += sizeof(CNCOccupierEntryHeaderStruct) + (sizeof(CNCOccupierObjectStruct) * occupier_count);
            if (memory_needed >= buffer_size) {
                return false;
            }

            CNCOccupierObjectStruct* occupier = reinterpret_cast<CNCOccupierObjectStruct*>(entry + 1U);
            entry->Count = 0;

            optr = cellptr->Cell_Occupier();
            for (int i = 0; i < occupier_count; i++, occupier++, entry->Count++) {
                CNCObjectStruct object;
                Convert_Type(optr, object);
                occupier->Type = object.Type;
                occupier->ID = object.ID;
                optr = optr->Next;
            }

            entry = reinterpret_cast<CNCOccupierEntryHeaderStruct*>(occupier + 1U);
        }
    }

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Get_Player_Info_State -- Get the multiplayer info for this player
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/22/2019 10:33AM - ST
 **************************************************************************************************/
static void TF_EMP_Reach_Actions(CNCPlayerInfoStruct* player_info, int player);

bool DLLExportClass::Get_Player_Info_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return false;
    }

    CNCPlayerInfoStruct* player_info = (CNCPlayerInfoStruct*)buffer_in;

    unsigned int memory_needed = sizeof(*player_info) + 32; // A little extra for no reason

    if (memory_needed >= buffer_size) {
        return false;
    }

    player_info->GlyphxPlayerID = 0;

    if (PlayerPtr == NULL) {
        return false;
        ;
    }

    if (Session.Players.Count() > CurrentLocalPlayerIndex) {
        strncpy(&player_info->Name[0], Session.Players[CurrentLocalPlayerIndex]->Name, MPLAYER_NAME_MAX);
    }

    player_info->Name[MPLAYER_NAME_MAX - 1] = 0; // Make sure it's terminated
    player_info->House = PlayerPtr->Class->House;
    player_info->AllyFlags = PlayerPtr->Get_Ally_Flags();

    if (Session.Players.Count() > CurrentLocalPlayerIndex) {
        player_info->ColorIndex = Session.Players[CurrentLocalPlayerIndex]->Player.Color;
    } else {
        player_info->ColorIndex =
            (PlayerPtr->Class->House == HOUSE_USSR) ? 2 : 1; // Fudge to a sensible color in campaign; 2 = red, 1 = blue
    }

    player_info->GlyphxPlayerID = player_id;
    player_info->HomeCellX = Cell_X(MultiplayerStartPositions[CurrentLocalPlayerIndex]);
    player_info->HomeCellY = Cell_Y(MultiplayerStartPositions[CurrentLocalPlayerIndex]);
    player_info->IsDefeated = PlayerPtr->IsDefeated;

    // Can see other players' power if ally (except for the player themself) or spying on a power plant
    // Can see other players' money if spying on a resource building
    player_info->SpiedPowerFlags = 0U;
    player_info->SpiedMoneyFlags = 0U;
    for (int i = 0; i < Houses.Count(); ++i) {
        HouseClass* house = Houses.Ptr(i);
        if ((house != nullptr) && house->IsActive && (house != PlayerPtr) && house->Is_Ally(PlayerPtr)) {
            player_info->SpiedPowerFlags |= 1U << house->Class->House;
        }
    }
    for (int i = 0; i < Buildings.Count(); ++i) {
        BuildingClass* building = Buildings.Ptr(i);
        if ((building != nullptr) && building->IsActive && (building->Spied_By() & (1U << PlayerPtr->Class->House))) {
            // TF: every faction's power plants, refineries and silos: any building that makes power or stores Tiberium.
            if (building->Class->Power > 0) {
                player_info->SpiedPowerFlags |= 1U << building->House->Class->House;
            } else if (building->Class->Capacity > 0) {
                player_info->SpiedMoneyFlags |= 1U << building->House->Class->House;
            }
        }
    }

    // Populate spied data
    for (char house = 0; house < MAX_HOUSES; ++house) {
        HouseClass* hptr = HouseClass::As_Pointer((HousesType)house);
        if ((hptr != nullptr) && hptr->IsActive) {
            if (player_info->SpiedPowerFlags & (1U << house)) {
                player_info->SpiedInfo[house].Power = hptr->Power;
                player_info->SpiedInfo[house].Drain = hptr->Drain;
            }
            if (player_info->SpiedMoneyFlags & (1U << house)) {
                player_info->SpiedInfo[house].Money = hptr->Available_Money();
            }
        }
    }

    // Populate selection info
    if (CurrentObject.Count() > 0) {
        CNCObjectStruct object;
        Convert_Type(CurrentObject[0], object);
        player_info->SelectedID = object.ID;
        player_info->SelectedType = object.Type;

        const int left = Map.MapCellX;
        const int right = Map.MapCellX + Map.MapCellWidth - 1;
        const int top = Map.MapCellY;
        const int bottom = Map.MapCellY + Map.MapCellHeight - 1;

        // TF: past 128x128 cells the struct's array is too small; the patched server reads ours.
        DllActionTypeEnum* actions = TF_Megamap_Actions(player_info, Map.MapCellWidth * Map.MapCellHeight);

        // Use first object with a weapon, or first object if none
        ObjectClass* action_object = nullptr;
        for (int i = 0; i < CurrentObject.Count(); ++i) {
            ObjectClass* object = CurrentObject[i];
            if (object->Is_Techno()) {
                TechnoClass* techno = (TechnoClass*)object;
                if (techno->Techno_Type_Class()->PrimaryWeapon != NULL
                    || techno->Techno_Type_Class()->SecondaryWeapon != NULL) {
                    action_object = object;
                    break;
                }
            }
        }
        if (action_object == nullptr) {
            action_object = CurrentObject[0];
        }

        // TF: an airborne jumpjet is drawn above its cell and kept off the cell lists, so the launcher's hover
        // never finds it; the cell it is drawn over carries the action against it.
        DynamicVectorClass<CELL> flier_cells;
        DynamicVectorClass<InfantryClass*> fliers;
        for (int i = 0; i < Infantry.Count(); ++i) {
            InfantryClass* inf = Infantry.Ptr(i);
            if (inf->IsActive && !inf->IsInLimbo && inf->Is_Airborne_Jumpjet() && !inf->Is_Cloaked(PlayerPtr)) {
                flier_cells.Add(Coord_Cell(Coord_Add(inf->Center_Coord(), XY_Coord(0, -inf->Height))));
                fliers.Add(inf);
            }
        }

        int index = 0;
        for (int y = top; actions != NULL && y <= bottom; ++y) {
            for (int x = left; x <= right; ++x, ++index) {
                // TF: a cloaked enemy the player's Sensor Array shows is a ghost the launcher won't target, so the
                // cell carries the action against that enemy rather than the ground.
                ObjectClass* sensed = NULL;
                for (ObjectClass* o = Map[XY_Cell(x, y)].Cell_Occupier(); o != NULL; o = o->Next) {
                    if (o->Is_Techno() && ((TechnoClass*)o)->Cloak == CLOAKED && !((TechnoClass*)o)->House->Is_Ally(PlayerPtr)
                        && !((TechnoClass*)o)->Is_Cloaked(PlayerPtr)) {
                        sensed = o;
                        break;
                    }
                }
                for (int f = 0; sensed == NULL && f < fliers.Count(); ++f) {
                    if (flier_cells[f] == XY_Cell(x, y)) {
                        sensed = fliers[f];
                    }
                }
                if (sensed != NULL) {
                    Convert_Action_Type(action_object->What_Action(sensed),
                                        (CurrentObject.Count() == 1) ? action_object : NULL,
                                        sensed->As_Target(),
                                        actions[index]);
                    continue;
                }
                Convert_Action_Type(action_object->What_Action(XY_Cell(x, y)),
                                    (CurrentObject.Count() == 1) ? action_object : NULL,
                                    As_Target(XY_Cell(x, y)),
                                    actions[index]);
            }
        }

        player_info->ActionWithSelectedCount = (actions != NULL) ? Map.MapCellWidth * Map.MapCellHeight : 0U;
    } else {
        player_info->SelectedID = -1;
        player_info->SelectedType = UNKNOWN;
        player_info->ActionWithSelectedCount = 0U;
    }
    TF_EMP_Reach_Actions(
        player_info, CurrentLocalPlayerIndex); // TF: the out-of-range E.M. Pulse cursor reads these cells while aiming

    // Screen shake
    player_info->ScreenShake = PlayerPtr->ScreenShakeTime;

    // Radar jammed
    player_info->IsRadarJammed = Map.Get_Jammed(PlayerPtr);

    return true;
};

/**************************************************************************************************
 * DLLExportClass::Get_Dynamic_Map_State -- Get a snapshot of the smudges and overlays on the terrain
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/8/2019 10:45AM - ST
 **************************************************************************************************/
bool DLLExportClass::Get_Dynamic_Map_State(uint64 player_id, unsigned char* buffer_in, unsigned int buffer_size)
{
    /*
    ** Get the player for this...
    */
    player_id;

    static int _call_count = 0;

    CNCDynamicMapStruct* dynamic_map = (CNCDynamicMapStruct*)buffer_in;

    unsigned int memory_needed =
        sizeof(*dynamic_map) + 256; // Base amount needed. Will need more depending on how many entries there are

    int entry_index = 0;

    /*
    **
    **  Based loosely on DisplayClass::Redraw_Icons
    **
    **
    */
    int map_cell_x = Map.MapCellX;
    int map_cell_y = Map.MapCellY;
    int map_cell_width = Map.MapCellWidth;
    int map_cell_height = Map.MapCellHeight;

    if (map_cell_x > 0) {
        map_cell_x--;
        map_cell_width++;
    }

    if (map_cell_width < MAP_MAX_CELL_WIDTH) {
        map_cell_width++;
    }

    if (map_cell_y > 0) {
        map_cell_y--;
        map_cell_height++;
    }

    if (map_cell_height < MAP_MAX_CELL_WIDTH) {
        map_cell_height++;
    }

    int cell_index = 0;

    bool debug_output = false;
    // if (_call_count == 20) {
    // debug_output = true;
    //}

    // Need to ignore view constraints for dynamic map updates, so the radar map
    // has the latest tiberium state for cells outside the tactical view
    DLLExportClass::Adjust_Internal_View(true);

    for (int y = 0; y < map_cell_height; y++) {
        for (int x = 0; x < map_cell_width; x++) {
            CELL cell = XY_Cell(map_cell_x + x, map_cell_y + y);
            COORDINATE coord = Cell_Coord(cell) & 0xFF00FF00;

            // TF: a TD-template cell emits one extra synthesized entry (Cell_Class_Draw_It), so it reserves 3.
            bool td_tile = Map[cell].TType >= TEMPLATE_TDSH1 && Map[cell].TType < TEMPLATE_COUNT;
            memory_needed += sizeof(CNCDynamicMapEntryStruct) * (td_tile ? 3 : 2);
            if (memory_needed >= buffer_size) {
                return false;
            }

            /*
            **	Only cells flagged to be redraw are examined.
            */
            // if (In_View(cell) && Is_Cell_Flagged(cell)) {
            int xpixel;
            int ypixel;

            if (Map.Coord_To_Pixel(coord, xpixel, ypixel)) {
                CellClass* cellptr = &Map[Coord_Cell(coord)];

                /*
                **	If there is a portion of the underlying icon that could be visible,
                **	then draw it.  Also draw the cell if the shroud is off.
                */
                if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER || cellptr->IsMapped || Debug_Unshroud) {
                    Cell_Class_Draw_It(dynamic_map, entry_index, cellptr, xpixel, ypixel, debug_output);
                }

                /*
                **	If any cell is not fully mapped, then flag it so that the shadow drawing
                **	process will occur.  Only draw the shadow if Debug_Unshroud is false.
                */
                // if (!cellptr->IsMapped && !Debug_Unshroud) {
                //	IsShadowPresent = true;
                //}
            }
            //}
        }
    }

    if (entry_index) {
        _call_count++;
    }

    dynamic_map->Count = entry_index;

    dynamic_map->VortexActive = ChronalVortex.Is_Active();
    dynamic_map->VortexX = Coord_X(ChronalVortex.Get_Position());
    dynamic_map->VortexY = Coord_Y(ChronalVortex.Get_Position());
    dynamic_map->VortexWidth = Pixel_To_Lepton(64);
    dynamic_map->VortexHeight = Pixel_To_Lepton(64);

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Cell_Class_Draw_It -- Go through the motions of drawing a cell to get the smudge and overlay info
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 2/8/2019 11:09AM - ST
 **************************************************************************************************/
// True when the map export draws a building's bib or apron: uncloaked, or STEALTH on and the only human on its side.
// With two humans a cloaked one goes out with the building instead (Add_Cloaked_Ground_Art); off, the old rules hold.
static bool TF_Ground_Art_Shows(BuildingClass const* building, bool is_apron)
{
    if (!TF_Units_See_Through()) {
        return is_apron ? building->Visual_Character(true) != VISUAL_HIDDEN
                        : building->Visual_Character() != VISUAL_HIDDEN;
    }
    if (building->Visual_Character(true) != VISUAL_HIDDEN) {
        return true;
    }
    int humans = 0;
    for (int i = 0; i < Houses.Count(); ++i) {
        humans += (Houses.Ptr(i) != NULL && Houses.Ptr(i)->IsHuman) ? 1 : 0;
    }
    return humans == 1 && PlayerPtr != NULL && PlayerPtr->Is_Ally(building->House)
           && building->House->Is_Ally(PlayerPtr);
}

// The TS aprons drawn from their standing building, in the order the export tries them.
static const struct
{
    StructType owner;
    SmudgeType apron;
    int off_x, off_y; // apron origin relative to the building's origin cell
} TFAprons[] = {
    {STRUCT_TSWEAP, SMUDGE_TSWEAPBB, 0, 0},
    {STRUCT_TSDWEAP, SMUDGE_TSDWEAPBB, 0, 0},
    {STRUCT_TSPROC, SMUDGE_TSPROCBB, 0, 0},
};
static const int TF_APRON_TYPES = (int)(sizeof(TFAprons) / sizeof(TFAprons[0]));

// For one cell, each apron type's building and tile there; a tile nearer its building's origin wins. The launcher
// keeps one overlay a cell, so the export sends one tile: one inside its building's plot beats one that overhangs.
struct TFApronStamp
{
    unsigned long Serial;
    BuildingClass* Owner[TF_APRON_TYPES];
    unsigned short Tile[TF_APRON_TYPES];
};

// The cell's apron stamp, or NULL when no apron covers it. Stamps are rebuilt from the standing apron buildings
// whenever the frame or the building count changes, so a lookup is one array read.
static TFApronStamp const* TF_Apron_Stamp(CELL cell)
{
    static TFApronStamp _stamps[MAP_CELL_TOTAL];
    static unsigned long _serial = 0;
    static long _frame = -1;
    static int _count = -1;
    if (_frame != (long)Frame || _count != Buildings.Count()) {
        _frame = (long)Frame;
        _count = Buildings.Count();
        _serial++;
        for (int b = 0; b < Buildings.Count(); b++) {
            BuildingClass* building = Buildings.Ptr(b);
            if (building == NULL || !building->IsActive || building->IsInLimbo) {
                continue;
            }
            for (int a = 0; a < TF_APRON_TYPES; a++) {
                if (*building != TFAprons[a].owner) {
                    continue;
                }
                const SmudgeTypeClass& apron_type = SmudgeTypeClass::As_Reference(TFAprons[a].apron);
                int origin = (int)Coord_Cell(building->Coord);
                for (int ty = 0; ty < apron_type.Height; ty++) {
                    for (int tx = 0; tx < apron_type.Width; tx++) {
                        int at = origin + (TFAprons[a].off_x + tx) + (TFAprons[a].off_y + ty) * MAP_CELL_W;
                        if (at < 0 || at >= MAP_CELL_TOTAL) {
                            continue;
                        }
                        TFApronStamp& stamp = _stamps[at];
                        if (stamp.Serial != _serial) {
                            stamp.Serial = _serial;
                            for (int k = 0; k < TF_APRON_TYPES; k++) {
                                stamp.Owner[k] = NULL;
                            }
                        }
                        unsigned short tile = (unsigned short)(tx + ty * apron_type.Width);
                        if (stamp.Owner[a] == NULL || tile < stamp.Tile[a]) {
                            stamp.Owner[a] = building;
                            stamp.Tile[a] = tile;
                        }
                    }
                }
            }
        }
    }
    TFApronStamp const& stamp = _stamps[cell];
    return (stamp.Serial == _serial) ? &stamp : NULL;
}

// A cloaked building's bib and TS apron cells that the shared map export hides, as entries of the building under
// everything on the ground, seen by its owner and allies only, so they show to that side online too.
void DLLExportClass::Add_Cloaked_Ground_Art(ObjectClass const* object, unsigned int buffer_size)
{
    if (CurrentDrawCount <= 0 || object->What_Am_I() != RTTI_BUILDING || !TF_Units_See_Through()) {
        return;
    }
    BuildingClass const* building = (BuildingClass const*)object;
    if (TF_Ground_Art_Shows(building, false)) {
        return;
    }
    unsigned int visible = 0U;
    bool wanted = false;
    for (int h = 0; h < Houses.Count(); h++) {
        HouseClass const* house = Houses.Ptr(h);
        if (TF_Sees_Cloaked_Art(building->House, house)) {
            visible |= 1U << house->Class->House;
            wanted = wanted || house->IsHuman;
        } else if (house != NULL && house->IsActive && house->IsHuman) {
            wanted = wanted || TF_Is_Sensed(house, building->Center_Coord());
        }
    }
    if (!wanted) {
        return;
    }
    CNCObjectStruct const root = ObjectList->Objects[TotalObjectCount];

    struct Piece
    {
        char const* name;
        unsigned short frame;
        CELL cell;
        int width;
        int height;
        int flags;
    };
    Piece pieces[24];
    int count = 0;

    SmudgeType bib = SMUDGE_NONE;
    CELL bib_cell = Coord_Cell(building->Coord);
    if (building->Class->Bib_And_Offset(bib, bib_cell)) {
        SmudgeTypeClass const& type = SmudgeTypeClass::As_Reference(bib);
        for (int ty = 0; ty < type.Height; ty++) {
            for (int tx = 0; tx < type.Width && count < ARRAY_SIZE(pieces); tx++) {
                int at = (int)bib_cell + tx + ty * MAP_CELL_W;
                if (at < 0 || at >= MAP_CELL_TOTAL || Map[(CELL)at].Smudge != bib
                    || Map[(CELL)at].SmudgeData != tx + ty * type.Width || type.Get_Image_Data() == NULL) {
                    continue;
                }
                Piece piece = {type.IniName,
                               (unsigned short)Map[(CELL)at].SmudgeData,
                               (CELL)at,
                               Get_Build_Frame_Width(type.Get_Image_Data()),
                               Get_Build_Frame_Height(type.Get_Image_Data()),
                               SHAPE_CENTER | SHAPE_WIN_REL};
                pieces[count++] = piece;
            }
        }
    }
    for (int a = 0; a < TF_APRON_TYPES; a++) {
        if (*building != TFAprons[a].owner) {
            continue;
        }
        SmudgeTypeClass const& type = SmudgeTypeClass::As_Reference(TFAprons[a].apron);
        int origin = (int)Coord_Cell(building->Coord) + TFAprons[a].off_x + TFAprons[a].off_y * MAP_CELL_W;
        for (int ty = 0; ty < type.Height; ty++) {
            for (int tx = 0; tx < type.Width && count < ARRAY_SIZE(pieces); tx++) {
                int at = origin + tx + ty * MAP_CELL_W;
                TFApronStamp const* stamp = (at >= 0 && at < MAP_CELL_TOTAL) ? TF_Apron_Stamp((CELL)at) : NULL;
                if (stamp == NULL || stamp->Owner[a] != building) {
                    continue;
                }
                Piece piece = {type.IniName,
                               stamp->Tile[a],
                               (CELL)at,
                               CELL_PIXEL_W,
                               CELL_PIXEL_H,
                               SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_GHOST};
                pieces[count++] = piece;
            }
        }
    }

    unsigned int memory_needed = sizeof(CNCObjectListStruct);
    memory_needed += (TotalObjectCount + CurrentDrawCount + count + 10) * sizeof(CNCObjectStruct);
    if (count == 0 || memory_needed >= buffer_size) {
        return;
    }
    for (int i = 0; i < count; i++) {
        int x = 0;
        int y = 0;
        Map.Coord_To_Pixel(Cell_Coord(pieces[i].cell), x, y);
        CNCObjectStruct& entry = ObjectList->Objects[TotalObjectCount + CurrentDrawCount];
        memcpy(&entry, &root, sizeof(entry));
        strncpy(entry.AssetName, pieces[i].name, CNC_OBJECT_ASSET_NAME_LENGTH);
        entry.AssetName[CNC_OBJECT_ASSET_NAME_LENGTH - 1] = 0;
        entry.ShapeIndex = pieces[i].frame;
        entry.PositionX = x;
        entry.PositionY = y;
        entry.Width = pieces[i].width;
        entry.Height = pieces[i].height;
        entry.DrawFlags = pieces[i].flags;
        entry.IsTheaterSpecific = true;
        entry.Altitude = 0;
        entry.Rotation = 0;
        entry.Cloak = UNCLOAKED;
        entry.VisibleFlags = visible;
        entry.SortOrder = ExportLayer << 29;
        entry.SubObject = (char)CurrentDrawCount;
        entry.BaseObjectID = root.ID;
        entry.BaseObjectType = root.Type;
        entry.IsSelectable = false;
        entry.IsSelectedMask = 0U;
        entry.MaxStrength = 0;
        entry.Strength = 0;
        entry.OccupyListLength = 0;
        entry.NumPips = 0;
        entry.MaxPips = 0;
        entry.NumLines = 0;
        entry.FlashingFlags = 0;
        entry.IsFactory = false;
        entry.IsPrimaryFactory = false;
        entry.ProductionAssetName[0] = '\0';
        CurrentDrawCount++;
    }
}

enum
{
    TF_RING_WANTS = 64,
    TF_RING_SHAPES = 128,
    TF_RING_DOT_BUDGET = 384, // segments in one export: too many shapes crash the launcher, as EA's rally line notes
};

struct TFRingWant
{
    HousesType House;
    RTTIType What;
    int Type;
};
static TFRingWant TFRingWants[TF_RING_WANTS];
static int TFRingWantCount = 0;
static int TFRingDotsLeft = 0;
static int TFRingCursor[MAX_PLAYERS];

// Forgets every player's placing and aiming, so none carries into the next scenario.
void TF_Ring_Cursors_Clear(void)
{
    memset(TFRingCursor, 0, sizeof(TFRingCursor));
}

// A ring to draw this export: its centre in pixels, the reach asked for and the reach its pieces trace, and the
// object that carries it (NULL for a placing ghost's, carried by the first of its house's objects exported).
struct TFRingShape
{
    HousesType House;
    ObjectClass const* Carrier;
    int X;
    int Y;
    int Radius;
    int Reach;
    bool Octagon;
    bool Thin;
    bool Drawn;
};
static TFRingShape TFRingShapes[TF_RING_SHAPES];
static const unsigned int TF_SORT_RINGS = 0x1FFFFF00;      // owner-only overlays sort above the layer's objects,
static const unsigned int TF_SORT_POWER_SIGN = 0x1FFFFF80; // the power-off sign above the rings
static int TFRingShapeCount = 0;
static void TF_Gather_Ring_Shapes(BuildingTypeClass* const* placing);

// True when the house wants rings for the type this export.
static bool TF_Ring_Wanted(HousesType house, RTTIType what, int type)
{
    type = TF_Range_Ring_Type(what, type);
    for (int i = 0; i < TFRingWantCount; i++) {
        if (TFRingWants[i].House == house && TFRingWants[i].What == what && TFRingWants[i].Type == type) {
            return true;
        }
    }
    return false;
}

static void TF_Want_Range_Ring(HousesType house, RTTIType what, int type)
{
    if (!TF_Shows_Range_Rings(house) || TF_Ring_Wanted(house, what, type)) {
        return;
    }
    type = TF_Range_Ring_Type(what, type);
    if (TFRingWantCount < TF_RING_WANTS) {
        TFRingWant const want = {house, what, type};
        TFRingWants[TFRingWantCount++] = want;
    }
}

// The house of a player slot, as the export keys rings; HOUSE_NONE for an empty one.
static HousesType TF_Ring_Player_House(int index)
{
    if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
        return (index < MULTIPLAYER_COUNT) ? Session.Players[index]->Player.ID : HOUSE_NONE;
    }
    return (index == 0 && PlayerPtr != NULL) ? PlayerPtr->Class->House : HOUSE_NONE;
}

// Keeps the current player's launcher report of placing a building or aiming the pulse (TF_Ring_Cursor_Pack).
void DLLExportClass::Take_Ring_Cursor(int state)
{
    if (CurrentLocalPlayerIndex >= 0 && CurrentLocalPlayerIndex < MAX_PLAYERS) {
        TFRingCursor[CurrentLocalPlayerIndex] = state;
    }
}

// While the player in that slot aims the E.M. Pulse, each cell's action says whether one of its cannons reaches it:
// the launcher shows TS's out-of-range cursor over DAT_ATTACK_OUT_OF_RANGE (launcher-vs-dll-ownership.md).
static void TF_EMP_Reach_Actions(CNCPlayerInfoStruct* player_info, int player)
{
    if (player < 0 || player >= MAX_PLAYERS || TF_Ring_Cursor_Kind(TFRingCursor[player]) != TF_RING_CURSOR_EMP) {
        return;
    }
    DllActionTypeEnum* actions = TF_Megamap_Actions(player_info, Map.MapCellWidth * Map.MapCellHeight);
    if (actions == NULL) {
        return;
    }
    BuildingClass* cannons[TF_EMP_CANNONS_MAX];
    int const count = TF_EMP_Live_Cannons(PlayerPtr, cannons, ARRAY_SIZE(cannons));
    int site_x[TF_EMP_CANNONS_MAX];
    int site_y[TF_EMP_CANNONS_MAX];
    for (int i = 0; i < count; i++) {
        CELL const site = Coord_Cell(cannons[i]->Center_Coord());
        site_x[i] = Cell_X(site);
        site_y[i] = Cell_Y(site);
    }
    int index = 0;
    for (int y = Map.MapCellY; y < Map.MapCellY + Map.MapCellHeight; ++y) {
        for (int x = Map.MapCellX; x < Map.MapCellX + Map.MapCellWidth; ++x, ++index) {
            bool reach = false;
            for (int i = 0; i < count && !reach; i++) {
                reach = TF_EMP_Reach_Offset(x - site_x[i], y - site_y[i]) >= 0;
            }
            actions[index] = reach ? DAT_ATTACK : DAT_ATTACK_OUT_OF_RANGE;
        }
    }
    player_info->ActionWithSelectedCount = Map.MapCellWidth * Map.MapCellHeight;
}

// For placing, the plot origin of the ghost at the cell the launcher reported, found as DLLExportClass::Place finds
// it from the same cell.
static CELL TF_Ring_Cursor_Plot(int state, BuildingTypeClass const* type)
{
    int map_x = Map.MapCellX;
    int map_y = Map.MapCellY;
    if (map_x > 0) {
        map_x--;
    }
    if (map_y > 0) {
        map_y--;
    }
    CELL const cell = XY_Cell(map_x + TF_Ring_Cursor_X(state), map_y + TF_Ring_Cursor_Y(state));
    return (CELL)(cell - type->Placement_Ghost_Rows_Above() * MAP_CELL_W);
}

// Notes, once an export, which types each house wants rings for: one of its own selected, the building its player
// is placing, or its EMP Cannons while its player aims the pulse.
void DLLExportClass::Gather_Range_Rings(void)
{
    TFRingWantCount = 0;
    TFRingDotsLeft = TF_RING_DOT_BUDGET;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        HousesType const house = TF_Ring_Player_House(i);
        if (house == HOUSE_NONE) {
            continue;
        }
        if (PlacementType[i] != NULL) {
            TF_Want_Range_Ring(house, RTTI_BUILDING, PlacementType[i]->Type);
        }
        if (TF_Ring_Cursor_Kind(TFRingCursor[i]) == TF_RING_CURSOR_EMP) {
            TF_Want_Range_Ring(house, RTTI_BUILDING, STRUCT_TSPULS);
        }
    }
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass* building = Buildings.Ptr(i);
        if (building != NULL && building->IsActive && !building->IsInLimbo
            && building->Is_Selected_By_Player(building->House) && TF_Range_Ring_Leptons(building) > 0) {
            TF_Want_Range_Ring(building->House->Class->House, RTTI_BUILDING, building->Class->Type);
        }
    }
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass* unit = Units.Ptr(i);
        if (unit != NULL && unit->IsActive && !unit->IsInLimbo && unit->Is_Selected_By_Player(unit->House)
            && TF_Range_Ring_Leptons(unit) > 0) {
            TF_Want_Range_Ring(unit->House->Class->House, RTTI_UNIT, unit->Class->Type);
        }
    }
    TF_Gather_Ring_Shapes(PlacementType);
}

// Half a piece's step rounded down, as scripts/range_ring_art.py centres each piece on its canvas.
static int TF_Ring_Half(int v)
{
    return (v - (v & 1)) / 2;
}

// The steps of each kind in one eighth of a circle ring of this radius, in pixels; returns the reach they trace.
static int TF_Ring_Circle_Counts(int radius, int count[TF_RING_CIRCLE_STEPS])
{
    float const edge = 2.0f * radius * sinf(3.14159f / 32);
    int reach = 0;
    for (int i = 0; i < TF_RING_CIRCLE_STEPS; i++) {
        float const step = sqrtf(
            (float)(TFRingCircleStep[i][0] * TFRingCircleStep[i][0] + TFRingCircleStep[i][1] * TFRingCircleStep[i][1]));
        count[i] = std::max(1, (int)(edge / step + 0.5f));
        reach += count[i] * (TFRingCircleStep[i][0] + TFRingCircleStep[i][1]);
    }
    float const fit = (float)radius / reach;
    reach = 0;
    for (int i = 0; i < TF_RING_CIRCLE_STEPS; i++) {
        count[i] = std::max(1, (int)(count[i] * fit + 0.5f));
        reach += count[i] * (TFRingCircleStep[i][0] + TFRingCircleStep[i][1]);
    }
    return reach;
}

// The octagon's size: its corners sit at (3m, 0) and (2m, 2m), Distance's octagon of reach 3m.
static int TF_Ring_Octagon_Unit(int radius)
{
    return std::max(1, (radius + 1) / 3);
}

static void
TF_Add_Ring_Shape(HousesType house, ObjectClass const* carrier, int x, int y, int radius, bool octagon, bool thin)
{
    if (radius <= 0 || TFRingShapeCount >= TF_RING_SHAPES) {
        return;
    }
    int count[TF_RING_CIRCLE_STEPS];
    TFRingShape& ring = TFRingShapes[TFRingShapeCount++];
    ring.House = house;
    ring.Carrier = carrier;
    ring.X = x;
    ring.Y = y;
    ring.Radius = radius;
    ring.Reach = octagon ? 3 * TF_Ring_Octagon_Unit(radius) : TF_Ring_Circle_Counts(radius, count);
    ring.Octagon = octagon;
    ring.Thin = thin;
    ring.Drawn = false;
}

// Lists every ring this export draws: the ghost of each player placing a building (placing, per player), and each
// object's whose owner wants its type.
static void TF_Gather_Ring_Shapes(BuildingTypeClass* const* placing)
{
    TFRingShapeCount = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        HousesType const house = TF_Ring_Player_House(i);
        if (house == HOUSE_NONE || placing[i] == NULL || !TF_Shows_Range_Rings(house)
            || TF_Ring_Cursor_Kind(TFRingCursor[i]) != TF_RING_CURSOR_PLACING) {
            continue;
        }
        bool octagon = false;
        bool weapon = false;
        BuildingTypeClass const* type = placing[i];
        int const leptons = TF_Range_Ring_Leptons(RTTI_BUILDING, type->Type, &octagon, &weapon);
        COORDINATE const plot = type->Coord_Fixup(Cell_Coord(TF_Ring_Cursor_Plot(TFRingCursor[i], type)));
        int cx = 0;
        int cy = 0;
        Map.Coord_To_Pixel(TF_Range_Ring_Centre(type, BuildingClass::Center_Of_Plot(plot, type->Size), weapon), cx, cy);
        TF_Add_Ring_Shape(house, NULL, cx, cy, leptons * CELL_PIXEL_W / CELL_LEPTON_W, octagon, false);
    }
    if (TFRingWantCount == 0) {
        return;
    }
    for (int i = 0; i < Logic.Count(); i++) {
        ObjectClass const* object = Logic[i];
        if (object == NULL || !object->Is_Techno() || object->IsInLimbo) {
            continue;
        }
        RTTIType const what = object->What_Am_I();
        if (what != RTTI_BUILDING && what != RTTI_UNIT) {
            continue;
        }
        TechnoClass const* techno = (TechnoClass const*)object;
        HousesType const house = techno->House->Class->House;
        int const type = what == RTTI_BUILDING ? ((BuildingClass const*)techno)->Class->Type
                                               : ((UnitClass const*)techno)->Class->Type;
        if (!TF_Ring_Wanted(house, what, type)) {
            continue;
        }
        bool octagon = false;
        bool weapon = false;
        int const radius = TF_Range_Ring_Leptons(techno, &octagon, &weapon) * CELL_PIXEL_W / CELL_LEPTON_W;
        int cx = 0;
        int cy = 0;
        Map.Coord_To_Pixel(TF_Range_Ring_Centre(techno, weapon), cx, cy);
        TF_Add_Ring_Shape(house, object, cx, cy, radius, octagon, what != RTTI_BUILDING);
    }
}

// True when the point, in half pixels, lies inside another of its house's rings, so the outline there is hidden.
static bool TF_Ring_Point_Covered(int ring, int x2, int y2)
{
    TFRingShape const& self = TFRingShapes[ring];
    for (int k = 0; k < TFRingShapeCount; k++) {
        TFRingShape const& other = TFRingShapes[k];
        if (k == ring || other.House != self.House) {
            continue;
        }
        int const dx = std::abs(x2 - 2 * other.X);
        int const dy = std::abs(y2 - 2 * other.Y);
        int const reach = 2 * other.Reach;
        if (other.Octagon ? (2 * std::max(dx, dy) + std::min(dx, dy) < 2 * reach)
                          : ((long long)dx * dx + (long long)dy * dy < (long long)reach * reach)) {
            return true;
        }
    }
    return false;
}

// Draws one TFRLINE piece from start (relative to the ring's centre) along a whole-pixel step; false once the
// export is full.
bool DLLExportClass::Add_Ring_Piece(ObjectClass const* carrier,
                                    int ring,
                                    int x,
                                    int y,
                                    int vx,
                                    int vy,
                                    unsigned int buffer_size)
{
    TFRingShape const& shape = TFRingShapes[ring];
    if (vy < 0 || (vy == 0 && vx < 0)) {
        x += vx;
        y += vy;
        vx = -vx;
        vy = -vy;
    }
    int piece = 0;
    while (piece < TF_RING_LINE_PIECES && (TFRingLinePieces[piece].X != vx || TFRingLinePieces[piece].Y != vy)) {
        piece++;
    }
    if (piece == TF_RING_LINE_PIECES || TFRingDotsLeft <= 0) {
        return false;
    }
    TFRingDotsLeft--;
    return Add_Owner_Overlay(carrier,
                             "TFRLINE",
                             (shape.Thin ? TF_RING_LINE_PIECES : 0) + piece,
                             shape.X + x + TF_Ring_Half(vx),
                             shape.Y + y + TF_Ring_Half(vy),
                             TFRingLinePieces[piece].Canvas,
                             shape.House,
                             shape.House,
                             TF_SORT_RINGS,
                             buffer_size);
}

// Lays count whole-pixel steps (sx, sy) from (x, y), skipping steps inside another ring of the house, each stretch
// as the fewest pieces, longest first; false once the export is full. Moves (x, y) to the run's end.
bool DLLExportClass::Add_Ring_Run(ObjectClass const* carrier,
                                  int ring,
                                  int& x,
                                  int& y,
                                  int sx,
                                  int sy,
                                  int count,
                                  int longest,
                                  unsigned int buffer_size)
{
    TFRingShape const& shape = TFRingShapes[ring];
    while (count > 0) {
        int shown = 0;
        while (
            shown < count
            && !TF_Ring_Point_Covered(ring, 2 * (shape.X + x + shown * sx) + sx, 2 * (shape.Y + y + shown * sy) + sy)) {
            shown++;
        }
        count -= shown;
        for (int run = longest; shown > 0; run = std::max(1, run / 2)) {
            while (shown >= run) {
                if (!Add_Ring_Piece(carrier, ring, x, y, sx * run, sy * run, buffer_size)) {
                    return false;
                }
                x += sx * run;
                y += sy * run;
                shown -= run;
            }
        }
        while (count > 0 && TF_Ring_Point_Covered(ring, 2 * (shape.X + x) + sx, 2 * (shape.Y + y) + sy)) {
            x += sx;
            y += sy;
            count--;
        }
    }
    return true;
}

// Draws one listed ring for its house only, from TFRLINE pieces meeting on whole pixels, hiding what falls inside
// the house's other rings. A reach Distance measures is its octagon; any other a circle, mirrored by eighths.
void DLLExportClass::Add_Ring_Outline(ObjectClass const* carrier, int ring, unsigned int buffer_size)
{
    TFRingShape const& shape = TFRingShapes[ring];
    if (shape.Octagon) {
        int const m = TF_Ring_Octagon_Unit(shape.Radius);
        static int const CORNER[8][2] = {{3, 0}, {2, 2}, {0, 3}, {-2, 2}, {-3, 0}, {-2, -2}, {0, -3}, {2, -2}};
        for (int k = 0; k < 8; k++) {
            int const next = (k + 1) % 8;
            int x = CORNER[k][0] * m;
            int y = CORNER[k][1] * m;
            int const sx = CORNER[next][0] - CORNER[k][0];
            int const sy = CORNER[next][1] - CORNER[k][1];
            if (!Add_Ring_Run(carrier, ring, x, y, sx, sy, m, TF_RING_OCTAGON_LONGEST_RUN, buffer_size)) {
                return;
            }
        }
        return;
    }
    int count[TF_RING_CIRCLE_STEPS];
    int const reach = TF_Ring_Circle_Counts(shape.Radius, count);
    for (int eighth = 0; eighth < 8; eighth++) {
        int const flip_x = (eighth & 1) ? -1 : 1;
        int const flip_y = (eighth & 2) ? -1 : 1;
        bool const swap = (eighth & 4) != 0;
        int x = reach;
        int y = 0;
        for (int i = 0; i < TF_RING_CIRCLE_STEPS; i++) {
            int const sx = -TFRingCircleStep[i][0];
            int const sy = TFRingCircleStep[i][1];
            int tx = (swap ? y : x) * flip_x;
            int ty = (swap ? x : y) * flip_y;
            if (!Add_Ring_Run(carrier,
                              ring,
                              tx,
                              ty,
                              (swap ? sy : sx) * flip_x,
                              (swap ? sx : sy) * flip_y,
                              count[i],
                              TF_RING_CIRCLE_LONGEST_RUN,
                              buffer_size)) {
                return;
            }
            x += sx * count[i];
            y += sy * count[i];
        }
    }
}

// Draws the rings this object carries: its own, and, for the first of a placing player's objects exported, the
// ghost's. Owner only.
void DLLExportClass::Add_Range_Ring(ObjectClass const* object, unsigned int buffer_size)
{
    if (CurrentDrawCount <= 0 || TFRingShapeCount == 0 || TFRingDotsLeft <= 0 || !object->Is_Techno()) {
        return;
    }
    HousesType const house = ((TechnoClass const*)object)->House->Class->House;
    for (int i = 0; i < TFRingShapeCount; i++) {
        TFRingShape& ring = TFRingShapes[i];
        if (!ring.Drawn && (ring.Carrier == object || (ring.Carrier == NULL && ring.House == house))) {
            ring.Drawn = true;
            Add_Ring_Outline(object, i, buffer_size);
        }
    }
}

// TS's blinking power-off sign over a building its owner has powered down, seen by the owner only.
void DLLExportClass::Add_Power_Off_Sign(ObjectClass const* object, unsigned int buffer_size)
{
    enum
    {
        TF_POWER_SIGN_CYCLE = 30, // frames in one blink
        TF_POWER_SIGN_SHOWN = 22, // frames of it the sign shows
        TF_POWER_SIGN_SIZE = 12   // classic pixels: power_button_art.py's 96 px canvas
    };
    if (CurrentDrawCount <= 0 || object->What_Am_I() != RTTI_BUILDING || !((BuildingClass const*)object)->IsPoweredDown
        || Frame % TF_POWER_SIGN_CYCLE >= TF_POWER_SIGN_SHOWN) {
        return;
    }
    BuildingClass const* building = (BuildingClass const*)object;
    int cx = 0;
    int cy = 0;
    Map.Coord_To_Pixel(building->Center_Coord(), cx, cy);
    Add_Owner_Overlay(object,
                      "TFPWROFF",
                      0,
                      cx,
                      cy,
                      TF_POWER_SIGN_SIZE,
                      HOUSE_NONE,
                      building->House->Class->House,
                      TF_SORT_POWER_SIGN,
                      buffer_size);
}

// Draws one frame of shape centred at (x, y) over object, in colour's team colours, seen by owner only and above
// the layer's objects at sort; false when the export is full or nothing was drawn.
bool DLLExportClass::Add_Owner_Overlay(ObjectClass const* object,
                                       char const* shape,
                                       int frame,
                                       int x,
                                       int y,
                                       int size,
                                       HousesType colour,
                                       HousesType owner,
                                       unsigned int sort,
                                       unsigned int buffer_size)
{
    unsigned int memory_needed = sizeof(CNCObjectListStruct);
    memory_needed += (TotalObjectCount + CurrentDrawCount + 10) * sizeof(CNCObjectStruct);
    if (memory_needed >= buffer_size) {
        return false;
    }
    int const drawn = CurrentDrawCount;
    DLL_Draw_Intercept(frame, x, y, size, size, SHAPE_WIN_REL | SHAPE_CENTER, object, DIR_N, 0x0100, shape, colour);
    if (CurrentDrawCount == drawn) {
        return false;
    }
    CNCObjectStruct& out = ObjectList->Objects[TotalObjectCount + drawn];
    out.VisibleFlags = 1U << owner;
    out.IsSelectable = false;
    out.SortOrder = (ExportLayer << 29) + sort;
    return true;
}

void DLLExportClass::Cell_Class_Draw_It(CNCDynamicMapStruct* dynamic_map,
                                        int& entry_index,
                                        CellClass* cell_ptr,
                                        int xpixel,
                                        int ypixel,
                                        bool debug_output)
{
    /*
    **
    **  Based on CellClass::Draw_It and SmudgeTypeClass::Draw_It
    **
    **
    */

    CELL cell = cell_ptr->Cell_Number();

    // TF: TS aprons are drawn from their standing building, not map state, ahead of the smudge and overlay
    // entries so bibs and ore draw over them; a cloaked building's apron shows only to its own side.
    {
        int pick = -1;
        int pick_tx = 0;
        int pick_ty = 0;
        bool pick_inside = false;
        BuildingClass* pick_owner = NULL;
        TFApronStamp const* stamp = TF_Apron_Stamp(cell);
        for (int a = 0; stamp != NULL && a < TF_APRON_TYPES; a++) {
            BuildingClass* apron_owner = stamp->Owner[a];
            // Trap: a save loaded at the same frame and building count keeps the stamps, so recheck the owner.
            if (apron_owner == NULL || !apron_owner->IsActive || apron_owner->IsInLimbo
                || *apron_owner != TFAprons[a].owner || !TF_Ground_Art_Shows(apron_owner, true)) {
                continue;
            }
            const SmudgeTypeClass& apron_type = SmudgeTypeClass::As_Reference(TFAprons[a].apron);
            int tx = stamp->Tile[a] % apron_type.Width;
            int ty = stamp->Tile[a] / apron_type.Width;
            bool inside = (TFAprons[a].off_x + tx) < apron_owner->Class->Width()
                          && (TFAprons[a].off_y + ty) < apron_owner->Class->Height();
            if (pick < 0 || (inside && !pick_inside)) {
                pick = a;
                pick_tx = tx;
                pick_ty = ty;
                pick_inside = inside;
                pick_owner = apron_owner;
            }
        }
        if (pick >= 0) {
            const SmudgeTypeClass& apron_type = SmudgeTypeClass::As_Reference(TFAprons[pick].apron);
            CNCDynamicMapEntryStruct& apron_entry = dynamic_map->Entries[entry_index++];

            strncpy(apron_entry.AssetName, apron_type.IniName, CNC_OBJECT_ASSET_NAME_LENGTH);
            apron_entry.AssetName[CNC_OBJECT_ASSET_NAME_LENGTH - 1] = 0;
            apron_entry.Type = (short)OVERLAY_V12;
            apron_entry.Owner = (char)pick_owner->Owner();
            apron_entry.DrawFlags = SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_GHOST;
            apron_entry.PositionX = xpixel + (CELL_PIXEL_W >> 1);
            apron_entry.PositionY = ypixel + (CELL_PIXEL_H >> 1);
            apron_entry.Width = CELL_PIXEL_W;
            apron_entry.Height = CELL_PIXEL_H;
            apron_entry.CellX = Cell_X(cell);
            apron_entry.CellY = Cell_Y(cell);
            apron_entry.ShapeIndex = (unsigned short)(pick_tx + pick_ty * apron_type.Width);
            apron_entry.IsSmudge = false;
            apron_entry.IsOverlay = true;
            apron_entry.IsResource = false;
            apron_entry.IsSellable = false;
            apron_entry.IsTheaterShape = true;
            apron_entry.IsFlag = false;
        }
    }

    /*
    **	Redraw any smudge.
    */
    // TF: apron smudges never go out as smudge entries: the launcher has no smudge asset by that name.
    if (cell_ptr->Smudge != SMUDGE_NONE && !Is_TS_Apron_Smudge(cell_ptr->Smudge)) {
        // SmudgeTypeClass::As_Reference(Smudge).Draw_It(x, y, SmudgeData);

        const SmudgeTypeClass& smudge_type = SmudgeTypeClass::As_Reference(cell_ptr->Smudge);

        // TF: a cloaked building's bib is drawn only for its own side, so it can't betray a cloaked base; the smudge
        // stays and still blocks placement (docs/stealth-generator-spec.md).
        bool tf_hide_bib = false;
        if (smudge_type.IsBib && smudge_type.Width > 0) {
            int tf_col = cell_ptr->SmudgeData % smudge_type.Width;
            int tf_row = cell_ptr->SmudgeData / smudge_type.Width;
            int tf_top_left = (int)cell - tf_col - tf_row * MAP_CELL_W;
            BuildingClass* tf_owner = NULL;
            for (int tf_r = 0; tf_r < 4 && tf_owner == NULL; tf_r++) {
                for (int tf_c = 0; tf_c < smudge_type.Width; tf_c++) {
                    int tf_probe = tf_top_left - tf_r * MAP_CELL_W + tf_c;
                    if (tf_probe < 0 || tf_probe >= MAP_CELL_TOTAL) {
                        continue;
                    }
                    BuildingClass* tf_occ = Map[(CELL)tf_probe].Cell_Building();
                    if (tf_occ == NULL) {
                        continue;
                    }
                    if (tf_owner == NULL) {
                        tf_owner = tf_occ;
                    }
                    if (!TF_Ground_Art_Shows(tf_occ, false)) {
                        tf_owner = tf_occ;
                        tf_hide_bib = true;
                        break;
                    }
                }
            }
        }

        if (!tf_hide_bib && smudge_type.Get_Image_Data() != NULL) {

            if (debug_output) {
                IsTheaterShape = true;
                Debug_Write_Shape_Type(&smudge_type, 0);
                IsTheaterShape = false;
            }

            CNCDynamicMapEntryStruct& smudge_entry = dynamic_map->Entries[entry_index++];

            strncpy(smudge_entry.AssetName, smudge_type.IniName, CNC_OBJECT_ASSET_NAME_LENGTH);
            smudge_entry.Type = (short)cell_ptr->Smudge;
            smudge_entry.Owner = (char)cell_ptr->Owner;
            smudge_entry.DrawFlags = SHAPE_WIN_REL; // Looks like smudges are drawn top left
            smudge_entry.PositionX = xpixel;
            smudge_entry.PositionY = ypixel;
            smudge_entry.Width = Get_Build_Frame_Width(smudge_type.Get_Image_Data());
            smudge_entry.Height = Get_Build_Frame_Height(smudge_type.Get_Image_Data());
            smudge_entry.CellX = Cell_X(cell);
            smudge_entry.CellY = Cell_Y(cell);
            smudge_entry.ShapeIndex = cell_ptr->SmudgeData;
            smudge_entry.IsSmudge = true;
            smudge_entry.IsOverlay = false;
            smudge_entry.IsResource = false;
            smudge_entry.IsSellable = false;
            smudge_entry.IsTheaterShape = true; // Smudges are always theater-specific
            smudge_entry.IsFlag = false;
        }
    }

    /*
    **	Draw the overlay object.
    */
    if (cell_ptr->Overlay != OVERLAY_NONE) {
        // OverlayTypeClass const & otype = OverlayTypeClass::As_Reference(Overlay);
        // IsTheaterShape = (bool)otype.IsTheater;
        // CC_Draw_Shape(otype.Get_Image_Data(), OverlayData, (x+(CELL_PIXEL_W>>1)), (y+(CELL_PIXEL_H>>1)),
        // WINDOW_TACTICAL, SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_GHOST, NULL, Map.UnitShadow); IsTheaterShape = false;

        const OverlayTypeClass& overlay_type = OverlayTypeClass::As_Reference(cell_ptr->Overlay);

        // TF: a standing RA2 wall the map's picture draws whole goes out as nothing.
        if (overlay_type.Get_Image_Data() != NULL && !TF_Ts_Wall_Hidden(cell)) {

            CNCDynamicMapEntryStruct& overlay_entry = dynamic_map->Entries[entry_index++];

            if (debug_output) {
                IsTheaterShape = (bool)overlay_type.IsTheater;
                Debug_Write_Shape_Type(&overlay_type, 0);
                IsTheaterShape = false;
            }

            strncpy(overlay_entry.AssetName, overlay_type.IniName, CNC_OBJECT_ASSET_NAME_LENGTH);
            // TF: TD's theatres' tilesets lack TIB01 and draw Tiberium from TI1 to TI12, one fixed pick per cell.
            if (cell_ptr->Overlay == OVERLAY_TIB01 && Scen.Theater >= THEATER_DESERT) {
                snprintf(overlay_entry.AssetName,
                         CNC_OBJECT_ASSET_NAME_LENGTH,
                         "TI%u",
                         1 + ((unsigned)cell * 2654435761u >> 20) % 12);
            }
            // TF: Tiberium goes out as GEMS3, whose radar pip is green (TS's blue and RA2's gems as GEMS1, RA2's ore
            // as GOLD1), and TS walls as BRIK for the launcher's wall and sell rules. AssetName draws the real art.
            overlay_entry.Type = (cell_ptr->Overlay == OVERLAY_TSTIBB || cell_ptr->Overlay == OVERLAY_RA2GEMS)
                                     ? (short)OVERLAY_GEMS1
                                     : (cell_ptr->Overlay == OVERLAY_RA2ORE)
                                     ? (short)OVERLAY_GOLD1
                                     : TF_Is_Tiberium(cell_ptr->Overlay)
                                     ? (short)OVERLAY_GEMS3
                                     : (cell_ptr->Overlay == OVERLAY_TSWALL || cell_ptr->Overlay == OVERLAY_TSNWALL)
                                     ? (short)OVERLAY_BRICK_WALL
                                     : (short)cell_ptr->Overlay;
            overlay_entry.Owner = (char)cell_ptr->Owner;
            overlay_entry.DrawFlags =
                SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_GHOST; // Looks like overlays are drawn centered and translucent
            overlay_entry.PositionX = xpixel + (CELL_PIXEL_W >> 1);
            overlay_entry.PositionY = ypixel + (CELL_PIXEL_H >> 1);
            overlay_entry.Width = Get_Build_Frame_Width(overlay_type.Get_Image_Data());
            overlay_entry.Height = Get_Build_Frame_Height(overlay_type.Get_Image_Data());
            // TF: the launcher scales an overlay's art to this size; TS Tiberium's and RA2 ore's spill over its cell.
            if (TF_Is_Laid_Tiberium(cell_ptr->Overlay)) {
                overlay_entry.Width = overlay_entry.Height = TF_TS_TIBERIUM_CANVAS;
            }
            // TF: a fallen TS bridge's or collapsed cliff's cell, cracked or broken TS ice, or a cell a fallen RA2 wall
            // covered, draws its map's art as a one-cell overlay.
            char const* span_art = NULL;
            int span_frame = 0;
            bool span = ((cell_ptr->Overlay == OVERLAY_TSSPANW || cell_ptr->Overlay == OVERLAY_TSSPANR
                          || cell_ptr->Overlay == OVERLAY_TSSPANC || cell_ptr->Overlay == OVERLAY_TSCLIFF)
                         && TF_Ts_Span_Art(cell, span_art, span_frame))
                        || TF_Ts_Ice_Art(cell, span_art, span_frame)
                        || (cell_ptr->Overlay == OVERLAY_TSSPANC && TF_Ts_Wall_Art(cell, span_art, span_frame));
            if (span) {
                span_art = TF_Art_Bank(span_art, span_frame);
                strncpy(overlay_entry.AssetName, span_art, CNC_OBJECT_ASSET_NAME_LENGTH);
                overlay_entry.Type = (short)OVERLAY_V12;
                overlay_entry.Width = overlay_entry.Height = ICON_PIXEL_W;
            }
            overlay_entry.CellX = Cell_X(cell);
            overlay_entry.CellY = Cell_Y(cell);
            // TF: TS Tiberium and RA2 ore draw one of several layouts per cell; a fallen span, its cell's frame.
            overlay_entry.ShapeIndex = span ? span_frame
                                       : TF_Is_Laid_Tiberium(cell_ptr->Overlay)
                                           ? TF_Ts_Tiberium_Frame(cell, cell_ptr->OverlayData)
                                           : cell_ptr->OverlayData;
            overlay_entry.IsSmudge = false;
            overlay_entry.IsOverlay = true;
            // TF: OVERLAY_TIB01 lies outside the vanilla ore and gem range. Its entry already goes out as
            // GEMS3, so this test only matters if that remap changes.
            overlay_entry.IsResource =
                (overlay_entry.Type >= OVERLAY_GOLD1 && overlay_entry.Type <= OVERLAY_GEMS4)
                || overlay_entry.Type == OVERLAY_TIB01;
            overlay_entry.IsSellable =
                (overlay_entry.Type >= OVERLAY_SANDBAG_WALL && overlay_entry.Type <= OVERLAY_WOOD_WALL)
                || overlay_entry.Type == OVERLAY_FENCE;
            overlay_entry.IsTheaterShape = (bool)overlay_type.IsTheater;
            overlay_entry.IsFlag = false;
        }
    }

    if (cell_ptr->IsFlagged) {

        const void* image_data = MFCD::Retrieve("FLAGFLY.SHP");
        if (image_data != NULL) {

            CNCDynamicMapEntryStruct& flag_entry = dynamic_map->Entries[entry_index++];

            strncpy(flag_entry.AssetName, "FLAGFLY", CNC_OBJECT_ASSET_NAME_LENGTH);
            flag_entry.AssetName[CNC_OBJECT_ASSET_NAME_LENGTH - 1] = 0;
            flag_entry.Type = -1;
            flag_entry.Owner = cell_ptr->Owner;
            flag_entry.DrawFlags = SHAPE_CENTER | SHAPE_GHOST | SHAPE_FADING;
            flag_entry.PositionX = xpixel + (ICON_PIXEL_W / 2);
            flag_entry.PositionY = ypixel + (ICON_PIXEL_H / 2);
            flag_entry.Width = Get_Build_Frame_Width(image_data);
            flag_entry.Height = Get_Build_Frame_Height(image_data);
            flag_entry.CellX = Cell_X(cell);
            flag_entry.CellY = Cell_Y(cell);
            flag_entry.ShapeIndex = Frame % 14;
            flag_entry.IsSmudge = false;
            flag_entry.IsOverlay = false;
            flag_entry.IsResource = false;
            flag_entry.IsSellable = false;
            flag_entry.IsTheaterShape = false;
            flag_entry.IsFlag = true;
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Glyphx_Queue_AI -- Special queue processing for Glyphx multiplayer mode
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 3/12/2019 10:52AM - ST
 **************************************************************************************************/
void DLLExportClass::Glyphx_Queue_AI(void)
{

    //------------------------------------------------------------------------
    //	Move events from the OutList (events generated by this player) into the
    //	DoList (the list of events to execute).
    //------------------------------------------------------------------------
    while (OutList.Count) {
        OutList.First().IsExecuted = false;
        if (!DoList.Add(OutList.First())) {
            ;
        }
        OutList.Next();
    }

    /*
    ** Based on Execute_DoList in queue.cpp
    **
    ** The events have the ID of the player encoded in them, so no special per-player processing should be needed.
    ** When the event is created, the 'local player' is assumed to be the originator of the event, so PlayerPtr will
    *need
    ** to be swapped out to represent the real originating player prior to any events being created as a result of
    *GlyphX input
    **
    ** ST - 3/12/2019 10:51AM
    */

    for (int i = 0; i < MULTIPLAYER_COUNT; i++) {

        HousesType house;
        HouseClass* housep;

        house = Session.Players[i]->Player.ID;

        housep = HouseClass::As_Pointer(house);

        //.....................................................................
        // If for some reason this house doesn't exist, skip it.
        // Also, if this house has exited the game, skip it.  (The user can
        // generate events after he exits, because the exit event is scheduled
        // at least FrameSendRate*3 frames ahead.  If one system gets these
        // packets & another system doesn't, they'll go out of sync because
        // they aren't checking the CommandCount for that house, since that
        // house isn't connected any more.)
        //.....................................................................
        if (!housep) {
            continue;
        }

        if (!housep->IsHuman) {
            continue;
        }

        //.....................................................................
        //	Loop through all events
        //.....................................................................
        for (int j = 0; j < DoList.Count; j++) {

            if (!DoList[j].IsExecuted && (unsigned)Frame >= DoList[j].Frame) {
                DoList[j].Execute();

                //...............................................................
                //	Mark this event as executed.
                //...............................................................
                DoList[j].IsExecuted = 1;
            }
        }
    }

    //------------------------------------------------------------------------
    //	Clean out the DoList
    //------------------------------------------------------------------------
    while (DoList.Count) {

        //.....................................................................
        //	Discard events that have been executed, OR it's too late to execute.
        //	(This happens if another player exits the game; he'll leave FRAMEINFO
        //	events lying around in my queue.  They won't have been "executed",
        //	because his IPX connection was destroyed.)
        //.....................................................................
        if ((DoList.First().IsExecuted) || ((unsigned)Frame > DoList.First().Frame)) {
            DoList.Next();
        } else {
            break;
        }
    }
}

CarryoverClass Test_CC(CarryoverObjectStruct* cptr)
{
    CarryoverClass cc;

    cc.RTTI = (RTTIType)cptr->RTTI;
    cc.Type.Building =
        (StructType)cptr
            ->Type; // This works regardless of what the RTTI-type and the enum type, because they're all enums. - LLL
    cc.Cell = (CELL)cptr->Cell;
    cc.House = (HousesType)cptr->House;
    cc.Strength = cptr->Strength;

    return cc;
}

/**************************************************************************************************
 * DLLExportClass::Reset_Sidebars -- Init the multiplayer sidebars
 *
 *
 *
 * History: 11/8/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::Store_Carryover_Objects()
{
    if (EventCallback == NULL || Scen.IsToCarryOver == false) {
        return;
    }

    CarryoverObjectStruct* carryover_list = 0;
    CarryoverObjectStruct* carryover_list_tail = 0;

    /*
    **	Record all objects, that are to be part of the carry over set, into the carry over list.
    */
    for (int building_index = 0; building_index < Buildings.Count(); building_index++) {
        BuildingClass* building = Buildings.Ptr(building_index);

        if (building && !building->IsInLimbo && building->Strength > 0) {
            CarryoverClass carryover = CarryoverClass(building);
            CarryoverObjectStruct* cptr = new CarryoverObjectStruct();
            if (cptr) {
                cptr->RTTI = carryover.RTTI;
                cptr->Type = (int)carryover.Type.Building;
                cptr->House = carryover.House;
                cptr->Cell = carryover.Cell;
                cptr->Strength = carryover.Strength;

                CarryoverClass cc = Test_CC(cptr);
                cc;

                if (!carryover_list_tail) {
                    carryover_list = cptr;
                    carryover_list_tail = cptr;
                } else {
                    carryover_list_tail->Next = cptr;
                    carryover_list_tail = cptr;
                }
            }
        }
    }
    for (int unit_index = 0; unit_index < Units.Count(); unit_index++) {
        UnitClass* unit = Units.Ptr(unit_index);

        if (unit && !unit->IsInLimbo && unit->Strength > 0) {
            CarryoverClass carryover = CarryoverClass(unit);
            CarryoverObjectStruct* cptr = new CarryoverObjectStruct();
            if (cptr) {
                cptr->RTTI = carryover.RTTI;
                cptr->Type = (int)carryover.Type.Unit;
                cptr->House = carryover.House;
                cptr->Cell = carryover.Cell;
                cptr->Strength = carryover.Strength;

                CarryoverClass cc = Test_CC(cptr);
                cc;

                if (!carryover_list_tail) {
                    carryover_list = cptr;
                    carryover_list_tail = cptr;
                } else {
                    carryover_list_tail->Next = cptr;
                    carryover_list_tail = cptr;
                }
            }
        }
    }
    for (int infantry_index = 0; infantry_index < Infantry.Count(); infantry_index++) {
        InfantryClass* infantry = Infantry.Ptr(infantry_index);

        if (infantry && !infantry->IsInLimbo && infantry->Strength > 0) {
            CarryoverClass carryover = CarryoverClass(infantry);
            CarryoverObjectStruct* cptr = new CarryoverObjectStruct();
            if (cptr) {
                cptr->RTTI = carryover.RTTI;
                cptr->Type = (int)carryover.Type.Building;
                cptr->House = carryover.House;
                cptr->Cell = carryover.Cell;
                cptr->Strength = carryover.Strength;

                CarryoverClass cc = Test_CC(cptr);
                cc;

                if (!carryover_list_tail) {
                    carryover_list = cptr;
                    carryover_list_tail = cptr;
                } else {
                    carryover_list_tail->Next = cptr;
                    carryover_list_tail = cptr;
                }
            }
        }
    }
    for (int vessel_index = 0; vessel_index < Vessels.Count(); vessel_index++) {
        VesselClass* vessel = Vessels.Ptr(vessel_index);

        if (vessel && !vessel->IsInLimbo && vessel->Strength > 0) {
            CarryoverClass carryover = CarryoverClass(vessel);
            CarryoverObjectStruct* cptr = new CarryoverObjectStruct();
            if (cptr) {
                cptr->RTTI = carryover.RTTI;
                cptr->Type = (int)carryover.Type.Building;
                cptr->House = carryover.House;
                cptr->Cell = carryover.Cell;
                cptr->Strength = carryover.Strength;

                CarryoverClass cc = Test_CC(cptr);
                cc;

                if (!carryover_list_tail) {
                    carryover_list = cptr;
                    carryover_list_tail = cptr;
                } else {
                    carryover_list_tail->Next = cptr;
                    carryover_list_tail = cptr;
                }
            }
        }
    }

    // Make & Send Event
    EventCallbackStruct event;
    event.EventType = CALLBACK_EVENT_STORE_CARRYOVER_OBJECTS;
    event.CarryoverObjects.CarryoverList = carryover_list;
    EventCallback(event);

    // Delete the list
    while (carryover_list) {
        CarryoverObjectStruct* cptr = (CarryoverObjectStruct*)carryover_list->Next;
        delete carryover_list;
        carryover_list = cptr;
    }
}

/**************************************************************************************************
 * DLLExportClass::Reset_Sidebars -- Init the multiplayer sidebars
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 3/14/2019 3:10PM - ST
 **************************************************************************************************/
void DLLExportClass::Reset_Sidebars(void)
{
    for (int i = 0; i < MULTIPLAYER_COUNT; i++) {
        if (i >= Session.Players.Count()) {
            continue;
        }
        if (Session.Players[i] == NULL) {
            continue;
        }
        HouseClass* player_ptr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
        MultiplayerSidebars[i].Init_Clear(player_ptr);
    }
}

/**************************************************************************************************
 * DLLExportClass::Set_Player_Context -- Switch the C&C local player context
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 3/14/2019 3:20PM - ST
 **************************************************************************************************/
bool DLLExportClass::Set_Player_Context(uint64 glyphx_player_id, bool force)
{
    /*
    ** Context never needs to change in single player
    */
    if (GAME_TO_PLAY == GAME_NORMAL) {
        if (PlayerPtr) {
            CurrentObject.Set_Active_Context(PlayerPtr->Class->House);
        }
        return true;
    }

    /*
    ** C&C relies a lot on PlayerPtr, which is a pointer to the 'local' player's house. Historically, in a peer-to-peer
    ** multiplayer game, each player's PlayerPtr pointed to their own local player.
    **
    ** Since much of the IO logic depends on PlayerPtr being the player performing the action, we need to set PlayerPtr
    ** correctly depending on which player generated input or needs output
    */

    for (int i = 0; i < MULTIPLAYER_COUNT; i++) {
        if (GlyphxPlayerIDs[i] == glyphx_player_id) {

            if (!force && i == CurrentLocalPlayerIndex) {
                return true;
            }

            PlayerPtr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
            CurrentObject.Set_Active_Context(PlayerPtr->Class->House);
            CurrentLocalPlayerIndex = i;

            Refresh_Player_Control_Flags();

            return true;
        }
    }

    return false;
}

/**************************************************************************************************
 * DLLExportClass::Reset_Player_Context -- Clear out old player context data
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/16/2019 10:36AM - ST
 **************************************************************************************************/
void DLLExportClass::Reset_Player_Context(void)
{
    CurrentLocalPlayerIndex = 0;
    CurrentObject.Clear_All();
}

/**************************************************************************************************
 * DLLExportClass::Refresh_Player_Control_Flags -- Set the IsPlayerControl flags so that the player
 *																  in context has IsPlayerControl
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/16/2019 10:36AM - ST
 **************************************************************************************************/
void DLLExportClass::Refresh_Player_Control_Flags(void)
{
    for (int i = 0; i < MULTIPLAYER_COUNT; i++) {

        HouseClass* player_ptr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);

        if (player_ptr) {

            if (i == CurrentLocalPlayerIndex && player_ptr->IsHuman) {
                player_ptr->IsPlayerControl = true;
            } else {
                player_ptr->IsPlayerControl = false;
            }
        }
    }
}

/**************************************************************************************************
 * Logic_Switch_Player_Context -- Called when the internal game locic needs to switch player context
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/17/2019 9:45AM - ST
 **************************************************************************************************/
void Logic_Switch_Player_Context(ObjectClass* object)
{
    DLLExportClass::Logic_Switch_Player_Context(object);
}

/**************************************************************************************************
 * DLLExportClass::Logic_Switch_Player_Context -- Called when the internal game locic needs to switch player context
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/17/2019 9:45AM - ST
 **************************************************************************************************/
void DLLExportClass::Logic_Switch_Player_Context(ObjectClass* object)
{
    if (object == NULL) {
        return;
    }

    /*
    ** If it's not a techno, it can't be owned.
    */
    if (!object->Is_Techno()) {
        return;
    }

    TechnoClass* tech = static_cast<TechnoClass*>(object);

    // HousesType house = tech->House->Class->House;
    DLLExportClass::Logic_Switch_Player_Context(tech->House);
}

/**************************************************************************************************
 * Logic_Switch_Player_Context -- Called when the internal game locic needs to switch player context
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/17/2019 9:45AM - ST
 **************************************************************************************************/
void Logic_Switch_Player_Context(HouseClass* object)
{
    DLLExportClass::Logic_Switch_Player_Context(object);
}

/**************************************************************************************************
 * DLLExportClass::Logic_Switch_Player_Context -- Called when the internal game locic needs to switch player context
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/17/2019 9:45AM - ST
 **************************************************************************************************/
void DLLExportClass::Logic_Switch_Player_Context(HouseClass* house)
{
    if (GAME_TO_PLAY == GAME_NORMAL) {
        CurrentObject.Set_Active_Context(PlayerPtr->Class->House);
        return;
    }

    if (house == NULL) {
        return;
    }

    /*
    ** C&C relies a lot on PlayerPtr, which is a pointer to the 'local' player's house. Historically, in a peer-to-peer
    ** multiplayer game, each player's PlayerPtr pointed to their own local player.
    **
    ** Since much of the IO logic depends on PlayerPtr being the player performing the action, we need to set PlayerPtr
    ** correctly depending on which player generated input or needs output
    */

    HousesType house_type = house->Class->House;

    for (int i = 0; i < MULTIPLAYER_COUNT; i++) {

        if (house_type == Session.Players[i]->Player.ID) {

            if (i == CurrentLocalPlayerIndex) {
                return;
            }

            PlayerPtr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
            CurrentObject.Set_Active_Context(PlayerPtr->Class->House);
            CurrentLocalPlayerIndex = i;

            Refresh_Player_Control_Flags();
            return;
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Calculate_Start_Positions -- Calculate the initial view positions for the players
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/16/2019 6/12/2019 3:00PM - ST
 **************************************************************************************************/
void DLLExportClass::Calculate_Start_Positions(void)
{
    if (GAME_TO_PLAY == GAME_NORMAL) {
        MultiplayerStartPositions[0] = Scen.Views[0];
        return;
    }

    HouseClass* player_ptr = PlayerPtr;

    ScenarioInit++;
    COORDINATE old_tac = Map.TacticalCoord;
    for (int i = 0; i < MULTIPLAYER_COUNT; i++) {
        PlayerPtr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
        if (PlayerPtr) {
            int x, y;
            Map.Compute_Start_Pos(x, y);
            MultiplayerStartPositions[i] = XY_Cell(x, y);
            // TF: a co-op mission's players may start with no units, or with some at both ends of the map.
            if (TF_Coop_Mission()) {
                MultiplayerStartPositions[i] =
                    TF_Coop_Start_Cell(PlayerPtr->Class->House, MultiplayerStartPositions[i]);
            }
        }
    }
    Map.TacticalCoord = old_tac;
    ScenarioInit--;

    PlayerPtr = player_ptr;
}

/**************************************************************************************************
 * DLLExportClass::Get_GlyphX_Player_ID -- Get the external GlyphX player ID from the C&C house/player pointer
 *                                         Returns 0 in single player or if player ID isn't found
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/22/2019 6:23PM - ST
 **************************************************************************************************/
__int64 DLLExportClass::Get_GlyphX_Player_ID(const HouseClass* house)
{
    /*
    ** C&C relies a lot on PlayerPtr, which is a pointer to the 'local' player's house. Historically, in a peer-to-peer
    ** multiplayer game, each player's PlayerPtr pointed to their own local player.
    **
    ** Since much of the IO logic depends on PlayerPtr being the player performing the action, we need to set PlayerPtr
    ** correctly depending on which player generated input or needs output
    */

    if (GAME_TO_PLAY == GAME_NORMAL) {
        return 0;
    }

    if (house == NULL) {
        return 0;
    }

    HousesType house_type = house->Class->House;

    for (int i = 0; i < MULTIPLAYER_COUNT; i++) {
        if (house_type == Session.Players[i]->Player.ID) {
            return GlyphxPlayerIDs[i];
        }
    }

    /*
    ** Failure case.
    */
    return 0;
}

/**************************************************************************************************
 * DLLExportClass::Adjust_Internal_View -- Set the internal tactical view to encompass the input coordinates
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/16/2019 3:00PM - ST
 **************************************************************************************************/
void DLLExportClass::Adjust_Internal_View(bool force_ignore_view_constraints)
{
    /*
    ** When legacy rendering is disabled (especially in multiplayer) we can get input coordinates that
    ** fall outside the engine's tactical view. In this case, we need to adjust the tactical view before the
    ** input will behave as expected.
    */

    if (!force_ignore_view_constraints && Legacy_Render_Enabled()) {
        /*
        ** Render view should already be tracking the player's local view
        */
        DisplayClass::IgnoreViewConstraints = false;
        return;
    }

    DisplayClass::IgnoreViewConstraints = true;
}

/**************************************************************************************************
 * DLLExportClass::Get_Current_Context_Sidebar -- Get the sidebar data for the current player context
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 3/14/2019 3:20PM - ST
 **************************************************************************************************/
SidebarGlyphxClass* DLLExportClass::Get_Current_Context_Sidebar(HouseClass* player_ptr)
{
    if (player_ptr) {

        for (int i = 0; i < MULTIPLAYER_COUNT; i++) {
            if (player_ptr == HouseClass::As_Pointer(Session.Players[i]->Player.ID)) {
                return &MultiplayerSidebars[i];
            }
        }
    }
    return &MultiplayerSidebars[CurrentLocalPlayerIndex];
}

SidebarGlyphxClass* Get_Current_Context_Sidebar(HouseClass* player_ptr)
{
    return DLLExportClass::Get_Current_Context_Sidebar(player_ptr);
}

/**************************************************************************************************
 * DLLExportClass::Repair_Mode -- Starts the player's repair mode. All it does here is unselect all units.
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 5/1/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::Repair_Mode(uint64 player_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    Unselect_All();
}

/**************************************************************************************************
 * DLLExportClass::Repair -- Repairs a specific building
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 5/1/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::Repair(uint64 player_id, int object_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    TARGET target = Build_Target(RTTI_BUILDING, object_id);
    if (target != TARGET_NONE) {
        BuildingClass* building = As_Building(target);
        if (building) {
            if (!building->IsActive) {
                GlyphX_Debug_Print("DLLExportClass::Repair -- trying to repair a non-active building");
            } else {

                if (building->Can_Repair() && building->House.Is_Valid()
                    && building->House->Class->House == PlayerPtr->Class->House) {
                    building->Repair(-1);
                }
            }
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Sell_Mode -- Starts the player's sell mode. All it does here is unselect all units.
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 5/1/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::Sell_Mode(uint64 player_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    Unselect_All();
}

/**************************************************************************************************
 * DLLExportClass::Sell -- Sell's a player's speceific building.
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 5/1/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::Sell(uint64 player_id, int object_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    TARGET target = Build_Target(RTTI_BUILDING, object_id);
    if (target != TARGET_NONE) {
        BuildingClass* building = As_Building(target);
        if (building) {
            if (!building->IsActive) {
                GlyphX_Debug_Print("DLLExportClass::Sell -- trying to sell a non-active building");
            } else {
                if (building->Can_Demolish() && building->House.Is_Valid()
                    && building->House->Class->House == PlayerPtr->Class->House) {
                    building->Sell_Back(1);
                }
            }
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Repair_Sell_Cancel -- Ends the player's repair or sell mode. Doesn't do anything right now.
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 5/1/2019 - LLL
 **************************************************************************************************/
void DLLExportClass::Repair_Sell_Cancel(uint64 player_id)
{
    // OutputDebugString("Repair_Sell_Cancel\n");
}

/**************************************************************************************************
 * DLLExportClass::Scatter_Selected -- Scatter the selected units
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 10/15/2019 - SKY
 **************************************************************************************************/
void DLLExportClass::Scatter_Selected(uint64 player_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    if (CurrentObject.Count()) {
        for (int index = 0; index < CurrentObject.Count(); index++) {
            ObjectClass const* tech = CurrentObject[index];

            if (tech != NULL && tech->Can_Player_Move()) {
                OutList.Add(EventClass(EventClass::SCATTER, TargetClass(tech)));
            }
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Select_Next_Unit
 *
 * History: 03.02.2020 MBL
 **************************************************************************************************/
void DLLExportClass::Select_Next_Unit(uint64 player_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    ObjectClass* obj = Map.Next_Object(CurrentObject.Count() ? CurrentObject[0] : NULL);
    if (obj) {
        Unselect_All();
        obj->Select();

        COORDINATE center = Map.Center_Map();
        Map.Flag_To_Redraw(true);
        if (center) {
            On_Center_Camera(PlayerPtr, Coord_X(center), Coord_Y(center));
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Select_Previous_Unit
 *
 * History: 03.02.2020 MBL
 **************************************************************************************************/
void DLLExportClass::Select_Previous_Unit(uint64 player_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    ObjectClass* obj = Map.Prev_Object(CurrentObject.Count() ? CurrentObject[0] : NULL);
    if (obj) {
        Unselect_All();
        obj->Select();

        COORDINATE center = Map.Center_Map();
        Map.Flag_To_Redraw(true);
        if (center) {
            On_Center_Camera(PlayerPtr, Coord_X(center), Coord_Y(center));
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Selected_Guard_Mode
 *
 * History: 03.03.2020 MBL
 **************************************************************************************************/
void DLLExportClass::Selected_Guard_Mode(uint64 player_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    if (CurrentObject.Count()) {
        for (int index = 0; index < CurrentObject.Count(); index++) {
            ObjectClass const* tech = CurrentObject[index];

            if (tech != NULL && tech->Can_Player_Fire()) {
                if (tech->Can_Player_Move()) {
                    OutList.Add(EventClass(TargetClass(tech), MISSION_GUARD_AREA));
                } else {
                    OutList.Add(EventClass(TargetClass(tech), MISSION_GUARD));
                }
            }
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Selected_Stop
 *
 * History: 03.03.2020 MBL
 **************************************************************************************************/
void DLLExportClass::Selected_Stop(uint64 player_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    // Copied from RedAlert/Conquer.cpp - Keyboard_Process() with Options.KeyStop (VK_S)
    if (CurrentObject.Count()) {
        for (int index = 0; index < CurrentObject.Count(); index++) {
            ObjectClass const* tech = CurrentObject[index];

            // TF: the dug-in Tick Tank stops as a tank does.
            if (tech != NULL
                && (tech->Can_Player_Move() || (tech->Can_Player_Fire() && tech->What_Am_I() != RTTI_BUILDING)
                    || (tech->What_Am_I() == RTTI_BUILDING && ((BuildingClass const*)tech)->Is_Dug_In_Tank()))) {
                OutList.Add(EventClass(EventClass::IDLE, TargetClass(tech)));
            }
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Units_Queued_Movement_Toggle
 *
 * History: 03.03.2020 MBL
 **************************************************************************************************/
void DLLExportClass::Units_Queued_Movement_Toggle(uint64 player_id, bool toggle)
{
    // Currently Red Alert only

    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    if (PlayerPtr != NULL) {
        PlayerPtr->IsQueuedMovementToggle = toggle;
    }
}

/**************************************************************************************************
 * DLLExportClass::Team_Units_Formation_Toggle_On
 *
 * History: 03.03.2020 MBL
 **************************************************************************************************/
// extern void Toggle_Formation(void); // Code\RedAlert\Conquer.cpp
extern char FormationEvent; // Code\RedAlert\Conquer.cpp
void DLLExportClass::Team_Units_Formation_Toggle_On(uint64 player_id)
{
    /*
    ** Get the player for this...
    */
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    //
    // Code here copied and modified from Toggle_Formation(), since obj->IsSelected is not supported
    // Replacing with ObjectClass::Is_Selected_By_Player(HouseClass *player);
    //

    int team = MAX_TEAMS;
    int minx = 0x7FFFFFFFL, miny = 0x7FFFFFFF;
    int maxx = 0, maxy = 0;
    int index;
    bool setform = 0;

    TeamFormDataStruct& team_form_data = TeamFormData[PlayerPtr->Class->House];

    //
    // Recording support
    //
    if (Session.Record) {
        FormationEvent = 1;
    }

    /*
    ** Find the first selected object that is a member of a team, and
    ** register his group as the team we're using.  Once we find the team
    ** number, update the 'setform' flag to know whether we should be setting
    ** the formation's offsets, or clearing them.  If they currently have
    ** illegal offsets (as in 0x80000000), then we're setting.
    */
    for (index = 0; index < Units.Count(); index++) {
        UnitClass* obj = Units.Ptr(index);
        if (obj) {
            if (obj->House == PlayerPtr) {
                if (!obj->IsInLimbo) {
                    if (obj->Is_Selected_By_Player(PlayerPtr)) {
                        team = obj->Group;
                        if (team < MAX_TEAMS) {
                            setform = obj->XFormOffset == INVALID_FORMATION;
                            team_form_data.TeamSpeed[team] = SPEED_WHEEL;
                            team_form_data.TeamMaxSpeed[team] = MPH_LIGHT_SPEED;
                            break;
                        }
                    }
                }
            }
        }
    }
    if (team >= MAX_TEAMS) {
        for (index = 0; index < Infantry.Count(); index++) {
            InfantryClass* obj = Infantry.Ptr(index);
            if (obj) {
                if (obj->House == PlayerPtr) {
                    if (!obj->IsInLimbo) {
                        if (obj->Is_Selected_By_Player(PlayerPtr)) {
                            team = obj->Group;
                            if (team < MAX_TEAMS) {
                                setform = obj->XFormOffset == INVALID_FORMATION;
                                team_form_data.TeamSpeed[team] = SPEED_WHEEL;
                                team_form_data.TeamMaxSpeed[team] = MPH_LIGHT_SPEED;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    if (team >= MAX_TEAMS) {
        for (index = 0; index < Vessels.Count(); index++) {
            VesselClass* obj = Vessels.Ptr(index);
            if (obj) {
                if (obj->House == PlayerPtr) {
                    if (!obj->IsInLimbo) {
                        if (obj->Is_Selected_By_Player(PlayerPtr)) {
                            team = obj->Group;
                            if (team < MAX_TEAMS) {
                                setform = obj->XFormOffset == INVALID_FORMATION;
                                team_form_data.TeamSpeed[team] = SPEED_WHEEL;
                                team_form_data.TeamMaxSpeed[team] = MPH_LIGHT_SPEED;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    if (team >= MAX_TEAMS)
        return;
    /*
    ** Now that we have a team, let's go set (or clear) the formation offsets.
    */
    for (index = 0; index < Units.Count(); index++) {
        UnitClass* obj = Units.Ptr(index);
        if (obj && !obj->IsInLimbo && obj->House == PlayerPtr && obj->Group == team) {
            obj->Mark(MARK_CHANGE);
            if (setform) {
                int xc = Cell_X(Coord_Cell(obj->Center_Coord()));
                int yc = Cell_Y(Coord_Cell(obj->Center_Coord()));
                if (xc < minx)
                    minx = xc;
                if (xc > maxx)
                    maxx = xc;
                if (yc < miny)
                    miny = yc;
                if (yc > maxy)
                    maxy = yc;
                if (obj->Class->MaxSpeed < team_form_data.TeamMaxSpeed[team]) {
                    team_form_data.TeamMaxSpeed[team] = obj->Class->MaxSpeed;
                    team_form_data.TeamSpeed[team] = obj->Class->Speed;
                }
            } else {
                obj->XFormOffset = obj->YFormOffset = INVALID_FORMATION;
            }
        }
    }

    for (index = 0; index < Infantry.Count(); index++) {
        InfantryClass* obj = Infantry.Ptr(index);
        if (obj && !obj->IsInLimbo && obj->House == PlayerPtr && obj->Group == team) {
            obj->Mark(MARK_CHANGE);
            if (setform) {
                int xc = Cell_X(Coord_Cell(obj->Center_Coord()));
                int yc = Cell_Y(Coord_Cell(obj->Center_Coord()));
                if (xc < minx)
                    minx = xc;
                if (xc > maxx)
                    maxx = xc;
                if (yc < miny)
                    miny = yc;
                if (yc > maxy)
                    maxy = yc;
                if (obj->Class->MaxSpeed < team_form_data.TeamMaxSpeed[team]) {
                    team_form_data.TeamMaxSpeed[team] = obj->Class->MaxSpeed;
                }
            } else {
                obj->XFormOffset = obj->YFormOffset = INVALID_FORMATION;
            }
        }
    }

    for (index = 0; index < Vessels.Count(); index++) {
        VesselClass* obj = Vessels.Ptr(index);
        if (obj && !obj->IsInLimbo && obj->House == PlayerPtr && obj->Group == team) {
            obj->Mark(MARK_CHANGE);
            if (setform) {
                int xc = Cell_X(Coord_Cell(obj->Center_Coord()));
                int yc = Cell_Y(Coord_Cell(obj->Center_Coord()));
                if (xc < minx)
                    minx = xc;
                if (xc > maxx)
                    maxx = xc;
                if (yc < miny)
                    miny = yc;
                if (yc > maxy)
                    maxy = yc;
                if (obj->Class->MaxSpeed < team_form_data.TeamMaxSpeed[team]) {
                    team_form_data.TeamMaxSpeed[team] = obj->Class->MaxSpeed;
                }
            } else {
                obj->XFormOffset = obj->YFormOffset = INVALID_FORMATION;
            }
        }
    }

    /*
    ** All the units have been counted to find the bounding rectangle and
    ** center of the formation, or to clear their offsets.  Now, if we're to
    ** set them into formation, proceed to do so.  Otherwise, bail.
    */
    if (setform) {
        int centerx = (int)((maxx - minx) / 2) + minx;
        int centery = (int)((maxy - miny) / 2) + miny;

        for (index = 0; index < Units.Count(); index++) {
            UnitClass* obj = Units.Ptr(index);
            if (obj && !obj->IsInLimbo && obj->House == PlayerPtr && obj->Group == team) {
                int xc = Cell_X(Coord_Cell(obj->Center_Coord()));
                int yc = Cell_Y(Coord_Cell(obj->Center_Coord()));

                obj->XFormOffset = xc - centerx;
                obj->YFormOffset = yc - centery;
            }
        }

        for (index = 0; index < Infantry.Count(); index++) {
            InfantryClass* obj = Infantry.Ptr(index);
            if (obj && !obj->IsInLimbo && obj->House == PlayerPtr && obj->Group == team) {
                int xc = Cell_X(Coord_Cell(obj->Center_Coord()));
                int yc = Cell_Y(Coord_Cell(obj->Center_Coord()));

                obj->XFormOffset = xc - centerx;
                obj->YFormOffset = yc - centery;
            }
        }

        for (index = 0; index < Vessels.Count(); index++) {
            VesselClass* obj = Vessels.Ptr(index);
            if (obj && !obj->IsInLimbo && obj->House == PlayerPtr && obj->Group == team) {
                int xc = Cell_X(Coord_Cell(obj->Center_Coord()));
                int yc = Cell_Y(Coord_Cell(obj->Center_Coord()));

                obj->XFormOffset = xc - centerx;
                obj->YFormOffset = yc - centery;
            }
        }
    }
}

// Plays a house's era-correct credit tick to that house's player. In a LAN game only the host simulates,
// so a joiner's tick is addressed to it by player id (docs/known-issues.md).
void TF_Fire_Credit_Tick(HouseClass* house, bool is_up)
{
    if (house == NULL) {
        return;
    }
    VocType voc;
    if (Is_TS_Era(house->ActLike)) {
        voc = is_up ? VOC_TS_MONEY_UP : VOC_TS_MONEY_DOWN;
    } else if (house->ActLike == HOUSE_GOOD || house->ActLike == HOUSE_BAD) {
        voc = is_up ? VOC_TD_MONEY_UP : VOC_TD_MONEY_DOWN;
    } else {
        voc = is_up ? VOC_DLL_MONEY_UP : VOC_DLL_MONEY_DOWN;
    }
    DLLExportClass::On_Sound_Effect(house, (int)voc, "", 1, 0);
}
/**************************************************************************************************
 * CNC_Handle_Debug_Request -- Process a debug input request
 *
 * In:
 *
 *
 * Out:
 *
 *
 * History: 1/7/2019 5:20PM - ST
 **************************************************************************************************/
extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Debug_Request(DebugRequestEnum debug_request_type,
                                                                       uint64 player_id,
                                                                       const char* object_name,
                                                                       int x,
                                                                       int y,
                                                                       bool unshroud,
                                                                       bool enemy)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    switch (debug_request_type) {

    case DEBUG_REQUEST_SPAWN_OBJECT:
        DLLExportClass::Debug_Spawn_Unit(object_name, x, y, enemy);
        break;

    case DEBUG_REQUEST_FORCE_CRASH:
        Debug_Force_Crash = true;
        break;

    case DEBUG_REQUEST_KILL_OBJECT:
        if (strcmp(object_name, "HEAL") == 0) {
            DLLExportClass::Debug_Heal_Unit(x, y);
        } else {
            DLLExportClass::Debug_Kill_Unit(x, y);
        }
        break;

    case DEBUG_REQUEST_END_GAME: {
        bool win = true;

        const char lose[] = "LOSE";
        if (strcmp(lose, object_name) == 0) {
            win = false;
        }

        PlayerWins = win;
        PlayerLoses = !win;
    } break;

    case DEBUG_REQUEST_UNSHROUD:
        Debug_Unshroud = unshroud;
        Map.Flag_To_Redraw(true);
        break;

    case DEBUG_REQUEST_SUPERWEAPON_RECHARGE:
        for (int i = 0; i < SPC_COUNT; ++i) {
            PlayerPtr->SuperWeapon[i].Forced_Charge(true);
        }
        break;

    case DEBUG_REQUEST_END_PRODUCTION: {
        for (int index = 0; index < Factories.Count(); index++) {
            FactoryClass* factory = Factories.Ptr(index);
            if (factory->Get_House()->IsHuman) {
                Factories.Ptr(index)->Force_Complete();
            }
        }
    } break;

    case DEBUG_REQUEST_ADD_RESOURCES: {
        if (object_name) {
            int amount = atoi(object_name);
            PlayerPtr->Credits += amount;
            if (PlayerPtr->Credits < 0) {
                PlayerPtr->Credits = 0;
            }
        }
    } break;

    case DEBUG_REQUEST_UNLOCK_BUILDABLES:
        PlayerPtr->DebugUnlockBuildables = !PlayerPtr->DebugUnlockBuildables;
        PlayerPtr->IsRecalcNeeded = true;
        break;

    case DEBUG_REQUEST_SET_GLOBAL_FLAG:
        Scen.Set_Global_To(x, true);
        break;

    default:
        break;
    }
}

extern "C" __declspec(dllexport) void __cdecl CNC_Handle_Beacon_Request(BeaconRequestEnum beacon_request_type,
                                                                        uint64 player_id,
                                                                        int pixel_x,
                                                                        int pixel_y)
{
    if (!DLLExportClass::Set_Player_Context(player_id)) {
        return;
    }

    // Beacons are only available if legacy rendering is disabled
    if (DLLExportClass::Legacy_Render_Enabled()) {
        return;
    }

    // Only allow one beacon per player
    for (int index = 0; index < Anims.Count(); ++index) {
        AnimClass* anim = Anims.Ptr(index);
        if (anim != NULL && (*anim == ANIM_BEACON || *anim == ANIM_BEACON_VIRTUAL)
            && anim->OwnerHouse == PlayerPtr->Class->House) {
            delete anim;
        }
    }

    OutList.Add(EventClass(
        ANIM_BEACON, PlayerPtr->Class->House, Map.Pixel_To_Coord(pixel_x, pixel_y), PlayerPtr->Get_Allies()));

    // Send sound effect to allies
    for (int index = 0; index < Houses.Count(); ++index) {
        HouseClass* hptr = Houses.Ptr(index);
        if (hptr != NULL && hptr->IsActive && hptr->IsHuman && PlayerPtr->Is_Ally(hptr)) {
            DLLExportClass::On_Sound_Effect(hptr, VOC_BEACON, "", 0, 0);
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Debug_Spawn_All -- Debug spawn all buildable units and structures
 *
 * In:   Object to unlimbo , x & y cell positions
 *
 *
 * Out:  True if unlimbo succeeded
 *
 *
 *
 * History: 1/22/2020 2:57PM - ST
 **************************************************************************************************/
bool DLLExportClass::Try_Debug_Spawn_Unlimbo(TechnoClass* techno, int& cell_x, int& cell_y)
{
    if (techno) {

        int map_cell_x = Map.MapCellX;
        int map_cell_y = Map.MapCellY;
        int map_cell_right = map_cell_x + Map.MapCellWidth;
        int map_cell_bottom = map_cell_y + Map.MapCellHeight;

        map_cell_right =
            min(map_cell_right,
                cell_x + 26); // Generally try to prevent the objects from spawing off the right of the screen

        int try_x = cell_x;
        int try_y = cell_y;

        while (try_y < map_cell_bottom) {

            CELL cell = XY_Cell(try_x, try_y);

            if (techno->Unlimbo(Cell_Coord(cell))) {

                try_x++;
                if (try_x > map_cell_right - 2) {
                    try_x = cell_x; // map_cell_x + 2;
                    try_y++;
                }

                cell_x = try_x;
                cell_y = try_y;
                return true;
            }

            try_x++;
            if (try_x > map_cell_right - 2) {
                try_x = cell_x; // map_cell_x + 2;
                try_y++;
            }
        }

        cell_x = try_x;
        cell_y = try_y;
    }
    return false;
}

/**************************************************************************************************
 * DLLExportClass::Debug_Spawn_All -- Debug spawn all buildable units and structures
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 1/22/2020 2:57PM - ST
 **************************************************************************************************/
void DLLExportClass::Debug_Spawn_All(int x, int y)
{
    int map_cell_x = Map.MapCellX;
    int map_cell_y = Map.MapCellY;

    int map_cell_bottom = map_cell_y + Map.MapCellHeight;

    int origin_x = map_cell_x + 2;
    int origin_y = map_cell_y + 2;

    if (x != 0 || y != 0) {
        CELL screen_cell = Coord_Cell(Map.Pixel_To_Coord(x, y));
        origin_x = Cell_X(screen_cell);
        origin_y = Cell_Y(screen_cell);
    }

    int try_x = origin_x;
    int try_y = origin_y;

    HousesType house = PlayerPtr->Class->House;

    for (StructType sindex = STRUCT_FIRST; sindex < STRUCT_COUNT; sindex++) {
        BuildingTypeClass const& building_type = BuildingTypeClass::As_Reference(sindex);

        if (building_type.Get_Ownable() && building_type.Level != -1) {

            BuildingClass* building = new BuildingClass(building_type, house);
            if (building) {

                try_x = origin_x;
                try_y = origin_y;

                while (try_y < map_cell_bottom) {
                    if (Try_Debug_Spawn_Unlimbo(building, try_x, try_y)) {
                        break;
                    }
                }
            }
        }
    }

    for (UnitType index = UNIT_FIRST; index < UNIT_COUNT; index++) {
        UnitTypeClass const& unit_type = UnitTypeClass::As_Reference(index);

        /*
        **	Fetch the sidebar cameo image for this building.
        */
        if (unit_type.Get_Ownable() && unit_type.Level != -1) {

            UnitClass* unit = (UnitClass*)unit_type.Create_One_Of(PlayerPtr);
            if (unit) {

                try_x = origin_x;
                try_y = origin_y;

                while (try_y < map_cell_bottom) {
                    if (Try_Debug_Spawn_Unlimbo(unit, try_x, try_y)) {
                        break;
                    }
                }
            }
        }
    }

    for (InfantryType index = INFANTRY_FIRST; index < INFANTRY_COUNT; index++) {
        InfantryTypeClass const& infantry_type = InfantryTypeClass::As_Reference(index);

        /*
        **	Fetch the sidebar cameo image for this building.
        */
        if (infantry_type.Get_Ownable() && infantry_type.Level != -1) {

            InfantryClass* inf = (InfantryClass*)infantry_type.Create_One_Of(PlayerPtr);
            if (inf) {

                try_x = origin_x;
                try_y = origin_y;

                while (try_y < map_cell_bottom) {
                    if (Try_Debug_Spawn_Unlimbo(inf, try_x, try_y)) {
                        break;
                    }
                }
            }
        }
    }

    for (AircraftType index = AIRCRAFT_FIRST; index < AIRCRAFT_COUNT; index++) {
        AircraftTypeClass const& aircraft_type = AircraftTypeClass::As_Reference(index);

        /*
        **	Fetch the sidebar cameo image for this building.
        */
        if (aircraft_type.Get_Ownable() && aircraft_type.Level != -1) {

            AircraftClass* air = (AircraftClass*)aircraft_type.Create_One_Of(PlayerPtr);
            if (air) {

                try_x = origin_x;
                try_y = origin_y;

                while (try_y < map_cell_bottom) {
                    if (Try_Debug_Spawn_Unlimbo(air, try_x, try_y)) {
                        break;
                    }
                }
            }
        }
    }

    for (VesselType index = VESSEL_FIRST; index < VESSEL_COUNT; index++) {
        VesselTypeClass const& vessel_type = VesselTypeClass::As_Reference(index);

        /*
        **	Fetch the sidebar cameo image for this building.
        */
        if (vessel_type.Get_Ownable() && vessel_type.Level != -1) {

            VesselClass* boat = (VesselClass*)vessel_type.Create_One_Of(PlayerPtr);
            if (boat) {

                try_x = origin_x;
                try_y = origin_y;

                while (try_y < map_cell_bottom) {
                    if (Try_Debug_Spawn_Unlimbo(boat, try_x, try_y)) {
                        break;
                    }
                }
            }
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Debug_Spawn_Unit -- Debug spawn a unit at the specified location
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 3/14/2019 3:20PM - ST
 **************************************************************************************************/
void DLLExportClass::Debug_Spawn_Unit(const char* object_name, int x, int y, bool enemy)
{
    if (object_name == NULL) {
        return;
    }

    if (strlen(object_name) == 0) {
        return;
    }

    COORDINATE coord = Map.Pixel_To_Coord(x, y);
    CELL cell = Coord_Cell(coord);

    HousesType house = PlayerPtr->Class->House;

    /*
    ** Place all?
    */
    if (stricmp(object_name, "ALLOBJECTS") == 0) {
        Debug_Spawn_All(x, y);
        return;
    }

    /*
    ** If this is for the enemy, find the enemy with the most stuff
    */

    if (enemy) {
        unsigned max_count = 0;
        for (int i = 0; i < Houses.Count(); ++i) {
            const HouseClass* player = Houses.Ptr(i);
            const unsigned count = player->CurUnits + player->CurBuildings + player->CurInfantry + player->CurVessels
                                   + player->CurAircraft;
            if (!PlayerPtr->Is_Ally(player) && (count >= max_count)) {
                house = player->Class->House;
                max_count = count;
            }
        }
    }

    /*
    ** What is this thing?
    */

    StructType structure_type = BuildingTypeClass::From_Name(object_name);
    if (structure_type != STRUCT_NONE) {

        BuildingClass* building = new BuildingClass(structure_type, house);
        if (building) {
            if (!building->Unlimbo(Cell_Coord(cell))) {
                delete building;
            }
        }

#if (0)
        Map.PendingObject = &BuildingTypeClass::As_Reference(structure_type);
        Map.PendingHouse = PlayerPtr->ActLike;
        Map.PendingObjectPtr = Map.PendingObject->Create_One_Of(PlayerPtr);
        if (Map.PendingObjectPtr) {
            Map.Set_Cursor_Pos();
            Map.Set_Cursor_Shape(Map.PendingObject->Occupy_List());

            // OutList.Add(EventClass(EventClass::PLACE, RTTI_BUILDING, (CELL)(cell + Map.ZoneOffset)));
        }
#endif
        return;
    }

    UnitType unit_type = UnitTypeClass::From_Name(object_name);
    if (unit_type != UNIT_NONE) {

        UnitClass* unit = new UnitClass(unit_type, house);
        if (unit) {
            unit->Unlimbo(Map.Pixel_To_Coord(x, y), DIR_N);
        }

        return;
    }

    InfantryType infantry_type = InfantryTypeClass::From_Name(object_name);
    if (infantry_type != INFANTRY_NONE) {

        InfantryClass* inf = new InfantryClass(infantry_type, house);
        if (inf) {
            inf->Unlimbo(Map.Pixel_To_Coord(x, y), DIR_N);
        }
        return;
    }

    AircraftType aircraft_type = AircraftTypeClass::From_Name(object_name);
    if (aircraft_type != AIRCRAFT_NONE) {

        AircraftClass* air = new AircraftClass(aircraft_type, house);
        if (air) {
            air->Unlimbo(Map.Pixel_To_Coord(x, y), DIR_N);
        }
        return;
    }

    VesselType vessel_type = VesselTypeClass::From_Name(object_name);
    if (vessel_type != VESSEL_NONE) {

        VesselClass* boat = new VesselClass(vessel_type, house);
        if (boat != NULL) {

            if (boat->Unlimbo(Map.Pixel_To_Coord(x, y), DIR_N)) {
                boat->Enter_Idle_Mode();
            } else {
                delete boat;
            }
        }
    }

    OverlayType overlay_type = OverlayTypeClass::From_Name(object_name);
    if (overlay_type != OVERLAY_NONE) {
        new OverlayClass(overlay_type, cell);

        return;
    }
}

/**************************************************************************************************
 * DLLExportClass::Debug_Kill_Unit -- Kill a unit at the specified location
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 8/19/2019 3:09PM - ST
 **************************************************************************************************/
void DLLExportClass::Debug_Kill_Unit(int x, int y)
{
    COORDINATE coord = Map.Pixel_To_Coord(x, y);
    CELL cell = Coord_Cell(coord);

    CellClass* cellptr = &Map[cell];

    if (cellptr) {
        ObjectClass* obj = cellptr->Cell_Object();
        static const int debug_damage = 100; // 100 = Incremental damage
        if (obj) {
            int damage = debug_damage;
            obj->Take_Damage(damage, 0, WARHEAD_HE, 0, true);
        } else {
            if (cellptr->Overlay != OVERLAY_NONE) {
                OverlayTypeClass const* optr = &OverlayTypeClass::As_Reference(cellptr->Overlay);
                if (optr->IsTiberium) {
                    cellptr->Reduce_Tiberium(1);
                }
                if (optr->IsWall) {
                    Map[cell].Reduce_Wall(debug_damage);
                }
            }
            if (cellptr->TType == TEMPLATE_BRIDGE1 || cellptr->TType == TEMPLATE_BRIDGE2
                || cellptr->TType == TEMPLATE_BRIDGE1H || cellptr->TType == TEMPLATE_BRIDGE2H
                || cellptr->TType == TEMPLATE_BRIDGE_1A || cellptr->TType == TEMPLATE_BRIDGE_1B
                || cellptr->TType == TEMPLATE_BRIDGE_2A || cellptr->TType == TEMPLATE_BRIDGE_2B
                || cellptr->TType == TEMPLATE_BRIDGE_3A || cellptr->TType == TEMPLATE_BRIDGE_3B) {
                Map.Destroy_Bridge_At(cell);
            }
        }
    }
}

void DLLExportClass::Debug_Heal_Unit(int x, int y)
{
    COORDINATE coord = Map.Pixel_To_Coord(x, y);
    CELL cell = Coord_Cell(coord);

    CellClass* cellptr = &Map[cell];

    if (cellptr) {
        ObjectClass* obj = cellptr->Cell_Object();
        if (obj) {
            obj->Strength = obj->Class_Of().MaxStrength;
        } else {
            if (cellptr->Overlay != OVERLAY_NONE) {
                OverlayTypeClass const* optr = &OverlayTypeClass::As_Reference(cellptr->Overlay);
                if (optr->IsTiberium) {
                    const int cellcount = (int)FACING_COUNT + 1;
                    CellClass* cells[cellcount];
                    cells[0] = cellptr;
                    for (FacingType index = FACING_N; index < FACING_COUNT; index++) {
                        cells[(int)index + 1] = cellptr->Adjacent_Cell(index);
                    }

                    for (int index = 0; index < cellcount; index++) {
                        CellClass* newcell = cells[index];

                        if (newcell != NULL) {
                            if (newcell->Can_Tiberium_Germinate()) {
                                switch (cellptr->Overlay) {
                                case OVERLAY_GOLD1:
                                case OVERLAY_GOLD2:
                                case OVERLAY_GOLD3:
                                case OVERLAY_GOLD4:
                                    new OverlayClass(Random_Pick(OVERLAY_GOLD1, OVERLAY_GOLD4), newcell->Cell_Number());
                                    newcell->OverlayData = 0;
                                    break;

                                case OVERLAY_GEMS1:
                                case OVERLAY_GEMS2:
                                case OVERLAY_GEMS3:
                                case OVERLAY_GEMS4:
                                    new OverlayClass(Random_Pick(OVERLAY_GEMS1, OVERLAY_GEMS4), newcell->Cell_Number());
                                    newcell->OverlayData = 0;
                                    break;

                                default:
                                    break;
                                }
                            } else if (newcell->Land_Type() == LAND_TIBERIUM) {
                                switch (newcell->Overlay) {
                                case OVERLAY_GOLD1:
                                case OVERLAY_GOLD2:
                                case OVERLAY_GOLD3:
                                case OVERLAY_GOLD4:
                                    newcell->OverlayData = MIN(newcell->OverlayData + 1, 11);
                                    newcell->Recalc_Attributes();
                                    newcell->Redraw_Objects();
                                    break;

                                case OVERLAY_GEMS1:
                                case OVERLAY_GEMS2:
                                case OVERLAY_GEMS3:
                                case OVERLAY_GEMS4:
                                    newcell->OverlayData = MIN(newcell->OverlayData + 1, 2);
                                    newcell->Recalc_Attributes();
                                    newcell->Redraw_Objects();
                                    break;

                                default:
                                    break;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Legacy_Render_Enabled -- Is the legacy rendering enabled?
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 4/15/2019 5:46PM - ST
 **************************************************************************************************/
bool DLLExportClass::Legacy_Render_Enabled(void)
{
    // TF: a map bigger than the 128-cell legacy render buffer can't be drawn into it, so it takes the path EA uses
    // for multiplayer: no legacy render, unconstrained view.
    if (TF_Map_Past_Internal_View()) {
        return false;
    }

    if (GAME_TO_PLAY == GAME_GLYPHX_MULTIPLAYER) {
        unsigned int num_humans = 0U;
        for (int i = 0; i < MULTIPLAYER_COUNT; ++i) {
            HouseClass* player_ptr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
            if (player_ptr && player_ptr->IsHuman) {
                if (++num_humans > 1)
                    break;
            }
        }
        return num_humans < 2;
    }

    // return false;
    // TF: CNCDisableLegacyGraphicsOption in Data/XML/GameConstants_Mod.xml removes classic mode. False here
    // would only blank the classic page, never the launcher's toggle (docs/launcher-vs-dll-ownership.md).
    return true;
}

/**************************************************************************************************
 * DLLExportClass::Computer_Message -- Replacement for original Computer_Message function
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 1/27/2020 1:42PM - ST
 **************************************************************************************************/
void DLLExportClass::Computer_Message(bool last_player_taunt)
{
    HousesType house;
    HouseClass* ptr;

    HouseClass* ai_players[MAX_PLAYERS];
    int ai_player_count = 0;

    /*------------------------------------------------------------------------
    Find the computer house that the message will be from
    ------------------------------------------------------------------------*/
    for (house = HOUSE_MULTI1; house < (HOUSE_MULTI1 + MULTIPLAYER_COUNT); house++) {
        ptr = HouseClass::As_Pointer(house);

        if (!ptr || ptr->IsHuman || ptr->IsDefeated) {
            continue;
        }

        ai_players[ai_player_count++] = ptr;
    }

    if (ai_player_count) {
        int ai_player_index = 0;
        if (ai_player_count > 1) {
            ai_player_index = IRandom(0, ai_player_count - 1);
        }

        int taunt_index;
        if (last_player_taunt) {
            taunt_index = 13;
        } else {
            taunt_index = IRandom(0, 12);
        }

        On_Message(ai_players[ai_player_index], "", 15.0f, MESSAGE_TYPE_COMPUTER_TAUNT, taunt_index);
    }
}

/**************************************************************************************************
 * DLLExportClass::Set_Special_Key_Flags --
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 6/27/2019 - JAS
 **************************************************************************************************/
void DLLExportClass::Set_Special_Key_Flags(unsigned char special_key_flags)
{
    SpecialKeyFlags[CurrentLocalPlayerIndex] = special_key_flags;
}

/**************************************************************************************************
 * DLLExportClass::Clear_Special_Key_Flags --
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 6/27/2019 - JAS
 **************************************************************************************************/
void DLLExportClass::Clear_Special_Key_Flags()
{
    SpecialKeyFlags[CurrentLocalPlayerIndex] = 0;
}

/**************************************************************************************************
 * DLLExportClass::Get_Input_Key_State --
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 6/27/2019 - JAS
 **************************************************************************************************/
bool DLLExportClass::Get_Input_Key_State(KeyNumType key)
{
    switch (key) {
    case KN_LCTRL:
        return (SpecialKeyFlags[CurrentLocalPlayerIndex] & INPUT_SPECIAL_KEY_CTRL) != 0;
        break;
    case KN_LSHIFT:
        return (SpecialKeyFlags[CurrentLocalPlayerIndex] & INPUT_SPECIAL_KEY_SHIFT) != 0;
        break;
    case KN_LALT:
        return (SpecialKeyFlags[CurrentLocalPlayerIndex] & INPUT_SPECIAL_KEY_ALT) != 0;
        break;
    default:
        break;
    };

    return false;
}

/**************************************************************************************************
 * Get_Input_Key_State
 *
 * History: 6/27/2019 - JAS
 **************************************************************************************************/
bool DLL_Export_Get_Input_Key_State(KeyNumType key)
{
    return DLLExportClass::Get_Input_Key_State(key);
}

bool DLLSave(Pipe& file)
{
    return DLLExportClass::Save(file);
}

bool DLLLoad(Straw& file)
{
    return DLLExportClass::Load(file);
}

/**************************************************************************************************
 * DLLExportClass::Save --
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 9/10/2019 10:24AM - ST
 **************************************************************************************************/
bool DLLExportClass::Save(Pipe& pipe)
{
    // TF: the marker and save version lead the save, so the launcher can grey out a save this build can't load.
    unsigned int tf_version = TF_Save_Version();
    unsigned int tf_flags = TF_TS_Pack_Present() ? TF_SAVE_TS_PACK : 0;
    pipe.Put(TF_SAVE_MARKER, 4);
    pipe.Put(&tf_version, sizeof(tf_version));
    pipe.Put(&tf_flags, sizeof(tf_flags));

    /*
    ** Version first
    */
    unsigned int version = CNC_DLL_API_VERSION;
    pipe.Put(&version, sizeof(version));

    pipe.Put(MultiplayerStartPositions, sizeof(MultiplayerStartPositions));

    pipe.Put(GlyphxPlayerIDs, sizeof(GlyphxPlayerIDs));

    pipe.Put(&GlyphXClientSidebarWidthInLeptons, sizeof(GlyphXClientSidebarWidthInLeptons));

    pipe.Put(MPlayerIsHuman, sizeof(MPlayerIsHuman));

    pipe.Put(MultiplayerStartPositions, sizeof(MultiplayerStartPositions));

    pipe.Put(PlacementType, sizeof(PlacementType));

    pipe.Put(&OverrideNewUnitsEnabled, sizeof(OverrideNewUnitsEnabled));

    for (int i = 0; i < MAX_PLAYERS; i++) {
        Sidebar_Glyphx_Save(pipe, &MultiplayerSidebars[i]);

        int has_player = false;
        if (i < Session.Players.Count() && Session.Players[i]) {
            has_player = true;
            pipe.Put(&has_player, sizeof(has_player));
            pipe.Put(Session.Players[i], sizeof(NodeNameType));
        } else {
            pipe.Put(&has_player, sizeof(has_player));
        }
    }

    pipe.Put(&Special, sizeof(Special));

    /*
    ** Special case for MPSuperWeaponDisable - store negated value so it defaults to enabled
    */
    bool not_allow_super_weapons = !MPSuperWeaponDisable;
    pipe.Put(&not_allow_super_weapons, sizeof(not_allow_super_weapons));

    /*
    ** Room for save game expansion
    */
    unsigned char padding[4095];
    memset(padding, 0, sizeof(padding));

    pipe.Put(padding, sizeof(padding));

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Load --
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 9/10/2019 10:24AM - ST
 **************************************************************************************************/
bool DLLExportClass::Load(Straw& file)
{
    // TF: the marker, save version and flags Save writes first; any other save, or one that needs the TS-HD pack
    // while it is missing, is refused.
    char tf_marker[4];
    unsigned int tf_version = 0;
    unsigned int tf_flags = 0;
    if (file.Get(tf_marker, sizeof(tf_marker)) != sizeof(tf_marker) || memcmp(tf_marker, TF_SAVE_MARKER, 4) != 0
        || file.Get(&tf_version, sizeof(tf_version)) != sizeof(tf_version) || tf_version != TF_Save_Version()
        || file.Get(&tf_flags, sizeof(tf_flags)) != sizeof(tf_flags)
        || ((tf_flags & TF_SAVE_TS_PACK) && !TF_TS_Pack_Present())) {
        return false;
    }

    unsigned int version = 0;

    if (file.Get(&version, sizeof(version)) != sizeof(version)) {
        return false;
    }

    if (file.Get(MultiplayerStartPositions, sizeof(MultiplayerStartPositions)) != sizeof(MultiplayerStartPositions)) {
        return false;
    }

    if (file.Get(GlyphxPlayerIDs, sizeof(GlyphxPlayerIDs)) != sizeof(GlyphxPlayerIDs)) {
        return false;
    }

    if (file.Get(&GlyphXClientSidebarWidthInLeptons, sizeof(GlyphXClientSidebarWidthInLeptons))
        != sizeof(GlyphXClientSidebarWidthInLeptons)) {
        return false;
    }

    if (file.Get(MPlayerIsHuman, sizeof(MPlayerIsHuman)) != sizeof(MPlayerIsHuman)) {
        return false;
    }

    if (file.Get(MultiplayerStartPositions, sizeof(MultiplayerStartPositions)) != sizeof(MultiplayerStartPositions)) {
        return false;
    }

    if (file.Get(PlacementType, sizeof(PlacementType)) != sizeof(PlacementType)) {
        return false;
    }

    if (file.Get(&OverrideNewUnitsEnabled, sizeof(OverrideNewUnitsEnabled)) != sizeof(OverrideNewUnitsEnabled)) {
        return false;
    }

    if (Is_Aftermath_Installed()) {
        if (Session.Type == GAME_SKIRMISH || Session.Type == GAME_GLYPHX_MULTIPLAYER) {
            bAftermathMultiplayer = NewUnitsEnabled = OverrideNewUnitsEnabled;
        }
    }

    Session.NumPlayers = 0;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        Sidebar_Glyphx_Load(file, &MultiplayerSidebars[i]);

        int has_player = false;
        file.Get(&has_player, sizeof(has_player));

        if (has_player) {
            NodeNameType* who = new NodeNameType;
            file.Get(who, sizeof(NodeNameType));
            Session.Players.Add(who);
            Session.NumPlayers++;
        }
    }

    if (file.Get(&Special, sizeof(Special)) != sizeof(Special)) {
        return false;
    }

    /*
    ** Restore backup
    */
    if (SpecialBackup != NULL) {
        memcpy(SpecialBackup, &Special, sizeof(SpecialClass));
    }

    /*
    ** Special case for MPSuperWeaponDisable - store negated value so it defaults to enabled
    */
    bool not_allow_super_weapons = false;
    if (file.Get(&not_allow_super_weapons, sizeof(not_allow_super_weapons)) != sizeof(not_allow_super_weapons)) {
        return false;
    }
    MPSuperWeaponDisable = !not_allow_super_weapons;

    unsigned char padding[4095];

    if (file.Get(padding, sizeof(padding)) != sizeof(padding)) {
        return false;
    }

    return true;
}

/**************************************************************************************************
 * DLLExportClass::Code_Pointers --
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 9/10/2019 10:24AM - ST
 **************************************************************************************************/
void DLLExportClass::Code_Pointers(void)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
        Sidebar_Glyphx_Code_Pointers(&MultiplayerSidebars[i]);

        if (PlacementType[i]) {
            PlacementType[i] = (BuildingTypeClass*)PlacementType[i]->Type;
        }
    }
}

/**************************************************************************************************
 * DLLExportClass::Decode_Pointers --
 *
 * In:
 *
 * Out:
 *
 *
 *
 * History: 9/10/2019 10:24AM - ST
 **************************************************************************************************/
void DLLExportClass::Decode_Pointers(void)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
        Sidebar_Glyphx_Decode_Pointers(&MultiplayerSidebars[i]);

        if (PlacementType[i]) {
            StructType type = (StructType) reinterpret_cast<unsigned int>(PlacementType[i]);
            PlacementType[i] = NULL;
            if (type >= STRUCT_FIRST && type < STRUCT_COUNT) {

                TechnoTypeClass const* tech = Fetch_Techno_Type(RTTI_BUILDINGTYPE, type);
                if (tech) {
                    BuildingTypeClass* build_type = (BuildingTypeClass*)(tech);
                    if (build_type) {
                        PlacementType[i] = build_type;
                    }
                }
            }
        }
    }
}

void DLL_Code_Pointers(void)
{
    DLLExportClass::Code_Pointers();
}

void DLL_Decode_Pointers(void)
{
    DLLExportClass::Decode_Pointers();
}