/*
**	The music import's codecs, described in docs/music-import.md. The IMA ADPCM expansion follows
**	Westwood's own (common/soscodec.cpp); MS-ADPCM follows Microsoft's published format.
*/
#include "tf_music_codec.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

const short IMA_INDEX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
const short IMA_STEP[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

const int MS_COEF1[7] = {256, 512, 0, 192, 240, 460, 392};
const int MS_COEF2[7] = {0, -256, 0, 64, 0, -208, -232};
const int MS_ADAPT[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
const int MS_BLOCK = 1024;

struct ImaState
{
    int Sample;
    int Index;
};

unsigned Read16(const unsigned char* p)
{
    return p[0] | (p[1] << 8);
}

unsigned Read32(const unsigned char* p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24);
}

int Clamp(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

/*
**	Expands one IMA ADPCM nibble, advancing the channel's state, and returns the sample.
*/
short Ima_Nibble(ImaState& state, int nibble)
{
    int step = IMA_STEP[state.Index];
    int diff = step >> 3;
    if (nibble & 4) {
        diff += step;
    }
    if (nibble & 2) {
        diff += step >> 1;
    }
    if (nibble & 1) {
        diff += step >> 2;
    }
    state.Sample = Clamp(state.Sample + ((nibble & 8) ? -diff : diff), -32768, 32767);
    state.Index = Clamp(state.Index + IMA_INDEX[nibble & 7], 0, 88);
    return (short)state.Sample;
}

/*
**	A RIFF chunk's body by tag in a WAV file, or NULL.
*/
const unsigned char* Wav_Chunk(const unsigned char* data, size_t size, const char* tag, unsigned& length)
{
    if (size < 12 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0) {
        return NULL;
    }
    size_t at = 12;
    while (at + 8 <= size) {
        unsigned chunk = Read32(data + at + 4);
        size_t room = size - at - 8;
        if (memcmp(data + at, tag, 4) == 0) {
            length = (unsigned)(chunk <= room ? chunk : room);
            return data + at + 8;
        }
        if (chunk >= room) {
            break;
        }
        at += 8 + (size_t)chunk + (chunk & 1);
    }
    return NULL;
}

void Put16(std::vector<unsigned char>& out, unsigned value)
{
    out.push_back(value & 0xFF);
    out.push_back((value >> 8) & 0xFF);
}

void Put32(std::vector<unsigned char>& out, unsigned value)
{
    Put16(out, value & 0xFFFF);
    Put16(out, value >> 16);
}

void Put_Tag(std::vector<unsigned char>& out, const char* tag)
{
    out.insert(out.end(), tag, tag + 4);
}

struct MsState
{
    int Sample1;
    int Sample2;
    int Delta;
};

/*
**	Encodes one sample against the predictor pair, advancing the state; returns the 4-bit nibble.
*/
int Ms_Nibble(MsState& state, int predictor, int sample)
{
    int predicted = (state.Sample1 * MS_COEF1[predictor] + state.Sample2 * MS_COEF2[predictor]) / 256;
    int error = sample - predicted;
    int bias = (error < 0) ? -(state.Delta / 2) : state.Delta / 2;
    int nibble = Clamp((error + bias) / state.Delta, -8, 7);
    predicted += nibble * state.Delta;
    state.Sample2 = state.Sample1;
    state.Sample1 = Clamp(predicted, -32768, 32767);
    nibble &= 0x0F;
    state.Delta = (MS_ADAPT[nibble] * state.Delta) >> 8;
    if (state.Delta < 16) {
        state.Delta = 16;
    }
    return nibble;
}

/*
**	A channel's sample at a frame of the PCM, 0 past its end, which pads the last block.
*/
int Frame_Sample(const TfPcm& pcm, size_t frames, size_t frame, int channel)
{
    return frame < frames ? pcm.Samples[frame * pcm.Channels + channel] : 0;
}

} // namespace

bool TF_Decode_Aud(const unsigned char* data, size_t size, TfPcm& pcm)
{
    if (size < 12 || data[11] != 99 || !(data[10] & 2)) {
        return false;
    }
    pcm.Rate = Read16(data);
    pcm.Channels = (data[10] & 1) ? 2 : 1;
    size_t wanted = Read32(data + 6) / 2;
    std::vector<short> channel_samples[2];
    ImaState state[2] = {};
    size_t at = 12;
    while (at + 8 <= size) {
        unsigned packed = Read16(data + at);
        if (Read32(data + at + 4) != 0x0000DEAF || at + 8 + packed > size) {
            return false;
        }
        const unsigned char* chunk = data + at + 8;
        for (unsigned i = 0; i < packed; i++) {
            int channel = (int)(i % pcm.Channels);
            channel_samples[channel].push_back(Ima_Nibble(state[channel], chunk[i] & 0x0F));
            channel_samples[channel].push_back(Ima_Nibble(state[channel], chunk[i] >> 4));
        }
        at += 8 + packed;
    }
    size_t frames = channel_samples[0].size();
    if (pcm.Channels == 2 && channel_samples[1].size() < frames) {
        frames = channel_samples[1].size();
    }
    if (frames * pcm.Channels > wanted) {
        frames = wanted / pcm.Channels;
    }
    pcm.Samples.resize(frames * pcm.Channels);
    for (size_t f = 0; f < frames; f++) {
        for (int c = 0; c < pcm.Channels; c++) {
            pcm.Samples[f * pcm.Channels + c] = channel_samples[c][f];
        }
    }
    return frames > 0;
}

bool TF_Decode_Ima_Wav(const unsigned char* data, size_t size, TfPcm& pcm)
{
    unsigned fmt_length = 0;
    unsigned body_length = 0;
    unsigned fact_length = 0;
    const unsigned char* fmt = Wav_Chunk(data, size, "fmt ", fmt_length);
    const unsigned char* body = Wav_Chunk(data, size, "data", body_length);
    const unsigned char* fact = Wav_Chunk(data, size, "fact", fact_length);
    if (fmt == NULL || body == NULL || fmt_length < 20 || Read16(fmt) != 0x11 || Read16(fmt + 14) != 4) {
        return false;
    }
    pcm.Channels = (int)Read16(fmt + 2);
    pcm.Rate = (int)Read32(fmt + 4);
    unsigned block = Read16(fmt + 12);
    if (pcm.Channels < 1 || pcm.Channels > 2 || block <= 4u * pcm.Channels || (block - 4 * pcm.Channels) % (4 * pcm.Channels) != 0) {
        return false;
    }
    size_t wanted = (fact != NULL && fact_length >= 4) ? Read32(fact) : (size_t)-1;
    pcm.Samples.clear();
    for (size_t at = 0; at + 4 * pcm.Channels <= body_length; at += block) {
        const unsigned char* b = body + at;
        size_t length = (at + block <= body_length) ? block : body_length - at;
        ImaState state[2] = {};
        for (int c = 0; c < pcm.Channels; c++) {
            state[c].Sample = (short)Read16(b + 4 * c);
            state[c].Index = Clamp(b[4 * c + 2], 0, 88);
        }
        size_t groups = (length - 4 * pcm.Channels) / (4 * pcm.Channels);
        size_t frames = 1 + groups * 8;
        size_t first = pcm.Samples.size();
        pcm.Samples.resize(first + frames * pcm.Channels);
        short* out = &pcm.Samples[first];
        for (int c = 0; c < pcm.Channels; c++) {
            out[c] = (short)state[c].Sample;
        }
        const unsigned char* nibbles = b + 4 * pcm.Channels;
        for (size_t g = 0; g < groups; g++) {
            for (int c = 0; c < pcm.Channels; c++) {
                const unsigned char* word = nibbles + (g * pcm.Channels + c) * 4;
                for (int k = 0; k < 8; k++) {
                    int nibble = (k & 1) ? (word[k / 2] >> 4) : (word[k / 2] & 0x0F);
                    out[(1 + g * 8 + k) * pcm.Channels + c] = Ima_Nibble(state[c], nibble);
                }
            }
        }
    }
    size_t frames = pcm.Samples.size() / pcm.Channels;
    if (frames > wanted) {
        pcm.Samples.resize(wanted * pcm.Channels);
    }
    return !pcm.Samples.empty();
}

void TF_Encode_Ms_Adpcm_Wav(const TfPcm& pcm, std::vector<unsigned char>& wav)
{
    int channels = pcm.Channels;
    size_t frames = pcm.Samples.size() / channels;
    size_t per_block = (size_t)(MS_BLOCK - 7 * channels) * 2 / channels + 2;
    size_t blocks = (frames + per_block - 1) / per_block;
    wav.clear();
    wav.reserve(80 + blocks * MS_BLOCK);
    Put_Tag(wav, "RIFF");
    Put32(wav, 0);
    Put_Tag(wav, "WAVE");
    Put_Tag(wav, "fmt ");
    Put32(wav, 50);
    Put16(wav, 2);
    Put16(wav, channels);
    Put32(wav, pcm.Rate);
    Put32(wav, (unsigned)((unsigned long long)pcm.Rate * MS_BLOCK / per_block));
    Put16(wav, MS_BLOCK);
    Put16(wav, 4);
    Put16(wav, 32);
    Put16(wav, (unsigned)per_block);
    Put16(wav, 7);
    for (int i = 0; i < 7; i++) {
        Put16(wav, (unsigned)(MS_COEF1[i] & 0xFFFF));
        Put16(wav, (unsigned)(MS_COEF2[i] & 0xFFFF));
    }
    Put_Tag(wav, "fact");
    Put32(wav, 4);
    Put32(wav, (unsigned)frames);
    Put_Tag(wav, "data");
    Put32(wav, (unsigned)(blocks * MS_BLOCK));

    int carried[2] = {16, 16};
    std::vector<unsigned char> codes(per_block * channels);
    std::vector<unsigned char> trial(per_block);
    for (size_t block = 0; block < blocks; block++) {
        size_t base = block * per_block;
        int chosen[2] = {0, 0};
        int start_delta[2] = {carried[0], carried[1]};
        for (int c = 0; c < channels; c++) {
            long long best = -1;
            int end_delta = 16;
            for (int p = 0; p < 7; p++) {
                MsState state = {Frame_Sample(pcm, frames, base + 1, c), Frame_Sample(pcm, frames, base, c), start_delta[c]};
                long long error = 0;
                for (size_t f = 2; f < per_block; f++) {
                    int sample = Frame_Sample(pcm, frames, base + f, c);
                    trial[f] = (unsigned char)Ms_Nibble(state, p, sample);
                    long long miss = sample - state.Sample1;
                    error += miss * miss;
                }
                if (best < 0 || error < best) {
                    best = error;
                    chosen[c] = p;
                    end_delta = state.Delta;
                    for (size_t f = 2; f < per_block; f++) {
                        codes[f * channels + c] = trial[f];
                    }
                }
            }
            carried[c] = end_delta;
        }
        for (int c = 0; c < channels; c++) {
            wav.push_back((unsigned char)chosen[c]);
        }
        for (int c = 0; c < channels; c++) {
            Put16(wav, (unsigned)(start_delta[c] & 0xFFFF));
        }
        for (int c = 0; c < channels; c++) {
            Put16(wav, (unsigned)(Frame_Sample(pcm, frames, base + 1, c) & 0xFFFF));
        }
        for (int c = 0; c < channels; c++) {
            Put16(wav, (unsigned)(Frame_Sample(pcm, frames, base, c) & 0xFFFF));
        }
        size_t count = (per_block - 2) * channels;
        for (size_t i = 0; i < count; i += 2) {
            unsigned char high = codes[2 * channels + i];
            unsigned char low = codes[2 * channels + i + 1];
            wav.push_back((unsigned char)((high << 4) | low));
        }
    }
    unsigned riff = (unsigned)(wav.size() - 8);
    memcpy(&wav[4], &riff, 4);
}

namespace {

const uint32_t SHA_K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

uint32_t Rotate(uint32_t x, int n)
{
    return (x >> n) | (x << (32 - n));
}

void Sha_Block(uint32_t h[8], const unsigned char* p)
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)p[4 * i] << 24) | (p[4 * i + 1] << 16) | (p[4 * i + 2] << 8) | p[4 * i + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = Rotate(w[i - 15], 7) ^ Rotate(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = Rotate(w[i - 2], 17) ^ Rotate(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = k + (Rotate(e, 6) ^ Rotate(e, 11) ^ Rotate(e, 25)) + ((e & f) ^ (~e & g)) + SHA_K[i] + w[i];
        uint32_t t2 = (Rotate(a, 2) ^ Rotate(a, 13) ^ Rotate(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        k = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += k;
}

} // namespace

void TF_Sha256_Hex(const unsigned char* data, size_t size, char hex[65])
{
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    size_t whole = size & ~(size_t)63;
    for (size_t at = 0; at < whole; at += 64) {
        Sha_Block(h, data + at);
    }
    unsigned char tail[128] = {};
    size_t rest = size - whole;
    memcpy(tail, data + whole, rest);
    tail[rest] = 0x80;
    size_t tail_length = (rest + 9 <= 64) ? 64 : 128;
    unsigned long long bits = (unsigned long long)size * 8;
    for (int i = 0; i < 8; i++) {
        tail[tail_length - 1 - i] = (unsigned char)(bits >> (8 * i));
    }
    for (size_t at = 0; at < tail_length; at += 64) {
        Sha_Block(h, tail + at);
    }
    for (int i = 0; i < 8; i++) {
        snprintf(hex + 8 * i, 9, "%08x", h[i]);
    }
    hex[64] = '\0';
}
