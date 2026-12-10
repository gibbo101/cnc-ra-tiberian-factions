#ifndef TF_HIJACK_H
#define TF_HIJACK_H

class HouseClass;
class InfantryClass;
class ObjectClass;
class UnitClass;

// True for the TS Mutant Hijacker, TS's only VehicleThief.
bool TF_Is_Hijacker(InfantryClass const* infantry);

// Whether thief, a Mutant Hijacker, can steal object: an enemy vehicle on the ground (docs/ts-nod-faction.md).
bool TF_Can_Hijack(InfantryClass const* thief, ObjectClass const* object);

// At the end of a cell step on a capture order: in its target's cell, thief takes the vehicle and true comes back,
// and the caller deletes thief. A target it can no longer steal is given up.
bool TF_Hijack_Here(InfantryClass* thief);

// A destroyed hijacked vehicle's Mutant Hijacker steps back out, hurt, for whoever holds the vehicle.
void TF_Hijacker_Escape(UnitClass* unit, bool select);

// The Mutant Hijacker is TS BuildLimit=1: a house holds the cap while one lives or a vehicle it stole does.
bool TF_Hijacker_At_Cap(HouseClass const* house);

#endif
