#!/bin/bash
cd ~/ns3clean-coretest && python3 /tmp/addlog2.py ~/ns3clean-coretest && ./ns3 build bbrv3-clean-harness -j2 > /tmp/b3.log 2>&1 || { grep -m3 error /tmp/b3.log; exit 1; }
B=build/scratch/ns3-dev-bbrv3-clean-harness-debug
for v in noA both; do
  env=""; [ $v = noA ] && env="NOFIXA=1"
  for s in 1 2 3 4 5 6 7 8 9 10; do
    env $env NS_LOG="TcpBbrV3=level_logic|prefix_time" $B --nFlows=1 --accessDelay=0.250ms --bottleneckDelay=12.000ms --accessRate=10Gbps --bottleneckRate=100Mbps --bottleneckQueuePackets=206 --startTime=0 --stopTime=0.5 --duration=0.5s --randomizeStreams=1 --sockBufBytes=1868000 --lossRate=0.02 --ns3::TcpSocketBase::MinRto=200ms --ccAlgo=ns3::TcpBbrV3 --RngRun=$s --outFile=/tmp/sx/d.csv 2>&1 | grep -E "RXDROP|LOSTREP|Startup ->" > /tmp/sx/dc_${v}_s$s.log
  done
done
echo DCDONE
