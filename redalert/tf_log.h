#ifndef TF_LOG_H
#define TF_LOG_H

// Include after function.h, which sets TF_DEV_BUILD. Release builds have no logs, so each call sits under it too.
#if TF_DEV_BUILD

#include <cstdio>

class HouseClass;
class TechnoClass;

/*
**	Adds a line to Documents/CnCRemastered/<file>, up to TF_LOG_LINES a session. The format carries no newline.
*/
void TF_Log(char const* file, char const* format, ...);

/*
**	Adds a line on what a computer player decided to %USERPROFILE%/MOD_DEBUG_AI.txt, after the frame and the house.
*/
void TF_AI_Log(HouseClass const* house, char const* format, ...);

/*
**	The same log's file, for a line written in parts. NULL when it can't be opened.
*/
FILE* TF_AI_Diag_File(void);

/*
**	The name rules.ini gives a unit or building.
*/
char const* TF_Log_Name(TechnoClass const* techno);

#endif

#endif
