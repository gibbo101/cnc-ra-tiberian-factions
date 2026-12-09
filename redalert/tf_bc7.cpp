/*
**	The BC7 tables and decoder shared by the DLL and the pack's encoder. Bit layouts per the BC7 specification.
*/
#include "tf_bc7.h"

#include <cstring>

const int TF_BC7_WEIGHTS2[4] = {0, 21, 43, 64};
const int TF_BC7_WEIGHTS3[8] = {0, 9, 18, 27, 37, 46, 55, 64};
const int TF_BC7_WEIGHTS4[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

const unsigned char TF_BC7_PARTITION2[64][16] = {
    {0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1}, {0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1},
    {0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1}, {0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 1, 1, 1},
    {0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 1}, {0, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1},
    {0, 0, 0, 1, 0, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1}, {0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 0, 1, 1, 1},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 1}, {0, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1},
    {0, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1},
    {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1},
    {0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 1, 1, 1, 1}, {0, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0}, {0, 1, 1, 1, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0},
    {0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 1, 1, 1, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0}, {0, 1, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0, 1},
    {0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0}, {0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0},
    {0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0}, {0, 0, 1, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 1, 0, 0},
    {0, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1, 0, 0, 0}, {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
    {0, 1, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 0}, {0, 0, 1, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 1, 0, 0},
    {0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1}, {0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1},
    {0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0}, {0, 0, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 0, 0},
    {0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0}, {0, 1, 0, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0},
    {0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1}, {0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1},
    {0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 0}, {0, 0, 0, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 0, 0, 0},
    {0, 0, 1, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 1, 0, 0}, {0, 0, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0, 0},
    {0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0}, {0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1},
    {0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1}, {0, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0},
    {0, 1, 0, 0, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0}, {0, 0, 1, 0, 0, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 1, 0, 0, 1, 0}, {0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 1, 0, 0, 1, 0, 0},
    {0, 1, 1, 0, 1, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 1}, {0, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 0, 1, 0, 0, 1},
    {0, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0}, {0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 0, 1, 1, 0},
    {0, 1, 1, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 0, 0, 1}, {0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 1, 1, 1, 0, 0, 1},
    {0, 1, 1, 1, 1, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1}, {0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1},
    {0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1}, {0, 0, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0},
    {0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0}, {0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 1, 1, 1}};

const unsigned char TF_BC7_ANCHOR2[64] = {15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
                                         15, 2,  8,  2,  2,  8,  8,  15, 2,  8,  2,  2,  8,  8,  2,  2,
                                         15, 15, 6,  8,  2,  8,  15, 15, 2,  8,  2,  2,  2,  15, 15, 6,
                                         6,  2,  6,  8,  15, 15, 2,  2,  15, 15, 15, 15, 15, 2,  2,  15};

namespace {

/*
**	Reads a block's fields from its least significant bit up.
*/
struct Reader
{
    const unsigned char* In;
    int At;

    unsigned Get(int count)
    {
        unsigned value = 0;
        for (int i = 0; i < count; i++, At++) {
            value |= (unsigned)((In[At >> 3] >> (At & 7)) & 1) << i;
        }
        return value;
    }
};

/*
**	Decodes one block into 16 RGBA pixels in row order.
*/
void Decode_Block(const unsigned char* in, unsigned char out[16][4])
{
    int mode = 0;
    while (mode < 8 && !(in[0] & (1 << mode))) {
        mode++;
    }
    if (mode != 1 && mode != 3 && mode != 5 && mode != 6 && mode != 7) {
        memset(out, 0, 64);
        return;
    }
    Reader r = {in, mode + 1};
    int subsets = mode == 5 || mode == 6 ? 1 : 2;
    int part = subsets == 2 ? (int)r.Get(6) : 0;
    int rotation = mode == 5 ? (int)r.Get(2) : 0;
    int color_bits = mode == 1 ? 6 : (mode == 7 ? 5 : 7);
    int alpha_bits = mode == 5 ? 8 : (mode == 6 ? 7 : (mode == 7 ? 5 : 0));
    int ends = subsets * 2;

    int end[4][4];
    for (int c = 0; c < 3; c++) {
        for (int e = 0; e < ends; e++) {
            end[e][c] = (int)r.Get(color_bits);
        }
    }
    for (int e = 0; e < ends; e++) {
        end[e][3] = alpha_bits > 0 ? (int)r.Get(alpha_bits) : 255;
    }
    int pbit[4] = {0, 0, 0, 0};
    bool has_pbit = mode != 5;
    if (mode == 1) {
        pbit[0] = pbit[1] = (int)r.Get(1);
        pbit[2] = pbit[3] = (int)r.Get(1);
    } else if (has_pbit) {
        for (int e = 0; e < ends; e++) {
            pbit[e] = (int)r.Get(1);
        }
    }
    for (int e = 0; e < ends; e++) {
        for (int c = 0; c < 3; c++) {
            end[e][c] = has_pbit ? TF_BC7_Expand((end[e][c] << 1) | pbit[e], color_bits + 1)
                                 : TF_BC7_Expand(end[e][c], color_bits);
        }
        if (alpha_bits > 0) {
            end[e][3] = has_pbit ? TF_BC7_Expand((end[e][3] << 1) | pbit[e], alpha_bits + 1)
                                 : TF_BC7_Expand(end[e][3], alpha_bits);
        }
    }

    int index_bits = mode == 1 ? 3 : (mode == 6 ? 4 : 2);
    const int* weights = index_bits == 2 ? TF_BC7_WEIGHTS2 : (index_bits == 3 ? TF_BC7_WEIGHTS3 : TF_BC7_WEIGHTS4);
    int index[16], alpha_index[16];
    for (int i = 0; i < 16; i++) {
        bool anchor = i == 0 || (subsets == 2 && i == TF_BC7_ANCHOR2[part]);
        index[i] = (int)r.Get(anchor ? index_bits - 1 : index_bits);
    }
    for (int i = 0; i < 16; i++) {
        alpha_index[i] = mode == 5 ? (int)r.Get(i == 0 ? 1 : 2) : index[i];
    }

    for (int i = 0; i < 16; i++) {
        int s = subsets == 2 ? TF_BC7_PARTITION2[part][i] : 0;
        const int* e0 = end[s * 2];
        const int* e1 = end[s * 2 + 1];
        for (int c = 0; c < 3; c++) {
            out[i][c] = (unsigned char)TF_BC7_Mix(e0[c], e1[c], weights[index[i]]);
        }
        int alpha_weight = mode == 5 ? TF_BC7_WEIGHTS2[alpha_index[i]] : weights[index[i]];
        out[i][3] = (unsigned char)(alpha_bits > 0 ? TF_BC7_Mix(e0[3], e1[3], alpha_weight) : 255);
        if (rotation > 0) {
            unsigned char t = out[i][3];
            out[i][3] = out[i][rotation - 1];
            out[i][rotation - 1] = t;
        }
    }
}

} // namespace

int TF_BC7_Expand(int value, int bits)
{
    value <<= 8 - bits;
    return value | (value >> bits);
}

int TF_BC7_Mix(int a, int b, int weight)
{
    return ((64 - weight) * a + weight * b + 32) >> 6;
}

void TF_BC7_Decode(const unsigned char* blocks, unsigned width, unsigned height, unsigned char* rgba, unsigned pitch)
{
    unsigned char px[16][4];
    for (unsigned by = 0; by < height; by += 4) {
        for (unsigned bx = 0; bx < width; bx += 4) {
            Decode_Block(blocks, px);
            blocks += 16;
            for (int y = 0; y < 4; y++) {
                memcpy(rgba + (by + y) * pitch + bx * 4, px[y * 4], 16);
            }
        }
    }
}
