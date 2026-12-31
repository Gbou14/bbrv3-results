# Step 4: standard BBR experiments

ns-3 runs: VM a, `harness/step4_driver.sh` -> `runs/step4/<matrix>_s<seed>/`.
Compare binary on the stock clean tree, plain FIFO bottleneck (NETEM=0),
draft-07 constants, seeds 1-3, 252 runs, none cut short. Algorithms: bbr =
TcpBbrV3 (this work), bbr1 = stock ns-3 TcpBbr (BBRv1), cubic = TcpCubic.
Analysis: `analyze_step4.py` -> `step4_runs.csv`, `step4_summary.csv`
(mean and sd over seeds). Each run is measured from the last join + 5 s to
the end.

Caveat: stock ns-3 BBRv1 still has the UpdateAckAggregation epoch bug
(whole-second truncation, cwnd inflated; fixed only on the fork, 5371dfa).

## Results, ns-3, mean of 3 seeds (Dec 30 2026)

### Random loss (1 flow, 100 Mbps, 25 ms, 1 BDP, 30 s): link utilization

| loss % | 0 | 0.01 | 0.1 | 0.5 | 1 | 2 | 3 | 5 | 10 |
|---|---|---|---|---|---|---|---|---|---|
| BBRv3 (this work) | 0.947 | 0.942 | 0.879 | 0.853 | 0.537 | 0.116 | 0.062 | 0.033 | 0.016 |
| BBRv1 (stock) | 0.964 | 0.964 | 0.963 | 0.955 | 0.934 | 0.928 | 0.918 | 0.899 | 0.798 |
| Cubic | 0.964 | 0.675 | 0.184 | 0.081 | 0.055 | 0.037 | 0.029 | 0.021 | 0.007 |

Cubic matches the Mathis model (0.1% loss: 1.22 MSS / (RTT sqrt(p)) = 17.9
Mbps, measured 18.4), which validates the setup. BBRv1 ignores loss, as
expected. BBRv3 holds up to 0.5% and falls off between 1% and 2% (its
loss_thresh is 2%). With the step-5 core fixes the drop is a little later
(2%: 0.108 -> 0.296, seed 1; `../step5-core-fixes/loss-sweep/`), so the
repair-counting loss signal is not the main cause. Whether Linux BBRv3 falls
off at the same point is being measured: `harness/linux_step4.sh` runs the
same matrix on the kernel (nsperf; loss is netem `loss random` on the data
direction only, as the ns-3 harness's receiver-side RateErrorModel).

### Buffer depth (2 flows, 100 Mbps, 25 ms, second flow at 5 s)

| buffer (BDP) | 0.1 | 0.25 | 0.5 | 1 | 2 | 4 | 8 | 16 |
|---|---|---|---|---|---|---|---|---|
| BBRv3 loss % | 0.34 | 0.36 | 0.37 | 0.48 | 0.02 | 0.00 | 0.00 | 0.00 |
| BBRv1 loss % | 6.87 | 7.49 | 6.24 | 2.28 | 0.00 | 0.00 | 0.00 | 0.00 |
| Cubic loss % | 0.05 | 0.06 | 0.09 | 0.05 | 0.06 | 0.03 | 0.11 | 0.12 |
| BBRv3 queue ms | 0.2 | 1.7 | 5.2 | 11.9 | 24.8 | 25.3 | 25.3 | 25.3 |
| BBRv1 queue ms | 1.7 | 5.3 | 10.5 | 19.2 | 21.6 | 21.2 | 21.2 | 21.2 |
| Cubic queue ms | 0.7 | 3.3 | 8.7 | 20.6 | 42.5 | 86.2 | 146.4 | 285.6 |
| BBRv3 Jain | 0.992 | 0.969 | 0.954 | 0.941 | 0.941 | 0.936 | 0.936 | 0.936 |
| BBRv1 Jain | 0.651 | 0.918 | 0.969 | 0.968 | 0.990 | 0.987 | 0.987 | 0.987 |

BBRv3 cuts BBRv1's shallow-buffer loss by ~15-20x (the main design goal of
v2/v3) and caps the queue at about one BDP (25 ms) where Cubic fills any
buffer. Utilization is 0.93-0.96 for all three.

### RTT fairness (2 flows, 100 Mbps, 2 BDP of the shorter RTT): Jain index; share of the short-RTT flow

| RTTs (ms) | 10/20 | 10/40 | 10/80 | 25/100 |
|---|---|---|---|---|
| BBRv3 | 0.868; 0.31 | 0.989; 0.46 | 0.978; 0.55 | 0.979; 0.56 |
| BBRv1 | 0.741; 0.20 | 0.945; 0.38 | 0.957; 0.61 | 0.886; 0.33 |
| Cubic | 0.894; 0.67 | 0.820; 0.74 | 0.581; 0.93 | 0.685; 0.84 |

### Coexistence with Cubic (1 BBR + 1 Cubic, 100 Mbps, 25 ms): BBR's share

| buffer (BDP) | 0.5 | 1 | 2 | 4 | 8 | 16 |
|---|---|---|---|---|---|---|
| BBRv3 | 0.68 | 0.62 | 0.48 | 0.39 | 0.38 | 0.17 |
| BBRv1 | 0.91 | 0.87 | 0.61 | 0.49 | 0.20 | 0.13 |

BBRv3 is much fairer to Cubic in shallow buffers (0.68 vs 0.91 at 0.5 BDP),
and near an even split at 2 BDP.

### Number of flows (100 Mbps, 25 ms, flows join 2 s apart)

| flows | 2 | 4 | 8 |
|---|---|---|---|
| BBRv3 Jain / loss % | 0.949 / 0.05 | 0.991 / 0.44 | 0.903 / 0.71 |
| BBRv1 Jain / loss % | 0.990 / 0.00 | 0.973 / 2.61 | 0.570 / 9.72 |
| Cubic Jain / loss % | 0.912 / 0.04 | 0.963 / 0.07 | 0.929 / 0.11 |

With 8 flows BBRv1 loses 9.7% of packets and is unfair (Jain 0.57); BBRv3
keeps loss under 1% and Jain 0.90.

## Linux kernel comparison (Dec 31 2026)

Same matrices on the kernel (6.13.7-bbrv3, nsperf on gavin-bbrv3-a; bbr =
v3, bbr1 = v1). Loss sweep: 3 repeats; buffer, coexistence and n-flows: 1
run each (so no spread for those). RTT fairness was not run on the kernel
(nsperf has no per-flow RTT). Analysis: `analyze_linux_step4.py`
(metrics match `analyze_step4.py`, see its docstring for the two
measurement differences: loss = retransmitted / sent segments, queue =
RTT p50 - base RTT). Output: `linux/linux_step4_runs.csv`,
`linux/linux_step4_summary.csv`. Figures: `figures/` (`plot_step4.py`).

### Random loss: utilization, Linux vs ns-3 (3 repeats each, mean and min-max)

| loss % | 0 | 0.01 | 0.1 | 0.5 | 1 | 2 | 3 | 5 | 10 |
|---|---|---|---|---|---|---|---|---|---|
| BBRv3 Linux | 0.923 | 0.918 | 0.856 | 0.840 | **0.743** (0.71-0.77) | **0.469** (0.39-0.64) | 0.137 | 0.047 | 0.017 |
| BBRv3 ns-3 | 0.947 | 0.942 | 0.879 | 0.853 | **0.537** (0.38-0.67) | **0.116** (0.11-0.13) | 0.062 | 0.033 | 0.016 |
| BBRv3 ns-3 + core fixes (seed 1) | 0.947 | 0.944 | 0.893 | 0.851 | 0.638 | 0.296 | 0.121 | 0.057 | 0.024 |
| BBRv1 Linux | 0.939 | 0.939 | 0.939 | 0.933 | 0.931 | 0.922 | 0.914 | 0.898 | 0.850 |
| BBRv1 ns-3 | 0.964 | 0.964 | 0.963 | 0.955 | 0.934 | 0.928 | 0.918 | 0.899 | 0.798 |
| Cubic Linux | 0.956 | 0.636 | 0.157 | 0.068 | 0.050 | 0.028 | 0.022 | 0.016 | 0.009 |
| Cubic ns-3 | 0.964 | 0.675 | 0.184 | 0.081 | 0.055 | 0.037 | 0.029 | 0.021 | 0.007 |

- **The kernel's BBRv3 also collapses under random loss.** The cliff in
  step 4 is real BBRv3 behaviour (the 2% loss threshold of the draft and
  kernel), not an ns-3 artifact.
- **ns-3 collapses earlier.** Up to 0.5% and from 5% the two agree within
  0.03. At 1-3% ns-3 is lower and the repeat ranges do not overlap (1%:
  0.54 vs 0.74; 2%: 0.12 vs 0.47; 3%: 0.06 vs 0.14).
- The core fixes close part of that gap (2%: 0.30, 3%: 0.12, seed 1), the
  rest is open. Most likely ns-3 loss recovery (as at 100 ms in steps 2
  and 5). Not traced.
- BBRv1 and Cubic agree closely, so the setup (loss placement, RTT,
  buffer) matches between the two testbeds.
- ns-3 is ~0.01-0.025 higher at 0% for all three algorithms. Since it is
  the same offset for all three, it is probably a difference in how goodput
  is measured (e.g. header accounting) rather than a model difference;
  not checked.

### Buffer depth, coexistence, n flows: Linux vs ns-3

| | Linux | ns-3 |
|---|---|---|
| BBRv3 loss %, 0.1 / 0.25 / 0.5 / 1 BDP | 0.45 / 0.33 / 0.27 / 0.42 | 0.34 / 0.36 / 0.37 / 0.48 |
| BBRv1 loss %, 0.1 / 0.25 / 0.5 / 1 BDP | 8.9 / 9.2 / 6.7 / 6.8 | 6.9 / 7.5 / 6.2 / 2.3 |
| BBRv3 share vs Cubic, 0.5 / 1 / 2 / 4 / 8 / 16 BDP | 0.65 / 0.61 / 0.48 / 0.40 / 0.34 / 0.12 | 0.68 / 0.62 / 0.48 / 0.39 / 0.38 / 0.17 |
| BBRv1 share vs Cubic, same buffers | 0.91 / 0.91 / 0.51 / 0.30 / 0.22 / 0.04 | 0.91 / 0.87 / 0.61 / 0.49 / 0.20 / 0.13 |
| BBRv3 8 flows: Jain / loss % | 0.971 / 0.52 | 0.903 / 0.71 |
| BBRv1 8 flows: Jain / loss % | 0.955 / 7.9 | 0.570 / 9.7 |
| BBRv3 queue delay, 4-16 BDP buffers (ms) | 34-40 | 25 |

- **BBRv3 coexistence with Cubic matches the kernel within 0.05 at every
  buffer up to 8 BDP (0.04 at 8 BDP, 0.03 or less elsewhere)**, and the shallow-buffer loss of BBRv3 matches
  (0.3-0.5% in both). These are the headline BBRv3 results and the port
  reproduces them.
- BBRv1 (stock ns-3 TcpBbr, not this work) is less faithful: lower loss
  at 1 BDP, higher share at 2-4 BDP, and unfair with 8 flows (Jain 0.57
  vs 0.96 in the kernel).
- The queue-delay columns are not the same measurement (sojourn time vs
  RTT p50 - base RTT; the kernel number also includes delayed ACKs and
  host delay), so only the shape compares: BBRv3 holds a bounded queue in
  both while Cubic fills the buffer (352 ms Linux, 286 ms ns-3 at 16 BDP).
- The kernel buffer/coex/n-flows numbers are single runs.

### Why ns-3 BBRv3 collapses earlier at 2% loss (trace, Dec 31 2026)

Compared the 5 ms BBR state logs (ns-3 run.csv.bbr.csv.gz, kernel
bbr.csv.gz) of the 2% runs, 5-30 s, plus one local debug run (NS_LOG
TcpBbrV3, RngRun 1) and the step-5 loss-sweep runs.

| 2% loss, 5-30 s | kernel (3 runs) | ns-3 stock (3 seeds) | ns-3 + core fixes (seed 1) |
|---|---|---|---|
| inflight_hi median (packets; BDP ~206) | 124 / 214 / 155 | 26 / 33 / 28 | 88 |
| bw_hi median (Mbps) | 57 / 91 / 69 | 13 / 17 / 14 | - |
| inflight_hi cuts | 12 / 10 / 12 | 44 / 38 / 45 | 17 |
| ProbeBW_UP entries | 10 / 10 / 13 | 38 / 34 / 43 | 16 |
| Startup exit: time, inflight_hi | 0.22-0.34 s, 199-413 | 0.19-0.21 s, 109-252 | - |

What happens:
1. **The kernel restores inflight_hi after each cut; ns-3 does not.** In the
   kernel, the ACKs that follow a too-high cut in ProbeBW_UP carry samples
   whose loss is under 2% (e.g. 3 lost of tx_in_flight 161), and the
   "raise inflight_hi to tx_in_flight" branch (draft 5.3.3.9, Linux
   bbr_adapt_upper_bounds) brings it back to its old value within ~25 ms
   (221 -> 143 -> 221). The port has the same branch (tcp-bbr-v3.cc,
   AdaptLongTermModel), but in stock ns-3 RS.lost is inflated (each repair
   counts as a new loss; the port's lost count comes from
   `rs.m_bytesLoss`), so those samples stay over 2% and inflight_hi only
   ratchets down.
2. **That leads to a trap.** Losses are whole packets, so once tx_in_flight
   is below 50 packets one lost packet is already over 2% (debug run: "lost
   1448 tx_in_flight 60579"). Every probe then ends too high. A smaller
   inflight also makes the Reno-coexistence probe timer (rounds = target
   inflight, max 63) fire sooner, so ns-3 probes, and is cut, ~4 times as
   often. The kernel stays above the trap (cuts to 71-76 recover).
3. **The ablation confirms the main part.** With core fixes (Fix B: a
   monotonic lost count) the same 2% run keeps inflight_hi at a median of 88
   packets, with 17 cuts and 16 probes (close to the kernel's count), and
   utilization rises 0.11 -> 0.30 (kernel 0.39-0.64).
4. **ns-3 also leaves Startup early, for the same reason (traced Dec 31
   evening, `startup-exit/`).** The earlier "about one round" was wrong:
   the kernel trace's clock starts after the handshake, so kernel times need
   +25 ms to match ns-3's. On a common clock, and over more runs (2% loss,
   2-3 s runs):

   | Variant | Startup exit, median (IQR) | runs |
   |---|---|---|
   | Linux kernel | 0.289 s | 18 |
   | ns-3 stock | 0.208 s (0.201-0.277) | 20 |
   | ns-3 + Fix A (rate sample) only | 0.223 s (0.204-0.281) | 20 |
   | ns-3 + Fix B (loss count) only | 0.283 s (0.261-0.299) | 20 |
   | ns-3 + Fix A + Fix B | 0.281 s (0.272-0.297) | 20 |

   Both stacks exit with the same rule (draft 5.3.1.3, Linux
   bbr_check_loss_too_high_in_startup): at a loss-round start in Recovery,
   at least 6 loss events in the round and RS.lost / RS.tx_in_flight over
   2%. A per-ACK kernel trace (`bbrack.bt`, 8 runs) shows one event per
   lost packet, no losses marked by the RACK timer, and exits only in rounds
   where random loss happens to reach 6 events at 200-300 packets in flight
   (or when the buffer overflows). In stock ns-3 each repair is reported as
   a new loss (`|GetLost() delta|` in TcpSocketBase), so a round reaches 6
   events, and the 2% test, about 3 rounds sooner: seed 1 exits on 7 events
   of which 5 are real drops (receiver PhyRxDrop trace) and 2 are repairs,
   at RS.lost = 6 of 114 packets. With the corrected Fix B alone the exit
   matches the kernel. (The first ablation showed no effect because the
   Fix B patch then counted every loss twice; see FIX-LOG, Dec 31 evening.)

So the earlier collapse is mostly the stock ns-3 loss signal acting through
a draft rule (2% of whole packets), not a port bug. This matches step 5 and
the 100 ms grid gap. The core-fix numbers in point 3 and in the loss-sweep
table above come from the double-counting patch and are being rerun
(lossab_core2).

## To do

- Replace the core-fix rows (loss table, point 3) with the corrected
  lossab_core2 sweep (seeds 1-3) when it finishes.
