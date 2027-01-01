#!/bin/bash
# ratefix.sh "MODELS" LOSS_MODELS: apply piot.diff to ~/ns3rf, rebuild, run the
# 36-config grid (seeds 1-3) for each model in MODELS and the random-loss
# sweep (seeds 1-3) for each model in LOSS_MODELS.
set -u
# As run on the VMs: NS3=/home/GB/ns3rf O=/home/GB/rf/out DIFF=/tmp/piot.diff (the defaults).
K=$(dirname "$(realpath "$0")"); export NS3=${NS3:-/home/GB/ns3rf}; O=${O:-/home/GB/rf/out}; DIFF=${DIFF:-/tmp/piot.diff}
mkdir -p $O
grep -q "m_rateSample.m_ackElapsed = Simulator::Now() - m_rateSample.m_priorTime" $NS3/src/internet/model/tcp-rate-ops.cc ||
    patch -d $NS3 -p1 --no-backup-if-mismatch < "$DIFF"
(cd $NS3 && ./ns3 build bbrv3-compare) > $O/build-ratefix.log 2>&1 || { echo BUILD FAILED; exit 1; }
md5sum $NS3/src/internet/model/tcp-rate-ops.cc > $O/tcp-rate-ops.md5
for m in $1; do
    [ $m = piot ] && export NS_ATTRIBUTE_DEFAULT="ns3::TcpBbrPiot::BBRVariant=BBR V3" || unset NS_ATTRIBUTE_DEFAULT
    for s in 1 2 3; do
        OUT=$O/ns3out_rf_${m}_s$s RUN=$s NETEM=1 GAINS=ietf $K/run_compare_matrix.sh $K/$m-light.txt 3 > $O/grid_${m}_s$s.log 2>&1
        OUT=$O/ns3out_rf_${m}_s$s RUN=$s NETEM=1 GAINS=ietf $K/run_compare_matrix.sh $K/$m-heavy.txt 1 >> $O/grid_${m}_s$s.log 2>&1
    done
done
for m in $2; do
    [ $m = piot ] && export NS_ATTRIBUTE_DEFAULT="ns3::TcpBbrPiot::BBRVariant=BBR V3" || unset NS_ATTRIBUTE_DEFAULT
    case $m in bbr) n=loss_v3; r=run_step4_matrix.sh ;; aruuni) n=loss_aruuni; r=run_compare_matrix.sh ;; piot) n=loss_piot; r=run_step4_matrix.sh ;; esac
    : > $O/loss_$m.txt
    for l in 0 0.01 0.1 0.5 1 2 3 5 10; do echo "${n}_l$l $m:1 100 25 1 $l 0 30" >> $O/loss_$m.txt; done
    for s in 1 2 3; do
        OUT=$O/loss_$m/step4-loss_s$s RUN=$s NETEM=0 GAINS=ietf $K/$r $O/loss_$m.txt 3 > $O/loss_${m}_s$s.log 2>&1
    done
done
echo "RATEFIX DONE $1 / $2"
