// Native harness for redalert/tf_mesh_raster.cpp (docs/units-drawn-live.md): renders one part of a TFM1 mesh at
// 32 headings on the sprites' square canvas, as raw RGBA, for ts_way_3d_check.py to score against the frames.
// Build: g++ -O2 -I redalert scripts/probes/ts_way_3d_harness.cpp redalert/tf_mesh_raster.cpp -o <harness>
// Run:   <harness> <mesh.tfm> <part> <pivot: carried|origin> <out.raw> [centre_x centre_y px_per_cell [canvas
//        [shadow_x shadow_y [ramp]]]]
#include "tf_mesh_raster.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

int main(int argc, char** argv)
{
    if (argc < 5) {
        fprintf(stderr, "usage: %s mesh part carried|origin out.raw [cx cy ppc [canvas]]\n", argv[0]);
        return 1;
    }
    TfMesh mesh;
    if (!TF_Mesh_Load(argv[1], mesh)) {
        fprintf(stderr, "can't read %s\n", argv[1]);
        return 1;
    }
    int part = atoi(argv[2]);
    bool carried = strcmp(argv[3], "carried") == 0;
    TfMeshPose pose = {0, 0, 192, 96.0f, 95.5f, 96.0f, 0, 0, {}, false};
    TF_Mesh_Ramp_Tilt(argc >= 12 ? atoi(argv[11]) : 0, pose.Tilt);
    if (argc >= 8) {
        pose.CentreX = (float)atof(argv[5]);
        pose.CentreY = (float)atof(argv[6]);
        pose.PixelsPerCell = (float)atof(argv[7]);
    }
    int canvas = argc >= 9 ? atoi(argv[8]) : 192;
    pose.Canvas = canvas;
    if (argc >= 11) {
        pose.ShadowX = atoi(argv[9]);
        pose.ShadowY = atoi(argv[10]);
    }
    short crop[4] = {0, 0, (short)canvas, (short)canvas};
    std::vector<unsigned char> frame(canvas * canvas * 4);
    FILE* out = fopen(argv[4], "wb");
    double total_ms = 0;
    for (int i = 0; i < 32; ++i) {
        pose.Heading = i * 2.0f * 3.14159265f / 32.0f;
        pose.PivotHeading = carried ? pose.Heading : 0.0f;
        TfMeshPart p = mesh.Parts[part];
        if (!carried) {
            p.Pivot[0] = p.Pivot[1] = 0.0f;
        }
        auto t0 = std::chrono::steady_clock::now();
        TF_Mesh_Draw(p, pose, crop, &frame[0]);
        total_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        fwrite(&frame[0], 1, frame.size(), out);
    }
    fclose(out);
    printf("part %s: %zu tris, %.2f ms a pose (%dx%d, 2x2 supersampled)\n",
           mesh.Parts[part].Name,
           mesh.Parts[part].Vertices.size() / 3,
           total_ms / 32,
           canvas,
           canvas);
    return 0;
}
