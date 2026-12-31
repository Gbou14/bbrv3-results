#!/bin/bash
# Linux kernel BBRv3 (bbr), BBRv1 (bbr1) and Cubic on the step-4 matrices, via
# nsperf on this VM. Loss sweep x3 repeats, then buffer, coex and nflows once.
# Waits for the step-6 all-modules test.py to finish so the CPU is idle.
while pgrep -f step6full.sh > /dev/null; do sleep 60; done
cd /root/lab || exit 1
for r in 1 2 3; do OUT=/root/lab/linux_step4/step4-loss_s$r ./run_matrix.sh step4-loss.txt; done
for m in buffer coex nflows; do OUT=/root/lab/linux_step4/step4-${m}_s1 ./run_matrix.sh step4-$m.txt; done
echo "LINUX STEP4 DONE"
