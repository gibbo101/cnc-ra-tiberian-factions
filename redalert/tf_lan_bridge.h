#ifndef TF_LAN_BRIDGE_H
#define TF_LAN_BRIDGE_H

/*
**	While the Settings page's LAN switch is on, sends each LAN lobby broadcast to the players in tf_lan_peers.txt
**	not on this network too; runs once when the launcher loads the DLL. Returns a one-line result for the dev log.
*/
const char* TF_Lan_Bridge_Install(void);

/*
**	True once the bridge's sendto hook is in place, which TF Online relies on to reach Steam players.
*/
bool TF_Lan_Bridge_Hooked(void);

/*
**	The launcher's import slot for a function a DLL exports by ordinal; NULL when the launcher doesn't import it.
*/
void** TF_Launcher_Import_Slot(const char* dll, unsigned short ordinal);

#endif
