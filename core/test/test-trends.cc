// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// Algorithmic trends of BeeAdHoc's core on swarm-core's discrete-event
// testbench (#128): an ideal MAC and a scripted topology, so a failure here is
// the algorithm's, not the PHY's or the harness's. Trends and bounds, never
// exact counts; each bound is derived in the comment beside it.
#include "beeadhoc-check.h"
#include "beeadhoc-testbench-node.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace tb = swarm::core::testbench;
using beeadhoc::core::Config;
using beeadhoc::core::NodeAddress;
using beeadhoc::core::ScoutMode;
using beeadhoc::core::test::BeeNode;
using beeadhoc::core::test::Checker;
using beeadhoc::core::test::Frame;
using beeadhoc::core::test::Traffic;
using Net = tb::Network<Frame>;

constexpr auto kForward = static_cast<std::uint8_t>(ScoutMode::Forward);

/// A battery that reads a fixed fraction.
class Battery : public swarm::core::IEnergy {
public:
    explicit Battery(double fraction) : fraction_(fraction) {}
    double residualEnergyFraction() const override { return fraction_; }

private:
    double fraction_;
};

/// A network of BeeNodes; a node without an entry in `batteries` has no
/// battery data (level 7).
std::unique_ptr<Net> makeNet(tb::Topology topology, std::uint64_t seed, const Config& config,
                             const Traffic& traffic,
                             const std::map<NodeAddress, Battery>& batteries = {}) {
    auto net = std::make_unique<Net>(std::move(topology), tb::NetworkConfig{.seed = seed},
                                     [](const Frame& f) { return f.kind; });
    net->install([&](tb::NodePorts<Frame>& p) {
        const auto it = batteries.find(p.address());
        return std::make_unique<BeeNode>(p, config, traffic,
                                         it == batteries.end() ? nullptr : &it->second);
    });
    return net;
}

/// `packets` from node 0 to `dest`, one every `gap` seconds from t = 1 s.
Traffic flow(NodeAddress dest, int packets, double gap) {
    Traffic t;
    for (int i = 0; i < packets; ++i)
        t[0].push_back({1.0 + gap * i, dest});
    return t;
}

tb::Topology grid(int side) {
    tb::Topology t(static_cast<std::size_t>(side * side));
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            if (x + 1 < side) t.connect(y * side + x, y * side + x + 1);
            if (y + 1 < side) t.connect(y * side + x, (y + 1) * side + x);
        }
    }
    return t;
}

/// The destination is cut off: the expanding ring stays bounded and gives up.
void TestRingBounded(Checker& c) {
    const Config config;
    // The ring's scouts: one per TTL doubling below maxScoutTtl, then
    // maxRoundsAtMaxTtl at it (fidelity row "Scout TTL growth and give-up").
    int rounds = config.maxRoundsAtMaxTtl;
    for (int ttl = config.initialScoutTtl; ttl < config.maxScoutTtl; ttl *= 2)
        ++rounds;
    // It gives up one resend interval after the last of them.
    const double giveUp = 1.0 + rounds * config.scoutResendInterval;
    for (std::uint64_t seed = 1; seed <= 5; ++seed) {
        tb::Topology cut = grid(4);
        cut.partition({15});
        auto net = makeNet(std::move(cut), seed, config, flow(15, 1, 1.0));
        net->run(giveUp + 0.1);
        const auto& source = net->nodeAs<BeeNode>(0);
        const std::uint64_t scouts = net->sent(kForward);
        c.check(net->sentBy(0) <= static_cast<std::uint64_t>(rounds),
                "the source sends at most one scout per ring");
        // The seen list lets each of the 15 nodes on this side send a scout
        // at most once, whatever the number of paths.
        c.check(scouts > net->sentBy(0) && scouts <= static_cast<std::uint64_t>(rounds) * 15,
                "a flood is at most one scout per node and ring");
        c.check(source.discarded == std::vector<NodeAddress>{15} && !source.router().searching(15),
                "then the search gives up, once");
        net->run(giveUp + 100.0);
        c.check(net->sentTotal() == scouts, "and nothing more is sent");

        auto whole = makeNet(grid(4), seed, config, flow(15, 1, 1.0));
        whole->run(giveUp + 0.1);
        c.check(whole->nodeAs<BeeNode>(15).received[0] == 1 && whole->sent(kForward) < scouts,
                "a reachable destination is found with fewer scouts");
    }
}

/// A flow pauses, its path breaks beyond the source's first hop (which gets no
/// error message) and another one opens. After MAXAGE the source has forgotten
/// the old route and finds the new one; with no MAXAGE collection it still
/// sends on the stale forager, and the packet is lost.
void TestMaxAgeForgets(Checker& c) {
    // 0 - 1 - 2 - 5 breaks at 2 - 5; 0 - 3 - 4 - 5 opens. Three packets, then
    // one more after the pause: a 3-link forager with every level at 7 dances
    // more often than that (Listing 13.15), so one is left in the store.
    for (const bool collects : {true, false}) {
        Config config;
        if (!collects) config.maxAge = 1e6;
        // A destination idle for more than MAXAGE goes at the collector's next
        // run, at most MAXAGE later.
        const double resume = 1.2 + 2 * Config{}.maxAge + 1.0;
        for (std::uint64_t seed = 1; seed <= 5; ++seed) {
            tb::Topology t(6);
            t.connect({{0, 1}, {1, 2}, {2, 5}, {3, 4}, {4, 5}});
            Traffic traffic = flow(5, 3, 0.1);
            traffic[0].push_back({resume, 5});
            auto net = makeNet(std::move(t), seed, config, traffic);
            net->linkAt(5.0, 2, 5, false);
            net->linkAt(5.0, 0, 3, true);
            net->run(resume - 0.5);
            const auto& source = net->nodeAs<BeeNode>(0);
            c.check(net->nodeAs<BeeNode>(5).received[0] == 3 && source.sent.size() == 3,
                    "delivered over the first path");
            c.check((source.router().foragers().destinations() == 0) == collects,
                    "the stale foragers are gone only with MAXAGE");
            net->run(resume + 10.0);
            c.check(source.sent.size() == 4, "the late packet is sent");
            if (source.sent.size() != 4) continue;
            c.check((source.sent.back().route.front() == 3) == collects,
                    "over the new path only with MAXAGE");
            c.check((net->nodeAs<BeeNode>(5).received[0] == 4) == collects,
                    "and only then delivered");
        }
    }
}

/// How many of node 0's packets to node 3 took relay 1, and how many relay 2
/// (0 - 1 - 3, 0 - 2 - 3), over 20 seeds.
std::pair<int, int> relayUse(const std::map<NodeAddress, Battery>& batteries) {
    std::pair<int, int> use{0, 0};
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        tb::Topology t(4);
        t.connect({{0, 1}, {0, 2}, {1, 3}, {2, 3}});
        auto net = makeNet(std::move(t), seed, Config{}, flow(3, 100, 0.1), batteries);
        net->run(15.0);
        for (const BeeNode::Sent& s : net->nodeAs<BeeNode>(0).sent)
            ++(s.route.front() == 1 ? use.first : use.second);
    }
    return use;
}

/// A relay with a lower battery carries less: its foragers are rated lower, so
/// they are copied for fewer packets (Listing 13.15).
void TestBatteryMovesTraffic(Checker& c) {
    const auto [even1, even2] = relayUse({});
    const auto [low1, high2] = relayUse({{1, Battery(0.2)}});
    const auto [high1, low2] = relayUse({{2, Battery(0.2)}});
    // At 20 % (level 2) a 2-link forager gets 1 dance instead of 10. The draw
    // is still uniform over the foragers held, so the shift is well short of
    // 10 to 1; half the even share is a margin no seed noise crosses.
    c.check(even1 > 0 && even2 > 0, "even batteries: both relays carry packets");
    c.check(2 * low1 < even1 && 2 * low1 < high2, "relay 1 low: its share falls");
    c.check(2 * low2 < even2 && 2 * low2 < high1, "relay 2 low: its share falls");
    std::printf("     packets by relay 1/2: even %d/%d, relay 1 low %d/%d, relay 2 low %d/%d\n",
                even1, even2, low1, high2, high1, low2);
}

/// Org rule 5: one seed and script, one digest over every event on the air.
void TestDigest(Checker& c) {
    const auto digest = [](std::uint64_t seed) {
        auto net = makeNet(grid(4), seed, Config{}, flow(15, 50, 0.1));
        net->linkAt(3.0, 14, 15, false);
        net->run(10.0);
        return net->digest();
    };
    c.check(digest(1) == digest(1), "the same seed gives the same digest");
    c.check(digest(1) != digest(2), "another seed (the relay jitter) another");
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, void (*)(Checker&)>> tests{
        {"trend: the expanding ring is bounded on a partition", TestRingBounded},
        {"trend: MAXAGE forgets a stale route", TestMaxAgeForgets},
        {"trend: a low battery moves traffic away", TestBatteryMovesTraffic},
        {"determinism: same seed, same digest", TestDigest},
    };
    int failed = 0;
    for (const auto& [name, run] : tests) {
        Checker c;
        run(c);
        for (const std::string& f : c.failures())
            std::printf("FAIL %s: %s\n", name, f.c_str());
        std::printf("%s %s\n", c.failures().empty() ? "ok  " : "FAIL", name);
        failed += c.failures().empty() ? 0 : 1;
    }
    return failed == 0 ? 0 : 1;
}
