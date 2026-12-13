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

#include "attacker-forwarder-helper.h"

#include "ns3/attacker-forwarder.h"
#include "ns3/double.h"
#include "ns3/log.h"
#include "ns3/lora-net-device.h"
#include "ns3/random-variable-stream.h"
#include "ns3/simulator.h"
#include "ns3/string.h"
#include "ns3/trace-source-accessor.h"
#include "ns3/udp-socket-factory.h"

namespace ns3
{
namespace lorawan
{

NS_LOG_COMPONENT_DEFINE("AtkForwarderHelper");

AtkForwarderHelper::AtkForwarderHelper()
{
    m_factory.SetTypeId("ns3::AtkForwarder");
}

AtkForwarderHelper::~AtkForwarderHelper()
{
}

void
AtkForwarderHelper::SetAttribute(std::string name, const AttributeValue& value)
{
    m_factory.Set(name, value);
}

ApplicationContainer
AtkForwarderHelper::Install(Ptr<Node> node) const
{
    return ApplicationContainer(InstallPriv(node));
}

ApplicationContainer
AtkForwarderHelper::Install(NodeContainer c) const
{
    ApplicationContainer apps;
    for (auto i = c.Begin(); i != c.End(); ++i)
    {
        apps.Add(InstallPriv(*i));
    }
    return apps;
}

Ptr<Application>
AtkForwarderHelper::InstallPriv(Ptr<Node> node) const
{
    NS_LOG_FUNCTION(this << node);
    NS_ASSERT_MSG(node->GetObject<UdpSocketFactory>(), "UDP protocol not installed on input node");

    Ptr<AtkForwarder> app = m_factory.Create<AtkForwarder>();
    app->SetNode(node);
    node->AddApplication(app);

    // Find the LoRaWAN MAC on the node and wire it to the forwarder. The MAC may
    // be a standard GatewayLorawanMac or a GatewayLorawanMacAttacker; AtkForwarder
    // resolves the concrete type internally (see SetGatewayMac).
    bool foundLoraNetDevice = false;
    for (uint32_t i = 0; i < node->GetNDevices(); i++)
    {
        if (auto loraNetDev = DynamicCast<LoraNetDevice>(node->GetDevice(i)); loraNetDev)
        {
            Ptr<LorawanMac> macBase = DynamicCast<LorawanMac>(loraNetDev->GetMac());
            NS_ASSERT_MSG(macBase, "LoRaWAN MAC layer not found in LoraNetDevice");

            app->SetGatewayMac(macBase);
            NS_LOG_INFO("AtkForwarder installed with MAC: "
                        << macBase->GetInstanceTypeId().GetName());

            // Deliver overheard uplinks to the forwarder.
            macBase->SetReceiveCallback(MakeCallback(&AtkForwarder::ReceiveFromLora, app));
            foundLoraNetDevice = true;
            break;
        }
    }
    NS_ASSERT_MSG(foundLoraNetDevice, "LoraNetDevice not installed on input node");
    return app;
}

} // namespace lorawan
} // namespace ns3
