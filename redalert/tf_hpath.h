#ifndef TF_HPATH_H
#define TF_HPATH_H

#include "defines.h"

// How far ahead, in cells, a long route's next waypoint lies.
#define TF_HPATH_REACH 40

// TF_HPath_Waypoint's answers besides a waypoint cell.
#define TF_HPATH_DIRECT      (-1) // search to dest itself: it is near, or the coarse routes can't judge
#define TF_HPATH_UNREACHABLE (-2) // dest lies in another zone, so no search can reach it

// On a map past the old 128x128 grid, the next waypoint on a coarse route from source to dest over 16x16-cell
// sectors of ground zoned for mzone, at most TF_HPATH_REACH cells on.
CELL TF_HPath_Waypoint(CELL source, CELL dest, MZoneType mzone);

// Brings the coarse routes of the zone types in method (MZONEF_*) up to date with new zones, on a big map at once.
void TF_HPath_Zones_Changed(int method);

#endif
