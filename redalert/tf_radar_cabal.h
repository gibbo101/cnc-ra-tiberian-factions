#ifndef TF_RADAR_CABAL_H
#define TF_RADAR_CABAL_H

/*
**	In ClientG, on its UI thread: whether this player's radar static shows CABAL (a TS Nod player). Lays him into the
**	stock switch-on sheet or puts its stock frames back; a call before the sheet is found starts the search for it.
*/
void TF_Radar_Cabal_Want(bool on);

#endif
