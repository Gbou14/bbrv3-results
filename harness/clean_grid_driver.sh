#!/bin/bash
# Clean-port grid: each argument is "<seed> <matrix> <parallel>".
# VARIANT names the output (ns3out_<VARIANT>_s<seed>); GAINS and EXTRA pass through.
cd /root/lab || exit 1
for spec in "$@"; do
    read -r s m p <<< "$spec"
    OUT=/root/lab/ns3out_${VARIANT}_s${s} RUN=$s NETEM=1 GAINS="${GAINS:-ietf}" EXTRA="$EXTRA" ./run_clean_matrix.sh "$m" "$p"
done
echo "CLEAN GRID DRIVER DONE"
