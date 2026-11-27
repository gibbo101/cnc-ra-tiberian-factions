#ifndef TF_GARRISON_H
#define TF_GARRISON_H

class InfantryClass;
class BuildingClass;
class ObjectClass;
class TechnoClass;

// Whether infantry can garrison object: a converted RA2 map's building with room, held by nobody or its own side,
// and a basic rifleman (RA2's Occupier): RA's, TD's or TS's.
bool TF_Can_Garrison(InfantryClass const* infantry, ObjectClass const* object);

// Puts infantry inside building as one of its garrison; the building turns to infantry's side. False when it can't.
bool TF_Garrison_Enter(InfantryClass* infantry, BuildingClass* building);

// Sends infantry, on a capture order to a building it can garrison, to the open cell beside it, remembering the
// building; false for any other destination.
bool TF_Garrison_Redirect(InfantryClass* infantry, TARGET target);

// Forgets every garrison's target and every soldier's walk to a garrison, for a new scenario.
void TF_Garrison_Clear(void);

// Hands an attack order given to a garrisoned building to its soldiers and puts the building back on guard; false
// for a building with no garrison.
bool TF_Garrison_Order(BuildingClass* building);

// True when building's garrison can take an order to attack object: an enemy on the ground in its soldiers' reach.
bool TF_Garrison_Can_Attack(BuildingClass const* building, ObjectClass const* object);

// Sends building's garrison out onto the cells around it; the empty building goes back to Neutral.
void TF_Garrison_Leave(BuildingClass* building);

// The soldiers object holds as a converted RA2 map's garrison; 0 for anything else.
int TF_Garrison_Capacity(ObjectClass const* object);

// True for an object that is a garrisoned building: it fires through its soldiers, so targeting treats it as armed.
bool TF_Garrison_Armed(ObjectClass const* object);

// The threat a garrisoned building poses: its soldiers' combined Risk; -1 for anything else.
int TF_Garrison_Risk(TechnoClass const* techno);

// True for a converted RA2 map's building with soldiers inside.
bool TF_Garrison_Held(BuildingClass const* building);

// Once a tick: each garrisoned building's soldiers fire their own weapons from it at enemies in range, with RA2's
// garrison bonuses (docs/ra2-theatres.md).
void TF_Garrison_AI(void);

#endif
