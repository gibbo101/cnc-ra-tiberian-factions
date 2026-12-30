#ifndef TF_LOG_H
#define TF_LOG_H

// Include after function.h, which sets TF_DEV_BUILD. Release builds have no logs, so each call sits under it too.
#if TF_DEV_BUILD

class TechnoClass;

/*
**	Adds a line to Documents/CnCRemastered/<file>, up to TF_LOG_LINES a session. The format carries no newline.
*/
void TF_Log(char const* file, char const* format, ...);

/*
**	The name rules.ini gives a unit or building.
*/
char const* TF_Log_Name(TechnoClass const* techno);

#endif

#endif
