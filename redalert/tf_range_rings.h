#ifndef TF_RANGE_RINGS_H
#define TF_RANGE_RINGS_H

class TechnoClass;
class BuildingTypeClass;
enum RTTIType : unsigned char;
typedef unsigned int COORDINATE;

// The type a ring is keyed by: the type itself, or one stand-in for every facing of a building that has several.
int TF_Range_Ring_Type(RTTIType what, int type);

// The radius in leptons of the ring a type or techno shows (docs/range-rings.md), 0 for none: a weapon's range plus
// its barrel offset (weapon set), or a field's, sensor's or superweapon's reach. Octagon is set unless the game
// measures that reach as true distance: only the EMP Cannon, as in TS.
int TF_Range_Ring_Leptons(RTTIType what, int type, bool* octagon = NULL, bool* weapon = NULL);

// As above for an object: a deploy-to-fire vehicle (the Juggernaut) shows its reach only while deployed.
int TF_Range_Ring_Leptons(TechnoClass const* techno, bool* octagon = NULL, bool* weapon = NULL);

// Where a ring centres: a weapon's at its fire point, as In_Range measures, a gap generator's or EMP Cannon's at the
// cell it measures from, and any other at the object. The type form is a building not yet standing, centred at centre.
COORDINATE TF_Range_Ring_Centre(TechnoClass const* techno, bool weapon);
COORDINATE TF_Range_Ring_Centre(BuildingTypeClass const* type, COORDINATE centre, bool weapon);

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

inline int TF_Ring_Cursor_Kind(int state)
{
    return state >> 24;
}

inline int TF_Ring_Cursor_X(int state)
{
    return state & 0xFFF;
}

inline int TF_Ring_Cursor_Y(int state)
{
    return (state >> 12) & 0xFFF;
}

#endif
