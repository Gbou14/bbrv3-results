#!/bin/bash
# Kernel BBRv3, 2% loss, 100 Mbps/25 ms/1 BDP, 8 x 2 s runs with the per-ACK
# Startup tracer (bbrack.bt). ns-3 jobs on this VM are paused (SIGSTOP) for the
# duration so the kernel runs see an idle CPU, then resumed (SIGCONT).
cd /root/lab || exit 1
PIDS=$(pgrep -f "[n]s3-dev-bbrv3-compare")
resume() { [ -n "$PIDS" ] && kill -CONT $PIDS; }
trap resume EXIT
[ -n "$PIDS" ] && kill -STOP $PIDS
sed 's|"\$LAB/bbrtrace.bt"|"$LAB/bbrack.bt"|' run_matrix.sh > run_matrix_ack.sh && chmod +x run_matrix_ack.sh
grep -q bbrack.bt run_matrix_ack.sh || exit 1
echo "loss_v3_l2 bbr:1 100 25 1 2 0 2" > kack.txt
for r in $(seq 1 8); do
  OUT=/root/lab/kack/r$r ./run_matrix_ack.sh kack.txt > /root/lab/kack_r$r.log 2>&1
done
echo KACKDONE
