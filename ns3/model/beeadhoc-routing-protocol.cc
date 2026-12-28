// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: GPL-2.0-only
#include "beeadhoc-routing-protocol.h"

#include "beeadhoc-header.h"
#include "beeadhoc-router.h"

#include "ns3/abort.h"
#include "ns3/boolean.h"
#include "ns3/double.h"
#include "ns3/ipv4.h"
#include "ns3/log.h"
#include "ns3/loopback-net-device.h"
#include "ns3/node.h"
#include "ns3/socket.h"
#include "ns3/tcp-header.h"
#include "ns3/udp-header.h"
#include "ns3/uinteger.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>
#include <utility>

namespace ns3 {
namespace beeadhoc {

NS_LOG_COMPONENT_DEFINE("BeeAdHocRoutingProtocol");
NS_OBJECT_ENSURE_REGISTERED(RoutingProtocol);

namespace {

constexpr uint8_t kUdpProtocol = 17;
constexpr uint8_t kTcpProtocol = 6;
/// The most a UDP datagram carries over IPv4: 65535 - 20 - 8 bytes.
constexpr std::size_t kMaxUdpPayload = 65507;
using swarm::core::RouteAction;

/// A TCP segment with ACK set (#293): `p` is an own packet before its trailer,
/// so its transport header comes first.
bool IsTcpAck(Ptr<const Packet> p, const Ipv4Header& header) {
    if (header.GetProtocol() != kTcpProtocol) return false;
    TcpHeader tcp;
    return p->GetSize() >= tcp.GetSerializedSize() && p->PeekHeader(tcp) != 0 &&
           (tcp.GetFlags() & TcpHeader::ACK) != 0;
}

/// The attributes' defaults (#107): the core's, never typed here again.
constexpr core::Config kDefaults{};

/// A core time (seconds) as an ns3::Time and back. Through whole nanoseconds,
/// so a decimal such as 0.01 s comes back as the very same double and the
/// defaults run as core::Config's do. A time near the largest ns3::Time rounds
/// up to 2^63 ns as a double, which no int64 holds: it reads back as the largest.
Time ToNs3Time(swarm::core::Time seconds) {
    const double ns = seconds * 1e9;
    if (ns >= 0x1p63) return NanoSeconds(std::numeric_limits<int64_t>::max());
    return NanoSeconds(std::llround(ns));
}
swarm::core::Time ToCoreTime(Time t) {
    return static_cast<double>(t.GetNanoSeconds()) / 1e9;
}

}  // namespace

template <auto Field, typename V> void RoutingProtocol::SetConfig(V value) {
    auto& field = (*m_config).*Field;
    if constexpr (std::is_same_v<V, Time>) {
        field = ToCoreTime(value);
    } else {
        field = static_cast<std::remove_reference_t<decltype(field)>>(value);
    }
}

template <auto Field, typename V> V RoutingProtocol::GetConfig() const {
    if constexpr (std::is_same_v<V, Time>) {
        return ToNs3Time((*m_config).*Field);
    } else {
        return static_cast<V>((*m_config).*Field);
    }
}

template <typename Value, auto Field> Ptr<const AttributeAccessor> RoutingProtocol::Access() {
    using V = std::remove_cvref_t<decltype(std::declval<const Value&>().Get())>;
    return MakeAccessorHelper<Value>(&RoutingProtocol::SetConfig<Field, V>,
                                     &RoutingProtocol::GetConfig<Field, V>);
}

bool RoutingProtocol::TcpAckForCore(Ptr<const Packet> p, const Ipv4Header& header) const {
    return m_piggybackOnTcpAcksOnly && IsTcpAck(p, header);
}

bool RoutingProtocol::SubnetBroadcast(Ptr<Ipv4> ipv4, Ipv4Address dst) {
    if (m_broadcastsStale) {
        m_broadcasts.clear();
        for (uint32_t i = 0; i < ipv4->GetNInterfaces(); ++i) {
            for (uint32_t j = 0; j < ipv4->GetNAddresses(i); ++j) {
                m_broadcasts.push_back(ipv4->GetAddress(i, j).GetBroadcast());
            }
        }
        std::sort(m_broadcasts.begin(), m_broadcasts.end());
        m_broadcastsStale = false;
    }
    return std::binary_search(m_broadcasts.begin(), m_broadcasts.end(), dst);
}

void RoutingProtocol::NotifyAddAddress(uint32_t interface, Ipv4InterfaceAddress address) {
    m_broadcastsStale = true;
    SwarmRoutingBase::NotifyAddAddress(interface, address);
}

void RoutingProtocol::NotifyRemoveAddress(uint32_t interface, Ipv4InterfaceAddress address) {
    m_broadcastsStale = true;
    SwarmRoutingBase::NotifyRemoveAddress(interface, address);
}

TypeId RoutingProtocol::GetTypeId() {
    static TypeId tid =
        TypeId("ns3::beeadhoc::RoutingProtocol")
            .SetParent<SwarmRoutingBase>()
            .SetGroupName("BeeAdHoc")
            .AddConstructor<RoutingProtocol>()
            .AddAttribute("MaxDances",
                          "MAX_DANCES: the rating of a direct neighbour's forager (PG 460 §14.3.2, "
                          "Listing 13.15). Not a cap.",
                          UintegerValue(kDefaults.maxDances),
                          Access<UintegerValue, &core::Config::maxDances>(),
                          MakeUintegerChecker<uint32_t>(0, std::numeric_limits<int>::max()))
            .AddAttribute(
                "ForagerLifetime",
                "FORAGER_LIFETIME: an older forager is discarded unless it is the last one (PG 460 "
                "§14.3.2, Listing 13.17).",
                TimeValue(ToNs3Time(kDefaults.foragerLifetime)),
                Access<TimeValue, &core::Config::foragerLifetime>(), MakeTimeChecker(Time(0)))
            .AddAttribute("ForagerDanceTime",
                          "FORAGER_DANCETIME: a younger forager with dances left is copied, not "
                          "used up (PG 460 §14.3.2, Listing 13.17).",
                          TimeValue(ToNs3Time(kDefaults.foragerDanceTime)),
                          Access<TimeValue, &core::Config::foragerDanceTime>(),
                          MakeTimeChecker(Time(0)))
            .AddAttribute(
                "MaxHops",
                "MAXHOPS: the longest route, in links (PG 460 §12.1.2); also the decoders' route "
                "cap, so set it alike on every node. Raise MaxScoutTtl with it: a scout finds no "
                "route longer than its TTL.",
                UintegerValue(kDefaults.maxHops), Access<UintegerValue, &core::Config::maxHops>(),
                MakeUintegerChecker<uint32_t>(1, kMaxHopsLimit))
            .AddAttribute("ScoutSeenListLength",
                          "SCOUTLISTLENGTH: scouts remembered to drop repeats (PG 460 §14.3.2).",
                          UintegerValue(kDefaults.scoutSeenListLength),
                          Access<UintegerValue, &core::Config::scoutSeenListLength>(),
                          MakeUintegerChecker<uint32_t>(1))
            .AddAttribute(
                "ScoutRetransmitListLength",
                "RXMTLISTLENGTH: destinations searched for at once; a packet for a further one is "
                "dropped (PG 460 §14.3.2).",
                UintegerValue(kDefaults.scoutRetransmitListLength),
                Access<UintegerValue, &core::Config::scoutRetransmitListLength>(),
                MakeUintegerChecker<uint32_t>(1))
            .AddAttribute(
                "ScoutResendInterval",
                "SCOUTRESENDRATE: the wait for a scout's return before the next is sent (PG 460 "
                "§14.3.2).",
                TimeValue(ToNs3Time(kDefaults.scoutResendInterval)),
                Access<TimeValue, &core::Config::scoutResendInterval>(), MakeTimeChecker(Time(0)))
            .AddAttribute("InitialScoutTtl", "The first scout's TTL; it doubles per resend (#5).",
                          UintegerValue(kDefaults.initialScoutTtl),
                          Access<UintegerValue, &core::Config::initialScoutTtl>(),
                          MakeUintegerChecker<uint8_t>(1))
            .AddAttribute("MaxScoutTtl", "The scout TTL's upper end (#5).",
                          UintegerValue(kDefaults.maxScoutTtl),
                          Access<UintegerValue, &core::Config::maxScoutTtl>(),
                          MakeUintegerChecker<uint8_t>(1))
            .AddAttribute("MaxRoundsAtMaxTtl",
                          "Scouts sent at MaxScoutTtl before the held packets are dropped (#5).",
                          UintegerValue(kDefaults.maxRoundsAtMaxTtl),
                          Access<UintegerValue, &core::Config::maxRoundsAtMaxTtl>(),
                          MakeUintegerChecker<uint32_t>(1, std::numeric_limits<int>::max()))
            .AddAttribute("ScoutJitterMax", "A relayed scout waits U[0, this) (#13).",
                          TimeValue(ToNs3Time(kDefaults.scoutJitterMax)),
                          Access<TimeValue, &core::Config::scoutJitterMax>(),
                          MakeTimeChecker(Time(0)))
            .AddAttribute("ForagerArraySize",
                          "ARRAYSIZE: foragers held per destination and type (#13).",
                          UintegerValue(kDefaults.foragerArraySize),
                          Access<UintegerValue, &core::Config::foragerArraySize>(),
                          MakeUintegerChecker<uint32_t>(1))
            .AddAttribute("FullArrayRejectsNew",
                          "A full forager array rejects the incoming forager and keeps the "
                          "stored ones, as PG 460 Listing 13.16 (#294). On by default; off drops "
                          "the oldest.",
                          BooleanValue(kDefaults.fullArrayRejectsNew),
                          Access<BooleanValue, &core::Config::fullArrayRejectsNew>(),
                          MakeBooleanChecker())
            .AddAttribute("PiggybackOnTcpAcksOnly",
                          "A foreign forager rides home only on a TCP acknowledgement; under "
                          "UDP it waits for a swarm, as PG 460 §13.7.1 (#293). On by default; "
                          "off: on every data packet toward its owner.",
                          BooleanValue(kDefaults.piggybackOnTcpAcksOnly),
                          Access<BooleanValue, &core::Config::piggybackOnTcpAcksOnly>(),
                          MakeBooleanChecker())
            .AddAttribute("MaxAge",
                          "MAXAGE: a destination without traffic for longer is removed (#13).",
                          TimeValue(ToNs3Time(kDefaults.maxAge)),
                          Access<TimeValue, &core::Config::maxAge>(), MakeTimeChecker(Time(0)))
            .AddAttribute("GarbageProbability",
                          "GARBAGE_PROBAB: the chance that storing a forager collects (#13).",
                          DoubleValue(kDefaults.garbageProbability),
                          Access<DoubleValue, &core::Config::garbageProbability>(),
                          MakeDoubleChecker<double>(0.0, 1.0))
            .AddAttribute("SwarmSize",
                          "SWARMSIZE: foragers per swarm; one leaves when more foreign foragers "
                          "wait for a source (PG 460 §14.3.2, Listing 13.30). 0: no swarms. Also "
                          "the decoder's cap, so set it alike on every node.",
                          UintegerValue(kDefaults.swarmSize),
                          Access<UintegerValue, &core::Config::swarmSize>(),
                          MakeUintegerChecker<uint16_t>())
            .AddAttribute("SwarmSizeOwn",
                          "SWARMSIZE_OWN: ... and fewer own foragers than this lead to it (PG 460 "
                          "§14.3.2, Listing 13.30).",
                          UintegerValue(kDefaults.swarmSizeOwn),
                          Access<UintegerValue, &core::Config::swarmSizeOwn>(),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute(
                "MaxDestinations",
                "Destinations held in the forager store, the least recently used evicted (#36).",
                UintegerValue(kDefaults.maxDestinations),
                Access<UintegerValue, &core::Config::maxDestinations>(),
                MakeUintegerChecker<uint32_t>(1))
            .AddTraceSource("ScoutTx", "A scout this node sent (mode byte, broadcast, info).",
                            MakeTraceSourceAccessor(&RoutingProtocol::m_scoutTx),
                            "ns3::beeadhoc::RoutingProtocol::ScoutTxCallback")
            .AddTraceSource("SwarmTx", "A swarm this node sent or relayed (foragers carried).",
                            MakeTraceSourceAccessor(&RoutingProtocol::m_swarmTx),
                            "ns3::beeadhoc::RoutingProtocol::SwarmTxCallback");
    // The scout kinds' names for the observer's ControlTx/ControlRx readers (#54).
    SwarmRoutingBase::SetKindNames(tid, core::kKindNames);
    return tid;
}

RoutingProtocol::RoutingProtocol() : m_config(std::make_unique<core::Config>()) {}

RoutingProtocol::~RoutingProtocol() = default;

swarm::core::EnergySnapshot RoutingProtocol::EnergyPort::snapshot() const {
    const auto own = m_owner.EnergyProvider().snapshot();
    if (own.source != swarm::core::PowerSource::Unknown || m_owner.m_energyProbe.IsNull()) {
        return own;
    }
    const double fraction = m_owner.m_energyProbe();
    if (std::isnan(fraction)) return own;
    return {swarm::core::PowerSource::Battery, fraction};
}

void RoutingProtocol::DoInitialize() {
    // The interfaces are up by now (addresses are assigned before the
    // simulation starts), so the node's address is known. The protocol
    // constants are the attributes', whose defaults are core::Config's, each
    // sourced in docs/fidelity.md.
    const swarm::core::NodeAddress self = ToNodeAddress(MainAddress());
    m_maxRouteNodes = MaxRouteNodes(*m_config);
    m_maxSwarmForagers = m_config->swarmSize;
    m_piggybackOnTcpAcksOnly = m_config->piggybackOnTcpAcksOnly;
    // A longer swarm could not be sent, and its foragers would be lost.
    NS_ABORT_MSG_IF(MaxSwarmSize(*m_config) > kMaxUdpPayload,
                    "SwarmSize " << m_config->swarmSize << " with MaxHops " << m_config->maxHops
                                 << " allows a swarm of " << MaxSwarmSize(*m_config)
                                 << " bytes; one UDP datagram carries " << kMaxUdpPayload);
    m_router = std::make_unique<core::Router>(
        self, *m_config, m_clock, Rng(), Timers(), m_energy,
        [this](const core::ScoutDecision& d) {
            const uint64_t downs = m_downs;
            if (d.message) {
                m_scoutTx(static_cast<uint8_t>(d.message->mode),
                          d.action == swarm::core::RouteAction::Broadcast, d.message->info);
            }
            if (m_downs != downs) return;  // a trace sink took the node down
            const bool done = Execute(d, MakeScoutPacket);
            NS_ASSERT_MSG(done, "the BeeAdHoc core sends scouts or DiscardPending only");
            (void)done;
        },
        [this](swarm::core::NodeAddress dest) { Resume(ToIpv4Address(dest)); }, &Observer());
    m_router->setSwarmSink([this](const core::SwarmDecision& d) {
        const uint64_t downs = m_downs;
        if (d.message) m_swarmTx(static_cast<uint32_t>(d.message->foragers.size()));
        if (m_downs == downs) Execute(d, MakeSwarmPacket);
    });
    SwarmRoutingBase::DoInitialize();
}

void RoutingProtocol::DoDispose() {
    // The base cancels the core's pending timers first; then the router goes.
    SwarmRoutingBase::DoDispose();
    m_router.reset();
}

bool RoutingProtocol::Searching(Ipv4Address dst) const {
    return m_router && m_router->searching(ToNodeAddress(dst));
}

uint32_t RoutingProtocol::Foragers(Ipv4Address dst) const {
    if (!m_router) return 0;
    uint32_t n = 0;
    for (std::size_t t = 0; t < core::kForagerTypes; ++t) {
        n += static_cast<uint32_t>(
            m_router->foragers().size(ToNodeAddress(dst), static_cast<core::ForagerType>(t)));
    }
    return n;
}

Ipv4Address RoutingProtocol::SelectNextHop(Ipv4Address /*dst*/, Ipv4Address /*src*/,
                                           Ipv4Address /*prev*/, Ptr<const Packet> /*p*/) {
    // No next hop in RouteOutput: the transport header is added after it, and
    // the trailer rides after the transport header. The base sends the packet
    // through the loopback device to RouteInput, which originates it.
    return Ipv4Address();
}

void RoutingProtocol::StartDiscovery(Ipv4Address dst) {
    // The core already decided: routeOutput started a scout and the packet
    // waits for it (Queue). Whatever the core is not searching for is dropped.
    if (!Searching(dst)) {
        DiscardDeferred(dst);
    }
}

void RoutingProtocol::SendData(Ptr<const Packet> payload, const Ipv4Header& header,
                               const core::RouteTrailer& trailer, Ipv4Address next,
                               const UnicastForwardCallback& ucb) {
    Ptr<Packet> q = AddRouteTrailer(payload, header.GetProtocol(), trailer);
    Ipv4Header out = header;
    out.SetPayloadSize(q->GetSize());
    ForwardData(q, out, next, ucb);
}

void RoutingProtocol::DropData(Ptr<const Packet> payload, const Ipv4Header& header,
                               const ErrorCallback& ecb) {
    if (ecb.IsNull()) return;
    Ipv4Header out = header;
    out.SetPayloadSize(payload->GetSize());
    ecb(payload, out, Socket::ERROR_NOROUTETOHOST);
}

void RoutingProtocol::Resume(Ipv4Address dest) {
    // The packets held for `dest`, oldest first, offered to routeOutput again:
    // sent on a forager, held again (keeping their first enqueue time) or
    // dropped. A trace sink may take the node down on the way: the rest, no
    // longer in the queue that flushed, are lost with it.
    const uint64_t downs = m_downs;
    for (DeferredPacket& e : GetDeferredQueue()->Release(dest)) {
        if (!m_router || m_downs != downs) return;
        const core::DataDecision d = m_router->routeOutput(
            ToNodeAddress(dest), core::ForagerType::Energy, TcpAckForCore(e.packet, e.header));
        if (m_downs != downs) return;
        if (d.action == RouteAction::Unicast && !d.route.empty()) {
            SendData(e.packet, e.header, d.trailer, ToIpv4Address(d.route.front()), e.ucb);
        } else if (d.action == RouteAction::Queue) {
            GetDeferredQueue()->Enqueue(e);
        } else {
            DropData(e.packet, e.header, e.ecb);
        }
    }
}

bool RoutingProtocol::RouteInput(Ptr<const Packet> p, const Ipv4Header& header,
                                 Ptr<const NetDevice> idev, const UnicastForwardCallback& ucb,
                                 const MulticastForwardCallback& mcb,
                                 const LocalDeliverCallback& lcb, const ErrorCallback& ecb) {
    // Moves when a trace sink takes the node down during a call of the core.
    // The packet is then lost without the error callback: a node up again
    // would answer it with an ICMP error, and look for a route for that.
    const uint64_t downs = m_downs;
    const Ipv4Address dst = header.GetDestination();
    Ptr<Ipv4> ipv4 = idev ? idev->GetNode()->GetObject<Ipv4>() : nullptr;
    bool control = false;
    if (header.GetProtocol() == kUdpProtocol) {
        // A control datagram leaves a socket bound to kBeeAdHocPort, so both
        // its ports are; a data datagram keeps its own UDP header first.
        // A datagram shorter than a UDP header is no control (and not peeked).
        UdpHeader udp;
        control = p->GetSize() >= udp.GetSerializedSize() && p->PeekHeader(udp) &&
                  udp.GetSourcePort() == kBeeAdHocPort && udp.GetDestinationPort() == kBeeAdHocPort;
    }
    // Control packets, broadcast (limited or subnet-directed) and multicast
    // are the base's: only unicast data carries a trailer. So is everything
    // while the node is down (#99): the base refuses it.
    if (!m_router || IsDown() || !ipv4 || control || dst.IsBroadcast() || dst.IsMulticast() ||
        SubnetBroadcast(ipv4, dst)) {
        return SwarmRoutingBase::RouteInput(p, header, idev, ucb, mcb, lcb, ecb);
    }
    const int32_t iif = ipv4->GetInterfaceForDevice(idev);
    const bool local = ipv4->IsDestinationAddress(dst, iif);
    if (DynamicCast<const LoopbackNetDevice>(idev)) {
        if (local) {
            return SwarmRoutingBase::RouteInput(p, header, idev, ucb, mcb, lcb, ecb);
        }
        // This node's own data, sent here by RouteOutput (OUTPUT chain,
        // §12.1.3). It leaves through ucb -> IpForward, which decrements the
        // TTL for a hop no radio carried: add it back (as the base does).
        Ipv4Header own = header;
        own.SetTtl(header.GetTtl() + 1);
        const core::DataDecision d = m_router->routeOutput(
            ToNodeAddress(dst), core::ForagerType::Energy, TcpAckForCore(p, header));
        if (m_downs != downs) return true;
        if (d.action == RouteAction::Unicast && !d.route.empty()) {
            SendData(p, own, d.trailer, ToIpv4Address(d.route.front()), ucb);
        } else if (d.action == RouteAction::Queue) {
            Defer(p, own, ucb, ecb);  // held for the scout; StartDiscovery keeps it
        } else {
            DropData(p, own, ecb);  // RXMTLISTLENGTH searches already out
        }
        return true;
    }
    // From a neighbour: the payload carries the trailer.
    auto at = ReadRouteTrailer(p, header.GetProtocol(), m_maxRouteNodes);
    if (!at) {
        NS_LOG_DEBUG("no valid BeeAdHoc route trailer on a data packet for " << dst);
        DropData(p, header, ecb);
        return true;
    }
    // The decoded trailer itself, not a copy of its routes: forwardData
    // writes this node's level into it in place.
    core::RouteTrailer& trailer = at->trailer;
    Ptr<Packet> payload = StripRouteTrailer(p, header.GetProtocol(), at->size);
    if (local) {
        // INPUT chain: the core keeps its foragers, then the packet goes up.
        m_router->deliverData(trailer, core::ForagerType::Energy);
        if (m_downs != downs) return true;
        Ipv4Header up = header;
        up.SetPayloadSize(payload->GetSize());
        if (lcb.IsNull()) return false;
        lcb(payload, up, static_cast<uint32_t>(iif));
        return true;
    }
    // FORWARD chain: the core writes this node's level and names the next hop.
    const swarm::core::NodeAddress next = m_router->forwardData(trailer);
    if (m_downs != downs) return true;
    if (next == swarm::core::kInvalidAddress) {
        DropData(payload, header, ecb);
        return true;
    }
    SendData(payload, header, trailer, ToIpv4Address(next), ucb);
    return true;
}

void RoutingProtocol::OnLinkFailure(Ipv4Address neighbor) {
    if (m_router) m_router->onLinkFailure(ToNodeAddress(neighbor));
}

void RoutingProtocol::DoNodeShutdown() {
    ++m_downs;
    if (m_router) m_router->clear();
}

void RoutingProtocol::DoNodeCrash() {
    ++m_downs;
    if (m_router) m_router->clear();
}

void RoutingProtocol::DoNodeStart() {
    if (m_router) m_router->start();
}

void RoutingProtocol::RecvControl(Ptr<Packet> p, Ipv4Address from, Ipv4Address /*receiver*/) {
    if (!m_router) return;
    // The byte after the version names the kind: a swarm, or a scout's mode.
    uint8_t head[2] = {0, 0};
    if (p->GetSize() >= 2) p->CopyData(head, 2);
    if (head[1] == core::Swarm::kKind) {
        if (const auto swarm = DecodeSwarmPacket(p, m_maxRouteNodes, m_maxSwarmForagers)) {
            m_router->onSwarm(*swarm, ToNodeAddress(from));
        } else {
            NS_LOG_DEBUG("dropped a malformed swarm from " << from);
        }
        return;
    }
    const auto scout = DecodeScoutPacket(p, m_maxRouteNodes);
    if (!scout) {
        NS_LOG_DEBUG("dropped a malformed scout from " << from);
        return;
    }
    m_router->onScout(*scout, ToNodeAddress(from));
}

}  // namespace beeadhoc
}  // namespace ns3
