#ifndef TF_MESH_RASTER_H
#define TF_MESH_RASTER_H

#include <vector>

/*
**	A unit model for drawing live (docs/units-drawn-live.md): its parts as unindexed triangles in x east, y north,
**	z up, 1.0 a cell, facing east, each about its pivot; and the padded crop of every frame of the unit's sprite.
*/
struct TfMeshVertex
{
    float Pos[3];
    float Normal[3];
    unsigned char Rgba[4];
};

struct TfMeshPart
{
    char Name[16];
    float Pivot[3];
    std::vector<TfMeshVertex> Vertices;
};

struct TfMesh
{
    std::vector<short> Crops;
    std::vector<TfMeshPart> Parts;
};

/*
**	Where a part is drawn: the part's heading and the heading its pivot is carried round by (radians, counter-clockwise
**	from east), the canvas the sprite frames share, and the baked shadow's throw in canvas pixels (0, 0 for none).
*/
struct TfMeshPose
{
    float Heading;
    float PivotHeading;
    int Canvas;
    float PixelsPerCell;
    float CentreX;
    float CentreY;
    int ShadowX;
    int ShadowY;
};

/*
**	The baked shadow's alpha, as the pack scripts lay it under a ground vehicle.
*/
const unsigned char TF_MESH_SHADOW_ALPHA = 191;

/*
**	Reads a TFM1 file into `mesh`; false when it can't be read.
*/
bool TF_Mesh_Load(const char* path, TfMesh& mesh);

/*
**	Draws one part at `pose` into the crop [x0, y0, x1, y1) of the canvas as RGBA8 rows, lit by the mod's one light,
**	supersampled 2x2, over its offset black silhouette when the pose throws a shadow.
*/
void TF_Mesh_Draw(const TfMeshPart& part, const TfMeshPose& pose, const short* crop, unsigned char* rgba);

#endif
