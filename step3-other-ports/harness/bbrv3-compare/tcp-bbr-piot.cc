
/*
 * Copyright (c) 2018 NITK Surathkal
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 * Authors: Vivek Jain <jain.vivek.anand@gmail.com>
 *          Viyom Mittal <viyommittal@gmail.com>
 *          Mohit P. Tahiliani <tahiliani@nitk.edu.in>
 *
 * Modifications: Agnieszka Piotrowska <agnieszka.brachman@gmail.com>
 */

#include "tcp-bbr-piot.h"

#include "ns3/log.h"
#include "ns3/tcp-socket-base.h"

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("TcpBbrPiot");
NS_OBJECT_ENSURE_REGISTERED(TcpBbrPiot);

const double TcpBbrPiot::PACING_GAIN_CYCLE[] = {5.0 / 4, 3.0 / 4, 1, 1, 1, 1, 1, 1};
const double TcpBbrPiot::PACING_GAIN_CYCLE_BBR3[] = {5.0 / 4, 0.9, 1, 1};

TypeId
TcpBbrPiot::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::TcpBbrPiot")
            .SetParent<TcpCongestionOps>()
            .AddConstructor<TcpBbrPiot>()
            .SetGroupName("Internet")
            .AddAttribute("Stream",
                          "Random number stream (default is set to 4 to align with Linux results)",
                          UintegerValue(4),
                          MakeUintegerAccessor(&TcpBbrPiot::SetStream),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("HighGain",
                          "Value of high gain",
                          DoubleValue(2.89),
                          MakeDoubleAccessor(&TcpBbrPiot::m_highGain),
                          MakeDoubleChecker<double>())
            .AddAttribute("BwWindowLength",
                          "Length of bandwidth windowed filter",
                          UintegerValue(10),
                          MakeUintegerAccessor(&TcpBbrPiot::m_bandwidthWindowLength),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("RttWindowLength",
                          "Length of RTT windowed filter",
                          TimeValue(Seconds(10)),
                          MakeTimeAccessor(&TcpBbrPiot::m_rtPropFilterLen),
                          MakeTimeChecker())
            .AddAttribute("ProbeRttDuration",
                          "Time to be spent in PROBE_RTT phase",
                          TimeValue(MilliSeconds(200)),
                          MakeTimeAccessor(&TcpBbrPiot::m_probeRttDuration),
                          MakeTimeChecker())
            .AddAttribute("BBRVariant",
                          "Variant of BBR to use",
                          EnumValue(TcpBbrPiot::BBR),
                          MakeEnumAccessor<BbrVar>(&TcpBbrPiot::m_variant),
                          MakeEnumChecker(BbrVar::BBR, "BBR",
                                    BbrVar::BBR_PRIME, "BBR Prime",
                                    BbrVar::BBR_PLUS, "BBR Plus",
                                    BbrVar::BBR_HSR, "BBR+",
                                    BbrVar::BBR_DELAY, "Delay-BBR",
                                    BbrVar::BBR_V2, "BBR V2",
                                    BbrVar::BBR_V3, "BBR V3"))
            .AddAttribute("FlowID",
                          "FlowId",
                          UintegerValue(0),
                          MakeUintegerAccessor(&TcpBbrPiot::flowId),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("RTPropLambda",
                          "Value of lambda to use for BBR+ RtProp estimation",
                           DoubleValue (1.0/8.0),
                           MakeDoubleAccessor (&TcpBbrPiot::m_lambda),
                           MakeDoubleChecker<double> ())
            .AddAttribute("EnableEcn",
                          "Whether to use Ecn or not",
                          BooleanValue(false),
                          MakeBooleanAccessor(&TcpBbrPiot::m_enableEcn),
                          MakeBooleanChecker())
            .AddAttribute("EnableExp",
                          "Whether to use experimental changes or not",
                          BooleanValue(false),
                          MakeBooleanAccessor(&TcpBbrPiot::m_enableExp),
                          MakeBooleanChecker())
            .AddAttribute("LossCount",
                          "The number of loss events in Startup, exits Statryp if >=N",
                          UintegerValue(8),
                          MakeUintegerAccessor(&TcpBbrPiot::m_fullLossCount),
                          MakeUintegerChecker<uint32_t>())
  ;
    return tid;
}

TcpBbrPiot::TcpBbrPiot()
    : TcpCongestionOps()
{
    NS_LOG_FUNCTION(this);
    m_uv = CreateObject<UniformRandomVariable>();
}

//TODO: add new variables
TcpBbrPiot::TcpBbrPiot(const TcpBbrPiot& sock)
    : TcpCongestionOps(sock),
      m_bandwidthWindowLength(sock.m_bandwidthWindowLength),
      m_pacingGain(sock.m_pacingGain),
      m_cWndGain(sock.m_cWndGain),
      m_highGain(sock.m_highGain),
      m_isPipeFilled(sock.m_isPipeFilled),
      m_minPipeCwnd(sock.m_minPipeCwnd),
      m_roundCount(sock.m_roundCount),
      m_roundStart(sock.m_roundStart),
      m_nextRoundDelivered(sock.m_nextRoundDelivered),
      m_probeRttDuration(sock.m_probeRttDuration),
      m_probeRtPropStamp(sock.m_probeRtPropStamp),
      m_probeRttDoneStamp(sock.m_probeRttDoneStamp),
      m_probeRttRoundDone(sock.m_probeRttRoundDone),
      m_packetConservation(sock.m_packetConservation),
      m_priorCwnd(sock.m_priorCwnd),
      m_idleRestart(sock.m_idleRestart),
      m_targetCWnd(sock.m_targetCWnd),
      m_fullBandwidth(sock.m_fullBandwidth),
      m_fullBandwidthCount(sock.m_fullBandwidthCount),
      m_rtProp(Time::Max()),
      m_sendQuantum(sock.m_sendQuantum),
      m_cycleStamp(sock.m_cycleStamp),
      m_cycleIndex(sock.m_cycleIndex),
      m_cycleIndexBW(sock.m_cycleIndex),
      m_rtPropExpired(sock.m_rtPropExpired),
      m_rtPropFilterLen(sock.m_rtPropFilterLen),
      m_rtPropStamp(sock.m_rtPropStamp),
      m_isInitialized(sock.m_isInitialized),
      m_uv(sock.m_uv),
      m_delivered(sock.m_delivered),
      m_appLimited(sock.m_appLimited),
      m_txItemDelivered(sock.m_txItemDelivered),
      m_extraAckedGain(sock.m_extraAckedGain),
      m_extraAckedWinRtt(sock.m_extraAckedWinRtt),
      m_extraAckedWinRttLength(sock.m_extraAckedWinRttLength),
      m_ackEpochAckedResetThresh(sock.m_ackEpochAckedResetThresh),
      m_extraAckedIdx(sock.m_extraAckedIdx),
      m_ackEpochTime(sock.m_ackEpochTime),
      m_ackEpochAcked(sock.m_ackEpochAcked),
      m_hasSeenRtt(sock.m_hasSeenRtt)
{
    NS_LOG_FUNCTION(this);
}

const char* const TcpBbrPiot::BbrModeName[BBR_PROBE_RTT + 1] = {
    "BBR_STARTUP",
    "BBR_DRAIN",
    "BBR_PROBE_BW",
    "BBR_PROBE_RTT",
};

void
TcpBbrPiot::SetStream(uint32_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    m_uv->SetStream(stream);
}

void
TcpBbrPiot::InitRoundCounting()
{
    NS_LOG_FUNCTION(this);
    m_nextRoundDelivered = 0;
    m_roundStart = false;
    m_roundCount = 0;
}

void
TcpBbrPiot::InitFullPipe()
{
    NS_LOG_FUNCTION(this);
    m_isPipeFilled = false;
    m_fullBandwidth = 0;
    m_fullBandwidthCount = 0;
    m_fullBandwidthNow = false;
}

/*
  STATUS: checked, ok
*/
void
TcpBbrPiot::InitPacingRate(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);

    if (!tcb->m_pacing)
    {
        NS_LOG_WARN("BBR must use pacing");
        tcb->m_pacing = true;
    }

    Time rtt;
    if (tcb->m_minRtt != Time::Max())
    {
        rtt = MilliSeconds(std::max<long int>(tcb->m_minRtt.GetMilliSeconds(), 1));
        m_hasSeenRtt = true;
    }
    else
    {
        rtt = MilliSeconds(1);
    }

    DataRate nominalBandwidth(tcb->m_cWnd * 8 / rtt.GetSeconds());
    tcb->m_pacingRate = DataRate(m_pacingGain * nominalBandwidth.GetBitRate());
    m_maxBwFilter = MaxBandwidthFilter_t(m_bandwidthWindowLength,
                                         DataRate(tcb->m_cWnd * 8 / rtt.GetSeconds()),
                                         0);
}

/*
  Checked with linux version of BBR v3
  STATUS: OK, FIXED
  Changes: pacing gain and window gain set according to oryginal implementation
  TODO: read from constants instead of fixed values, LP
*/
void
TcpBbrPiot::EnterStartup()
{
    NS_LOG_FUNCTION(this);
    SetBbrState(BbrMode_t::BBR_STARTUP);
    m_pacingGain = m_highGain;
    m_cWndGain = m_highGain;

   if (m_variant == BbrVar::BBR_V3)
   {
       m_pacingGain = 2.77;
       m_cWndGain = 2.0;
       m_fullLossCount = 6;
   }
}

/*
  STATUS: ok
*/
void
TcpBbrPiot::HandleRestartFromIdle(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);
    if (tcb->m_bytesInFlight.Get() == 0U && rs.m_isAppLimited)
    {
        m_idleRestart = true;
        if (m_state == BbrMode_t::BBR_PROBE_BW)
        {
            SetPacingRate(tcb, 1);
        }
    }
}

/*
  STATUS: checked, fixed
  Changes: we use MaxBwFilter only for BBRv1, and recent values for v2 and v3 (linux implementation)
*/
void
TcpBbrPiot::SetPacingRate(Ptr<TcpSocketState> tcb, double gain)
{
    NS_LOG_FUNCTION(this << tcb << gain);
    uint64_t maxBw = BbrBw().GetBitRate();

    DataRate rate(gain * maxBw);
    rate = std::min(rate, tcb->m_maxPacingRate);

    if (!m_hasSeenRtt && tcb->m_minRtt != Time::Max())
    {
        InitPacingRate(tcb);
    }

    if (m_isPipeFilled || rate > tcb->m_pacingRate)
    {
        tcb->m_pacingRate = rate;
    }
}

/*
  STATUS: ok, checked
*/
uint32_t
TcpBbrPiot::InFlight(Ptr<TcpSocketState> tcb, double gain)
{
    NS_LOG_FUNCTION(this << tcb << gain);
    if (m_rtProp == Time::Max())
    {
        return tcb->m_initialCWnd * tcb->m_segmentSize;
    }
    double quanta = 3 * m_sendQuantum;
    double estimatedBdp = m_maxBwFilter.GetBest() * m_rtProp / 8.0;

    if (m_state == BbrMode_t::BBR_PROBE_BW && m_cycleIndex == 0)
    {
        return (gain * estimatedBdp) + quanta + (2 * tcb->m_segmentSize);
    }
    return (gain * estimatedBdp) + quanta;
}

/*
  STATUS: ok, checked
*/
uint32_t
TcpBbrPiot::InFlightFromBw(Ptr<TcpSocketState> tcb, DataRate bw, double gain)
{
    NS_LOG_FUNCTION(this << tcb << gain);
    if (m_rtProp == Time::Max())
    {
        return tcb->m_initialCWnd * tcb->m_segmentSize;
    }
    double quanta = 3 * m_sendQuantum;
    double estimatedBdp = bw * m_rtProp / 8.0;

    if (m_state == BbrMode_t::BBR_PROBE_BW && m_cycleIndex == 0)
    {
        return (gain * estimatedBdp) + quanta + (2 * tcb->m_segmentSize);
    }
    return (gain * estimatedBdp) + quanta;
}


/*
  STATUS: ok
*/
void
TcpBbrPiot::AdvanceCyclePhase()
{
    NS_LOG_FUNCTION(this);
    m_cycleStamp = Simulator::Now();
    m_cycleIndex = (m_cycleIndex + 1) % GAIN_CYCLE_LENGTH;
    m_pacingGain = PACING_GAIN_CYCLE[m_cycleIndex];
}

/*
  STATUS: checked, ok
*/
bool
TcpBbrPiot::IsNextCyclePhase(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);
    bool isFullLength = (Simulator::Now() - m_cycleStamp) > m_rtProp;
    if (m_pacingGain == 1)
    {
        return isFullLength;
    }
    else if (m_pacingGain > 1)
    {
        return isFullLength &&
               (rs.m_bytesLoss > 0 || rs.m_priorInFlight >= InFlight(tcb, m_pacingGain));
    }
    else
    {
        return isFullLength || rs.m_priorInFlight <= InFlight(tcb, 1);
    }
}

// checked, ok
void
TcpBbrPiot::CheckCyclePhase(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);
    if (m_variant == BbrVar::BBR && m_state == BbrMode_t::BBR_PROBE_BW && IsNextCyclePhase(tcb, rs))
    {
        AdvanceCyclePhase();
    }
}

/*
  In BBRv3 we check m_roundStart after checking the bandwidth and we don't check max_bw but latest bw
  STATUS:checked, fixed
  Changes: addapted conditions for different BBR versions, changes compared to threshold value of BW from Highest to latest (BBRv3)
*/
void
TcpBbrPiot::CheckFullPipe(const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << rs);
    bool ver3 = (m_variant == BbrVar::BBR_V3 );

    if ( !ver3 && (m_isPipeFilled || rs.m_isAppLimited || !m_roundStart) )
    {
        return;
    }
    if ( ver3 && (m_fullBandwidthNow || rs.m_isAppLimited ) )
    {
	return;
    }

    DataRate maxBw = BbrMaxBw();
    /* Check if Bottleneck bandwidth is still growing*/
    if (!ver3 && (maxBw.GetBitRate() >= m_fullBandwidth.GetBitRate() * 1.25) )
    {
        m_fullBandwidth = maxBw;
        m_fullBandwidthCount = 0;
        return;
    }

    if (ver3 && (m_sampleBw >= m_fullBandwidth.GetBitRate() * 1.25) )
    {
        m_fullBandwidth = m_sampleBw;
        m_fullBandwidthCount = 0;
        m_fullBandwidthNow = false;
        return;
    }

    if (!m_roundStart)
    {
	return;
    }

    m_fullBandwidthCount++;
    if (m_fullBandwidthCount >= 3)
    {
        NS_LOG_DEBUG("Pipe filled");
        m_isPipeFilled = true;
        m_fullBandwidthNow = true;
    }
    else
	m_fullBandwidthNow = false;
}

/*
  Checked with linux version ov BBR v3
  STATUS: OK, FIXED
  Changes: pacing gain and window gain set according to the new values provided in Linux code of BBR v3
*/
void
TcpBbrPiot::EnterDrain()
{
    NS_LOG_FUNCTION(this);
    SetBbrState(BbrMode_t::BBR_DRAIN);
    m_pacingGain = 1.0 / m_highGain;
    m_cWndGain = m_highGain;

    if (m_variant == BbrVar::BBR_V3)
    {
       m_pacingGain = 1.0 / 2.89;
       m_cWndGain = 2.0;
    }
}

/*
  Added setting of window gain for Probe BW, for BBRv3 and Probe UP it is reset in SetCycleIndex
  STATUS: ckecked, ok
*/
void
TcpBbrPiot::EnterProbeBW(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this);
    SetBbrState(BbrMode_t::BBR_PROBE_BW);

/**/
   m_cWndGain = 2;

    if ((m_variant == BbrVar::BBR_V2 || m_variant == BbrVar::BBR_V3) && 
        m_cycleIndexBW == BbrBwPhase::BBR_BW_PROBE_NS)
    {
        EnterProbeDown (tcb);
    }
    else if ((m_variant == BbrVar::BBR_V2 || m_variant == BbrVar::BBR_V3) && 
             m_cycleIndexBW != BbrBwPhase::BBR_BW_PROBE_NS)
    {
        EnterProbeDown (tcb);
        EnterProbeCruise ();
    }
    else
    {
        m_pacingGain = 1;
        m_cWndGain = 2;
        m_cycleIndex = GAIN_CYCLE_LENGTH - 1 - (int)m_uv->GetValue(0, 6);
        AdvanceCyclePhase();
    }
}

//STATUS: checked, ok
void
TcpBbrPiot::CheckDrain(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);
    if (m_state == BbrMode_t::BBR_STARTUP && m_isPipeFilled)
    {
        EnterDrain();
        tcb->m_ssThresh = InFlightFromBw(tcb, BbrMaxBw(), 1);
        ResetCongestionSignals();
    }

    if (m_state == BbrMode_t::BBR_DRAIN && tcb->m_bytesInFlight <= InFlightFromBw(tcb, BbrMaxBw(), 1))
    {
        m_cycleIndexBW = BbrBwPhase::BBR_BW_PROBE_NS;
        EnterProbeBW(tcb);
        m_sentPacketNum = tcb->m_highTxMark; //
    }
}

//STATUS: ok, changes: <= to <
void
TcpBbrPiot::UpdateRTprop(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);
    m_rtPropExpired = Simulator::Now() > (m_rtPropStamp + m_rtPropFilterLen);
    if (tcb->m_lastRtt >= Seconds(0) && (tcb->m_lastRtt < m_rtProp || m_rtPropExpired))
    {
        m_rtProp = tcb->m_lastRtt;
        m_rtPropStamp = Simulator::Now();
    }
}

/*
  Gains for probe RTT 
  STATUS: checked, ok
*/
void
TcpBbrPiot::EnterProbeRTT(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this);
    SetBbrState(BbrMode_t::BBR_PROBE_RTT);
/**/
    if (m_congestionDelay)
    {
        m_pacingGain = 0.75;
        m_cWndGain = 0.75;
    }
    else
    {
/**/
        m_pacingGain = 1;
        m_cWndGain = 1;
    }
}

/*
  STATUS: checked, ok
*/
void
TcpBbrPiot::SaveCwnd(Ptr<const TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);
    if (tcb->m_congState != TcpSocketState::CA_RECOVERY && m_state != BbrMode_t::BBR_PROBE_RTT)
    {
        m_priorCwnd = tcb->m_cWnd;
    }
    else
    {
        m_priorCwnd = std::max(m_priorCwnd, tcb->m_cWnd.Get());
    }
}

// STATUS: ok, checked
void
TcpBbrPiot::RestoreCwnd(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);
    tcb->m_cWnd = std::max(m_priorCwnd, tcb->m_cWnd.Get());
}

/*
  STATUS: checked, fixed
  Changes: cycle index is set to make sure both down and cruise phases are called
*/
void
TcpBbrPiot::ExitProbeRTT(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this);

    // Reset lower bounds
    m_inflightLo = std::numeric_limits<int>::max ();
    m_bwLo = std::numeric_limits<int>::max ();

    if (m_isPipeFilled)
    {
        m_cycleIndexBW = BbrBwPhase::BBR_BW_PROBE_DOWN; //we need to provide that we will enter both: probe and cruise phases
        EnterProbeBW(tcb);
    }
    else
    {
        EnterStartup();
    }
}

/*
  STATUS: checked, fixed
  Changes: for BBRv3 and BBRv2 we set send threshold differently, updated according to linux version
  Comments: m_srtt and m_baseRtt are used only for BBR Delay version
*/
void
TcpBbrPiot::HandleProbeRTT(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);

    uint32_t totalBytes = m_delivered + tcb->m_bytesInFlight.Get();
    m_appLimited = (totalBytes > 0 ? totalBytes : 1);

   //double estimatedBdp = m_maxBwFilter.GetBest() * m_rtProp / 8.0;
   uint32_t sendThresh = (m_variant == BbrVar::BBR) ? m_minPipeCwnd : std::max(m_minPipeCwnd, BbrBdp(tcb, BbrBw(), 0.5));

    if (m_probeRttDoneStamp == Seconds(0) && tcb->m_bytesInFlight <= sendThresh)
    {
        m_probeRttDoneStamp = Simulator::Now() + m_probeRttDuration;
        m_probeRttRoundDone = false;
        m_nextRoundDelivered = m_delivered;
    }
    else if (m_probeRttDoneStamp != Seconds(0))
    {
        if (m_roundStart)
        {
            m_probeRttRoundDone = true;
        }
        if (m_probeRttRoundDone && Simulator::Now() > m_probeRttDoneStamp)
        {
            m_rtPropStamp = Simulator::Now();
            m_baseRtt = Time::Max ();    //BBR delay
            m_srtt = Seconds (0);        //BBR delay
            RestoreCwnd(tcb);
            ExitProbeRTT(tcb);
        }
    }
}

/*
  STATUS: checked, fixed
  Changes: in BBRv2 and BBRv3 linux implemenation, function bbr_update_min_rtt after
           changing ACK phase rewrites m_delivered to m_nextRoundDelivered as in HandleProbeRTT
*/
void
TcpBbrPiot::CheckProbeRTT(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb);
    if (m_state != BbrMode_t::BBR_PROBE_RTT && (m_rtPropExpired || m_congestionDelay) && !m_idleRestart)
    {
        EnterProbeRTT(tcb);
        SaveCwnd(tcb);
        m_probeRttDoneStamp = Seconds(0);
        m_ackPhase = BbrAckPhase::BBR_ACK_PROBE_STOPPING;
        if (m_variant != BbrVar::BBR)
	{
	  m_nextRoundDelivered = m_delivered;
	}
    }

    if (m_state == BbrMode_t::BBR_PROBE_RTT)
    {
        HandleProbeRTT(tcb);
    }

    if (rs.m_delivered)
    {
        m_idleRestart = false;
    }
}

// checked, ok
void
TcpBbrPiot::SetSendQuantum(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);
    m_sendQuantum = 1 * tcb->m_segmentSize;
}

//checked, ok
void
TcpBbrPiot::UpdateTargetCwnd(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);
    m_targetCWnd = InFlightFromBw(tcb, BbrBw(), m_cWndGain) + AckAggregationCwnd();
}

/*
  STATUS: checked, fixed
  Changes:in BBR v3 we don't check if the bandwidth is full, for BBRv2 and v3 we use different maxAggrBytes caluclations 
*/
uint32_t
TcpBbrPiot::AckAggregationCwnd()
{
    uint32_t maxAggrBytes; // MaxBW * 0.1 secs
    uint32_t aggrCwndBytes = 0;

    if (m_extraAckedGain) //This condition is removed in BBRv3 && m_isPipeFilled)
    {
    	if ( (m_variant != BbrVar::BBR) || ((m_variant == BbrVar::BBR) && m_isPipeFilled) )
    	{
        	maxAggrBytes = BbrBw().GetBitRate() / (10 * 8);
        	aggrCwndBytes = m_extraAckedGain * std::max(m_extraAcked[0], m_extraAcked[1]);
        	aggrCwndBytes = std::min(aggrCwndBytes, maxAggrBytes);
    	}
    }
    return aggrCwndBytes;
}

/*
  Some additional condition in version 2 and 3
  STATUS: checked, fixed
  Changes:additional condition to change threshold if pipe is not full for BBRv2 and v3
*/
void
TcpBbrPiot::UpdateAckAggregation(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    uint32_t expectedAcked;
    uint32_t extraAck;
    uint32_t epochProp;

//    if (!m_extraAckedGain || rs.m_ackedSacked <= 0 || rs.m_delivered < 0 || rs.m_interval <= Seconds(0))
    if (!m_extraAckedGain || rs.m_ackedSacked <= 0 || rs.m_delivered < 0 )
    {
        return;
    }

    if (m_roundStart)
    {
        m_extraAckedWinRtt = std::min<uint32_t>(31, m_extraAckedWinRtt + 1);
	if (m_variant != BbrVar::BBR && !m_isPipeFilled)
	    m_extraAckedWinRttLength = 1;

        if (m_extraAckedWinRtt >= m_extraAckedWinRttLength)
        {
            m_extraAckedWinRtt = 0;
            m_extraAckedIdx = m_extraAckedIdx ? 0 : 1;
            m_extraAcked[m_extraAckedIdx] = 0;
        }
    }

    epochProp = Simulator::Now().GetSeconds() - m_ackEpochTime.GetSeconds();
    expectedAcked = m_maxBwFilter.GetBest().GetBitRate() * epochProp / 8;

    if (m_ackEpochAcked <= expectedAcked ||
        (m_ackEpochAcked + rs.m_ackedSacked >= m_ackEpochAckedResetThresh))
    {
        m_ackEpochAcked = 0;
        m_ackEpochTime = Simulator::Now();
        expectedAcked = 0;
    }

    m_ackEpochAcked = m_ackEpochAcked + rs.m_ackedSacked;
    extraAck = m_ackEpochAcked - expectedAcked;
    extraAck = std::min(extraAck, tcb->m_cWnd.Get());

    if (extraAck > m_extraAcked[m_extraAckedIdx])
    {
        m_extraAcked[m_extraAckedIdx] = extraAck;
    }
}

/*
  This function should be only used for BBR v1, bbr_set_cwnd_to_recover_or_restore
  Status:fixed
  Changes: in SetCwnd - added a condition that calls this function only for BBR v1
*/
bool
TcpBbrPiot::ModulateCwndForRecovery(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);
    if (rs.m_bytesLoss > 0)
    {
        tcb->m_cWnd =
            std::max((int)tcb->m_cWnd.Get() - (int)rs.m_bytesLoss, (int)tcb->m_segmentSize);
    }

    if (m_packetConservation)
    {
        tcb->m_cWnd = std::max(tcb->m_cWnd.Get(), tcb->m_bytesInFlight.Get() + rs.m_ackedSacked);
        return true;
    }
    return false;
}

/*
  STATUS: checked, fixed
  Changes: congestion window set according to linux version
*/
void
TcpBbrPiot::ModulateCwndForProbeRTT(Ptr<TcpSocketState> tcb)
{
    NS_LOG_FUNCTION(this << tcb);
    if (m_state == BbrMode_t::BBR_PROBE_RTT)
    {
    	if (m_variant == BbrVar::BBR_V2 || m_variant == BbrVar::BBR_V3)
    	{
		tcb->m_cWnd =  std::min(tcb->m_cWnd.Get(), BbrBdp(tcb, BbrBw(), 0.5));
    	}
	else
	{
       		tcb->m_cWnd = std::min(tcb->m_cWnd.Get(), m_minPipeCwnd);
	}
    }
}

/*
  STATUS: checked, fixed
  Changes: Function ModulateCwndForRecovery is only called for BBR v1
*/
void
TcpBbrPiot::SetCwnd(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);

    if (!rs.m_ackedSacked)
    {
        goto done;
    }

    if ( (m_variant == BbrVar::BBR) && (tcb->m_congState == TcpSocketState::CA_RECOVERY) )
//    if ( (tcb->m_congState == TcpSocketState::CA_RECOVERY) )
    {
        if (ModulateCwndForRecovery(tcb, rs))
        {
            goto done;
        }
    }

    UpdateTargetCwnd(tcb);

    if (m_isPipeFilled)
    {
        tcb->m_cWnd = std::min(tcb->m_cWnd.Get() + (uint32_t)rs.m_ackedSacked, m_targetCWnd);
    }
    else if ( tcb->m_cWnd < m_targetCWnd )
    {
        tcb->m_cWnd = tcb->m_cWnd.Get() + rs.m_ackedSacked;
    }
    else if ( (m_variant == BbrVar::BBR && m_delivered < tcb->m_initialCWnd * tcb->m_segmentSize) || (m_variant != BbrVar::BBR && tcb->m_cWnd < 2 * tcb->m_initialCWnd * tcb->m_segmentSize) )
    {
        tcb->m_cWnd = tcb->m_cWnd.Get() + rs.m_ackedSacked;
    }
    tcb->m_cWnd = std::max(tcb->m_cWnd.Get(), m_minPipeCwnd);

done:
    ModulateCwndForProbeRTT(tcb);
}

/*
  STATUS: checked, ok
*/
void
TcpBbrPiot::UpdateRound(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);
    if (rs.m_priorDelivered >= m_nextRoundDelivered)
    {
        m_nextRoundDelivered = m_delivered;
        m_roundCount++;
        m_roundStart = true;
        m_packetConservation = false;
    }
    else
    {
        m_roundStart = false;
    }
}

/*
  STATUS: checked, fixed
  Changes: added registering latest deliveryRate as sampleBW
*/
void
TcpBbrPiot::UpdateBtlBw(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);

    //if (rs.m_deliveryRate == 0)
    if (rs.m_delivered < 0 || rs.m_interval <= Seconds(0))
    {
        return;
    }

    UpdateRound(tcb, rs);

    if (rs.m_deliveryRate >= m_maxBwFilter.GetBest() || !rs.m_isAppLimited)
    {
        m_maxBwFilter.Update(rs.m_deliveryRate, m_roundCount);
    }

    if (rs.m_interval > Seconds(0))
    {
	m_sampleBw = rs.m_deliveryRate;
    }
}

// STATUS: ok, checked
void
TcpBbrPiot::UpdateModelAndState(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);
    UpdateBtlBw(tcb, rs);
    UpdateAckAggregation(tcb, rs);
    CheckCyclePhase(tcb, rs);

    if (m_variant == BbrVar::BBR_V2 || m_variant == BbrVar::BBR_V3)
    {

        if (m_enableExp)
        {
            m_ecnFactor = 1/2;
        }
        if (m_roundStart)
        {
            m_roundsSinceProbe = m_roundsSinceProbe + 1;
            UpdateEcn (tcb, rs);
        }
        UpdateCongestionSignals (tcb, rs);
        CheckExcessiveLossStartup (tcb, rs);

    }

    CheckFullPipe(rs);
    CheckDrain(tcb);

    if (m_variant == BbrVar::BBR_V2 || m_variant == BbrVar::BBR_V3)
    {
           UpdateCyclePhase (tcb, rs);
    }

    UpdateRTprop(tcb);
    CheckProbeRTT(tcb, rs);

}

//STATUS: checked, fixed
//Changes: minor modifications to adapt to BBRv3
void
TcpBbrPiot::UpdateControlParameters(Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);
    SetPacingRate(tcb, m_pacingGain);
    SetSendQuantum(tcb);
    SetCwnd(tcb, rs);

    if (m_variant == BbrVar::BBR_V2 || m_variant == BbrVar::BBR_V3)
    {
	BoundCwndForInflightModel (tcb);
	m_lossInCycle |= rs.m_bytesLoss > 0;
	//m_ecnInCycle |= rs.m_deliveredEce > 0; //TODO: to fix ECN
       if (m_variant == BbrVar::BBR_V3)
       {
	   //advance_latest_delivery_signals
		if (m_lossRoundStart)
		{
		   m_bwLatest = m_sampleBw;
		   m_inflightLatest = rs.m_delivered;
		}
       }
    }
}

void
TcpBbrPiot::SetBbrState(BbrMode_t mode)
{
    NS_LOG_FUNCTION(this << mode);
    NS_LOG_DEBUG(Simulator::Now() << " Changing from " << BbrModeName[m_state] << " to "
                                  << BbrModeName[mode]);
    m_state = mode;
}

uint32_t
TcpBbrPiot::GetBbrState()
{
    NS_LOG_FUNCTION(this);
    return m_state;
}

double
TcpBbrPiot::GetCwndGain()
{
    NS_LOG_FUNCTION(this);
    return m_cWndGain;
}

double
TcpBbrPiot::GetPacingGain()
{
    NS_LOG_FUNCTION(this);
    return m_pacingGain;
}

std::string
TcpBbrPiot::GetName() const
{
    return "TcpBbrPiot";
}

bool
TcpBbrPiot::HasCongControl() const
{
    NS_LOG_FUNCTION(this);
    return true;
}
/**/
void
TcpBbrPiot::PktsAcked (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateConnection& rc, const TcpRateOps::TcpRateSample& rs, uint32_t segmentsAcked,
                        const Time& rtt)
{
  NS_LOG_FUNCTION (this << tcb << segmentsAcked << rtt);
  //CongControl (tcb, rc, rs);
}
/**/

void
TcpBbrPiot::CongControl(Ptr<TcpSocketState> tcb,
                    const TcpRateOps::TcpRateConnection& rc,
                    const TcpRateOps::TcpRateSample& rs)
{
    NS_LOG_FUNCTION(this << tcb << rs);
    m_delivered = rc.m_delivered;
    m_txItemDelivered = rc.m_txItemDelivered;
    UpdateModelAndState(tcb, rs);
    UpdateControlParameters(tcb, rs);
}

/*
  STATUS: checked, fixed
  Changes: for BBRv2 and BBRv3 when we first enter CA_LOSS the condition and calculations where wrongly set
*/
void
TcpBbrPiot::CongestionStateSet(Ptr<TcpSocketState> tcb, const TcpSocketState::TcpCongState_t newState)
{
    NS_LOG_FUNCTION(this << tcb << newState);
    if (newState == TcpSocketState::CA_OPEN && !m_isInitialized)
    {
        NS_LOG_DEBUG("CongestionStateSet triggered to CA_OPEN :: " << newState);
        m_rtProp = tcb->m_lastRtt.Get() != Time::Max() ? tcb->m_lastRtt.Get() : Time::Max();
        m_rtPropStamp = Simulator::Now();
        m_priorCwnd = tcb->m_cWnd;
        tcb->m_ssThresh = tcb->m_initialSsThresh;
        m_targetCWnd = tcb->m_cWnd;
        m_minPipeCwnd = 4 * tcb->m_segmentSize;
        m_sendQuantum = 1 * tcb->m_segmentSize;

        InitRoundCounting();
        InitFullPipe();
        EnterStartup();
        InitPacingRate(tcb);
        m_ackEpochTime = Simulator::Now();
        m_extraAckedWinRtt = 0;
        m_extraAckedIdx = 0;
        m_ackEpochAcked = 0;
        m_extraAcked[0] = 0;
        m_extraAcked[1] = 0;
        m_isInitialized = true;
    }
    else if (newState == TcpSocketState::CA_LOSS)
    {
        NS_LOG_DEBUG("CongestionStateSet triggered to CA_LOSS :: " << newState);
        SaveCwnd(tcb);
        m_roundStart = true;
        m_fullBandwidth = 0;

        if (m_variant == BbrVar::BBR_V3)
	{
            m_fullBandwidthCount = 0;
	    m_fullBandwidthNow = false;
	}

       //fixed condition and calculations according to linux implementation
       if ( m_variant != BbrVar::BBR && (!IsProbingBandwidth ()) && m_inflightLo ==std::numeric_limits<int>::max ())
       {
	   m_inflightLo = std::max (m_priorCwnd, (uint32_t)tcb->m_cWnd);
       }
    }
    else if (newState == TcpSocketState::CA_RECOVERY)
    {
	// Fast resttransmitting
        NS_LOG_DEBUG("CongestionStateSet triggered to CA_RECOVERY :: " << newState);
        SaveCwnd(tcb);
        tcb->m_cWnd =
            tcb->m_bytesInFlight.Get() + std::max(tcb->m_lastAckedSackedBytes, tcb->m_segmentSize);
        m_packetConservation = true;
    }
}

//STATUS: checked, ok
void
TcpBbrPiot::CwndEvent(Ptr<TcpSocketState> tcb, const TcpSocketState::TcpCAEvent_t event)
{
    NS_LOG_FUNCTION(this << tcb << event);
    if (event == TcpSocketState::CA_EVENT_COMPLETE_CWR)
    {
        NS_LOG_DEBUG("CwndEvent triggered to CA_EVENT_COMPLETE_CWR :: " << event);
        m_packetConservation = false;
        RestoreCwnd(tcb);
    }
    else if (event == TcpSocketState::CA_EVENT_TX_START && m_appLimited)
    {
        NS_LOG_DEBUG("CwndEvent triggered to CA_EVENT_TX_START :: " << event);
        m_idleRestart = true;
        m_ackEpochTime = Simulator::Now();
        m_ackEpochAcked = 0;
        if (m_state == BbrMode_t::BBR_PROBE_BW)
        {
            SetPacingRate(tcb, 1);
        }
        else if (m_state == BbrMode_t::BBR_PROBE_RTT)
        {
            if (m_probeRttRoundDone && Simulator::Now() > m_probeRttDoneStamp)
            {
                m_rtPropStamp = Simulator::Now();
                RestoreCwnd(tcb);
                ExitProbeRTT(tcb);
            }
        }
    }
    /*else if (event == TcpSocketState::CA_EVENT_ECN_IS_CE)
    {
        NS_LOG_DEBUG("CwndEvent triggered to CA_EVENT_ECN_IS_CE :: " << event);
	//TODO: update ecn variables
    }
    else if (event == TcpSocketState::CA_EVENT_ECN_ECE_RCVD)
   {
        NS_LOG_DEBUG("CwndEvent triggered to CA_EVENT_ECN_ECE_RCVD :: " << event);
	m_isEce = true;
   }*/ //TODO: fix for ECN
}
/**/
uint32_t
TcpBbrPiot::GetBbrVariant ()
{
  NS_LOG_FUNCTION (this);
  return m_variant;
}

void 
TcpBbrPiot::SetBbrVariant (BbrVar variant)
{
  NS_LOG_FUNCTION (this << variant);
  m_variant = variant;
}

//This function replaces AdvanceCyclePhase for BBR Plus implementation
void
TcpBbrPiot::DrainToTargetCycling (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);
  if (m_state != BbrMode_t::BBR_PROBE_BW)
    {
      return;
    }
  
  if ((Simulator::Now () - m_cycleStamp) > m_cycleLength * m_rtProp)
    {
      m_cycleStamp = Simulator::Now ();
      m_cycleLength = GAIN_CYCLE_LENGTH - (int) m_uv->GetValue (0, m_cycleRand);
      SetCycleIndex (BbrBwPhase::BBR_BW_PROBE_UP);
      return;
    }

  if (m_pacingGain == PACING_GAIN_CYCLE [BbrBwPhase::BBR_BW_PROBE_CRUISE])
    {
      return;
    }

  if (m_pacingGain < PACING_GAIN_CYCLE [BbrBwPhase::BBR_BW_PROBE_CRUISE])
    {
      if (rs.m_priorInFlight <= InFlight (tcb, 1))
        {
          SetCycleIndex (BbrBwPhase::BBR_BW_PROBE_CRUISE);
        }
      return;
    }
  if ((Simulator::Now () - m_cycleStamp) > m_rtProp && ((rs.m_priorInFlight <= InFlight (tcb, m_pacingGain)) ||
        rs.m_bytesLoss > 0 || rs.m_isAppLimited))
    {
      SetCycleIndex (BbrBwPhase::BBR_BW_PROBE_DOWN);
      return;
    }
}

// Adapted for BBRV3
void
TcpBbrPiot::SetCycleIndex (BbrBwPhase index)
{
  NS_LOG_FUNCTION (this << index);
  m_cycleIndexBW = index;
  if (m_variant != TcpBbrPiot::BBR_V3)
    m_pacingGain = PACING_GAIN_CYCLE [m_cycleIndexBW];
  else
    m_pacingGain = PACING_GAIN_CYCLE_BBR3 [m_cycleIndexBW];
  m_cWndGain = 2.0;
}

//This function is only called for BBR Delay
void
TcpBbrPiot::CheckCongestionDelay (Ptr<TcpSocketState> tcb)
{
  NS_LOG_FUNCTION (this << tcb);
  if (m_state == BbrMode_t::BBR_PROBE_BW && tcb->m_lastAckedSeq > m_sentPacketNum)
    {
      if (m_baseRtt != Time::Max ())
        {
          int64_t m_old_srtt = m_srtt.GetMilliSeconds ();
          Time lastRtt = tcb->m_lastRtt.Get();
          int64_t m_new_rtt = lastRtt.GetMilliSeconds ();//TODO: fixed!check, replace GetMilliSeconds ();, if BBR Delay is needed
          int64_t m_new_srtt = (1 - m_alphaSrtt) * m_old_srtt + m_alphaSrtt * m_new_rtt;
          m_srtt = MilliSeconds (m_new_srtt);

          if (m_srtt < m_baseRtt)
            {
              m_baseRtt = m_srtt; 
            }
        }
      else 
        {
          m_srtt = tcb->m_lastRtt;
          m_baseRtt = m_srtt;
        }
    }
  if (m_baseRtt != Time::Max () && m_state == BbrMode_t::BBR_PROBE_BW && m_srtt > (m_baseRtt * m_beta))
    {
      m_congestionDelay = true;
      m_sentPacketNum = tcb->m_highTxMark; //TODO: fixed? repair or update tcb, if TCP BBR Delay needed 
    }
}

/*
  STATUS: checked with the BBRv2 linux version, ok
  Changes:  linux version uses recent hi max filter not the best!
*/
void
TcpBbrPiot::UpdateCongestionSignals (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);
  m_lossRoundStart = 0;
  bool ver3 = (m_variant == BbrVar::BBR_V3);

  if (rs.m_interval <= Seconds(0) || !rs.m_ackedSacked)
    {
      return; //Not a valid observation
    }

  //bbr_max_bw doesnt use best filter but recent
  //if (rs.m_deliveryRate > m_maxBwFilter.GetBest () || !rs.m_isAppLimited) <- fixed condition
    if (rs.m_deliveryRate > BbrMaxBw() || !rs.m_isAppLimited)
    {
      //m_maxBwFilter.Update (rs.m_deliveryRate, m_roundCount);
      //m_bwMax[1] = m_maxBwFilter.GetBest ();
      TakeMaxBwSample(rs.m_deliveryRate);
    }

  m_lossInRound |= (rs.m_bytesLoss > 0);

if (rs.m_bytesLoss > 0)
{
	if (m_bwProbeSamples)
	{
	}
}

  // Update bw and inflight data from latest round trip
  m_bwLatest = m_bwLatest > rs.m_deliveryRate ? m_bwLatest : rs.m_deliveryRate;
  m_inflightLatest = m_inflightLatest > rs.m_delivered ? m_inflightLatest : rs.m_delivered;

     if ((rs.m_priorDelivered < m_lossRoundDelivered))
     {
        return;
     }

     // Per round trip updates
     m_lossRoundDelivered = m_delivered;
     m_lossRoundStart = 1;
     AdaptLowerBounds (tcb);

     // Update latest filters
     m_lossInRound = 0;
     m_ecnInRound = 0;

    if (!ver3)
    {
        m_bwLatest = rs.m_deliveryRate;
        m_inflightLatest = rs.m_delivered;
    }
}

// STATUS: ok, checked
void
TcpBbrPiot::ResetCongestionSignals ()
{
  NS_LOG_FUNCTION (this);
  m_lossInRound = 0;
  m_ecnInRound = 0;
  m_lossInCycle = 0;
  m_ecnInCycle = 0;
  m_bwLatest = 0;
  m_inflightLatest = 0;
}

// STATUS: ok
bool
TcpBbrPiot::IsProbingBandwidth ()
{
  NS_LOG_FUNCTION (this);
  return m_state == BbrMode_t::BBR_STARTUP || (m_state == BbrMode_t::BBR_PROBE_BW && 
            (m_cycleIndexBW == BbrBwPhase::BBR_BW_PROBE_UP || m_cycleIndexBW == BbrBwPhase::BBR_BW_PROBE_REFILL));
}

/*
  STATUS: checked, ok
*/
void
TcpBbrPiot::AdaptLowerBounds (Ptr<TcpSocketState> tcb)
{
  NS_LOG_FUNCTION (this << tcb);
  // Don't adjust lower bounds if probing for bandwidth
  if (IsProbingBandwidth ())
  {
    return;
  }

  uint32_t ecnInflightLo = std::numeric_limits<int>::max ();
  DataRate ecnBwLo (std::numeric_limits<int>::max ());

  // Adjust to ECN
  if (m_ecnInRound && m_enableEcn)
    {
      if (m_enableExp && m_bwLo == std::numeric_limits<int>::max ())
        {
          m_bwLo = m_bwMax[0] > m_bwMax[1] ? m_bwMax[0] : m_bwMax[1];
        }
      if (m_inflightLo == std::numeric_limits<int>::max ())
        {
          m_inflightLo = tcb->m_cWnd;
        }
      ecnInflightLo = m_inflightLo * (1 - (m_ecnAlpha * m_ecnFactor));
      if (m_enableExp)
        {
          uint64_t m_bwLoTmp = m_bwLo.GetBitRate () * (1 - (m_ecnAlpha * m_ecnFactor));
          DataRate m_bwLoRes (m_bwLoTmp);
          ecnBwLo = m_bwLoRes;
        }
    }
  
  // Adjust to loss
  if (m_lossInRound)
    {
      if (m_bwLo == std::numeric_limits<int>::max ())
        {
          m_bwLo = m_bwMax[0] > m_bwMax[1] ? m_bwMax[0] : m_bwMax[1];
        }
      if (m_inflightLo == std::numeric_limits<int>::max ())
        {
          m_inflightLo = tcb->m_cWnd;
        }
      uint64_t m_bwLoTmp = m_bwLo.GetBitRate () * (1 - m_bbrBeta);
      DataRate m_bwLoRes (m_bwLoTmp);
      m_bwLo = std::max (m_bwLatest, m_bwLoRes);
      m_inflightLo = std::max<uint32_t> (m_inflightLatest, m_inflightLo * (1 - m_bbrBeta));
    }

    m_inflightLo = std::min (m_inflightLo, ecnInflightLo);
    if (m_enableExp)
      {
        m_bwLo = m_bwLo > ecnBwLo ? ecnBwLo : m_bwLo;
      }
}

/*
  STATUS: checked, ok
  TODO: for ECN support checked additional conditions, LOW PRIORITY
*/
bool
TcpBbrPiot::AdaptUpperBounds (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);

  // Track bw/loss samples when probing
  if (m_ackPhase == BbrAckPhase::BBR_ACK_PROBE_STARTING && m_roundStart)
    {
      m_ackPhase = BbrAckPhase::BBR_ACK_PROBE_FEEDBACK;
    }

  // End sampling from probing phase
  if (m_ackPhase == BbrAckPhase::BBR_ACK_PROBE_STOPPING && m_roundStart)
    {
      m_bwProbeSamples = 0;
      m_ackPhase = BbrAckPhase::BBR_ACKS_INIT;

      if (m_state == BbrMode_t::BBR_PROBE_BW && !rs.m_isAppLimited)
        {
          // Current bw sample is best recent max bw so advance window to forget previous samples
          AdvanceBwMaxFilter ();
        }

      if (m_state == BbrMode_t::BBR_PROBE_BW && m_isRiskyProbe && !m_prevProbeTooHigh)
        {
          // If probe hit inflight_hi without loss, probe again
          EnterProbeRefill (tcb, 0);
          return true;
        }
    }

  if (IsInflightTooHigh (tcb, rs))
    {
      if (m_bwProbeSamples > 0)
        {
          // Handle if sample is from bw probing
          HandleInflightTooHigh (tcb, rs);
        }
    }
  else
    {
      m_bwProbeSampleOk |= m_bwProbeSamples;

      // Safe loss rate, adjust upper bound
      if (m_enableExp && m_inflightHi == std::numeric_limits<int>::max () && m_bwHi == std::numeric_limits<int>::max ())
        {
          return false;
        }
      else if (!m_enableExp && m_inflightHi == std::numeric_limits<int>::max ())
        {
          return false;
        }

      if (tcb->m_bytesInFlight > m_inflightHi)
        {
          m_inflightHi = tcb->m_bytesInFlight;
        }
/*      if (m_enableExp && rs.m_deliveryRate > m_bwHi)
        {
          m_bwHi = rs.m_deliveryRate;
        }
*/

      if (m_state == BbrMode_t::BBR_PROBE_BW && m_cycleIndexBW == BbrBwPhase::BBR_BW_PROBE_UP)
        {
          ProbeInflightHighUpward (tcb, rs);
        }
    }

  return false;
}

/*
  STATUS: ok, fixed
  Changes: when leaving STARTUP inflightHi is set slightly different for BBRv3
*/
void
TcpBbrPiot::CheckExcessiveLossStartup (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);

  if (m_state != BbrMode_t::BBR_STARTUP)
    {
      return;
    }

  if (m_isPipeFilled)
    {
      return;
    }

  // Check loss rate at end of each round trip
  if (rs.m_bytesLoss && m_startupLossEvents < 0xf)
    {
      m_startupLossEvents++;
    }

  // Exit if loss is too high
  if (m_fullLossCount && m_lossRoundStart && tcb->m_congState == TcpSocketState::CA_RECOVERY &&
        m_startupLossEvents >= m_fullLossCount && IsInflightTooHigh (tcb, rs))
    {
      m_isPipeFilled = true;
      m_inflightHi = InFlightFromBw(tcb, BbrMaxBw(),  1);

      if (m_variant == BbrVar::BBR_V3)
      {
	m_inflightHi = std::max(m_inflightHi, m_inflightLatest);
      }
    }

  if (m_lossRoundStart)
    {
      m_startupLossEvents = 0;
    }
}

/*
  STATUS: checked, ok
  TODO: fix for ECN, LP
*/
bool
TcpBbrPiot::IsInflightTooHigh (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);

  if (rs.m_bytesLoss > 0 && tcb->m_bytesInFlight > 0)
    {
      if (rs.m_bytesLoss > (tcb->m_bytesInFlight * m_lossThresh))
        {
          return true;
        }
    }

  /*if (rs.m_deliveredEce > 0 && rs.m_delivered > 0 && m_enableEcn)
    {
      if (m_enableExp && rs.m_deliveredEce > rs.m_delivered * m_ecnThresh)
        {
          return true;
        }
      else if (!m_enableExp && rs.m_deliveredEce >= rs.m_delivered * m_ecnThresh)
        {
          return true;
        }
    }*/ //TODO for ECN: repair, no rs.m_deliveredECE
  return false;
}

// STATUS: check, ok
void
TcpBbrPiot::HandleInflightTooHigh (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);

  m_prevProbeTooHigh = true;
  m_bwProbeSamples = 0;

  if (!rs.m_isAppLimited)
    {
      m_inflightHi = std::max<uint32_t> (tcb->m_bytesInFlight, TargetInflight () * (1 - m_bbrBeta));
      if (m_enableExp)
        {
          //HandleInflightTooHighEcn ();
        }
    }
  if (m_state == BbrMode_t::BBR_PROBE_BW && m_cycleIndexBW == BbrBwPhase::BBR_BW_PROBE_UP)
    {
      EnterProbeDown (tcb);
    }
}

// TODO: fix for ECN support, check according to linux version where to call it
void
TcpBbrPiot::HandleInflightTooHighEcn ()
{
  if (m_enableEcn && m_enableExp && m_bwProbeSampleOk)
    {
      if (m_bwHi == std::numeric_limits<int>::max ())
        {
          m_bwHi = m_bwMax[0] > m_bwMax[1] ? m_bwMax[0] : m_bwMax[1];
        }
      uint64_t m_bwHiTmp = m_bwHi.GetBitRate () * (1 - (m_ecnAlpha * m_ecnFactor));
      DataRate m_bwHiRes (m_bwHiTmp);
      m_bwHi = m_bwHiRes;
    }
}

// STATUS: ok, checked
void
TcpBbrPiot::AdvanceBwMaxFilter ()
{
  NS_LOG_FUNCTION (this);
  if (m_bwMax[1] == 0)
    {
      return;
    }

  m_bwMax[0] = m_bwMax[1];
  m_bwMax[1] = 0;
}

uint32_t
TcpBbrPiot::TargetInflight ()
{
  NS_LOG_FUNCTION (this);
  DataRate maxBw = m_bwMax[0] > m_bwMax[1] ? m_bwMax[0] : m_bwMax[1];
  DataRate estBw;
  if (m_enableExp)
    {
      DataRate minBw = m_bwLo > m_bwHi ? m_bwHi : m_bwLo;
      estBw = maxBw > minBw ? minBw : maxBw;
    }
  else
    {
      estBw = maxBw > m_bwLo ? m_bwLo : maxBw;
    }
  
  double bdp = estBw * m_rtProp / 8.0;
  double quanta = 3 * m_sendQuantum;
  return bdp + quanta;
}

/*
  STATUS: checked, ok, fixed
  Changes: adapted to linux version 
*/
void
TcpBbrPiot::ProbeInflightHighUpward (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);
  uint32_t delta;


  // Don't grow inflight_hi if it is not fully used
  //if (!(rs.m_priorInFlight >= m_priorCwnd) || tcb->m_initialCWnd < m_inflightHi)
  if (!(rs.m_priorInFlight >= m_priorCwnd) || tcb->m_cWnd < m_inflightHi)   //<--FIXED based on linux implementation
    {
    	if (m_variant == BbrVar::BBR_V2)
      		m_bwProbeUpAcks = 0;
      	return;
    }

  // For each probe up count packet Acked, increase inflight_hi by 1
  m_bwProbeUpAcks += rs.m_ackedSacked; //fixed
  if (m_bwProbeUpAcks >= m_bwProbeUpCount)
    {
      delta = m_bwProbeUpAcks / m_bwProbeUpCount;
      m_bwProbeUpAcks -= (delta) * m_bwProbeUpCount;
      m_inflightHi += delta;
    }

  if (m_roundStart)
    {
      RaiseInflightHiSlope (tcb);
    }
}

/*
  STATUS: ok, fixed
  Changes: in linux implementation current cwnd is used no the initial cwnd
*/
void
TcpBbrPiot::RaiseInflightHiSlope (Ptr<TcpSocketState> tcb)
{
  NS_LOG_FUNCTION (this << tcb);

  // Calculate packets (S)Acked per inflight_hi increment
  uint32_t roundGrowth = 1 << m_bwProbeUpRounds;
  m_bwProbeUpRounds = std::min<uint32_t> (m_bwProbeUpRounds + 1, 30);
  //m_bwProbeUpCount = std::max<uint32_t> (tcb->m_initialCWnd / roundGrowth, 1);
  m_bwProbeUpCount = std::max<uint32_t> (tcb->m_cWnd / roundGrowth, 1);   //<-- Fixed based on linux implementation
}

// STATUS: ok
uint32_t
TcpBbrPiot::InflightWithHeadroom ()
{
  NS_LOG_FUNCTION (this);

  if (m_inflightHi == std::numeric_limits<int>::max ())
    {
      return std::numeric_limits<int>::max ();
    }

  uint32_t headroom = m_inflightHi * m_inflightHeadroom;
  return std::max (m_inflightHi - headroom, m_minPipeCwnd);
}

/*
  STATUS: ok, fixed
  Changes: changed the interval to wait from RTT to m_probeWaitUs, which is a random variable set according to linux implementation
*/
bool
TcpBbrPiot::IsTimeToProbe (Ptr<TcpSocketState> tcb)
{
  NS_LOG_FUNCTION (this << tcb);
  bool isFullLength = (Simulator::Now () - m_cycleStamp) >  m_probeWaitUs;

  // If ECN marked and no ECN in ACK, reprobe
  if (m_enableExp && m_enableEcn && m_ecnInCycle && !m_lossInCycle && !m_isEce)
    {
      if (m_inflightHi != std::numeric_limits<int>::max ())
        {
          m_inflightHi++;
          uint64_t m_bwHiTmp = m_bwHi.GetBitRate () + (m_bwHi.GetBitRate () / m_rtProp.GetSeconds ());
          DataRate newBw (m_bwHiTmp);
          m_bwHi = newBw;
        }
      //TODO: for ECN fix caluclation of n -> EnterProbeRefill(tcb, n)
      EnterProbeRefill (tcb, 0);
      return true;
    }

  if (isFullLength || IsTimeToProbeRenoCoexistence ())
    {
      EnterProbeRefill (tcb, 0);
      return true;
    }
  return false;
}

/*
  STATUS: ckecked, fixed
  Changes: for BBRv3 we don't check how long we stay in DOWN
*/
bool
TcpBbrPiot::IsTimeToCruise (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb);
  bool isFullLength = (Simulator::Now () - m_cycleStamp) > m_rtProp;

  // Reduce inflight to leave headroom
  if (rs.m_priorInFlight > InflightWithHeadroom ())
    {
      return false;
    } //fixed, rs not defined

  if (m_variant == BbrVar::BBR_V3)
	return rs.m_priorInFlight <= InFlightFromBw (tcb, BbrMaxBw(), 1);

    return rs.m_priorInFlight <= InFlightFromBw (tcb, BbrMaxBw(), 1) || isFullLength;
}

/*
  STATUS: checked, ok 
  Comments: for BBR v2 renoGain is a parameter, for BBRv3 it works as if renoGain was fixed and equal to 1
  TODO: enable renoGain parametrization, LOW PRIORITY
*/
bool
TcpBbrPiot::IsTimeToProbeRenoCoexistence ()
{
  NS_LOG_FUNCTION (this);
  uint32_t rounds = m_bwProbeMaxRounds;
  uint32_t renoGain = 1;
  uint32_t inflight = TargetInflight ();
  rounds = std::min (rounds, inflight * renoGain);
  return m_roundsSinceProbe >= rounds;
}

/*
  STATUS: chcked, fixed
  Changes: BBRv3 has a different transtion codition from UP
*/
void
TcpBbrPiot::UpdateCyclePhase (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);
  if (m_state != BbrMode_t::BBR_PROBE_BW || !m_isPipeFilled || AdaptUpperBounds (tcb, rs))
    {
      return;
    }

  bool isFullLength = (Simulator::Now () - m_cycleStamp) > m_rtProp;
  bool isQueuing = false;

  switch (m_cycleIndexBW)
  {
  // Pace at estimated bdp, if loss encountered pacing slowed down
  case BbrBwPhase::BBR_BW_PROBE_CRUISE:
    if (IsTimeToProbe (tcb))
      {
        return; //Already decided state transition
      }
    break;
  // Refill the pipe and probe further
  case BbrBwPhase::BBR_BW_PROBE_REFILL:
    if (m_roundStart)
      {
        m_bwProbeSamples = 1;
        EnterProbeUp (tcb);
      }
    break;
  // Increase pacing gain to probe for bw, exit if hit inflight_hi, loss rate too high or min rtt elapsed
  case BbrBwPhase::BBR_BW_PROBE_UP:
    if (m_prevProbeTooHigh && rs.m_priorInFlight >= m_inflightHi)
    {
        m_isRiskyProbe = true;
    }
    else 
    {
        if (m_variant == BbrVar::BBR_V2 && isFullLength && rs.m_priorInFlight >= InFlightFromBw (tcb, BbrMaxBw(), m_pacingGain)) //BBRv3 has different condition for transition, check if the condition in BBRv2 is true
        {
          isQueuing = true;
        }
        else if (m_variant == BbrVar::BBR_V3 && rs.m_priorInFlight >= m_priorCwnd && tcb->m_cWnd >= m_inflightHi)
        {
	  m_fullBandwidth = m_sampleBw;
	  m_fullBandwidthCount = 0;
	  m_fullBandwidthNow = false;
        }
        else if (m_variant == BbrVar::BBR_V3 && m_fullBandwidthNow)
        {
          isQueuing = true; //Plateau in estimated bw. Pipe looks full
        }
    }
    if (m_isRiskyProbe || isQueuing)
      {
	//NS_LOG_FUNCTION (this << "Transition form UP to DOWN");
        m_prevProbeTooHigh = false;
        EnterProbeDown (tcb);
      }
    break;
  // Drain excess data from the queue
  case BbrBwPhase::BBR_BW_PROBE_DOWN:
    if (IsTimeToProbe (tcb))
      {
        return; //already decided state transition
      }
    if (IsTimeToCruise (tcb, rs))
      {
        EnterProbeCruise ();
      }
    break;

  case BbrBwPhase::BBR_BW_PROBE_NS:
    std::cout << "We should not be here\n";
    break;
  
  default:
    std::cout << "Here also not: " << m_cycleIndexBW << "\n";
    NS_FATAL_ERROR ("BBR invalid cycle index");

  }
}

//STATUS: checked, ok
void
TcpBbrPiot::EnterProbeDown (Ptr<TcpSocketState> tcb)
{
  NS_LOG_FUNCTION (this << tcb);
  ResetCongestionSignals ();
  m_bwProbeUpCount = std::numeric_limits<int>::max ();
  m_roundsSinceProbe = (int) m_uv->GetValue (0, m_bwProbeRandRounds);
  m_probeWaitUs = Time(Seconds(2)) + Time(MilliSeconds((int) m_uv->GetValue (0, 1000)));;
  m_cycleStamp = Simulator::Now ();
  m_ackPhase = BbrAckPhase::BBR_ACK_PROBE_STOPPING;
  m_nextRoundDelivered = m_delivered;
  SetCycleIndex (BbrBwPhase::BBR_BW_PROBE_DOWN);
}

//STATUS: checked, fixed
//Changes: added reset_full_bw functionality for BBRv3
void
TcpBbrPiot::EnterProbeUp (Ptr<TcpSocketState> tcb)
{
  NS_LOG_FUNCTION (this << tcb);
  m_ackPhase = BbrAckPhase::BBR_ACK_PROBE_STARTING;
  m_nextRoundDelivered = m_delivered;
  m_cycleStamp = Simulator::Now ();
  if (m_variant == BbrVar::BBR_V3)
  {
  	m_fullBandwidth = m_sampleBw;
  	m_fullBandwidthCount = 0;
  	m_fullBandwidthNow = false;
  }
  SetCycleIndex (BbrBwPhase::BBR_BW_PROBE_UP);
  m_cWndGain = (m_variant == BbrVar::BBR_V3) ? 2.25 : 2.0;
  RaiseInflightHiSlope (tcb);
}

//STATUS: checked, pending
//Changes:BBRv2 inflight_hi is increased when entering probe refill, disabled by default
//TODO: adapt, LP 
void
TcpBbrPiot::EnterProbeRefill (Ptr<TcpSocketState> tcb, uint32_t bwProbeUpRounds)
{
  NS_LOG_FUNCTION (this << tcb << bwProbeUpRounds);

  // Reset Lower Bounds
  m_inflightLo = std::numeric_limits<int>::max ();
  m_bwLo = std::numeric_limits<int>::max ();

  //For BBRv2 here we check and adapt inflight_hi
  if ( m_variant == BbrVar::BBR_V2 && (m_inflightHi == std::numeric_limits<int>::max()) )
     m_inflightHi += 0;
  m_bwProbeUpRounds = bwProbeUpRounds;
  m_bwProbeUpAcks = 0;
  m_isRiskyProbe = false;
  m_bwProbeSampleOk = 0;
  m_ackPhase = BbrAckPhase::BBR_ACKS_REFILLING;
  m_nextRoundDelivered = m_delivered;
  SetCycleIndex (BbrBwPhase::BBR_BW_PROBE_REFILL);
}

//STATUS: checked, ok
void
TcpBbrPiot::EnterProbeCruise ()
{
  NS_LOG_FUNCTION (this);

  if (m_inflightLo != std::numeric_limits<int>::max ())
  {
    m_inflightLo = std::min (m_inflightLo, m_inflightHi);
  }

  SetCycleIndex (BbrBwPhase::BBR_BW_PROBE_CRUISE);
}

/*
  Checked with linux BBRv3 implementation, 
  STATUS: OK
*/
void
TcpBbrPiot::BoundCwndForInflightModel (Ptr<TcpSocketState> tcb)
{
  NS_LOG_FUNCTION (this << tcb);

  uint32_t cap = std::numeric_limits<int>::max ();
  if (m_state == BbrMode_t::BBR_PROBE_BW && m_cycleIndexBW != BbrBwPhase::BBR_BW_PROBE_CRUISE)
    {
      cap = m_inflightHi;
    }
  else
    {
      if (m_state == BbrMode_t::BBR_PROBE_RTT || (m_state == BbrMode_t::BBR_PROBE_BW && m_cycleIndexBW == BbrBwPhase::BBR_BW_PROBE_CRUISE))
        {
          cap = InflightWithHeadroom ();
        }
    }

  cap = std::min (cap, m_inflightLo);
  cap = std::max (cap, m_minPipeCwnd);
  tcb->m_cWnd = std::min<uint32_t> (cap, tcb->m_cWnd);
}

void
TcpBbrPiot::UpdateEcn (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs)
{
  NS_LOG_FUNCTION (this << tcb << rs);

  if (!m_enableEcn)
    {
      return;
    }

  uint32_t delivered = m_delivered - m_alphaLastDelivered;
  uint32_t deliveredEce = m_deliveredEce - m_alphaLastDeliveredEce;

  if (delivered == 0)
    {
      return;
    }

  uint32_t eceRatio = deliveredEce / delivered;
  uint32_t alpha = (1 - m_ecnGain) * m_ecnAlpha;
  alpha += m_ecnGain * eceRatio;
  m_ecnAlpha = alpha;

  m_alphaLastDelivered = m_delivered;
  m_alphaLastDeliveredEce = m_deliveredEce;

  CheckEcnTooHighStartup (tcb, rs, eceRatio);
}

void
TcpBbrPiot::CheckEcnTooHighStartup (Ptr<TcpSocketState> tcb, const TcpRateOps::TcpRateSample& rs, uint32_t ratio)
{
  if (m_isPipeFilled || !m_enableEcn)
    {
      return;
    }

  if (ratio > m_ecnThresh)
    {
      m_startupEcnRounds++;
    }
  else
    {
      m_startupEcnRounds = 0;
    }
  
  if (m_startupEcnRounds >= m_fullEcnCount)
    {
      m_isPipeFilled = true;
      m_inflightHi = InFlight(tcb, 1);
    }
}

/*
  Function to return cwnd for probe RTT phase
*/
uint32_t
TcpBbrPiot::BbrBdp(Ptr<TcpSocketState> tcb, DataRate bw, double gain)
{
    NS_LOG_FUNCTION(this << tcb);

   double estimatedBdp = bw * m_rtProp / 8.0;
   return (gain == 0) ? m_minPipeCwnd : (uint32_t)(gain * estimatedBdp);
}

/*
  Return the windowed max recent bandwidth sample
*/
DataRate
TcpBbrPiot::BbrMaxBw()
{
   if (m_variant != BbrVar::BBR)
	return (m_bwMax[0] > m_bwMax[1]) ? m_bwMax[0] : m_bwMax[1];
   else
        return m_maxBwFilter.GetBest();
}

DataRate
TcpBbrPiot::BbrBw()
{
   if (m_variant != BbrVar::BBR)
	return ( BbrMaxBw() > m_bwLo ) ? m_bwLo : BbrMaxBw();
   else
        return m_maxBwFilter.GetBest();
}

void
TcpBbrPiot::TakeMaxBwSample(DataRate bw)
{
	m_bwMax[1] = (bw > m_bwMax[1]) ? bw : m_bwMax[1];
}
/**/

// STATUS: not used
uint32_t
TcpBbrPiot::GetSsThresh(Ptr<const TcpSocketState> tcb, uint32_t bytesInFlight)
{
    NS_LOG_FUNCTION(this << tcb << bytesInFlight);
    SaveCwnd(tcb);
    return tcb->m_ssThresh;
}

Ptr<TcpCongestionOps>
TcpBbrPiot::Fork()
{
    return CopyObject<TcpBbrPiot>(this);
}

} // namespace ns3
