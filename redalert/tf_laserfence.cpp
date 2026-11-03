/*
**	The TS Nod laser fence: TS's LaserFencePost and LaserFence rules on RA's grid. Two powered posts of one house
**	in a line, with only clear ground between, hold a fence section on every cell between them.
*/
#include "function.h"
#include "tf_laserfence.h"

enum
{
    FENCE_RANGE = 5,  // the furthest apart two linked posts stand, in cells (TS [NAPOST] GuardRange=10)
    FENCE_EVERY = 8,  // frames between fence updates
    MAX_FENCE = 512,  // the most sections all houses' links can ask for at once
};

static bool Is_Live_Post(BuildingClass const* b)
{
    return (b != NULL && b->IsActive && !b->IsInLimbo && *b == STRUCT_TSNPOST && b->BState != BSTATE_CONSTRUCTION
            && b->Strength > 0 && b->House->Power_Fraction() >= 1);
}

static bool Is_Section_Of(BuildingClass const* b, HouseClass const* house)
{
    return (b != NULL && !b->IsInLimbo && *b == STRUCT_TSNFNCE && b->House == house);
}

// A cell a section may stand on: clear ground, or that house's own section already.
static bool Fence_Can_Stand(CELL cell, HouseClass const* house)
{
    if (!Map.In_Radar(cell)) {
        return (false);
    }
    CellClass const& c = Map[cell];
    if (Is_Section_Of(c.Cell_Building(), house)) {
        return (true);
    }
    return (c.Is_Clear_To_Build());
}

void TF_Laser_Fence_AI(void)
{
    if ((Frame % FENCE_EVERY) != 0) {
        return;
    }

    CELL want_cell[MAX_FENCE];
    HouseClass* want_house[MAX_FENCE];
    int wants = 0;

    // Each post looks east and south only, so every link is found once, from its west or north post.
    static FacingType const _ahead[] = {FACING_E, FACING_S};
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass* post = Buildings.Ptr(i);
        if (!Is_Live_Post(post)) {
            continue;
        }
        CELL const from = Coord_Cell(post->Coord);
        for (FacingType facing : _ahead) {
            CELL cell = from;
            int gap = 0;
            for (int step = 1; step <= FENCE_RANGE; step++) {
                cell = Adjacent_Cell(cell, facing);
                BuildingClass const* there = Map.In_Radar(cell) ? Map[cell].Cell_Building() : NULL;
                if (there != NULL && *there == STRUCT_TSNPOST) {
                    if (there->House == post->House && Is_Live_Post(there)) {
                        CELL fill = from;
                        for (int k = 0; k < gap && wants < MAX_FENCE; k++) {
                            fill = Adjacent_Cell(fill, facing);
                            want_cell[wants] = fill;
                            want_house[wants] = post->House;
                            wants++;
                        }
                    }
                    break;
                }
                if (!Fence_Can_Stand(cell, post->House)) {
                    break;
                }
                gap++;
            }
        }
    }

    // Take down every section no link holds, last first so the heap's compaction skips none.
    for (int i = Buildings.Count() - 1; i >= 0; i--) {
        BuildingClass* section = Buildings.Ptr(i);
        if (section == NULL || *section != STRUCT_TSNFNCE || section->IsInLimbo) {
            continue;
        }
        CELL const cell = Coord_Cell(section->Coord);
        bool held = false;
        for (int w = 0; w < wants && !held; w++) {
            held = (want_cell[w] == cell && want_house[w] == section->House);
        }
        if (!held) {
            section->Limbo();
            delete section;
        }
    }

    // Raise the sections still missing, as a finished building with no build-up or announcement.
    for (int w = 0; w < wants; w++) {
        if (Is_Section_Of(Map[want_cell[w]].Cell_Building(), want_house[w])) {
            continue;
        }
        BuildingClass* section = new BuildingClass(STRUCT_TSNFNCE, want_house[w]->Class->House);
        if (section == NULL) {
            break;
        }
        ScenarioInit++;
        if (!section->Unlimbo(Cell_Coord(want_cell[w]), DIR_N)) {
            delete section;
        }
        ScenarioInit--;
    }
}

int TF_Laser_Fence_Frame(BuildingClass const* section)
{
    CELL const cell = Coord_Cell(section->Coord);
    BuildingClass const* w = Map[Adjacent_Cell(cell, FACING_W)].Cell_Building();
    BuildingClass const* e = Map[Adjacent_Cell(cell, FACING_E)].Cell_Building();
    bool const w_post = (w != NULL && *w == STRUCT_TSNPOST && w->House == section->House);
    bool const e_post = (e != NULL && *e == STRUCT_TSNPOST && e->House == section->House);
    if (w_post || e_post || Is_Section_Of(w, section->House) || Is_Section_Of(e, section->House)) {
        return ((w_post ? 1 : 0) + (e_post ? 2 : 0));
    }
    BuildingClass const* s = Map[Adjacent_Cell(cell, FACING_S)].Cell_Building();
    BuildingClass const* n = Map[Adjacent_Cell(cell, FACING_N)].Cell_Building();
    bool const s_post = (s != NULL && *s == STRUCT_TSNPOST && s->House == section->House);
    bool const n_post = (n != NULL && *n == STRUCT_TSNPOST && n->House == section->House);
    return (4 + (s_post ? 1 : 0) + (n_post ? 2 : 0));
}
