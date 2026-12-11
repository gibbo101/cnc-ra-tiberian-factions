#ifndef TF_RANGE_RINGS_H
#define TF_RANGE_RINGS_H

class TechnoClass;

// The radius in leptons of the ring the techno shows: its field or sensor reach, else a defence's weapon range;
// 0 when it has none (docs/range-rings.md).
int TF_Range_Ring_Leptons(TechnoClass const* techno);

#endif
