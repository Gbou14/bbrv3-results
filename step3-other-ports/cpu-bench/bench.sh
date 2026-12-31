#!/bin/bash
# Step-3 CPU benchmark: the five cc models on 3 grid configs, one run at a
# time on an otherwise idle VM, twice. bbrInfoInterval off for every model so
# only the model itself is timed. wall_s is in each run's log.txt.
cd /root/lab || exit 1
for r in 1 2; do
    EXTRA="--bbrInfoInterval=0s" OUT=/root/lab/bench/r$r ./run_compare_matrix.sh /root/lab/bench.txt 1
done
touch /root/lab/bench/BENCH_DONE
