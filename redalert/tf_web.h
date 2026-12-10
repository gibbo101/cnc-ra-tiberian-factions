#ifndef TF_WEB_H
#define TF_WEB_H

#include "defines.h"

class InfantryClass;
class TechnoClass;
class WarheadTypeClass;

// A net landing at coord (TS Webby=): a strand over each cell within the warhead's WebRadius, and every
// soldier on the ground there, unless IsWebImmune, held for its WebDuration.
void TF_Web_Burst(COORDINATE coord, WarheadTypeClass const* warhead);

// True while a net holds the soldier: it can't move or fire, and draws as TS's WebbedInfantry.
bool TF_Is_Webbed(InfantryClass const* infantry);

// The TSWEBGUY frame a held soldier draws: TS's Struggle sequence, 6 frames, 3 ticks each.
int TF_Webbed_Frame(InfantryClass const* infantry);

// Whether a net can hold target: a soldier on the ground it doesn't already hold. Anything else, ground
// included, gets the missiles.
bool TF_Is_Web_Target(TARGET target);

#endif
