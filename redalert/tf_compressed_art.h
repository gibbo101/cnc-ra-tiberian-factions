#ifndef TF_COMPRESSED_ART_H
#define TF_COMPRESSED_ART_H

/*
**	Hooks ClientG's art loading so each sprite frame Data/TFBC7.PAK holds is never unzipped and its texture is
**	made from the pack's BC7 (docs/sprite-memory.md). Runs at DLL load; returns a one-line result for the dev log.
*/
const char* TF_Compressed_Art_Install(void);

#endif
