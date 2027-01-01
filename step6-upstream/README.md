# Step 6: upstream readiness of the clean port

Tree: gavin-bbrv3-a ~/ns3clean (branch bbrv3-clean plus the uncommitted Dec 30
work). Script: `step6.sh`.

| Check | Result (Dec 30 2026) | Evidence |
|---|---|---|
| clang-format (utils/check-style-clang-format.py, clang-format 20) | clean, all BBRv3 files + example | run locally |
| No non-ASCII in code/comments | clean | check-style encoding pass |
| Build with examples + tests + `--enable-werror` (debug) | **pass, 0 warnings in the whole tree** (first attempt failed on an unused variable in the new rules test; fixed) | configure.log, build.log |
| Example `examples/tcp/tcp-bbr-v3-example.cc` | runs; 2 flows, state transitions and goodput printed | example.txt |
| Sphinx section in `src/internet/doc/tcp.rst` | added: BBRv3 subsection (model, how to enable, approximations, example, tests) + 3 Validation entries; the new subsection builds with Sphinx 9.1 with no warnings (standalone build of the section) | branch diff |
| RELEASE_NOTES.md | entry under New user-visible features | branch diff |
| `./test.py --jobs 2`, 13-module tree (internet + dependencies: antenna, applications, bridge, core, flow-monitor, mobility, network, point-to-point(-layout), stats, test, traffic-control) | **234/234 pass**, 0 crashes; includes tcp-bbr-test, tcp-bbr-v3, tcp-bbr-v3-rules, tcp-bbr-v3-appendix-a | testpy.log |
| All-modules build (examples + tests + `--enable-werror`) + `./test.py --jobs 4`, fresh copy ~/ns3clean-full | **build pass; 824/824 pass** (0 skipped, 0 failed, 0 crashed); all four BBR suites included | testpy-full.log (`step6full.sh`) |

Rerun after the Dec 31 zero-pacing-rate fix (13-module tree, files synced
with fresh timestamps, 36 objects rebuilt, `--enable-werror`): build pass,
0 warnings; `./test.py --jobs 4` **234/234 pass** (rules suite now 15
cases). Log: testpy-dec31.log. The all-modules run above predates this fix;
the fix touches only tcp-bbr-v3.cc and the rules test, both covered here.

Before an upstream merge request:
- Remove the fork-only README section on the branch.
- Decide on the dev-only env vars in the topology test
  (`NS3_BBRV3_CASE`, `NS3_BBRV3_RUN`): keep as documented test options or
  remove.
- Full `./ns3 docs sphinx` of the internet module docs not yet run (only the new section was built).

## Rate-sample reproduction (Jan 1 2027)

`rate-sample-repro/`: minimal reproduction of the stock `TcpRateLinux`
delivery-rate overestimate on unmodified ns-3 (`7db999bf9`), with stock
`TcpBbr` at 200 kbps: up to 1.50x the link's payload rate, and `max_bw` held
1.33-1.50x above the link. The per-ACK reset alone removes it. The same
folder has `piotrowska-copy-check.md` (our Piotrowska copy vs her branch).
