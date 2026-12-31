#!/bin/bash
# Run a matrix of nsperf tests on this VM and reduce each pcap to CSV.
#
# Usage (as root):  [OUT=dir] ./run_matrix.sh <matrix file>
#
# Results go to OUT (default /root/lab/out); each run also records its wall time.
# BBRTRACE=1 (default) also records the senders' BBR internal state with a
# bpftrace kprobe on bbr_main (bbrtrace.bt: at most every 1 ms per flow and at
# every mode/phase change) into bbr.csv.gz.
#
# Each non-comment line of the matrix file is:
#   name  cc  bw_mbps  rtt_ms  buf_bdp  loss_pct  interval_s  dur_s
# for example:
#   v3_bw100_rtt100_buf2  bbr:1,bbr:1  100  100  2  0  12  45
#
# Runs use a private copy of nsperf in /root/lab/nsperf, so /root/nsperf/out is
# never touched. A run whose output folder already has a "done" marker is
# skipped, so the script can be restarted after an interruption.
set -u
LAB=/root/lab
OUT=${OUT:-$LAB/out}
BBRTRACE=${BBRTRACE:-1}
MATRIX=$(readlink -f "${1:?matrix file}")

if [ ! -d "$LAB/nsperf" ]; then
    mkdir -p "$LAB"
    cp -a /root/nsperf "$LAB/nsperf"
    rm -rf "$LAB/nsperf/out" "$LAB/nsperf/graphs"
fi
cd "$LAB/nsperf" || exit 1

# Same socket-buffer limits as nsperf's run_tests.sh.
MEM=$((512 * 1024 * 1024))
sysctl -q -w net.core.rmem_max=$MEM net.ipv4.tcp_rmem="4096 131072 $MEM"
sysctl -q -w net.core.wmem_max=$MEM net.ipv4.tcp_wmem="4096 16384 $MEM"

# Sample the bottleneck qdisc (netem on crt.r) and the sender's TCP counters
# every 0.5 s for as long as the test namespaces exist.
poll_stats() {
    local out=$1
    for _ in $(seq 600); do
        ip netns list | grep -qw crt && break
        sleep 0.1
    done
    while ip netns list | grep -qw crt; do
        {
            echo "# $(date +%s.%N)"
            ip netns exec crt tc -s qdisc show dev crt.r 2>/dev/null
            ip netns exec srv nstat -asz TcpOutSegs TcpRetransSegs TcpExtTCPLostRetransmit 2>/dev/null
        } >> "$out/stats.log"
        sleep 0.5
    done
}

while read -r name cc bw rtt bdp loss interval dur _; do
    [[ -z "${name:-}" || "$name" == \#* ]] && continue
    out=$OUT/$name
    [ -f "$out/done" ] && continue
    rm -rf "$out"
    mkdir -p "$out"
    # Buffer in packets, computed exactly as run_tests.sh's get_buf_pkts().
    buf=$(awk -v bw="$bw" -v rtt="$rtt" -v b="$bdp" \
        'BEGIN { print int(bw * 1000 * 1000 * rtt / 1000.0 / (1514 * 8) * b) }')
    echo "name=$name cc=$cc bw=$bw rtt=$rtt buf_bdp=$bdp buf_pkts=$buf loss=$loss interval=$interval dur=$dur" \
        > "$out/params.txt"
    echo "[$(date +%T)] start $name"
    t0=$SECONDS
    poll_stats "$out" &
    poller=$!
    tracer=""
    if [ "$BBRTRACE" = 1 ]; then
        bpftrace -B line "$LAB/bbrack.bt" > "$out/bbr.csv" 2> "$out/bbrtrace.err" &
        tracer=$!
        # bpftrace compiles the kernel headers first; start the test once it is attached.
        for _ in $(seq 120); do
            grep -q '^t_ns' "$out/bbr.csv" 2>/dev/null && break
            sleep 0.5
        done
    fi
    cc=$cc bw=$bw rtt=$rtt buf=$buf qdisc='' loss=$loss dur=$dur cmd='' \
        outdir="$out/" interval=$interval pcap=128 \
        ./nsperf.py stream > "$out/nsperf.out.txt" 2>&1
    wait $poller
    if [ -n "$tracer" ]; then
        kill -INT $tracer
        wait $tracer
        gzip -f "$out/bbr.csv"
    fi
    python3 -I "$LAB/pcap2csv.py" "$out" > "$out/pcap2csv.log" 2>&1
    echo "wall_s=$((SECONDS - t0))" > "$out/wall.txt"
    touch "$out/done"
    echo "[$(date +%T)] done  $name: $(tail -1 "$out/pcap2csv.log")"
done < "$MATRIX"
echo "MATRIX DONE $(basename "$MATRIX")"
