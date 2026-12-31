#!/bin/bash
# queue_step3.sh <step2 variant> <cc>: after the step-2 grid finishes, build
# the compare binary (as GB) if needed and run the <cc> grid, seeds 1-3.
V=$1; CC=$2
cd /root/lab || exit 1
while ! grep -q "CLEAN GRID DRIVER DONE" /root/lab/grid_$V.log 2>/dev/null; do sleep 60; done
BIN=/home/GB/ns3clean-opt/build/scratch/bbrv3-compare/ns3-dev-bbrv3-compare-optimized
if [ ! -x "$BIN" ]; then
    su GB -c "cd /home/GB/ns3clean-opt && ./ns3 build bbrv3-compare" > /root/lab/build_compare.log 2>&1
fi
VARIANT=$CC ./compare_grid_driver.sh "1 $CC-light.txt 3" "1 $CC-heavy.txt 1" "2 $CC-light.txt 3" "2 $CC-heavy.txt 1" "3 $CC-light.txt 3" "3 $CC-heavy.txt 1"
