// TS Nod laser fence: powered Laser Fence Posts of one house in a line raise fence sections between them.
// License: GPL v3.
#ifndef TF_LASERFENCE_H
#define TF_LASERFENCE_H

class BuildingClass;

// Raises the sections every live link between two posts needs and takes down any no link holds; runs after the
// per-object AI, so no object loop sees a section appear or go.
void TF_Laser_Fence_AI(void);

// The section's frame: east-west (0-3) or north-south (4-7), lit at each end that meets a post.
int TF_Laser_Fence_Frame(BuildingClass const* section);

#endif
