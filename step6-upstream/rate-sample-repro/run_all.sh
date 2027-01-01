#!/usr/bin/env bash
# Build and run rate-sample-repro for each variant and delay.
#
# Usage: run_all.sh NS3_TREE OUT_DIR
#   NS3_TREE  a checkout of ns-3-dev at 7db999bf9 with scratch/rate-sample-repro.cc
#             copied in and configured, e.g.
#             ./ns3 configure --build-profile=release \
#                 --enable-modules=point-to-point,applications,internet,traffic-control \
#                 --disable-examples --disable-tests --disable-python
#   OUT_DIR   where the logs go
#
# Variants: stock (no patch), piot (piot.diff), reset (reset.diff), fixa
# (fixa.diff). Each patch is applied, built, run, and reverted.
set -euo pipefail
tree=$(realpath "$1")
out=$(realpath -m "$2")
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
delays="5ms 25ms 100ms"
duration=60s

for v in stock piot reset fixa; do
    if [ "$v" != stock ]; then
        patch -d "$tree" -p1 --no-backup-if-mismatch < "$here/$v.diff"
    fi
    (cd "$tree" && ./ns3 build scratch/rate-sample-repro) > "$out/build-$v.log" 2>&1
    for d in $delays; do
        (cd "$tree" && ./ns3 run --no-build \
            "rate-sample-repro --delay=$d --duration=$duration") > "$out/$v-$d.csv"
    done
    if [ "$v" != stock ]; then
        patch -d "$tree" -p1 -R --no-backup-if-mismatch < "$here/$v.diff"
    fi
done
python3 "$here/analyze.py" "$out"/*.csv > "$out/summary.txt"
cat "$out/summary.txt"
