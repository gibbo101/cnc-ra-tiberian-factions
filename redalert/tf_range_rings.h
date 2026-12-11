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

#endif
