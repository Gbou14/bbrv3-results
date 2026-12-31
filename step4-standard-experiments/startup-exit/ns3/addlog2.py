# Temporary: log random-loss drops at the receiver (harness) and every lost-bytes report (port).
import sys
root = sys.argv[1]
h = root + "/scratch/bbrv3-clean-harness.cc"
s = open(h).read()
if "RXDROP" not in s:
    old = """            receivers.Get(i)->GetDevice(1)->SetAttribute("ReceiveErrorModel", PointerValue(em));"""
    assert s.count(old) == 1
    s = s.replace(old, old + """
            receivers.Get(i)->GetDevice(1)->TraceConnectWithoutContext(
                "PhyRxDrop",
                MakeCallback(+[](Ptr<const Packet> p) {
                    std::cerr << "RXDROP " << Simulator::Now().GetSeconds() << " " << p->GetSize()
                              << std::endl;
                }));""")
    open(h, "w").write(s)
p = root + "/src/internet/model/tcp-bbr-v3.cc"
s = open(p).read()
if "LOSTREP" not in s:
    old = """    TxSnapshot p = LookupTxSnapshot(m_rsPriorDelivered);
    if (rs.m_bytesLoss > 0)
    {"""
    assert s.count(old) == 1
    s = s.replace(old, old + """
        NS_LOG_LOGIC("LOSTREP " << rs.m_bytesLoss << " state " << BbrStateName[m_state]
                                << " inRecovery " << m_inLossRecovery << " lossRoundStart "
                                << m_lossRoundStart << " events " << m_lossEventsInRound);""")
    open(p, "w").write(s)
print("ok")
