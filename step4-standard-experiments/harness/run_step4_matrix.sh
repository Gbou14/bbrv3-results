#!/bin/bash
# Step-4 variant: like the step-3 runner, but the rtt field may list one RTT
# per flow ("10/50"): the bottleneck delay comes from the smallest RTT and
# each flow's access links add the rest (accessDelay = 0.25 ms + extra / 4,
# on both the sender and receiver side). The buffer is sized in BDPs of the
# first RTT listed.
# Step-3 variant: one binary (scratch/bbrv3-compare/) with the clean port and
# two third-party BBRv3 ports; cc names aruuni (ns3::TcpBbr3) and piot
# (ns3::TcpBbrPiot) in addition to bbr, bbr1, cubic.
# Clean-port variant (Dec 30 2026): runs scratch/bbrv3-clean-harness.cc from
# the stock-ns-3 tree ~/ns3clean-opt (branch bbrv3-clean). No LinuxRto: that
# attribute is a core change the clean branch does not have.
# GAINS=ietf (default): draft-07 constants. GAINS=linux: the three constants
# Linux sets differently (drain 1/2.885, ProbeBW_DOWN 0.91, extra_acked 5 rounds).
#
# Run the same matrix files as run_matrix.sh, but in ns-3 instead of the kernel.
#
# Usage:  [GAINS=linux|ietf] [NETEM=0|1] [LINUXRTO=0|1] [RUN=n] [OUT=dir] [BUILD=optimized|debug] ./run_ns3_matrix.sh <matrix file> [parallel jobs]
#
# GAINS=linux (default) sets the four TcpBbrV3 attributes where Linux and
# draft-ietf-ccwg-bbr-06 differ to the Linux values; GAINS=ietf keeps the
# ns-3 defaults, which follow the draft.
#
# NETEM=1 sizes the bottleneck like nsperf's netem: limit = one-way BDP (1500 B
# packets) + buf packets, counting packets in the delay line as well as in the
# queue. NETEM=0 is a plain FIFO of buf packets.
#
# Each run also writes run.csv.bbr.csv.gz: TcpBbrV3::GetBbrInfo() every 5 ms,
# in the same columns as the Linux bbrpoll.py samples (bbr.csv.gz).
#
# LINUXRTO=1 sets TcpSocketBase::LinuxRto (RTO = SRTT + max(4 RTTVAR, MinRto),
# restarted when the head segment is retransmitted), as the kernel does; builds
# older than Nov 11 2026 do not have the attribute.
#
# EXTRA="--hostJitter=20us --dropLog=1" adds host timing noise and writes
# run.csv.drops.csv.gz (every bottleneck drop, marked if it was a
# retransmission); log.txt always ends with per-flow bottleneck_drops,
# retx_drops and the 15-45 s ACK-size histogram.
#
# EXTRA="..." is appended to every ns-3 command line (e.g. an attribute to
# switch one change off for an ablation).
#
# RUN=n (default 1) is ns-3's RngRun: it changes the random probe timing, the
# way repeating a kernel run does.
#
# Uses the optimized build of scratch/bbrv3-wallclock-probe.cc in ~/ns-3-dev.
# The topology matches nsperf: bottleneck rate bw, base RTT rtt (two 0.25 ms
# access hops each way plus the bottleneck), a FIFO of buf_pkts packets
# computed exactly like run_tests.sh, flow 2 joining after `interval` s, and
# every flow lasting `dur` s. v3 uses the Linux gains, since the comparison is
# against the Linux kernel. Each flow gets its own probe-timing RNG stream,
# as independent Linux flows would.
set -u
NS3=${NS3:-/home/GB/ns3clean-opt}
OUT=${OUT:-/root/lab/ns3out}
BUILD=${BUILD:-optimized}
GAINS=${GAINS:-ietf}
NETEM=${NETEM:-0}
RUN=${RUN:-1}
LINUXRTO=${LINUXRTO:-0}
EXTRA=${EXTRA:-}
BIN=$NS3/build/scratch/bbrv3-compare/ns3-dev-bbrv3-compare-$BUILD
MATRIX=$(readlink -f "${1:?matrix file}")
JOBS=${2:-3}
export LD_LIBRARY_PATH=$NS3/build/lib

# Only one ns-3 matrix at a time: concurrent runners would write into the same
# run folders. The lock is held (inherited) until every child run finishes.
mkdir -p "$OUT"
exec 9> "$OUT/.lock"
flock -n 9 || { echo "another ns-3 matrix is already running"; exit 1; }
LNX="--ns3::TcpBbrV3::DrainPacingGain=0.3466 --ns3::TcpBbrV3::ProbeBwDownPacingGain=0.91 --ns3::TcpBbrV3::ExtraAckedFilterLen=5"
[ "$GAINS" = ietf ] && LNX=""

run_one() {
    local name=$1 cc=$2 bw=$3 rtt=$4 bdp=$5 loss=$6 interval=$7 dur=$8
    local out=$OUT/$name
    [ -f "$out/done" ] && return
    rm -rf "$out"
    mkdir -p "$out"
    local buf algo starts stops n i t rtts rttmin access
    rtts=$rtt
    rtt=${rtts%%/*}
    rttmin=$(echo "$rtts" | tr '/' '\n' | sort -n | head -1)
    buf=$(awk -v bw="$bw" -v rtt="$rtt" -v b="$bdp" \
        'BEGIN { v = int(bw * 1000 * 1000 * rtt / 1000.0 / (1514 * 8) * b); print (v < 1 ? 1 : v) }')
    # cc is nsperf syntax, e.g. bbr:1,bbr:1 or bbr1:2. bbr = v3, bbr1 = v1.
    algo=""
    n=0
    for grp in ${cc//,/ }; do
        local c=${grp%%:*} k=${grp#*:}
        [ "$k" = "$grp" ] && k=1
        for _ in $(seq "$k"); do
            case $c in
            bbr) algo+="ns3::TcpBbrV3," ;;
            bbr1) algo+="ns3::TcpBbr," ;;
            cubic) algo+="ns3::TcpCubic," ;;
            aruuni) algo+="ns3::TcpBbr3," ;;
            piot) algo+="ns3::TcpBbrPiot," ;;
            *) echo "unknown cc $c" > "$out/error"; return ;;
            esac
            n=$((n + 1))
        done
    done
    starts=""
    stops=""
    for i in $(seq 0 $((n - 1))); do
        t=$((i * interval))
        starts+="$t,"
        stops+="$((t + dur)),"
    done
    local total=$(((n - 1) * interval + dur))
    # Socket buffers of 4 BDP + 2 bottleneck buffers (at least 512 KB): larger
    # than any cwnd BBR reaches, but small enough that a flow stops within a few
    # RTTs of its app stopping, as netperf flows do. A huge buffer would keep
    # draining queued data for seconds after the flow is meant to end.
    local sockbuf
    sockbuf=$(awk -v bw="$bw" -v rtt="$rtt" -v q="$buf" \
        'BEGIN { v = int(4 * bw * 1e6 / 8 * rtt / 1000 + 2 * q * 1500); print (v < 524288 ? 524288 : v) }')
    local bdelay
    bdelay=$(awk -v r="$rttmin" 'BEGIN { printf "%.3fms", r / 2.0 - 0.5 }')
    access=""
    for r in $(echo "$rtts" | tr '/' ' '); do
        access+=$(awk -v r="$r" -v m="$rttmin" 'BEGIN { printf "%.3fms", 0.25 + (r - m) / 4.0 }'),
    done
    echo "name=$name cc=$cc bw=$bw rtt=$rtts buf_bdp=$bdp buf_pkts=$buf loss=$loss interval=$interval dur=$dur gains=$GAINS build=$BUILD netem=$NETEM run=$RUN linuxrto=$LINUXRTO extra=$EXTRA" \
        > "$out/params.txt"
    local lossarg=""
    [ "$loss" != "0" ] && lossarg="--lossRate=$(awk -v l="$loss" 'BEGIN { print l / 100.0 }')"
    local netemarg=""
    if [ "$NETEM" = 1 ]; then
        # nsperf.py netem_limit(): int(rate * delay / 8 / 1500) + buf, delay = rtt / 2.
        netemarg="--netemLimit=$(awk -v bw="$bw" -v rtt="$rtt" -v q="$buf" \
            'BEGIN { print int(bw * 1e6 * rtt / 2 / 1000 / 8 / 1500) + q }') --netemDelay=$(awk -v r="$rttmin" 'BEGIN { printf "%.3fms", r / 2.0 }')"
    fi
    local rtoarg=""
    [ "$LINUXRTO" = 1 ] && { echo "LinuxRto is not in the clean tree" > "$out/error"; return; }
    local t0=$SECONDS
    "$BIN" --nFlows=$n --ccAlgo="${algo%,}" \
        --accessDelay="${access%,}" --bottleneckDelay="$bdelay" --accessRate=10Gbps \
        --bottleneckRate="${bw}Mbps" --bottleneckQueuePackets="$buf" \
        --startTime="${starts%,}" --stopTime="${stops%,}" --duration="${total}s" \
        --randomizeStreams=1 --sockBufBytes="$sockbuf" $lossarg --outFile="$out/run.csv" \
        --ns3::TcpSocketBase::MinRto=200ms $LNX $netemarg --RngRun=$RUN --bbrInfoInterval=5ms $rtoarg $EXTRA > "$out/log.txt" 2>&1
    echo "wall_s=$((SECONDS - t0))" >> "$out/log.txt"
    gzip -f "$out/run.csv"
    [ -f "$out/run.csv.bbr.csv" ] && gzip -f "$out/run.csv.bbr.csv"
    [ -f "$out/run.csv.drops.csv" ] && gzip -f "$out/run.csv.drops.csv"
    touch "$out/done"
    echo "[$(date +%T)] done $name $(tail -1 "$out/log.txt")"
}
export -f run_one
export OUT BIN LNX GAINS BUILD NETEM RUN LINUXRTO EXTRA

grep -v '^\s*#' "$MATRIX" | grep -v '^\s*$' |
    xargs -P "$JOBS" -L 1 bash -c 'run_one "$@"' _
echo "NS3 MATRIX DONE $(basename "$MATRIX")"
