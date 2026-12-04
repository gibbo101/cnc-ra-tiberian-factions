#ifndef TF_MESH_GPU_H
#define TF_MESH_GPU_H

#include "tf_mesh_raster.h"

#include <d3d11.h>

/*
**	A mesh part held on the graphics card for drawing live (docs/units-drawn-live.md).
*/
struct TfGpuPart
{
    ID3D11Buffer* Vertices;
    UINT Count;
};

/*
**	Compiles the shaders and makes the states the GPU drawer needs; false (with the reason in `why`) when it can't.
*/
bool TF_Mesh_Gpu_Init(ID3D11Device* device, char* why, size_t size);

/*
**	Uploads a part's triangles; false when the buffer can't be made.
*/
bool TF_Mesh_Gpu_Upload(ID3D11Device* device, const TfMeshPart& part, TfGpuPart& out);

/*
**	Draws one part at `pose` into a new texture the size of `crop`, as TF_Mesh_Draw does, through a deferred context
**	that leaves the launcher's state as it was; returns its shader view, or NULL. With `wait`, `waited_ms` is how long
**	the card took to finish it.
*/
ID3D11ShaderResourceView* TF_Mesh_Gpu_Draw(ID3D11Device* device,
                                           const TfGpuPart& gpu,
                                           const TfMeshPart& part,
                                           const TfMeshPose& pose,
                                           const short* crop,
                                           bool wait,
                                           double* waited_ms);

#endif
