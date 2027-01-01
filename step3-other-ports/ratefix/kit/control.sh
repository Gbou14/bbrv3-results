#!/bin/bash
# control.sh MODEL NS3_TREE OUT: rerun 3 grid configs (seeds 1, 2) and 2 loss
# points (seed 1) for one model; print checksums of run.csv without the
# wall-clock column (19), for comparison with the stored runs.
set -u
M=$1; export NS3=$(realpath "$2"); OUT=$(realpath -m "$3"); K=$(dirname "$(realpath "$0")")
[ "$M" = piot ] && export NS_ATTRIBUTE_DEFAULT="ns3::TcpBbrPiot::BBRVariant=BBR V3"
mkdir -p "$OUT"
grep -E "bw50_rtt5_buf1 |bw100_rtt25_buf2 |bw50_rtt100_buf0.1 " "$K/$M-light.txt" > "$OUT/grid.txt"
for s in 1 2; do
    OUT=$OUT/grid_s$s RUN=$s NETEM=1 GAINS=ietf "$K/run_compare_matrix.sh" "$OUT/grid.txt" 3 > "$OUT/grid_s$s.log" 2>&1
done
case $M in bbr) n=loss_v3 ;; *) n=loss_$M ;; esac
: > "$OUT/loss.txt"
for l in 1 2; do echo "${n}_l$l $M:1 100 25 1 $l 0 30" >> "$OUT/loss.txt"; done
if [ "$M" = aruuni ]; then
    OUT=$OUT/loss_s1 RUN=1 NETEM=0 GAINS=ietf "$K/run_compare_matrix.sh" "$OUT/loss.txt" 2 > "$OUT/loss_s1.log" 2>&1
else
    OUT=$OUT/loss_s1 RUN=1 NETEM=0 GAINS=ietf "$K/run_step4_matrix.sh" "$OUT/loss.txt" 2 > "$OUT/loss_s1.log" 2>&1
fi
for f in "$OUT"/*/*/run.csv.gz; do
    echo "$(zcat "$f" | cut -d, -f1-18,20- | md5sum | cut -c1-32) ${f#$OUT/}"
done
