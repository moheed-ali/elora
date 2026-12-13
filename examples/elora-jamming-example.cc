/*
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Selective downlink jamming example for ELoRa.
 * Author: Moheed Ali Kayani
 *
 * This example reproduces the selective downlink jamming scenario studied in:
 *
 *   M. A. Kayani, A. Aimi, S. Rovedakis and V. Conan, "Evaluating the Impact of
 *   Selective Downlink Jamming on LoRaWAN Performance," 2026 24th IEEE
 *   International Symposium on Network Computing and Applications (NCA).
 *
 * A legitimate gateway forwards real-time traffic to a network server. This
 * example targets The Things Stack via TheThingsStackHelper; to run it against
 * ChirpStack, switch the registration to ChirpStackHelper (see
 * elora-cs-example) -- repointing the API address/port alone is not enough, as
 * the two servers have different registration APIs. Alongside the legitimate
 * gateway, one or more jammer ("rogue") gateways run the AtkForwarder
 * application: they overhear uplinks and,
 * for devices whose address matches the configured target prefixes, transmit in
 * the victim's RX1/RX2 windows to destroy the legitimate downlink.
 *
 * Key elements are preceded by a comment with lots of dashes ( ///////////// ).
 */

#include "utilities.cc"

// ns-3 imports
#include "ns3/core-module.h"
#include "ns3/csma-helper.h"
#include "ns3/internet-stack-helper.h"
#include "ns3/ipv4-address-helper.h"
#include "ns3/ipv4-global-routing-helper.h"
#include "ns3/mobility-helper.h"
#include "ns3/okumura-hata-propagation-loss-model.h"
#include "ns3/propagation-delay-model.h"
#include "ns3/tap-bridge-helper.h"

// lorawan imports
#include "ns3/attacker-forwarder-helper.h"
#include "ns3/attacker-forwarder.h"
#include "ns3/gateway-lorawan-mac-attacker.h"
#include "ns3/hex-grid-position-allocator.h"
#include "ns3/lorawan-helper.h"
#include "ns3/periodic-sender-helper.h"
#include "ns3/range-position-allocator.h"
#include "ns3/the-things-stack-helper.h"
#include "ns3/udp-forwarder-helper.h"
#include "ns3/urban-traffic-helper.h"

using namespace ns3;
using namespace lorawan;

NS_LOG_COMPONENT_DEFINE_EXAMPLE_WITH_UTILITIES("EloraJammingExample");

/* Global declaration of connection helper for signal handling */
TheThingsStackHelper ttsHelper;

int
main(int argc, char* argv[])
{
    /***************************
     *  Simulation parameters  *
     ***************************/

    std::string tapName = "ns3-tap";

    std::string app = "ELoRa";
    std::string apiAddr = "127.0.0.1";
    uint16_t apiPort = 1885;
    std::string token = "...";

    uint16_t destPort = 1700;

    double periods = 1; // Number of hours to simulate
    int gatewayRings = 1;
    double range = 2540.25;
    int nDevices = 100;
    int nJammers = 1;                      // Number of jammer (rogue) gateways
    std::string targetPrefixes = "88 88";  // DevAddr prefixes to jam (comma-separated)
    std::string sir = "CROCE";
    bool initializeSF = true;
    bool real = false;
    bool file = false; // Warning: produces a file per gateway
    bool log = true;

    /* Expose parameters to the command line */
    {
        CommandLine cmd(__FILE__);
        cmd.AddValue("app", "The Things Stack application name of this simulation", app);
        cmd.AddValue("apiAddr", "The Things Stack REST API endpoint IP address", apiAddr);
        cmd.AddValue("apiPort", "The Things Stack REST API endpoint port", apiPort);
        cmd.AddValue("token", "The Things Stack API token (to be generated in the UI)", token);
        cmd.AddValue("destPort", "Port used by the The Things Stack Gateway Server", destPort);
        cmd.AddValue("periods", "Number of periods to simulate (1 period = 1 hour)", periods);
        cmd.AddValue("rings", "Number of gateway rings in hexagonal topology", gatewayRings);
        cmd.AddValue("range", "Radius of the device allocation disk around a gateway", range);
        cmd.AddValue("devices", "Number of end devices to include in the simulation", nDevices);
        cmd.AddValue("jammers", "Number of jammer (rogue) gateways", nJammers);
        cmd.AddValue("targets",
                     "Comma-separated DevAddr prefixes to jam, e.g. '88 88,01 00'",
                     targetPrefixes);
        cmd.AddValue("sir", "Signal to Interference Ratio matrix used for interference", sir);
        cmd.AddValue("initSF", "Whether to initialize the SFs", initializeSF);
        cmd.AddValue("adr", "ns3::BaseEndDeviceLorawanMac::ADR");
        cmd.AddValue("real", "Use realistic traffic [IEEE C802.16p-11/0102r2]", real);
        cmd.AddValue("file", "Whether to enable .pcap tracing on gateways", file);
        cmd.AddValue("log", "Whether to enable logs", log);
        cmd.Parse(argc, argv);

        if (auto f = getenv("THE_THINGS_STACK_API_TOKEN_FILE"); f)
        {
            std::ifstream tokenFile(f);
            std::getline(tokenFile, token);
        }
        NS_ABORT_MSG_IF(token == "...", "Please provide an auth token for The Things Stack API");
    }

    /* Apply global configurations */
    ///////////////// Real-time operation, necessary to interact with the outside world.
    GlobalValue::Bind("SimulatorImplementationType", StringValue("ns3::RealtimeSimulatorImpl"));
    GlobalValue::Bind("ChecksumEnabled", BooleanValue(true));
    Config::SetDefault("ns3::BaseEndDeviceLorawanMac::ADR", BooleanValue(true));
    Config::SetDefault("ns3::BaseEndDeviceLorawanMac::EnableCryptography", BooleanValue(true));
    ///////////////// Needed to manage the variance introduced by real-world interaction
    Config::SetDefault("ns3::ClassAEndDeviceLorawanMac::RecvWinSymb", UintegerValue(16));
    ///////////////// Configure which devices the jammers target.
    Config::SetDefault("ns3::AtkForwarder::TargetPrefixes", StringValue(targetPrefixes));

    /* Logging options */
    if (log)
    {
        //!> Requirement: build ns-3 with the debug option
        /* Forwarders */
        LogComponentEnable("UdpForwarder", LOG_LEVEL_DEBUG);
        LogComponentEnable("AtkForwarder", LOG_LEVEL_DEBUG);
        /* Gateways */
        LogComponentEnable("GatewayLorawanMac", LOG_LEVEL_DEBUG);
        LogComponentEnable("GatewayLorawanMacAttacker", LOG_LEVEL_DEBUG);
        LogComponentEnable("GatewayLoraPhy", LOG_LEVEL_DEBUG);
        /* End devices */
        LogComponentEnable("EndDeviceLoraPhy", LOG_LEVEL_DEBUG);
        LogComponentEnable("ClassAEndDeviceLorawanMac", LOG_LEVEL_DEBUG);
        LogComponentEnable("BaseEndDeviceLorawanMac", LOG_LEVEL_DEBUG);
        /* Channel */
        LogComponentEnable("LoraChannel", LOG_LEVEL_DEBUG);
        LogComponentEnable("TheThingsStackHelper", LOG_LEVEL_DEBUG);
        LogComponentEnable("LoraInterferenceHelper", LOG_LEVEL_DEBUG);
        LogComponentEnable("RecvWindowManager", LOG_LEVEL_DEBUG);
        /* Monitor state changes of devices. "EloraJammingExample" also covers
         * the helper functions defined in utilities.cc (see the
         * NS_LOG_COMPONENT_DEFINE_EXAMPLE_WITH_UTILITIES macro above). */
        LogComponentEnable("EloraJammingExample", LOG_LEVEL_ALL);
        LogComponentEnable("PeriodicSender", LOG_LEVEL_ALL);
        /* Formatting */
        LogComponentEnableAll(LOG_PREFIX_FUNC);
        LogComponentEnableAll(LOG_PREFIX_NODE);
        LogComponentEnableAll(LOG_PREFIX_TIME);
    }

    /*******************
     *  Radio Channel  *
     *******************/

    Ptr<OkumuraHataPropagationLossModel> loss;
    Ptr<NakagamiPropagationLossModel> rayleigh;
    Ptr<LoraChannel> channel;
    {
        // Delay obtained from distance and speed of light in air
        double refraction = 1.0003;
        auto delay = CreateObject<ConstantSpeedPropagationDelayModel>();
        delay->SetAttribute("Speed", DoubleValue(299792458 / refraction));

        // Empirical model: average loss due to distance, shadowing, weather, height
        loss = CreateObject<OkumuraHataPropagationLossModel>();
        loss->SetAttribute("Frequency", DoubleValue(868100000.0));
        loss->SetAttribute("Environment", EnumValue(UrbanEnvironment));
        loss->SetAttribute("CitySize", EnumValue(LargeCity));

        // Add variance with multipath Rayleigh fading
        rayleigh = CreateObject<NakagamiPropagationLossModel>();
        rayleigh->SetAttribute("m0", DoubleValue(1.0));
        rayleigh->SetAttribute("m1", DoubleValue(1.0));
        rayleigh->SetAttribute("m2", DoubleValue(1.0));

        channel = CreateObject<LoraChannel>(loss, delay);
    }

    /*************************
     *  Position & mobility  *
     *************************/

    MobilityHelper mobilityEd;
    MobilityHelper mobilityGw;
    Ptr<RangePositionAllocator> rangeAllocator;
    {
        // Gateway mobility
        mobilityGw.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        // In hex tiling, distance = range * cos(pi/6) * 2 to leave no holes
        double gatewayDistance = range * std::cos(M_PI / 6) * 2;
        auto hexAllocator = CreateObject<HexGridPositionAllocator>();
        hexAllocator->SetAttribute("Z", DoubleValue(30.0));
        hexAllocator->SetAttribute("distance", DoubleValue(gatewayDistance));
        mobilityGw.SetPositionAllocator(hexAllocator);

        // End device mobility: generalize the allocation disk for any number of rings
        mobilityEd.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        double rho = range + 2.0 * gatewayDistance * (gatewayRings - 1);
        rangeAllocator = CreateObject<RangePositionAllocator>();
        rangeAllocator->SetAttribute("rho", DoubleValue(rho));
        rangeAllocator->SetAttribute("ZRV", StringValue("ns3::UniformRandomVariable[Min=1|Max=10]"));
        rangeAllocator->SetAttribute("range", DoubleValue(range));
        mobilityEd.SetPositionAllocator(rangeAllocator);
    }

    /******************
     *  Create Nodes  *
     ******************/

    Ptr<Node> exitnode;
    NodeContainer gateways;    // Legitimate gateway(s)
    NodeContainer atkgateways; // Jammer (rogue) gateways
    NodeContainer endDevices;
    {
        exitnode = CreateObject<Node>();

        int nGateways = 1;
        gateways.Create(nGateways);
        mobilityGw.Install(gateways);
        // Legitimate gateway at the origin.
        gateways.Get(0)->GetObject<MobilityModel>()->SetPosition(Vector(0.0, 0.0, 30.0));

        // Candidate jammer positions around the legitimate gateway. Only the first
        // nJammers of these are used.
        std::vector<Vector> atkPos = {
            {100.0, 0.0, 30.0},    // Rogue GW 1 - near center
            {0.0, 1500.0, 30.0},   // Rogue GW 2 - top
            {-1500.0, 0.0, 30.0},  // Rogue GW 3 - left
            {0.0, -1500.0, 30.0},  // Rogue GW 4 - bottom
            {1500.0, 0.0, 30.0},   // Rogue GW 5 - right
        };
        NS_ABORT_MSG_IF(nJammers < 1 || nJammers > (int)atkPos.size(),
                        "jammers must be between 1 and " << atkPos.size());

        atkgateways.Create(nJammers);
        mobilityGw.Install(atkgateways);
        for (uint32_t i = 0; i < atkgateways.GetN(); ++i)
        {
            atkgateways.Get(i)->GetObject<MobilityModel>()->SetPosition(atkPos[i]);
            NS_LOG_INFO("Rogue gateway[" << i << "] position: " << atkPos[i]);
        }

        rangeAllocator->SetNodes(gateways);

        endDevices.Create(nDevices);
        mobilityEd.Install(endDevices);
    }

    /************************
     *  Create Net Devices  *
     ************************/

    /* Csma between gateways and tap-bridge (represented by exitnode) */
    {
        NodeContainer csmaNodes(NodeContainer(exitnode), gateways);

        CsmaHelper csma;
        csma.SetChannelAttribute("DataRate", DataRateValue(DataRate(5000000)));
        csma.SetChannelAttribute("Delay", TimeValue(MilliSeconds(2)));
        csma.SetDeviceAttribute("Mtu", UintegerValue(1500));
        auto csmaNetDevs = csma.Install(csmaNodes);

        InternetStackHelper internet;
        internet.Install(csmaNodes);

        Ipv4AddressHelper addresses;
        addresses.SetBase("10.1.2.0", "255.255.255.0");
        addresses.Assign(csmaNetDevs);

        Ipv4GlobalRoutingHelper::PopulateRoutingTables();
    }

    ///////////////// Attach a tap-bridge to the outside world on the server csma device
    TapBridgeHelper tapBridge;
    tapBridge.SetAttribute("Mode", StringValue("ConfigureLocal"));
    tapBridge.SetAttribute("DeviceName", StringValue(tapName));
    tapBridge.Install(exitnode, exitnode->GetDevice(0));

    /* Radio side (between end devices and gateways) */
    LorawanHelper helper;
    NetDeviceContainer gwNetDev;
    {
        // Physical layer settings
        LoraPhyHelper phyHelper;
        phyHelper.SetInterference("IsolationMatrix", EnumValue(sirMap.at(sir)));
        phyHelper.SetChannel(channel);

        // LoraDeviceAddressGenerator: enables full parallelism between ELoRa instances
        uint8_t nwkId = RngSeedManager::GetRun();
        auto addrGen = CreateObject<LoraDeviceAddressGenerator>(nwkId);

        // MAC layer settings
        LorawanMacHelper macHelper;
        macHelper.SetRegion(LorawanMacHelper::EU);
        macHelper.SetAddressGenerator(addrGen);

        // Legitimate gateway
        phyHelper.SetType("ns3::GatewayLoraPhy");
        macHelper.SetType("ns3::GatewayLorawanMac");
        gwNetDev = helper.Install(phyHelper, macHelper, gateways.Get(0));

        // Jammer gateways use the dedicated attacker MAC
        phyHelper.SetType("ns3::GatewayLoraPhy");
        macHelper.SetType("ns3::GatewayLorawanMacAttacker");
        helper.Install(phyHelper, macHelper, atkgateways);

        // End devices
        phyHelper.SetType("ns3::EndDeviceLoraPhy");
        macHelper.SetType("ns3::ClassAEndDeviceLorawanMac");
        helper.Install(phyHelper, macHelper, endDevices);
    }

    // The jammer forwarder requires a UDP socket factory on its node (same
    // contract as the legitimate UdpForwarderHelper). The jammer nodes are not
    // on the CSMA segment, so install the internet stack on them here.
    {
        InternetStackHelper internet;
        internet.Install(atkgateways);
    }

    /*************************
     *  Create Applications  *
     *************************/

    UdpForwarderHelper forwarderHelper;
    AtkForwarderHelper attackerForwarderHelper;
    {
        // Legitimate UDP forwarder, relaying to the real server through the tap bridge.
        forwarderHelper.SetAttribute("RemoteAddress", AddressValue(Ipv4Address("10.1.2.1")));
        forwarderHelper.SetAttribute("RemotePort", UintegerValue(destPort));
        forwarderHelper.Install(gateways.Get(0));

        // Jamming forwarders on the rogue gateways.
        attackerForwarderHelper.SetAttribute("RemoteAddress",
                                             AddressValue(Ipv4Address("192.1.2.1")));
        attackerForwarderHelper.SetAttribute("RemotePort", UintegerValue(2100));
        ApplicationContainer rogueApps = attackerForwarderHelper.Install(atkgateways);

        for (uint32_t i = 0; i < rogueApps.GetN(); ++i)
        {
            Ptr<AtkForwarder> forwarder = DynamicCast<AtkForwarder>(rogueApps.Get(i));
            NS_ABORT_MSG_IF(!forwarder, "Installed rogue application is not an AtkForwarder");
            forwarder->SetGatewayName("Rogue-GW-" + std::to_string(i + 1));
        }

        // Install traffic on the end devices.
        if (!real)
        {
            PeriodicSenderHelper appHelper;
            appHelper.SetPeriodGenerator(
                CreateObjectWithAttributes<ConstantRandomVariable>("Constant", DoubleValue(300.0)));
            appHelper.SetPacketSizeGenerator(
                CreateObjectWithAttributes<ConstantRandomVariable>("Constant", DoubleValue(22.0)));
            appHelper.Install(endDevices);
        }
        else
        {
            UrbanTrafficHelper appHelper;
            appHelper.SetDeviceGroups(Commercial);
            appHelper.Install(endDevices);
        }
    }

    /***************************
     *  Simulation and metrics *
     ***************************/

    ///////////////////// Signal handling
    OnInterrupt([](int signal) {
        ttsHelper.CloseConnection(signal);
        OnInterrupt(SIG_DFL); // avoid multiple executions
        exit(0);
    });

    ///////////////////// Register the tenant, gateways, and devices on the real server
    ttsHelper.SetApplication(app);
    ttsHelper.InitConnection(apiAddr, apiPort, token);
    ttsHelper.Register(NodeContainer(endDevices, gateways.Get(0)));

    // Initialize SF emulating the ADR algorithm, then add variance to path loss
    std::vector<int> devPerSF(1, nDevices);
    if (initializeSF)
    {
        devPerSF = LorawanMacHelper::SetSpreadingFactorsUp(endDevices, gateways, channel);
    }
    loss->SetNext(rayleigh);

#ifdef NS3_LOG_ENABLE
    PrintConfigSetup(nDevices, range, gatewayRings, devPerSF);
    helper.EnableSimulationTimePrinting(Seconds(3600));
#endif // NS3_LOG_ENABLE

    Config::ConnectWithoutContext(
        "/NodeList/*/DeviceList/0/$ns3::LoraNetDevice/Phy/$ns3::EndDeviceLoraPhy/EndDeviceState",
        MakeCallback(&OnStateChange));

    if (file)
    {
        helper.EnablePcap("lora", gwNetDev);
    }

    Simulator::Stop(Hours(1) * periods);

    Simulator::Run();
    Simulator::Destroy();

    return 0;
}
