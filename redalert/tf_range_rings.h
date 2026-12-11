#ifndef TF_RANGE_RINGS_H
#define TF_RANGE_RINGS_H

class TechnoClass;
enum RTTIType : unsigned char;

// The type a ring is keyed by: the type itself, or one stand-in for every facing of a building that has several.
int TF_Range_Ring_Type(RTTIType what, int type);

// The radius in leptons of the ring a type or techno shows (docs/range-rings.md), 0 for none. octagon is set
// when it is a weapon's reach, which Distance measures as an octagon; fields and sensors reach a true circle.
int TF_Range_Ring_Leptons(RTTIType what, int type, bool* octagon = NULL);
int TF_Range_Ring_Leptons(TechnoClass const* techno, bool* octagon = NULL);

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
