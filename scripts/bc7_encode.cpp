/*
**	Encodes frames for the compressed sprite pack (docs/sprite-memory.md); scripts/bc7_pack.py runs it. Each stdin
**	line is "in.raw out.bc7": in.raw holds a u32 width, a u32 height, then RGBA rows.
*/
#include "../redalert/tf_bc7.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Block
{
    int Px[16][4];
    float Weight[16];
    bool Grey[16];
};

/*
**	Per-pixel error of a decoded colour: weighted squared difference, plus a heavy penalty when a grey source
**	pixel comes out leaning green, which the launcher would tint with the team colour.
*/
float Pixel_Error(const Block& b, int i, const int* c)
{
    const int* s = b.Px[i];
    float rgb = 0;
    for (int k = 0; k < 3; k++) {
        float d = (float)(s[k] - c[k]);
        rgb += d * d;
    }
    float da = (float)(s[3] - c[3]);
    float err = rgb * b.Weight[i] + da * da * 2.0f;
    if (b.Grey[i]) {
        int lean = c[1] - (c[0] > c[2] ? c[0] : c[2]);
        if (lean >= 2) {
            err += 400.0f * (float)(lean * lean);
        }
    }
    return err;
}

struct Quant
{
    int Code[4];
    int P;
    int V[4];
};

/*
**	Rounds an endpoint to `bits` per channel plus an optional p-bit (pbit -1 = none, else 0 or 1), giving the
**	stored codes and the 8-bit values the decoder rebuilds.
*/
Quant Quantize(const float* e, int channels, int bits, int pbit)
{
    Quant q = {};
    q.P = pbit < 0 ? 0 : pbit;
    int total = bits + (pbit < 0 ? 0 : 1);
    int max = (1 << bits) - 1;
    for (int c = 0; c < channels; c++) {
        float target = e[c];
        int best_code = 0, best_d = 1 << 30;
        int guess = (int)std::floor(target / 255.0f * max + 0.5f);
        for (int g = guess - 1; g <= guess + 1; g++) {
            int code = g < 0 ? 0 : (g > max ? max : g);
            int full = pbit < 0 ? code : ((code << 1) | pbit);
            int v = TF_BC7_Expand(full, total);
            int d = (int)std::fabs(v - target);
            if (d < best_d) {
                best_d = d;
                best_code = code;
            }
        }
        q.Code[c] = best_code;
        q.V[c] = TF_BC7_Expand(pbit < 0 ? best_code : ((best_code << 1) | pbit), total);
    }
    for (int c = channels; c < 4; c++) {
        q.V[c] = 255;
    }
    return q;
}

/*
**	The `count` palette colours between two endpoints; alpha is 255 when `channels` is 3.
*/
void Interpolate(const Quant& a, const Quant& b, const int* weights, int count, int pal[16][4], int channels)
{
    for (int i = 0; i < count; i++) {
        for (int c = 0; c < 4; c++) {
            if (c < channels) {
                pal[i][c] = TF_BC7_Mix(a.V[c], b.V[c], weights[i]);
            } else {
                pal[i][c] = 255;
            }
        }
    }
}

/*
**	Endpoints for one subset along its colours' principal axis, through their mean.
*/
void Principal_Ends(const Block& b, const int* members, int n, int channels, float* e0, float* e1)
{
    float mean[4] = {};
    for (int m = 0; m < n; m++) {
        for (int c = 0; c < channels; c++) {
            mean[c] += b.Px[members[m]][c] / (float)n;
        }
    }
    float cov[4][4] = {};
    for (int m = 0; m < n; m++) {
        for (int r = 0; r < channels; r++) {
            for (int c = 0; c < channels; c++) {
                cov[r][c] += (b.Px[members[m]][r] - mean[r]) * (b.Px[members[m]][c] - mean[c]);
            }
        }
    }
    float axis[4] = {0.5f, 0.5f, 0.5f, 0.5f};
    for (int it = 0; it < 8; it++) {
        float next[4] = {};
        for (int r = 0; r < channels; r++) {
            for (int c = 0; c < channels; c++) {
                next[r] += cov[r][c] * axis[c];
            }
        }
        float len = 0;
        for (int c = 0; c < channels; c++) {
            len += next[c] * next[c];
        }
        len = std::sqrt(len);
        if (len < 1e-6f) {
            break;
        }
        for (int c = 0; c < channels; c++) {
            axis[c] = next[c] / len;
        }
    }
    float lo = 1e9f, hi = -1e9f;
    for (int m = 0; m < n; m++) {
        float p = 0;
        for (int c = 0; c < channels; c++) {
            p += (b.Px[members[m]][c] - mean[c]) * axis[c];
        }
        lo = p < lo ? p : lo;
        hi = p > hi ? p : hi;
    }
    for (int c = 0; c < channels; c++) {
        float v0 = mean[c] + lo * axis[c], v1 = mean[c] + hi * axis[c];
        e0[c] = v0 < 0 ? 0 : (v0 > 255 ? 255 : v0);
        e1[c] = v1 < 0 ? 0 : (v1 > 255 ? 255 : v1);
    }
}

/*
**	Least-squares endpoints for the given indices of one subset.
*/
void Refit(const Block& b, const int* members, int n, const int* idx, const int* weights, int channels, float* e0, float* e1)
{
    float aa = 0, ab = 0, bb = 0, ax[4] = {}, bx[4] = {};
    for (int m = 0; m < n; m++) {
        float t = weights[idx[members[m]]] / 64.0f, a = 1 - t;
        aa += a * a;
        ab += a * t;
        bb += t * t;
        for (int c = 0; c < channels; c++) {
            ax[c] += a * b.Px[members[m]][c];
            bx[c] += t * b.Px[members[m]][c];
        }
    }
    float det = aa * bb - ab * ab;
    if (std::fabs(det) < 1e-6f) {
        return;
    }
    for (int c = 0; c < channels; c++) {
        float v0 = (bb * ax[c] - ab * bx[c]) / det, v1 = (aa * bx[c] - ab * ax[c]) / det;
        e0[c] = v0 < 0 ? 0 : (v0 > 255 ? 255 : v0);
        e1[c] = v1 < 0 ? 0 : (v1 > 255 ? 255 : v1);
    }
}

struct Subset_Fit
{
    Quant A, B;
    float Error;
};

/*
**	Fits one subset: endpoints with `bits` per channel and the p-bit scheme (0 none, 1 shared, 2 per endpoint),
**	writing each member's index into idx. Alpha is fixed at 255 when channels is 3.
*/
Subset_Fit Fit_Subset(const Block& b,
                      const int* members,
                      int n,
                      int channels,
                      int bits,
                      int pbits,
                      const int* weights,
                      int levels,
                      int* idx)
{
    float e0[4], e1[4];
    Principal_Ends(b, members, n, channels, e0, e1);
    Subset_Fit best = {};
    best.Error = 1e30f;
    int tmp[16];
    for (int it = 0; it < 3; it++) {
        int p_choices = pbits == 0 ? 1 : (pbits == 1 ? 2 : 4);
        for (int pc = 0; pc < p_choices; pc++) {
            int pa = pbits == 0 ? -1 : (pbits == 1 ? pc : (pc & 1));
            int pb = pbits == 0 ? -1 : (pbits == 1 ? pc : (pc >> 1));
            Subset_Fit f = {};
            f.A = Quantize(e0, channels, bits, pa);
            f.B = Quantize(e1, channels, bits, pb);
            int pal[16][4];
            Interpolate(f.A, f.B, weights, levels, pal, channels);
            f.Error = 0;
            for (int m = 0; m < n; m++) {
                int i = members[m];
                float be = 1e30f;
                int bi = 0;
                for (int k = 0; k < levels; k++) {
                    float e = Pixel_Error(b, i, pal[k]);
                    if (e < be) {
                        be = e;
                        bi = k;
                    }
                }
                tmp[i] = bi;
                f.Error += be;
            }
            if (f.Error < best.Error) {
                best = f;
                for (int m = 0; m < n; m++) {
                    idx[members[m]] = tmp[members[m]];
                }
            }
        }
        Refit(b, members, n, idx, weights, channels, e0, e1);
    }
    return best;
}

struct Bits
{
    unsigned char* Out;
    int At;
    void Put(unsigned value, int count)
    {
        for (int i = 0; i < count; i++, At++) {
            if (value & (1u << i)) {
                Out[At >> 3] |= (unsigned char)(1u << (At & 7));
            }
        }
    }
};

struct Candidate
{
    float Error;
    unsigned char Data[16];
};

/*
**	Makes one subset valid: its anchor index must have a clear top bit, else its endpoints swap and indices flip.
*/
void Fix_Anchor(Quant& a, Quant& b, int* idx, const int* members, int n, int anchor, int levels)
{
    if (idx[anchor] < levels / 2) {
        return;
    }
    Quant t = a;
    a = b;
    b = t;
    for (int m = 0; m < n; m++) {
        idx[members[m]] = levels - 1 - idx[members[m]];
    }
}

/*
**	Two-subset modes 1, 3 and 7 for one partition.
*/
Candidate Encode_Two(const Block& b, int mode, int part)
{
    int channels = mode == 7 ? 4 : 3;
    int bits = mode == 1 ? 6 : (mode == 3 ? 7 : 5);
    int pbits = mode == 1 ? 1 : 2;
    const int* weights = mode == 1 ? TF_BC7_WEIGHTS3 : TF_BC7_WEIGHTS2;
    int levels = mode == 1 ? 8 : 4;
    int idx_bits = mode == 1 ? 3 : 2;
    int members[2][16], count[2] = {0, 0};
    for (int i = 0; i < 16; i++) {
        int s = TF_BC7_PARTITION2[part][i];
        members[s][count[s]++] = i;
    }
    int idx[16] = {};
    Subset_Fit f0 = Fit_Subset(b, members[0], count[0], channels, bits, pbits, weights, levels, idx);
    Subset_Fit f1 = Fit_Subset(b, members[1], count[1], channels, bits, pbits, weights, levels, idx);
    Candidate out = {};
    out.Error = f0.Error + f1.Error;
    Fix_Anchor(f0.A, f0.B, idx, members[0], count[0], 0, levels);
    Fix_Anchor(f1.A, f1.B, idx, members[1], count[1], TF_BC7_ANCHOR2[part], levels);
    Quant* ends[4] = {&f0.A, &f0.B, &f1.A, &f1.B};
    Bits w = {out.Data, 0};
    w.Put(1u << mode, mode + 1);
    w.Put((unsigned)part, 6);
    for (int c = 0; c < channels; c++) {
        for (int e = 0; e < 4; e++) {
            w.Put((unsigned)ends[e]->Code[c], bits);
        }
    }
    if (pbits == 1) {
        w.Put((unsigned)f0.A.P, 1);
        w.Put((unsigned)f1.A.P, 1);
    } else {
        for (int e = 0; e < 4; e++) {
            w.Put((unsigned)ends[e]->P, 1);
        }
    }
    for (int i = 0; i < 16; i++) {
        bool anchor = i == 0 || i == TF_BC7_ANCHOR2[part];
        w.Put((unsigned)idx[i], anchor ? idx_bits - 1 : idx_bits);
    }
    return out;
}

/*
**	Mode 6: one subset, RGBA endpoints at 7 bits plus a p-bit each, 4-bit indices.
*/
Candidate Encode_Mode6(const Block& b)
{
    int members[16];
    for (int i = 0; i < 16; i++) {
        members[i] = i;
    }
    int idx[16] = {};
    Subset_Fit f = Fit_Subset(b, members, 16, 4, 7, 2, TF_BC7_WEIGHTS4, 16, idx);
    Candidate out = {};
    out.Error = f.Error;
    Fix_Anchor(f.A, f.B, idx, members, 16, 0, 16);
    Bits w = {out.Data, 0};
    w.Put(1u << 6, 7);
    for (int c = 0; c < 4; c++) {
        w.Put((unsigned)f.A.Code[c], 7);
        w.Put((unsigned)f.B.Code[c], 7);
    }
    w.Put((unsigned)f.A.P, 1);
    w.Put((unsigned)f.B.P, 1);
    for (int i = 0; i < 16; i++) {
        w.Put((unsigned)idx[i], i == 0 ? 3 : 4);
    }
    return out;
}

/*
**	Mode 5: RGB at 7 bits and alpha at 8 bits, each with its own 2-bit indices, so outlines keep smooth alpha.
*/
Candidate Encode_Mode5(const Block& b)
{
    int members[16];
    for (int i = 0; i < 16; i++) {
        members[i] = i;
    }
    int cidx[16] = {}, aidx[16] = {};
    Subset_Fit fc = Fit_Subset(b, members, 16, 3, 7, 0, TF_BC7_WEIGHTS2, 4, cidx);
    int amin = 255, amax = 0;
    for (int i = 0; i < 16; i++) {
        amin = b.Px[i][3] < amin ? b.Px[i][3] : amin;
        amax = b.Px[i][3] > amax ? b.Px[i][3] : amax;
    }
    int apal[4];
    for (int k = 0; k < 4; k++) {
        apal[k] = ((64 - TF_BC7_WEIGHTS2[k]) * amin + TF_BC7_WEIGHTS2[k] * amax + 32) >> 6;
    }
    int cpal[4][4];
    Interpolate(fc.A, fc.B, TF_BC7_WEIGHTS2, 4, cpal, 3);
    Candidate out = {};
    out.Error = 0;
    for (int i = 0; i < 16; i++) {
        int ba = 0, bd = 1 << 30;
        for (int k = 0; k < 4; k++) {
            int d = std::abs(apal[k] - b.Px[i][3]);
            if (d < bd) {
                bd = d;
                ba = k;
            }
        }
        aidx[i] = ba;
        int c[4] = {cpal[cidx[i]][0], cpal[cidx[i]][1], cpal[cidx[i]][2], apal[ba]};
        out.Error += Pixel_Error(b, i, c);
    }
    Fix_Anchor(fc.A, fc.B, cidx, members, 16, 0, 4);
    int a0 = amin, a1 = amax;
    if (aidx[0] >= 2) {
        a0 = amax;
        a1 = amin;
        for (int i = 0; i < 16; i++) {
            aidx[i] = 3 - aidx[i];
        }
    }
    Bits w = {out.Data, 0};
    w.Put(1u << 5, 6);
    w.Put(0, 2);
    for (int c = 0; c < 3; c++) {
        w.Put((unsigned)fc.A.Code[c], 7);
        w.Put((unsigned)fc.B.Code[c], 7);
    }
    w.Put((unsigned)a0, 8);
    w.Put((unsigned)a1, 8);
    for (int i = 0; i < 16; i++) {
        w.Put((unsigned)cidx[i], i == 0 ? 1 : 2);
    }
    for (int i = 0; i < 16; i++) {
        w.Put((unsigned)aidx[i], i == 0 ? 1 : 2);
    }
    return out;
}

/*
**	Rough error of a two-subset split, used to shortlist partitions before the full fits.
*/
float Partition_Estimate(const Block& b, int part, int channels)
{
    float err = 0;
    for (int s = 0; s < 2; s++) {
        int members[16], n = 0;
        for (int i = 0; i < 16; i++) {
            if (TF_BC7_PARTITION2[part][i] == s) {
                members[n++] = i;
            }
        }
        float e0[4], e1[4];
        Principal_Ends(b, members, n, channels, e0, e1);
        float dir[4], len2 = 0;
        for (int c = 0; c < channels; c++) {
            dir[c] = e1[c] - e0[c];
            len2 += dir[c] * dir[c];
        }
        for (int m = 0; m < n; m++) {
            const int* p = b.Px[members[m]];
            float t = 0;
            if (len2 > 0) {
                for (int c = 0; c < channels; c++) {
                    t += (p[c] - e0[c]) * dir[c];
                }
                t /= len2;
            }
            t = t < 0 ? 0 : (t > 1 ? 1 : t);
            for (int c = 0; c < channels; c++) {
                float d = p[c] - (e0[c] + t * dir[c]);
                err += d * d;
            }
        }
    }
    return err;
}

/*
**	Encodes one block in whichever of modes 1, 3, 5, 6 and 7 gives the least error.
*/
void Encode_Block(const Block& b, unsigned char* out)
{
    bool opaque = true;
    for (int i = 0; i < 16; i++) {
        opaque = opaque && b.Px[i][3] == 255;
    }
    Candidate best = {};
    best.Error = 1e30f;
    auto consider = [&](const Candidate& c) {
        if (c.Error < best.Error) {
            best = c;
        }
    };
    consider(Encode_Mode6(b));
    consider(Encode_Mode5(b));
    int two[2], two_count = 0;
    if (opaque) {
        two[two_count++] = 1;
        two[two_count++] = 3;
    } else {
        two[two_count++] = 7;
    }
    if (best.Error > 0) {
        int channels = opaque ? 3 : 4;
        int shortlist[4] = {0, 1, 2, 3};
        float scores[4] = {1e30f, 1e30f, 1e30f, 1e30f};
        for (int p = 0; p < 64; p++) {
            float e = Partition_Estimate(b, p, channels);
            for (int k = 0; k < 4; k++) {
                if (e < scores[k]) {
                    for (int j = 3; j > k; j--) {
                        scores[j] = scores[j - 1];
                        shortlist[j] = shortlist[j - 1];
                    }
                    scores[k] = e;
                    shortlist[k] = p;
                    break;
                }
            }
        }
        for (int m = 0; m < two_count; m++) {
            for (int k = 0; k < 4; k++) {
                consider(Encode_Two(b, two[m], shortlist[k]));
            }
        }
    }
    memcpy(out, best.Data, 16);
}

/*
**	Encodes an RGBA8 image, its width and height multiples of 4, as BC7 blocks in row order.
*/
void Encode_Image(const unsigned char* rgba, unsigned pitch, unsigned width, unsigned height, unsigned char* out)
{
    for (unsigned by = 0; by < height; by += 4) {
        for (unsigned bx = 0; bx < width; bx += 4) {
            Block b;
            for (int y = 0; y < 4; y++) {
                for (int x = 0; x < 4; x++) {
                    const unsigned char* p = rgba + (by + y) * pitch + (bx + x) * 4;
                    int i = y * 4 + x;
                    for (int c = 0; c < 4; c++) {
                        b.Px[i][c] = p[c];
                    }
                    b.Weight[i] = (b.Px[i][3] + 24) / 279.0f;
                    int lean = p[1] - (p[0] > p[2] ? p[0] : p[2]);
                    int spread = (p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]))
                                 - (p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]));
                    b.Grey[i] = p[3] > 0 && lean <= 1 && spread <= 24;
                }
            }
            Encode_Block(b, out);
            out += 16;
        }
    }
}

/*
**	Names the frame the encoder stopped on and returns the failure exit code.
*/
int Fail(const std::string& file, const char* why)
{
    fprintf(stderr, "bc7_encode: %s: %s\n", file.c_str(), why);
    return 1;
}

} // namespace

/*
**	Encodes each "in.raw out.bc7" line read from stdin; stops at the first frame it can't read or write.
*/
int main()
{
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string in, out;
        words >> in >> out;
        FILE* f = fopen(in.c_str(), "rb");
        if (f == NULL) {
            return Fail(in, "can't open");
        }
        unsigned w = 0, h = 0;
        if (fread(&w, 4, 1, f) != 1 || fread(&h, 4, 1, f) != 1 || w % 4 != 0 || h % 4 != 0) {
            fclose(f);
            return Fail(in, "bad size");
        }
        std::vector<unsigned char> px((size_t)w * h * 4);
        size_t got = fread(px.data(), 1, px.size(), f);
        fclose(f);
        if (got != px.size()) {
            return Fail(in, "short file");
        }
        std::vector<unsigned char> blocks((w / 4) * (h / 4) * 16);
        Encode_Image(px.data(), w * 4, w, h, blocks.data());
        f = fopen(out.c_str(), "wb");
        if (f == NULL) {
            return Fail(out, "can't create");
        }
        bool written = fwrite(blocks.data(), 1, blocks.size(), f) == blocks.size();
        fclose(f);
        if (!written) {
            return Fail(out, "can't write");
        }
    }
    return 0;
}
