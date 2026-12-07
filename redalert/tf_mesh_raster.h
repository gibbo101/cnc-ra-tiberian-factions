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

/*
**	A TFM2 part adds per vertex u, v and the art's height, TextureW x TextureH RGBA8 atlases (paint and bump, glow and
**	gloss, normal and sky occlusion) and its art's lighting as the GPU drawer's Sun, Beam, Look and Ring constants.
**	Its triangles at TF_MESH_FOOTPRINT art height are the art's ground footprint, kept apart for its cast shadow.
*/
const int TF_MESH_ATLASES = 3;
const int TF_MESH_LOOK = 16;
const float TF_MESH_FOOTPRINT = -1000.0f;

struct TfMeshPart
{
    char Name[16];
    float Pivot[3];
    std::vector<TfMeshVertex> Vertices;
    std::vector<float> Surface;
    unsigned TextureW;
    unsigned TextureH;
    std::vector<unsigned char> Atlases;
    float Look[TF_MESH_LOOK];
    std::vector<TfMeshVertex> Footprint;
};

struct TfMesh
{
    std::vector<short> Crops;
    std::vector<TfMeshPart> Parts;
};

/*
**	Where a part is drawn: the part's heading and the heading its pivot is carried round by (radians, counter-clockwise
**	from east), the canvas the sprite frames share, the baked shadow's throw in canvas pixels (0, 0 for none), the
**	tilt applied after the heading (a row-major 3x3 rotation; TF_Mesh_Ramp_Tilt makes one), and whether a TFM2 part
**	drawn on the GPU casts its art's own shadow.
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
    float Tilt[9];
    bool Cast;
};

/*
**	TS's ramp types: 0 is flat, 1 to 16 slope; 17 to 20 are flat for a unit's tilt, as in TS.
*/
const int TF_MESH_RAMPS = 21;

/*
**	The rotation that sets a unit flush on a TS ramp, from TS's corner heights on TS's ground; the identity for a flat
**	ramp type.
*/
void TF_Mesh_Ramp_Tilt(int ramp, float tilt[9]);

/*
**	The baked shadow's alpha, as the pack scripts lay it under a ground vehicle.
*/
const unsigned char TF_MESH_SHADOW_ALPHA = 191;

/*
**	Reads a TFM1 or TFM2 file into `mesh`; false when it can't be read. A TFM2 vertex's colour is its paint.
*/
bool TF_Mesh_Load(const char* path, TfMesh& mesh);

/*
**	Draws one part at `pose` into the crop [x0, y0, x1, y1) of the canvas as RGBA8 rows, lit by the mod's one light,
**	supersampled 2x2, over its offset black silhouette when the pose throws a shadow.
*/
void TF_Mesh_Draw(const TfMeshPart& part, const TfMeshPose& pose, const short* crop, unsigned char* rgba);

#endif
