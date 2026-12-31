#!/bin/bash
# Startup-exit time and inflight_hi at 2% loss, stock vs core fixes, seeds 1-10, 2 s runs.
cd /root/lab
echo "loss_v3_l2 bbr:1 100 25 1 2 0 2" > /root/lab/sx.txt
for v in opt core; do
  for s in $(seq 1 10); do
    OUT=/root/lab/sx/${v}_s$s NS3=/home/GB/ns3clean-$v RUN=$s NETEM=0 GAINS=ietf ./run_clean_matrix.sh sx.txt 1 > /dev/null 2>&1
    f=/root/lab/sx/${v}_s$s/loss_v3_l2/run.csv.bbr.csv.gz
    zcat $f | awk -F, -v v=$v -v s=$s 'NR>1 && $9!=0 {print v, s, $1, $12/1e6, $18; exit}'
  done
done
