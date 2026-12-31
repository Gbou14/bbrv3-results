#!/bin/bash
# Step 4: every step4-*.txt matrix, seeds 1-3, plain FIFO bottleneck (NETEM=0),
# draft constants. Output: /root/lab/step4/<matrix>_s<seed>/<config>/.
cd /root/lab || exit 1
for s in 1 2 3; do
    for m in step4-loss.txt step4-buffer.txt step4-rttfair.txt step4-coex.txt step4-nflows.txt; do
        OUT=/root/lab/step4/${m%.txt}_s$s RUN=$s NETEM=0 GAINS=ietf ./run_step4_matrix.sh "$m" 3
    done
done
echo "STEP4 DRIVER DONE"
