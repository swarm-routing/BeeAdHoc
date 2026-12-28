// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: GPL-2.0-only
//
// The `beeadhoc` arm of routing-bench in `test.py -s beeadhoc`: built only
// beside routing-bench, as the arm is (CMakeLists.txt). The harness's energy
// accounting (RunContext::residualEnergy) reaches the scouts' info field as
// battery levels (#106), on a static chain 0 - 1 - 2 driven through the arm's
// hooks in the harness's order.
#include "ns3/basic-energy-source.h"
#include "ns3/beeadhoc-routing-protocol.h"
#include "ns3/energy-source-container.h"
#include "ns3/inet-socket-address.h"
#include "ns3/internet-stack-helper.h"
#include "ns3/ipv4-address-helper.h"
#include "ns3/node-container.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/routing-bench-arm.h"
#include "ns3/simple-channel.h"
#include "ns3/simple-net-device-helper.h"
#include "ns3/simple-net-device.h"
#include "ns3/simulator.h"
#include "ns3/socket.h"
#include "ns3/test.h"
#include "ns3/udp-socket-factory.h"

#include <cstdint>
#include <limits>
#include <optional>

namespace ns3 {
namespace bench {
void RegisterArms_beeadhoc();  // helper/beeadhoc-bench-arms.cc
}  // namespace bench
}  // namespace ns3

using namespace ns3;

TestCase* MakeBeeAdHocBenchArmTestCase();  // beeadhoc-test-suite.cc

namespace {

/// The harness's probe: node 1 at 40 % (level 4), node 2 at 12 % (level 1).
double Drained(uint32_t node) {
    return node == 0 ? 1.0 : node == 1 ? 0.40 : 0.12;
}

/// The harness's probe with its accounting off, or for a node it lacks.
double NoReading(uint32_t) {
    return std::numeric_limits<double>::quiet_NaN();
}

class ArmBatteryTestCase : public TestCase {
public:
    ArmBatteryTestCase() : TestCase("bench arm: the harness's battery reaches the scout's info") {}

private:
    void ScoutTx(uint8_t, bool broadcast, uint32_t info) {
        if (!broadcast && !m_returned) m_returned = info;
    }

    /// The info of the scout node 2 turned back: node 1's level in bits 3-5,
    /// node 2's own in bits 0-2. `full`: node 1 also has an ns-3 energy source.
    std::optional<uint32_t> Returned(double energyJ, double (*probe)(uint32_t), bool full = false) {
        m_returned.reset();
        RngSeedManager::SetSeed(1);
        RngSeedManager::SetRun(1);
        if (!bench::Registry().Has("beeadhoc")) bench::RegisterArms_beeadhoc();
        Ptr<bench::Arm> arm = bench::Registry().Make("beeadhoc");

        bench::RunContext run;
        run.nodes.Create(3);
        run.energyJ = energyJ;
        run.residualEnergy = probe;
        Ptr<SimpleChannel> channel = CreateObject<SimpleChannel>();
        run.devices = SimpleNetDeviceHelper().Install(run.nodes, channel);
        const auto a = DynamicCast<SimpleNetDevice>(run.devices.Get(0));
        const auto b = DynamicCast<SimpleNetDevice>(run.devices.Get(2));
        channel->BlackList(a, b);
        channel->BlackList(b, a);
        if (full) {
            auto source = CreateObject<energy::BasicEnergySource>();
            source->SetInitialEnergy(10.0);
            source->SetNode(run.nodes.Get(1));
            auto sources = CreateObject<energy::EnergySourceContainer>();
            sources->Add(source);
            run.nodes.Get(1)->AggregateObject(sources);
        }

        InternetStackHelper internet;
        arm->InstallRouting(internet, run);
        internet.Install(run.nodes);
        arm->AfterStack(run);
        arm->AssignStreams(run, 0);
        Ipv4AddressHelper address;
        address.SetBase("10.1.0.0", "255.255.255.0");
        const Ipv4InterfaceContainer ifs = address.Assign(run.devices);
        arm->AfterAddresses(run, ifs);

        run.nodes.Get(2)->GetObject<ns3::beeadhoc::RoutingProtocol>()->TraceConnectWithoutContext(
            "ScoutTx", MakeCallback(&ArmBatteryTestCase::ScoutTx, this));
        Ptr<Socket> socket = Socket::CreateSocket(run.nodes.Get(0), UdpSocketFactory::GetTypeId());
        socket->Connect(InetSocketAddress(ifs.GetAddress(2), 9));
        Simulator::Schedule(Seconds(1), [socket] { socket->Send(Create<Packet>(64)); });
        Simulator::Stop(Seconds(5));
        Simulator::Run();
        Simulator::Destroy();
        return m_returned;
    }

    void DoRun() override {
        constexpr uint32_t kNoReturn = ~0u;
        NS_TEST_EXPECT_MSG_EQ(Returned(20.0, &Drained).value_or(kNoReturn), (4u << 3) | 1u,
                              "relay at 40 %: level 4; destination at 12 %: level 1");
        NS_TEST_EXPECT_MSG_EQ(Returned(0.0, &Drained).value_or(kNoReturn), 077u,
                              "--energyJ=0: the probe is not valid, every level 7");
        NS_TEST_EXPECT_MSG_EQ(Returned(20.0, nullptr).value_or(kNoReturn), 077u,
                              "no probe: every level 7");
        NS_TEST_EXPECT_MSG_EQ(Returned(20.0, &NoReading).value_or(kNoReturn), 077u,
                              "a probe that reads NaN: no battery data, level 7");
        NS_TEST_EXPECT_MSG_EQ(Returned(20.0, &Drained, true).value_or(kNoReturn), (7u << 3) | 1u,
                              "a node's own energy source goes before the probe");
    }

    std::optional<uint32_t> m_returned;
};

}  // namespace

TestCase* MakeBeeAdHocBenchArmTestCase() {
    return new ArmBatteryTestCase;
}
