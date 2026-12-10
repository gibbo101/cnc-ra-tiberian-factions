#ifndef TF_PATH_LOAD_H
#define TF_PATH_LOAD_H

/*
**	The pathfinder's load: A* cells expanded per logic tick, averaged over recent ticks. While it runs over
**	budget, an AI unit whose search failed waits longer to search again, so crowds can't overrun the sim tick.
*/
void TF_Path_Load_Note(int expansions);
void TF_Path_Load_Tick(long frame);
int TF_Path_Retry_Delay(int base_ticks);
long TF_Path_Load_Average(void);

#endif
