#!/bin/bash
# Appendix A over RngRun 1..N: one line per run with the failing cases, and
# whether A.18 hit draft issue 3 (undo_state reset by a second loss on the
# ACK that ended ProbeBW_UP).
cd ~/ns3clean
B=./build/utils/ns3-dev-test-runner-default
N=${1:-30}
mkdir -p appA-seeds
for r in $(seq 1 $N); do
  out=$(NS3_BBRV3_RUN=$r $B --suite=tcp-bbr-v3-appendix-a --verbose 2>&1 | grep -v Invalid)
  fails=$(echo "$out" | grep -E "^  FAIL" | sed -E 's/^  FAIL (A\.[0-9]+).*/\1/' | tr '\n' ' ')
  # Every ProbeBW_UP that ended on loss in the A.18 run, and how many of
  # those had undo_state reset by a later loss in the round (draft issue 3).
  NS3_BBRV3_RUN=$r NS3_BBRV3_CASE="A.18 " NS_LOG="TcpBbrV3=level_logic" $B --suite=tcp-bbr-v3-appendix-a > appA-seeds/a18-run$r.log 2>&1
  ups=$(grep -c "inflight too high in ProbeBW_UP" appA-seeds/a18-run$r.log)
  resets=$(grep -c "SaveStateUponLoss(), undo_state was ProbeBW_UP" appA-seeds/a18-run$r.log)
  echo "run $r: $(echo "$out" | head -1 | cut -d' ' -f1) cases=$(echo "$out" | grep -cE '^  (PASS|FAIL)') up_exits_on_loss=$ups undo_reset=$resets $fails"
  echo "$out" > appA-seeds/run$r.log
done
echo SWEEP DONE
