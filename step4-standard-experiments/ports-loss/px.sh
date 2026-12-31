#!/bin/bash
# Random-loss sweep (step-4 loss matrix) for the two third-party ports, seeds 1-3.
cd /root/lab || exit 1
: > /root/lab/px.txt
for cc in aruuni piot; do
  for l in 0 0.01 0.1 0.5 1 2 3 5 10; do echo "loss_${cc}_l$l $cc:1 100 25 1 $l 0 30" >> /root/lab/px.txt; done
done
for s in 1 2 3; do
  OUT=/root/lab/px/step4-loss_s$s RUN=$s NETEM=0 GAINS=ietf ./run_compare_matrix.sh px.txt 4 > /root/lab/px_s$s.log 2>&1
done
echo PXDONE >> /root/lab/px_s3.log
