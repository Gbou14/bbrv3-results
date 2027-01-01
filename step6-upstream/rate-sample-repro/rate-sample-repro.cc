/*
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Minimal reproduction of delivery-rate overestimates in stock TcpRateLinux.
 *
 * Two nodes, one point-to-point link (default 200 kbps), one bulk-send flow
 * with stock TcpBbr, 1448-byte segments, default delayed ACKs, no injected
 * loss. The sender uses a thin TcpBbr subclass whose only change is to log
 * the rate sample that TcpSocketBase passes to CongControl(), i.e. the value
 * GenerateSample() returned for that ACK, together with BBR's bandwidth
 * estimate after the call. No ns-3 source file is modified.
 *
 * Output (stdout): one CSV line per CongControl() call, plus summary lines
 * starting with '#'.
 */

#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/traffic-control-module.h"

#include <iomanip>
#include <iostream>

using namespace ns3;

/**
 * TcpBbr declares this class a friend (for its unit tests). Defining it here
 * gives the logger read access to m_maxBwFilter without changing ns-3. The
 * test library that holds the real class is not linked into this program.
 */
class TcpBbrCheckGainValuesTest
{
  public:
    /**
     * @param bbr The BBR instance.
     * @return Its current bottleneck-bandwidth estimate.
     */
    static DataRate MaxBw(const TcpBbr& bbr)
    {
        return bbr.m_maxBwFilter.GetBest();
    }

    /**
     * @param bbr The BBR instance.
     * @return Its current state.
     */
    static int State(const TcpBbr& bbr)
    {
        return static_cast<int>(bbr.m_state);
    }
};

namespace ns3
{

/**
 * Stock TcpBbr that prints every rate sample it receives.
 */
class TcpBbrSampleLogger : public TcpBbr
{
  public:
    /**
     * @return The object TypeId.
     */
    static TypeId GetTypeId()
    {
        static TypeId tid = TypeId("ns3::TcpBbrSampleLogger")
                                .SetParent<TcpBbr>()
                                .SetGroupName("Internet")
                                .AddConstructor<TcpBbrSampleLogger>();
        return tid;
    }

    TcpBbrSampleLogger() = default;

    /**
     * Copy constructor, used by Fork().
     *
     * @param sock The object to copy.
     */
    TcpBbrSampleLogger(const TcpBbrSampleLogger& sock) = default;

    Ptr<TcpCongestionOps> Fork() override
    {
        return CopyObject<TcpBbrSampleLogger>(this);
    }

    void CongControl(Ptr<TcpSocketState> tcb,
                     const TcpRateOps::TcpRateConnection& rc,
                     const TcpRateOps::TcpRateSample& rs) override
    {
        // Copy first: rs refers to the rate object's live sample.
        TcpRateOps::TcpRateSample s = rs;
        TcpBbr::CongControl(tcb, rc, rs);
        bool valid = s.m_delivered >= 0 && !s.m_interval.IsZero();
        double calc = valid ? s.m_delivered * 8.0 / s.m_interval.GetSeconds() : 0.0;
        std::cout << std::fixed << std::setprecision(6) << Simulator::Now().GetSeconds() << ","
                  << rc.m_delivered << "," << s.m_delivered << "," << s.m_priorDelivered << ","
                  << s.m_sendElapsed.GetSeconds() << "," << s.m_ackElapsed.GetSeconds() << ","
                  << s.m_interval.GetSeconds() << "," << valid << ","
                  << std::setprecision(1) << s.m_deliveryRate.GetBitRate() << "," << calc << ","
                  << s.m_isAppLimited << "," << s.m_ackedSacked << "," << s.m_bytesLoss << ","
                  << TcpBbrCheckGainValuesTest::MaxBw(*this).GetBitRate() << ","
                  << TcpBbrCheckGainValuesTest::State(*this) << std::setprecision(6) << ","
                  << tcb->m_minRtt.GetSeconds() << "\n";
    }
};

NS_OBJECT_ENSURE_REGISTERED(TcpBbrSampleLogger);

} // namespace ns3

static uint64_t g_drops = 0; //!< Packets dropped anywhere on the path

/**
 * Count a dropped packet.
 *
 * @param p The packet.
 */
static void
CountDrop(Ptr<const Packet> p)
{
    ++g_drops;
}

/**
 * Count a packet dropped by a queue disc.
 *
 * @param item The dropped item.
 */
static void
CountQdDrop(Ptr<const QueueDiscItem> item)
{
    ++g_drops;
}

int
main(int argc, char* argv[])
{
    std::string rate = "200kbps";
    Time delay = MilliSeconds(25);
    Time duration = Seconds(60);
    uint32_t queuePackets = 1000;

    CommandLine cmd(__FILE__);
    cmd.AddValue("rate", "Link rate", rate);
    cmd.AddValue("delay", "One-way link delay", delay);
    cmd.AddValue("duration", "Simulated time", duration);
    cmd.AddValue("queue", "Device and queue disc limit, in packets", queuePackets);
    cmd.Parse(argc, argv);

    // Stock TcpBbr everywhere; the sender's node gets the logging subclass
    // below, so only the sender's samples are printed.
    Config::SetDefault("ns3::TcpL4Protocol::SocketType", TypeIdValue(TcpBbr::GetTypeId()));
    Config::SetDefault("ns3::TcpSocket::SegmentSize", UintegerValue(1448));
    Config::SetDefault("ns3::TcpSocket::SndBufSize", UintegerValue(1 << 22));
    Config::SetDefault("ns3::TcpSocket::RcvBufSize", UintegerValue(1 << 22));

    NodeContainer nodes;
    nodes.Create(2);

    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue(rate));
    p2p.SetChannelAttribute("Delay", TimeValue(delay));
    p2p.SetQueue("ns3::DropTailQueue",
                 "MaxSize",
                 QueueSizeValue(QueueSize(QueueSizeUnit::PACKETS, queuePackets)));
    NetDeviceContainer devices = p2p.Install(nodes);

    InternetStackHelper internet;
    internet.Install(nodes);
    nodes.Get(0)->GetObject<TcpL4Protocol>()->SetAttribute(
        "SocketType",
        TypeIdValue(TcpBbrSampleLogger::GetTypeId()));

    // A plain FIFO instead of the default FqCoDel, so no AQM drops.
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::FifoQueueDisc",
                         "MaxSize",
                         QueueSizeValue(QueueSize(QueueSizeUnit::PACKETS, queuePackets)));
    QueueDiscContainer qdiscs = tch.Install(devices);

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer ifaces = address.Assign(devices);

    for (uint32_t i = 0; i < 2; ++i)
    {
        devices.Get(i)->TraceConnectWithoutContext("MacTxDrop", MakeCallback(&CountDrop));
        devices.Get(i)->TraceConnectWithoutContext("PhyTxDrop", MakeCallback(&CountDrop));
        devices.Get(i)->TraceConnectWithoutContext("PhyRxDrop", MakeCallback(&CountDrop));
        qdiscs.Get(i)->TraceConnectWithoutContext("Drop", MakeCallback(&CountQdDrop));
    }

    uint16_t port = 5000;
    BulkSendHelper source("ns3::TcpSocketFactory", InetSocketAddress(ifaces.GetAddress(1), port));
    source.SetAttribute("MaxBytes", UintegerValue(0));
    source.SetAttribute("SendSize", UintegerValue(1448));
    ApplicationContainer srcApp = source.Install(nodes.Get(0));
    srcApp.Start(Seconds(0.1));
    srcApp.Stop(duration);

    PacketSinkHelper sink("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port));
    ApplicationContainer sinkApp = sink.Install(nodes.Get(1));
    sinkApp.Start(Seconds(0));

    // Wire bytes per full segment: 1448 payload + 32 TCP (with timestamps)
    // + 20 IPv4 + 2 PPP.
    double linkBps = DataRate(rate).GetBitRate();
    double payloadBps = linkBps * 1448.0 / 1502.0;
    std::cout << "# rate=" << rate << " delay=" << delay.As(Time::MS)
              << " duration=" << duration.As(Time::S) << " link_bps=" << linkBps
              << " payload_bps=" << std::setprecision(1) << std::fixed << payloadBps << "\n";
    std::cout << "t,total_delivered,delivered,prior_delivered,send_elapsed,ack_elapsed,"
                 "interval,valid,delivery_rate,calc_rate,app_limited,acked_sacked,lost,"
                 "bbr_max_bw,bbr_state,min_rtt\n";

    Simulator::Stop(duration);
    Simulator::Run();

    uint64_t rx = DynamicCast<PacketSink>(sinkApp.Get(0))->GetTotalRx();
    std::cout << "# drops=" << g_drops << " sink_rx_bytes=" << rx << " goodput_bps="
              << rx * 8.0 / (duration - Seconds(0.1)).GetSeconds() << "\n";
    Simulator::Destroy();
    return 0;
}
