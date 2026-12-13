/*
 * Copyright (c) 2017 University of Padova
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Davide Magrin <magrinda@dei.unipd.it>
 *
 * 17/01/2023
 * Modified by: Alessandro Aimi <alessandro.aimi@orange.com>
 *                              <alessandro.aimi@cnam.fr>
 *
 * Selective downlink jamming extension
 * Author: Moheed Ali Kayani
 */

#ifndef GATEWAY_LORAWAN_MAC_ATTACKER_H
#define GATEWAY_LORAWAN_MAC_ATTACKER_H

#include "lorawan-mac.h"

#include "ns3/lora-tag.h"

namespace ns3
{
namespace lorawan
{

/**
 * \brief MAC layer of the LoRaWAN jammer (rogue) gateway.
 *
 * This is a trimmed-down variant of GatewayLorawanMac used by the selective
 * downlink jamming model. A jammer node uses it to:
 *   - overhear uplink frames and hand them up to the AtkForwarder, so the
 *     forwarder can decide whether the transmitting device is a target, and
 *   - transmit a jamming frame on command (see Send()), always at maximum
 *     power, timed to overlap the victim's receive window.
 *
 * Unlike the legitimate gateway MAC, it does not implement the full set of
 * MAC primitives: downlink frames it overhears are simply dropped, and it
 * keeps no per-device state.
 */
class GatewayLorawanMacAttacker : public LorawanMac
{
  public:
    /**
     * \brief Get the type ID.
     * \return the object TypeId
     */
    static TypeId GetTypeId();

    GatewayLorawanMacAttacker();
    ~GatewayLorawanMacAttacker() override;

    /**
     * \brief Transmit a (jamming) packet on the channel.
     *
     * The spreading factor and frequency are read from the packet's LoraTag;
     * the transmission power is fixed at the maximum (20 dBm) so that the
     * jamming signal dominates the legitimate downlink at the victim.
     *
     * \param packet The packet to transmit.
     */
    void Send(Ptr<Packet> packet) override;

    /**
     * \brief Receive a packet from the PHY layer.
     *
     * Only uplink frames are forwarded up (to the AtkForwarder through the
     * receive callback); downlink frames are ignored.
     *
     * \param packet The received packet.
     */
    void Receive(Ptr<const Packet> packet) override;

    // Inherited from LorawanMac: no special handling needed on the jammer.
    void FailedReception(Ptr<const Packet> packet) override;
    void TxFinished(Ptr<const Packet> packet) override;

    /**
     * \brief Whether the PHY layer is currently transmitting.
     * \return true if a transmission is in progress.
     */
    bool IsTransmitting();

    /**
     * \brief Return the next time at which we will be able to transmit.
     * \param frequency The frequency [Hz] we want to transmit on.
     * \return The next available transmission time.
     */
    Time GetWaitingTime(double frequency);
};

} // namespace lorawan
} // namespace ns3

#endif /* GATEWAY_LORAWAN_MAC_ATTACKER_H */
