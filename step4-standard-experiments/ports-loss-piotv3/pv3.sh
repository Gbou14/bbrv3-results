#!/bin/bash
# Piotrowska's port with BBRVariant = "BBR V3" (its default is BBR v1, which the
# step-3/4 runs used by mistake). Loss sweep (seeds 1-3), then the 36-config
# grid (seeds 1-3, ns3out_piotv3_s*), then the loss sweep with its
# integer-division constants fixed (fixc binary).
export NS_ATTRIBUTE_DEFAULT="ns3::TcpBbrPiot::BBRVariant=BBR V3"
cd /root/lab || exit 1
: > pv3loss.txt
for l in 0 0.01 0.1 0.5 1 2 3 5 10; do echo "loss_piot_l$l piot:1 100 25 1 $l 0 30" >> pv3loss.txt; done
for s in 1 2 3; do
  OUT=/root/lab/pv3loss/step4-loss_s$s RUN=$s NETEM=0 GAINS=ietf ./run_step4_matrix.sh pv3loss.txt 4 > /root/lab/pv3loss_s$s.log 2>&1
done
echo PV3LOSSDONE
for s in 1 2 3; do
  for spec in "piot-light.txt 3" "piot-heavy.txt 1"; do
    read -r m p <<< "$spec"
    OUT=/root/lab/ns3out_piotv3_s$s RUN=$s NETEM=1 GAINS=ietf ./run_compare_matrix.sh "$m" "$p"
  done
done
echo PV3GRIDDONE
for s in 1 2 3; do
  OUT=/root/lab/pv3fixcloss/step4-loss_s$s RUN=$s NETEM=0 GAINS=ietf ./run_fixc_matrix.sh pv3loss.txt 4 > /root/lab/pv3fixcloss_s$s.log 2>&1
done
echo PV3ALLDONE
