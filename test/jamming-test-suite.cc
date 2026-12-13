/*
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Selective downlink jamming test suite.
 * Author: Moheed Ali Kayani
 *
 * These tests exercise the jamming logic in pure ns-3 simulation, with no live
 * network server, so they run offline (e.g. in CI). A jammer gateway
 * (GatewayLorawanMacAttacker + AtkForwarder) overhears a single end-device
 * uplink. The test asserts that the jammer transmits in the device's receive
 * windows when the device address matches AtkForwarder's TargetPrefixes, and
 * stays silent when it does not — i.e. that jamming is selective.
 */

#include "utilities.h"

#include "ns3/attacker-forwarder-helper.h"
#include "ns3/attacker-forwarder.h"
#include "ns3/base-end-device-lorawan-mac.h"
#include "ns3/class-a-end-device-lorawan-mac.h"
#include "ns3/constant-position-mobility-model.h"
#include "ns3/gateway-lorawan-mac-attacker.h"
#include "ns3/internet-stack-helper.h"
#include "ns3/lora-device-address.h"
#include "ns3/lora-net-device.h"
#include "ns3/lorawan-helper.h"
#include "ns3/mobility-helper.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/string.h"
#include "ns3/test.h"

#include <iomanip>
#include <iostream>
#include <sstream>

using namespace ns3;
using namespace lorawan;

NS_LOG_COMPONENT_DEFINE("JammingTestSuite");

/**
 * @ingroup lorawan
 *
 * Verifies that the jammer transmits in a targeted device's receive windows and
 * ignores a non-targeted device.
 */
class SelectiveJammingTest : public TestCase
{
  public:
    SelectiveJammingTest();
    ~SelectiveJammingTest() override;

  private:
    void DoRun() override;

    /** Count a jamming transmission (SentNewPacket on the attacker MAC). */
    void JamSent(Ptr<const Packet> packet);

    /** Trigger one uplink from the end device. */
    void SendUplink(Ptr<Node> endDevice);

    /**
     * Build a scene with one jammer gateway and one end device, run it, and
     * return how many frames the jammer transmitted.
     *
     * @param label          Human-readable name of the scenario (for output).
     * @param targetPrefixes Value of the AtkForwarder "TargetPrefixes" attribute.
     * @param devAddr        Device address assigned to the end device.
     * @return Number of frames transmitted by the jammer.
     */
    uint32_t RunScenario(const std::string& label,
                         const std::string& targetPrefixes,
                         uint32_t devAddr);

    uint32_t m_jamCount = 0; //!< Jamming transmissions in the current scenario.
};

SelectiveJammingTest::SelectiveJammingTest()
    : TestCase("Jammer transmits for a targeted device and ignores a non-targeted one")
{
}

SelectiveJammingTest::~SelectiveJammingTest()
{
}

void
SelectiveJammingTest::JamSent(Ptr<const Packet> packet)
{
    m_jamCount++;
}

void
SelectiveJammingTest::SendUplink(Ptr<Node> endDevice)
{
    auto netdev = DynamicCast<LoraNetDevice>(endDevice->GetDevice(0));
    netdev->GetMac()->Send(Create<Packet>(20));
}

uint32_t
SelectiveJammingTest::RunScenario(const std::string& label,
                                  const std::string& targetPrefixes,
                                  uint32_t devAddr)
{
    // Deterministic run.
    RngSeedManager::SetSeed(1);
    RngSeedManager::SetRun(1);
    m_jamCount = 0;

    std::ostringstream addrStr;
    addrStr << std::hex << std::setw(8) << std::setfill('0') << devAddr;
    NS_LOG_INFO("[jamming] " << label << " case: building scene with DevAddr=" << addrStr.str()
                             << ", TargetPrefixes='" << targetPrefixes << "'");

    Ptr<LoraChannel> channel = CreateChannel();

    // Jammer gateway at the origin, end device close by so the uplink is heard.
    NodeContainer jammer;
    jammer.Create(1);
    MobilityHelper mobilityGw;
    mobilityGw.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    auto gwAlloc = CreateObject<ListPositionAllocator>();
    gwAlloc->Add(Vector(0.0, 0.0, 15.0));
    mobilityGw.SetPositionAllocator(gwAlloc);
    mobilityGw.Install(jammer);

    NodeContainer endDevices;
    endDevices.Create(1);
    MobilityHelper mobilityEd;
    mobilityEd.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    auto edAlloc = CreateObject<ListPositionAllocator>();
    edAlloc->Add(Vector(20.0, 0.0, 1.5));
    mobilityEd.SetPositionAllocator(edAlloc);
    mobilityEd.Install(endDevices);

    LorawanHelper helper;
    LoraPhyHelper phyHelper;
    phyHelper.SetChannel(channel);
    LorawanMacHelper macHelper;
    macHelper.SetRegion(LorawanMacHelper::EU);

    // Jammer: attacker PHY/MAC.
    phyHelper.SetType("ns3::GatewayLoraPhy");
    macHelper.SetType("ns3::GatewayLorawanMacAttacker");
    helper.Install(phyHelper, macHelper, jammer);

    // End device.
    phyHelper.SetType("ns3::EndDeviceLoraPhy");
    macHelper.SetType("ns3::ClassAEndDeviceLorawanMac");
    helper.Install(phyHelper, macHelper, endDevices);

    // Assign the end device a known address so its DevAddr prefix is predictable.
    auto edMac = DynamicCast<BaseEndDeviceLorawanMac>(
        DynamicCast<LoraNetDevice>(endDevices.Get(0)->GetDevice(0))->GetMac());
    edMac->SetDeviceAddress(LoraDeviceAddress(devAddr));

    // The attacker forwarder uses the node's UDP socket factory.
    InternetStackHelper internet;
    internet.Install(jammer);

    // Install the jamming forwarder with the target prefixes under test.
    AtkForwarderHelper atkHelper;
    atkHelper.SetAttribute("TargetPrefixes", StringValue(targetPrefixes));
    atkHelper.Install(jammer);

    // Count the jammer's transmissions.
    auto jammerMac = DynamicCast<LoraNetDevice>(jammer.Get(0)->GetDevice(0))->GetMac();
    jammerMac->TraceConnectWithoutContext("SentNewPacket",
                                          MakeCallback(&SelectiveJammingTest::JamSent, this));

    // One uplink, then enough time for the jammer to react in RX1/RX2.
    NS_LOG_INFO("[jamming] " << label << " case: end device sends one uplink at t=1s");
    Simulator::Schedule(Seconds(1), &SelectiveJammingTest::SendUplink, this, endDevices.Get(0));
    Simulator::Stop(Seconds(10));
    Simulator::Run();
    Simulator::Destroy();

    const bool matched = (m_jamCount > 0);
    std::ostringstream summary;
    summary << "[jamming] " << label << " case: DevAddr=" << addrStr.str() << ", prefixes='"
            << targetPrefixes << "' -> " << (matched ? "match" : "no match") << ", jammer sent "
            << m_jamCount << " packet(s) in the RX windows";
    NS_LOG_INFO(summary.str());
    // Always emit a human-readable summary, even without NS_LOG enabled.
    std::cout << summary.str() << std::endl;

    return m_jamCount;
}

void
SelectiveJammingTest::DoRun()
{
    // DevAddr 0x00000001 serializes (little-endian) to payload bytes
    // "01 00 00 00", so prefix "01 00" matches and "99 99" does not.
    const uint32_t devAddr = 0x00000001;

    uint32_t jammedTarget = RunScenario("Target", "01 00", devAddr);
    NS_TEST_ASSERT_MSG_GT(jammedTarget,
                          0u,
                          "Jammer should transmit for a device matching TargetPrefixes");

    uint32_t jammedControl = RunScenario("Control", "99 99", devAddr);
    NS_TEST_ASSERT_MSG_EQ(jammedControl,
                          0u,
                          "Jammer should stay silent for a device not matching TargetPrefixes");
}

/**
 * @ingroup lorawan
 *
 * Test suite for the selective downlink jamming feature.
 */
class JammingTestSuite : public TestSuite
{
  public:
    JammingTestSuite();
};

JammingTestSuite::JammingTestSuite()
    : TestSuite("jamming", Type::UNIT)
{
    AddTestCase(new SelectiveJammingTest, Duration::QUICK);
}

// Allocate an instance of this TestSuite.
static JammingTestSuite jammingTestSuite;
