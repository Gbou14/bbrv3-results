#!/bin/bash
# Loss sweep for Aruuni and Piotrowska with their integer-division constants fixed
# (beta 0.3, loss_thresh 0.02, headroom 0.15), seeds 1-3. Same matrix as px.sh.
cd /home/GB/ns3clean-opt/scratch && tar xzmf /tmp/fixc.tgz && cd .. && sudo -u GB ./ns3 build bbrv3-compare-fixc/bbrv3-compare -j4 > /tmp/fixc_build.log 2>&1 || { tail -5 /tmp/fixc_build.log; exit 1; }
cd /root/lab || exit 1
sed 's|scratch/bbrv3-compare/ns3-dev-bbrv3-compare-|scratch/bbrv3-compare-fixc/ns3-dev-bbrv3-compare-|' run_step4_matrix.sh > run_fixc_matrix.sh && chmod +x run_fixc_matrix.sh
grep -q fixc run_fixc_matrix.sh || { echo "sed failed"; exit 1; }
: > fx.txt
for cc in aruuni piot; do
  for l in 0 0.01 0.1 0.5 1 2 3 5 10; do echo "loss_${cc}_l$l $cc:1 100 25 1 $l 0 30" >> fx.txt; done
done
for s in 1 2 3; do
  OUT=/root/lab/fx/step4-loss_s$s RUN=$s NETEM=0 GAINS=ietf ./run_fixc_matrix.sh fx.txt 4 > /root/lab/fx_s$s.log 2>&1
done
echo FXDONE
