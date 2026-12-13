#ifndef TF_SIDEBAR_THEME_H
#define TF_SIDEBAR_THEME_H

/*
**	Sidebar styles: the HUD scene each faction's sidebar loads, the player's pick on the Settings page or the
**	faction's own (docs/ts-sidebar.md). Each machine's own choice, LAN games included.
*/
enum TFSidebarStyle
{
    TF_STYLE_RA,
    TF_STYLE_TD,
    TF_STYLE_TS_GDI,
    TF_STYLE_TS_NOD,
    TF_STYLE_COUNT
};

/*
**	A faction's sidebar style from tf_settings.ini, its own when unset; `faction` is its key (TF_Faction_Key).
*/
TFSidebarStyle TF_Sidebar_Style(const char* faction);

/*
**	The faction's own style, which an unset key gives.
*/
TFSidebarStyle TF_Sidebar_Own_Style(const char* faction);

/*
**	Saves a faction's sidebar style and points its scene at it; its own style clears the key.
*/
void TF_Sidebar_Style_Set(const char* faction, TFSidebarStyle style);

/*
**	In ClientG: starts the worker that finds each faction's scene name in the launcher's faction records and points
**	it at the faction's style. Returns a one-line result for the dev log.
*/
const char* TF_Sidebar_Theme_Install(void);

#endif
