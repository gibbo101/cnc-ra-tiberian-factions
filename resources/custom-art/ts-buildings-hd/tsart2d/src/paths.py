"""where the scripts find things: this folder and the hand-off folder (TS's voxels, the examples, EA's reference).
Set TS_HANDOFF to the hand-off's root folder (the one holding 01-BGGY/, examples/ and renderer/), and EA_UNITS to the
folder holding EA's HD units (RA/ and TD/)."""
import os
HERE = os.path.dirname(os.path.abspath(__file__))
HANDOFF = os.environ.get('TS_HANDOFF', '/home/claude/units/ts-nod-units-hd-handoff')
EA_UNITS = os.environ.get('EA_UNITS', '/home/claude/units/ref/RA + TD HD Units')
