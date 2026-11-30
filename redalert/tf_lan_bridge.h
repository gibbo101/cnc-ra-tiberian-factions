#ifndef TF_LAN_BRIDGE_H
#define TF_LAN_BRIDGE_H

/*
**	Sends each LAN lobby broadcast the launcher makes to the players listed in tf_lan_peers.txt as
**	well; runs once when the launcher loads the DLL. Returns a one-line result for the dev log.
*/
const char* TF_Lan_Bridge_Install(void);

#endif
