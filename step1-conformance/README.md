# Step 1: spec conformance of the clean BBRv3 port

Branch `bbrv3-clean` (worktree /home/GB/ns-3-clean). Model: draft-ietf-ccwg-bbr-07.
No ns-3 core changes. Tests run on gavin-bbrv3-a (~/ns3clean, debug build).

## Suites

| Suite | What it checks | Cases | Result (Dec 30 2026) |
|---|---|---|---|
| `tcp-bbr-v3` | constants = draft Section 2, OnInit state, Fork() | 3 | 3/3 PASS |
| `tcp-bbr-v3-rules` (new) | one draft rule per case, synthetic ACKs through the public API | 15 | 15/15 PASS (15th case added Dec 31) |
| `tcp-bbr-v3-appendix-a` | the 22 scenarios of draft Appendix A on a simulated path | 22 | 22/22 PASS on RngRun 1; seed sweep below |

The rules suite drives `TcpBbrV3` with a synthetic sender: each ACK carries a
rate sample of a chosen rate covering one RTT, and the packets acked in round k
carry the P.delivered / P.lost / P.tx_in_flight of the start of round k-1. Each
expectation is computed from the draft's formula, not read back from the model.

## Rule -> test traceability

| Draft rule | Section | Test (suite: case) |
|---|---|---|
| Section 2 constants | 2 | tcp-bbr-v3: Default attributes |
| OnInit | 5.2.1 | tcp-bbr-v3: OnInit() state |
| CheckFullBWReached, ResetFullBW (3 rounds < 25%, app-limited ignored) | 5.3.1.2 | rules: 5.3.1.2; A.1, A.5 |
| CheckStartupDone | 5.3.1.1 | rules: 5.3.1.2; A.1 |
| CheckStartupHighLoss + IsInflightTooHigh (6 events, 2%, no-SACK any loss) | 5.3.1.3, 5.5.10.2 | rules: 5.3.1.3 (3 variants); A.2 |
| EnterDrain, CheckDrainDone (inflight bound and 3-round bound) | 5.3.2 | rules: 5.3.2 (both exits); A.3, A.4 |
| ProbeBW cycle (DOWN/CRUISE/REFILL/UP) | 5.3.3 | A.5-A.9, A.22 |
| PickProbeWait (0-1 rounds, 2-3 s) | 5.3.3.8.3 | rules: 5.3.3.8.3 (40 RNG streams) |
| Long-term model (inflight_longterm, headroom, probe-up growth) | 5.3.3.9 | A.15, A.21 |
| UpdateMinRTT, CheckProbeRTT, HandleProbeRTT, CheckProbeRTTDone, ExitProbeRTT | 5.3.4 | rules: 5.3.4; A.10, A.11, A.20 |
| HandleRestartFromIdle (idle_restart, pacing at 1.0) | 5.4.1 | rules: 5.4.1; A.11 |
| max_bw filter, app-limited samples | 5.5.3-5.5.6 | rules: 5.3.1.2 (app-limited); A.16 |
| Offload budget = 3 * send_quantum | 5.5.8.1 | rules: 5.6.3 |
| UpdateACKAggregation (extra_acked <= cwnd, into max_inflight) | 5.5.9 | rules: 5.5.9; A.12, A.13 |
| NoteLoss, lower bounds (bw_shortterm, inflight_shortterm, Beta), BoundBWForModel | 5.5.10.3 | rules: 5.5.10.3; A.16, A.17 |
| ECN: CE treated as congestion (MUST) | 3.7 | rules: 3.7 (CA_CWR -> same lower-bound response) |
| SaveStateUponLoss, HandleSpuriousLossDetection | 5.5.11 | rules: 5.5.11; A.18, A.19 |
| InitPacingRate, SetPacingRateWithGain (no decrease before full bw) | 5.6.2 | rules: 5.6.2 |
| SetPacingRateWithGain with BBR.bw = 0 (approximation: keep current rate) | 5.6.2 | rules: 5.6.2 without a bandwidth sample |
| SetSendQuantum (1 ms, 64 KB cap, 2 SMSS floor) | 5.6.3 | rules: 5.6.3 (1 Mbps, 40 Mbps, 2 Gbps) |
| SetCwnd, MinPipeCwnd floor, max_inflight bound | 5.6.4.3, 5.6.4.6 | rules: 5.6.4.6; A.14 |
| OnEnterRTO, OnEnterFastRecovery, SaveCwnd, RestoreCwnd | 5.6.4.4 | rules: 5.6.4.4; A.19 |
| ProbeRTTCwnd, BoundCwndForProbeRTT | 5.6.4.5 | rules: 5.3.4; A.10 |
| BoundCwndForModel | 5.6.4.7 | A.14, A.21 |

## Model bug found by the rules suite (fixed)

`HandleSpuriousLossDetection()` did not end with `BBR.undo_state = None`
(draft 5.5.11.2). After undoing a loss exit from Startup, undo_state stayed
Startup. Fixed in tcp-bbr-v3.cc. It has no effect on the grid runs (ns-3 never
calls the undo path on its own).

## Test mistakes found while writing the rules suite (the model was right)

1. MinPipeCwnd floor: in ProbeBW, QuantizationBudget() keeps max_inflight at
   least offload_budget (>= 6 packets), so the 4-packet floor only binds after
   an RTO; the test now checks it there.
2. Loss timing: the draft reacts to loss at the next *loss-round* start, i.e.
   when a packet sent after the first loss is acked, and RS.lost counts only
   losses after the acked packet was sent. A burst confined to one round is
   therefore invisible to CheckStartupHighLoss(); the tests now lose packets in
   two consecutive rounds, as an overflowing Startup does.
3. ECN timing: ns-3 enters CWR while processing the ACK that carries ECE, so
   the test signals CE after that ACK's delivery is counted.

## Appendix A seed sweep

`seeds.sh` runs the whole Appendix A suite with RngRun 1..30
(`NS3_BBRV3_RUN`), and for A.18 counts every ProbeBW_UP that ended on loss
and how many of them had undo_state wiped by a second loss on the same ACK
(draft issue 3). Results: `seeds-summary.txt`.

First sweep (RngRun 1-20, before the A.18 change): 19/20 runs passed all
cases; RngRun 11 failed A.18. Trace (NS_LOG TcpBbrV3=level_logic):

```
3.122156902 s  inflight too high in ProbeBW_UP: lost 2896 tx_in_flight 98995
3.122156902 s  ProbeBW_UP -> ProbeBW_DOWN
3.122156902 s  first loss in round: SaveStateUponLoss(), undo_state was ProbeBW_UP
```

That is draft-07 as written (issue 3): StartProbeBW_DOWN() ->
ResetCongestionSignals() clears is_loss_in_round, so the next packet lost on
the same ACK calls SaveStateUponLoss() again, which sets undo_state = None and
saves the already cut inflight_longterm. A.18 now checks the draft's outcome in
both cases (undo returns to REFILL when undo_state is UP; stays in DOWN when a
later loss reset it).

### Final sweep (Dec 30 2026, after the A.18 change)

RngRun 1-30: **30/30 runs pass all 22 cases.** In A.18, ProbeBW_UP ended on
loss 58 times in total. 28 of those exits (48%) had undo_state wiped by a
second loss on the same ACK (draft issue 3): 26 runs had two exits with one
wiped, 2 runs had a single exit that was wiped, and 2 runs had two exits with
neither wiped (28 of 30 runs hit the issue at least once). So issue 3 is not a
corner case: under the draft as written it fires on about half of the loss
exits from ProbeBW_UP in this scenario. That is evidence for the draft's
open issue.
