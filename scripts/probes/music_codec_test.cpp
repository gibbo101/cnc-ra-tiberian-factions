// Native check of redalert/tf_music_codec.cpp: decodes an AUD or IMA WAV, writes its PCM and an MS-ADPCM WAV, prints
// the SHA-256. Build: g++ -O2 -I redalert scripts/probes/music_codec_test.cpp redalert/tf_music_codec.cpp
#include "tf_music_codec.h"

#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc, char** argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: %s <in.aud|in.wav> <out.pcm> <out.wav>\n", argv[0]);
        return 2;
    }
    FILE* f = fopen(argv[1], "rb");
    std::vector<unsigned char> data;
    unsigned char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        data.insert(data.end(), buf, buf + n);
    }
    fclose(f);
    char hex[65];
    TF_Sha256_Hex(data.data(), data.size(), hex);
    TfPcm pcm;
    bool ok = (memcmp(data.data(), "RIFF", 4) == 0) ? TF_Decode_Ima_Wav(data.data(), data.size(), pcm)
                                                     : TF_Decode_Aud(data.data(), data.size(), pcm);
    if (!ok) {
        fprintf(stderr, "decode failed\n");
        return 1;
    }
    FILE* p = fopen(argv[2], "wb");
    fwrite(pcm.Samples.data(), 2, pcm.Samples.size(), p);
    fclose(p);
    std::vector<unsigned char> wav;
    TF_Encode_Ms_Adpcm_Wav(pcm, wav);
    FILE* w = fopen(argv[3], "wb");
    fwrite(wav.data(), 1, wav.size(), w);
    fclose(w);
    printf("%s rate=%d channels=%d frames=%zu wav=%zu\n", hex, pcm.Rate, pcm.Channels, pcm.Samples.size() / pcm.Channels, wav.size());
    return 0;
}
