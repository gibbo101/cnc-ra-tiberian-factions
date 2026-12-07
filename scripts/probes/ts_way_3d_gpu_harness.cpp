// Windows harness for redalert/tf_mesh_gpu.cpp (docs/units-drawn-live.md): draws one part of a TFM1 or TFM2 mesh at
// 32 headings on the sprites' square canvas through the game's GPU drawer, as raw RGBA, like ts_way_3d_harness.cpp.
// Build: i686-w64-mingw32-g++ -O2 -static -I redalert scripts/probes/ts_way_3d_gpu_harness.cpp redalert/tf_mesh_gpu.cpp
//        redalert/tf_mesh_raster.cpp -ld3d11 -o <harness.exe>
// Run:   <harness.exe> <mesh> <part> <pivot: carried|origin> <out.raw> <centre_x> <centre_y> <px_per_cell> <canvas>
//        [shadow_x shadow_y [ramp [cast [x0 y0 x1 y1 [after_frames]]]]]
#include "tf_mesh_gpu.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

int main(int argc, char** argv)
{
    if (argc < 9) {
        fprintf(stderr, "usage: %s mesh part carried|origin out.raw cx cy ppc canvas [sx sy [ramp [cast [x0 y0 x1 y1 [after_frames]]]]]\n", argv[0]);
        return 1;
    }
    TfMesh mesh;
    if (!TF_Mesh_Load(argv[1], mesh)) {
        fprintf(stderr, "can't read %s\n", argv[1]);
        return 1;
    }
    int part = atoi(argv[2]);
    bool carried = strcmp(argv[3], "carried") == 0;
    int canvas = atoi(argv[8]);
    TfMeshPose pose = {0, 0, canvas, (float)atof(argv[7]), (float)atof(argv[5]), (float)atof(argv[6]), 0, 0, {}, false};
    if (argc >= 11) {
        pose.ShadowX = atoi(argv[9]);
        pose.ShadowY = atoi(argv[10]);
    }
    TF_Mesh_Ramp_Tilt(argc >= 12 ? atoi(argv[11]) : 0, pose.Tilt);
    pose.Cast = argc >= 13 && strcmp(argv[12], "cast") == 0;

    ID3D11Device* device = NULL;
    ID3D11DeviceContext* immediate = NULL;
    if (FAILED(D3D11CreateDevice(
            NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &device, NULL, &immediate))) {
        fprintf(stderr, "no D3D11 device\n");
        return 1;
    }
    char why[2048] = "";
    if (!TF_Mesh_Gpu_Init(device, why, sizeof(why))) {
        fprintf(stderr, "gpu init failed: %s\n", why);
        return 1;
    }
    TfMeshPart p = mesh.Parts[part];
    if (!carried) {
        p.Pivot[0] = p.Pivot[1] = 0.0f;
    }
    TfGpuPart gpu;
    if (!TF_Mesh_Gpu_Upload(device, p, gpu)) {
        fprintf(stderr, "upload failed\n");
        return 1;
    }
    short crop[4] = {0, 0, (short)canvas, (short)canvas};
    for (int i = 0; argc >= 17 && i < 4; ++i) {
        crop[i] = (short)atoi(argv[13 + i]);
    }
    for (int f = 0; argc >= 18 && f < 32; ++f) {
        TfMeshPose flat = pose;
        TF_Mesh_Ramp_Tilt(0, flat.Tilt);
        flat.Heading = f * 2.0f * 3.14159265f / 32.0f;
        flat.PivotHeading = carried ? flat.Heading : 0.0f;
        const short* c = &mesh.Crops[(atoi(argv[17]) + f) * 4];
        double ignored = 0;
        ID3D11ShaderResourceView* v = TF_Mesh_Gpu_Draw(device, gpu, p, flat, c, f == 31, &ignored);
        if (v != NULL) {
            v->Release();
        }
    }
    UINT cw = crop[2] - crop[0], ch = crop[3] - crop[1];
    D3D11_TEXTURE2D_DESC sd = {};
    sd.Width = cw;
    sd.Height = ch;
    sd.MipLevels = sd.ArraySize = 1;
    sd.Format = DXGI_FORMAT_R8G8B8A8_TYPELESS;
    sd.SampleDesc.Count = 1;
    sd.Usage = D3D11_USAGE_STAGING;
    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* staging = NULL;
    if (FAILED(device->CreateTexture2D(&sd, NULL, &staging))) {
        fprintf(stderr, "no staging texture\n");
        return 1;
    }
    FILE* out = fopen(argv[4], "wb");
    std::vector<unsigned char> row(cw * 4);
    double total_ms = 0;
    for (int i = 0; i < 32; ++i) {
        pose.Heading = i * 2.0f * 3.14159265f / 32.0f;
        pose.PivotHeading = carried ? pose.Heading : 0.0f;
        double ms = 0;
        ID3D11ShaderResourceView* view = TF_Mesh_Gpu_Draw(device, gpu, p, pose, crop, true, &ms);
        if (view == NULL) {
            fprintf(stderr, "draw %d failed\n", i);
            return 1;
        }
        total_ms += ms;
        ID3D11Resource* drawn = NULL;
        view->GetResource(&drawn);
        immediate->CopyResource(staging, drawn);
        D3D11_MAPPED_SUBRESOURCE mapped;
        if (FAILED(immediate->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
            fprintf(stderr, "map failed\n");
            return 1;
        }
        for (UINT y = 0; y < ch; ++y) {
            memcpy(&row[0], (const unsigned char*)mapped.pData + y * mapped.RowPitch, row.size());
            fwrite(&row[0], 1, row.size(), out);
        }
        immediate->Unmap(staging, 0);
        drawn->Release();
        view->Release();
    }
    fclose(out);
    printf("part %s: %zu tris, %s, %.2f ms a pose on the card (%dx%d)\n",
           p.Name,
           p.Vertices.size() / 3,
           gpu.Surface != NULL ? "surfaced" : "flat",
           total_ms / 32,
           cw,
           ch);
    return 0;
}
