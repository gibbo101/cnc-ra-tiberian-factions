#ifndef TF_UNIT_RENDER_H
#define TF_UNIT_RENDER_H

/*
**	Hooks ClientG's tile lookup, through which every HD sprite passes, so units can be drawn live from
**	their models (docs/units-drawn-live.md). Runs at DLL load; returns a one-line result for the dev log.
*/
const char* TF_Unit_Render_Install(void);

#endif
