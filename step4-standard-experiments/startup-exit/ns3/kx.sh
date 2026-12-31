#!/bin/bash
# Kernel BBRv3 at 2% loss, 100 Mbps/25 ms/1 BDP, 10 repeats of 3 s: Startup-exit time and inflight_hi.
cd /root/lab || exit 1
echo "loss_v3_l2 bbr:1 100 25 1 2 0 3" > /root/lab/kx.txt
for r in $(seq 1 10); do
  OUT=/root/lab/kx/r$r ./run_matrix.sh kx.txt > /root/lab/kx_r$r.log 2>&1
  f=/root/lab/kx/r$r/loss_v3_l2/bbr.csv.gz
  zcat $f | awk -F, -v r=$r 'NR==3{t0=$1} NR>2 && $2==0 && $11==1 {printf "kernel %d %.3f %.1f %s\n", r, ($1-t0)/1e9, $15*12000/16777216, $17; exit}'
done
