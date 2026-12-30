/*
**	The music import's decoders, its encoder read back, and SHA-256 (docs/music-import.md).
*/
#include "tf_music_codec.h"
#include "tf_test.h"

#include <cstring>
#include <cmath>
#include <cstdlib>
#include <string>

namespace
{
    typedef std::vector<unsigned char> Bytes;

    void Put(Bytes& out, unsigned value, int bytes)
    {
        for (int i = 0; i < bytes; i++) {
            out.push_back((value >> (8 * i)) & 0xFF);
        }
    }

    void Put_Text(Bytes& out, const char* text)
    {
        out.insert(out.end(), text, text + strlen(text));
    }

    // A one-chunk AUD of IMA nibbles.
    Bytes Aud(const Bytes& nibbles, bool stereo, int samples)
    {
        Bytes file;
        Put(file, 22050, 2);
        Put(file, (unsigned)nibbles.size() + 8, 4);
        Put(file, samples * 2, 4);
        file.push_back(stereo ? 3 : 2);
        file.push_back(99);
        Put(file, (unsigned)nibbles.size(), 2);
        Put(file, samples * 2, 2);
        Put(file, 0x0000DEAF, 4);
        file.insert(file.end(), nibbles.begin(), nibbles.end());
        return file;
    }

    // A one-block mono IMA WAV: a first sample of 1000 and eight nibbles.
    Bytes Ima_Wav(int frames)
    {
        Bytes file;
        Put_Text(file, "RIFF");
        Put(file, 0, 4);
        Put_Text(file, "WAVEfmt ");
        Put(file, 20, 4);
        Put(file, 0x11, 2);
        Put(file, 1, 2);
        Put(file, 44100, 4);
        Put(file, 0, 4);
        Put(file, 8, 2);
        Put(file, 4, 2);
        Put(file, 2, 2);
        Put(file, 9, 2);
        Put_Text(file, "fact");
        Put(file, 4, 4);
        Put(file, frames, 4);
        Put_Text(file, "data");
        Put(file, 8, 4);
        Put(file, 1000, 2);
        Put(file, 0, 2);
        Put(file, 0xF7, 4);
        return file;
    }

    unsigned Read(const Bytes& file, size_t at, int bytes)
    {
        unsigned value = 0;
        for (int i = 0; i < bytes; i++) {
            value |= file[at + i] << (8 * i);
        }
        return value;
    }

    short Fit(int value)
    {
        return (short)(value < -32768 ? -32768 : (value > 32767 ? 32767 : value));
    }

    // Decodes an MS-ADPCM block of one channel as Microsoft's format describes it.
    void Ms_Block(const Bytes& wav, size_t at, int samples, std::vector<short>& out)
    {
        static const int ONE[7] = {256, 512, 0, 192, 240, 460, 392}, TWO[7] = {0, -256, 0, 64, 0, -208, -232};
        static const int ADAPT[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
        int predictor = wav[at], delta = (short)Read(wav, at + 1, 2);
        int newer = (short)Read(wav, at + 3, 2), older = (short)Read(wav, at + 5, 2);
        out.push_back((short)older);
        out.push_back((short)newer);
        for (int i = 2; i < samples; i++) {
            int byte = wav[at + 7 + (i - 2) / 2];
            int nibble = (i & 1) ? byte & 15 : byte >> 4;
            int step = nibble > 7 ? nibble - 16 : nibble;
            int value = Fit((newer * ONE[predictor] + older * TWO[predictor]) / 256 + step * delta);
            older = newer;
            newer = value;
            out.push_back((short)value);
            delta = ADAPT[nibble] * delta / 256;
            delta = delta < 16 ? 16 : delta;
        }
    }
} // namespace

TF_TEST(Music_an_aud_decodes)
{
    TfPcm pcm;
    Bytes file = Aud({0xF7, 0x00}, false, 4);
    CHECK(TF_Decode_Aud(&file[0], file.size(), pcm));
    CHECK_EQ(pcm.Rate, 22050);
    CHECK_EQ(pcm.Channels, 1);
    CHECK_EQ(pcm.Samples.size(), 4);
    CHECK_EQ(pcm.Samples[0], 11);
    CHECK_EQ(pcm.Samples[1], -19);
}

TF_TEST(Music_a_stereo_aud_keeps_its_sides_apart)
{
    TfPcm pcm;
    Bytes file = Aud({0x07, 0x00}, true, 4);
    CHECK(TF_Decode_Aud(&file[0], file.size(), pcm));
    CHECK_EQ(pcm.Channels, 2);
    CHECK_EQ(pcm.Samples.size(), 4);
    CHECK_EQ(pcm.Samples[0], 11);
    CHECK_EQ(pcm.Samples[1], 0);
    CHECK_EQ(pcm.Samples[3], 0);
}

TF_TEST(Music_an_aud_stops_at_its_stated_length)
{
    TfPcm pcm;
    Bytes file = Aud({0xF7, 0x00}, false, 3);
    CHECK(TF_Decode_Aud(&file[0], file.size(), pcm));
    CHECK_EQ(pcm.Samples.size(), 3);
}

TF_TEST(Music_a_damaged_aud_is_refused)
{
    TfPcm pcm;
    Bytes good = Aud({0xF7, 0x00}, false, 4);
    Bytes bad = good;
    bad[11] = 1;
    CHECK(!TF_Decode_Aud(&bad[0], bad.size(), pcm));
    bad = good;
    bad[16] ^= 1;
    CHECK(!TF_Decode_Aud(&bad[0], bad.size(), pcm));
    CHECK(!TF_Decode_Aud(&good[0], good.size() - 1, pcm));
    CHECK(!TF_Decode_Aud(&good[0], 12, pcm));
    CHECK(!TF_Decode_Aud(&good[0], 5, pcm));
}

TF_TEST(Music_an_ima_wav_decodes)
{
    TfPcm pcm;
    Bytes file = Ima_Wav(9);
    CHECK(TF_Decode_Ima_Wav(&file[0], file.size(), pcm));
    CHECK_EQ(pcm.Rate, 44100);
    CHECK_EQ(pcm.Samples.size(), 9);
    CHECK_EQ(pcm.Samples[0], 1000);
    CHECK_EQ(pcm.Samples[1], 1011);
    CHECK_EQ(pcm.Samples[2], 981);
    file = Ima_Wav(5);
    CHECK(TF_Decode_Ima_Wav(&file[0], file.size(), pcm));
    CHECK_EQ(pcm.Samples.size(), 5);
}

TF_TEST(Music_a_damaged_wav_is_refused)
{
    TfPcm pcm;
    Bytes good = Ima_Wav(9);
    for (size_t size = 0; size < good.size() - 8; size++) {
        CHECK(!TF_Decode_Ima_Wav(&good[0], size, pcm));
    }
    Bytes bad = good;
    bad[20] = 1;
    CHECK(!TF_Decode_Ima_Wav(&bad[0], bad.size(), pcm));
    bad = good;
    bad[22] = 9;
    CHECK(!TF_Decode_Ima_Wav(&bad[0], bad.size(), pcm));
    bad = good;
    bad[32] = 0;
    CHECK(!TF_Decode_Ima_Wav(&bad[0], bad.size(), pcm));
}

TF_TEST(Music_an_encoded_track_plays_back_close_to_itself)
{
    TfPcm pcm;
    pcm.Rate = 22050;
    pcm.Channels = 1;
    for (int i = 0; i < 5000; i++) {
        pcm.Samples.push_back((short)(12000 * sin(i * 0.05) + 3000 * sin(i * 0.31)));
    }
    Bytes wav;
    TF_Encode_Ms_Adpcm_Wav(pcm, wav);
    CHECK_EQ(Read(wav, 4, 4), wav.size() - 8);
    CHECK_EQ(Read(wav, 20, 2), 2);
    CHECK_EQ(Read(wav, 24, 4), 22050);
    int per_block = (int)Read(wav, 38, 2);
    CHECK_EQ(per_block, (1024 - 7) * 2 + 2);
    CHECK_EQ(Read(wav, 78, 4), 5000);
    size_t data = 90;
    CHECK_EQ(Read(wav, 86, 4), wav.size() - data);
    CHECK_EQ((wav.size() - data) % 1024, 0);
    std::vector<short> played;
    for (size_t at = data; at + 1024 <= wav.size(); at += 1024) {
        Ms_Block(wav, at, per_block, played);
    }
    CHECK(played.size() >= pcm.Samples.size());
    double error = 0;
    for (size_t i = 0; i < pcm.Samples.size() && i < played.size(); i++) {
        double miss = pcm.Samples[i] - played[i];
        error += miss * miss;
    }
    CHECK(sqrt(error / pcm.Samples.size()) < 200);
}

TF_TEST(Music_sha256_gives_the_published_answers)
{
    const struct
    {
        std::string Text;
        const char* Hash;
    } known[] = {
        {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
        {std::string(55, 'a'), "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318"},
        {std::string(56, 'a'), "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a"},
        {std::string(64, 'a'), "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb"},
        {std::string(120, 'a'), "2f3d335432c70b580af0e8e1b3674a7c020d683aa5f73aaaedfdc55af904c21c"},
    };
    for (const auto& entry : known) {
        char hex[65];
        TF_Sha256_Hex((const unsigned char*)entry.Text.data(), entry.Text.size(), hex);
        CHECK_TEXT(hex, entry.Hash);
    }
}
