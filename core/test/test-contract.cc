// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// swarm-core's protocol contract suite (core/testbench/swarm-contract-tests.h,
// its README "Protocol contract suite: how a protocol opts in"; #198) on
// BeeAdHoc's core: determinism (org rule 5), null and sample-less optional
// ports, and scouts with no TTL left or back at their source dropped.
//
// The testbench adapter is beeadhoc-testbench-node.h's BeeNode. Each node's
// traffic is part of its adapter (started in start()), so the suite's contents
// digest can wrap it.
#include "beeadhoc-testbench-node.h"
#include "testbench/swarm-contract-tests.h"

#include <cstdint>
#include <memory>

namespace {

namespace tb = swarm::core::testbench;
using beeadhoc::core::Config;
using beeadhoc::core::NodeAddress;
using beeadhoc::core::Scout;
using beeadhoc::core::ScoutMode;
using beeadhoc::core::test::BeeNode;
using beeadhoc::core::test::Frame;
using beeadhoc::core::test::Traffic;

std::uint64_t fnv1a(const Frame& f) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    auto mix = [&h](std::uint8_t b) {
        h ^= b;
        h *= 0x100000001B3ull;
    };
    mix(f.kind);
    mix(f.type);
    for (std::uint8_t b : f.bytes)
        mix(b);
    return h;
}

}  // namespace

int main() {
    // A 6-node line (the suite's default), 10 s: node 0 sends to node 5 every
    // 0.1 s from 1 s on (enough foreign foragers at node 5 for swarms), node 4
    // to node 1 every 0.25 s, and the 2-3 link is down from 6 s to 7 s (link
    // failure, then a new search).
    Traffic traffic;
    for (int i = 0; i < 80; ++i)
        traffic[0].push_back({1.0 + 0.1 * i, 5});
    for (int i = 0; i < 30; ++i)
        traffic[4].push_back({1.5 + 0.25 * i, 1});
    const Config config{};

    tb::ContractSpec<Frame> spec;
    spec.factory = [config, traffic](tb::NodePorts<Frame>& p, const tb::ContractProviders& prov) {
        return std::make_unique<BeeNode>(p, config, traffic, prov.energy, prov.observer);
    };
    spec.kindOf = [](const Frame& f) { return f.kind; };
    spec.script = [](tb::Network<Frame>& net) {
        net.linkAt(6.0, 2, 3, false);
        net.linkAt(7.0, 2, 3, true);
    };
    spec.payloadHash = fnv1a;
    // A scout's TTL is its hop limit: a forward scout from `origin` toward
    // `dest`, as its source sends it. Its id is one no source here reaches.
    spec.hopLimited = [](NodeAddress origin, NodeAddress dest, int hopLimit) {
        Scout s;
        s.mode = ScoutMode::Forward;
        s.source = origin;
        s.destination = dest;
        s.id = 0xFFFFFFFFu;
        s.ttl = static_cast<std::uint8_t>(hopLimit);
        s.route = {origin};
        return Frame{static_cast<std::uint8_t>(ScoutMode::Forward), 0,
                     beeadhoc::core::encodeScout(s)};
    };
    return tb::runProtocolContract(spec) == 0 ? 0 : 1;
}
