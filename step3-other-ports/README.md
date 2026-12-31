# Step 3: comparison with the other ns-3 BBRv3 ports

> **Dec 31 2026 evening: Piotrowska numbers below are invalid.** Its port
> defaults to BBRVariant = BBR (v1) and the harness never set BBR V3, so every
> "piot" run measured BBRv1 mode (see FIX-LOG). Rerun in BBR V3 mode:
> ns3out_piotv3_s1-3, pv3loss. Aruuni and this work are unaffected.


Ports (all built into one binary, `harness/bbrv3-compare/`, on the stock
ns-3 tree of branch bbrv3-clean, so the TCP stack underneath is identical):

| cc name | Class | Source |
|---|---|---|
| bbr | `TcpBbrV3` | this work, draft-07 |
| aruuni | `TcpBbr3` | Aruuni's port (`tcp-bbr3.cc`) |
| piot | `TcpBbrPiot` (BBR_V3 variant) | Piotrowska's port (`tcp-bbr-piot.cc`) |

Only change made to the third-party code: Aruuni's `COUT` debug printing is
compiled out (no behaviour change).

## Grids

Same 36-config grid and scorer as step 2, seeds 1-3:
ns3out_aruuni_s1-3 (VM a), ns3out_piot_s1-3 (VM b). Queued after the step-2
grids. Smoke run at 50 Mbps/5 ms/1 BDP: bbr ~1790 drops per flow, aruuni 118,
piot 8283.

## Code audit (Dec 30 2026)

1. **Bandwidth cap at 2.147 Gbps (both ports).** "No bound yet" for bw_lo is
   `DataRate(std::numeric_limits<int>::max())` = 2,147,483,647 bit/s, and the
   model bandwidth is `min(max_bw, bw_lo)`:
   - aruuni: tcp-bbr3.cc:926 (init), :902 `return std::min<DataRate>(bbr_max_bw(), m_bwLo);`
   - piot: tcp-bbr-piot.cc:581/1858 (init), :1994 `(BbrMaxBw() > m_bwLo) ? m_bwLo : BbrMaxBw();`
   Any path faster than 2.147 Gbps is capped until a loss sets bw_lo.
   Demonstration run (Dec 30, VM b, `harness/step3-cap.txt`, output in
   `cap-5gbps/`): 5 Gbps bottleneck, 10 ms RTT, 1 BDP FIFO, one flow, 8 s.
   Goodput per second from cumulative ACKs:

   | Port | Goodput, s 2-7 | Bottleneck drops | Wall time |
   |---|---|---|---|
   | bbr (this work) | 4.78 Gbps (line rate less headers) | 571 | 1103 s |
   | aruuni | 2.13 Gbps (the 2.147 Gbps bound) | 0 | 302 s |
   | piot | 4.00 Gbps, flat | 0 | 790 s |

   Neither third-party flow ever loses a packet, so bw_lo is never set and
   the INT_MAX bound stays in force. Aruuni sits exactly at the bound; piot
   runs above it (its cwnd and gains multiply the bounded bandwidth) but is
   still held flat below the link. The exact piot path to 4.00 Gbps was not
   traced. (The harness's acked_bytes column wraps at 4 GiB, which shows as a
   negative last second for bbr; the table uses seconds before the wrap.)
2. **Integer division (piot).** tcp-bbr-piot.cc:905 `m_ecnFactor = 1/2;` is
   0, which turns off the ECN reduction. Only reached with
   `EnableExp=true` (default false), so it is latent.
3. **inflight_hi from the wrong inflight (aruuni).** tcp-bbr3.cc:291 sets
   inflight_hi from `rs.m_priorInFlight` (inflight when the ACK arrived), not
   the lost packet's tx_in_flight (draft 5.5.10.2 / Linux
   `bbr_inflight_hi_from_lost_skb`).
4. **Signed casts of cwnd (aruuni).** tcp-bbr3.cc:814 casts cwnd and lost bytes to `int`.
5. **Integer truncation (aruuni).** tcp-bbr3.cc:238-239 `x / 100 * 70`
   for the Beta cut (truncates before multiplying; small for byte values).
6. **Piot's Drain gain** is hard-coded `1.0 / 2.89` (tcp-bbr-piot.cc:451),
   neither the draft's 0.5 nor Linux's 1/2.885.

7. **Divide-by-zero crash (aruuni).** `m_bwProbeUpCount{0}` (tcp-bbr3.h:435)
   is only set by bbr_raise_inflight_hi_slope() and StartProbeBwDown(). If
   bbr_probe_inflight_hi_upward() runs first (inflight_hi already set and
   cwnd >= inflight_hi), `m_bwProbeUpAcks >= 0` holds and
   `m_bwProbeUpAcks / m_bwProbeUpCount` (tcp-bbr3.cc:320) divides by zero:
   SIGFPE, the simulation dies. Backtrace (gdb, 50 Mbps/5 ms/2 BDP, RngRun 1):
   bbr_probe_inflight_hi_upward <- bbr_adapt_upper_bounds <-
   bbr_update_cycle_phase <- bbr_update_model <- CongControl. Linux
   initializes bw_probe_up_cnt = ~0U in bbr_init(). In the grid, **14 of 108
   runs (13%) crashed this way**, all within the first 7.6 s.

Neither port has a conformance test suite against the draft; Appendix A
needs `GetStatus()`-style access to the draft state variables, which neither
class exposes, so Appendix A cannot be run on them without changing them.

## CPU cost

Dedicated benchmark (Dec 31 2026), `cpu-bench/` (bench.sh, bench.txt,
bench_raw.txt, delivered.txt, summary.txt): idle gavin-bbrv3-a, one run at a
time, optimized build, 2 flows x 45 s, BBR state tracing off for every model,
2 repeats (they differ by at most 3 s). Wall time also scales with the data
moved, so the table gives ms of wall time per MB received as well.

| Model | 100/25/1: s, ms/MB | 100/100/1: s, ms/MB | 500/25/1: s, ms/MB | ms/MB vs this work at 500/25 |
|---|---|---|---|---|
| This work (TcpBbrV3) | 17.0, 24.9 | 30.0, 49.3 | 160.0, 46.4 | 1.00 |
| Aruuni (TcpBbr3) | 18.0, 26.1 | 25.0, 39.8 | 157.5, 46.1 | 0.99 |
| Piotrowska (TcpBbrPiot) | 24.5, 35.0 | 52.0, 76.3 | 430.5, 128.2 | 2.76 |
| ns-3 TcpBbr (v1) | 21.0, 30.1 | 44.0, 64.6 | 322.0, 92.2 | 1.99 |
| ns-3 TcpCubic | 16.5, 23.4 | 23.0, 33.8 | 121.0, 37.4 | 0.81 |

This work costs about the same as Aruuni and within ~25% of Cubic at 500
Mbps, so per-packet tracking of P.lost / P.tx_in_flight is not expensive.
Piotrowska and ns-3's BBRv1 are 2-3 times slower at 500 Mbps. That is
probably not the congestion control code itself: both drop far more
packets (bottleneck drops at 500/25/1, both flows: Piotrowska 98k, BBRv1
51k, Aruuni 23k, this work 6.8k, Cubic 0.7k), and ns-3's SACK recovery costs
O(inflight) per ACK, so more loss means more simulator work. Not profiled.

## Grid scores (Dec 30 2026)

`ports_fidelity.py` (same scorer as step 2). The scorer keeps only configs
every listed run completed, so two comparisons:
- `all3/`: all three ports on the 29 configs where no Aruuni run crashed.
- `clean-vs-piot/`: this work vs Piotrowska on all 35 scored configs.

All three ports, seeds 1-3, 29 configs:

| Port | bad bins % | stalls/run | distance from Linux pp (min-max) | configs >3 pp off | crashed runs |
|---|---|---|---|---|---|
| Linux kernel (run vs run) | 2.58 | 18.7 | 0.76 (0.72-0.79) | 1 | - |
| **This work** | 9.60 | 102 | 7.61 (6.32-9.20) | 12.3 | 1/108 (fixed Dec 31) |
| Aruuni | 5.54 | 65 | 3.26 (2.62-4.22) | 7.2 | **14/108** |
| Piotrowska | 13.42 | 195 | 10.90 (10.59-11.43) | 18.9 | 0/108 |

By RTT (mean |distance| pp; configs >3 pp off), 29 configs:

| Port | 5 ms | 25 ms | 100 ms |
|---|---|---|---|
| This work | 0.80 (0) | 0.90 (0) | 16.97 (12) |
| Aruuni | 1.77 (3) | 0.89 (0) | 5.70 (6) |
| Piotrowska | 7.19 (8) | 11.18 (7) | 13.35 (7) |

This work vs Piotrowska, 35 configs: 6.43 vs 10.52 pp, 12.3 vs 24 configs
>3 pp off, 103 vs 220 stalls per run.

Reading:
1. At 5 and 25 ms this work is the closest of the three to Linux (within
   kernel noise). Piotrowska is far off at every RTT (7-13 pp), with about
   twice our stalls.
2. At 100 ms Aruuni is much closer than this work on the same stock ns-3 TCP,
   so the 100 ms collapse is not caused by stock ns-3 alone: it is the draft's
   loss response, applied faithfully here, reacting to ns-3's inflated lost
   count. Hypothesis, not yet tested: Aruuni computes inflight_hi from the
   ACK's prior inflight (bug 3 above), not the lost packet's tx_in_flight,
   and checks loss per ACK rather than per lost packet, which may make it less
   sensitive to that count. Step 5 (core fixes) tests whether a correct loss
   signal closes the gap without leaving the draft.
3. Aruuni crashes (divide by zero) in 13% of runs, and both third-party ports
   cap bandwidth at 2.147 Gbps. This work also crashed once (1 of 108 runs:
   100/5/1 seed 1, a zero pacing rate after a Startup exit on loss before
   any bandwidth sample, which ns-3's pacing divides by); fixed Dec 31 with a
   rule test (FIX-LOG).
