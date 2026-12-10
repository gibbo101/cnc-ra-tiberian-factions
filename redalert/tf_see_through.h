#ifndef TF_SEE_THROUGH_H
#define TF_SEE_THROUGH_H

/*
**	The mark that asks ClientG for an asset's see-through copy: '~' then the asset's own name (docs/stealth-see-through.md).
*/
#define TF_SEE_THROUGH_MARK '~'

/*
**	Hooks ClientG's tile lookup and tile texture so a marked name draws its asset at half alpha, made from the texture
**	already loaded. Runs once, inside ClientG. Returns a one-line result for the dev log.
*/
const char* TF_See_Through_Install(void);

#endif
