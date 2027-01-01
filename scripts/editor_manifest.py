#!/usr/bin/env python3
"""Machine source of truth for the mod's editor type manifest.

Emits resources/remaster_mods/Vanilla_RA/mapeditor.json -- the data file the native map
editor (cnc-map-editor) reads to learn this mod's entity types, per active mod, instead
of compiling them in. Schema: cnc-map-editor/docs/mapeditor-json.md (format 1). The file
ships with the mod via the normal resources -> build copy; regenerate and commit it
whenever an entity type is added or its editor-relevant stats change.

BUILDINGS / UNITS / INFANTRY are embedded tables in mapeditor.json entry form (seeded
from the editor's previously compiled-in tables, which were verified in-game).
Review against redalert/defines.h ids and CCDATA/rules.ini
when editing. TEMPLATES are derived, not embedded: ids/names/sizes come from
scripts/td_ra_tile_map.json (written by td_templates.py with the DLL enum), and per-icon land
strings + usage masks from the Mobius editor fork's TD template table -- the native editor is a port
of that fork, so the fork's strings are the editor-semantics ground truth ('X' = filler icon, parsed
as Clear).

Usage: editor_manifest.py [--verify <dump.json>]
  --verify diffs the generated manifest against a reference JSON and exits non-zero on
  any difference, without writing anything. Land strings compare with 'X' and 'C'
  equivalent, matching the editor's parse.
"""
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from coop_faction_types import enum
from td_templates import MAPPER_JSON, REPO

OUT = REPO / "resources/remaster_mods/Vanilla_RA/mapeditor.json"
FORK_TD_TEMPLATES = REPO.parent / "mobius-editor/CnCTDRAMapEditor/TiberianDawn/TemplateTypes.cs"

BUILDINGS = [
    {'id': 87, 'name': 'tdobli', 'text_id': 'TEXT_STRUCTURE_TITLE_NOD_OBELISK', 'power_production': 0, 'power_usage': 150, 'storage': 0, 'capturable': False, 'width': 1, 'height': 2, 'occupy_mask': '0 1', 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 88, 'name': 'tdnuke', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_POWER_PLANT', 'power_production': 100, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 89, 'name': 'tdnuk2', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_ADV_POWER_PLANT', 'power_production': 200, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 90, 'name': 'tdpyle', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_BARRACKS', 'power_production': 0, 'power_usage': 20, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 91, 'name': 'tdsilo', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_SILO', 'power_production': 0, 'power_usage': 10, 'storage': 1500, 'capturable': True, 'width': 2, 'height': 1, 'occupy_mask': '10', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 92, 'name': 'tdgtwr', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_GUARD_TOWER', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 93, 'name': 'tdatwr', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_ADV_GUARD_TOWER', 'power_production': 0, 'power_usage': 20, 'storage': 0, 'capturable': False, 'width': 1, 'height': 2, 'occupy_mask': '0 1', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 94, 'name': 'tdgun', 'text_id': 'TEXT_STRUCTURE_TITLE_NOD_TURRET', 'power_production': 0, 'power_usage': 20, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Turret']},
    {'id': 95, 'name': 'tdsam', 'text_id': 'TEXT_STRUCTURE_TITLE_NOD_SAM_SITE', 'power_production': 0, 'power_usage': 20, 'storage': 0, 'capturable': False, 'width': 2, 'height': 1, 'occupy_mask': None, 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Turret']},
    {'id': 96, 'name': 'tdhand', 'text_id': 'TEXT_STRUCTURE_TITLE_NOD_HAND_OF_NOD', 'power_production': 0, 'power_usage': 20, 'storage': 0, 'capturable': True, 'width': 2, 'height': 3, 'occupy_mask': '00 11 01', 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 97, 'name': 'tdhpad', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_HELIPAD', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 98, 'name': 'tdfix', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_REPAIR_FACILITY', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': '010 111 010', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'paved', 'flags': ['Bib']},
    {'id': 99, 'name': 'tdhq', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_COMM_CENTER', 'power_production': 0, 'power_usage': 40, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 100, 'name': 'tdweap', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_WEAPONS_FACTORY', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': '000 111 111', 'owner': 'GoodGuy', 'factory_overlay': 'tdweap2', 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 101, 'name': 'tdafld', 'text_id': 'TEXT_STRUCTURE_TITLE_NOD_AIRFIELD', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 4, 'height': 2, 'occupy_mask': None, 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 102, 'name': 'tdfact', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_CONSTRUCTION_YARD', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Factory', 'Bib']},
    {'id': 103, 'name': 'tdproc', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_REFINERY', 'power_production': 0, 'power_usage': 40, 'storage': 2000, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': '010 111 000', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 104, 'name': 'tdeye', 'text_id': 'TEXT_STRUCTURE_TITLE_GDI_ADV_COMM_CENTER', 'power_production': 0, 'power_usage': 200, 'storage': 0, 'capturable': False, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 105, 'name': 'tdtmpl', 'text_id': 'TEXT_STRUCTURE_TITLE_NOD_TEMPLE_OF_NOD', 'power_production': 0, 'power_usage': 150, 'storage': 0, 'capturable': False, 'width': 3, 'height': 3, 'occupy_mask': '000 111 111', 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 106, 'name': 'tdblossom', 'text_id': 'TEXT_PROP_TITLE_BLOSSOM_TREE', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': False, 'width': 2, 'height': 2, 'occupy_mask': '00 10', 'owner': 'Neutral', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['NoRemap']},
    {'id': 107, 'name': 'tdgyard', 'text_id': 'TEXT_STRUCTURE_RA_SYRD', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 108, 'name': 'tdnpen', 'text_id': 'TEXT_STRUCTURE_RA_SPEN', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': None, 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 109, 'name': 'tdgafld', 'text_id': 'TEXT_STRUCTURE_TITLE_NOD_AIRFIELD', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 110, 'name': 'tdsteal', 'text_id': 'TEXT_STRUCTURE_TF_TDSTEAL', 'power_production': 0, 'power_usage': 100, 'storage': 0, 'capturable': True, 'width': 1, 'height': 2, 'occupy_mask': '0 1', 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 13, 'graphics_source': 'gap', 'z_order': 'default', 'flags': []},
    {'id': 111, 'name': 'tdfbnk', 'text_id': 'TEXT_STRUCTURE_TF_TDFBNK', 'power_production': 0, 'power_usage': 15, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': 'pbox', 'z_order': 'default', 'flags': []},
    # Faction-split yards / factories / helipads and the TS tree (ids follow defines.h;
    # sizes and occupancy from the bdata.cpp ctors; names and stats from CCDATA/rules.ini).
    # Multi-owner TS buildings carry GoodGuy so the editor groups them with TS GDI.
    {'id': 112, 'name': 'tspowr', 'display_name': 'GDI Power Plant', 'power_production': 100, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': '00 11', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 113, 'name': 'tdnfact', 'display_name': 'Nod Construction Yard', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Factory', 'Bib']},
    {'id': 114, 'name': 'tdgfact', 'display_name': 'GDI Construction Yard', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Factory', 'Bib']},
    {'id': 115, 'name': 'tdghpad', 'display_name': 'GDI Helipad', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 116, 'name': 'tdnhpad', 'display_name': 'Nod Helipad', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 117, 'name': 'sfact', 'display_name': 'Soviet Construction Yard', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': None, 'owner': 'USSR', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Factory', 'Bib']},
    {'id': 118, 'name': 'afact', 'display_name': 'Allied Construction Yard', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': None, 'owner': 'Greece', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Factory', 'Bib']},
    {'id': 119, 'name': 'aweap', 'display_name': 'Allied War Factory', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'Greece', 'factory_overlay': 'aweap2', 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 120, 'name': 'sweap', 'display_name': 'Soviet War Factory', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'USSR', 'factory_overlay': 'sweap2', 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 121, 'name': 'ahpad', 'display_name': 'Allied Helipad', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'Greece', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 122, 'name': 'shpad', 'display_name': 'Soviet Helipad', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'USSR', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 123, 'name': 'tsfact', 'display_name': 'Construction Yard', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Factory', 'Bib']},
    {'id': 124, 'name': 'tspile', 'display_name': 'Barracks', 'power_production': 0, 'power_usage': 20, 'storage': 0, 'capturable': True, 'width': 2, 'height': 1, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 125, 'name': 'tsproc', 'display_name': 'Tiberium Refinery', 'power_production': 0, 'power_usage': 30, 'storage': 2000, 'capturable': True, 'width': 4, 'height': 3, 'occupy_mask': '1110 1100 0000', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 126, 'name': 'tssilo', 'display_name': 'Tiberium Silo', 'power_production': 0, 'power_usage': 10, 'storage': 60, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 127, 'name': 'tsweap', 'display_name': 'GDI War Factory', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 5, 'height': 3, 'occupy_mask': '11110 11110 00000', 'owner': 'GoodGuy', 'factory_overlay': 'tsweap2', 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 128, 'name': 'tsradr', 'display_name': 'Radar', 'power_production': 0, 'power_usage': 40, 'storage': 0, 'capturable': True, 'width': 2, 'height': 4, 'occupy_mask': '00 00 00 11', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 129, 'name': 'tshpad', 'display_name': 'Helipad', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 130, 'name': 'tstech', 'display_name': 'GDI Tech Center', 'power_production': 0, 'power_usage': 200, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 131, 'name': 'tsdept', 'display_name': 'Service Depot', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': '010 111 010', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'paved', 'flags': []},
    {'id': 132, 'name': 'tsdrop', 'display_name': 'Dropship Bay', 'power_production': 0, 'power_usage': 100, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 133, 'name': 'tsturb', 'display_name': 'Power Turbine', 'power_production': 50, 'power_usage': 0, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 134, 'name': 'tsplug', 'display_name': 'Upgrade Center', 'power_production': 0, 'power_usage': 150, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 135, 'name': 'tspion', 'display_name': 'Ion Cannon Uplink', 'power_production': 0, 'power_usage': 100, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 136, 'name': 'tspods', 'display_name': 'Drop Pod Node', 'power_production': 0, 'power_usage': 75, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 137, 'name': 'tsseek', 'display_name': 'Seeker Control', 'power_production': 0, 'power_usage': 50, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    # The component tower and its armed forms: the plug replaces the bare tower, so each
    # armed tower stands on the map as its own 1x1 turret building (TDGUN frame layout).
    # TSWALL (138) is dormant and places as an overlay, so it has no entry.
    {'id': 139, 'name': 'tsctwr', 'display_name': 'Component Tower', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': False, 'width': 1, 'height': 2, 'occupy_mask': '0 1', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 140, 'name': 'tsvulc', 'display_name': 'Vulcan Cannon', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': False, 'width': 1, 'height': 2, 'occupy_mask': '0 1', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': 'tsctwr', 'z_order': 'default', 'flags': []},
    {'id': 141, 'name': 'tsrock', 'display_name': 'RPG Upgrade', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': False, 'width': 1, 'height': 2, 'occupy_mask': '0 1', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': 'tsctwr', 'z_order': 'default', 'flags': []},
    {'id': 142, 'name': 'tscsam', 'display_name': 'SAM Upgrade', 'power_production': 0, 'power_usage': 40, 'storage': 0, 'capturable': False, 'width': 1, 'height': 2, 'occupy_mask': '0 1', 'owner': 'GoodGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': 'tsctwr', 'z_order': 'default', 'flags': []},
    {'id': 143, 'name': 'tsdlimp', 'display_name': 'Limpet Mine', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'Germany', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 144, 'name': 'tspuls', 'display_name': 'EMP Cannon', 'power_production': 0, 'power_usage': 150, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'Germany', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 145, 'name': 'tsdpsa', 'display_name': 'Sensor Array', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'Germany', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 182, 'name': 'tstick', 'display_name': 'Deployed Tick Tank', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'BadGuy', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Turret']},
    {'id': 146, 'name': 'tsdweap', 'display_name': 'Mobile War Factory', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 5, 'height': 3, 'occupy_mask': None, 'owner': 'Germany', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 147, 'name': 'tsfgen', 'display_name': 'Firestorm Generator', 'power_production': 0, 'power_usage': 200, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'Germany', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 148, 'name': 'tsfsdf', 'display_name': 'Firestorm Wall Section', 'power_production': 0, 'power_usage': 2, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'Germany', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'paved', 'flags': []},
    {'id': 154, 'name': 'tsnfact', 'display_name': 'Construction Yard', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Factory', 'Bib']},
    {'id': 155, 'name': 'tsnpowr', 'display_name': 'Nod Power Plant', 'power_production': 100, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': '00 11', 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 156, 'name': 'tsnapwr', 'display_name': 'Advanced Power Plant', 'power_production': 200, 'power_usage': 0, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 157, 'name': 'tsnhand', 'display_name': 'Hand of Nod', 'power_production': 0, 'power_usage': 20, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 158, 'name': 'tsnweap', 'display_name': 'Nod War Factory', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 159, 'name': 'tsnradr', 'display_name': 'Nod Radar', 'power_production': 0, 'power_usage': 40, 'storage': 0, 'capturable': True, 'width': 2, 'height': 4, 'occupy_mask': '00 00 00 11', 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 160, 'name': 'tsnhpad', 'display_name': 'Nod Helipad', 'power_production': 0, 'power_usage': 10, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 161, 'name': 'tsntech', 'display_name': 'Nod Tech Center', 'power_production': 0, 'power_usage': 100, 'storage': 0, 'capturable': True, 'width': 2, 'height': 1, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 162, 'name': 'tsnstlh', 'display_name': 'Stealth Generator', 'power_production': 0, 'power_usage': 350, 'storage': 0, 'capturable': True, 'width': 3, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 163, 'name': 'tsntmpl', 'display_name': 'Temple of Nod', 'power_production': 0, 'power_usage': 200, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 164, 'name': 'tsnwast', 'display_name': 'Tiberium Waste Facility', 'power_production': 0, 'power_usage': 40, 'storage': 0, 'capturable': True, 'width': 3, 'height': 3, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 165, 'name': 'tsnmisl', 'display_name': 'Missile Silo', 'power_production': 0, 'power_usage': 50, 'storage': 0, 'capturable': True, 'width': 2, 'height': 1, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Bib']},
    {'id': 166, 'name': 'tsnobel', 'display_name': 'Obelisk of Light (South)', 'power_production': 0, 'power_usage': 150, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 170, 'name': 'tsnobeln', 'display_name': 'Obelisk of Light (North)', 'power_production': 0, 'power_usage': 150, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 171, 'name': 'tsnobele', 'display_name': 'Obelisk of Light (East)', 'power_production': 0, 'power_usage': 150, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 172, 'name': 'tsnobelw', 'display_name': 'Obelisk of Light (West)', 'power_production': 0, 'power_usage': 150, 'storage': 0, 'capturable': True, 'width': 2, 'height': 2, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 167, 'name': 'tsnlasr', 'display_name': 'Laser Turret', 'power_production': 0, 'power_usage': 40, 'storage': 0, 'capturable': True, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Turret']},
    {'id': 168, 'name': 'tsnsam', 'display_name': 'SAM Site', 'power_production': 0, 'power_usage': 30, 'storage': 0, 'capturable': True, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Turret']},
    {'id': 169, 'name': 'tsnpost', 'display_name': 'Laser Fence Post', 'power_production': 0, 'power_usage': 25, 'storage': 0, 'capturable': True, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 185, 'name': 'tsart2d', 'display_name': 'Deployed Artillery', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': ['Turret']},
    {'id': 186, 'name': 'tssgend', 'display_name': 'Deployed Stealth Generator', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': False, 'width': 1, 'height': 1, 'occupy_mask': None, 'owner': 'France', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
    {'id': 187, 'name': 'tdarco', 'text_id': 'TEXT_UNIT_TITLE_ARCO', 'power_production': 0, 'power_usage': 0, 'storage': 0, 'capturable': False, 'width': 2, 'height': 1, 'occupy_mask': None, 'owner': 'Neutral', 'factory_overlay': None, 'frame_offset': 0, 'graphics_source': None, 'z_order': 'default', 'flags': []},
]

UNITS = [
    {'id': 22, 'kind': 'vehicle', 'name': 'tdmcv', 'text_id': 'TEXT_UNIT_TITLE_GDI_MCV', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['BuildingRemap']},
    {'id': 23, 'kind': 'vehicle', 'name': 'tdharv', 'text_id': 'TEXT_UNIT_TITLE_GDI_HARVESTER', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Harvester', 'BuildingRemap']},
    {'id': 24, 'kind': 'vehicle', 'name': 'tdmtnk', 'text_id': 'TEXT_UNIT_TITLE_GDI_MED_TANK', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 25, 'kind': 'vehicle', 'name': 'tdltnk', 'text_id': 'TEXT_UNIT_TITLE_NOD_LIGHT_TANK', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 26, 'kind': 'vehicle', 'name': 'tdhtnk', 'text_id': 'TEXT_UNIT_TITLE_GDI_MAMMOTH_TANK', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 27, 'kind': 'vehicle', 'name': 'tdftnk', 'text_id': 'TEXT_UNIT_TITLE_NOD_FLAME_TANK', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 28, 'kind': 'vehicle', 'name': 'tdbike', 'text_id': 'TEXT_UNIT_TITLE_NOD_RECON_BIKE', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 29, 'kind': 'vehicle', 'name': 'tdjeep', 'text_id': 'TEXT_UNIT_TITLE_GDI_HUMVEE', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': -4, 'flags': ['Turret', 'Armed']},
    {'id': 30, 'kind': 'vehicle', 'name': 'tdbggy', 'text_id': 'TEXT_UNIT_TITLE_NOD_NOD_BUGGY', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': -4, 'flags': ['Turret', 'Armed']},
    {'id': 31, 'kind': 'vehicle', 'name': 'tdapc', 'text_id': 'TEXT_UNIT_TITLE_GDI_APC', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full', 'HasUnloadFrames'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 32, 'kind': 'vehicle', 'name': 'tdstnk', 'text_id': 'TEXT_UNIT_TITLE_NOD_STEALTH_TANK', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 33, 'kind': 'vehicle', 'name': 'tdmlrs', 'text_id': 'TEXT_UNIT_TITLE_GDI_MRLS', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full', 'OnFlatBed'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 34, 'kind': 'vehicle', 'name': 'tdmsam', 'text_id': 'TEXT_UNIT_TITLE_NOD_SSM_LAUNCHER', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full', 'OnFlatBed'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 35, 'kind': 'vehicle', 'name': 'tdarty', 'text_id': 'TEXT_UNIT_TITLE_NOD_ARTILLERY', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 36, 'kind': 'vehicle', 'name': 'tdvice', 'text_id': 'TEXT_UNIT_TITLE_VICE', 'owner': 'Neutral', 'body_frames': ['Frames01Single'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    # TS vehicles + faction-split MCVs (ids follow defines.h; turret facts from the
    # udata.cpp ctors, names from CCDATA/rules.ini). Walkers pack the body as facing
    # blocks of walk_frames (standing frame = facing * walk_frames; unit.cpp gait
    # contract) — TSTITN/TSSMEC 8 facings x 12, TSHMEC 32 x 8; TSTITN's 32-facing
    # turret block sits right after the body (96-127). The TSMDIV and TS4PAIR purchase
    # tokens (ids 49, 63) never touch the map and are deliberately absent.
    {'id': 37, 'kind': 'vehicle', 'name': 'tshvr', 'display_name': 'Hover MLRS', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 38, 'kind': 'vehicle', 'name': 'tstitn', 'display_name': 'Titan', 'owner': 'GoodGuy', 'body_frames': ['Frames08Cardinal'], 'walk_frames': 12, 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 53, 'kind': 'vehicle', 'name': 'tsjugg', 'display_name': 'Juggernaut', 'owner': 'Germany', 'body_frames': ['Frames08Cardinal'], 'walk_frames': 15, 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 54, 'kind': 'vehicle', 'name': 'tslimp', 'display_name': 'Limpet Drone', 'owner': 'Germany', 'body_frames': ['Frames01Single'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 39, 'kind': 'vehicle', 'name': 'tshmec', 'display_name': 'Mammoth Mk. II', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'walk_frames': 8, 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 40, 'kind': 'vehicle', 'name': 'smcv', 'display_name': 'Soviet MCV', 'owner': 'USSR', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['BuildingRemap']},
    {'id': 41, 'kind': 'vehicle', 'name': 'tdnmcv', 'display_name': 'Nod MCV', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['BuildingRemap']},
    {'id': 42, 'kind': 'vehicle', 'name': 'tdgmcv', 'display_name': 'GDI MCV', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['BuildingRemap']},
    {'id': 43, 'kind': 'vehicle', 'name': 'amcv', 'display_name': 'Allied MCV', 'owner': 'Greece', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['BuildingRemap']},
    {'id': 44, 'kind': 'vehicle', 'name': 'tsmcv', 'display_name': 'Mobile Construction Vehicle', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['BuildingRemap']},
    {'id': 45, 'kind': 'vehicle', 'name': 'tsharv', 'display_name': 'Harvester', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Harvester', 'BuildingRemap']},
    {'id': 46, 'kind': 'vehicle', 'name': 'tssmec', 'display_name': 'Wolverine', 'owner': 'GoodGuy', 'body_frames': ['Frames08Cardinal'], 'walk_frames': 12, 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 47, 'kind': 'vehicle', 'name': 'tssonic', 'display_name': 'Disruptor', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 48, 'kind': 'vehicle', 'name': 'tsapc', 'display_name': 'Amphibious APC', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 50, 'kind': 'vehicle', 'name': 'tssubtank', 'display_name': "Devil's Tongue", 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 51, 'kind': 'vehicle', 'name': 'tssapc', 'display_name': 'Subterranean APC', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 52, 'kind': 'vehicle', 'name': 'ts4tnk', 'display_name': 'Mammoth Mk. I', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 55, 'kind': 'vehicle', 'name': 'r2apoc', 'display_name': 'Apocalypse', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 56, 'kind': 'vehicle', 'name': 'r2pris', 'display_name': 'Prism Tank', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 57, 'kind': 'vehicle', 'name': 'tsmemp', 'display_name': 'Mobile EMP', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 58, 'kind': 'vehicle', 'name': 'tslpst', 'display_name': 'Mobile Sensor Array', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 59, 'kind': 'vehicle', 'name': 'tsmwar', 'display_name': 'Mobile War Factory', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    # C&C3 tanks: 32 facings x 3 tread steps (standing frame = facing * 3), turret 96-127.
    {'id': 60, 'kind': 'vehicle', 'name': 'c3mk3', 'display_name': 'Mammoth Mk. III', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'walk_frames': 3, 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 61, 'kind': 'vehicle', 'name': 'c3pred', 'display_name': 'Predator', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'walk_frames': 3, 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 62, 'kind': 'vehicle', 'name': 'tsttnk', 'display_name': 'Tick Tank', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Turret', 'Armed']},
    {'id': 7, 'kind': 'aircraft', 'name': 'tdc17', 'text_id': 'TEXT_UNIT_TITLE_C17', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['FixedWing']},
    {'id': 8, 'kind': 'aircraft', 'name': 'tdheli', 'text_id': 'TEXT_UNIT_TITLE_NOD_HELICOPTER', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': ['Rotor'], 'turret': 'LROTOR', 'turret2': None, 'turret_offset': 0, 'turret_y': -2, 'flags': ['Turret', 'Armed']},
    {'id': 9, 'kind': 'aircraft', 'name': 'tdorca', 'text_id': 'TEXT_UNIT_TITLE_GDI_ORCA', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 10, 'kind': 'aircraft', 'name': 'tda10', 'text_id': 'TEXT_UNIT_TITLE_A10', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['FixedWing', 'Armed']},
    {'id': 11, 'kind': 'aircraft', 'name': 'tdc17p', 'text_id': 'TEXT_UNIT_TITLE_C17', 'owner': 'BadGuy', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['FixedWing']},
    {'id': 13, 'kind': 'aircraft', 'name': 'tsorca', 'text_id': 'TEXT_UNIT_TSORCA', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 14, 'kind': 'aircraft', 'name': 'tsorcab', 'text_id': 'TEXT_UNIT_TSORCAB', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 15, 'kind': 'aircraft', 'name': 'tscarry', 'text_id': 'TEXT_UNIT_TSCARRY', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 16, 'kind': 'aircraft', 'name': 'tsorcatran', 'text_id': 'TEXT_UNIT_TSORCATRAN', 'owner': 'Germany', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 7, 'kind': 'vessel', 'name': 'tdboat', 'text_id': 'TEXT_UNIT_TITLE_WAKE', 'owner': 'GoodGuy', 'body_frames': ['Frames32Full', 'DamageStates'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 8, 'kind': 'vessel', 'name': 'tdlst', 'text_id': 'TEXT_UNIT_TITLE_LST', 'owner': 'GoodGuy', 'body_frames': ['Frames01Single', 'HasUnloadFrames'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 9, 'kind': 'vessel', 'name': 'tdoblisub', 'text_id': 'TEXT_UNIT_TF_TDOBLISUB', 'owner': 'BadGuy', 'body_frames': ['Frames16Simple'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 10, 'kind': 'vessel', 'name': 'tdnsub', 'text_id': 'TEXT_UNIT_RA_SS', 'owner': 'BadGuy', 'body_frames': ['Frames16Simple'], 'turret_frames': ['Frames32Full'], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 11, 'kind': 'vessel', 'name': 'tdpt', 'text_id': 'TEXT_UNIT_RA_PT', 'owner': 'GoodGuy', 'body_frames': ['Frames16Simple'], 'turret_frames': ['Frames32Full'], 'turret': 'mgun', 'turret2': None, 'turret_offset': 14, 'turret_y': 1, 'flags': ['Turret', 'Armed']},
    {'id': 12, 'kind': 'vessel', 'name': 'tddd', 'text_id': 'TEXT_UNIT_RA_DD', 'owner': 'GoodGuy', 'body_frames': ['Frames16Simple'], 'turret_frames': ['Frames32Full'], 'turret': 'ssam', 'turret2': None, 'turret_offset': -8, 'turret_y': -4, 'flags': ['Turret', 'Armed']},
    {'id': 13, 'kind': 'vessel', 'name': 'tdca', 'text_id': 'TEXT_UNIT_RA_CA', 'owner': 'GoodGuy', 'body_frames': ['Frames16Simple'], 'turret_frames': ['Frames32Full'], 'turret': 'turr', 'turret2': 'turr', 'turret_offset': 22, 'turret_y': -4, 'flags': ['Turret', 'DoubleTurret', 'Armed']},
    {'id': 14, 'kind': 'vessel', 'name': 'tdmsub', 'text_id': 'TEXT_UNIT_RA_MSUB', 'owner': 'BadGuy', 'body_frames': ['Frames16Simple'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 64, 'kind': 'vehicle', 'name': 'tsnmcv', 'display_name': 'Mobile Construction Vehicle', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['BuildingRemap']},
    {'id': 65, 'kind': 'vehicle', 'name': 'tsbggy', 'display_name': 'Attack Buggy', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 66, 'kind': 'vehicle', 'name': 'tsbike', 'display_name': 'Attack Cycle', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 67, 'kind': 'vehicle', 'name': 'tsart2', 'display_name': 'Artillery', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 68, 'kind': 'vehicle', 'name': 'tsstnk', 'display_name': 'Stealth Tank', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 69, 'kind': 'vehicle', 'name': 'tsrepair', 'display_name': 'Mobile Repair Vehicle', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 70, 'kind': 'vehicle', 'name': 'tsweed', 'display_name': 'Weed Eater', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Harvester']},
    {'id': 71, 'kind': 'vehicle', 'name': 'tssgen', 'display_name': 'Mobile Stealth Generator', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 72, 'kind': 'vehicle', 'name': 'tsfist', 'display_name': 'Fist of Nod', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': []},
    {'id': 73, 'kind': 'vehicle', 'name': 'tsreaper', 'display_name': 'Cyborg Reaper', 'owner': 'France', 'body_frames': ['Frames08Cardinal'], 'walk_frames': 12, 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 74, 'kind': 'vehicle', 'name': 'tdtric', 'text_id': 'TEXT_UNIT_TITLE_TRIC', 'owner': 'Special', 'body_frames': ['Frames08Cardinal'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed', 'NoRemap']},
    {'id': 75, 'kind': 'vehicle', 'name': 'tdtrex', 'text_id': 'TEXT_UNIT_TITLE_TREX', 'owner': 'Special', 'body_frames': ['Frames08Cardinal'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed', 'NoRemap']},
    {'id': 76, 'kind': 'vehicle', 'name': 'tdrapt', 'text_id': 'TEXT_UNIT_TITLE_RAPT', 'owner': 'Special', 'body_frames': ['Frames08Cardinal'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed', 'NoRemap']},
    {'id': 77, 'kind': 'vehicle', 'name': 'tdsteg', 'text_id': 'TEXT_UNIT_TITLE_STEG', 'owner': 'Special', 'body_frames': ['Frames08Cardinal'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed', 'NoRemap']},
    {'id': 17, 'kind': 'aircraft', 'name': 'tsapache', 'display_name': 'Harpy', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
    {'id': 18, 'kind': 'aircraft', 'name': 'tsscrin', 'display_name': 'Banshee', 'owner': 'France', 'body_frames': ['Frames32Full'], 'turret_frames': [], 'turret': None, 'turret2': None, 'turret_offset': 0, 'turret_y': 0, 'flags': ['Armed']},
]

INFANTRY = [
    {'id': 26, 'name': 'tde1', 'text_id': 'TEXT_UNIT_TITLE_GDI_MINIGUNNER', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 27, 'name': 'tde2', 'text_id': 'TEXT_UNIT_TITLE_GDI_GRENADIER', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 28, 'name': 'tde3', 'text_id': 'TEXT_UNIT_TITLE_GDI_ROCKET_SOLDIER', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 29, 'name': 'tde4', 'text_id': 'TEXT_UNIT_TITLE_NOD_FLAMETHROWER', 'owner': 'BadGuy', 'flags': ['Armed']},
    {'id': 30, 'name': 'tde5', 'text_id': 'TEXT_UNIT_TITLE_NOD_CHEM_WARRIOR', 'owner': 'BadGuy', 'flags': ['Armed']},
    {'id': 31, 'name': 'tde6', 'text_id': 'TEXT_UNIT_TITLE_GDI_ENGINEER', 'owner': 'GoodGuy', 'flags': []},
    {'id': 32, 'name': 'tdrmbo', 'text_id': 'TEXT_UNIT_TITLE_GDI_COMMANDO', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 33, 'name': 'tse1', 'display_name': 'Light Infantry', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 34, 'name': 'tse2', 'display_name': 'Disc Thrower', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 35, 'name': 'tsengineer', 'display_name': 'Engineer', 'owner': 'GoodGuy', 'flags': []},
    {'id': 36, 'name': 'tsmedic', 'display_name': 'Medic', 'owner': 'GoodGuy', 'flags': []},
    {'id': 37, 'name': 'tsghost', 'display_name': 'Ghost Stalker', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 38, 'name': 'tsjumpjet', 'display_name': 'Jumpjet Infantry', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 39, 'name': 'tse3', 'display_name': 'Rocket Infantry', 'owner': 'GoodGuy', 'flags': ['Armed']},
    {'id': 40, 'name': 'tscyborg', 'display_name': 'Cyborg', 'owner': 'France', 'flags': ['Armed']},
    {'id': 41, 'name': 'tscyc2', 'display_name': 'Cyborg Commando', 'owner': 'France', 'flags': ['Armed']},
    {'id': 42, 'name': 'tsmhijack', 'display_name': 'Mutant Hijacker', 'owner': 'France', 'flags': []},
    {'id': 43, 'name': 'tdmoebius', 'text_id': 'TEXT_UNIT_TITLE_MOEBIUS', 'owner': 'Neutral', 'flags': []},
]


def fork_land_strings():
    """{td name: (w, h, lands, mask-or-None)} parsed from the fork's TD template table."""
    txt = FORK_TD_TEMPLATES.read_text(errors="replace")
    out = {}
    for m in re.finditer(r'new TemplateType\(\s*\d+\s*,\s*"([^"]+)"\s*,\s*(\d+)\s*,\s*(\d+)\s*,'
                         r'\s*"([^"]+)"\s*(?:,\s*"([^"]+)")?', txt):
        out[m.group(1).lower()] = (int(m.group(2)), int(m.group(3)), m.group(4), m.group(5))
    return out


def templates():
    fork = fork_land_strings()
    mapper = json.loads(MAPPER_JSON.read_text())
    entries = {}
    for td_name, theatres in mapper.items():
        w, h, lands, mask = fork[td_name]
        # A mask that does not parse to exactly w*h 0/1 cells is source damage (rv13's
        # stray comma); ship no mask rather than a broken one.
        if mask is not None and (len(mask.replace(" ", "")) != w * h
                                 or set(mask.replace(" ", "")) - {"0", "1"}):
            mask = None
        for info in theatres.values():
            ra_id, ra_name = info["ra_id"], info["ra_name"].lower()
            if ra_id in entries:  # theatres sharing one template (temperate + desert)
                continue
            if [w, h] != info["size"]:
                raise SystemExit(f"{td_name}: fork size {w}x{h} != mapper size {info['size']}")
            # On a TD theatre the DLL sends TD's own name (TDSH17 as SH17), the tile in TD's tileset.
            entries[ra_id] = {"id": ra_id, "name": ra_name, "width": w, "height": h,
                              "lands": lands, "mask": mask, "art": td_name}
    return [entries[i] for i in sorted(entries)]


# The harvestable flavors TF adds beyond ore/gems, for the editor's random map
# generator: tiberium fields (tib01 overlay) seeded by the blossom tree.
RESOURCES = [
    {"flavor": "tiberium", "overlays": ["tib01"], "spawner_building": "tdblossom"},
]


# The overlays TF adds for maps (redalert/defines.h): TS's walls, and TS's Tiberium, whose art spills over its cell
# (canvas, HD pixels) in several layouts (TF_Ts_Tiberium_Frame).
OVERLAYS = [
    {"id": 26, "name": "tswall", "display_name": "GDI Wall (TS)", "flags": ["Wall"]},
    {"id": 27, "name": "tsnwall", "display_name": "Nod Wall (TS)", "flags": ["Wall"]},
    {"id": 28, "name": "tibts", "display_name": "TS Tiberium", "flags": ["Tiberium"], "canvas": 320, "layouts": 8},
    {"id": 29, "name": "tibtsblue", "display_name": "TS Blue Tiberium", "flags": ["Tiberium"], "canvas": 320,
     "layouts": 8},
]


TDATA = REPO / "redalert/tdata.cpp"
TERRAIN_THEATERS = {"THEATERF_DESERT": "Desert", "THEATERF_TDTEMPERATE": "TDTemperate", "THEATERF_WINTER": "Winter"}
TERRAIN_TEXT = {"TXT_TREE": "TEXT_PROP_TITLE_TREE", "TXT_ROCK": "TEXT_PROP_TITLE_ROCK"}


def terrain():
    """TD's own terrain types from tdata.cpp: the box spans the occupy and overlap cells, the mask the occupied ones."""
    text = TDATA.read_text()
    lists = {m.group(1): [x.strip() for x in m.group(2).split(",") if "REFRESH_EOL" not in x]
             for m in re.finditer(r"short const (_List\w+)\[\]\s*=\s*\{([^}]*)\}", text)}

    def cells(name):
        out = []
        for term in lists.get(name, []) if name else []:
            dy = 0
            m = re.match(r"MAP_CELL_W(?:\s*\*\s*(\d+))?(?:\s*\+\s*(\d+))?$", term)
            if m:
                dy, dx = int(m.group(1) or 1), int(m.group(2) or 0)
            else:
                dx = int(term)
            out.append((dx, dy))
        return out

    types = enum("defines.h", "TerrainType")
    out = []
    for m in re.finditer(r"TerrainTypeClass const \w+\((TERRAIN_\w+),\s*([^,]+),\s*XYP_COORD\((\d+),\s*(\d+)\),"
                         r"[^\"]*\"(\w+)\",\s*(TXT_\w+),\s*\(short const\*\)(_List\w+),\s*"
                         r"(?:\(short const\*\)(_List\w+)|NULL)", text, re.S):
        if types[m.group(1)] < types["TERRAIN_TREE4"]:
            continue
        occupy, overlap = cells(m.group(7)), cells(m.group(8))
        width = max(x for x, _ in occupy + overlap) + 1
        height = max(y for _, y in occupy + overlap) + 1
        mask = " ".join("".join("1" if (x, y) in occupy else "0" for x in range(width)) for y in range(height))
        out.append({"id": types[m.group(1)], "name": m.group(5).lower(), "text_id": TERRAIN_TEXT[m.group(6)],
                    "width": width, "height": height, "occupy_mask": mask,
                    "center": [int(m.group(3)), int(m.group(4))],
                    "theaters": [TERRAIN_THEATERS[f.strip()] for f in m.group(2).split("|")]})
    return out


# TF's DLL reads maps on the 256 grid, written as NewINIFormat 4 (docs/megamaps.md).
MAP = {"grid": 256, "ini_format": 4}

# The theatres TF adds: the names a map's Theater= key takes, by the slot whose tileset
# Data/XML/GameConstants_Mod.xml gives in CNCRATheaterTilesets; their Tiberium draws as TD's TI1 to TI12.
TD_TIBERIUM_ART = {"tib01": {"art": "ti", "variants": 12}}
THEATERS = [
    {"slot": 3, "name": "Desert", "overlay_art": TD_TIBERIUM_ART},
    {"slot": 4, "name": "TDTemperate", "overlay_art": TD_TIBERIUM_ART},
    {"slot": 5, "name": "Winter", "overlay_art": TD_TIBERIUM_ART},
]

# The factions behind the houses, as the DLL assigns them (HOUSEF_GDI, HOUSEF_NOD, HOUSEF_TSGDI and HOUSEF_TSNOD
# in redalert/defines.h). The colours are those of TF's own single-player missions (files named TF*).
HOUSES = [
    {"name": "BadGuy", "display_name": "Nod", "unit_color": "BAD_UNIT", "building_color": "BAD_STRUCTURE",
     "file_prefix": "TF", "solo_only": True},
    {"name": "USSR", "unit_color": "MULTI5", "building_color": "MULTI5", "file_prefix": "TF", "solo_only": True},
    {"name": "GoodGuy", "display_name": "GDI", "unit_color": "MULTI1", "building_color": "MULTI1",
     "file_prefix": "TF", "solo_only": True},
    {"name": "Germany", "display_name": "TS GDI"},
    {"name": "France", "display_name": "TS Nod"},
]

# Targets the DLL adds to the "Attack a Type" team order, by QuarryType number (redalert/defines.h),
# named as in const.cpp's QuarryName.
QUARRIES = [{"id": 12, "name": "Civilians"}]

# Yes/no keys the DLL reads in a house's own section (HouseClass::Read_INI), which the editor shows as tick boxes.
HOUSE_SWITCHES = [{"key": "HarvestBoost", "label": "Harvests pay far more, as in Tiberian Dawn",
                   "tip": "Only while the computer plays this house, in missions and co-op."}]


def manifest():
    return {"format": 1, "game_type": "RA", "map": MAP, "theaters": THEATERS, "houses": HOUSES,
            "house_switches": HOUSE_SWITCHES, "quarries": QUARRIES,
            "buildings": BUILDINGS, "units": UNITS, "infantry": INFANTRY, "templates": templates(),
            "overlays": OVERLAYS, "terrain": terrain(), "resources": RESOURCES}


def normalized(m):
    """Comparison form for lands: the editor's parse semantics -- spaces stripped, any
    character outside the land alphabet (X, the rv13 comma, sh51's zeros) reads as
    Clear, characters beyond w*h icons are ignored (sh27 ships six for four)."""
    m = json.loads(json.dumps(m))
    for t in m["templates"]:
        chars = [c if c in "CBIRWVH" else "C" for c in t["lands"].replace(" ", "").upper()]
        chars = chars[:t["width"] * t["height"]]
        w = t["width"]
        t["lands"] = " ".join("".join(chars[r * w:(r + 1) * w]) for r in range(t["height"]))
    return m


def main():
    m = manifest()
    if "--verify" in sys.argv:
        ref_path = Path(sys.argv[sys.argv.index("--verify") + 1])
        ref = normalized(json.loads(ref_path.read_text()))
        m = normalized(m)
        if ref != m:
            for section in ("buildings", "units", "infantry", "templates"):
                got = {e["id"]: e for e in m[section]}
                want = {e["id"]: e for e in ref[section]}
                for i in sorted(set(got) | set(want)):
                    if got.get(i) != want.get(i):
                        print(f"{section} id {i}:\n  ours:      {got.get(i)}\n  reference: {want.get(i)}")
            raise SystemExit(f"generated manifest differs from {ref_path}")
        print(f"manifest matches {ref_path}")
        return
    OUT.write_text(json.dumps(m, indent=2) + "\n")
    print(f"wrote {OUT}: {len(BUILDINGS)} buildings, {len(UNITS)} units, "
          f"{len(INFANTRY)} infantry, {len(m['templates'])} templates")


if __name__ == "__main__":
    main()
