/*
**	The Cyborg Reaper's net (Firestorm [WebMass], Webby=yes), as OpenTS has it (docs/ts-nod-faction.md). A net
**	holds a soldier on the techno's stun timer, which only E.M. Pulses set otherwise, and they never stun infantry.
*/
#include "function.h"
#include "tf_web.h"

enum
{
    WEBBED_FRAMES = 6, // TS [WEBGUY] Struggle=0,6,0
    WEBBED_RATE = 3,
};

// Holds a soldier in a net for frames, unless one already holds it longer (OpenTS InfantryClass::Take_Damage).
static void TF_Web_Infantry(InfantryClass* infantry, int frames)
{
    if (frames <= infantry->StunDuration) {
        return;
    }
    infantry->StunDuration = frames;
    infantry->StunLength = frames;
    infantry->Stop_Driver();
    infantry->Assign_Destination(TARGET_NONE);
    infantry->Mark(MARK_CHANGE);
}

void TF_Web_Burst(COORDINATE coord, WarheadTypeClass const* warhead)
{
    int radius = warhead->WebRadius;
    CELL centre = Coord_Cell(coord);
    for (int y = -radius; y <= radius; y++) {
        for (int x = -radius; x <= radius; x++) {
            if (x * x + y * y > radius * radius) {
                continue;
            }
            CELL cell = XY_Cell(Cell_X(centre) + x, Cell_Y(centre) + y);
            if (!Map.In_Radar(cell)) {
                continue;
            }
            new AnimClass(ANIM_TS_WEB, Coord_Scatter(Cell_Coord(cell), Random_Pick(0, CELL_LEPTON_W / 3)));
            for (ObjectClass* obj = Map[cell].Cell_Occupier(); obj != NULL;) {
                ObjectClass* next = obj->Next;
                if (obj->What_Am_I() == RTTI_INFANTRY && obj->IsActive && obj->Strength > 0) {
                    InfantryClass* infantry = (InfantryClass*)obj;
                    if (!infantry->Class->IsWebImmune && !infantry->Is_Airborne_Jumpjet()) {
                        int variation = warhead->WebDurationVariation;
                        TF_Web_Infantry(infantry, warhead->WebDuration + Random_Pick(-variation, variation));
                    }
                }
                obj = next;
            }
        }
    }
}

bool TF_Is_Webbed(InfantryClass const* infantry)
{
    return (infantry->Is_Immobilized());
}

int TF_Webbed_Frame(InfantryClass const* infantry)
{
    return (((Frame + infantry->ID) / WEBBED_RATE) % WEBBED_FRAMES);
}

bool TF_Is_Web_Target(TARGET target)
{
    if (!Target_Legal(target)) {
        return (false);
    }
    ObjectClass* object = As_Object(target);
    if (object == NULL) {
        return (true);
    }
    if (object->What_Am_I() != RTTI_INFANTRY) {
        return (false);
    }
    InfantryClass const* infantry = (InfantryClass const*)object;
    return (!infantry->Class->IsWebImmune && !infantry->Is_Airborne_Jumpjet() && !TF_Is_Webbed(infantry));
}
