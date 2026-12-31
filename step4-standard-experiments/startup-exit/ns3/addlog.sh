#!/bin/bash
# Temporary Startup-exit log in a VM test tree (backup kept as .orig).
f=$1/src/internet/model/tcp-bbr-v3.cc
[ -f $f.orig ] || cp $f $f.orig
python3 - "$f" <<'PY'
import sys
p=sys.argv[1]; s=open(p).read()
old="""    if (m_fullBwReached || !m_lossRoundStart || !InLossRecovery())
    {
        return;
    }
    if (m_lossEventsInRound"""
new="""    if (m_fullBwReached || !m_lossRoundStart || !InLossRecovery())
    {
        return;
    }
    NS_LOG_LOGIC("SXLOG events " << m_lossEventsInRound << " rsLost " << m_rsLost << " rsTxInFlight "
                                 << m_rsTxInFlight << " tooHigh " << IsInflightTooHigh() << " maxbw "
                                 << m_maxBw << " inflightLatest " << m_inflightLatest);
    if (m_lossEventsInRound"""
assert old in s
open(p,"w").write(s.replace(old,new,1))
PY
touch $f
