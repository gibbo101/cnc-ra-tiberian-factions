#ifndef TF_BC7_H
#define TF_BC7_H

/*
**	BC7 as the compressed sprite pack stores it (docs/sprite-memory.md): 16 bytes per 4 x 4 block, blocks in row
**	order. Plain C++ with no Windows calls, so the pack's encoder (scripts/bc7_encode.cpp) builds from it too.
*/
extern const int TF_BC7_WEIGHTS2[4];
extern const int TF_BC7_WEIGHTS3[8];
extern const int TF_BC7_WEIGHTS4[16];
extern const unsigned char TF_BC7_PARTITION2[64][16];
extern const unsigned char TF_BC7_ANCHOR2[64];

/*
**	Widens a `bits`-bit endpoint value to 8 bits, and mixes two endpoint values `weight` out of 64 towards `b`, as
**	the BC7 specification does.
*/
int TF_BC7_Expand(int value, int bits);
int TF_BC7_Mix(int a, int b, int weight);

/*
**	Decodes blocks into RGBA8 rows `pitch` bytes apart; width and height are multiples of 4. Modes 1, 3, 5, 6 and
**	7 decode, the ones the encoder writes; a block in any other mode comes out transparent.
*/
void TF_BC7_Decode(const unsigned char* blocks, unsigned width, unsigned height, unsigned char* rgba, unsigned pitch);

#endif
