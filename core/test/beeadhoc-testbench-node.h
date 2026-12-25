// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// BeeAdHoc's core on swarm-core's discrete-event testbench
// (testbench/swarm-testbench.h): the one adapter test-contract.cc (#198) and
// test-trends.cc (#128) share. It carries out the Router's decisions as the
// ns-3 adapter does: scouts, swarms and data trailers cross the air through
// their wire codecs, a data packet with no forager waits for RouteReady, and
// an undelivered unicast is a link failure. A scripted link change
// (linkChanged) is ignored, as in ns-3, where a node learns of a broken link
// only from a packet it could not deliver.
#ifndef BEEADHOC_CORE_TESTBENCH_NODE_H
#define BEEADHOC_CORE_TESTBENCH_NODE_H

#include "../beeadhoc-router.h"
#include "testbench/swarm-testbench.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace beeadhoc::core::test {

namespace tb = swarm::core::testbench;

/// The data packet's kind on the testbench air: after the control kinds
/// (kKindNames: the two scout modes, the swarm).
inline constexpr std::uint8_t kDataKind = 4;

/// One frame on the air: its kind, the forager type (data only) and the
/// encoded header (scout, swarm or RouteTrailer).
struct Frame {
    std::uint8_t kind = 0;
    std::uint8_t type = 0;
    std::vector<std::uint8_t> bytes;
};

/// The testbench clock is const; the Router takes a mutable IClock.
class ClockRef : public swarm::core::IClock {
public:
    explicit ClockRef(const swarm::core::IClock& clock) : clock_(clock) {}
    Time now() const override { return clock_.now(); }

private:
    const swarm::core::IClock& clock_;
};

/// The suite hands an IEnergy (or none); the Router reads an IEnergyProvider.
/// None is the NullEnergyProvider (Unknown); a present port is a battery
/// reading its fraction (NaN when it has no sample).
class EnergyBridge : public swarm::core::IEnergyProvider {
public:
    explicit EnergyBridge(const swarm::core::IEnergy* energy) : energy_(energy) {}
    swarm::core::EnergySnapshot snapshot() const override {
        if (energy_ == nullptr) return {};
        return {swarm::core::PowerSource::Battery, energy_->residualEnergyFraction()};
    }

private:
    const swarm::core::IEnergy* energy_;
};

/// The data packets each node originates: (time, destination).
using Traffic = std::map<NodeAddress, std::vector<std::pair<Time, NodeAddress>>>;

class BeeNode : public tb::INodeAdapter<Frame> {
public:
    /// `energy` and `observer` may be null: none.
    BeeNode(tb::NodePorts<Frame>& ports, const Config& config, const Traffic& traffic,
            const swarm::core::IEnergy* energy = nullptr,
            swarm::core::IRouterObserver* observer = nullptr)
        : ports_(ports), config_(config), clock_(ports.clock()), energy_(energy),
          router_(
              ports.address(), config_, clock_, ports.rng(), ports.timers(), energy_,
              [this](const ScoutDecision& d) { onScoutDecision(d); },
              [this](NodeAddress dest) { onRouteReady(dest); }, observer) {
        router_.setSwarmSink([this](const SwarmDecision& d) { onSwarmDecision(d); });
        if (auto it = traffic.find(ports.address()); it != traffic.end()) sends_ = it->second;
    }

    void start() override {
        for (const auto& [at, dest] : sends_)
            ports_.timers().schedule(at, [this, dest] { originate(dest); });
    }

    void receive(NodeAddress from, const Frame& f) override {
        const std::size_t maxNodes = static_cast<std::size_t>(config_.maxHops) + 1;
        if (f.kind == static_cast<std::uint8_t>(ScoutMode::Forward) ||
            f.kind == static_cast<std::uint8_t>(ScoutMode::Backward)) {
            if (auto s = decodeScout(f.bytes, maxNodes)) router_.onScout(*s, from);
        } else if (f.kind == kSwarmKind) {
            if (auto s = decodeSwarm(f.bytes, maxNodes, config_.swarmSize))
                router_.onSwarm(*s, from);
        } else if (f.kind == kDataKind) {
            auto t = decodeTrailer(f.bytes, maxNodes);
            if (!t || t->route.empty()) return;
            const auto type = static_cast<ForagerType>(f.type);
            if (t->route.back() == ports_.address()) {
                ++received[t->route.front()];
                router_.deliverData(*t, type);
                return;
            }
            const NodeAddress next = router_.forwardData(*t);
            if (next != swarm::core::kInvalidAddress) ports_.unicast(next, data(*t, type));
        }
    }

    void undelivered(NodeAddress to, const Frame& /*f*/) override { router_.onLinkFailure(to); }

    const Router& router() const { return router_; }

    /// A data packet this node sent on a forager.
    struct Sent {
        Time at;
        std::vector<NodeAddress> route;  ///< the hops after this node
    };
    std::vector<Sent> sent;               ///< in order
    std::vector<NodeAddress> discarded;   ///< destinations whose search gave up
    std::map<NodeAddress, int> received;  ///< data packets that ended here, per source

private:
    static Frame data(const RouteTrailer& t, ForagerType type) {
        return {kDataKind, static_cast<std::uint8_t>(type), encodeTrailer(t)};
    }

    void originate(NodeAddress dest) {
        const DataDecision d = router_.routeOutput(dest, ForagerType::Energy);
        if (d.action == swarm::core::RouteAction::Unicast && !d.route.empty()) {
            sent.push_back({clock_.now(), d.route});
            ports_.unicast(d.route.front(), data(d.trailer, ForagerType::Energy));
        } else if (d.action == swarm::core::RouteAction::Queue)
            ++held_[dest];
    }

    void onRouteReady(NodeAddress dest) {
        auto it = held_.find(dest);
        if (it == held_.end()) return;
        const int n = it->second;
        held_.erase(it);
        for (int i = 0; i < n; ++i)
            originate(dest);
    }

    void onScoutDecision(const ScoutDecision& d) {
        if (d.action == swarm::core::RouteAction::DiscardPending) {
            held_.erase(d.nextHop);
            discarded.push_back(d.nextHop);
            return;
        }
        if (!d.message) return;
        const Frame f{static_cast<std::uint8_t>(d.message->mode), 0, encodeScout(*d.message)};
        if (d.action == swarm::core::RouteAction::Broadcast)
            ports_.broadcast(f);
        else if (d.action == swarm::core::RouteAction::Unicast)
            ports_.unicast(d.nextHop, f);
    }

    void onSwarmDecision(const SwarmDecision& d) {
        if (d.action != swarm::core::RouteAction::Unicast || !d.message) return;
        ports_.unicast(d.nextHop, {kSwarmKind, 0, encodeSwarm(*d.message)});
    }

    tb::NodePorts<Frame>& ports_;
    Config config_;
    ClockRef clock_;
    EnergyBridge energy_;
    Router router_;
    std::vector<std::pair<Time, NodeAddress>> sends_;
    std::map<NodeAddress, int> held_;  ///< packets waiting for a route, per destination
};

}  // namespace beeadhoc::core::test

#endif  // BEEADHOC_CORE_TESTBENCH_NODE_H
