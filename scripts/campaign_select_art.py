#!/usr/bin/env python3
"""Paint the campaign selector's logos, TF_UI_CAMPAIGN_LOGO_<ID>.DDS, one per campaign it lists.

usage: campaign_select_art.py <mod Data/ART/TEXTURES/SRGB dir>
Each is a game's logo over a gold tag, the way the ADD-ONS screen draws a pack (pack_panel_art.logo): the mod's
title for its own campaigns, and the base game's Red Alert and Tiberian Dawn logos, read from its TEXTURES_SRGB.MEG.
License: GPL v3.
"""
import io
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import meg_extract  # noqa: E402
import pack_panel_art  # noqa: E402
import steam_library  # noqa: E402
import title_logo_build  # noqa: E402

GAME_TEXTURES = 'common/CnCRemastered/Data/TEXTURES_SRGB.MEG'
MOD_TITLE = 'UI_RA_MAINLOGO.DDS'               # the mod's own title, in the SRGB dir
RED_ALERT = 'DATA\\ART\\TEXTURES\\SRGB\\UI_RA_MAINLOGO.DDS'
TIBERIAN_DAWN = 'DATA\\ART\\TEXTURES\\SRGB\\UI_C&C_LOGO.DDS'
# Campaign id -> (logo source, tag under it), in the order of the campaign table in redalert/tf_campaigns.cpp.
CAMPAIGN_LOGOS = {
    'TF': (MOD_TITLE, 'CAMPAIGNS'),
    'RA': (RED_ALERT, 'ORIGINAL'),
    'TD': (TIBERIAN_DAWN, 'TIBERIAN DAWN'),
    'RADUST': (RED_ALERT, 'DUST'),
    'TDDUST': (TIBERIAN_DAWN, 'TIBERIAN DUST'),
    'CUSTOM': (MOD_TITLE, 'CUSTOM MISSIONS'),
}


def source_image(srgb, name):
    """A logo source: the mod's title from `srgb`, or a base-game texture."""
    if name == MOD_TITLE:
        return srgb / name
    data = meg_extract.read_member(steam_library.path(GAME_TEXTURES), name)
    return io.BytesIO(data)


def main(srgb_dir):
    srgb = Path(srgb_dir)
    for campaign, (source, tag) in CAMPAIGN_LOGOS.items():
        art = title_logo_build.bleed(pack_panel_art.logo(source_image(srgb, source), tag))
        (srgb / f'TF_UI_CAMPAIGN_LOGO_{campaign}.DDS').write_bytes(title_logo_build.dds_bytes(art))
    print('wrote', len(CAMPAIGN_LOGOS), 'campaign logo(s) in', srgb)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
