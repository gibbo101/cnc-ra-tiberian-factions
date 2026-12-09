#!/bin/bash
# the deployed Mobile Stealth Generator (resumable): idle 00-19 (building 00/01 copied from 00/10), build-up 00-19
set -e
export PKG=/home/claude/units/work/mstl/pkg5/ts-nod-stealth-generator-deployed-hd
cd /home/claude/units/work/mstl
mkdir -p logs
python3 mstl.py loop 0 9 4 > logs/loop_a.log 2>&1 &
A=$!
python3 mstl.py loop 10 19 4 > logs/loop_b.log 2>&1 &
B=$!
wait $A; wait $B
while [ ! -f /home/claude/units/work/sgen/v3/out33/DONE ]; do sleep 20; done
python3 mstl.py build 0 9 4 > logs/build_a.log 2>&1 &
A=$!
python3 mstl.py build 10 19 4 > logs/build_b.log 2>&1 &
B=$!
wait $A; wait $B
touch logs/DONE
echo ALL DONE
