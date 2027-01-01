# Port comparison rerun with the stale rate sample fixed

Date: Jan 1 2027. VMs gavin-bbrv3-a and gavin-bbrv3-b (c3-highcpu-4).

## Why

Both third-party models take their bandwidth sample straight from
`rs.m_deliveryRate` (Piotrowska `tcp-bbr-piot.cc` ~880, Aruuni
`tcp-bbr3.cc` ~1014). In stock ns-3 `TcpRateLinux` that sample can be stale
and too high (see `step6-upstream/rate-sample-repro/`). Piotrowska's own
branch fixes this in `tcp-rate-ops.cc` by computing `ack_elapsed` again on
every ACK; the step-3 runs used the stock file, so they left that fix out.
This rerun applies the same change (`step6-upstream/rate-sample-repro/piot.diff`)
and repeats the port comparison.

## What was run

- Tree: `git archive 294b70884` of branch bbrv3-clean (stock ns-3 TCP, whose
  `tcp-rate-ops.cc` equals `7db999bf9`), plus `harness/bbrv3-compare/` in
  `scratch/`. Harness file checksums equal the step-3 copy.
- Control (no patch): 3 grid configs x seeds 1-2 and loss 1 %/2 % seed 1 for
  each model, 24 runs. All 24 are bit-identical to the stored step-3/step-4
  runs once the wall-clock column (19) is dropped: `control/control_check.txt`.
- Then `piot.diff` applied and rebuilt (only `tcp-rate-ops.cc` recompiled;
  md5 `ef01d91e...` on both VMs, `logs/tcp-rate-ops*.md5`), and:
  - 36-config grid, seeds 1-3, for `bbr` (this work), `aruuni`, `piot`
    (BBR V3 mode): `ns3out_rf_{bbr,aruuni,piot}_s1-3` under
    `linux-lab/results/` (raw grid runs are kept there, like the step-3 ones,
    not in this folder);
  - random-loss sweep (100 Mbps, 25 ms, 1 BDP, 1 flow, 30 s; loss 0-10 %),
    seeds 1-3, for all three: `loss/`.
- Scored with the step-2/3 scorer (`linux-lab/compare/fidelity_data.py`)
  through `ratefix_fidelity.py`; loss utilization with
  `step4-standard-experiments/analyze_step4.py` through `ratefix_loss.py`.

## Results: grid

Distance = mean |bad-bin % of the model - bad-bin % of Linux| in pp, per
config, averaged (lower is closer to Linux). Each before/after pair is scored
on the configs where every run of both passes finished. Folders: `bbr/`,
`aruuni/`, `piot/` (pairs), `all6/` (all six on the 25 common configs).

Pairs:

| model | configs | 5 ms | 25 ms | 100 ms | overall | configs >3 pp off (5/25/100 ms) | stalls/run |
|---|---|---|---|---|---|---|---|
| this work, before | 36 | 0.87 | 0.78 | 16.97 | 6.29 | 0/0/12 | 106 |
| this work, after  | 36 | 0.87 | 0.78 | 16.97 | 6.29 | 0/0/12 | 106 |
| Aruuni, before | 26 | 0.92 | 0.89 | 5.70 | 3.22 | 1/0/6 | 59.7 |
| Aruuni, after  | 26 | 0.34 | 0.88 | 4.74 | 2.95 | 0/0/5 | 35.0 |
| Piotrowska, before | 35 | 1.28 | 3.02 | 3.78 | 3.04 | 1/5/5 | 43.7 |
| Piotrowska, after  | 35 | 1.29 | 2.13 | 6.71 | 3.60 | 1/4/7 | 76.3 |

All six on the 25 configs every run finished:

| model | 5 ms | 25 ms | 100 ms | overall | stalls/run |
|---|---|---|---|---|---|
| Linux run vs run | | | | 0.78 | 17.0 |
| this work (before = after) | 0.70 | 0.90 | 16.83 | 7.96 | 94.7 |
| Aruuni, before | 0.92 | 0.89 | 6.21 | 3.33 | 59.0 |
| Aruuni, after  | 0.34 | 0.88 | 5.13 | 3.05 | 35.0 |
| Piotrowska, before | 0.95 | 2.13 | 3.78 | 3.00 | 32.3 |
| Piotrowska, after  | 0.95 | 2.61 | 6.71 | 4.45 | 73.0 |

What this shows:

1. **This work is unchanged, bit for bit.** All 108 grid runs and all 27 loss
   runs are identical to the stored ones (column 19 dropped). Our model does
   not use `rs.m_deliveryRate`; `TcpBbrV3::ReadAck` (tcp-bbr-v3.cc 538-550 at
   294b70884) already computes `ack_elapsed` again from `rs.m_priorTime` on
   every ACK, which is what `piot.diff` does inside `TcpRateLinux`.
2. **Aruuni gets a little closer to Linux**: overall 3.22 -> 2.95 pp, mostly at
   5 ms (0.92 -> 0.34) and 100 ms (5.70 -> 4.74); stalls per run drop from
   59.7 to 35.0.
3. **Piotrowska gets further from Linux**: overall 3.04 -> 3.60 pp. It is
   closer at 25 ms (3.02 -> 2.13) but much further at 100 ms (3.78 -> 6.71),
   and stalls per run rise from 43.7 to 76.3. The 100 ms change is in the deep
   buffers, mean bad-bin % (Linux / before / after):
   50/100/4 0.8 / 3.9 / 16.7, 100/100/4 1.2 / 0.9 / 15.2,
   100/100/2 0.6 / 1.3 / 6.8, 50/100/2 1.3 / 2.3 / 5.6.
4. **The ranking at 100 ms does not change**: both ports stay much closer to
   Linux than this work at 100 ms (4.74 and 6.71 pp vs 16.97 pp), and
   overall (2.95 and 3.60 vs 6.29 pp on their pair sets; 3.05 and 4.45 vs 7.96
   on the common 25).
5. **At 5 and 25 ms this work is not ahead of Aruuni.** (Corrected Jan 1 2027;
   an earlier version of this README said it was as close or closer than
   either port.) On the common 25 configs: at 5 ms Aruuni with the fix is
   closer (0.34 pp vs 0.70), Piotrowska is not (0.95); at 25 ms this work and
   Aruuni are level (0.90 vs 0.89 before, 0.88 after), Piotrowska is further
   (2.13 before, 2.61 after).
6. **The 100 ms ablation configs** (50 and 100 Mbps, 0.1/1/2/4 BDP), from
   these grid runs: Piotrowska 2.27 -> 6.36 pp with the fix, Aruuni
   5.62 -> 5.63.

Runs that did not finish (no done file or CSV shorter than 56 s):

| model | before | after |
|---|---|---|
| this work | 0 | 0 |
| Aruuni | 14 (SIGFPE) | 10 (SIGFPE) |
| Piotrowska | 1 (`ns3out_piotv3_s2/pedro_v3_bw500_rtt100_buf4`) | 0 |

Aruuni's crashes move: before they were spread over 5 and 25 ms configs;
after, all 10 are 5 ms configs at 0.1 or 1 BDP (lists in
`aruuni/by_rtt.txt`). The Aruuni pair set therefore has 26 configs, not 36.

## Results: random loss

Utilization, mean (min-max) of 3 seeds; `loss/loss_table.txt`.

| loss % | 0 | 0.01 | 0.1 | 0.5 | 1 | 2 | 3 | 5 | 10 |
|---|---|---|---|---|---|---|---|---|---|
| Linux BBRv3 | 0.923 | 0.918 | 0.856 | 0.840 | 0.743 | 0.469 | 0.136 | 0.047 | 0.017 |
| this work, before = after | 0.947 | 0.942 | 0.879 | 0.853 | 0.537 | 0.116 | 0.062 | 0.033 | 0.016 |
| Aruuni, before | 0.937 | 0.932 | 0.873 | 0.808 | 0.720 | 0.571 | 0.437 | 0.056 | 0.017 |
| Aruuni, after  | 0.933 | 0.926 | 0.883 | 0.782 | 0.717 | 0.539 | 0.415 | 0.042 | 0.023 |
| Piotrowska, before | 0.956 | 0.955 | 0.945 | 0.934 | 0.939 | 0.936 | 0.872 | 0.764 | 0.460 |
| Piotrowska, after  | 0.955 | 0.955 | 0.954 | 0.950 | 0.918 | 0.906 | 0.798 | 0.733 | 0.485 |

Mean |utilization - Linux| over all 9 rates / over loss >= 1 %:
this work 0.081 / 0.130 (unchanged); Aruuni 0.057 / 0.087 -> 0.054 / 0.077;
Piotrowska 0.312 / 0.512 -> 0.301 / 0.486. The fix barely moves the loss
results: Piotrowska still keeps 0.73-0.92 of the link at 2-5 % loss where
Linux falls to 0.05-0.47. No loss run failed, before or after.

## Exact commands

On the local machine (clean branch checkout at `/home/GB/ns-3-clean`):

```
git -C /home/GB/ns-3-clean archive --format=tar.gz --prefix=ns3ratefix/ -o ns3ratefix-src.tgz 294b70884
tar -C step3-other-ports/harness -czf harness.tgz bbrv3-compare
# copy both, kit/ and step6-upstream/rate-sample-repro/piot.diff (as /tmp/piot.diff) to the VM
```

On the VM (as user GB; `./ns3` refuses root):

```
mkdir ns3rf && tar -xzf ns3ratefix-src.tgz -C ns3rf --strip-components=1
tar -xzf harness.tgz -C ns3rf/scratch
cd ns3rf
./ns3 configure --build-profile=optimized \
  --enable-modules=internet,point-to-point,applications,traffic-control,flow-monitor \
  --disable-examples --disable-tests --disable-python
./ns3 build bbrv3-compare
cd ..
# control, before patching (one per model); compare with control/control_check.txt
kit/control.sh bbr ns3rf ctl_bbr
kit/control.sh aruuni ns3rf ctl_aruuni
kit/control.sh piot ns3rf ctl_piot
# rate-fix runs (applies /tmp/piot.diff, rebuilds, runs grids then loss sweeps)
NS3=$PWD/ns3rf O=$PWD/rf/out DIFF=/tmp/piot.diff kit/ratefix.sh "bbr aruuni" "bbr aruuni piot"   # VM a
NS3=$PWD/ns3rf O=$PWD/rf/out DIFF=/tmp/piot.diff kit/ratefix.sh "piot" ""                        # VM b
```

Light grid configs run 3 at a time, the 500 Mbps/100 ms/1 BDP config alone
(memory). Piotrowska runs set
`NS_ATTRIBUTE_DEFAULT="ns3::TcpBbrPiot::BBRVariant=BBR V3"`.

Scoring (local; grids copied to `linux-lab/results/`):

```
cd step3-other-ports/ratefix
python3 ratefix_fidelity.py bbr bbr_before bbr_after
python3 ratefix_fidelity.py aruuni aruuni_before aruuni_after
python3 ratefix_fidelity.py piot piot_before piot_after
python3 ratefix_fidelity.py all6 bbr_before bbr_after aruuni_before aruuni_after piot_before piot_after
python3 ratefix_loss.py loss loss/loss_table.txt
```

Bit-identity check of this work's runs (prints nothing different):

```
zcat ns3out_rf_bbr_s1/CFG/run.csv.gz | cut -d, -f1-18,20- | md5sum
zcat ns3out_cleanp_s1/CFG/run.csv.gz | cut -d, -f1-18,20- | md5sum   # s2, s3: ns3out_clean_s2/3
```

## Files

- `kit/`: `control.sh`, `ratefix.sh`, the two matrix runners (same as
  `harness/`), the grid matrices (`*-light.txt`, `*-heavy.txt`).
- `control/control_check.txt`: the 24 control checksums, all matching.
- `bbr/`, `aruuni/`, `piot/`, `all6/`: scorer output (`fidelity_scores.csv`,
  `fidelity_percfg.csv`, `by_rtt.txt`).
- `loss/`: raw loss runs after the fix (`loss_{bbr,aruuni,piot}/step4-loss_s*/`),
  their matrices, and `loss_table.txt`.
- `logs/`: build logs, patched `tcp-rate-ops.cc` checksums, per-seed run logs.
