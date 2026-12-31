# Clean BBRv3 port: results for the paper (steps 1-6)

Port: `TcpBbrV3`, branch `bbrv3-clean` of Gbou14/ns-3-dev-bbrv3 (worktree
/home/GB/ns-3-clean), draft-ietf-ccwg-bbr-07, no ns-3 core changes.
Runs on gavin-bbrv3-a / gavin-bbrv3-b (results in /root/lab there).

| Step | Folder | Status (Dec 31 2026) |
|---|---|---|
| 1 Conformance | step1-conformance | done: rules 15/15, unit 3/3, Appendix A 22/22; 30/30 seeds pass; draft issue #3 hits 28 of 58 ProbeBW_UP loss exits |
| 2 Linux grid | step2-linux-grid | done: 6.3 pp from Linux over all 36 configs; within kernel noise at 5/25 ms, whole gap at 100 ms |
| 3 Other ports | step3-other-ports | done: closest at 5/25 ms; Aruuni closer at 100 ms but crashes in 13% of runs; Piotrowska (BBR V3 mode, rescored) 3.0 pp overall and closest at 100 ms (3.78), because its loss response is disabled (integer-division constants); worst at 25 ms; both cap at 2.147 Gbps; CPU cost: ours = Aruuni, Piotrowska 2.8x; ours crashed 1/108 (fixed) |
| 4 Standard experiments | step4-standard-experiments | ns-3 done (252 runs): shallow-buffer loss, queue, n-flows, coexistence, RTT fairness match the literature; kernel comparison done: coexistence and shallow-buffer loss match the kernel; kernel also collapses under random loss, but ns-3 collapses earlier (2%: 0.12 vs 0.47) |
| 5 Core-fix ablation | step5-core-fixes | done (corrected patch): core fixes cut distance 6.29 -> 4.07 pp (36 cfg) and the 100 ms gap 16.97 -> 10.13 pp (Aruuni 5.70); random-loss sweep now tracks the kernel (2%: 0.40 vs 0.47, 3%: 0.135 vs 0.136); Startup exit 0.281 s vs kernel 0.289 s |
| 6 Upstream readiness | step6-upstream | clang-format clean, Sphinx section, example, release note; -Werror build of all modules with 0 warnings; test.py 824/824 pass. Left: fork-only README section, dev env vars, full Sphinx build |

**Model version used by the runs (checked Dec 31).** The step 2-5 runs used
VM trees built before the Dec 30 undo fix. That fix changes no grid run:
nothing outside the tests calls HandleSpuriousLossDetection(), and seed 1 of
the light grid rebuilt with it is byte-identical (apart from the wall-clock
column). The Dec 31 zero-pacing-rate fix only changes runs that crashed (1 of
324 clean-port grid runs: 100/5/1 seed 1, the config the scores were
missing). Confirmed: seed 1 rerun with it (cleanfix2) is byte-identical in
the other 34 light runs, and the step 2 and 5 scores now cover all 36 configs.

Reruns finished Dec 31 night and are scored: Piotrowska in BBR V3 mode
(step 3 grid, step 4 `ports-loss-piotv3/` and `ports-loss-piotv3-fixc/`) and
step 5 with the corrected Fix B (grid `cleancore2`, sweep `lossab_core2`).
The faulty-patch and BBRv1-mode numbers are kept in the READMEs only for the
record, marked as such (see FIX-LOG, Dec 31).
