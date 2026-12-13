/*
 * Copyright (c) 2017 University of Padova
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Davide Magrin <magrinda@dei.unipd.it>
 *
 * 11/01/2023
 * Modified by: Alessandro Aimi <alessandro.aimi@orange.com>
 *                              <alessandro.aimi@cnam.fr>
 *
 * Selective downlink jamming extension
 * Author: Moheed Ali Kayani
 */

#include "gateway-lorawan-mac-attacker.h"

#include "lora-frame-header.h"
#include "lorawan-mac-header.h"

#include "ns3/log.h"

namespace ns3
{
namespace lorawan
{

NS_LOG_COMPONENT_DEFINE("GatewayLorawanMacAttacker");

NS_OBJECT_ENSURE_REGISTERED(GatewayLorawanMacAttacker);

TypeId
GatewayLorawanMacAttacker::GetTypeId()
{
    static TypeId tid = TypeId("ns3::GatewayLorawanMacAttacker")
                            .SetParent<LorawanMac>()
                            .AddConstructor<GatewayLorawanMacAttacker>()
                            .SetGroupName("lorawan");
    return tid;
}

GatewayLorawanMacAttacker::GatewayLorawanMacAttacker()
{
    NS_LOG_FUNCTION(this);
}

GatewayLorawanMacAttacker::~GatewayLorawanMacAttacker()
{
    NS_LOG_FUNCTION(this);
}

void
GatewayLorawanMacAttacker::Send(Ptr<Packet> packet)
{
    NS_LOG_FUNCTION(this << packet);

    // Read the data rate and frequency selected for this jamming frame from the
    // packet's LoraTag (set by the forwarder to match the victim's RX window).
    LoraTag tag;
    packet->PeekPacketTag(tag);
    uint8_t dataRate = tag.GetDataRate();
    double frequency = tag.GetFrequency();

    // Configure the PHY transmission parameters from the data rate.
    m_txParams.sf = GetSfFromDataRate(dataRate);
    m_txParams.bandwidthHz = GetBandwidthFromDataRate(dataRate);
    m_txParams.lowDataRateOptimizationEnabled = LoraPhy::GetTSym(m_txParams) > MilliSeconds(16);
    NS_LOG_DEBUG("DR: " << unsigned(dataRate));
    NS_LOG_DEBUG("SF: " << unsigned(m_txParams.sf));
    NS_LOG_DEBUG("BW: " << m_txParams.bandwidthHz << " Hz");

    // Always jam at maximum power so the interference dominates the legitimate
    // downlink at the victim end device.
    double txPower = 20.0;
    NS_LOG_DEBUG("txPower: " << txPower << " dBm");
    NS_LOG_DEBUG("Freq: " << frequency << " Hz");

    // Compute the time on air and register the event for duty-cycle accounting.
    Time duration = m_phy->GetTimeOnAir(packet, m_txParams);
    NS_LOG_DEBUG("Duration: " << duration.GetSeconds());
    m_channelManager->AddEvent(duration, Create<LogicalChannel>(frequency));

    // Hand the packet to the PHY for transmission on the channel.
    m_phy->Send(packet, m_txParams, frequency, txPower);
    // Fire the trace source.
    m_sentNewPacket(packet);
}

void
GatewayLorawanMacAttacker::TxFinished(Ptr<const Packet> packet)
{
    NS_LOG_FUNCTION_NOARGS();
}

bool
GatewayLorawanMacAttacker::IsTransmitting()
{
    return m_phy->IsTransmitting();
}

void
GatewayLorawanMacAttacker::Receive(Ptr<const Packet> packet)
{
    NS_LOG_FUNCTION(this << packet);

    // Work on a copy so we can peek the header without altering the original.
    Ptr<Packet> packetCopy = packet->Copy();

    LorawanMacHeader mHdr;
    packetCopy->PeekHeader(mHdr);

    // Only overhear uplink frames: forward them up to the AtkForwarder so it can
    // match the device address against the configured target prefixes.
    if (mHdr.IsUplink())
    {
        if (!m_receiveCallback.IsNull())
        {
            m_receiveCallback(this, packetCopy);
        }

        NS_LOG_DEBUG("Received packet: " << packet);
        m_receivedPacket(packet);
    }
    else
    {
        NS_LOG_DEBUG("Not forwarding downlink message to NetDevice");
    }
}

void
GatewayLorawanMacAttacker::FailedReception(Ptr<const Packet> packet)
{
    NS_LOG_FUNCTION(this << packet);
}

Time
GatewayLorawanMacAttacker::GetWaitingTime(double frequency)
{
    NS_LOG_FUNCTION_NOARGS();
    return m_channelManager->GetWaitingTime(Create<LogicalChannel>(frequency));
}

} // namespace lorawan
} // namespace ns3
