# BBRv3 in ns-3: where we are (update for Pedro, Dec 31 2026)

All results below are final, including the two reruns that corrected our
own mistakes (section 7).

## 1. What changed since the last update

We wrote a second, clean BBRv3 model for ns-3 (`TcpBbrV3`, branch
`bbrv3-clean`). It follows draft-ietf-ccwg-bbr-07 and makes **no changes to
the ns-3 TCP core**: it runs on stock ns-3 TCP, as an upstream merge request
would. The earlier Linux-shaped port (fork master) needed core TCP changes
to match the kernel, so it could not go upstream as is. The code is on the
bbrv3-clean branch of our GitHub fork (Gbou14/ns-3-dev-bbrv3), not yet
submitted upstream; we want your view first.

Then we tested it in six steps:

1. Conformance to the draft.
2. Your Linux grid.
3. Comparison with the other two ns-3 BBRv3 ports (Aruuni's and Piotrowska's).
4. Standard BBR experiments, run on both ns-3 and the kernel.
5. An ablation of two small ns-3 core fixes.
6. Upstream readiness.

## 2. How we tested

**Kernel ground truth.** Two Google Cloud VMs (c3-highcpu-4) run a
6.13.7 kernel built from google/bbr v3 (`bbr` = v3, `bbr1` = v1). Tests use
nsperf (Google's netns + netem harness): netem holds the delay and the
bottleneck queue, and loss is netem `loss random` on the data direction.
A bpftrace probe on `bbr_main` logs the kernel's BBR state. That is normally
sampled once per ms; for the Startup study we also logged every ACK.

**ns-3 side.** One harness reproduces the same dumbbell: 10 Gbps access
links, the bottleneck rate and RTT of each config, and a FIFO sized like
netem's queue. All three BBRv3 ports, BBRv1 and Cubic are built into the
same binary on the same stock TCP, so only the congestion control differs.

**Grid (your 36 configs).** 50/100/500 Mbps x 5/25/100 ms RTT x
0.1/1/2/4 BDP buffer; 2 BBRv3 flows, the second joins at 12 s; 45 s each; 3
seeds per variant. Kernel runs use the same matrix and also 3 repeats.

**Scorer.** In 0.1 s bins from 15-45 s, a bin is *bad* when a flow gets
less than half its own median. A *stall* is 3 or more bad bins in a row.
Each config is scored as the distance in percentage points (pp) of bad bins
from the kernel. Kernel against kernel scores 0.69 pp, which is the noise
floor.

**Conformance tests** (in the branch, run by test.py):
- **`tcp-bbr-v3-rules` (15 cases).** One draft rule per case, driven by
  synthetic ACKs through the public API. Each expectation is computed from
  the draft's formula, not read back from the model.
- **`tcp-bbr-v3-appendix-a` (22 cases).** The draft's Appendix A scenarios
  on a simulated path. All pass on 30 of 30 seeds.
- **`tcp-bbr-v3` (3 cases).** Constants, initial state and Fork().

## 3. Results

| Step | Result |
|---|---|
| 1 Conformance | All suites pass. The rules suite found two model bugs, both fixed: undo_state not cleared after an undo, and a zero pacing rate crash (1 of 324 grid runs). Draft issue #3 (a second loss on the same ACK wipes the undo state) hit 48% of ProbeBW_UP loss exits in A.18, evidence for the open issue. |
| 2 Linux grid | 6.29 pp from the kernel over all 36 configs. At 5 and 25 ms we are within kernel noise (0.87 / 0.78 pp, no config more than 3 pp off). The whole gap is at 100 ms (16.97 pp). Draft-07 and Linux constants score the same (6.29 vs 6.47 pp), so the constants are not the cause. |
| 3 Other ports | At 5 ms ours is closest; at 25 ms ours and Aruuni's are tied (0.90 vs 0.89 pp), both within kernel noise. At 100 ms Aruuni scores closer (5.70 pp) and crashes in 13% of runs. Piotrowska in BBR V3 mode scores 3.10 pp overall (ours 6.08 on the same 34 configs) and is closest at 100 ms (3.78 pp). Both respond far more weakly to random loss than Linux; we have not isolated which of their departures from the draft produces the closer 100 ms score (sections 5 and 6). At 25 ms it is the furthest of the three (3.02 pp vs our 0.78). |
| 4 Standard experiments (ns-3 vs kernel) | Coexistence with Cubic matches the kernel within 0.05 at every buffer up to 8 BDP. Shallow-buffer loss matches (0.3-0.5% in both). The kernel's BBRv3 also collapses under random loss, but ns-3 collapses earlier (2%: 0.12 vs 0.47 utilization); section 4 explains why, and the step-5 fixes close that gap. |
| 5 Core-fix ablation | Two small core fixes take the grid from 6.29 to 4.07 pp (100 ms: 16.97 to 10.13). Under random loss they make ns-3 track the kernel (2%: 0.40 vs 0.47; 3%: 0.135 vs 0.136), and Startup exit matches (0.281 s vs 0.289 s). |
| 6 Upstream readiness | clang-format clean. The build with `--enable-werror` has 0 warnings. test.py passes 824/824 over all modules, plus 234/234 after the last fix. Sphinx section, example and release note are added. Still to do: remove a fork-only README section, decide on two test-only env vars, run a full Sphinx build. |

**Random-loss sweep** (one flow, 100 Mbps, 25 ms, 1 BDP buffer; utilization):

| Loss | 1% | 2% | 3% | 5% | 10% |
|---|---|---|---|---|---|
| Linux kernel BBRv3 | 0.743 | 0.469 | 0.136 | 0.047 | 0.017 |
| Ours (stock ns-3 TCP) | 0.537 | 0.116 | 0.062 | 0.033 | 0.016 |
| Ours + core fixes (step 5) | 0.815 | 0.400 | 0.135 | 0.065 | 0.021 |
| Aruuni (as published) | 0.720 | 0.571 | 0.437 | 0.056 | |
| Aruuni (constants fixed) | | same | same | 0.045 | 0.015 |
| Piotrowska (BBR V3 mode, as published) | 0.939 | 0.936 | 0.872 | 0.764 | 0.460 |
| Piotrowska (BBR V3, constants fixed) | 0.818 | 0.668 | 0.552 | 0.337 | 0.040 |

Blank cells were not run.

## 4. Why ours differs from Linux

The model follows the draft. The gap comes from the **loss signal stock
ns-3 TCP gives it**:

- **Repairs are counted as losses.** TcpSocketBase reports per-ACK loss as
  `|GetLost() now - GetLost() before|`. GetLost() is the lost data still
  outstanding, so it *falls* when a retransmission repairs a hole, and that
  fall is reported as a new loss. RS.lost is inflated, so draft rules that
  compare lost with 2% of tx_in_flight fire too often:
  - **Startup exits about 3 rounds early under random loss.** Median exit
    at 2% loss: ns-3 stock 0.208 s, kernel 0.289 s (18 runs). With only the
    loss count fixed, ns-3 exits at 0.283 s. We traced it: the exit needs
    6 or more loss events in a round and RS.lost / RS.tx_in_flight over 2%.
    In stock ns-3, seed 1 meets that with 5 real drops plus 2 repairs.
  - **inflight_hi only ratchets down.** In ProbeBW the kernel raises
    inflight_hi back after a cut when the following samples are under 2%;
    in ns-3 those samples stay over 2%. Once inflight is under 50 packets,
    one lost packet is already over 2%. At 2% loss the kernel's inflight_hi
    median is 124-214 packets, ns-3's is 26-33.
  - **The 100 ms collapse.** After an RTO, inflight_longterm is cut on every
    probe: 18 -> 12 -> 8 -> 6 -> 4 -> 3 packets, and the flow starves for
    about 14 s.
- **The rate sample's packet P.** Stock ns-3 can keep the previous ACK's P
  and picks P by delivered count, not by newest send time (Fix A).
- **ns-3 loss recovery and RTO behaviour at 100 ms.** No small fix touches
  this. The Linux-shaped port, which also changed RTO behaviour, reaches
  0.97 pp.

Step 5 measures how much two small core fixes recover: Fix A (fresh rate
sample per ACK, P = newest sent) and Fix B (a monotonic lost count, so a
repair is not a loss). Results with the corrected patch:
- **Random loss: the gap closes.** With both fixes, ns-3 tracks the kernel
  across the sweep (1%: 0.82 vs 0.74; 2%: 0.40 vs 0.47, ranges overlap;
  3%: 0.135 vs 0.136). At 2% loss inflight_hi stays at 79-175 packets with
  15-19 cuts (kernel 124-214 and 10-12; stock 26-33 and 38-45). So the early
  collapse is the stock loss signal, not the draft or the model.
- **Startup exit** at 2% loss (20 seeds): 0.208 s stock, 0.223 s Fix A only,
  0.283 s Fix B only, 0.281 s both, kernel 0.289 s. Real drops vs losses
  reported to the model go from about 2x to 1.0-1.4x.
- **Grid:** 6.29 -> 4.07 pp over all 36 configs; 100 ms 16.97 -> 10.13 pp;
  5 and 25 ms stay at kernel noise. What remains at 100 ms is ns-3 loss
  recovery and RTO behaviour, which neither fix touches.

## 5. Why Aruuni's port differs

Same stock TCP underneath. From its code and our runs:

1. **Its "inflight too high" check runs per ACK against the current
   inflight:** `rs.m_bytesLoss > 2% of bytesInFlight`. The draft and Linux
   use all losses since packet P was sent over P's tx_in_flight. Losses
   arrive about one segment per ACK, so Aruuni's check can only fire when
   fewer than 50 packets are in flight. A trace of our model confirms the
   median loss ACK carries 1 segment. We first thought this was why it
   scores closer at 100 ms, but swapping this check into our model made our
   100 ms score worse in all 8 configs tested (section 6), so that
   explanation is ruled out. The random-loss sweep shows it is too
   insensitive to loss: at 3% loss Aruuni keeps 0.44 utilization where the
   kernel has 0.14.
2. **inflight_hi is set from the ACK's prior_in_flight**, not the lost
   packet's tx_in_flight.
3. **Integer-division constants:** `bbr_beta = 1 * 30 / 100` = 0, so a
   too-high probe cuts inflight_hi only to the full target, not 0.7 of it.
   `bbr_inflight_headroom = 15 / 100` = 0, so there is no headroom. Fixing
   these in a copy changes the loss sweep only at 5-10% loss.
4. **A divide-by-zero crash.** `m_bwProbeUpCount` starts at 0 (Linux
   initializes it to ~0U); 14 of 108 grid runs died with SIGFPE.
5. **A 2.147 Gbps cap.** "No bound" for bw_lo is INT_MAX bit/s, so on a
   5 Gbps path it holds 2.13 Gbps until a loss sets bw_lo.

## 6. Why Piotrowska's port differs

- **The class defaults to BBRv1.** `BBRVariant` defaults to `BBR` (v1), and
  BBRv3 must be selected explicitly (`"BBR V3"`). Our earlier runs did not
  set it, so they measured BBRv1 mode. Now redone in BBR V3 mode.
- **In BBR V3 mode, its integer-division constants turn off the loss
  response.** `m_bbrBeta {3/10}` = 0, so bw_lo, inflight_lo and inflight_hi
  are never cut. `m_lossThresh {2/100}` = 0, so any loss counts as "too
  high", but the cut does nothing. `m_inflightHeadroom` = 0. Random-loss
  sweep in BBR V3 mode: 0.94 utilization at 2% and 0.46 at 10%; the
  kernel has 0.47 and 0.02. With those constants fixed in a copy it reacts
  (0.67 at 2%, 0.04 at 10%) but is still far less loss-sensitive than the
  kernel at 2-5% (3%: 0.55 vs 0.14).
- Its too-high check has the same per-ACK form as Aruuni's. With the published constants that form does not matter (the zero threshold fires on any loss and the zero beta makes the cut do nothing); it limits the model only once the constants are corrected, which is why correcting them barely moves its 100 ms grid score. It also caps
  bandwidth at INT_MAX bit/s in code (not yet tested in V3 mode).
- **Grid in BBR V3 mode:** 3.10 pp overall over 34 configs (ours 6.08);
  by RTT 1.30 / 3.02 / 3.78 pp at 5 / 25 / 100 ms (ours 0.85 / 0.78 /
  16.83). Like Aruuni, it scores closer at 100 ms while reacting far more
  weakly to random loss than Linux.
- **Why it scores closer at 100 ms is not isolated.** A side ablation (100 ms; 50 and 100 Mbps; 0.1/1/2/4 BDP; 3 seeds; controls reproduce our recorded runs exactly) tested two explanations and ruled both out. Correcting Piotrowska's zeroed constants barely changes her score (2.61 to 3.30 pp; ours 13.85 on the same 8 configs). Swapping the per-ACK too-high check into our model moves it further from Linux in all 8 configs (13.85 to 20.90 pp). A loss-per-ACK trace of our model shows the median loss ACK carries 1 segment, so the per-ACK test rarely passes above 50 packets in flight; why the swap hurts is not explained. Aruuni's constants were not tested on the grid. We have not isolated which departure from the draft produces the closer 100 ms scores.
- One run (500/100/4
  seed 2) did not finish within the runner's time limit, so that config is
  left out.

## 7. Mistakes we found in our own work (corrected)

- **Our step-5 patch counted losses twice.** A duplicated line in Fix B
  counted every SACK-marked loss twice. We found it by comparing real drops
  (a receiver drop trace) with the losses reported to the model: 61 vs 130.
  The patch is fixed and all step-5 runs were redone. The faulty patch had
  given 3.74 pp (corrected: 4.07) and only 0.30 utilization at 2% loss
  (corrected: 0.40), which made us wrongly conclude that the loss signal was
  not the main cause of the random-loss collapse.
- **Piotrowska ran in BBRv1 mode** (section 6). Redone in BBR V3 mode; its BBRv1-mode grid score was 10.90 pp.
- **Wrong time alignment.** We first said ns-3 leaves Startup one round
  early. The kernel trace's clock starts after the handshake. Aligned, the
  gap is about 3 rounds.
- **The zero-pacing crash** dropped one config silently from the scores
  until we fixed it. Scores now cover all 36 configs.

## 8. Open items

- Upstream: remove the fork-only README section, decide on the test-only env
  vars, full Sphinx build.
- Paper: add these data and figures (in progress).
