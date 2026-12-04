/*
**	A software rasteriser for unit models drawn live (docs/units-drawn-live.md): Remastered's 32 degree orthographic
**	camera looking north, the mod's one light, depth-buffered and supersampled.
*/
#include "tf_mesh_raster.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

const float ELEVATION_SIN = 0.52992f; // sin 32
const float ELEVATION_COS = 0.84805f; // cos 32
const float LIGHT[3] = {-0.451f, 0.551f, 0.702f};
const float VIEW[3] = {0.0f, -ELEVATION_COS, ELEVATION_SIN};
const int SS = 2;
const float GAIN = 0.81f; // matches the shipped HD sprites' brightness

struct Projected
{
    float X, Y, Depth;
    float Rgb[3];
};

float Clamp01(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

/*
**	A vertex turned and carried to its place, projected to supersampled crop pixels, and lit.
*/
Projected Project(const TfMeshVertex& v, const TfMeshPart& part, const TfMeshPose& pose, const short* crop)
{
    float c = cosf(pose.Heading), s = sinf(pose.Heading);
    float pc = cosf(pose.PivotHeading), ps = sinf(pose.PivotHeading);
    float px = part.Pivot[0] * pc - part.Pivot[1] * ps;
    float py = part.Pivot[0] * ps + part.Pivot[1] * pc;
    float x = v.Pos[0] * c - v.Pos[1] * s + px;
    float y = v.Pos[0] * s + v.Pos[1] * c + py;
    float z = v.Pos[2] + part.Pivot[2];
    float n[3] = {v.Normal[0] * c - v.Normal[1] * s, v.Normal[0] * s + v.Normal[1] * c, v.Normal[2]};

    Projected p;
    p.X = (pose.CentreX + x * pose.PixelsPerCell - crop[0]) * SS;
    p.Y = (pose.CentreY - (ELEVATION_COS * z + ELEVATION_SIN * y) * pose.PixelsPerCell - crop[1]) * SS;
    p.Depth = ELEVATION_SIN * z - ELEVATION_COS * y;
    float lit = n[0] * LIGHT[0] + n[1] * LIGHT[1] + n[2] * LIGHT[2];
    float fill = n[0] * VIEW[0] + n[1] * VIEW[1] + n[2] * VIEW[2];
    float shade =
        GAIN * (0.20f + 0.26f * (0.5f + 0.5f * n[2]) + 0.62f * (lit > 0 ? lit : 0) + 0.15f * (fill > 0 ? fill : 0));
    for (int i = 0; i < 3; ++i) {
        p.Rgb[i] = Clamp01(v.Rgba[i] / 255.0f * shade);
    }
    return p;
}

} // namespace

bool TF_Mesh_Load(const char* path, TfMesh& mesh)
{
    FILE* f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    char magic[4];
    unsigned counts[2];
    bool ok = fread(magic, 4, 1, f) == 1 && memcmp(magic, "TFM1", 4) == 0 && fread(counts, 8, 1, f) == 1;
    if (ok) {
        mesh.Crops.resize(counts[1] * 4);
        ok = counts[1] == 0 || fread(&mesh.Crops[0], 8, counts[1], f) == counts[1];
    }
    for (unsigned i = 0; ok && i < counts[0]; ++i) {
        TfMeshPart part;
        unsigned count = 0;
        ok = fread(part.Name, 16, 1, f) == 1 && fread(part.Pivot, 12, 1, f) == 1 && fread(&count, 4, 1, f) == 1;
        if (ok && count > 0) {
            part.Vertices.resize(count);
            ok = fread(&part.Vertices[0], sizeof(TfMeshVertex), count, f) == count;
        }
        if (ok) {
            mesh.Parts.push_back(part);
        }
    }
    fclose(f);
    return ok && !mesh.Parts.empty();
}

void TF_Mesh_Draw(const TfMeshPart& part, const TfMeshPose& pose, const short* crop, unsigned char* rgba)
{
    int w = crop[2] - crop[0], h = crop[3] - crop[1];
    int sw = w * SS, sh = h * SS;
    std::vector<float> depth(sw * sh, -1e30f);
    std::vector<float> colour(sw * sh * 3, 0.0f);
    std::vector<unsigned char> covered(sw * sh, 0);

    for (size_t t = 0; t + 2 < part.Vertices.size(); t += 3) {
        Projected a = Project(part.Vertices[t], part, pose, crop);
        Projected b = Project(part.Vertices[t + 1], part, pose, crop);
        Projected c = Project(part.Vertices[t + 2], part, pose, crop);
        float area = (b.X - a.X) * (c.Y - a.Y) - (b.Y - a.Y) * (c.X - a.X);
        if (fabsf(area) < 1e-6f) {
            continue;
        }
        int x0 = (int)floorf(fminf(a.X, fminf(b.X, c.X))), x1 = (int)ceilf(fmaxf(a.X, fmaxf(b.X, c.X)));
        int y0 = (int)floorf(fminf(a.Y, fminf(b.Y, c.Y))), y1 = (int)ceilf(fmaxf(a.Y, fmaxf(b.Y, c.Y)));
        x0 = x0 < 0 ? 0 : x0;
        y0 = y0 < 0 ? 0 : y0;
        x1 = x1 > sw ? sw : x1;
        y1 = y1 > sh ? sh : y1;
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                float sx = x + 0.5f, sy = y + 0.5f;
                float wa = ((b.X - sx) * (c.Y - sy) - (b.Y - sy) * (c.X - sx)) / area;
                float wb = ((c.X - sx) * (a.Y - sy) - (c.Y - sy) * (a.X - sx)) / area;
                float wc = 1.0f - wa - wb;
                if (wa < 0 || wb < 0 || wc < 0) {
                    continue;
                }
                float d = wa * a.Depth + wb * b.Depth + wc * c.Depth;
                int i = y * sw + x;
                if (d <= depth[i]) {
                    continue;
                }
                depth[i] = d;
                covered[i] = 1;
                for (int k = 0; k < 3; ++k) {
                    colour[i * 3 + k] = wa * a.Rgb[k] + wb * b.Rgb[k] + wc * c.Rgb[k];
                }
            }
        }
    }

    std::vector<unsigned char> solid(w * h, 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float sum[3] = {0, 0, 0};
            int n = 0;
            for (int dy = 0; dy < SS; ++dy) {
                for (int dx = 0; dx < SS; ++dx) {
                    int i = (y * SS + dy) * sw + x * SS + dx;
                    if (covered[i]) {
                        ++n;
                        for (int k = 0; k < 3; ++k) {
                            sum[k] += colour[i * 3 + k];
                        }
                    }
                }
            }
            unsigned char* out = &rgba[(y * w + x) * 4];
            bool is_solid = n * 2 >= SS * SS;
            for (int k = 0; k < 3; ++k) {
                out[k] = is_solid ? (unsigned char)(sum[k] / n * 255.0f + 0.5f) : 0;
            }
            out[3] = is_solid ? 255 : 0;
            solid[y * w + x] = is_solid;
        }
    }

    if (pose.ShadowX == 0 && pose.ShadowY == 0) {
        return;
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int sx = x - pose.ShadowX, sy = y - pose.ShadowY;
            if (solid[y * w + x] || sx < 0 || sy < 0 || sx >= w || sy >= h || !solid[sy * w + sx]) {
                continue;
            }
            unsigned char* out = &rgba[(y * w + x) * 4];
            out[0] = out[1] = out[2] = 0;
            out[3] = TF_MESH_SHADOW_ALPHA;
        }
    }
}
