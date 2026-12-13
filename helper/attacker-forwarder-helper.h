/*
 * Copyright (c) 2022 Orange SA
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Alessandro Aimi <alessandro.aimi@orange.com>
 *                         <alessandro.aimi@cnam.fr>
 *
 * Selective downlink jamming extension
 * Author: Moheed Ali Kayani
 */

#ifndef ATK_FORWARDER_HELPER_H
#define ATK_FORWARDER_HELPER_H

#include "ns3/application-container.h"
#include "ns3/attribute.h"
#include "ns3/node-container.h"
#include "ns3/object-factory.h"

namespace ns3
{
namespace lorawan
{

/**
 * \brief Installs AtkForwarder (jamming forwarder) applications on jammer nodes.
 *
 * Mirrors UdpForwarderHelper, but installs the attacker forwarder used by the
 * selective downlink jamming model. The forwarder is wired to the node's
 * LoRaWAN MAC (either a standard GatewayLorawanMac or a
 * GatewayLorawanMacAttacker) so it can observe uplinks and emit jamming
 * transmissions.
 */
class AtkForwarderHelper
{
  public:
    AtkForwarderHelper();
    ~AtkForwarderHelper();

    /**
     * \brief Set an attribute of the AtkForwarder to be created.
     * \param name  The attribute name.
     * \param value The attribute value.
     */
    void SetAttribute(std::string name, const AttributeValue& value);

    /**
     * \brief Install an AtkForwarder on each node of a container.
     * \param c The node container.
     * \return The container of installed applications.
     */
    ApplicationContainer Install(NodeContainer c) const;

    /**
     * \brief Install an AtkForwarder on a single node.
     * \param node The node.
     * \return The container with the installed application.
     */
    ApplicationContainer Install(Ptr<Node> node) const;

  private:
    Ptr<Application> InstallPriv(Ptr<Node> node) const;

    ObjectFactory m_factory;
};

} // namespace lorawan
} // namespace ns3

#endif /* ATK_FORWARDER_HELPER_H */
