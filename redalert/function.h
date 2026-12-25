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

/* $Header: /CounterStrike/FUNCTION.H 2     3/13/97 2:05p Steve_tall $*/
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer                                            *
 *                                                                                             *
 *                    File Name : FUNCTION.H                                                   *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic                                                *
 *                                                                                             *
 *                   Start Date : May 27, 1994                                                 *
 *                                                                                             *
 *                  Last Update : May 27, 1994   [JLB]                                         *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#ifndef FUNCTION_H
#define FUNCTION_H

/*
**	!!!DEFINE!!!  "NDEBUG" if the assertion code is to be !!!REMOVED!!! from the project.
*/
//#define	NDEBUG		// ST - 5/13/2019

//#pragma warn -hid

#include "common/sockets.h" // Must come before windows.h include.

#ifdef _WIN32
//#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#ifdef _WIN32
#define MONOC_H
#endif

#define _MAX_NAME _MAX_FNAME

#define WWMEM_H

#include "common/wwlib32.h"
#include "common/winstub.h"
#include "bench.h"
#include "compat.h"
#include "fixed.h"

// Should be part of WWLIB.H. This is used in JSHELL.CPP.
typedef struct
{
    unsigned char SourceColor;
    unsigned char DestColor;
    unsigned char Fading;
    unsigned char reserved;
} TLucentType;

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>
#include <stdarg.h>
#include <ctype.h>
#include <assert.h>

/*
**	VQ player specific includes.
*/
//#include <vqa32\vqaplay.h>
//#include <vqa32\vqafile.h>

extern bool GameActive;
extern int LParam;

#include <assert.h>
#include "heap.h"
#include "ccfile.h"
#include "monoc.h"
#include "conquer.h"
#include "debug.h"
#include "special.h"
#include "defines.h"
#include "ccini.h"
#include "ccptr.h"

extern int Frame;
CELL Coord_Cell(COORDINATE coord);
bool Is_Refinery_Dock_Cell(CELL cell); // harvester-only refinery dock pad
bool TF_Dev_Rich_Start(void);          // dev: 1,000,000 credits at skirmish start, armed by tf_cheap.flag
bool TF_Dev_AI_Off(void);              // dev: skirmish computer houses do nothing, armed by tf_ai_off.flag
bool Is_TS_Weap_Exit_Cell(CELL cell);  // TS war factory doorstep: kept clear for the leaving vehicle
bool Is_TS_Apron_Cell(CELL cell);      // TS building apron: walkable, never buildable
bool TF_Is_Tiberium(OverlayType overlay);      // TD TIB01, TS green or blue Tiberium, RA2 ore or gems
bool TF_Is_Laid_Tiberium(OverlayType overlay); // TS Tiberium or RA2 ore or gems, drawn in layouts
#if TF_DEV_BUILD
void TF_WF_Log(class BuildingClass const* wf, char const* fmt, ...); // TS war factory hand-offs (tf_mwf.log)
#endif
bool Is_TS_Apron_Smudge(SmudgeType smudge); // ...and the ground art that draws it
bool Is_Refinery_Dock_Busy(CELL cell); // dock pad closed while a truck is attached
class BuildingClass* TS_Refinery_Lane_Owner(CELL cell); // TS refinery dock lane: its docking truck only

#include "palettec.h" //ST 5/13/2019
#include "dialog.h"
#include "house.h"
#include "sidebar.h"
#include "target.h"
#include "team.h" // Team objects.
#include "warhead.h"
#include "weapon.h"
#include "trigtype.h"
#include "trigger.h"  // Trigger event objects.
#include "bullet.h"   // Bullet objects.
#include "terrain.h"  // Terrain objects.
#include "anim.h"     // Animation objects.
#include "template.h" // Icon template objects.
#include "overlay.h"  // Overlay objects.
#include "smudge.h"   // Stains on the terrain objects.
#include "aircraft.h" // Aircraft objects.
#include "unit.h"     // Ground unit objects.
#include "vessel.h"   // Sea unit objects.
#include "infantry.h" // Infantry objects.
#include "score.h"    // Scoring system class.
#include "factory.h"  // Production manager class.

#include "externs.h"
#include "keyframe.h"

extern int Get_CD_Drive(void);
extern void Fatal(char const* message, ...);
extern int TF_Railgun_Beam(bool orange, int sx, int sy, int dx, int dy); // C&C3's railgun shot, an IsRailgun weapon's (tf_railgun.cpp)
extern void TF_Sensor_Tick(void); // announces newly sensed cloaked/buried enemies (building.cpp)
extern bool TF_Is_Sensed(HouseClass const* house, COORDINATE coord); // inside a friendly sensor's range (building.cpp)
extern int TF_Stealth_Field_Cells(StructType type); // a stealth generator's field radius, 0 for others (building.cpp)
extern void TF_Spy_Plane_Senses(HouseClass const* house, COORDINATE coord); // a spy plane photo's stealth reveal
extern void TF_Sensors_Clear(void);                            // forgets the photos and gathered sensors (building.cpp)
extern void TF_Ring_Cursors_Clear(void); // forgets each player's placing and aiming (dllinterface.cpp)
extern void TF_Dev_Tunneller(UnitClass* unit, CELL a, CELL b); // dev: a Sub APC digging to and fro (scenario.cpp)
extern void TF_Dev_Tunneller_Tick(void);
extern void TF_Dev_Cheats_Set(bool on);
extern void TF_Reveal_Whole_Map(HouseClass* house);
extern bool TF_Dev_Cheats(void); // TF dev-cheats runtime gate (see defines.h TF_DEV_BUILD)
extern bool TF_Dev_Reveal(void); // full-map reveal on its own (tf_dev_reveal.flag) even when the other cheats are off
extern bool TF_Has_Standing_Building(HouseClass const* house, StructType first = STRUCT_NONE);
extern long TF_Building_Scan_Bit(int btype); // building Type -> its BScan/ActiveBScan/OldBScan bit
extern bool TF_Is_TS_Tree_Type(TechnoTypeClass const* type); // Prerequisite= names a TS-tree building (house.cpp)
extern StructType TF_TS_Nod_Equivalent(StructType ts_gdi); // TS Nod's building in a TS GDI role (house.cpp)
extern bool TF_Is_TS_Nod_Building(StructType type); // TS Nod's yard, tree, wall and gates (house.cpp)
extern bool TF_Factory_Fits(BuildingClass const* factory, TechnoTypeClass const* type); // side and era (object.cpp)
extern void TF_Sound_Effect_For(HouseClass const* player, VocType voc, COORDINATE coord); // (dllinterface.cpp)
// Faction bits; a sidebar cameo's AssetName suffix names the factions that make it (cameo_variants_build.py).
#define TF_FACTION_ALLIES 0x1
#define TF_FACTION_SOVIET 0x2
#define TF_FACTION_GDI    0x4
#define TF_FACTION_NOD    0x8
#define TF_FACTION_TSGDI  0x10 /* TS GDI's tree; badge code G */
#define TF_FACTION_TSNOD  0x20 /* TS Nod's tree; badge code GN, both TS sides GB */
extern int TF_Entry_Faction_Mask(TechnoTypeClass const* type); // the TF_FACTION_ bits a type is badged with (dllinterface.cpp)
extern int TF_Plug_Layer_Frame(StructType type, int socket, bool damaged); // an Upgrade Centre plug's TSPLUGP frame (building.cpp)
extern unsigned TF_Save_Version(void); // the save version this build writes and loads (saveload.cpp)
#define TF_SAVE_MARKER "TFS2"          // leads the DLL's save data: then TF_Save_Version and TF_SAVE_* flags
#define TF_SAVE_TS_PACK 1u             // flag: the TS-HD-Assets pack was enabled when the game was saved
extern InfantryType TF_Side_Rifleman(TechnoTypeClass const* type); // the crew a TD or TS object leaves (techno.cpp)
extern bool TF_Gate_Lets_Through(FootClass* foot, CELL cell); // opens a friendly gate ahead; true once passable (building.cpp)
extern BuildingClass* TF_Firestorm_Wall_At(CELL cell, HouseClass const* shooter);       // live section stopping shooter's fire (house.cpp)
extern COORDINATE TF_Firestorm_On_Path(COORDINATE from, COORDINATE to, HouseClass const* shooter); // first such wall on a line (house.cpp)
extern void TF_Firestorm_Flare(COORDINATE wall, COORDINATE victim, int height); // TS's spark where something meets the field (house.cpp)
extern bool TF_House_Has_Plug(HouseClass const* house, StructType plug); // addon plug installed in any live building (house.cpp)
extern BuildingClass* TF_House_Plug_Host(HouseClass const* house, StructType plug); // the live building carrying that plug, else NULL (house.cpp)
extern TARGET TF_Hunter_Seeker_Acquire(HouseClass const* house); // pick a random live visible enemy for the Hunter Seeker (aircraft.cpp)
extern bool TF_Is_Dropship_Delivered(UnitTypeClass const* type); // Unit arrives by dropship bay; drives the factory binding, order gates + countdown (house.cpp)
extern bool TF_Bay_Order(RTTIType type, int id); // An order the dropship bay's own factory slot builds (house.cpp)
extern bool TF_Power_Stays_On(char const* ini_name); // A type the power button can't switch, by IniName (building.cpp)
extern BuildingClass* TF_EMP_Launch_Site(HouseClass const* house, CELL cell); // Nearest powered EMP Cannon in range of a target cell, or NULL (house.cpp)
extern int TF_EMP_Live_Cannons(HouseClass const* house,
                               BuildingClass** cannons,
                               int max);         // EMP Cannons able to fire, none on low power (house.cpp)
extern int TF_EMP_Reach(CELL cannon, CELL cell); // squared cell distance from a cannon, or -1 out of reach (house.cpp)
inline int TF_EMP_Reach_Offset(int dx, int dy)   // as TF_EMP_Reach, from the cell's offset to the cannon
{
    int const dist = dx * dx + dy * dy;
    return (dist < TF_EMP_CANNON_RANGE_CELLS * TF_EMP_CANNON_RANGE_CELLS ? dist : -1);
}
const int TF_EMP_CANNONS_MAX = 32;               // the most EMP Cannons a house fires from
extern void TF_EMPulse(CELL center, TechnoClass* source, int spread, int duration); // E.M. Pulse landing: stun, crash and spark within spread cells (house.cpp)
enum { TF_PLACE_BAY = -2 }; // PLACE event cell for "the dropship bay's finished unit" (house.cpp Place_Object)
extern bool TF_Mk2_At_Cap(HouseClass const* house); // House already fields its full Mk. II allowance (house.cpp; heap-counted, CSII fold unsafe)
extern bool TF_DeployKeyBatch; // the deploy key is running its selected-object loop: self-actions answer for each object as if it were alone (dllinterface.cpp)
extern bool TF_Limpet_Attach(TechnoClass* mine, int which); // a limpet mine's shot attaches its drone to the vehicle it targets (techno.cpp)
extern bool TF_Heal_Affects(TechnoClass const* healer, ObjectClass const* target); // the healer's heal changes the target's strength (techno.cpp)
extern void TF_Tiberium_Heal_AI(TechnoClass* techno); // a Tiberium healer standing in Tiberium heals (techno.cpp)
extern void TF_Tiberium_Spill(COORDINATE coord); // a dying Tiberium healer spews Tiberium round coord (techno.cpp)
extern bool TF_Mwar_At_Cap(HouseClass const* house); // House already fields its Mobile War Factory (house.cpp; heap-counted)
extern bool TF_Is_Mobile_War_Factory(UnitType type); // TS GDI's Mobile War Factory or Nod's Fist of Nod (house.cpp)
extern bool TF_Plug_At_Cap(HouseClass const* house); // House already has its Upgrade Center standing (house.cpp)
extern bool TF_Ghost_At_Cap(HouseClass const* house); // House already fields its Ghost Stalker (house.cpp; heap-counted)
// Begin_Production would turn this order away (bay reloading, or the Mk. II, Ghost Stalker or Mobile War
// Factory cap); gates the EVA ack too (house.cpp)
extern bool TF_Delivery_Order_Refused(HouseClass const* house, RTTIType type, int id);
extern int TF_AI_IQ_From_Difficulty(DiffType diff); // lobby difficulty -> AI house IQ tier (behavioural difficulty)
extern bool TFLobbyAIDifficultySet; // true once CNC_Set_Difficulty has delivered this match's lobby value

/*
** For WIN32, replace the assert macro so we get an error on the debugger screen
**  where we can see it.
**
*/
#ifndef __BORLANDC__
#ifdef assert
#undef assert
#endif // assert
void Assert_Failure(const char* expression, int line, const char* file);

#ifdef NDEBUG
#define assert(__ignore) ((void)0)
#else
#define assert(expr) ((expr) ? (void)0 : Assert_Failure(#expr, __LINE__, __FILE__))
#endif // NDEBUG

#endif //__BORLANDC__

extern void Free_Interpolated_Palettes(void);
extern int Load_Interpolated_Palettes(char const* filename, bool add = false);
extern void Rebuild_Interpolated_Palette(unsigned char* interpal);

/*
**	ADATA.CPP
*/
char const* Anim_Name(AnimType anim);

/*
**	ANIM.CPP
*/
void Shorten_Attached_Anims(ObjectClass* obj);
AnimType Anim_From_Name(char const* name);

/*
**	AUDIO.CPP
*/
VocType Voc_From_Name(char const* name);
char const* Speech_Name(VoxType speech);
char const* Voc_Name(VocType voc);
int Sound_Effect(VocType voc,
                 fixed volume = 1,
                 int variation = 1,
                 signed short panvalue = 0,
                 HousesType house = HOUSE_NONE);
// void Speak(VoxType voice); // MBL 02.06.2020
void Speak(VoxType voice, HouseClass* house = NULL, COORDINATE coord = 0);
void Speak_AI(void);
void Stop_Speaking(void);
void Sound_Effect(VocType voc, COORDINATE coord, int variation = 1, HousesType house = HOUSE_NONE);
bool Is_Speaking(void);

/*
**	COMBAT.CPP
*/
int Modify_Damage(int damage, WarheadType warhead, ArmorType armor, int distance);
void Explosion_Damage(COORDINATE coord, int strength, TechnoClass* source, WarheadType warhead);
AnimType Combat_Anim(int damage, WarheadType warhead, LandType land);
void Wide_Area_Damage(COORDINATE coord, LEPTON radius, int damage, TechnoClass* source, WarheadType warhead);

/*
**	CONQUER.CPP
*/
void List_Copy(short const* source, int len, short* dest);
int Get_CD_Index(int cd_drive, int timeout);
int Owner_From_Name(char const* text);
CrateType Crate_From_Name(char const* name);
Rect const Shape_Dimensions(void const* shapedata, int shapenum);
void IPX_Call_Back(void);
bool Is_Demo(void);
bool Is_Counterstrike_Installed(void);
#ifdef FIXIT_CSII //	checked - ajw 9/28/98
bool Is_Aftermath_Installed(void);
#endif

#define ALWAYS_RELOAD_CD 1000

void Center_About_Objects(void);
bool Force_CD_Available(int cd);
void Handle_View(int view, int action = 0);
void Handle_Team(int team, int action = 0);
TechnoTypeClass const* Fetch_Techno_Type(RTTIType type, int id);
char const* Fading_Table_Name(char const* base, TheaterType theater);
void Unselect_All(void);
void Unselect_All_Except(ObjectClass* object);
void Play_Movie(char const* name, ThemeType theme = THEME_NONE, bool clrscrn = true, bool immediate = false);
void Play_Movie(VQType name, ThemeType theme = THEME_NONE, bool clrscrn = true, bool immediate = false);
bool Main_Loop(void);
TheaterType Theater_From_Name(char const* name);
void Main_Game(int argc, char* argv[]);
int VQ_Call_Back(unsigned char* buffer = NULL, int frame = 0);
void Call_Back(void);
char const* Language_Name(char const* basename);
SourceType Source_From_Name(char const* name);
char const* Name_From_Source(SourceType source);
FacingType KN_To_Facing(int input);
void const* Get_Radar_Icon(void const* shapefile, int shapenum, int frames, int zoomfactor);

// TF: draws a line (the Obelisk laser) through DLL_Draw_Line_Intercept for the virtual window in the
// Remastered build, else on LogicPage. Ported from TD's CC_Draw_Line.
void CC_Draw_Line(int x, int y, int x1, int y1, unsigned char color, int frame, WindowNumberType window);
// void CC_Draw_Shape(ObjectClass *object, void const * shapefile, int shapenum, int x, int y, WindowNumberType window,
// ShapeFlags_Type flags, void const * fadingdata=0, void const * ghostdata=0, DirType rotation=DIR_N, long
// scale=0x0100);
void CC_Draw_Shape(void const* shapefile,
                   int shapenum,
                   int x,
                   int y,
                   WindowNumberType window,
                   ShapeFlags_Type flags,
                   void const* fadingdata = 0,
                   void const* ghostdata = 0,
                   DirType rotation = DIR_N);

// Added for draw intercept. ST - 1/17/2019 12:31PM
void CC_Draw_Shape(const ObjectClass* object,
                   void const* shapefile,
                   int shapenum,
                   int x,
                   int y,
                   WindowNumberType window,
                   ShapeFlags_Type flags,
                   void const* fadingdata = 0,
                   void const* ghostdata = 0,
                   DirType rotation = DIR_N,
                   long virtualscale = 0x0100,
                   int width = 0,
                   int height = 0);
void CC_Draw_Shape(const ObjectClass* object,
                   const char* shape_file_name,
                   void const* shapefile,
                   int shapenum,
                   int x,
                   int y,
                   WindowNumberType window,
                   ShapeFlags_Type flags,
                   void const* fadingdata = 0,
                   void const* ghostdata = 0,
                   DirType rotation = DIR_N,
                   long virtualscale = 0x0100,
                   char override_owner = HOUSE_NONE);

// Added for pip draw intercept - SKY
void CC_Draw_Pip(const ObjectClass* object,
                 void const* shapefile,
                 int shapenum,
                 int x,
                 int y,
                 WindowNumberType window,
                 ShapeFlags_Type flags,
                 void const* fadingdata = 0,
                 void const* ghostdata = 0,
                 DirType rotation = DIR_N);

void Go_Editor(bool flag);
char* CC_Get_Shape_Filename(void const* shapeptr);
void CC_Add_Shape_To_Global(void const* shapeptr, char* filename, char code);
void Bubba_Print(char* format, ...);
void Heap_Dump_Check(char* string);
void Dump_Heap_Pointers(void);
unsigned int Disk_Space_Available(void);
void* Hires_Load(char* name);
void Shake_The_Screen(int shakes, HousesType house = HOUSE_NONE);

/*
**	COORD.CPP
*/
short const* Coord_Spillage_List(COORDINATE coord, Rect const& rect, bool nocenter = true);
void Normal_Move_Point(short& x, short& y, register DirType dir, unsigned short distance);
void Move_Point(short& x, short& y, register DirType dir, unsigned short distance);
COORDINATE Coord_Move(COORDINATE start, DirType facing, unsigned short distance);
COORDINATE Coord_Scatter(COORDINATE coord, unsigned distance, bool lock = false);
DirType Direction(CELL cell1, CELL cell2);
DirType Direction(COORDINATE coord1, COORDINATE coord2);
DirType Direction256(COORDINATE coord1, COORDINATE coord2);
DirType Direction8(COORDINATE coord1, COORDINATE coord2);
int Distance(COORDINATE coord1, COORDINATE coord2);
int Distance(TARGET target1, TARGET target2);
short const* Coord_Spillage_List(COORDINATE coord, int maxsize);

/*
**	DEBUG.CPP
*/
void Debug_Key(unsigned input);
void Self_Regulate(void);

/*
**	DISPLAY.CPP
*/
ObjectClass* Best_Object_With_Action(DynamicVectorClass<ObjectClass*>& objects, const ObjectClass* object);
ObjectClass* Best_Object_With_Action(DynamicVectorClass<ObjectClass*>& objects, CELL cell);

ActionType Best_Object_Action(DynamicVectorClass<ObjectClass*>& objects, const ObjectClass* object);
ActionType Best_Object_Action(DynamicVectorClass<ObjectClass*>& objects, CELL cell);

ObjectClass* Best_Object_With_Action(const ObjectClass* object);
ObjectClass* Best_Object_With_Action(CELL cell);

ActionType Best_Object_Action(const ObjectClass* object);
ActionType Best_Object_Action(CELL cell);

/*
**	ENDING.CPP
*/
void GDI_Ending(void);
void Nod_Ending(void);

/*
**	EXPAND.CPP
*/
bool Expansion_Present(void);
bool Expansion_Dialog(void);
bool Expansion_CS_Present(void);
#ifdef FIXIT_CSII //	checked - ajw 9/28/98
bool Expansion_AM_Present(void);
#endif
/*
**	FINDPATH.CPP
*/
int Optimize_Moves(PathType* path, int (*callback)(CELL, FacingType), int threshhold);

/*
**	INI.CPP
*/
void Write_Scenario_INI(char* root);
bool Read_Scenario_INI(char* root, bool fresh = true);
int Scan_Place_Object(ObjectClass* obj, CELL cell);
void Assign_Houses(void);

/*
**	INIBIN.CPP
*/
unsigned int Ini_Binary_Version(void);
bool Read_Scenario_INB(CCFileClass* file, char* root, bool fresh);
bool Valid_Scenario_INB(CCFileClass* file);

/*
**	INICODE.CPP
*/
bool Read_Scenario_INI_Write_INB(char* root, bool fresh);

/*
**	INIT.CPP
*/
void Load_Title_Page(bool visible = false);
unsigned Obfuscate(char const* string);
void Anim_Init(void);
bool Init_Game(int argc, char* argv[]);
bool Select_Game(bool fade = false);
bool Parse_Command_Line(int argc, char* argv[]);
void Parse_INI_File(void);

/*
** JSHELL.CPP
*/
int Load_Picture(char const* filename,
                 BufferClass& scratchbuf,
                 BufferClass& destbuf,
                 unsigned char* palette,
                 PicturePlaneType format);
void* Conquer_Build_Fading_Table(PaletteClass const& palette, void* dest, int color, int frac);
void* Small_Icon(void const* iconptr, int iconnum);
void Set_Window(int window, int x, int y, int w, int h);
int Load_Uncompress(FileClass& file, BufferClass& uncomp_buff, BufferClass& dest_buff, void* reserved_data);
int Translucent_Table_Size(int count);
void* Build_Translucent_Table(PaletteClass const& palette, TLucentType const* control, int count, void* buffer);
void* Conquer_Build_Translucent_Table(PaletteClass const& palette, TLucentType const* control, int count, void* buffer);
void* Make_Fading_Table(PaletteClass const& palette, void* dest, int color, int frac);

/*
**	KEYFBUFF.ASM
*/
void Buffer_Frame_To_Page(int x, int y, int w, int h, void* Buffer, GraphicViewPortClass& view, int flags, ...);

/*
**	MAP.CPP
*/
int Terrain_Cost(CELL cell, FacingType facing);
int Coord_Spillage_Number(COORDINATE coord, int maxsize);

/*
**	MENUS.CPP
*/
void Setup_Menu(int menu, char const* text[], unsigned int field, int index, int skip);
int Check_Menu(int menu, char const* text[], char* selection, int field, int index);
int Do_Menu(char const** strings, bool blue);
extern int UnknownKey;
int Main_Menu(unsigned int timeout);

/*
** MPLAYER.CPP
*/
class ListClass;
GameType Select_MPlayer_Game(void);
void Clear_Listbox(ListClass* list);
void Clear_Vector(DynamicVectorClass<NodeNameType*>* vector);
void Computer_Message(void);
int Surrender_Dialog(int text);
#ifdef FIXIT_VERSION_3 //	Stalemate games.
int Surrender_Dialog(const char* text);
bool Determine_If_Using_DVD();
bool Using_DVD();
#endif
int Abort_Dialog(void);

/*
** NETDLG.CPP
*/
bool Init_Network(void);
void Shutdown_Network(void);
bool Remote_Connect(void);
void Destroy_Connection(int id, int error);
bool Process_Global_Packet(GlobalPacketType* packet, IPXAddressClass* address);
unsigned int Compute_Name_CRC(char* name);
void Net_Reconnect_Dialog(int reconn, int fresh, int oldest_index, unsigned int timeval);

/*
** NULLDLG.CPP
*/
int Init_Null_Modem(SerialSettingsType* settings);
void Shutdown_Modem(void);
void Modem_Signoff(void);
int Test_Null_Modem(void);
int Reconnect_Modem(void);
void Destroy_Null_Connection(int id, int error);
GameType Select_Serial_Dialog(void);
int Com_Scenario_Dialog(bool skirmish = false);
int Com_Show_Scenario_Dialog(void);

void Smart_Printf(char* format, ...);
void Hex_Dump_Data(char* buffer, int length);
void itoh(int i, char* s);

/*
** QUEUE.CPP
*/
bool Queue_Target(TargetClass whom, TARGET target);
bool Queue_Destination(TargetClass whom, TARGET target);
bool Queue_Mission(TargetClass whom, MissionType mission);
bool Queue_Mission(TargetClass whom, MissionType mission, TARGET target, TARGET destination);
bool Queue_Mission(TargetClass whom,
                   MissionType mission,
                   TARGET target,
                   TARGET destination,
                   SpeedType speed,
                   MPHType maxspeed);
bool Queue_Options(void);
bool Queue_Exit(void);
void Queue_AI(void);
void Add_CRC(unsigned int* crc, unsigned int val);

/*
**	REINF.CPP
*/
bool Do_Reinforcements(TeamTypeClass const* team);
bool Create_Special_Reinforcement(HouseClass* house,
                                  TechnoTypeClass const* type,
                                  TechnoTypeClass const* another,
                                  TeamMissionType mission = TMISSION_NONE,
                                  int argument = 0);
int Create_Air_Reinforcement(HouseClass* house,
                             AircraftType air,
                             int number,
                             MissionType mission,
                             TARGET tarcom,
                             TARGET navcom,
                             InfantryType passenger = INFANTRY_NONE);

/*
**	RULES.CPP
*/
bool Is_MCV_Deploy();

/*
**	SAVELOAD.CPP
*/
bool Load_Misc_Values(Straw& file);
bool Save_Misc_Values(Pipe& file);
bool Load_MPlayer_Values(Straw& file);
bool Save_MPlayer_Values(Pipe& file);
bool Get_Savefile_Info(int id, char* buf, unsigned* scenp, HousesType* housep);
bool Load_Game(int id);
bool Load_Game(const char* file_name);
// bool Read_Object (void * ptr, int base_size, int class_size, FileClass & file, void * vtable);  // Original
// Read_Object prototype. ST - 9/17/2019 12:50PM
bool Read_Object(void* ptr, int class_size, FileClass& file, bool has_vtable);
bool Save_Game(int id, char const* descr, bool bargraph = false);
bool Save_Game(const char* file_name, const char* descr);
bool Write_Object(void* ptr, int class_size, FileClass& file);
void Code_All_Pointers(void);
void Decode_All_Pointers(void);
void Dump(void);

/*
** SCENARIO.CPP
*/
void Disect_Scenario_Name(char const* name,
                          int& scenario,
                          ScenarioPlayerType& player,
                          ScenarioDirType& dir,
                          ScenarioVarType& var);
void Post_Load_Game(int load_net);
bool End_Game(void);
bool Read_Scenario(char* root);
bool Start_Scenario(char* root, bool briefing = true);
void Set_Scenario_Difficulty(int difficulty);
HousesType Select_House(void);
void Clear_Scenario(void);
void Do_Briefing(char const* text);
void Do_Lose(void);
void Do_Win(void);
void Do_Restart(void);
void Fill_In_Data(void);
bool Restate_Mission(char const* name, int button1, int button2);
int BGMessageBox(char const* text, int button1, int button2);

/*
**	SCORE.CPP
*/
char const* Map_Selection(void);
void Bit_It_In(int x,
               int y,
               int w,
               int h,
               GraphicBufferClass* src,
               GraphicBufferClass* dest,
               int delay = 0,
               int dagger = 0);
void Call_Back_Delay(int time);
int Alloc_Object(ScoreAnimClass* obj);

/*
**	SPECIAL.CPP
*/
void Special_Dialog(bool simple = false);
char const* Fetch_Password(int caption, int message, int btext = TXT_OK);
#ifdef FIXIT_CSII //	checked - ajw 9/28/98
int Fetch_Difficulty(bool amath = false);
#else
int Fetch_Difficulty(void);
#endif

/*
**	STARTUP.CPP
*/
void Print_Error_End_Exit(char* string);
void Emergency_Exit(int code);

/*
**	SUPPORT.ASM
*/

/*
** TARGET.CPP
*/
TechnoTypeClass const* As_TechnoType(TARGET target);
COORDINATE As_Movement_Coord(TARGET target);
AircraftClass* As_Aircraft(TARGET target, bool check_active = true);
AnimClass* As_Animation(TARGET target, bool check_active = true);
BuildingClass* As_Building(TARGET target, bool check_active = true);
BulletClass* As_Bullet(TARGET target, bool check_active = true);
CELL As_Cell(TARGET target);
COORDINATE As_Coord(TARGET target);
InfantryClass* As_Infantry(TARGET target, bool check_active = true);
TeamClass* As_Team(TARGET target, bool check_active = true);
TeamTypeClass* As_TeamType(TARGET target);
TechnoClass* As_Techno(TARGET target, bool check_active = true);
TriggerClass* As_Trigger(TARGET target, bool check_active = true);
TriggerTypeClass* As_TriggerType(TARGET target);
UnitClass* As_Unit(TARGET target, bool check_active = true);
VesselClass* As_Vessel(TARGET target, bool check_active = true);
bool Target_Legal(TARGET target);
ObjectClass* As_Object(TARGET target, bool check_active = true);

/*
**	TEAMTYPE.CPP
*/
NeedType TeamMission_Needs(TeamMissionType tmtype);

/*
**	TRACKER.CPP
*/
void Detach_This_From_All(TARGET target, bool all = true);

/*
**	TRIGGER.CPP
*/
TriggerClass* Find_Or_Make(TriggerTypeClass* trigtype);

/*
** ULOGIC.CPP
*/
int Terrain_Cost(CELL cell, FacingType facing);

/*
**	VERSION.CPP
*/
char const* Version_Name(void);

/*
**	WEAPON.CPP
*/
WeaponType Weapon_From_Name(char const* name);
ArmorType Armor_From_Name(char const* name);

/*
** Egos.CPP
*/
void Show_Who_Was_Responsible(void);

//
// We need to know when the visible page changes
// ST - 1/4/2019 10:31AM
//
void Blit_Hid_Page_To_Seen_Buff(void);
extern bool RunningAsDLL;
extern bool RunningFromEditor;

#include "inline.h"

/*
**	These declarations ensure that the templates will be expanded for these specified
**	types. Doing this is required because some of the body functions for this template class
**	are located in a .CPP module. Doing so results in faster compilation but requires declarations
**	such as this for all types that will be required. There are no actual objects of with these
**	names ever created, however there are other objects of this type (with different names) that
**	are created.
*/
extern CCPtr<AircraftClass> _wefwefy1; // Previus definition was function???
extern CCPtr<AnimClass> y2;
extern CCPtr<BuildingClass> y3;
extern CCPtr<BulletClass> y4;
extern CCPtr<FactoryClass> y5;
extern CCPtr<HouseClass> y6;
extern CCPtr<InfantryClass> y7;
extern CCPtr<OverlayClass> y8;
extern CCPtr<SmudgeClass> y9;
extern CCPtr<TeamClass> y10;
extern CCPtr<TeamTypeClass> y11;
extern CCPtr<TemplateClass> y12;
extern CCPtr<TerrainClass> y13;
extern CCPtr<TriggerClass> y14;
extern CCPtr<TriggerTypeClass> y15;
extern CCPtr<HouseTypeClass> y16;
extern CCPtr<BuildingTypeClass> y17;
extern CCPtr<AircraftTypeClass> y18;
extern CCPtr<InfantryTypeClass> y19;
extern CCPtr<BulletTypeClass> y20;
extern CCPtr<AnimTypeClass> y21;
extern CCPtr<UnitTypeClass> y22;
extern CCPtr<VesselTypeClass> y23;
extern CCPtr<TemplateTypeClass> y24;
extern CCPtr<TerrainTypeClass> y25;
extern CCPtr<OverlayTypeClass> y26;
extern CCPtr<SmudgeTypeClass> y27;

#ifdef REMASTER_BUILD
/*
** Debug output. ST - 6/27/2019 10:00PM
*/
void GlyphX_Debug_Print(const char* debug_text);
#endif

void Disable_Uncompressed_Shapes(void);
void Enable_Uncompressed_Shapes(void);

/*
** Achievement event. ST - 11/11/2019 11:39AM
*/
void On_Achievement_Event(const HouseClass* player_ptr, const char* achievement_type, const char* achievement_reason);

#endif
