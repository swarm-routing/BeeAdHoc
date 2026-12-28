// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: GPL-2.0-only
//
// `test.py -s beeadhoc`. Needs ns-3.42+ (scoped TestCase::Duration).
//
// - core/'s tests (core/test/), one TestCase each, so the debug and sanitized
//   legs run them inside ns-3 as core.yml runs them alone;
// - the ns-3 scout header: roundtrip through a Packet with the byte layout
//   pinned, and a seeded fuzz of the decoder a received control payload goes
//   through (org rule 3); the route trailer after a UDP header and the swarm
//   payload, roundtrip, and a seeded fuzz of their readers;
// - the adapter on a static four-node 802.11b chain: a scout flooded and
//   returned, the packet that started it held and then sent, every packet
//   delivered over the source route 0 -> 1 -> 2 -> 3, and foreign foragers
//   left at the destination (INPUT chain); one-way traffic past SWARMSIZE
//   foreign foragers sends a swarm home;
// - the attributes (#107): one per core::Config field with the core's default,
//   and the values set reach the router and the decoders' caps;
// - the battery port: a relay draining an ns-3 energy source shows up, through
//   the EnergyMetricHook, as its 3-bit level in the returned scout's info;
// - beside routing-bench, its arm: the harness's energy accounting shows up in
//   the scout's info too (#106, beeadhoc-bench-arm-test.cc);
// - the node lifecycle (#99): a relay crashed or shut down and restarted keeps no
//   route, and delivery recovers; a node taken down, or down and up, from a sink
//   of each trace source keeps nothing of its old life (#412);
// - determinism: the same seed gives the same scout and delivery trace,
//   another seed another (org rule 5).
// Through the include path (core/, resolved past the contrib link), not
// "../../core/...": gcov would collapse that beside the link, not its target.
#include "test/beeadhoc-core-tests.h"
#include "../model/beeadhoc-header.h"

#include "ns3/basic-energy-source.h"
#include "ns3/beeadhoc-helper.h"
#include "ns3/beeadhoc-routing-protocol.h"
#include "ns3/inet-socket-address.h"
#include "ns3/internet-stack-helper.h"
#include "ns3/ipv4-address-helper.h"
#include "ns3/ipv4-l3-protocol.h"
#include "ns3/mobility-helper.h"
#include "ns3/simple-device-energy-model.h"
#include "ns3/simulator.h"
#include "ns3/socket.h"
#include "ns3/swarm-core-module.h"
#include "ns3/tcp-header.h"
#include "ns3/test.h"
#include "ns3/udp-header.h"
#include "ns3/udp-socket-factory.h"
#include "ns3/wifi-helper.h"
#include "ns3/yans-wifi-helper.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace ns3;

#ifdef BEEADHOC_BENCH_ARM
TestCase* MakeBeeAdHocBenchArmTestCase();  // beeadhoc-bench-arm-test.cc
#endif

using ::beeadhoc::core::Scout;
using ::beeadhoc::core::ScoutMode;

namespace {

/// One core/ test function, its failures reported through ns-3.
class BeeAdHocCoreTestCase : public TestCase {
public:
    explicit BeeAdHocCoreTestCase(const ::beeadhoc::core::test::NamedTest& t)
        : TestCase(std::string("core: ") + t.name), m_test(t) {}

private:
    void DoRun() override {
        ::beeadhoc::core::test::Checker c;
        m_test.run(c);
        // Each failure prints as "got <file:line: check>, expected ''".
        for (const auto& f : c.failures()) {
            NS_TEST_EXPECT_MSG_EQ(f, std::string(), "core check failed");
        }
    }

    ::beeadhoc::core::test::NamedTest m_test;
};

std::vector<uint8_t> Bytes(Ptr<const Packet> p) {
    std::vector<uint8_t> b(p->GetSize());
    if (!b.empty()) p->CopyData(b.data(), static_cast<uint32_t>(b.size()));
    return b;
}

Ptr<Packet> FromBytes(const std::vector<uint8_t>& b) {
    if (b.empty()) return Create<Packet>();  // data() may be null
    return Create<Packet>(b.data(), static_cast<uint32_t>(b.size()));
}

/// The readers at the default configuration's caps.
constexpr ::beeadhoc::core::Config kDefaultConfig{};
constexpr std::size_t kDefaultCap = ns3::beeadhoc::MaxRouteNodes(kDefaultConfig);

std::optional<Scout> DecodeScout(Ptr<const Packet> p) {
    return ns3::beeadhoc::DecodeScoutPacket(p, kDefaultCap);
}
std::optional<::beeadhoc::core::Swarm> DecodeSwarm(Ptr<const Packet> p) {
    return ns3::beeadhoc::DecodeSwarmPacket(p, kDefaultCap, kDefaultConfig.swarmSize);
}
std::optional<ns3::beeadhoc::RouteTrailerAt> ReadTrailer(Ptr<const Packet> p, uint8_t protocol) {
    return ns3::beeadhoc::ReadRouteTrailer(p, protocol, kDefaultCap);
}

Scout SampleScout() {
    Scout s;
    s.mode = ScoutMode::Backward;
    s.source = 0x0A010001;
    s.destination = 0x0A010004;
    s.id = 7;
    s.ttl = 2;
    s.info = 0x1FF;
    s.route = {0x0A010001, 0x0A010002, 0x0A010003, 0x0A010004};
    return s;
}

class HeaderRoundtripTestCase : public TestCase {
public:
    HeaderRoundtripTestCase() : TestCase("header: ScoutHeader roundtrip through a Packet") {}

private:
    void DoRun() override {
        Scout forward;
        forward.source = -2;
        forward.destination = 0x7FFFFFFF;
        forward.id = 0xFFFFFFFFu;
        forward.ttl = 255;
        forward.info = 0xFFFFFF;
        forward.route = {-2};
        const std::vector<Scout> scouts{SampleScout(), forward, Scout{}};
        for (const Scout& s : scouts) {
            Ptr<Packet> p = ns3::beeadhoc::MakeScoutPacket(s);
            const uint32_t size = static_cast<uint32_t>(Scout::kFixedWireSize + 4 * s.route.size());
            NS_TEST_ASSERT_MSG_EQ(p->GetSize(), size, "fixed part + 4 bytes per route node");
            NS_TEST_EXPECT_MSG_EQ(Bytes(p)[0], Scout::kWireVersion, "leading version byte");
            const auto decoded = DecodeScout(p);
            NS_TEST_ASSERT_MSG_EQ(decoded.has_value(), true, "decodes");
            NS_TEST_EXPECT_MSG_EQ((*decoded == s), true, "same scout back");
            ns3::beeadhoc::ScoutHeader h;
            NS_TEST_EXPECT_MSG_EQ(p->Copy()->RemoveHeader(h), size,
                                  "RemoveHeader consumes the scout");
            NS_TEST_EXPECT_MSG_EQ(h.IsValid(), true, "header valid");
            NS_TEST_EXPECT_MSG_EQ((h.Get() == s), true, "same scout through the header");
        }
        // The core's byte layout, little endian (core/beeadhoc-scout.h).
        Scout small = SampleScout();
        small.route = {0x0A010001, 0x0A010004};
        const auto b = Bytes(ns3::beeadhoc::MakeScoutPacket(small));
        const std::vector<uint8_t> want{1, 2,    0x01, 0x00, 0x01, 0x0A, 0x04, 0x00, 0x01, 0x0A,
                                        7, 0,    0,    0,    2,    0xFF, 0x01, 0,    0,    2,
                                        0, 0x01, 0x00, 0x01, 0x0A, 0x04, 0x00, 0x01, 0x0A};
        NS_TEST_EXPECT_MSG_EQ((b == want), true, "wire layout");
        // A wrong version through the header: decoded as invalid, not trusted.
        std::vector<uint8_t> bad = want;
        bad[0] = Scout::kWireVersion + 1;
        ns3::beeadhoc::ScoutHeader h;
        FromBytes(bad)->RemoveHeader(h);
        NS_TEST_EXPECT_MSG_EQ(h.IsValid(), false, "a wrong version is invalid");
        // A route count past the bytes left: reads what is there, invalid.
        std::vector<uint8_t> cut(want.begin(), want.begin() + 25);
        ns3::beeadhoc::ScoutHeader c;
        NS_TEST_EXPECT_MSG_EQ(FromBytes(cut)->RemoveHeader(c), 25u, "reads what is left");
        NS_TEST_EXPECT_MSG_EQ(c.IsValid(), false, "a truncated route is invalid");
        std::ostringstream os;
        h.Print(os);
        c.Print(os);
        ns3::beeadhoc::ScoutHeader(small).Print(os);
        NS_TEST_EXPECT_MSG_NE(os.str().find("SCOUT-BWD"), std::string::npos, "prints");

        // The route trailer through a UDP datagram: right after the UDP
        // header, so the ports read as before; stripped, the datagram as it was.
        ::beeadhoc::core::RouteTrailer t;
        t.route = {1, 2, 3, 4};
        t.info = 0x3F;
        t.piggyback = ::beeadhoc::core::RouteTrailer::Piggyback{{1, 2, 4}, 0x1FF};
        Ptr<Packet> datagram = Create<Packet>(64);
        UdpHeader udp;
        udp.SetSourcePort(49153);
        udp.SetDestinationPort(9);
        datagram->AddHeader(udp);
        const std::vector<uint8_t> plain = Bytes(datagram);
        Ptr<Packet> d = ns3::beeadhoc::AddRouteTrailer(datagram, 17, t);
        NS_TEST_EXPECT_MSG_EQ(d->GetSize(), datagram->GetSize() + t.wireSize(), "trailer bytes on");
        UdpHeader first;
        d->PeekHeader(first);
        NS_TEST_EXPECT_MSG_EQ(first.GetDestinationPort(), 9u, "the UDP header stays first");
        NS_TEST_EXPECT_MSG_EQ(Bytes(d)[8], ::beeadhoc::core::RouteTrailer::kWireVersion,
                              "the trailer right after it");
        const auto read = ReadTrailer(d, 17);
        NS_TEST_ASSERT_MSG_EQ(read.has_value(), true, "the trailer reads back");
        NS_TEST_EXPECT_MSG_EQ((read->trailer == t), true, "the same trailer");
        NS_TEST_EXPECT_MSG_EQ(read->size, static_cast<uint32_t>(t.wireSize()), "its size");
        NS_TEST_EXPECT_MSG_EQ((Bytes(ns3::beeadhoc::StripRouteTrailer(d, 17, read->size)) == plain),
                              true, "stripped: the datagram as it was");
        ns3::beeadhoc::RouteTrailerHeader th(t);
        th.Print(os);

        // A swarm through a control payload: kind 3, not a scout.
        ::beeadhoc::core::Swarm sw;
        sw.source = 4;
        sw.destination = 1;
        sw.route = {4, 3, 2, 1};
        sw.foragers = {{{1, 2, 3, 4}, 0x1FF}};
        Ptr<Packet> sp = ns3::beeadhoc::MakeSwarmPacket(sw);
        NS_TEST_EXPECT_MSG_EQ(Bytes(sp)[1], ::beeadhoc::core::kSwarmKind, "the swarm's kind byte");
        const auto swBack = DecodeSwarm(sp);
        NS_TEST_EXPECT_MSG_EQ((swBack.has_value() && *swBack == sw), true, "the same swarm");
        NS_TEST_EXPECT_MSG_EQ(DecodeScout(sp).has_value(), false, "not a scout");
    }
};

/// The header path (#97): ScoutHeader and RouteTrailerHeader write through
/// BufferWireWriter and read through ReadWireBytes into stack buffers, the
/// swarm payload through a FixedWireWriter; the bytes are core/'s vector
/// encoders', at every size up to the caps and past them.
class HeaderWriterPathTestCase : public TestCase {
public:
    HeaderWriterPathTestCase()
        : TestCase("header: the writer path gives the vector encoders' bytes (#97)") {}

private:
    void DoRun() override {
        namespace core = ::beeadhoc::core;
        const std::size_t cap = kDefaultCap;
        auto route = [](std::size_t n) {
            std::vector<core::NodeAddress> r;
            for (std::size_t i = 0; i < n; ++i)
                r.push_back(static_cast<core::NodeAddress>(0x0A010001 + i));
            return r;
        };

        for (std::size_t n : {std::size_t{0}, std::size_t{1}, std::size_t{4}, cap}) {
            Scout s = SampleScout();
            s.route = route(n);
            const std::vector<uint8_t> want = core::encodeScout(s);
            NS_TEST_EXPECT_MSG_EQ((Bytes(ns3::beeadhoc::MakeScoutPacket(s)) == want), true,
                                  "scout: Serialize writes encodeScout's bytes");
            ns3::beeadhoc::ScoutHeader h;
            Ptr<Packet> p = FromBytes(want);
            p->AddAtEnd(Create<Packet>(5));  // a payload after it is not read
            NS_TEST_EXPECT_MSG_EQ(p->RemoveHeader(h), want.size(), "scout: its bytes consumed");
            NS_TEST_EXPECT_MSG_EQ((h.IsValid() && h.Get() == s), true, "scout: read back");
            const auto d = DecodeScout(FromBytes(want));
            NS_TEST_EXPECT_MSG_EQ((d.has_value() && *d == s), true, "scout: decoded");
        }
        {
            // One node past the cap: refused. The header has no configuration
            // and takes it; past any MaxHops the count's bytes are consumed,
            // invalid.
            Scout s = SampleScout();
            s.route = route(cap + 1);
            std::vector<uint8_t> over = core::encodeScout(s);
            NS_TEST_EXPECT_MSG_EQ(DecodeScout(FromBytes(over)).has_value(), false,
                                  "over the cap: no scout");
            s.route = route(ns3::beeadhoc::kRouteNodesLimit + 1);
            over = core::encodeScout(s);
            ns3::beeadhoc::ScoutHeader h;
            NS_TEST_EXPECT_MSG_EQ(FromBytes(over)->RemoveHeader(h), over.size(),
                                  "over the limit: the announced bytes consumed");
            NS_TEST_EXPECT_MSG_EQ(h.IsValid(), false, "over the limit: invalid");
        }

        for (std::size_t n : {std::size_t{2}, cap}) {
            for (bool piggyback : {false, true}) {
                core::RouteTrailer t;
                t.route = route(n);
                t.info = 0x2A;
                if (piggyback) t.piggyback = core::RouteTrailer::Piggyback{route(n), 0x1FF};
                const std::vector<uint8_t> want = core::encodeTrailer(t);
                Ptr<Packet> datagram = Create<Packet>(16);
                datagram->AddHeader(UdpHeader());
                const std::vector<uint8_t> b =
                    Bytes(ns3::beeadhoc::AddRouteTrailer(datagram, 17, t));
                NS_TEST_EXPECT_MSG_EQ((b.size() == 8 + want.size() + 16 &&
                                       std::equal(want.begin(), want.end(), b.begin() + 8)),
                                      true, "trailer: Serialize writes encodeTrailer's bytes");
                Ptr<Packet> raw = FromBytes(want);
                raw->AddAtEnd(Create<Packet>(16));
                const auto read = ReadTrailer(raw, 6);
                NS_TEST_EXPECT_MSG_EQ(
                    (read.has_value() && read->trailer == t && read->size == want.size()), true,
                    "trailer: read at the front of a non-UDP payload");
                ns3::beeadhoc::RouteTrailerHeader h;
                NS_TEST_EXPECT_MSG_EQ(raw->RemoveHeader(h), want.size(), "trailer: consumed");
                NS_TEST_EXPECT_MSG_EQ((h.IsValid() && h.Get() == t), true, "trailer: read back");
            }
        }
        NS_TEST_EXPECT_MSG_EQ(ReadTrailer(Create<Packet>(7), 17).has_value(), false,
                              "a UDP payload shorter than a UDP header has no trailer");

        const std::size_t swarmSize = core::Config{}.swarmSize;
        for (std::size_t k : {std::size_t{0}, std::size_t{1}, swarmSize, swarmSize + 1}) {
            core::Swarm sw;
            sw.source = 4;
            sw.destination = 1;
            sw.route = route(cap);
            sw.foragers.assign(k, core::Swarm::Cargo{route(cap), 0x1FF});
            const std::vector<uint8_t> want = core::encodeSwarm(sw);
            NS_TEST_EXPECT_MSG_EQ((Bytes(ns3::beeadhoc::MakeSwarmPacket(sw)) == want), true,
                                  "swarm: encodeSwarm's bytes, past the decoders' cap too");
            const auto d = DecodeSwarm(FromBytes(want));
            NS_TEST_EXPECT_MSG_EQ((d.has_value() && *d == sw), k <= swarmSize,
                                  "swarm: decoded up to SWARMSIZE foragers, refused past it");
        }
    }
};

/// #107: the decoders take the configured caps, one MaxHops for all three.
class HeaderCapsTestCase : public TestCase {
public:
    HeaderCapsTestCase() : TestCase("header: the readers' caps follow MaxHops and SwarmSize") {}

private:
    void DoRun() override {
        namespace core = ::beeadhoc::core;
        namespace bee = ns3::beeadhoc;
        for (int maxHops : {2, 11, static_cast<int>(bee::kMaxHopsLimit)}) {
            core::Config config;
            config.maxHops = maxHops;
            const std::size_t cap = bee::MaxRouteNodes(config);
            NS_TEST_EXPECT_MSG_EQ(cap, static_cast<std::size_t>(maxHops) + 1, "MaxHops + 1 nodes");
            for (std::size_t n : {cap, cap + 1}) {
                std::vector<core::NodeAddress> route(n);
                for (std::size_t i = 0; i < n; ++i)
                    route[i] = static_cast<core::NodeAddress>(i + 1);
                const bool fits = n == cap;
                Scout s = SampleScout();
                s.route = route;
                const auto scout = bee::DecodeScoutPacket(bee::MakeScoutPacket(s), cap);
                NS_TEST_EXPECT_MSG_EQ(scout.has_value(), fits, "scout: accepted up to the cap");
                if (scout) NS_TEST_EXPECT_MSG_EQ((*scout == s), true, "the same scout");
                core::RouteTrailer t;
                t.route = route;
                t.piggyback = core::RouteTrailer::Piggyback{route, 7};
                Ptr<Packet> datagram = Create<Packet>(16);
                datagram->AddHeader(UdpHeader());
                const auto read =
                    bee::ReadRouteTrailer(bee::AddRouteTrailer(datagram, 17, t), 17, cap);
                NS_TEST_EXPECT_MSG_EQ(read.has_value(), fits, "trailer: accepted up to the cap");
                if (read) NS_TEST_EXPECT_MSG_EQ((read->trailer == t), true, "the same trailer");
                // More foragers than SWARMSIZE's default: past the stack buffer.
                core::Swarm sw;
                sw.source = 4;
                sw.destination = 1;
                sw.route = route;
                sw.foragers.assign(30, core::Swarm::Cargo{route, 7});
                Ptr<Packet> sp = bee::MakeSwarmPacket(sw);
                const auto swarm = bee::DecodeSwarmPacket(sp, cap, 30);
                NS_TEST_EXPECT_MSG_EQ(swarm.has_value(), fits, "swarm: accepted up to the cap");
                if (swarm) NS_TEST_EXPECT_MSG_EQ((*swarm == sw), true, "the same swarm");
                config.swarmSize = 30;
                if (fits)
                    NS_TEST_EXPECT_MSG_EQ(sp->GetSize(), bee::MaxSwarmSize(config),
                                          "MaxSwarmSize is this swarm's size");
                NS_TEST_EXPECT_MSG_EQ(bee::DecodeSwarmPacket(sp, cap, 29).has_value(), false,
                                      "a swarm past SwarmSize");
            }
        }
    }
};

/// SplitMix64, as core/'s tests: the same bytes on every platform.
uint64_t Mix(uint64_t& s) {
    uint64_t z = (s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

class HeaderFuzzTestCase : public TestCase {
public:
    HeaderFuzzTestCase()
        : TestCase("header: seeded fuzz of the scout, swarm and route-trailer readers") {}

private:
    void DoRun() override {
        uint64_t s = 0xBEE5;
        const std::vector<uint8_t> valid = ::beeadhoc::core::encodeScout(SampleScout());
        uint32_t accepted = 0;
        for (int i = 0; i < 4000; ++i) {
            std::vector<uint8_t> b;
            if (i % 2 == 0) {
                // Random bytes, 0 to 63 long.
                b.resize(Mix(s) % 64);
                for (auto& x : b)
                    x = static_cast<uint8_t>(Mix(s));
                if (!b.empty() && i % 4 == 0) b[0] = Scout::kWireVersion;
            } else {
                // A valid scout with one byte changed, cut short or extended.
                b = valid;
                b[Mix(s) % b.size()] = static_cast<uint8_t>(Mix(s));
                const uint64_t shape = Mix(s) % 3;
                if (shape == 1) b.resize(Mix(s) % b.size());
                if (shape == 2) b.push_back(static_cast<uint8_t>(Mix(s)));
            }
            const auto scout = DecodeScout(FromBytes(b));
            ns3::beeadhoc::ScoutHeader h;  // the header path must not overrun either
            FromBytes(b)->RemoveHeader(h);
            if (!scout) continue;
            ++accepted;
            // Whatever is accepted is exactly one canonical scout.
            NS_TEST_ASSERT_MSG_EQ((::beeadhoc::core::encodeScout(*scout) == b), true,
                                  "accepted bytes re-encode identically");
            NS_TEST_ASSERT_MSG_EQ(h.IsValid(), true, "the header accepts it too");
        }
        NS_TEST_EXPECT_MSG_GT(accepted, 0u, "the fuzz reaches the accepting path");

        // The data packet's trailer and the swarm: the other two readers a
        // received packet goes through.
        ::beeadhoc::core::RouteTrailer tr;
        tr.route = {1, 2, 3};
        tr.piggyback = ::beeadhoc::core::RouteTrailer::Piggyback{{1, 3}, 7};
        const std::vector<uint8_t> trailer = ::beeadhoc::core::encodeTrailer(tr);
        ::beeadhoc::core::Swarm sw;
        sw.source = 3;
        sw.destination = 1;
        sw.route = {3, 2, 1};
        sw.foragers = {{{1, 2, 3}, 0x3F}, {{1, 3}, 0}};
        const std::vector<uint8_t> swarm = ::beeadhoc::core::encodeSwarm(sw);
        uint32_t trailers = 0;
        uint32_t swarms = 0;
        for (int i = 0; i < 6000; ++i) {
            const std::vector<uint8_t>& seed = (i % 2 == 0) ? trailer : swarm;
            std::vector<uint8_t> b;
            if (i % 3 == 0) {
                b.resize(Mix(s) % 80);
                for (auto& x : b)
                    x = static_cast<uint8_t>(Mix(s));
            } else {
                b = seed;
                b[Mix(s) % b.size()] = static_cast<uint8_t>(Mix(s));
                const uint64_t shape = Mix(s) % 3;
                if (shape == 1) b.resize(Mix(s) % b.size());
                if (shape == 2) b.push_back(static_cast<uint8_t>(Mix(s)));
            }
            if (const auto t = ReadTrailer(FromBytes(b), 0)) {
                ++trailers;
                const auto again = ::beeadhoc::core::encodeTrailer(t->trailer);
                NS_TEST_ASSERT_MSG_EQ(again.size(), t->size, "the size read is the encoded size");
                NS_TEST_ASSERT_MSG_EQ(
                    (std::vector<uint8_t>(b.begin(), b.begin() + t->size) == again), true,
                    "an accepted trailer re-encodes identically");
            }
            ns3::beeadhoc::RouteTrailerHeader th;  // the header path must not overrun either
            FromBytes(b)->RemoveHeader(th);
            if (const auto w = DecodeSwarm(FromBytes(b))) {
                ++swarms;
                NS_TEST_ASSERT_MSG_EQ((::beeadhoc::core::encodeSwarm(*w) == b), true,
                                      "an accepted swarm re-encodes identically");
            }
        }
        NS_TEST_EXPECT_MSG_GT(trailers, 0u, "the trailer fuzz reaches the accepting path");
        NS_TEST_EXPECT_MSG_GT(swarms, 0u, "the swarm fuzz reaches the accepting path");
        NS_TEST_EXPECT_MSG_EQ(DecodeScout(Create<Packet>()).has_value(), false, "empty payload");
        std::vector<uint8_t> trailing = valid;
        trailing.push_back(0);
        NS_TEST_EXPECT_MSG_EQ(DecodeScout(FromBytes(trailing)).has_value(), false, "trailing byte");
        std::vector<uint8_t> mode = valid;
        mode[1] = 3;
        NS_TEST_EXPECT_MSG_EQ(DecodeScout(FromBytes(mode)).has_value(), false, "unknown mode");
        Scout longRoute = SampleScout();
        longRoute.route.assign(kDefaultCap + 1, 5);
        NS_TEST_EXPECT_MSG_EQ(DecodeScout(ns3::beeadhoc::MakeScoutPacket(longRoute)).has_value(),
                              false, "a route past MaxHops + 1 nodes");
    }
};

// --- the adapter on a chain ------------------------------------------------------

constexpr uint16_t kDataPort = 9;
/// Node 1's packets in a lifecycle run; node 0's are 64 bytes.
constexpr uint32_t kRelayBytes = 65;

/// What one chain run observed.
struct ChainRun {
    std::vector<std::string> trace;      ///< scout sends and data receptions, in order
    std::vector<uint32_t> returnedInfo;  ///< info of the destination's backward scouts
    uint32_t sent = 0;
    uint32_t received = 0;
    uint64_t forward = 0;   ///< forward scouts sent (source and relays)
    uint64_t backward = 0;  ///< backward scouts sent (each hop back)
    DeferredQueueStats queue0;
    uint32_t foragers0 = 0;               ///< node 0's foragers for node 3 after the run
    uint32_t foragers3 = 0;               ///< node 3's (foreign) foragers for node 0 after the run
    std::vector<uint32_t> relayForagers;  ///< node 1's, before and after each operation
    std::vector<Time> sourceRx, relayRx;  ///< deliveries of node 0's and node 1's packets
    uint32_t swarms = 0;                  ///< swarms sent or relayed
    uint32_t swarmForagers = 0;
    int ackPiggybacks = -1;  ///< the late ACK's piggybacked foragers; -1: not sent
    // The base's trace sources, when the run connected them (#54).
    uint32_t controlTx = 0;
    uint32_t controlRx = 0;
    uint32_t routeAdded = 0;
    uint32_t dataDecisions = 0;
    uint32_t stateSizes = 0;
    std::string kindForward, kindBackward, kindSwarm;
    Time downAt;                    ///< when Chain::downFrom took its node down
    uint32_t heldWhileDown = 0;     ///< foragers, searches and packets it held before Start
    uint32_t strayFrames = 0;       ///< and IPv4 packets it sent at that instant, once down
    uint32_t heldAfterRestart = 0;  ///< and right after a Start from the same sink
};

class Chain {
public:
    /// Node 1 also sends to the destination, and takes these operations at
    /// these times (#99).
    std::vector<std::pair<Time, SwarmLifecycleOp>> lifecycle;
    uint32_t nodeCount = 4;  ///< the last one is the destination
    /// Set on every node's protocol through BeeAdHocHelper::Set.
    std::vector<std::pair<std::string, Ptr<const AttributeValue>>> attributes;
    /// Just before the end: flip PiggybackOnTcpAcksOnly at the destination,
    /// then have it originate one TCP ACK to node 0 (ChainRun::ackPiggybacks).
    bool lateSwitch = false;
    /// From a sink of trace source `on` of node `node`, at its `report`-th
    /// report, take that node down (`op`) and start it again `downFor` seconds
    /// later, or, at 0, from the same sink (#412).
    struct DownFrom {
        std::string on;
        uint32_t node = 0;
        uint32_t report = 1;
        SwarmLifecycleOp op = SwarmLifecycleOp::Crash;
        double downFor = 0.0;
    };
    std::optional<DownFrom> downFrom;

    /// `drainRelay`: give node 1 a 10 J battery drained at 8 J/s until
    /// t = 0.85 s (the source's first update, at 0.1 s, starts the draw), so
    /// 4 J, 40 %, is left when the first scout passes at t = 1 s.
    ChainRun Run(uint32_t seed, uint32_t packets, bool drainRelay = false, bool observe = false) {
        SwarmCoreSeed(seed);
        NodeContainer nodes;
        nodes.Create(nodeCount);
        const uint32_t last = nodeCount - 1;
        m_last = std::to_string(last);
        MobilityHelper mobility;
        Ptr<ListPositionAllocator> pos = CreateObject<ListPositionAllocator>();
        for (uint32_t i = 0; i < nodeCount; ++i)
            pos->Add(Vector(200.0 * i, 0.0, 0.0));
        mobility.SetPositionAllocator(pos);
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        mobility.Install(nodes);

        WifiHelper wifi;
        wifi.SetStandard(WIFI_STANDARD_80211b);
        wifi.SetRemoteStationManager("ns3::ConstantRateWifiManager", "DataMode",
                                     StringValue("DsssRate2Mbps"), "ControlMode",
                                     StringValue("DsssRate1Mbps"));
        YansWifiChannelHelper channel;
        channel.SetPropagationDelay("ns3::ConstantSpeedPropagationDelayModel");
        channel.AddPropagationLoss("ns3::RangePropagationLossModel", "MaxRange",
                                   DoubleValue(250.0));
        YansWifiPhyHelper phy;
        phy.SetChannel(channel.Create());
        WifiMacHelper mac;
        mac.SetType("ns3::AdhocWifiMac");
        NetDeviceContainer devs = wifi.Install(phy, mac, nodes);

        BeeAdHocHelper bee;
        for (const auto& [name, value] : attributes)
            bee.Set(name, *value);
        bee.Install(nodes);
        if (drainRelay) {
            Ptr<energy::BasicEnergySource> battery = CreateObject<energy::BasicEnergySource>();
            battery->SetInitialEnergy(10.0);
            battery->SetSupplyVoltage(1.0);
            battery->SetEnergyUpdateInterval(Seconds(0.1));
            battery->SetNode(nodes.Get(1));
            // Aggregated, so the node's disposal disposes the source and its
            // device model (they hold each other) at Simulator::Destroy.
            nodes.Get(1)->AggregateObject(battery);
            Ptr<energy::SimpleDeviceEnergyModel> load =
                CreateObject<energy::SimpleDeviceEnergyModel>();
            load->SetEnergySource(battery);
            load->SetNode(nodes.Get(1));
            battery->AppendDeviceEnergyModel(load);
            load->SetCurrentA(8.0);
            Simulator::Schedule(Seconds(0.85), &energy::SimpleDeviceEnergyModel::SetCurrentA, load,
                                0.0);
            CreateObject<EnergyMetricHook>()->Install(Ptr<energy::EnergySource>(battery));
        }
        Ipv4AddressHelper a;
        a.SetBase("10.1.0.0", "255.255.255.0");
        Ipv4InterfaceContainer ifs = a.Assign(devs);
        // Every stream pinned, so a second run in this process draws as the first.
        int64_t stream = bee.AssignStreams(nodes, 0);
        stream += WifiHelper::AssignStreams(devs, stream);
        InternetStackHelper().AssignStreams(nodes, stream);

        m_run = ChainRun{};
        for (uint32_t i = 0; i < nodeCount; ++i) {
            Proto(nodes.Get(i))
                ->TraceConnect("ScoutTx", std::to_string(i), MakeCallback(&Chain::ScoutTx, this));
            Proto(nodes.Get(i))
                ->TraceConnect("SwarmTx", std::to_string(i), MakeCallback(&Chain::SwarmTx, this));
            if (observe) {
                auto p = Proto(nodes.Get(i));
                p->TraceConnectWithoutContext("ControlTx", MakeCallback(&Chain::ControlTx, this));
                p->TraceConnectWithoutContext("ControlRx", MakeCallback(&Chain::ControlRx, this));
                p->TraceConnectWithoutContext("RouteChanged",
                                              MakeCallback(&Chain::RouteChanged, this));
                p->TraceConnectWithoutContext("DataDecision",
                                              MakeCallback(&Chain::DataDecision, this));
                p->TraceConnectWithoutContext("StateSize", MakeCallback(&Chain::StateSize, this));
            }
        }
        if (downFrom) ConnectDownFrom(nodes.Get(downFrom->node), ifs);
        Ptr<Socket> sink = Socket::CreateSocket(nodes.Get(last), UdpSocketFactory::GetTypeId());
        sink->Bind(InetSocketAddress(Ipv4Address::GetAny(), kDataPort));
        sink->SetRecvCallback(MakeCallback(&Chain::Receive, this));
        m_src = Socket::CreateSocket(nodes.Get(0), UdpSocketFactory::GetTypeId());
        m_dst = ifs.GetAddress(last);
        for (uint32_t k = 0; k < packets; ++k) {
            Simulator::Schedule(Seconds(1.0 + 0.5 * k), &Chain::Send, this);
        }
        if (!lifecycle.empty()) {
            m_relay = Socket::CreateSocket(nodes.Get(1), UdpSocketFactory::GetTypeId());
            for (uint32_t k = 0; k < packets; ++k)
                Simulator::Schedule(Seconds(1.2 + 0.5 * k), &Chain::RelaySend, this);
            for (const auto& [at, op] : lifecycle) {
                Simulator::Schedule(at, &Chain::NoteRelay, this, nodes.Get(1));
                SwarmLifecycleHelper().Schedule(at, nodes.Get(1), op);
                Simulator::Schedule(at, &Chain::NoteRelay, this, nodes.Get(1));
            }
        }
        if (lateSwitch)
            Simulator::Schedule(Seconds(1.9 + 0.5 * packets), &Chain::SwitchThenAck, this,
                                nodes.Get(last), ifs.GetAddress(0));
        Simulator::Stop(Seconds(2.0 + 0.5 * packets));
        Simulator::Run();
        m_run.queue0 = Proto(nodes.Get(0))->GetDeferredQueue()->Stats();
        m_run.foragers0 = Proto(nodes.Get(0))->Foragers(m_dst);
        m_run.foragers3 = Proto(nodes.Get(last))->Foragers(ifs.GetAddress(0));
        m_run.kindForward = Proto(nodes.Get(0))->KindName(static_cast<uint8_t>(ScoutMode::Forward));
        m_run.kindBackward =
            Proto(nodes.Get(0))->KindName(static_cast<uint8_t>(ScoutMode::Backward));
        m_run.kindSwarm = Proto(nodes.Get(0))->KindName(::beeadhoc::core::kSwarmKind);
        m_src = nullptr;
        m_relay = nullptr;
        Simulator::Destroy();
        return m_run;
    }

private:
    static Ptr<ns3::beeadhoc::RoutingProtocol> Proto(Ptr<Node> n) {
        return n->GetObject<ns3::beeadhoc::RoutingProtocol>();
    }
    void ScoutTx(std::string node, uint8_t mode, bool broadcast, uint32_t info) {
        if (mode == static_cast<uint8_t>(ScoutMode::Forward)) {
            ++m_run.forward;
        } else {
            ++m_run.backward;
            if (node == m_last) m_run.returnedInfo.push_back(info);
        }
        std::ostringstream os;
        os << Simulator::Now().GetNanoSeconds() << " n" << node << " tx mode=" << int{mode}
           << (broadcast ? " bcast" : " ucast") << " info=" << info;
        m_run.trace.push_back(os.str());
    }
    void SwarmTx(std::string node, uint32_t foragers) {
        ++m_run.swarms;
        if (node == m_last) m_run.swarmForagers += foragers;
        std::ostringstream os;
        os << Simulator::Now().GetNanoSeconds() << " n" << node << " tx swarm=" << foragers;
        m_run.trace.push_back(os.str());
    }
    void ControlTx(uint8_t, bool, uint32_t) { ++m_run.controlTx; }
    void ControlRx(uint8_t, uint32_t) { ++m_run.controlRx; }
    void RouteChanged(Ipv4Address, Ipv4Address, bool added) {
        if (added) ++m_run.routeAdded;
    }
    void DataDecision(Ipv4Address, swarm::core::RouteAction) { ++m_run.dataDecisions; }
    void StateSize(uint32_t, uint32_t) { ++m_run.stateSizes; }
    void Send() {
        ++m_run.sent;
        m_src->SendTo(Create<Packet>(64), 0, InetSocketAddress(m_dst, kDataPort));
    }
    void RelaySend() {
        m_relay->SendTo(Create<Packet>(kRelayBytes), 0, InetSocketAddress(m_dst, kDataPort));
    }
    void NoteRelay(Ptr<Node> relay) {
        m_run.relayForagers.push_back(Proto(relay)->Foragers(m_dst));
    }
    void ConnectDownFrom(Ptr<Node> node, const Ipv4InterfaceContainer& ifs) {
        ns3::beeadhoc::RoutingProtocol* p = PeekPointer(Proto(node));
        std::vector<Ipv4Address> all;  // not `ifs`: its Ptrs would hold the node
        for (uint32_t i = 0; i < ifs.GetN(); ++i)
            all.push_back(ifs.GetAddress(i));
        const auto held = [p, all]() {
            uint32_t n = p->GetDeferredQueue()->Size();
            for (const Ipv4Address& a : all)
                n += p->Foragers(a) + (p->Searching(a) ? 1 : 0);
            return n;
        };
        const auto report = [this, p, held, seen = std::make_shared<uint32_t>(0)]() {
            if (++*seen != downFrom->report) return;
            m_run.downAt = Simulator::Now();
            downFrom->op == SwarmLifecycleOp::Crash ? p->Crash() : p->Shutdown();
            if (downFrom->downFor > 0) {
                Simulator::Schedule(Seconds(downFrom->downFor), [this, p, held]() {
                    m_run.heldWhileDown = held();
                    p->Start();
                });
                return;
            }
            p->Start();
            // Before any other event: what the interrupted call left behind.
            Simulator::ScheduleNow([this, held]() { m_run.heldAfterRestart = held(); });
        };
        node->GetObject<Ipv4L3Protocol>()->TraceConnectWithoutContext(
            "Tx", Callback<void, Ptr<const Packet>, Ptr<Ipv4>, uint32_t>(
                      [this](Ptr<const Packet>, Ptr<Ipv4>, uint32_t) {
                          if (!m_run.downAt.IsZero() && Simulator::Now() == m_run.downAt)
                              ++m_run.strayFrames;
                      }));
        const std::string& on = downFrom->on;
        const bool connected =
            on == "ControlTx" || on == "ScoutTx"
                ? p->TraceConnectWithoutContext(
                      on, Callback<void, uint8_t, bool, uint32_t>(
                              [report](uint8_t, bool, uint32_t) { report(); }))
            : on == "SwarmTx" ? p->TraceConnectWithoutContext(
                                    on, Callback<void, uint32_t>([report](uint32_t) { report(); }))
            : on == "ControlRx"
                ? p->TraceConnectWithoutContext(on, Callback<void, uint8_t, uint32_t>(
                                                        [report](uint8_t, uint32_t) { report(); }))
            : on == "RouteChanged"
                ? p->TraceConnectWithoutContext(
                      on, Callback<void, Ipv4Address, Ipv4Address, bool>(
                              [report](Ipv4Address, Ipv4Address, bool) { report(); }))
            : on == "DataDecision"
                ? p->TraceConnectWithoutContext(
                      on, Callback<void, Ipv4Address, swarm::core::RouteAction>(
                              [report](Ipv4Address, swarm::core::RouteAction) { report(); }))
                : p->TraceConnectWithoutContext(on,
                                                Callback<void, uint32_t, uint32_t>(
                                                    [report](uint32_t, uint32_t) { report(); }));
        NS_ABORT_MSG_UNLESS(connected, "no trace source " << on);
    }
    void SwitchThenAck(Ptr<Node> node, Ipv4Address to) {
        Ptr<ns3::beeadhoc::RoutingProtocol> p = Proto(node);
        BooleanValue on;
        p->GetAttribute("PiggybackOnTcpAcksOnly", on);
        p->SetAttribute("PiggybackOnTcpAcksOnly", BooleanValue(!on.Get()));
        TcpHeader tcp;
        tcp.SetFlags(TcpHeader::ACK);
        Ptr<Packet> ack = Create<Packet>();
        ack->AddHeader(tcp);
        Ipv4Header h;
        h.SetSource(m_dst);
        h.SetDestination(to);
        h.SetProtocol(6);
        h.SetTtl(64);
        // As RouteOutput hands it back: through the loopback device.
        p->RouteInput(
            ack, h, node->GetObject<Ipv4>()->GetNetDevice(0), MakeCallback(&Chain::AckSent, this),
            Ipv4RoutingProtocol::MulticastForwardCallback(),
            Ipv4RoutingProtocol::LocalDeliverCallback(), Ipv4RoutingProtocol::ErrorCallback());
    }
    void AckSent(Ptr<Ipv4Route>, Ptr<const Packet> p, const Ipv4Header&) {
        const auto read = ReadTrailer(p, 6);
        m_run.ackPiggybacks = read && read->trailer.piggyback ? 1 : 0;
    }
    void Receive(Ptr<Socket> s) {
        while (Ptr<Packet> p = s->Recv()) {
            ++m_run.received;
            (p->GetSize() == kRelayBytes ? m_run.relayRx : m_run.sourceRx)
                .push_back(Simulator::Now());
            std::ostringstream os;
            os << Simulator::Now().GetNanoSeconds() << " n" << m_last << " rx data";
            m_run.trace.push_back(os.str());
        }
    }

    ChainRun m_run;
    std::string m_last;
    Ptr<Socket> m_src;
    Ptr<Socket> m_relay;
    Ipv4Address m_dst;
};

class ChainDeliveryTestCase : public TestCase {
public:
    ChainDeliveryTestCase()
        : TestCase("adapter: discovery, a held packet released, source-routed delivery") {}

private:
    void DoRun() override {
        const ChainRun r = Chain().Run(1, 20);
        NS_TEST_ASSERT_MSG_EQ(r.sent, 20u, "packets sent");
        NS_TEST_EXPECT_MSG_GT(r.forward, 0u, "scouts flooded");
        NS_TEST_EXPECT_MSG_GT(r.backward, 0u, "scouts returned");
        // The first packet finds no forager: it starts the scout and is held
        // until the scout returns, then sent; the rest follow foragers.
        NS_TEST_EXPECT_MSG_EQ(r.received, r.sent, "every packet delivered");
        NS_TEST_EXPECT_MSG_GT(r.queue0.enqueued, 0u, "the first packet waited for a scout");
        NS_TEST_EXPECT_MSG_EQ(r.queue0.released, r.queue0.enqueued, "and was sent after it");
        NS_TEST_EXPECT_MSG_EQ(r.queue0.discarded + r.queue0.expired, 0u, "nothing lost");
        // No energy source: every hop reports level 7, so the destination's
        // backward scout carries 7, 7, 7 (relay 1, relay 2, itself).
        NS_TEST_ASSERT_MSG_GT(r.returnedInfo.size(), 0u, "the destination turned a scout back");
        NS_TEST_EXPECT_MSG_EQ(r.returnedInfo.front(), 0x1FFu, "levels 7, 7, 7");
        // INPUT chain (§12.1.3): each delivered packet left node 3 a foreign
        // forager for node 0, carried by the route trailer.
        NS_TEST_EXPECT_MSG_GT(r.foragers3, 0u, "foreign foragers at the destination");
        NS_TEST_EXPECT_MSG_EQ(r.swarms, 0u, "20 packets: not more than SWARMSIZE foreign");
    }
};

class SwarmTestCase : public TestCase {
public:
    SwarmTestCase()
        : TestCase("adapter: one-way traffic sends a swarm home (Listing 13.30, §13.7.3)") {}

private:
    void DoRun() override {
        // 30 packets one way, one every 0.5 s: node 3's foreign foragers for
        // node 0 pass SWARMSIZE (20) while it has no own forager for node 0.
        const ChainRun r = Chain().Run(1, 30);
        NS_TEST_EXPECT_MSG_EQ(r.received, r.sent, "every packet delivered");
        NS_TEST_EXPECT_MSG_GT(r.swarms, 0u, "a swarm left node 3 and was relayed");
        NS_TEST_EXPECT_MSG_EQ(r.swarmForagers % 20u, 0u, "SWARMSIZE foragers per swarm");
        NS_TEST_EXPECT_MSG_GT(r.foragers0, 1u, "node 0 holds the foragers that came home");
    }
};

class BatteryTestCase : public TestCase {
public:
    BatteryTestCase() : TestCase("adapter: a relay's battery reaches the scout's info") {}

private:
    void DoRun() override {
        const ChainRun r = Chain().Run(1, 1, true);
        NS_TEST_ASSERT_MSG_GT(r.returnedInfo.size(), 0u, "the destination turned a scout back");
        const uint32_t info = r.returnedInfo.front();
        // Relay 1 wrote first (bits 6-8), relay 2 next, the destination last.
        // Relay 1 has 4 J of 10 left: level 4 (34.4-44.6 %).
        NS_TEST_EXPECT_MSG_EQ((info >> 6) & 7u, 4u, "relay 1's drained battery: level 4");
        NS_TEST_EXPECT_MSG_EQ(info & 0x3Fu, 0x3Fu, "relay 2 and the destination: no data, 7");
        NS_TEST_EXPECT_MSG_EQ(r.received, 1u, "delivered");
    }
};

/// #107: every core::Config field is an attribute, with the core's default.
class AttributesTestCase : public TestCase {
public:
    AttributesTestCase() : TestCase("attributes: every core::Config field, the core's defaults") {}

private:
    using Config = ::beeadhoc::core::Config;

    /// Checks one field: the attribute's default equals the core's (as a
    /// string, and exactly in the core's own type), and a value set comes
    /// through; its name is ticked off.
    template <typename Value, typename F>
    void Check(const std::string& name, F Config::*field, const Value& initial, const Value& other,
               F want) {
        namespace bee = ns3::beeadhoc;
        TypeId::AttributeInformation info;
        NS_TEST_ASSERT_MSG_EQ(bee::RoutingProtocol::GetTypeId().LookupAttributeByName(name, &info),
                              true, name << " is an attribute");
        NS_TEST_EXPECT_MSG_EQ(info.initialValue->SerializeToString(info.checker),
                              initial.SerializeToString(info.checker), name << "'s default");
        Ptr<bee::RoutingProtocol> p = CreateObject<bee::RoutingProtocol>();
        NS_TEST_EXPECT_MSG_EQ((p->CoreConfig().*field == Config{}.*field), true,
                              name << ": the core's default, exactly");
        NS_TEST_EXPECT_MSG_EQ((want != Config{}.*field), true, name << ": another value");
        p->SetAttribute(name, other);
        NS_TEST_EXPECT_MSG_EQ((p->CoreConfig().*field == want), true, name << " set");
        Value back;
        p->GetAttribute(name, back);
        NS_TEST_EXPECT_MSG_EQ(back.SerializeToString(info.checker),
                              other.SerializeToString(info.checker), name << " read back");
        p->Dispose();
        ++m_checked;
    }
    template <typename F> void Count(const std::string& name, F Config::*field, F other) {
        Check(name, field, UintegerValue(Config{}.*field), UintegerValue(other), other);
    }
    void Seconds(const std::string& name, double Config::*field, double other) {
        Check(name, field, TimeValue(ns3::Seconds(Config{}.*field)), TimeValue(ns3::Seconds(other)),
              other);
    }
    void Switch(const std::string& name, bool Config::*field) {
        Check(name, field, BooleanValue(Config{}.*field), BooleanValue(!(Config{}.*field)),
              !(Config{}.*field));
    }

    void DoRun() override {
        // One name per field: a field added to core::Config does not compile
        // here until it is counted, and then needs its attribute.
        [[maybe_unused]] const auto [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, q, r, s, t] =
            Config{};
        constexpr uint32_t kFields = 19;
        Count("MaxDances", &Config::maxDances, 5);
        Seconds("ForagerLifetime", &Config::foragerLifetime, 3.5);
        Seconds("ForagerDanceTime", &Config::foragerDanceTime, 1.25);
        Count("MaxHops", &Config::maxHops, 12);
        Count("ScoutSeenListLength", &Config::scoutSeenListLength, std::size_t{40});
        Count("ScoutRetransmitListLength", &Config::scoutRetransmitListLength, std::size_t{4});
        Seconds("ScoutResendInterval", &Config::scoutResendInterval, 0.7);
        Count("InitialScoutTtl", &Config::initialScoutTtl, uint8_t{10});
        Count("MaxScoutTtl", &Config::maxScoutTtl, uint8_t{12});
        Count("MaxRoundsAtMaxTtl", &Config::maxRoundsAtMaxTtl, 3);
        Seconds("ScoutJitterMax", &Config::scoutJitterMax, 0.003);
        Count("ForagerArraySize", &Config::foragerArraySize, std::size_t{8});
        Switch("FullArrayRejectsNew", &Config::fullArrayRejectsNew);
        Switch("PiggybackOnTcpAcksOnly", &Config::piggybackOnTcpAcksOnly);
        Seconds("MaxAge", &Config::maxAge, 12.0);
        Check("GarbageProbability", &Config::garbageProbability,
              DoubleValue(Config{}.garbageProbability), DoubleValue(0.25), 0.25);
        Count("SwarmSize", &Config::swarmSize, std::size_t{5});
        Count("SwarmSizeOwn", &Config::swarmSizeOwn, std::size_t{3});
        Count("MaxDestinations", &Config::maxDestinations, std::size_t{16});
        NS_TEST_EXPECT_MSG_EQ(m_checked, kFields, "every field checked");
        // The largest time survives the core's double seconds.
        Ptr<ns3::beeadhoc::RoutingProtocol> p = CreateObject<ns3::beeadhoc::RoutingProtocol>();
        p->SetAttribute("MaxAge", TimeValue(Time::Max()));
        TimeValue largest;
        p->GetAttribute("MaxAge", largest);
        NS_TEST_EXPECT_MSG_EQ(largest.Get(), Time::Max(), "read back as the largest, not negative");
        p->Dispose();
    }

    uint32_t m_checked = 0;
};

class ConfiguredRunTestCase : public TestCase {
public:
    ConfiguredRunTestCase()
        : TestCase("attributes: the router and the decoders run with the values set (#107)") {}

private:
    void DoRun() override {
        // The first scout, TTL 2, dies at node 2 and the ring's second finds
        // the route 0.5 s later; with InitialScoutTtl 4 the first one does:
        // one send by node 0 and one each by relays 1 and 2.
        const ChainRun ring = Chain().Run(1, 1);
        Chain wide;
        wide.attributes = {{"InitialScoutTtl", Create<UintegerValue>(4)}};
        const ChainRun once = wide.Run(1, 1);
        NS_TEST_EXPECT_MSG_EQ(ring.received + once.received, 2u, "delivered either way");
        NS_TEST_EXPECT_MSG_GT(ring.forward, 3u, "TTL 2: a second ring");
        NS_TEST_EXPECT_MSG_EQ(once.forward, 3u, "TTL 4: one scout, two relays");

        // MaxHops below the chain's 3 links: no route, no backward scout.
        Chain narrow;
        narrow.attributes = {{"MaxHops", Create<UintegerValue>(2)}};
        const ChainRun none = narrow.Run(1, 1);
        NS_TEST_EXPECT_MSG_EQ(none.backward, 0u, "MaxHops 2: 3 links are too many");
        NS_TEST_EXPECT_MSG_EQ(none.received, 0u, "MaxHops 2: nothing delivered");

        // 11 links, one past the default: scouts of 12 nodes and the data
        // packet's trailer of 12 pass every node's decoder with MaxHops 11.
        for (uint32_t maxHops : {10u, 11u}) {
            Chain longChain;
            longChain.nodeCount = 12;
            longChain.attributes = {{"MaxHops", Create<UintegerValue>(maxHops)},
                                    {"MaxScoutTtl", Create<UintegerValue>(11)},
                                    {"InitialScoutTtl", Create<UintegerValue>(11)}};
            const ChainRun r = longChain.Run(1, 1);
            NS_TEST_EXPECT_MSG_EQ(r.received, maxHops - 10,
                                  "MaxHops " << maxHops << " over 11 links");
        }
    }
};

/// The attributes are read once: a write after the start leaves the adapter's
/// TCP-ACK gate as the router's configuration has it (review of #383).
class LateWriteTestCase : public TestCase {
public:
    LateWriteTestCase()
        : TestCase("attributes: a write after the start does not part adapter and router") {}

private:
    void DoRun() override {
        // Node 3 holds a foreign forager per packet delivered. Under either
        // initial value its ACK carries one home, and still does once the
        // attribute has changed: with the switch on, only because the adapter
        // still reports the ACK to the router.
        for (const bool initial : {true, false}) {
            Chain chain;
            chain.attributes = {{"PiggybackOnTcpAcksOnly", Create<BooleanValue>(initial)}};
            chain.lateSwitch = true;
            NS_TEST_EXPECT_MSG_EQ(chain.Run(1, 10).ackPiggybacks, 1,
                                  "started " << (initial ? "on" : "off"));
        }
    }
};

class ObserverTestCase : public TestCase {
public:
    ObserverTestCase()
        : TestCase("observer: the base's trace sources fire and change no output (#54)") {}

private:
    void DoRun() override {
        const ChainRun plain = Chain().Run(1, 10);
        const ChainRun seen = Chain().Run(1, 10, false, true);
        NS_TEST_ASSERT_MSG_GT(seen.controlTx, 0u, "ControlTx: scouts sent");
        NS_TEST_EXPECT_MSG_GT(seen.controlRx, 0u, "ControlRx: scouts received");
        NS_TEST_EXPECT_MSG_GT(seen.routeAdded, 0u, "RouteChanged: foragers added");
        NS_TEST_EXPECT_MSG_GT(seen.dataDecisions, 0u, "DataDecision: data routed");
        NS_TEST_EXPECT_MSG_GT(seen.stateSizes, 0u, "StateSize: the forager store grew");
        NS_TEST_EXPECT_MSG_EQ(seen.kindForward, std::string("FORWARD_SCOUT"), "kind 0 named");
        NS_TEST_EXPECT_MSG_EQ(seen.kindBackward, std::string("BACKWARD_SCOUT"), "kind 1 named");
        NS_TEST_EXPECT_MSG_EQ(seen.kindSwarm, std::string("SWARM"), "kind 3 named");
        // Connected sources never alter the run (org rule 5, observer contract).
        NS_TEST_EXPECT_MSG_EQ((plain.trace == seen.trace), true, "identical trace");
        NS_TEST_EXPECT_MSG_EQ(plain.received, seen.received, "identical delivery");
    }
};

class GuardsTestCase : public TestCase {
public:
    GuardsTestCase()
        : TestCase("adapter: short UDP payloads and subnet broadcasts reach no trailer reader") {}

private:
    void DoRun() override {
        SwarmCoreSeed(1);
        NodeContainer nodes;
        nodes.Create(2);
        MobilityHelper mobility;
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        mobility.Install(nodes);
        WifiHelper wifi;
        wifi.SetStandard(WIFI_STANDARD_80211b);
        YansWifiChannelHelper channel = YansWifiChannelHelper::Default();
        YansWifiPhyHelper phy;
        phy.SetChannel(channel.Create());
        WifiMacHelper mac;
        mac.SetType("ns3::AdhocWifiMac");
        NetDeviceContainer devs = wifi.Install(phy, mac, nodes);
        BeeAdHocHelper bee;
        bee.Install(nodes);
        Ipv4AddressHelper a;
        a.SetBase("10.1.0.0", "255.255.255.0");
        a.Assign(devs);
        Ptr<ns3::beeadhoc::RoutingProtocol> p1 =
            nodes.Get(1)->GetObject<ns3::beeadhoc::RoutingProtocol>();

        Simulator::Schedule(Seconds(0.1), [this, p1, devs]() {
            const auto ucb = MakeCallback(&GuardsTestCase::Unicast, this);
            const auto mcb = MakeCallback(&GuardsTestCase::Multicast, this);
            const auto lcb = MakeCallback(&GuardsTestCase::Deliver, this);
            const auto ecb = MakeCallback(&GuardsTestCase::Error, this);
            Ipv4Header h;
            h.SetSource(Ipv4Address("10.1.0.1"));
            h.SetProtocol(17);
            h.SetTtl(64);
            // Three bytes of "UDP" for another node: no UDP header to peek, no
            // trailer: dropped through the error callback, nothing read past it.
            h.SetDestination(Ipv4Address("10.1.0.3"));
            p1->RouteInput(Create<Packet>(3), h, devs.Get(1), ucb, mcb, lcb, ecb);
            // A subnet-directed broadcast: the base's, delivered locally.
            h.SetDestination(Ipv4Address("10.1.0.255"));
            Ptr<Packet> b = Create<Packet>(16);
            UdpHeader udp;
            udp.SetSourcePort(49153);
            udp.SetDestinationPort(9);
            b->AddHeader(udp);
            p1->RouteInput(b, h, devs.Get(1), ucb, mcb, lcb, ecb);
        });
        Simulator::Stop(Seconds(0.2));
        Simulator::Run();
        Simulator::Destroy();
        NS_TEST_EXPECT_MSG_EQ(m_errors, 1u, "the short packet dropped");
        NS_TEST_EXPECT_MSG_EQ(m_delivered, 1u, "the subnet broadcast delivered by the base");
    }

    void Unicast(Ptr<Ipv4Route>, Ptr<const Packet>, const Ipv4Header&) {}
    void Multicast(Ptr<Ipv4MulticastRoute>, Ptr<const Packet>, const Ipv4Header&) {}
    void Deliver(Ptr<const Packet>, const Ipv4Header&, uint32_t) { ++m_delivered; }
    void Error(Ptr<const Packet>, const Ipv4Header&, Socket::SocketErrno) { ++m_errors; }

    uint32_t m_delivered = 0;
    uint32_t m_errors = 0;
};

/// #99: a relay goes down and comes back; it is also a source, so it holds
/// foragers of its own when it does.
class LifecycleTestCase : public TestCase {
public:
    LifecycleTestCase()
        : TestCase("lifecycle: a relay down and up again; no stale route, delivery recovers") {}

private:
    void DoRun() override {
        const Time down = Seconds(5.1);
        const Time up = Seconds(9.1);
        for (const SwarmLifecycleOp op : {SwarmLifecycleOp::Crash, SwarmLifecycleOp::Shutdown}) {
            Chain chain;
            chain.lifecycle = {{down, op}, {up, SwarmLifecycleOp::Start}};
            const ChainRun r = chain.Run(1, 30);  // to 17 s
            NS_TEST_ASSERT_MSG_EQ(r.relayForagers.size(), 4u, "two operations");
            NS_TEST_EXPECT_MSG_GT(r.relayForagers[0], 0u, "node 1 held routes");
            NS_TEST_EXPECT_MSG_EQ(r.relayForagers[1], 0u, "none once it is down");
            NS_TEST_EXPECT_MSG_EQ(r.relayForagers[2], 0u, "none learnt while down");
            NS_TEST_EXPECT_MSG_EQ(r.relayForagers[3], 0u, "none when it is back");
            for (const auto& rx : {r.sourceRx, r.relayRx}) {
                uint32_t before = 0;
                uint32_t between = 0;
                uint32_t after = 0;
                for (const Time& t : rx)
                    ++(t < down ? before : t < up ? between : after);
                NS_TEST_EXPECT_MSG_GT(before, 0u, "delivered before");
                NS_TEST_EXPECT_MSG_EQ(between, 0u, "nothing passes a node that is down");
                NS_TEST_EXPECT_MSG_GT(after, 10u, "delivered again: 14 or more are sent after");
            }
            Chain again;
            again.lifecycle = chain.lifecycle;
            NS_TEST_EXPECT_MSG_EQ((again.Run(1, 30).trace == r.trace), true,
                                  "same seed and schedule: identical");
        }
    }
};

/// #412: swarm-adapter-ns3 lets a trace sink call Shutdown, Crash and Start
/// (its only calls back): the core that reports is then still at work. The
/// source, a relay and the destination go down at their first, second, third and
/// fifth report of each source.
class DownFromSinkTestCase : public TestCase {
public:
    DownFromSinkTestCase()
        : TestCase("lifecycle: a trace sink may take its node down and up (#412)") {}

private:
    void DoRun() override {
        for (const std::string on : {"ControlTx", "ScoutTx", "SwarmTx", "ControlRx", "RouteChanged",
                                     "DataDecision", "StateSize"}) {
            uint32_t downs = 0;
            for (const uint32_t node : {0u, 1u, 3u}) {
                for (const auto& [report, downFor] : std::vector<std::pair<uint32_t, double>>{
                         {1, 0.0}, {1, 0.6}, {2, 0.0}, {3, 0.0}, {5, 0.6}}) {
                    const auto op =
                        report == 2 ? SwarmLifecycleOp::Shutdown : SwarmLifecycleOp::Crash;
                    Chain chain;
                    // Not the default 0.5 s: a resend would share its instant
                    // with a packet, which the new life may well hold. From a
                    // TTL of 1 the third scout finds the route: two packets wait.
                    chain.attributes = {{"ScoutResendInterval", Create<TimeValue>(Seconds(0.45))},
                                        {"InitialScoutTtl", Create<UintegerValue>(1)}};
                    chain.downFrom = Chain::DownFrom{on, node, report, op, downFor};
                    const ChainRun r =
                        chain.Run(1, on == "SwarmTx" ? 45 : 16);  // a swarm needs 20 foragers
                    if (r.downAt.IsZero()) continue;  // that node makes fewer such reports
                    ++downs;
                    std::ostringstream at;
                    at << on << " no. " << report << " at node " << node << ", down for " << downFor
                       << " s: ";
                    NS_TEST_EXPECT_MSG_EQ(r.strayFrames, 0u, at.str() << "no stray frame");
                    NS_TEST_EXPECT_MSG_EQ(r.heldWhileDown, 0u, at.str() << "nothing kept");
                    NS_TEST_EXPECT_MSG_EQ(r.heldAfterRestart, 0u,
                                          at.str() << "nothing of the old life");
                    NS_TEST_EXPECT_MSG_EQ(
                        (node == 3 && std::count(r.sourceRx.begin(), r.sourceRx.end(), r.downAt)),
                        false, at.str() << "no delivery by a node that went down");
                    const Time last = r.sourceRx.empty() ? Time(0) : r.sourceRx.back();
                    NS_TEST_EXPECT_MSG_GT(last, r.downAt + Seconds(downFor),
                                          at.str() << "delivery resumes");
                }
            }
            NS_TEST_EXPECT_MSG_GT(downs, 0u, on << " took a node down");
        }
    }
};

class DeterminismTestCase : public TestCase {
public:
    DeterminismTestCase() : TestCase("determinism: same seed same trace, another seed another") {}

private:
    void DoRun() override {
        const ChainRun a = Chain().Run(1, 10);
        const ChainRun b = Chain().Run(1, 10);
        const ChainRun c = Chain().Run(2, 10);
        NS_TEST_ASSERT_MSG_GT(a.trace.size(), 0u, "something happened");
        NS_TEST_EXPECT_MSG_EQ((a.trace == b.trace), true, "seed 1 twice: identical");
        // The scout relay jitter is drawn from the seeded stream, so relays
        // leave at other times under another seed.
        NS_TEST_EXPECT_MSG_EQ((a.trace != c.trace), true, "seed 2: a different trace");
    }
};

class BeeAdHocTestSuite : public TestSuite {
public:
    BeeAdHocTestSuite() : TestSuite("beeadhoc", Type::UNIT) {
        for (const auto& t : ::beeadhoc::core::test::AllTests()) {
            AddTestCase(new BeeAdHocCoreTestCase(t), TestCase::Duration::QUICK);
        }
        AddTestCase(new HeaderRoundtripTestCase, TestCase::Duration::QUICK);
        AddTestCase(new HeaderWriterPathTestCase, TestCase::Duration::QUICK);
        AddTestCase(new HeaderCapsTestCase, TestCase::Duration::QUICK);
        AddTestCase(new HeaderFuzzTestCase, TestCase::Duration::QUICK);
        AddTestCase(new ChainDeliveryTestCase, TestCase::Duration::QUICK);
        AddTestCase(new SwarmTestCase, TestCase::Duration::QUICK);
        AddTestCase(new BatteryTestCase, TestCase::Duration::QUICK);
#ifdef BEEADHOC_BENCH_ARM
        AddTestCase(MakeBeeAdHocBenchArmTestCase(), TestCase::Duration::QUICK);
#endif
        AddTestCase(new AttributesTestCase, TestCase::Duration::QUICK);
        AddTestCase(new ConfiguredRunTestCase, TestCase::Duration::QUICK);
        AddTestCase(new LateWriteTestCase, TestCase::Duration::QUICK);
        AddTestCase(new ObserverTestCase, TestCase::Duration::QUICK);
        AddTestCase(new GuardsTestCase, TestCase::Duration::QUICK);
        AddTestCase(new LifecycleTestCase, TestCase::Duration::QUICK);
        AddTestCase(new DownFromSinkTestCase, TestCase::Duration::QUICK);
        AddTestCase(new DeterminismTestCase, TestCase::Duration::QUICK);
    }
};

BeeAdHocTestSuite g_beeAdHocTestSuite;

}  // namespace
