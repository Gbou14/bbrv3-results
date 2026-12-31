#!/bin/bash
# Startup exit at 2% loss with core fixes A/B gated by env (NOFIXA/NOFIXB), 20 seeds.
cd ~/ns3clean-coretest && python3 /tmp/gate.py ~/ns3clean-coretest && ./ns3 build bbrv3-clean-harness -j2 > /tmp/ablbuild.log 2>&1 || { grep -m5 error /tmp/ablbuild.log; exit 1; }
B=build/scratch/ns3-dev-bbrv3-clean-harness-debug
ARGS='--nFlows=1 --accessDelay=0.250ms --bottleneckDelay=12.000ms --accessRate=10Gbps --bottleneckRate=100Mbps --bottleneckQueuePackets=206 --startTime=0 --stopTime=1 --duration=1s --randomizeStreams=1 --sockBufBytes=1868000 --lossRate=0.02 --ns3::TcpSocketBase::MinRto=200ms --ccAlgo=ns3::TcpBbrV3'
mkdir -p /tmp/sx
for v in both noA noB none; do
  env=""; [ $v = noA ] && env="NOFIXA=1"; [ $v = noB ] && env="NOFIXB=1"; [ $v = none ] && env="NOFIXA=1 NOFIXB=1"
  for s in $(seq 1 20); do
    env $env NS_LOG="TcpBbrV3=level_logic|prefix_time" $B $ARGS --RngRun=$s --outFile=/tmp/sx/abl.csv 2>&1 | grep SXLOG > /tmp/sx/abl_${v}_s$s.log
    tail -1 /tmp/sx/abl_${v}_s$s.log | awk -v v=$v -v s=$s '{gsub(/[+s]/,"",$1); bdp=$12/1e6*25000/12000; il=$14/1448; printf "%s %d t=%.3f exit_ihi_pkts=%d lost=%d tx=%d\n", v, s, $1, (bdp>il?bdp:il), $6/1448, $8/1448}'
  done
done
echo ABLDONE
