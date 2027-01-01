#!/usr/bin/env bash
# Rerun the 100 ms ablation and check it against the stored CSVs.
#
# Usage: run_ablation.sh NS3_TREE OUT_DIR
#   NS3_TREE  stock ns-3 tree of branch bbrv3-clean (294b70884) with
#             ../harness/bbrv3-compare copied to scratch/bbrv3-compare and
#             configured as for the step-3 grids:
#               ./ns3 configure --build-profile=optimized \
#                 --enable-modules=internet,point-to-point,applications,traffic-control,flow-monitor \
#                 --disable-examples --disable-tests --disable-python
#   OUT_DIR   where the runs and results go
#   JOBS      (env) parallel runs, default 3
#
# Runs the 8 configs at 100 ms (50 and 100 Mbps; 0.1/1/2/4 BDP), seeds 1-3:
#   asis    Piotrowska, BBR V3 mode, as published (stock tree)
#   same    this work, per_ack_test.diff applied but switched off (control)
#   perack  this work, per-ACK too-high test (BBR_ACK_CHECK set)
#   fixc    Piotrowska, BBR V3 mode, piotrowska_constants.diff applied
# The two diffs are applied to the tree, built, and reverted at the end (the
# tree is left with stock sources; rebuild it before other use).
# Writes OUT_DIR/ablation_results.csv (kind,config,run,bad_ac,st_ac) and
# compares every row with ablation_peracktest_100ms.csv and
# ablation_constants_100ms.csv. Exit status 0 only if all 96 rows match.
set -euo pipefail
tree=$(realpath "$1")
out=$(realpath -m "$2")
here=$(dirname "$(realpath "$0")")
runner=$here/../harness/run_compare_matrix.sh
jobs=${JOBS:-3}
mkdir -p "$out"
export NS3=$tree

matrix() { # $1 = cc name
    for bw in 50 100; do
        for b in 0.1 1 2 4; do
            echo "pedro_v3_bw${bw}_rtt100_buf$b  $1:1,$1:1  $bw  100  $b  0  12  45"
        done
    done
}
matrix bbr > "$out/bbr.txt"
matrix piot > "$out/piot.txt"

run_kind() { # $1 = kind, $2 = matrix
    for s in 1 2 3; do
        OUT=$out/$1_s$s RUN=$s NETEM=1 GAINS=ietf bash "$runner" "$2" "$jobs" > "$out/$1_s$s.log" 2>&1
    done
}

build() {
    (cd "$tree" && ./ns3 build bbrv3-compare) > "$out/build-$1.log" 2>&1
}

revert() {
    patch -d "$tree/src/internet/model" -p1 -R --no-backup-if-mismatch -s < "$here/per_ack_test.diff" || true
    patch -d "$tree/scratch/bbrv3-compare" -p1 -R --no-backup-if-mismatch -s < "$here/piotrowska_constants.diff" || true
}

build stock
NS_ATTRIBUTE_DEFAULT="ns3::TcpBbrPiot::BBRVariant=BBR V3" run_kind asis "$out/piot.txt"

patch -d "$tree/src/internet/model" -p1 --no-backup-if-mismatch -s < "$here/per_ack_test.diff"
patch -d "$tree/scratch/bbrv3-compare" -p1 --no-backup-if-mismatch -s < "$here/piotrowska_constants.diff"
trap revert EXIT
build patched
run_kind same "$out/bbr.txt"
BBR_ACK_CHECK=1 run_kind perack "$out/bbr.txt"
NS_ATTRIBUTE_DEFAULT="ns3::TcpBbrPiot::BBRVariant=BBR V3" run_kind fixc "$out/piot.txt"

python3 - "$out" "$here" <<'EOF'
import csv, os, sys
out, here = sys.argv[1], sys.argv[2]
sys.path.insert(0, here)
import score_run

rows = []
for kind in ("asis", "same", "perack", "fixc"):
    for s in (1, 2, 3):
        for bw in (50, 100):
            for b in ("0.1", "1", "2", "4"):
                d = os.path.join(out, f"{kind}_s{s}", f"pedro_v3_bw{bw}_rtt100_buf{b}")
                r = score_run.score(d)
                rows.append({"kind": kind, "config": f"{bw}/100/{b}", "run": str(s),
                             "bad_ac": "" if r is None else str(round(r[0], 2)),
                             "st_ac": "" if r is None else str(r[1])})
with open(os.path.join(out, "ablation_results.csv"), "w", newline="") as fh:
    w = csv.DictWriter(fh, fieldnames=["kind", "config", "run", "bad_ac", "st_ac"])
    w.writeheader()
    w.writerows(rows)

stored = {}
for f in ("ablation_peracktest_100ms.csv", "ablation_constants_100ms.csv"):
    for r in csv.DictReader(open(os.path.join(here, f))):
        stored[(r["kind"], r["config"], r["run"])] = (float(r["bad_ac"]), int(r["st_ac"]))
ok = 0
for r in rows:
    k = (r["kind"], r["config"], r["run"])
    got = None if r["bad_ac"] == "" else (float(r["bad_ac"]), int(r["st_ac"]))
    want = stored.get(k)
    if got is not None and want is not None and abs(got[0] - want[0]) < 0.005 and got[1] == want[1]:
        ok += 1
    else:
        print("MISMATCH", *k, "got", got, "stored", want)
print(f"{ok} of {len(rows)} rows match the stored CSVs")
sys.exit(0 if ok == len(rows) else 1)
EOF
