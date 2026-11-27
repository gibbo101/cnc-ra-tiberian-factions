#!/usr/bin/env bash
# The map add-ons' object art, as bc7_pack.py arguments: the add-on holds it, the mod's lists name it and its pack
# compresses it (docs/sprite-memory.md). Prints nothing for an add-on not built.
cd "$(dirname "$0")/.."
for folder in RED_ALERT/STRUCTURES RED_ALERT/VFX; do
    if [[ -d "build/RA2-Theatres/Data/ART/TEXTURES/SRGB/$folder" ]]; then
        echo "build/RA2-Theatres=$folder"
    fi
done
