#ifndef TF_TS_MAPS_H
#define TF_TS_MAPS_H

#include "defines.h"

class CCINIClass;
class Pipe;
class Straw;
class FootClass;
class TechnoClass;
class ObjectClass;
class HouseClass;
class BuildingClass;

// The frame the launcher draws for a cell of TS Tiberium: its growth stage in one of the art's layouts, picked by
// the cell so a field doesn't repeat cell by cell (docs/ts-theatres.md).
int TF_Ts_Tiberium_Frame(CELL cell, int stage);

// True while a TS map plays: one on a TS theatre, or a TS Theatres scenario.
bool TF_Is_Ts_Map(void);

// The Tiberium to plant at cell: what it or a neighbour already holds, else TS green on a TS map, RA2 ore on an RA2
// map and TD's elsewhere.
OverlayType TF_Tiberium_To_Plant(CELL cell);

// The classic-pixel size of TS Tiberium's art canvas: 320 HD pixels, 2.5 cells, so clumps overlap their neighbours.
#define TF_TS_TIBERIUM_CANVAS 60

// An RA2 cell's length on the RA map, in leptons: it has half an RA cell's area.
#define TF_RA2_CELL (CELL_LEPTON_W * 707 / 1000)

// Frames an art name holds, as scripts/ts_official_maps.py ART_BANK splits a map's art.
#define TF_ART_BANK 256

// Reads a TS map's tunnels, bridges, repair huts, destroyable cliffs and ice from its [TF...] sections; a map without
// them leaves everything off.
void TF_Ts_Maps_Read(CCINIClass& ini);

// Forgets the last map's TS sections and everything moving through them.
void TF_Ts_Maps_Clear(void);

// Reads the TS sections again from the playing scenario's file after a saved game loads, then restores the units
// that were inside tunnels and the cracked ice TF_Ts_Maps_Load read.
void TF_Ts_Maps_Reload(void);

// Writes the units inside tunnels and the cracked ice still to refreeze into a saved game.
void TF_Ts_Maps_Save(Pipe& file);

// Reads what TF_Ts_Maps_Save wrote; TF_Ts_Maps_Reload puts it back once the map's sections are read.
void TF_Ts_Maps_Load(Straw& file);

// Once a tick: units into and out of tunnels, ice cracked and refrozen, bridges repaired, zones rebuilt after land
// changed.
void TF_Ts_Maps_AI(void);

// A hit at cell, applied next tick: a wall-destroying or fire warhead cracks TS ice, or breaks it when cracked; an AP
// or HE hit collapses a destroyable cliff and may drop a bridge whole, by RA's bridge rule (Rule.BridgeStrength).
void TF_Ts_Explosion(CELL cell, int damage, WarheadType warhead);

// The art name and frame the launcher draws for a fallen bridge's or collapsed cliff's cell; false for any other.
bool TF_Ts_Span_Art(CELL cell, char const*& art, int& frame);

// A converted RA2 map's wall cell at cell was destroyed: the rest of its group falls, and every cell its picture
// covered draws the map's art without the fallen walls.
void TF_Ts_Wall_Fallen(CELL cell);

// The art name and frame the launcher draws for a cell a fallen RA2 wall's picture covered; false for any other.
bool TF_Ts_Wall_Art(CELL cell, char const*& art, int& frame);

// The art name and frame a map's art set draws frame from: the launcher draws shapes 0-255 only, so the set is split
// into banks of TF_ART_BANK frames, the first under art and the rest under art plus B, C and on.
char const* TF_Art_Bank(char const* art, int& frame);

// Marks a cell a fallen RA2 wall covered, once its own overlay is gone, so the wall's fallen art draws there.
void TF_Ts_Wall_Uncovered(CELL cell);

// True for a standing RA2 wall cell the map's picture still draws whole, which the launcher draws nothing for.
bool TF_Ts_Wall_Hidden(CELL cell);

// A converted RA2 map's building's art name, frame now (its garrisoned picture in colour `held`, else its animation)
// and rectangle; object_art is set for a tech building drawn from object art (docs/ra2-theatres.md).
bool TF_Ra2_Civilian_Draw(CELL plot, bool damaged, int held, int& x, int& y, int& width, int& height, int& frame,
                          char const*& art, bool& object_art);

// The soldiers a converted RA2 map's building at its plot holds as a garrison (RA2's MaxNumberOccupants); 0 for none.
int TF_Ra2_Garrison_Capacity(CELL plot);

// The cells a converted RA2 map's garrison at its plot reaches past RA2's OccupyWeaponRange: half its shorter side.
int TF_Ra2_Garrison_Range_Bonus(CELL plot);

// Where soldier `index` in a converted RA2 map's garrison at its plot fires from: RA2's MuzzleFlash point for it,
// cycled through the building's points, or the plot's centre when it has none.
COORDINATE TF_Ra2_Muzzle_Coord(CELL plot, int index);

// The cells a converted RA2 map's building at its plot occupies, as offsets from the plot ended by REFRESH_EOL: the
// cells under its RA2 foundation and its art. NULL for any other cell.
short const* TF_Ra2_Occupy_List(CELL plot);

// Where range to object is measured from `from`: for a converted RA2 map's building the centre of its cell nearest
// `from`, so a unit beside any part of it is in range; coord for anything else.
COORDINATE TF_Ra2_Range_Coord(ObjectClass const* object, COORDINATE from, COORDINATE coord);

// The selection box of a converted RA2 map's building at its plot, in classic pixels: centred on the plot, out to the
// farther edge of its art each way, so the health bar clears it. False for any other cell.
bool TF_Ra2_Dimensions(CELL plot, int& width, int& height);

// The converted RA2 map's building whose drawn art covers coord, for a click no cell's object answers; NULL for none.
ObjectClass* TF_Ra2_Building_At(COORDINATE coord);

// True for a converted RA2 map's civilian or tech building (STRUCT_RA2CIV, STRUCT_RA2TECH).
bool TF_Is_Ra2_Building(ObjectClass const* object);

// True when house holds a converted RA2 map's Tech Airport, which grants RA2's paratrooper drop ([CAAIRP]
// SuperWeapon=ParaDropSpecial).
bool TF_Ra2_Owns_Tech_Airport(HouseClass const* house);

// The power a converted RA2 map's Tech Power Plant gives its owner: RA2's Power=200 is its Allied plant's, so one
// RA power plant's. Zero for any other building.
int TF_Ra2_Tech_Power(BuildingClass const* building);

// True for a converted RA2 map's tech building, which one engineer captures outright.
bool TF_Is_Ra2_Tech(ObjectClass const* object);

// The type name a converted RA2 map's building at its plot goes to the launcher as, which names it in the tooltip
// (TEXT_STRUCTURE_<name>); NULL for any other.
char const* TF_Ra2_Civilian_Name(CELL plot);

// The art name and frame the launcher draws for cracked or broken TS ice at cell; false when cell has neither.
bool TF_Ts_Ice_Art(CELL cell, char const*& art, int& frame);

// The classic-pixel offset a unit sinking through broken TS ice draws at; false when it isn't sinking.
bool TF_Ts_Sink_Offset(ObjectClass const* object, int& dx, int& dy);

// Where foot should path to reach dest: the mouth of the tunnel that leads on towards it when it should go through
// one, otherwise dest. A unit already on that mouth goes in next tick.
CELL TF_Ts_Tube_Detour(FootClass const* foot, CELL source, CELL dest);

// Whether a mover in mzone at source reaches dest's zone only through tunnels.
bool TF_Ts_Tube_Reaches(MZoneType mzone, CELL source, CELL dest);

// Whether techno is travelling through a tunnel, off the map until it comes out.
bool TF_Ts_In_Tube(TechnoClass const* techno);

// The action a player's foot unit shows over cell: entering a tunnel over a TS tunnel mouth it can reach, else action.
ActionType TF_Ts_Tube_Action(FootClass const* foot, CELL cell, ActionType action);

// Sends foot through the tunnel whose mouth is at or near cell, to the cell past its far mouth; false when none.
bool TF_Ts_Tube_Order(FootClass* foot, CELL cell);

// Called as foot finishes entering a cell: on a tunnel mouth along its way it enters the tunnel, a heavy vehicle on
// TS ice cracks it, and an engineer sent to a repair hut repairs its nearest fallen bridge, each next tick.
void TF_Ts_Cell_Entered(FootClass* foot);

#endif
