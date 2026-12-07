/*
**	The music import's codecs: Westwood AUD and IMA ADPCM WAV decoding, MS-ADPCM WAV encoding and SHA-256,
**	free of Windows calls (docs/music-import.md).
*/
#ifndef TF_MUSIC_CODEC_H
#define TF_MUSIC_CODEC_H

#include <cstddef>
#include <vector>

struct TfPcm
{
    int Rate;
    int Channels;
    std::vector<short> Samples;
};

/*
**	Decodes a Westwood AUD file (IMA ADPCM, type 99) or an IMA ADPCM WAV (format 0x11) into interleaved
**	16-bit PCM; false on any other format or a damaged file.
*/
bool TF_Decode_Aud(const unsigned char* data, size_t size, TfPcm& pcm);
bool TF_Decode_Ima_Wav(const unsigned char* data, size_t size, TfPcm& pcm);

/*
**	Encodes PCM as an MS-ADPCM WAV file (format 2, 1024-byte blocks), the format Remastered's music uses.
*/
void TF_Encode_Ms_Adpcm_Wav(const TfPcm& pcm, std::vector<unsigned char>& wav);

/*
**	The SHA-256 of data as 64 lower-case hex digits plus a terminator.
*/
void TF_Sha256_Hex(const unsigned char* data, size_t size, char hex[65]);

#endif
