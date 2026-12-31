# Temporary env gates for the core fixes in a VM test tree (NOFIXA / NOFIXB).
import sys, shutil, os
root = sys.argv[1] + "/src/internet/model/"
def edit(name, pairs):
    p = root + name
    if not os.path.exists(p + ".orig"):
        shutil.copy(p, p + ".orig")
    s = open(p + ".orig").read()
    for old, new in pairs:
        assert s.count(old) == 1, (name, old)
        s = s.replace(old, new)
    open(p, "w").write(s)
edit("tcp-socket-base.cc", [
("""    uint64_t previousLost = m_txBuffer->GetTotalLost();
    m_rateOps->StartSample();""",
"""    static const bool fixA = !std::getenv("NOFIXA");
    static const bool fixB = !std::getenv("NOFIXB");
    uint64_t previousLost = fixB ? m_txBuffer->GetTotalLost() : m_txBuffer->GetLost();
    if (fixA)
    {
        m_rateOps->StartSample();
    }"""),
("""        auto lost = static_cast<uint32_t>(m_txBuffer->GetTotalLost() - previousLost);""",
"""        uint32_t lost;
        if (fixB)
        {
            lost = static_cast<uint32_t>(m_txBuffer->GetTotalLost() - previousLost);
        }
        else
        {
            uint32_t currentLost = m_txBuffer->GetLost();
            lost = (currentLost > previousLost) ? currentLost - previousLost
                                                : previousLost - currentLost;
        }"""),
])
edit("tcp-rate-ops.cc", [
("""    if (m_rateSample.m_priorTime.IsZero() || skb->GetLastSent() > m_rate.m_firstSentTime ||
        (skb->GetLastSent() == m_rate.m_firstSentTime &&
         skbInfo.m_delivered >= m_rateSample.m_priorDelivered))""",
"""    static const bool fixA = !std::getenv("NOFIXA");
    if (fixA ? (m_rateSample.m_priorTime.IsZero() || skb->GetLastSent() > m_rate.m_firstSentTime ||
                (skb->GetLastSent() == m_rate.m_firstSentTime &&
                 skbInfo.m_delivered >= m_rateSample.m_priorDelivered))
             : (m_rateSample.m_priorDelivered == 0 ||
                skbInfo.m_delivered > m_rateSample.m_priorDelivered))"""),
])
print("gated")
