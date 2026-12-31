#!/bin/bash
# Tiberian Factions — rebuild TFASSETS.MIX from TD's CONQUER.MIX.
#
# mix_tools.py pack does NOT merge with the existing archive; it rebuilds
# from scratch. This script captures the canonical TD-prefixed SHP list
# so adding a new separated building means appending one line below and
# re-running.
#
# Each TD SHP is palette-remapped for RA classic-graphics mode before
# packing: TD's house-colour range (176-191) is moved onto RA's (80-95) so
# the engine recolours it per player, and every other index is matched to
# RA's nearest palette colour. Without this, TD sprites render with wrong
# colours in classic mode (the bug Reilsss/EMC never solved).
#
# Run: bash scripts/build_tfassets.sh
set -euo pipefail

CNCDATA="$(python3 "$(dirname "$0")/steam_library.py" path common/CnCRemastered/Data/CNCDATA)"
CONQUER="${CNCDATA}/TIBERIAN_DAWN/CD1/CONQUER.MIX"
TD_PAL="${CNCDATA}/TIBERIAN_DAWN/CD1/TEMPERAT.PAL"
REDALERT="${CNCDATA}/RED_ALERT/CD1/REDALERT.MIX"
# Theatre mix that holds the Tiberium overlay tiles (ti1.tem is a 12-frame
# 24x24 SHP = the 12 density stages) for the classic-mode TIB01 overlay.
TEMPERAT_MIX="${CNCDATA}/TIBERIAN_DAWN/CD1/TEMPERAT.MIX"
OUTMIX="resources/remaster_mods/Vanilla_RA/CCDATA/TFASSETS.MIX"
TMPDIR="$(mktemp -d -t tfassets-XXXXXX)"
CLEAR_DIR="$(cd "$(dirname "$0")" && pwd)/clear_dir.sh"
trap '"$CLEAR_DIR" "$TMPDIR"' EXIT

for f in "$CONQUER" "$TD_PAL" "$REDALERT"; do
    if [[ ! -f "$f" ]]; then
        echo "error: required game file not found: $f" >&2
        echo "       (need a local Steam install of C&C Remastered Collection)" >&2
        exit 1
    fi
done

# RA's temperate palette is the closest-colour remap target. It lives inside
# the encrypted, nested REDALERT.MIX container, so use the dedicated reader.
RA_PAL="${TMPDIR}/RA_TEMPERAT.PAL"
python3 -W ignore scripts/ra_mix_extract.py extract "$REDALERT" TEMPERAT.PAL "$TMPDIR" >/dev/null
mv "${TMPDIR}/TEMPERAT.PAL" "$RA_PAL"

# Canonical list of TD SHPs we ship in TFASSETS.MIX. Format:
#   TD-source-name:TD-prefixed-mod-name
# Add a line per separated building (idle SHP + buildup SHP).
ENTRIES=(
    # M3 Tier 5 — Obelisk of Light (the recipe's vertical slice).
    "OBLI.SHP:TDOBLI.SHP"
    "OBLIMAKE.SHP:TDOBLIMAKE.SHP"
    # M2 Tier 1 — pure-data buildings.
    "NUKE.SHP:TDNUKE.SHP"
    "NUKEMAKE.SHP:TDNUKEMAKE.SHP"
    "NUK2.SHP:TDNUK2.SHP"
    "NUK2MAKE.SHP:TDNUK2MAKE.SHP"
    "PYLE.SHP:TDPYLE.SHP"
    "PYLEMAKE.SHP:TDPYLEMAKE.SHP"
    "SILO.SHP:TDSILO.SHP"
    "SILOMAKE.SHP:TDSILOMAKE.SHP"
    # M3 Tier 2 — defensive turrets.
    "ATWR.SHP:TDATWR.SHP"
    "ATWRMAKE.SHP:TDATWRMAKE.SHP"
    "GTWR.SHP:TDGTWR.SHP"
    "GTWRMAKE.SHP:TDGTWRMAKE.SHP"
    "GUN.SHP:TDGUN.SHP"
    "GUNMAKE.SHP:TDGUNMAKE.SHP"
    "SAM.SHP:TDSAM.SHP"
    "SAMMAKE.SHP:TDSAMMAKE.SHP"
    # M4 Tier 3 — production buildings.
    "HAND.SHP:TDHAND.SHP"
    "HANDMAKE.SHP:TDHANDMAKE.SHP"
    "HPAD.SHP:TDHPAD.SHP"
    "HPADMAKE.SHP:TDHPADMAKE.SHP"
    "FIX.SHP:TDFIX.SHP"
    "FIXMAKE.SHP:TDFIXMAKE.SHP"
    "HQ.SHP:TDHQ.SHP"
    "HQMAKE.SHP:TDHQMAKE.SHP"
    "WEAP.SHP:TDWEAP.SHP"
    "WEAPMAKE.SHP:TDWEAPMAKE.SHP"
    "WEAP2.SHP:TDWEAP2.SHP"
    "AFLD.SHP:TDAFLD.SHP"
    "AFLDMAKE.SHP:TDAFLDMAKE.SHP"
    "FACT.SHP:TDFACT.SHP"
    "FACTMAKE.SHP:TDFACTMAKE.SHP"
    "MCV.SHP:TDMCV.SHP"
    "HARV.SHP:TDHARV.SHP"
    # Combat vehicle arc: GDI Medium Tank (classic SHP for One_Time
    # ImageData + classic-mode render; HD art is the bundled TDMTNK tileset).
    "MTNK.SHP:TDMTNK.SHP"
    "LTNK.SHP:TDLTNK.SHP"
    "HTNK.SHP:TDHTNK.SHP"
    "FTNK.SHP:TDFTNK.SHP"
    "BIKE.SHP:TDBIKE.SHP"
    "JEEP.SHP:TDJEEP.SHP"
    "BGGY.SHP:TDBGGY.SHP"
    "APC.SHP:TDAPC.SHP"
    "STNK.SHP:TDSTNK.SHP"
    "MSAM.SHP:TDMLRS.SHP"
    "MLRS.SHP:TDMSAM.SHP"
    "ARTY.SHP:TDARTY.SHP"
    "HELI.SHP:TDHELI.SHP"
    "ORCA.SHP:TDORCA.SHP"
    "A10.SHP:TDA10.SHP"
    # Tiberium ecosystem -- Visceroid creature (UNIT_TDVICE), spawned when infantry
    # die in Tiberium. Constant-animation blob; vice.shp carries its anim frames.
    "VICE.SHP:TDVICE.SHP"
    # TD's dinosaurs and its ARCO oil tanker, for maps converted from TD: each dinosaur's death anim
    # draws from its own SHP.
    "TRIC.SHP:TDTRIC.SHP"
    "TREX.SHP:TDTREX.SHP"
    "RAPT.SHP:TDRAPT.SHP"
    "STEG.SHP:TDSTEG.SHP"
    "ARCO.SHP:TDARCO.SHP"
    # TD's gunboat and hovercraft: the launcher sizes their HD art by these classic frames.
    "BOAT.SHP:TDBOAT.SHP"
    "LST.SHP:TDLST.SHP"
    "PROC.SHP:TDPROC.SHP"
    "PROCMAKE.SHP:TDPROCMAKE.SHP"
    # M5 Tier 4 — superweapon hosts.
    "EYE.SHP:TDEYE.SHP"
    "EYEMAKE.SHP:TDEYEMAKE.SHP"
    # Combat vehicle arc — vehicle death frag explosion (ANIM_TDFRAG2; TD ANIM_FRAG2
    # uses the SHP named FRAG3). Used by the GDI Medium Tank's death.
    "FRAG3.SHP:TDFRAG3.SHP"
    # M5 Tier 4 — Temple of Nod (Nuclear Strike host).
    "TMPL.SHP:TDTMPL.SHP"
    "TMPLMAKE.SHP:TDTMPLMAKE.SHP"
    # TD infantry muzzle jets — directional spray anims (E4 Flamethrower / E5 Chem Warrior).
    # Classic SHPs so the jet renders in classic mode too (HD uses the RA_VFX TD<X>-<dir> tiles).
    # 8 dirs each in Dir_Facing order; 13 frames, matching the ANIM_FLAME_*/ANIM_CHEM_* ctor stages.
    # Loading these makes the FBALL1 donor-ImageData in adata.cpp One_Time a no-op.
    "FLAME-N.SHP:TDFLAME-N.SHP"
    "FLAME-NE.SHP:TDFLAME-NE.SHP"
    "FLAME-E.SHP:TDFLAME-E.SHP"
    "FLAME-SE.SHP:TDFLAME-SE.SHP"
    "FLAME-S.SHP:TDFLAME-S.SHP"
    "FLAME-SW.SHP:TDFLAME-SW.SHP"
    "FLAME-W.SHP:TDFLAME-W.SHP"
    "FLAME-NW.SHP:TDFLAME-NW.SHP"
    "CHEM-N.SHP:TDCHEM-N.SHP"
    "CHEM-NE.SHP:TDCHEM-NE.SHP"
    "CHEM-E.SHP:TDCHEM-E.SHP"
    "CHEM-SE.SHP:TDCHEM-SE.SHP"
    "CHEM-S.SHP:TDCHEM-S.SHP"
    "CHEM-SW.SHP:TDCHEM-SW.SHP"
    "CHEM-W.SHP:TDCHEM-W.SHP"
    "CHEM-NW.SHP:TDCHEM-NW.SHP"
)

# Extract each SHP from CONQUER.MIX, palette-remap it for RA classic mode,
# then pack the remapped copy under its TD-prefixed name.
PACK_ARGS=()
for entry in "${ENTRIES[@]}"; do
    src="${entry%%:*}"
    dst="${entry##*:}"
    python3 scripts/mix_tools.py extract "$CONQUER" "$src" "$TMPDIR" >/dev/null
    python3 scripts/shptools.py remap "$TMPDIR/$src" "$TMPDIR/remap_$src" "$TD_PAL" "$RA_PAL"
    PACK_ARGS+=("$TMPDIR/remap_$src:$dst")
done

# Tiberian Factions -- classic-mode Tiberium overlay (OVERLAY_TIB01). The engine
# loads it as a non-theatre "TIB01.SHP"; TD's ti1.tem IS already a 12-frame 24x24
# SHP (frame = density 0-11), so we just remap it and pack it under TIB01.SHP.
# Sourced from TEMPERAT.MIX (theatre mix), not CONQUER.MIX. HD mode uses the
# separate tileset art built by scripts/build_tiberium_hd.py.
if [[ -f "$TEMPERAT_MIX" ]]; then
    python3 scripts/mix_tools.py extract "$TEMPERAT_MIX" "ti1.tem" "$TMPDIR" >/dev/null
    python3 scripts/shptools.py remap "$TMPDIR/ti1.tem" "$TMPDIR/remap_TIB01.SHP" "$TD_PAL" "$RA_PAL"
    PACK_ARGS+=("$TMPDIR/remap_TIB01.SHP:TIB01.SHP")

    # Blossom tree rendered as a BUILDING (STRUCT_TDBLOSSOM, IniName "TDBLOSSOM").
    # Classic building art is a non-theatre "TDBLOSSOM.SHP"; TD's 55-frame
    # split2.tem IS the blossom sprite, so remap it and pack it under TDBLOSSOM.SHP.
    python3 scripts/mix_tools.py extract "$TEMPERAT_MIX" "split2.tem" "$TMPDIR" >/dev/null
    python3 scripts/shptools.py remap "$TMPDIR/split2.tem" "$TMPDIR/remap_TDBLOSSOM.SHP" "$TD_PAL" "$RA_PAL"
    PACK_ARGS+=("$TMPDIR/remap_TDBLOSSOM.SHP:TDBLOSSOM.SHP")
else
    echo "warning: $TEMPERAT_MIX not found; classic TIB01/SPLIT2 art skipped" >&2
fi

# TD's terrain templates for the TD theatres (scripts/td_templates.py): TD<NAME>.DES, .TEM and .WIN, TD's own
# classic iconsets converted to RA's format with TD's land types. Packed as-is: a palette remap would corrupt
# the header's dimensions and land types. Every iconset td_ra_tile_map.json lists must be staged.
TEM_STAGE="scripts/_td_tems"
mapfile -t TD_TEMS < <(python3 -c '
import json
suffix = {"desert": "DES", "temperate": "TEM", "winter": "WIN"}
tiles = json.load(open("scripts/td_ra_tile_map.json"))
print("\n".join(sorted({"%s.%s" % (t["ra_name"], suffix[th]) for e in tiles.values() for th, t in e.items()})))')
missing=0
for tem in "${TD_TEMS[@]}"; do
    if [[ -f "$TEM_STAGE/$tem" ]]; then
        PACK_ARGS+=("$TEM_STAGE/$tem:$tem")
    else
        missing=$((missing + 1))
    fi
done
if (( missing )); then
    echo "error: $missing of ${#TD_TEMS[@]} TD iconsets missing from $TEM_STAGE; run scripts/td_templates.py" >&2
    exit 1
fi

# TD's desert trees and rocks (tdata.cpp TERRAIN_TREE4 to TERRAIN_ROCK7): TD's own shapes, packed raw.
DESERT_MIX="${CNCDATA}/TIBERIAN_DAWN/CD1/DESERT.MIX"
if [[ ! -f "$DESERT_MIX" ]]; then
    echo "error: required game file not found: $DESERT_MIX" >&2
    exit 1
fi
for t in t04 t09 t18 rock1 rock2 rock3 rock4 rock5 rock6 rock7; do
    python3 scripts/mix_tools.py extract "$DESERT_MIX" "$t.des" "$TMPDIR" >/dev/null
    PACK_ARGS+=("$TMPDIR/$t.des:$(echo $t | tr a-z A-Z).DES")
done
# TD's desert village houses (bdata.cpp STRUCT_V20 to STRUCT_V37), packed raw as .TEM: buildings on a TD theatre
# load by the borrowed temperate suffix (Theaters[], const.cpp). Without a shape the game never draws them.
for t in v{20..37}; do
    python3 scripts/mix_tools.py extract "$DESERT_MIX" "$t.des" "$TMPDIR" >/dev/null
    PACK_ARGS+=("$TMPDIR/$t.des:${t^^}.TEM")
done

# TSHVR (Hover MLRS) stub, 96 frames of HD art: hull 0-31, rack 32-63, shadow 64-95.
# ⚠ 48x48 matches ShapeSize=48,48: Hover_Rack_Seat (udata.cpp) is classic px at this size, so resizing moves every seat.
python3 scripts/gen_stub_shp.py "$TMPDIR/tshvr_stub.shp" 48 48 96
PACK_ARGS+=("$TMPDIR/tshvr_stub.shp:TSHVR.SHP")

# TS walkers (Titan + Mammoth Mk. II) -- same HD-only stub pattern. Titan gets
# the tank box; the Mk. II's larger 56x56 box makes it render, select and
# health-bar as the hulk it is.
python3 scripts/gen_stub_shp.py "$TMPDIR/tstitn_stub.shp" 56 56 128
PACK_ARGS+=("$TMPDIR/tstitn_stub.shp:TSTITN.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tshmec_stub.shp" 72 72 256
PACK_ARGS+=("$TMPDIR/tshmec_stub.shp:TSHMEC.SHP")

# Dropship-bay delivery pod -- the TS Dropship sprite (TSDSHP.ZIP, TS-HD-Graphics-Pack TSHD_VFX.XML).
# The launcher sizes HD art by the classic size, so the pod needs its own stub: 123 is its 656 canvas x 3/16.
# 4 frames: shape 0 = the ship, 1..3 = pre-scaled shadow silhouettes for the
# growing-shadow descent buckets (Draw_It picks by Height).
python3 scripts/gen_stub_shp.py "$TMPDIR/tsdshp_stub.shp" 123 123 4
PACK_ARGS+=("$TMPDIR/tsdshp_stub.shp:TSDSHP.SHP")

# Mech Division token (UNIT_TSMDIV) -- a sidebar-only purchasable that the
# dropship pod expands into 3 Titans + 2 Wolverines; it never renders on the
# map, the stub exists purely so One_Time resolves its Image cleanly.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmdiv_stub.shp" 16 16 1
PACK_ARGS+=("$TMPDIR/tsmdiv_stub.shp:TSMDIV.SHP")
# The Mk. I Reserve token (UNIT_TS4PAIR), the same: the pod lands two Mammoth Mk. Is.
python3 scripts/gen_stub_shp.py "$TMPDIR/ts4pair_stub.shp" 16 16 1
PACK_ARGS+=("$TMPDIR/ts4pair_stub.shp:TS4PAIR.SHP")
# TS units wave (Harvester / Wolverine / Disruptor / Amphibious APC) -- same
# HD-only stub pattern; frame counts match the HD zips (rot-only, walk, or
# body+turret) and dims match each unit's rules.ini ShapeSize.
# TSHARV 72x72: its 384 canvas at EA's own density (5.33 canvas px per classic px), so the HD truck's
# pixels draw one for one with EA's TD and RA harvesters'.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsharv_stub.shp" 72 72 64
PACK_ARGS+=("$TMPDIR/tsharv_stub.shp:TSHARV.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tssmec_stub.shp" 48 48 128
PACK_ARGS+=("$TMPDIR/tssmec_stub.shp:TSSMEC.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tssonic_stub.shp" 56 56 64
PACK_ARGS+=("$TMPDIR/tssonic_stub.shp:TSSONIC.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsapc_stub.shp" 48 48 64
PACK_ARGS+=("$TMPDIR/tsapc_stub.shp:TSAPC.SHP")
# Mammoth Mk. I -- HD-only voxel render on a 512 canvas (body+turret 64 frames).
python3 scripts/gen_stub_shp.py "$TMPDIR/ts4tnk_stub.shp" 64 64 64
PACK_ARGS+=("$TMPDIR/ts4tnk_stub.shp:TS4TNK.SHP")
# RA2 easter-egg tanks (Apocalypse / Prism Tank) -- HD-only voxel renders, body+turret 64
# frames; the stub's dims are the box the launcher fits each canvas into (canvas / 8).
python3 scripts/gen_stub_shp.py "$TMPDIR/r2apoc_stub.shp" 56 56 64
PACK_ARGS+=("$TMPDIR/r2apoc_stub.shp:R2APOC.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/r2pris_stub.shp" 48 48 64
PACK_ARGS+=("$TMPDIR/r2pris_stub.shp:R2PRIS.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/c3mk3_stub.shp" 64 64 128
PACK_ARGS+=("$TMPDIR/c3mk3_stub.shp:C3MK3.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/c3pred_stub.shp" 48 48 128
PACK_ARGS+=("$TMPDIR/c3pred_stub.shp:C3PRED.SHP")
# TS aircraft (Orca Fighter / Orca Bomber / Carryall / Orca Transport) -- HD-only voxel renders, 32
# facings each; dims match each one's rules.ini ShapeSize.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsorca_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsorca_stub.shp:TSORCA.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsorcab_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsorcab_stub.shp:TSORCAB.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tscarry_stub.shp" 56 56 32
PACK_ARGS+=("$TMPDIR/tscarry_stub.shp:TSCARRY.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsorcatran_stub.shp" 62 62 32
PACK_ARGS+=("$TMPDIR/tsorcatran_stub.shp:TSORCATRAN.SHP")
# TS Juggernaut -- 202 shapes: 120 walk + 32 deployed at rest + 32 deployed aiming + 18 deploy ladder.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsjugg_stub.shp" 56 56 202
PACK_ARGS+=("$TMPDIR/tsjugg_stub.shp:TSJUGG.SHP")
# TS Limpet Drone -- 10 crawl frames then their 10 shadows, no facings (24x24 = ShapeSize). Its mine's stubs sit with the buildings below.
python3 scripts/gen_stub_shp.py "$TMPDIR/tslimp_stub.shp" 24 24 20
PACK_ARGS+=("$TMPDIR/tslimp_stub.shp:TSLIMP.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmemp_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsmemp_stub.shp:TSMEMP.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tslpst_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tslpst_stub.shp:TSLPST.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmwar_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsmwar_stub.shp:TSMWAR.SHP")
# TS Nod's vehicles and aircraft (ts_pack_hd_buildings.py): 32 facings, each stub its canvas / 8 = its ShapeSize;
# the Nod MCV and the Fist of Nod share the TS MCV's and the Mobile War Factory's art.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsnmcv_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsnmcv_stub.shp:TSNMCV.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsbggy_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsbggy_stub.shp:TSBGGY.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsbike_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsbike_stub.shp:TSBIKE.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsart2_stub.shp" 52 52 32
PACK_ARGS+=("$TMPDIR/tsart2_stub.shp:TSART2.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsstnk_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsstnk_stub.shp:TSSTNK.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsrepair_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsrepair_stub.shp:TSREPAIR.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsweed_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsweed_stub.shp:TSWEED.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tssgen_stub.shp" 56 56 32
PACK_ARGS+=("$TMPDIR/tssgen_stub.shp:TSSGEN.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsfist_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsfist_stub.shp:TSFIST.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsapache_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsapache_stub.shp:TSAPACHE.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsscrin_stub.shp" 48 48 32
PACK_ARGS+=("$TMPDIR/tsscrin_stub.shp:TSSCRIN.SHP")
# The Cyborg Reaper: walk 0-95, standing 96-103, death 104-116 on the 384 canvas.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsreaper_stub.shp" 48 48 117
PACK_ARGS+=("$TMPDIR/tsreaper_stub.shp:TSREAPER.SHP")
# TS Tick Tank -- 64 shapes: hull 0-31 + turret 32-63 on the 384 canvas (48x48 = ShapeSize). Dug in (TSTICK):
# 128 shapes in the turret layout on the 256 canvas of its 1x1 plot, and the 25-frame dig-in.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsttnk_stub.shp" 48 48 64
PACK_ARGS+=("$TMPDIR/tsttnk_stub.shp:TSTTNK.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tstick_stub.shp" 48 48 128
PACK_ARGS+=("$TMPDIR/tstick_stub.shp:TSTICK.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tstickmk_stub.shp" 48 48 25
PACK_ARGS+=("$TMPDIR/tstickmk_stub.shp:TSTICKMAKE.SHP")
# The Artillery deployed (TSART2D): 128 shapes in the turret layout on its 512 canvas, and its 16-frame deploy.
# The Stealth Generator deployed (TSSGEND): its idle loop, healthy then damaged, and its 20-frame deploy.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsart2d_stub.shp" 96 96 128
PACK_ARGS+=("$TMPDIR/tsart2d_stub.shp:TSART2D.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsart2dmk_stub.shp" 96 96 16
PACK_ARGS+=("$TMPDIR/tsart2dmk_stub.shp:TSART2DMAKE.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tssgend_stub.shp" 72 48 20
PACK_ARGS+=("$TMPDIR/tssgend_stub.shp:TSSGEND.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tssgendmk_stub.shp" 72 48 20
PACK_ARGS+=("$TMPDIR/tssgendmk_stub.shp:TSSGENDMAKE.SHP")
# Subterranean pair (Devil's Tongue / Sub APC) -- 177 shapes each: 32 driving + 40 dive + 40 emerge
# pitch-ladder frames + a 64-frame track loop (docs/subterranean-design.md).
python3 scripts/gen_stub_shp.py "$TMPDIR/tssubtank_stub.shp" 48 48 177
PACK_ARGS+=("$TMPDIR/tssubtank_stub.shp:TSSUBTANK.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tssapc_stub.shp" 48 48 177
PACK_ARGS+=("$TMPDIR/tssapc_stub.shp:TSSAPC.SHP")
# TS-tree buildings with TS-authentic footprints (docs/ts-gdi-tree-plan.md):
# classic stubs declare each one's canvas dims (dims x5.33 = HD canvas); the
# MAKE stubs carry the construction frame count the HD buildup zips ship.
# Size pass: the launcher maps the canvas onto the stub box
# CENTERED on the BSIZE box, so stub height beyond the box splits into equal
# art halos above and below it. (Selection boxes come from the FOUNDATION,
# not the stub — bdata Dimensions(), foundation−20%.)
# ts_stub emits a TS building's stub after checking its dimensions against the
# canvas ts_pack_tree.py actually packed. The launcher scales a building's
# canvas onto its stub box, so a canvas that grows without the stub growing to
# match renders the building at the wrong size and nothing else looks wrong --
# the failure is silent and only shows up as "that building looks small".
ts_stub() { # <INI> <out.shp> <w> <h> <frames>
    python3 - "$1" "$3" "$4" <<'PY'
import json, os, sys
ini, w, h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
manifest = "scripts/ts_stub_dims.json"
if os.path.exists(manifest):
    want = json.load(open(manifest)).get(ini)
    if want and list(want) != [w, h]:
        sys.exit(f"{ini}: stub is {w}x{h} but the packed canvas needs {want[0]}x{want[1]}. "
                 f"Re-run scripts/ts_pack_hd_buildings.py or scripts/ts_pack_tree.py, or correct the stub here.")
PY
    python3 scripts/gen_stub_shp.py "$2" "$3" "$4" "$5"
}

# TSPROC 96x120 = the HD refinery's 512x640 canvas, whole cells centred on its 4x3 plot: the
# building turned 22.5 degrees inside the plot's columns, its top in the row above, the bib on its south edge.
ts_stub TSPROC "$TMPDIR/tsproc_stub.shp" 96 120 2
PACK_ARGS+=("$TMPDIR/tsproc_stub.shp:TSPROC.SHP")
ts_stub TSPROC "$TMPDIR/tsprocmk_stub.shp" 96 120 24
PACK_ARGS+=("$TMPDIR/tsprocmk_stub.shp:TSPROCMAKE.SHP")
# The flare stack's fire (20 lit, then 20 empty) shares the refinery's canvas.
ts_stub TSPROC "$TMPDIR/tsprocfr_stub.shp" 96 120 40
PACK_ARGS+=("$TMPDIR/tsprocfr_stub.shp:TSPROCFR.SHP")
# ...and its front, drawn over a docked truck: the idle loop's 32 frames masked to the building in front of
# the dock lane.
ts_stub TSPROC "$TMPDIR/tsprocnf_stub.shp" 96 120 32
PACK_ARGS+=("$TMPDIR/tsprocnf_stub.shp:TSPROCNF.SHP")
# TSWEAP 96x96 = the HD war factory's 512x512 canvas, whole cells centred on its 3x3 plot: RA's war factory
# slot, the roof and the build-up's raised poles reaching into the row behind, the shadow and debris past the sides.
ts_stub TSWEAP "$TMPDIR/tsweap_stub.shp" 96 96 2
PACK_ARGS+=("$TMPDIR/tsweap_stub.shp:TSWEAP.SHP")
ts_stub TSWEAP "$TMPDIR/tsweapmk_stub.shp" 96 96 26
# The door, under-door and near-face layers share the building's canvas.
ts_stub TSWEAP "$TMPDIR/tsweapdr_stub.shp" 96 96 18
PACK_ARGS+=("$TMPDIR/tsweapdr_stub.shp:TSWEAPDR.SHP")
ts_stub TSWEAP "$TMPDIR/tsweapud_stub.shp" 96 96 4
PACK_ARGS+=("$TMPDIR/tsweapud_stub.shp:TSWEAPUD.SHP")
# The near face (the building but for its door bay), the idle cycle x healthy/damaged.
ts_stub TSWEAP "$TMPDIR/tsweapnf_stub.shp" 96 96 64
PACK_ARGS+=("$TMPDIR/tsweapnf_stub.shp:TSWEAPNF.SHP")
ts_stub TSWEAP "$TMPDIR/tsweapnu_stub.shp" 96 96 64
PACK_ARGS+=("$TMPDIR/tsweapnu_stub.shp:TSWEAPNU.SHP")
# Its door frame, the near face's middle columns, drawn over a vehicle in the bay.
ts_stub TSWEAP "$TMPDIR/tsweapnp_stub.shp" 96 96 64
PACK_ARGS+=("$TMPDIR/tsweapnp_stub.shp:TSWEAPNP.SHP")
# TSDWEAP 96x72 = the deployed Mobile War Factory's 512x384 canvas, whole cells centred on its 3x3 plot: a
# 120-step idle cycle on the near face, a 12-stage shutter.
ts_stub TSDWEAP "$TMPDIR/tsdweap_stub.shp" 96 72 2
PACK_ARGS+=("$TMPDIR/tsdweap_stub.shp:TSDWEAP.SHP")
ts_stub TSDWEAP "$TMPDIR/tsdweapmk_stub.shp" 96 72 19
PACK_ARGS+=("$TMPDIR/tsdweapmk_stub.shp:TSDWEAPMAKE.SHP")
ts_stub TSDWEAP "$TMPDIR/tsdweapdr_stub.shp" 96 72 24
PACK_ARGS+=("$TMPDIR/tsdweapdr_stub.shp:TSDWEAPDR.SHP")
ts_stub TSDWEAP "$TMPDIR/tsdweapud_stub.shp" 96 72 4
PACK_ARGS+=("$TMPDIR/tsdweapud_stub.shp:TSDWEAPUD.SHP")
ts_stub TSDWEAP "$TMPDIR/tsdweapnf_stub.shp" 96 72 240
PACK_ARGS+=("$TMPDIR/tsdweapnf_stub.shp:TSDWEAPNF.SHP")
ts_stub TSDWEAP "$TMPDIR/tsdweapnu_stub.shp" 96 72 240
PACK_ARGS+=("$TMPDIR/tsdweapnu_stub.shp:TSDWEAPNU.SHP")
ts_stub TSDWEAP "$TMPDIR/tsdweapnp_stub.shp" 96 72 240
PACK_ARGS+=("$TMPDIR/tsdweapnp_stub.shp:TSDWEAPNP.SHP")
# TSPILE 72x72 = the HD barracks' 384x384 canvas, whole cells centred on its 2x1 plot: the flag either
# side, the masts and flag in the row behind, empty canvas over the bib row in front.
ts_stub TSPILE "$TMPDIR/tspile_stub.shp" 72 72 2
PACK_ARGS+=("$TMPDIR/tspile_stub.shp:TSPILE.SHP")
ts_stub TSPILE "$TMPDIR/tspilemk_stub.shp" 72 72 24
PACK_ARGS+=("$TMPDIR/tspilemk_stub.shp:TSPILEMAKE.SHP")
# TS Limpet Mine on a 48x48 stub (the build-up's standing drone overhangs the 1x1 plot).
ts_stub TSDLIMP "$TMPDIR/tsdlimp_stub.shp" 48 48 20
PACK_ARGS+=("$TMPDIR/tsdlimp_stub.shp:TSDLIMP.SHP")
ts_stub TSDLIMP "$TMPDIR/tsdlimpmk_stub.shp" 48 48 42
PACK_ARGS+=("$TMPDIR/tsdlimpmk_stub.shp:TSDLIMPMAKE.SHP")
# TSDPSA 48x72 = the deployed sensor array's 256x384 canvas, whole cells centred on its 1x1 plot.
ts_stub TSDPSA "$TMPDIR/tsdpsa_stub.shp" 48 72 10
PACK_ARGS+=("$TMPDIR/tsdpsa_stub.shp:TSDPSA.SHP")
ts_stub TSDPSA "$TMPDIR/tsdpsamk_stub.shp" 48 72 36
PACK_ARGS+=("$TMPDIR/tsdpsamk_stub.shp:TSDPSAMAKE.SHP")
PACK_ARGS+=("$TMPDIR/tsweapmk_stub.shp:TSWEAPMAKE.SHP")
# TSRADR 48x96 = the HD radar's 256x512 canvas, its 2x4 box: the pads on the south row, the tower, dish
# and antennas over the three rows behind.
ts_stub TSRADR "$TMPDIR/tsradr_stub.shp" 48 96 2
PACK_ARGS+=("$TMPDIR/tsradr_stub.shp:TSRADR.SHP")
ts_stub TSRADR "$TMPDIR/tsradrmk_stub.shp" 48 96 26
# TSDEPT 72x72 = the HD service depot's 384x384 canvas, its 3x3 plot; its repair flash (TSDEPTRP)
# draws on the same stub.
ts_stub TSDEPT "$TMPDIR/tsdept_stub.shp" 72 72 2
PACK_ARGS+=("$TMPDIR/tsdept_stub.shp:TSDEPT.SHP")
ts_stub TSDEPT "$TMPDIR/tsdeptmk_stub.shp" 72 72 19
PACK_ARGS+=("$TMPDIR/tsdeptmk_stub.shp:TSDEPTMAKE.SHP")
# TSHPAD 48x72 = the HD helipad's 256x384 canvas centred on its 2x2 plot, the art raised half a cell.
ts_stub TSHPAD "$TMPDIR/tshpad_stub.shp" 48 72 2
PACK_ARGS+=("$TMPDIR/tshpad_stub.shp:TSHPAD.SHP")
ts_stub TSHPAD "$TMPDIR/tshpadmk_stub.shp" 48 72 24
PACK_ARGS+=("$TMPDIR/tshpadmk_stub.shp:TSHPADMAKE.SHP")
# TSDROP 96x96 = the HD dropship bay's 512x512 canvas, whole cells centred on the deck's 3x2 plot, the art 3 px
# east where its old 99-wide stub put it.
ts_stub TSDROP "$TMPDIR/tsdrop_stub.shp" 96 96 2
PACK_ARGS+=("$TMPDIR/tsdrop_stub.shp:TSDROP.SHP")
ts_stub TSDROP "$TMPDIR/tsdropmk_stub.shp" 96 96 19
PACK_ARGS+=("$TMPDIR/tsdropmk_stub.shp:TSDROPMAKE.SHP")
# TSPOWR 48x72 = the HD rebuild's 256x384 canvas, whole cells centred on its 2x2 plot: the cooling
# tower rising into the headroom row, the base's front lip just past the plot.
ts_stub TSPOWR "$TMPDIR/tspowr_stub.shp" 48 72 2
PACK_ARGS+=("$TMPDIR/tspowr_stub.shp:TSPOWR.SHP")
# TSPULS 48x48 = the HD EMP cannon's mound (healthy + damaged) on its 2x2 plot, the canvas the plot. The head
# (TSPULST, 32 facings) rises above it on 256x384, whole cells centred on the same plot.
ts_stub TSPULS "$TMPDIR/tspuls_stub.shp" 48 48 2
ts_stub TSPULST "$TMPDIR/tspulst_stub.shp" 48 72 32
PACK_ARGS+=("$TMPDIR/tspulst_stub.shp:TSPULST.SHP")
PACK_ARGS+=("$TMPDIR/tspuls_stub.shp:TSPULS.SHP")
ts_stub TSPULS "$TMPDIR/tspulsmk_stub.shp" 48 48 13
PACK_ARGS+=("$TMPDIR/tspulsmk_stub.shp:TSPULSMAKE.SHP")
ts_stub TSPOWR "$TMPDIR/tspowrmk_stub.shp" 48 72 24
PACK_ARGS+=("$TMPDIR/tspowrmk_stub.shp:TSPOWRMAKE.SHP")
# TSTURB 24x24 on a 1x1: the power-turbine addon's placement GHOST (it never
# stands on the map — placement installs it into a TSPOWR). No MAKE stub: the
# buildup state is unreachable.
ts_stub TSTURB "$TMPDIR/tsturb_stub.shp" 24 24 2
PACK_ARGS+=("$TMPDIR/tsturb_stub.shp:TSTURB.SHP")
# TSWALL 24x24 = the HD wall's 128x128 canvas, its cell: the TS concrete wall OVERLAY's classic stub
# (the engine loads walls as non-theatre "<INI>.SHP" by IniName). 48 frames =
# 16 join icons x 3 damage stages, RA's wall layout. No MAKE stub:
# walls never enumerate in the buildup state (dllinterface IsWall guard).
ts_stub TSWALL "$TMPDIR/tswall_stub.shp" 24 24 48
PACK_ARGS+=("$TMPDIR/tswall_stub.shp:TSWALL.SHP")
# TSNWALL: the TS Nod wall overlay's classic stub, TSWALL's twin.
ts_stub TSNWALL "$TMPDIR/tsnwall_stub.shp" 24 24 48
PACK_ARGS+=("$TMPDIR/tsnwall_stub.shp:TSNWALL.SHP")
# TS GDI gates (HD canvas = the footprint): east-west 72x24, north-south 24x72; 20 door frames
# (10 stages, healthy + damaged) and the 10-frame rise out of the slot.
ts_stub TSGATEH "$TMPDIR/tsgateh_stub.shp" 72 24 20
PACK_ARGS+=("$TMPDIR/tsgateh_stub.shp:TSGATEH.SHP")
ts_stub TSGATEH "$TMPDIR/tsgatehmk_stub.shp" 72 24 10
PACK_ARGS+=("$TMPDIR/tsgatehmk_stub.shp:TSGATEHMAKE.SHP")
ts_stub TSGATEV "$TMPDIR/tsgatev_stub.shp" 24 72 20
PACK_ARGS+=("$TMPDIR/tsgatev_stub.shp:TSGATEV.SHP")
ts_stub TSGATEV "$TMPDIR/tsgatevmk_stub.shp" 24 72 10
PACK_ARGS+=("$TMPDIR/tsgatevmk_stub.shp:TSGATEVMAKE.SHP")
# The other gates: the same canvases, each with its own door frame count (the Tesla gate's
# 20 door frames are followed by its 6 shut-loop frames).
ts_stub TSNGATEH "$TMPDIR/tsngateh_stub.shp" 72 24 14
PACK_ARGS+=("$TMPDIR/tsngateh_stub.shp:TSNGATEH.SHP")
ts_stub TSNGATEH "$TMPDIR/tsngatehmk_stub.shp" 72 24 7
PACK_ARGS+=("$TMPDIR/tsngatehmk_stub.shp:TSNGATEHMAKE.SHP")
ts_stub TSNGATEV "$TMPDIR/tsngatev_stub.shp" 24 72 14
PACK_ARGS+=("$TMPDIR/tsngatev_stub.shp:TSNGATEV.SHP")
ts_stub TSNGATEV "$TMPDIR/tsngatevmk_stub.shp" 24 72 7
PACK_ARGS+=("$TMPDIR/tsngatevmk_stub.shp:TSNGATEVMAKE.SHP")
ts_stub ALGATEH "$TMPDIR/algateh_stub.shp" 72 24 20
PACK_ARGS+=("$TMPDIR/algateh_stub.shp:ALGATEH.SHP")
ts_stub ALGATEH "$TMPDIR/algatehmk_stub.shp" 72 24 10
PACK_ARGS+=("$TMPDIR/algatehmk_stub.shp:ALGATEHMAKE.SHP")
ts_stub ALGATEV "$TMPDIR/algatev_stub.shp" 24 72 20
PACK_ARGS+=("$TMPDIR/algatev_stub.shp:ALGATEV.SHP")
ts_stub ALGATEV "$TMPDIR/algatevmk_stub.shp" 24 72 10
PACK_ARGS+=("$TMPDIR/algatevmk_stub.shp:ALGATEVMAKE.SHP")
ts_stub SVGATEH "$TMPDIR/svgateh_stub.shp" 72 24 26
PACK_ARGS+=("$TMPDIR/svgateh_stub.shp:SVGATEH.SHP")
ts_stub SVGATEH "$TMPDIR/svgatehmk_stub.shp" 72 24 10
PACK_ARGS+=("$TMPDIR/svgatehmk_stub.shp:SVGATEHMAKE.SHP")
ts_stub SVGATEV "$TMPDIR/svgatev_stub.shp" 24 72 26
PACK_ARGS+=("$TMPDIR/svgatev_stub.shp:SVGATEV.SHP")
ts_stub SVGATEV "$TMPDIR/svgatevmk_stub.shp" 24 72 10
PACK_ARGS+=("$TMPDIR/svgatevmk_stub.shp:SVGATEVMAKE.SHP")
ts_stub TDGGATEH "$TMPDIR/tdggateh_stub.shp" 72 24 20
PACK_ARGS+=("$TMPDIR/tdggateh_stub.shp:TDGGATEH.SHP")
ts_stub TDGGATEH "$TMPDIR/tdggatehmk_stub.shp" 72 24 10
PACK_ARGS+=("$TMPDIR/tdggatehmk_stub.shp:TDGGATEHMAKE.SHP")
ts_stub TDGGATEV "$TMPDIR/tdggatev_stub.shp" 24 72 20
PACK_ARGS+=("$TMPDIR/tdggatev_stub.shp:TDGGATEV.SHP")
ts_stub TDGGATEV "$TMPDIR/tdggatevmk_stub.shp" 24 72 10
PACK_ARGS+=("$TMPDIR/tdggatevmk_stub.shp:TDGGATEVMAKE.SHP")
ts_stub TDNGATEH "$TMPDIR/tdngateh_stub.shp" 72 24 20
PACK_ARGS+=("$TMPDIR/tdngateh_stub.shp:TDNGATEH.SHP")
ts_stub TDNGATEH "$TMPDIR/tdngatehmk_stub.shp" 72 24 10
PACK_ARGS+=("$TMPDIR/tdngatehmk_stub.shp:TDNGATEHMAKE.SHP")
ts_stub TDNGATEV "$TMPDIR/tdngatev_stub.shp" 24 72 20
PACK_ARGS+=("$TMPDIR/tdngatev_stub.shp:TDNGATEV.SHP")
ts_stub TDNGATEV "$TMPDIR/tdngatevmk_stub.shp" 24 72 10
PACK_ARGS+=("$TMPDIR/tdngatevmk_stub.shp:TDNGATEVMAKE.SHP")
# TS component tower family: TSCTWR bare tower 2 frames (healthy/damaged) + rising buildup; TSVULC armed
# tower = 32 facings x {idle, recoil, damaged idle, damaged recoil} like TDGUN.
# Every tower is 48x72: a 256x384 canvas centred on its 1x2 plot, the tower's
# cell and the head's headroom above it.
ts_stub TSCTWR "$TMPDIR/tsctwr_stub.shp" 48 72 2
PACK_ARGS+=("$TMPDIR/tsctwr_stub.shp:TSCTWR.SHP")
ts_stub TSCTWR "$TMPDIR/tsctwrmk_stub.shp" 48 72 17
PACK_ARGS+=("$TMPDIR/tsctwrmk_stub.shp:TSCTWRMAKE.SHP")
ts_stub TSVULC "$TMPDIR/tsvulc_stub.shp" 48 72 128
PACK_ARGS+=("$TMPDIR/tsvulc_stub.shp:TSVULC.SHP")
ts_stub TSVULC "$TMPDIR/tsvulcmk_stub.shp" 48 72 17
PACK_ARGS+=("$TMPDIR/tsvulcmk_stub.shp:TSVULCMAKE.SHP")
ts_stub TSROCK "$TMPDIR/tsrock_stub.shp" 48 72 128
PACK_ARGS+=("$TMPDIR/tsrock_stub.shp:TSROCK.SHP")
ts_stub TSROCK "$TMPDIR/tsrockmk_stub.shp" 48 72 17
PACK_ARGS+=("$TMPDIR/tsrockmk_stub.shp:TSROCKMAKE.SHP")
ts_stub TSCSAM "$TMPDIR/tscsam_stub.shp" 48 72 128
PACK_ARGS+=("$TMPDIR/tscsam_stub.shp:TSCSAM.SHP")
ts_stub TSCSAM "$TMPDIR/tscsammk_stub.shp" 48 72 17
PACK_ARGS+=("$TMPDIR/tscsammk_stub.shp:TSCSAMMAKE.SHP")
# TSPLUG 72x96 = the HD upgrade center's 384x512 canvas, whole cells centred on its 2x2 plot (TS Upgrade
# Centre, addon host), its bib row in front: the antennas in the row above, the shadow in the column east.
ts_stub TSPLUG "$TMPDIR/tsplug_stub.shp" 72 96 2
PACK_ARGS+=("$TMPDIR/tsplug_stub.shp:TSPLUG.SHP")
ts_stub TSPLUG "$TMPDIR/tsplugmk_stub.shp" 72 96 24
PACK_ARGS+=("$TMPDIR/tsplugmk_stub.shp:TSPLUGMAKE.SHP")
# TSPION 24x24: the Ion Cannon Uplink plug's placement ghost (never on map).
ts_stub TSPION "$TMPDIR/tspion_stub.shp" 24 24 2
PACK_ARGS+=("$TMPDIR/tspion_stub.shp:TSPION.SHP")
# TSPODS / TSSEEK 24x24: the Drop Pod Node and Seeker Control plug ghosts (never on map).
ts_stub TSPODS "$TMPDIR/tspods_stub.shp" 24 24 2
PACK_ARGS+=("$TMPDIR/tspods_stub.shp:TSPODS.SHP")
ts_stub TSSEEK "$TMPDIR/tsseek_stub.shp" 24 24 2
PACK_ARGS+=("$TMPDIR/tsseek_stub.shp:TSSEEK.SHP")
# TSHUNT 24x24 x 8: the hunter seeker droid (aircraft; 192 canvas / 8, one facing x 8 spin frames).
ts_stub TSHUNT "$TMPDIR/tshunt_stub.shp" 48 48 8
PACK_ARGS+=("$TMPDIR/tshunt_stub.shp:TSHUNT.SHP")
PACK_ARGS+=("$TMPDIR/tsradrmk_stub.shp:TSRADRMAKE.SHP")
# TSFACT 72x72 = the HD rebuild's 384x384 canvas, whole cells centred on its 3x2 plot: the yard turned 25 degrees
# like EA's yards inside the plot's columns, 2 px east where its old 75-wide stub put it.
ts_stub TSFACT "$TMPDIR/tsfact_stub.shp" 72 72 2
PACK_ARGS+=("$TMPDIR/tsfact_stub.shp:TSFACT.SHP")
ts_stub TSFACT "$TMPDIR/tsfactmk_stub.shp" 72 72 32
PACK_ARGS+=("$TMPDIR/tsfactmk_stub.shp:TSFACTMAKE.SHP")
# TSTECH 72x72 = the HD tech centre's 384x384 canvas, whole cells centred on its 3x2 plot: the wedge on
# the south row, the fins and dome in the north row (walk-behind headroom), the wedge's shadow past it.
ts_stub TSTECH "$TMPDIR/tstech_stub.shp" 72 72 2
PACK_ARGS+=("$TMPDIR/tstech_stub.shp:TSTECH.SHP")
ts_stub TSTECH "$TMPDIR/tstechmk_stub.shp" 72 72 24
PACK_ARGS+=("$TMPDIR/tstechmk_stub.shp:TSTECHMAKE.SHP")
# TS Nod's buildings (ts_pack_hd_buildings.py): each stub its packed canvas / 16 x 3, with its frame counts;
# the TS Nod yard shares the TS yard's art and stub.
ts_stub TSNFACT "$TMPDIR/tsnfact_stub.shp" 72 72 2
PACK_ARGS+=("$TMPDIR/tsnfact_stub.shp:TSNFACT.SHP")
ts_stub TSNFACT "$TMPDIR/tsnfactmk_stub.shp" 72 72 32
PACK_ARGS+=("$TMPDIR/tsnfactmk_stub.shp:TSNFACTMAKE.SHP")
ts_stub TSNPOWR "$TMPDIR/tsnpowr_stub.shp" 72 72 18
PACK_ARGS+=("$TMPDIR/tsnpowr_stub.shp:TSNPOWR.SHP")
ts_stub TSNPOWR "$TMPDIR/tsnpowrmk_stub.shp" 72 72 19
PACK_ARGS+=("$TMPDIR/tsnpowrmk_stub.shp:TSNPOWRMAKE.SHP")
ts_stub TSNAPWR "$TMPDIR/tsnapwr_stub.shp" 96 72 18
PACK_ARGS+=("$TMPDIR/tsnapwr_stub.shp:TSNAPWR.SHP")
ts_stub TSNAPWR "$TMPDIR/tsnapwrmk_stub.shp" 96 72 19
PACK_ARGS+=("$TMPDIR/tsnapwrmk_stub.shp:TSNAPWRMAKE.SHP")
ts_stub TSNHAND "$TMPDIR/tsnhand_stub.shp" 96 72 120
PACK_ARGS+=("$TMPDIR/tsnhand_stub.shp:TSNHAND.SHP")
ts_stub TSNHAND "$TMPDIR/tsnhandmk_stub.shp" 96 72 20
PACK_ARGS+=("$TMPDIR/tsnhandmk_stub.shp:TSNHANDMAKE.SHP")
ts_stub TSNRADR "$TMPDIR/tsnradr_stub.shp" 96 72 48
PACK_ARGS+=("$TMPDIR/tsnradr_stub.shp:TSNRADR.SHP")
ts_stub TSNRADR "$TMPDIR/tsnradrmk_stub.shp" 96 72 20
PACK_ARGS+=("$TMPDIR/tsnradrmk_stub.shp:TSNRADRMAKE.SHP")
ts_stub TSNHPAD "$TMPDIR/tsnhpad_stub.shp" 72 72 92
PACK_ARGS+=("$TMPDIR/tsnhpad_stub.shp:TSNHPAD.SHP")
ts_stub TSNHPAD "$TMPDIR/tsnhpadmk_stub.shp" 72 72 20
PACK_ARGS+=("$TMPDIR/tsnhpadmk_stub.shp:TSNHPADMAKE.SHP")
ts_stub TSNTECH "$TMPDIR/tsntech_stub.shp" 72 72 20
PACK_ARGS+=("$TMPDIR/tsntech_stub.shp:TSNTECH.SHP")
ts_stub TSNTECH "$TMPDIR/tsntechmk_stub.shp" 72 72 18
PACK_ARGS+=("$TMPDIR/tsntechmk_stub.shp:TSNTECHMAKE.SHP")
ts_stub TSNSTLH "$TMPDIR/tsnstlh_stub.shp" 96 72 8
PACK_ARGS+=("$TMPDIR/tsnstlh_stub.shp:TSNSTLH.SHP")
ts_stub TSNSTLH "$TMPDIR/tsnstlhmk_stub.shp" 96 72 20
PACK_ARGS+=("$TMPDIR/tsnstlhmk_stub.shp:TSNSTLHMAKE.SHP")
ts_stub TSNTMPL "$TMPDIR/tsntmpl_stub.shp" 120 168 32
PACK_ARGS+=("$TMPDIR/tsntmpl_stub.shp:TSNTMPL.SHP")
ts_stub TSNTMPL "$TMPDIR/tsntmplmk_stub.shp" 120 168 18
PACK_ARGS+=("$TMPDIR/tsntmplmk_stub.shp:TSNTMPLMAKE.SHP")
ts_stub TSNWAST "$TMPDIR/tsnwast_stub.shp" 72 96 80
PACK_ARGS+=("$TMPDIR/tsnwast_stub.shp:TSNWAST.SHP")
ts_stub TSNWAST "$TMPDIR/tsnwastmk_stub.shp" 72 96 20
PACK_ARGS+=("$TMPDIR/tsnwastmk_stub.shp:TSNWASTMAKE.SHP")
ts_stub TSNMISL "$TMPDIR/tsnmisl_stub.shp" 72 72 42
PACK_ARGS+=("$TMPDIR/tsnmisl_stub.shp:TSNMISL.SHP")
ts_stub TSNMISL "$TMPDIR/tsnmislmk_stub.shp" 72 72 19
PACK_ARGS+=("$TMPDIR/tsnmislmk_stub.shp:TSNMISLMAKE.SHP")
ts_stub TSNOBEL "$TMPDIR/tsnobel_stub.shp" 48 72 24
PACK_ARGS+=("$TMPDIR/tsnobel_stub.shp:TSNOBEL.SHP")
ts_stub TSNOBEL "$TMPDIR/tsnobelmk_stub.shp" 48 72 20
PACK_ARGS+=("$TMPDIR/tsnobelmk_stub.shp:TSNOBELMAKE.SHP")
ts_stub TSNOBELB "$TMPDIR/tsnobelb_stub.shp" 48 72 24
ts_stub TSNFNCE "$TMPDIR/tsnfnce_stub.shp" 48 72 16
PACK_ARGS+=("$TMPDIR/tsnfnce_stub.shp:TSNFNCE.SHP")
PACK_ARGS+=("$TMPDIR/tsnobelb_stub.shp:TSNOBELB.SHP")
ts_stub TSNOBELN "$TMPDIR/tsnobeln_stub.shp" 48 72 24
PACK_ARGS+=("$TMPDIR/tsnobeln_stub.shp:TSNOBELN.SHP")
ts_stub TSNOBELN "$TMPDIR/tsnobelnmk_stub.shp" 48 72 20
PACK_ARGS+=("$TMPDIR/tsnobelnmk_stub.shp:TSNOBELNMAKE.SHP")
ts_stub TSNOBELNB "$TMPDIR/tsnobelnb_stub.shp" 48 72 24
PACK_ARGS+=("$TMPDIR/tsnobelnb_stub.shp:TSNOBELNB.SHP")
ts_stub TSNOBELE "$TMPDIR/tsnobele_stub.shp" 72 72 24
PACK_ARGS+=("$TMPDIR/tsnobele_stub.shp:TSNOBELE.SHP")
ts_stub TSNOBELE "$TMPDIR/tsnobelemk_stub.shp" 72 72 20
PACK_ARGS+=("$TMPDIR/tsnobelemk_stub.shp:TSNOBELEMAKE.SHP")
ts_stub TSNOBELEB "$TMPDIR/tsnobeleb_stub.shp" 72 72 24
PACK_ARGS+=("$TMPDIR/tsnobeleb_stub.shp:TSNOBELEB.SHP")
ts_stub TSNOBELW "$TMPDIR/tsnobelw_stub.shp" 72 72 24
PACK_ARGS+=("$TMPDIR/tsnobelw_stub.shp:TSNOBELW.SHP")
ts_stub TSNOBELW "$TMPDIR/tsnobelwmk_stub.shp" 72 72 20
PACK_ARGS+=("$TMPDIR/tsnobelwmk_stub.shp:TSNOBELWMAKE.SHP")
ts_stub TSNOBELWB "$TMPDIR/tsnobelwb_stub.shp" 72 72 24
PACK_ARGS+=("$TMPDIR/tsnobelwb_stub.shp:TSNOBELWB.SHP")
ts_stub TSNPOST "$TMPDIR/tsnpost_stub.shp" 48 72 168
PACK_ARGS+=("$TMPDIR/tsnpost_stub.shp:TSNPOST.SHP")
ts_stub TSNPOST "$TMPDIR/tsnpostmk_stub.shp" 48 72 13
PACK_ARGS+=("$TMPDIR/tsnpostmk_stub.shp:TSNPOSTMAKE.SHP")
# The laser turret and SAM site: 128 shapes in the turret layout, the gun or launcher its own layer.
ts_stub TSNLASR "$TMPDIR/tsnlasr_stub.shp" 48 72 128
PACK_ARGS+=("$TMPDIR/tsnlasr_stub.shp:TSNLASR.SHP")
ts_stub TSNLASRT "$TMPDIR/tsnlasrt_stub.shp" 48 72 128
PACK_ARGS+=("$TMPDIR/tsnlasrt_stub.shp:TSNLASRT.SHP")
ts_stub TSNLASR "$TMPDIR/tsnlasrmk_stub.shp" 48 72 21
PACK_ARGS+=("$TMPDIR/tsnlasrmk_stub.shp:TSNLASRMAKE.SHP")
ts_stub TSNSAM "$TMPDIR/tsnsam_stub.shp" 48 72 128
PACK_ARGS+=("$TMPDIR/tsnsam_stub.shp:TSNSAM.SHP")
ts_stub TSNSAMT "$TMPDIR/tsnsamt_stub.shp" 48 72 128
PACK_ARGS+=("$TMPDIR/tsnsamt_stub.shp:TSNSAMT.SHP")
ts_stub TSNSAM "$TMPDIR/tsnsammk_stub.shp" 48 72 16
PACK_ARGS+=("$TMPDIR/tsnsammk_stub.shp:TSNSAMMAKE.SHP")
ts_stub TSNWEAP "$TMPDIR/tsnweap_stub.shp" 96 144 64
PACK_ARGS+=("$TMPDIR/tsnweap_stub.shp:TSNWEAP.SHP")
ts_stub TSNWEAP "$TMPDIR/tsnweapmk_stub.shp" 96 144 22
PACK_ARGS+=("$TMPDIR/tsnweapmk_stub.shp:TSNWEAPMAKE.SHP")
ts_stub TSNWEAPNF "$TMPDIR/tsnweapnf_stub.shp" 96 144 64
PACK_ARGS+=("$TMPDIR/tsnweapnf_stub.shp:TSNWEAPNF.SHP")
ts_stub TSNWEAPNU "$TMPDIR/tsnweapnu_stub.shp" 96 144 64
PACK_ARGS+=("$TMPDIR/tsnweapnu_stub.shp:TSNWEAPNU.SHP")
ts_stub TSNWEAPNP "$TMPDIR/tsnweapnp_stub.shp" 96 144 64
PACK_ARGS+=("$TMPDIR/tsnweapnp_stub.shp:TSNWEAPNP.SHP")
ts_stub TSNWEAPDR "$TMPDIR/tsnweapdr_stub.shp" 96 144 20
PACK_ARGS+=("$TMPDIR/tsnweapdr_stub.shp:TSNWEAPDR.SHP")
ts_stub TSNWEAPUD "$TMPDIR/tsnweapud_stub.shp" 96 144 4
PACK_ARGS+=("$TMPDIR/tsnweapud_stub.shp:TSNWEAPUD.SHP")
# TSFGEN 72x72: the Firestorm Generator on the Tech Center's 3x2 plot and square canvas.
ts_stub TSFGEN "$TMPDIR/tsfgen_stub.shp" 72 72 2
PACK_ARGS+=("$TMPDIR/tsfgen_stub.shp:TSFGEN.SHP")
ts_stub TSFGEN "$TMPDIR/tsfgenmk_stub.shp" 72 72 19
PACK_ARGS+=("$TMPDIR/tsfgenmk_stub.shp:TSFGENMAKE.SHP")
# TSFSDF 48x48, 64 frames: the Firestorm Wall Section's 256x256 canvas centred on its cell.
ts_stub TSFSDF "$TMPDIR/tsfsdf_stub.shp" 48 48 64
PACK_ARGS+=("$TMPDIR/tsfsdf_stub.shp:TSFSDF.SHP")
# TSSILO 48x72 = the HD silo's 256x384 canvas centred on its 2x1 plot: the silo on the plot row, empty
# canvas over the bib row in front.
ts_stub TSSILO "$TMPDIR/tssilo_stub.shp" 48 72 2
PACK_ARGS+=("$TMPDIR/tssilo_stub.shp:TSSILO.SHP")
ts_stub TSSILO "$TMPDIR/tssilomk_stub.shp" 48 72 24
PACK_ARGS+=("$TMPDIR/tssilomk_stub.shp:TSSILOMAKE.SHP")
# TS Jumpjet Infantry: its own stub at E1's 50x39 carrying all 451 poses, since classic drawing
# drops any frame past the shape's count and E1 has 438. TSBANG34 is its shot-down burst.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsjumpjet_stub.shp" 50 39 451
PACK_ARGS+=("$TMPDIR/tsjumpjet_stub.shp:TSJUMPJET.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsbang34_stub.shp" 17 17 13
PACK_ARGS+=("$TMPDIR/tsbang34_stub.shp:TSBANG34.SHP")
# TS GUNFIRE muzzle flash (ANIM_TS_GUNFIRE) -- 3 frames, HD-only stub.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsgunfire_stub.shp" 24 24 3
PACK_ARGS+=("$TMPDIR/tsgunfire_stub.shp:TSGUNFIRE.SHP")
# TS Disruptor sonic wave (ANIM_TS_SONICWAVE) -- HD-only like the other TS art;
# frame count matches TSSONICW.ZIP, dims match the anim type's max dimension.
python3 scripts/gen_stub_shp.py "$TMPDIR/tssonicw_stub.shp" 24 24 25
PACK_ARGS+=("$TMPDIR/tssonicw_stub.shp:TSSONICW.SHP")
# TS subterranean DIG mound (ANIM_TS_DIG) -- 37 frames on a 64x64 classic box
# (TSDIG.ZIP is a 512 canvas, scripts/ts_pack_dig.py).
python3 scripts/gen_stub_shp.py "$TMPDIR/tsdig_stub.shp" 64 64 37
PACK_ARGS+=("$TMPDIR/tsdig_stub.shp:TSDIG.SHP")
# TS ion strike pair (scripts/ts_pack_ion.py): beam canvas 60x7200 on a 2x240 stub drawn at VirtualScale 0x700,
# as the launcher caps a frame near 10 cells (240 px); ring 832x408 on a stub of its canvas / 8.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsionbm_stub.shp" 2 240 15
PACK_ARGS+=("$TMPDIR/tsionbm_stub.shp:TSIONBM.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsionrng_stub.shp" 104 51 15
PACK_ARGS+=("$TMPDIR/tsionrng_stub.shp:TSIONRNG.SHP")
# TD Ion Cannon beam (scripts/td_ion_tall.py): canvas 588x6720 on a 21x240 stub at VirtualScale 0x700, 70 cells.
python3 scripts/gen_stub_shp.py "$TMPDIR/tfionsfx_stub.shp" 21 240 15
PACK_ARGS+=("$TMPDIR/tfionsfx_stub.shp:TFIONSFX.SHP")
# C&C3 railgun shot, blue and orange (scripts/c3_rail_beam.py): glow dot 64 px and impact 256 px, 12 frames each,
# muzzle 192 px 5 frames, each / 16 * 3 for the classic dims.
python3 scripts/gen_stub_shp.py "$TMPDIR/c3railglow_stub.shp" 12 12 12
PACK_ARGS+=("$TMPDIR/c3railglow_stub.shp:C3RAILGLOW.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/c3railmz_stub.shp" 36 36 5
PACK_ARGS+=("$TMPDIR/c3railmz_stub.shp:C3RAILMZ.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/c3railhit_stub.shp" 48 48 12
PACK_ARGS+=("$TMPDIR/c3railhit_stub.shp:C3RAILHIT.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/c3railglowo_stub.shp" 12 12 12
PACK_ARGS+=("$TMPDIR/c3railglowo_stub.shp:C3RAILGLOWO.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/c3railmzo_stub.shp" 36 36 5
PACK_ARGS+=("$TMPDIR/c3railmzo_stub.shp:C3RAILMZO.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/c3railhito_stub.shp" 48 48 12
PACK_ARGS+=("$TMPDIR/c3railhito_stub.shp:C3RAILHITO.SHP")
# RA2 garrison window flashes (scripts/r2_pack_garrison_fx.py, art in RA2 Theatres): canvases 128x120 and 136x112, / 8.
python3 scripts/gen_stub_shp.py "$TMPDIR/tfucflash_stub.shp" 16 15 7
PACK_ARGS+=("$TMPDIR/tfucflash_stub.shp:TFUCFLASH.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tfuccons_stub.shp" 17 14 4
PACK_ARGS+=("$TMPDIR/tfuccons_stub.shp:TFUCCONS.SHP")
# E.M. Pulse set (scripts/ts_pack_emp.py): pulse ball 64x64, the two impacts 1216x704, the stun
# sparks 160x144, / 8.
python3 scripts/gen_stub_shp.py "$TMPDIR/tspulsbl_stub.shp" 8 8 23
PACK_ARGS+=("$TMPDIR/tspulsbl_stub.shp:TSPULSBL.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tspulsf1_stub.shp" 152 88 21
PACK_ARGS+=("$TMPDIR/tspulsf1_stub.shp:TSPULSF1.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tspulsf2_stub.shp" 152 88 15
PACK_ARGS+=("$TMPDIR/tspulsf2_stub.shp:TSPULSF2.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsempfx_stub.shp" 20 18 27
PACK_ARGS+=("$TMPDIR/tsempfx_stub.shp:TSEMPFX.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmempfx_stub.shp" 144 72 12
PACK_ARGS+=("$TMPDIR/tsmempfx_stub.shp:TSMEMPFX.SHP")
# Firestorm field effects (scripts/ts_pack_firestorm_fx.py), canvas / 8.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsfsidle_stub.shp" 12 136 19
PACK_ARGS+=("$TMPDIR/tsfsidle_stub.shp:TSFSIDLE.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsfsgrnd_stub.shp" 12 66 19
PACK_ARGS+=("$TMPDIR/tsfsgrnd_stub.shp:TSFSGRND.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsfsair_stub.shp" 12 28 19
PACK_ARGS+=("$TMPDIR/tsfsair_stub.shp:TSFSAIR.SHP")
# TS drop-pod strike set (scripts/ts_pack_pods.py): husks 192x192, DROPEXP puff
# 400x272, PODRING entry flash 400x208, SMOKEY trail 128x120, pod bullet body
# 192x192 — all / 8 for the classic dims the launcher sizes the HD art off.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsdpod1_stub.shp" 24 24 8
PACK_ARGS+=("$TMPDIR/tsdpod1_stub.shp:TSDPOD1.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsdpod2_stub.shp" 24 24 8
PACK_ARGS+=("$TMPDIR/tsdpod2_stub.shp:TSDPOD2.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsdrpexp_stub.shp" 50 34 12
PACK_ARGS+=("$TMPDIR/tsdrpexp_stub.shp:TSDRPEXP.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tspodrng_stub.shp" 50 26 20
PACK_ARGS+=("$TMPDIR/tspodrng_stub.shp:TSPODRNG.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tssmokey_stub.shp" 16 15 11
PACK_ARGS+=("$TMPDIR/tssmokey_stub.shp:TSSMOKEY.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tspodblt_stub.shp" 24 24 1
PACK_ARGS+=("$TMPDIR/tspodblt_stub.shp:TSPODBLT.SHP")
# TS fire-stream particle (BULLET_TSFIRE) -- 76 shapes (4 axes x 19 states), 20x20 box
# (TSFIRE.ZIP is a 160 canvas, scripts/ts_pack_flame.py).
python3 scripts/gen_stub_shp.py "$TMPDIR/tsfire_stub.shp" 20 20 76
PACK_ARGS+=("$TMPDIR/tsfire_stub.shp:TSFIRE.SHP")

# TS component tower weapon art (scripts/ts_pack_towerfx.py): the Vulcan's muzzle flashes, the
# warheads' impacts, the SAM trail, the RPG canister and the SAM missile. Canvas = TS canvas x 4
# rounded up to whole 8 px cells; stub = canvas / 8; frame counts match the zips.
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmgunn_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tsmgunn_stub.shp:TSMGUNN.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmgunne_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tsmgunne_stub.shp:TSMGUNNE.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmgune_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tsmgune_stub.shp:TSMGUNE.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmgunse_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tsmgunse_stub.shp:TSMGUNSE.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmguns_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tsmguns_stub.shp:TSMGUNS.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmgunsw_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tsmgunsw_stub.shp:TSMGUNSW.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmgunw_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tsmgunw_stub.shp:TSMGUNW.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsmgunnw_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tsmgunnw_stub.shp:TSMGUNNW.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tspiff_stub.shp" 30 18 12
PACK_ARGS+=("$TMPDIR/tspiff_stub.shp:TSPIFF.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsclsn16_stub.shp" 16 8 13
PACK_ARGS+=("$TMPDIR/tsclsn16_stub.shp:TSCLSN16.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsclsn22_stub.shp" 22 11 13
PACK_ARGS+=("$TMPDIR/tsclsn22_stub.shp:TSCLSN22.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsclsn30_stub.shp" 31 15 18
PACK_ARGS+=("$TMPDIR/tsclsn30_stub.shp:TSCLSN30.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsclsn42_stub.shp" 44 21 18
PACK_ARGS+=("$TMPDIR/tsclsn42_stub.shp:TSCLSN42.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsclsn58_stub.shp" 62 29 18
PACK_ARGS+=("$TMPDIR/tsclsn58_stub.shp:TSCLSN58.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsxgry1_stub.shp" 10 10 15
PACK_ARGS+=("$TMPDIR/tsxgry1_stub.shp:TSXGRY1.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsxgry2_stub.shp" 18 14 13
PACK_ARGS+=("$TMPDIR/tsxgry2_stub.shp:TSXGRY2.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsexpsml_stub.shp" 14 12 14
PACK_ARGS+=("$TMPDIR/tsexpsml_stub.shp:TSEXPSML.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tssmoky2_stub.shp" 8 7 11
PACK_ARGS+=("$TMPDIR/tssmoky2_stub.shp:TSSMOKY2.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tscanist_stub.shp" 4 3 32
PACK_ARGS+=("$TMPDIR/tscanist_stub.shp:TSCANIST.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsdiscus_stub.shp" 4 2 32
PACK_ARGS+=("$TMPDIR/tsdiscus_stub.shp:TSDISCUS.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tstorped_stub.shp" 9 9 3
PACK_ARGS+=("$TMPDIR/tstorped_stub.shp:TSTORPED.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tsweb_stub.shp" 4 4 10
PACK_ARGS+=("$TMPDIR/tsweb_stub.shp:TSWEB.SHP")

# The chunks a destroyed store throws, and Tiberium's crystals coming up under what it eats. Their HD art, and the
# silos' second fill colour, come from scripts/resource_art.py.
python3 scripts/gen_stub_shp.py "$TMPDIR/tfchunk_stub.shp" 9 9 192
PACK_ARGS+=("$TMPDIR/tfchunk_stub.shp:TFCHUNK.SHP")
python3 scripts/gen_stub_shp.py "$TMPDIR/tibrise_stub.shp" 24 24 240
PACK_ARGS+=("$TMPDIR/tibrise_stub.shp:TIBRISE.SHP")

# Chimney smoke: the green plumes borrow the white ones' stubs. HD art from scripts/smoke_art.py.
for plume in "tfsmokes 30 36" "tfsmokeb 42 48" "tfsteam 48 42"; do
    read -r name width height <<< "$plume"
    python3 scripts/gen_stub_shp.py "$TMPDIR/${name}_stub.shp" "$width" "$height" 48
    PACK_ARGS+=("$TMPDIR/${name}_stub.shp:${name^^}.SHP")
done

# Repack into TFASSETS.MIX with TD-prefix renames.
python3 scripts/mix_tools.py pack "$OUTMIX" "${PACK_ARGS[@]}"
echo "TFASSETS.MIX rebuilt with ${#PACK_ARGS[@]} entries -> $OUTMIX"
