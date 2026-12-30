/*
**	The compressed sprite pack's decoder, against blocks written by hand from the BC7 specification.
*/
#include "tf_bc7.h"
#include "tf_test.h"

#include <cstring>

namespace
{
    // Writes a block's fields, lowest bit first.
    struct Writer
    {
        unsigned char Block[16];
        int At;

        Writer(void)
            : At(0)
        {
            memset(Block, 0, sizeof(Block));
        }
        void Put(int value, int bits)
        {
            for (int i = 0; i < bits; i++, At++) {
                Block[At >> 3] |= ((value >> i) & 1) << (At & 7);
            }
        }
    };

    // A mode 6 block from colour a (low bit clear) to b (low bit set), with one pixel picking each step in turn.
    Writer Mode_6(const int a[4], const int b[4])
    {
        Writer block;
        block.Put(1 << 6, 7);
        for (int c = 0; c < 4; c++) {
            block.Put(a[c] >> 1, 7);
            block.Put(b[c] >> 1, 7);
        }
        block.Put(0, 1);
        block.Put(1, 1);
        for (int i = 0; i < 16; i++) {
            block.Put(i, i == 0 ? 3 : 4);
        }
        return block;
    }
} // namespace

TF_TEST(Textures_a_values_bits_widen_to_eight)
{
    CHECK_EQ(TF_BC7_Expand(0, 5), 0);
    CHECK_EQ(TF_BC7_Expand(31, 5), 255);
    CHECK_EQ(TF_BC7_Expand(63, 6), 255);
    CHECK_EQ(TF_BC7_Expand(16, 5), 132);
    CHECK_EQ(TF_BC7_Expand(200, 8), 200);
    CHECK_EQ(TF_BC7_Mix(10, 200, 0), 10);
    CHECK_EQ(TF_BC7_Mix(10, 200, 64), 200);
    CHECK_EQ(TF_BC7_Mix(0, 255, 32), 128);
}

TF_TEST(Textures_a_block_runs_from_one_colour_to_the_other)
{
    const int from[4] = {10, 20, 30, 0}, to[4] = {211, 101, 31, 255};
    Writer block = Mode_6(from, to);
    CHECK_EQ(block.At, 128);
    unsigned char out[64];
    TF_BC7_Decode(block.Block, 4, 4, out, 16);
    for (int c = 0; c < 4; c++) {
        CHECK_EQ(out[c], from[c]);
        CHECK_EQ(out[15 * 4 + c], to[c]);
        CHECK_EQ(out[7 * 4 + c], (from[c] * (64 - 30) + to[c] * 30 + 32) >> 6);
    }
}

TF_TEST(Textures_a_row_ends_where_the_next_begins)
{
    const int from[4] = {2, 4, 6, 8}, to[4] = {3, 5, 7, 9};
    unsigned char blocks[32], out[4 * 48];
    memcpy(blocks, Mode_6(from, to).Block, 16);
    memcpy(blocks + 16, Mode_6(to, from).Block, 16);
    memset(out, 0xEE, sizeof(out));
    TF_BC7_Decode(blocks, 8, 4, out, 48);
    CHECK_EQ(out[0], 2);
    for (int y = 0; y < 4; y++) {
        for (int x = 32; x < 48; x++) {
            CHECK_EQ(out[y * 48 + x], 0xEE);
        }
    }
}

TF_TEST(Textures_an_unknown_block_is_see_through)
{
    unsigned char block[16] = {}, out[64];
    memset(out, 0xEE, sizeof(out));
    TF_BC7_Decode(block, 4, 4, out, 16);
    for (unsigned char byte : out) {
        CHECK_EQ(byte, 0);
    }
}
