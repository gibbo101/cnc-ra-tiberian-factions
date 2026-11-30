#ifndef TF_ONLINE_H
#define TF_ONLINE_H

#include <winsock2.h>

/*
**	Carries the launcher's LAN game over Steam to the players in a TF Steam lobby (docs/tf-online.md). Runs once
**	when the launcher loads the DLL; returns a one-line result for the dev log.
*/
const char* TF_Online_Install(void);

/*
**	Called for every datagram the launcher sends: forwards what belongs to a Steam player. True when it took the
**	datagram, so the caller must not send it.
*/
bool TF_Online_Sendto(SOCKET s, const char* buf, int len, const sockaddr_in* to);

#endif
