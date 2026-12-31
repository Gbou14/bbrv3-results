# Step 2: clean port vs the Linux kernel grid

Grid: Pedro's 36 configs (bw 50/100/500 Mbps x RTT 5/25/100 ms x buffer
0.1/1/2/4 BDP; 2 BBRv3 flows, flow 2 joins at 12 s, 45 s), seeds 1-3, netem
path, scored by `linux-lab/compare/fidelity_data.py`: share of 0.1 s bins in
15-45 s where a flow gets < half its own median (bad bins), stalls (3+ bad bins
in a row), and the distance in percentage points (pp) from the kernel runs.

Variants (`clean_fidelity.py`):

| Variant | Tree | Output dirs |
|---|---|---|
| clean_ietf | bbrv3-clean, draft-07 constants | ns3out_clean_s1-3 (VM a) |
| clean_lnx | bbrv3-clean, Linux constants (DrainPacingGain 0.3466, ProbeBwDownPacingGain 0.91, ExtraAckedFilterLen 5) | ns3out_cleanlnx_s1-3 (VM b) |
| linux_port | fork master (Linux-shaped port with core TCP changes) | ns3out_cred_s1-3 |
| aug31 | first port | ns3out_aug31_s1-3 |

## Final, seeds 1-3 (Dec 30 2026)

`fidelity_scores.csv`, `fidelity_percfg.csv`, `by_rtt.txt`. 35 configs scored.
The 36th, 100/5/1, is dropped because the clean port's seed-1 run crashed
there (SIGFPE, zero pacing rate; fixed Dec 31, see FIX-LOG). An earlier
version of this note blamed an incomplete kernel run; the kernel runs of that
config are complete.

| Variant | bad bins % | stalls/run | distance from Linux, pp (min-max over seeds) | configs >3 pp off |
|---|---|---|---|---|
| Linux kernel (run vs run) | 2.4 | 18.7 | 0.70 (0.67-0.73) | 1 |
| **clean, draft-07 constants** | 8.19 | 103.3 | 6.43 (5.39-7.74) | 12.3 |
| clean, Linux constants | 8.38 | 110.7 | 6.64 (6.19-6.98) | 13.6 |
| Linux-shaped port (core TCP changes) | 3.02 | 36.3 | 0.97 (0.71-1.26) | 1.9 |
| first port (Aug 31) | 3.20 | 61.7 | 3.25 (2.83-3.72) | 11.8 |

By RTT (mean |distance| from Linux per config, pp; configs >3 pp off):

| Variant | 5 ms | 25 ms | 100 ms |
|---|---|---|---|
| clean, draft-07 | 0.85 (0) | 0.78 (0) | 16.97 (12) |
| clean, Linux constants | 1.46 (1) | 0.78 (0) | 17.13 (12) |
| Linux-shaped port | 0.39 (0) | 0.67 (0) | 1.15 (0) |

Mean bad bins at 100 ms: Linux 4.1%, clean 21.1%, Linux-shaped port 5.2%.

Conclusions:
1. At 5 and 25 ms the clean, zero-core-change port matches the kernel within
   its own run-to-run noise (0.8 pp vs 0.7 pp kernel-vs-kernel), with no
   config more than 3 pp off.
2. The whole gap is at 100 ms RTT. It is not the constants: draft-07 and
   Linux constants score the same (6.4 vs 6.6 pp).
3. The cause, traced below, is the loss signal stock ns-3 TCP gives the
   model. Step 5 measures how much of the gap the two core fixes close.

## Interim, seed 1 only (Dec 30 2026)

| Variant | bad bins % | stalls/run | distance pp | configs >3 pp off |
|---|---|---|---|---|
| Linux kernel (run vs run) | 2.2 | 15.3 | 0.58 | 0 |
| clean, draft constants | 8.91 | 89 | 7.34 | 12 |
| clean, Linux constants | 7.78 | 94 | 6.20 | 13 |
| Linux-shaped port | 2.63 | 28 | 0.75 | 0.3 |
| first port (Aug 31) | 2.32 | 52 | 2.89 | 10.3 |

Per config (`interim-seed1/fidelity_percfg.csv`): the clean port matches the
kernel at 5 and 25 ms (within ~1-2 pp, sometimes fewer bad bins than Linux),
except 500 Mbps/25 ms with >= 2 BDP (4-6%). Nearly all of the gap is at 100 ms
RTT, 10-39% bad bins vs 1-8% for Linux.

Cause, traced on 100 Mbps/100 ms/4 BDP: after a ProbeRTT the min_rtt is
re-measured with a standing queue, cwnd overshoots, one flow goes to
recovery and then RTO, and stays in CA_LOSS for 5.5 s. During that time
inflight_longterm is cut on each probe, 18 -> 12 -> 8 -> 6 -> 4 -> 3 packets,
and the flow starves for ~14 s. ns-3's lost signal counts each repaired
segment as a new loss, so IsInflightTooHigh() keeps firing during RTO
recovery. This is not a draft conformance failure; it is the stock ns-3 loss
signal the model is fed (see step 5).

## Rescore over all 36 configs (Dec 31 2026)

Seed 1 rerun with the zero-pacing fix (ns3out_cleanfix2_s1: 34 runs
byte-identical to the original seed 1, the crashed 100/5/1 now completes)
plus the unchanged heavy run = ns3out_cleanp_s1. Output: `final-36/`.

| Variant (36 cfg) | bad bins % | stalls/run | distance pp (min-max) | configs >3 pp off |
|---|---|---|---|---|
| Kernel vs kernel | 2.38 | 18.7 | 0.69 (0.66-0.72) | 1 |
| Clean, draft-07 constants | 8.03 | 106 | **6.29** (5.29-7.54) | 12.3 |
| Clean, Linux constants | 8.20 | 113 | 6.47 (6.02-6.82) | 13.6 |
| Linux-shaped port (core changes) | 3.00 | 36 | 0.97 (0.72-1.24) | 1.9 |
| First port (Aug 31) | 3.11 | 62 | 3.20 (2.79-3.66) | 11.8 |

By RTT (clean, draft-07): 0.87 / 0.78 / 16.97 pp at 5 / 25 / 100 ms. The
added config sits at kernel noise, so the conclusions above are unchanged.
