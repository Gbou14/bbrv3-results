# Step 5: ablation of the two ns-3 core fixes

> **Corrected (Dec 31 2026, night).** The first Fix B patch counted every
> SACK-marked loss twice (duplicated increment; see FIX-LOG). All numbers in
> "Corrected results" below come from the fixed patch (variant cleancore2,
> sweep lossab_core2). The older sections further down used the faulty patch
> and are kept only for the record; do not cite them.


`core-fixes.patch` (against the bbrv3-clean tree; not on the branch):

- Fix A, rate sampler: `TcpRateOps::StartSample()`; TcpRateLinux resets its
  sample per ACK and selects P as Linux does (newest send time).
- Fix B, lost signal: `TcpTxBuffer::GetTotalLost()`, a monotonic count of
  segments ever marked lost; TcpSocketBase reports its difference, so a
  repair is no longer counted as a loss.

Tree on VM b: ~/ns3clean-core (optimized). Grid variant: cleancore
(ns3out_cleancore_s1-3), running on VM b. Scorer: `core_fidelity.py` (step-3 scorer with SEEDS/NEED options).

## Corrected results (fixed patch)

Tree on VM b: ~/ns3clean-core, rebuilt 16:00 Dec 31 after removing the
duplicated increments (6 `m_totalLost +=` sites, one per place a segment is
marked lost, identical to `core-fixes.patch`).

### Grid, 3 seeds x 36 configs

`grid/corrected36-clean-vs-core` (all 36 configs; stock seed 1 is
ns3out_cleanp_s1, the zero-pacing-fixed rerun used in step 2):

| Variant | distance pp (min-max over seeds) | configs >3 pp | bad bins | stalls/run |
|---|---|---|---|---|
| Kernel vs kernel | 0.69 (0.66-0.72) | 1 | 2.4% | 18.7 |
| This work, stock ns-3 | 6.29 (5.29-7.54) | 12.3 | 8.0% | 106 |
| This work + core fixes | **4.07** (3.62-4.76) | 11.4 | 5.7% | 128 |

By RTT, `grid/corrected-clean-vs-core` (35 configs, stock seed 1 original
folder; mean |distance| pp, configs >3 pp off):

| Variant | 5 ms | 25 ms | 100 ms |
|---|---|---|---|
| This work, stock ns-3 | 0.85 (0) | 0.78 (0) | 16.97 (12) |
| This work + core fixes | 1.02 (0) | 0.87 (1) | **10.13** (12) |

`grid/corrected-all3` (29 configs, with Aruuni): stock 7.61, core fixes 4.87,
Aruuni 3.26 pp; at 100 ms 16.97 / 10.13 / 5.70.

### Random-loss sweep, 100 Mbps/25 ms/1 BDP, 30 s, 3 seeds

`loss-sweep/corrected/` (utilization, mean of 3 seeds; kernel and stock from step 4):

| loss % | 0 | 0.01 | 0.1 | 0.5 | 1 | 2 | 3 | 5 | 10 |
|---|---|---|---|---|---|---|---|---|---|
| Linux kernel | 0.923 | 0.918 | 0.856 | 0.840 | 0.743 | 0.469 | 0.136 | 0.047 | 0.017 |
| stock ns-3 | 0.947 | 0.942 | 0.879 | 0.853 | 0.537 | 0.116 | 0.062 | 0.033 | 0.016 |
| + core fixes | 0.947 | 0.942 | 0.882 | 0.854 | 0.815 | 0.400 | 0.135 | 0.065 | 0.021 |

At 2% the core-fix runs spread widely (0.28-0.60 over 3 seeds), as the kernel's
do (0.39-0.64).

### Startup exit at 2% loss (20 seeds; kernel 18 runs)

Median exit: stock 0.208 s, Fix A only 0.223 s, Fix B only 0.283 s, A+B
0.281 s, kernel 0.289 s. Details: step 4 `startup-exit/`.

### Reading

- **Random loss: the core fixes close the gap.** With a correct loss count,
  ns-3's BBRv3 tracks the kernel across the whole sweep (2%: 0.40 vs 0.47;
  3%: 0.135 vs 0.136). So the early collapse in step 4 (1-2% loss) is caused
  by stock ns-3 reporting repairs as losses, not by the draft's loss response.
  The kernel's own collapse at 3-10% is the draft behaving as designed, and
  ns-3 reproduces it once the signal is right.
- **Grid: the fixes remove a third of the gap** (6.29 -> 4.07 pp over 36
  configs). 5 and 25 ms stay at kernel noise. At 100 ms the gap falls from
  16.97 to 10.13 pp but stays large.
- Stalls per run rise (106 -> 128) while bad bins fall (8.0% -> 5.7%): the
  long inflight_longterm starvation is replaced by shorter gaps, which fits
  the single-config trace below (~1 s RTO gaps in both flows).
- What remains at 100 ms is ns-3 loss recovery and RTO behaviour, which
  neither fix touches. The Linux-shaped port, which also changed RTO
  behaviour, reaches 0.97 pp (step 2).
- The faulty patch overstated the gain (3.74 pp over 36 configs, 9.37 at
  100 ms) and understated the random-loss result (it gave 0.296 at 2%, one
  seed), because double-counted losses still tripped the 2% threshold.

## Older results (faulty patch, do not cite)

## Single-config check (Dec 30 2026), 100 Mbps/100 ms/4 BDP, seed 1

| Run | bad bins | stalls | min inflight_hi after 15 s | 5 ms samples in CA_LOSS |
|---|---|---|---|---|
| clean (stock core) | 33.8% | 10 | 3 packets | 1134 |
| clean + core fixes | 19.2% | 14 | 2071 packets | 1014 |
| Linux kernel | 1.2% | 1 | - | - |

The core fixes remove the inflight_longterm collapse and the 14 s starvation
of step 2. What is left are ~1 s gaps in both flows at the same time: RTOs in
stock ns-3 loss recovery (the Linux-shaped port also changed the RTO
behaviour, LinuxRto). So both the loss signal and ns-3 recovery are needed
to reach the Linux-shaped port's score at 100 ms.

## Random-loss sweep (Dec 30 2026), 100 Mbps/25 ms/1 BDP, 30 s, seed 1

Utilization, from `loss-sweep/summary.txt`:

| loss % | 0 | 0.01 | 0.1 | 0.5 | 1 | 2 | 3 | 5 | 10 |
|---|---|---|---|---|---|---|---|---|---|
| stock ns-3 | 0.947 | 0.944 | 0.884 | 0.876 | 0.668 | 0.108 | 0.060 | 0.033 | 0.017 |
| + core fixes | 0.947 | 0.944 | 0.893 | 0.851 | 0.638 | 0.296 | 0.121 | 0.057 | 0.024 |

The core fixes only help at 2-3% loss. The step-4 collapse between 1% and 2%
is not caused by counting repairs as losses. The Linux runs in step 4 show
whether the draft's loss response (2% loss threshold) does the same in the kernel.

## Grid (final, Dec 31 2026): 3 seeds x 36 configs, 108/108 runs complete

Output: `grid/final-clean-vs-core` (35 configs that both completed) and
`grid/final-all3` (29 configs, with Aruuni, whose crashed runs are excluded).

| Variant (35 cfg) | distance pp (min-max over seeds) | configs >3 pp | bad bins | stalls/run | 5 ms | 25 ms | 100 ms |
|---|---|---|---|---|---|---|---|
| Kernel vs kernel | 0.70 | 1 | 2.4% | 18.7 | - | - | - |
| Clean, stock ns-3 | 6.43 (5.39-7.74) | 12.3 | 8.2% | 103 | 0.85 | 0.78 | 16.97 |
| Clean + core fixes | **3.82** (3.54-4.24) | 10.6 | 5.5% | 122 | 0.92 | 0.65 | **9.37** |

| Variant (29 cfg) | distance pp | 5 ms | 25 ms | 100 ms |
|---|---|---|---|---|
| Clean, stock ns-3 | 7.61 | 0.80 | 0.90 | 16.97 |
| Clean + core fixes | 4.45 | 0.87 | 0.69 | 9.37 |
| Aruuni, stock ns-3 | 3.26 | 1.77 | 0.89 | 5.70 |

Mean bad bins at 100 ms: kernel 4.1%, clean 21.1%, clean + core 13.5%, Aruuni 9.7%.

Reading:
- The two core fixes remove 45% of the 100 ms gap (16.97 -> 9.37 pp)
  and 40% of the overall gap (6.43 -> 3.82 pp). 5 and 25 ms stay near
  kernel noise with or without them.
- Stalls per run rise (103 -> 122) while bad bins fall (8.2% -> 5.5%):
  the long inflight_longterm starvation is replaced by more, shorter
  gaps. This fits the single-config trace (~1 s RTO gaps).
- With the fixes ours is closest to Linux at 5 and 25 ms, but at 100 ms
  Aruuni is still closer (5.70 vs 9.37). The step-3 hypothesis is that
  Aruuni's loss response deviates from the draft (inflight_hi from
  prior_in_flight, bugs 3-5) and so happens to react less to ns-3's loss
  recovery. Not tested.
- Most of the remaining gap at 100 ms is ns-3 loss recovery (RTO
  behaviour), which neither fix changes; the Linux-shaped port that also
  changed RTO behaviour reaches 0.97 pp (step 2).

## ns-3 tests with the patch (Dec 31 2026)

Tree: copy of ns3clean-core on VM b (~/ns3clean-coretest), debug,
`--enable-tests --enable-examples --enable-werror`, modules internet,
applications, point-to-point, flow-monitor, traffic-control. Build: pass.

First run, with the BBR files the grid tree had (before the Dec 30 test and
undo-fix updates): 231/233 pass.
- `tcp-rate-ops`, "Checking Rate sample value without SACK, one drop":
  the test asserts that a duplicate ACK without SACK leaves the rate
  sample unchanged (tcp-rate-ops-test.cc:401). Fix A starts a fresh
  sample on every ACK, as Linux does, so the duplicate ACK's sample now
  has its prior fields reset. This is the intended change; the test
  would have to assert "no valid sample" instead if the patch were
  proposed upstream.
- `tcp-bbr-v3-appendix-a` A.18: the old version of the test, which
  required undo_state == ProbeBW_UP. Draft issue #3 breaks this (step 1);
  the Dec 30 test accepts both outcomes.

Second run, with the current BBR model and tests (rebuilt after touching
the synced files; tar kept their older timestamps, so a first rebuild
silently reused the old objects): tcp-bbr-v3, tcp-bbr-v3-rules,
tcp-bbr-v3-appendix-a (all 22 cases) and tcp-bbr-test PASS; tcp-rate-ops
FAIL as above (expected). So the patch breaks nothing in BBR; only the
rate-sampler test encodes the old per-ACK sample semantics. Log:
VM b ~/ns3clean-coretest/step5test/testpy3.log.

## Rescore over all 36 configs (Dec 31 2026)

With seed 1 of the stock variant rerun with the zero-pacing fix (see step 2),
`grid/final36-clean-vs-core`: stock 6.29 pp (100 ms 16.97), core fixes
3.74 pp (100 ms 9.37), kernel 0.69. Same conclusions as the 35-config table.
