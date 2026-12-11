#ifndef TF_RANGE_RINGS_H
#define TF_RANGE_RINGS_H

class TechnoClass;
class BuildingTypeClass;
enum RTTIType : unsigned char;
typedef unsigned int COORDINATE;

// The type a ring is keyed by: the type itself, or one stand-in for every facing of a building that has several.
int TF_Range_Ring_Type(RTTIType what, int type);

// The radius in leptons of the ring a type or techno shows (docs/range-rings.md), 0 for none: a weapon's range plus
// its barrel offset, as In_Range measures, and octagon set; a field or sensor's radius, a true circle.
int TF_Range_Ring_Leptons(RTTIType what, int type, bool* octagon = NULL);

// As above for an object. packed_reach: a deploy-to-fire vehicle still mobile shows the reach it fires at once set
// down; without it, only a set-down Juggernaut shows its own.
int TF_Range_Ring_Leptons(TechnoClass const* techno, bool* octagon = NULL, bool packed_reach = false);

// Where a ring centres: a weapon's reach (weapon, the octagon) at its fire point, as In_Range measures, and a
// field's or sensor's at the object. The type form is a building not yet standing, centred at centre.
COORDINATE TF_Range_Ring_Centre(TechnoClass const* techno, bool weapon, bool packed_reach = false);
COORDINATE TF_Range_Ring_Centre(BuildingTypeClass const* type, COORDINATE centre, bool weapon);

// True for a vehicle that fires only once set down (TS Artillery, Juggernaut) and the building the Artillery sets
// down as.
bool TF_Deploys_To_Fire(TechnoClass const* techno);

// A launcher's report on mod command 4 of what its player is doing that shows a ring: x carries the mark, y
// TF_Ring_Cursor_Pack's state. Placing carries the ghost's top-left cell as the launcher sends it to place.
const int TF_RING_CURSOR_MARK = 0x7E58;
enum TFRingCursorKind
{
    TF_RING_CURSOR_NONE,
    TF_RING_CURSOR_PLACING,
    TF_RING_CURSOR_EMP
};

inline int TF_Ring_Cursor_Pack(int kind, int x, int y)
{
    return (kind << 24) | ((y & 0xFFF) << 12) | (x & 0xFFF);
}

#endif
