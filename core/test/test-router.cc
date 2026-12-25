// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// Route discovery end to end on small static networks: scouts out and back
// through the codec, foragers at the source, the expanding ring (#5), the
// caps (golden rule 7) and a fixed-seed trace (org rule 5).
#include "beeadhoc-core-tests.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace beeadhoc::core::test {

using swarm::core::RouteAction;

void TestDiscovery(Checker& c) {
    Config config;
    config.initialScoutTtl = 4;
    Network net(4, config, 1);
    net.chain();
    const auto first = net.at(0).routeOutput(3, ForagerType::Energy);
    c.check(first.action == RouteAction::Queue && net.at(0).searching(3), "no forager: queue");
    c.check(net.at(0).routeOutput(3, ForagerType::Delay).action == RouteAction::Queue &&
                net.broadcasts(0) == 1,
            "one scout per destination while it is out");
    net.clock().runUntil(1.0);
    c.check(net.ready == std::vector<std::pair<int, NodeAddress>>{{0, 3}}, "RouteReady once");
    c.check(!net.at(0).searching(3), "the search ends");
    for (ForagerType t : {ForagerType::Energy, ForagerType::Delay, ForagerType::Throughput})
        c.check(net.at(0).foragers().size(3, t) == 1, "one own forager per type (Listing 13.28)");
    c.check(net.at(1).foragers().destinations() == 0, "only the source keeps foragers");

    const auto d = net.at(0).routeOutput(3, ForagerType::Energy);
    c.check(d.action == RouteAction::Unicast && d.route == std::vector<NodeAddress>{1, 2, 3},
            "the forager's route, destination last");
    // 3 links at level 7 rate 8: the forager dances and stays.
    c.check(net.at(0).foragers().size(3, ForagerType::Energy) == 1, "a rated forager dances");
}

void TestResendCancelled(Checker& c) {
    Config config;
    config.initialScoutTtl = 4;
    {
        Network net(4, config, 1);
        net.chain();
        net.at(0).routeOutput(3, ForagerType::Energy);
        c.check(net.clock().pendingCancellable() == 1, "the scout's resend timer is pending");
        net.clock().runUntil(config.scoutResendInterval - 0.01);
        c.check(!net.at(0).searching(3) && net.clock().cancelled() == 1 &&
                    net.clock().pendingCancellable() == 0,
                "the returned scout ends the search and cancels its resend (#97)");
        net.clock().runUntil(10.0);
        c.check(net.broadcasts(0) == 1 && net.ready.size() == 1,
                "the cancelled resend never runs: no second scout, one RouteReady");
    }
    {
        Network net(3, config, 13);
        net.chain();
        net.at(2).routeOutput(0, ForagerType::Energy);
        net.clock().runUntil(1.0);  // 2 knows 0
        net.at(0).routeOutput(2, ForagerType::Energy);
        const std::size_t before = net.clock().cancelled();
        const auto d = net.at(2).routeOutput(0, ForagerType::Energy);
        c.check(net.carry(d.trailer, ForagerType::Energy).has_value(), "2 -> 0 delivered");
        c.check(!net.at(0).searching(2) && net.clock().cancelled() == before + 1,
                "a data packet from the destination ends the search and cancels its resend");
    }
    {
        Network net(3, config, 3);
        net.link(0, 1);  // node 2 is unreachable
        net.at(0).routeOutput(2, ForagerType::Energy);
        net.clock().runUntil(10.0);
        c.check(net.discards.size() == 1 && net.clock().pendingCancellable() == 0 &&
                    net.clock().cancelled() == 0,
                "a search that gives up leaves no timer and cancels none");
    }
}

void TestDestinationLevel(Checker& c) {
    Config config;
    config.initialScoutTtl = 4;
    Network net(3, config, 1);
    net.chain();
    net.energy(2).fraction = 0.05;  // level 0 at the destination only
    net.at(0).routeOutput(2, ForagerType::Energy);
    net.clock().runUntil(1.0);
    const auto d = net.at(0).routeOutput(2, ForagerType::Energy);
    c.check(d.action == RouteAction::Unicast &&
                net.at(0).foragers().size(2, ForagerType::Energy) == 0,
            "the destination's level 0 rates the route 0: used once, no dance (#4)");
}

void TestExpandingRing(Checker& c) {
    const Config config;
    {
        Network net(5, config, 2);
        net.chain();  // 4 links: TTL 2 falls short, TTL 4 reaches
        net.at(0).routeOutput(4, ForagerType::Energy);
        net.clock().runUntil(config.scoutResendInterval - 0.01);
        c.check(net.ready.empty(), "TTL 2 does not reach 4 links");
        net.clock().runUntil(2.0);
        c.check(net.broadcasts(0) == 2 && net.ready.size() == 1, "the TTL 4 resend finds it");
    }
    {
        Network net(3, config, 3);
        net.link(0, 1);  // node 2 is unreachable
        net.at(0).routeOutput(2, ForagerType::Energy);
        net.clock().runUntil(10.0);
        std::vector<std::string> ttls;
        for (const auto& line : net.log)
            if (line.find(" 0>-1 ") != std::string::npos)
                ttls.push_back(line.substr(line.rfind(' ') + 1));
        c.check(ttls == std::vector<std::string>{"ttl2", "ttl4", "ttl8", "ttl10", "ttl10"},
                "TTL 2 -> 4 -> 8 -> 10, two rounds at 10 (#5)");
        c.check(net.discards == std::vector<std::pair<int, NodeAddress>>{{0, 2}} &&
                    !net.at(0).searching(2),
                "then the held packets are dropped");
    }
    {
        Config zero;
        zero.initialScoutTtl = 0;
        zero.maxScoutTtl = 0;
        Network net(2, zero, 7);
        net.at(0).routeOutput(1, ForagerType::Energy);
        net.clock().runUntil(10.0);
        c.check(net.broadcasts(0) == 2 && net.discards.size() == 1,
                "a configured TTL of 0 reads as 1, and the search still gives up");
    }
}

void TestScoutBounds(Checker& c) {
    {
        Config config;
        config.initialScoutTtl = 4;
        Network net(5, config, 4);
        net.link(0, 1);
        net.link(0, 2);
        net.link(1, 3);
        net.link(2, 3);
        net.link(3, 4);
        net.at(0).routeOutput(4, ForagerType::Energy);
        net.clock().runUntil(0.4);
        c.check(net.broadcasts(3) == 1, "the seen list relays a scout once");
        c.check(net.ready.size() == 1, "the diamond's first scout home ends the search");
    }
    {
        Config config;
        config.maxHops = 3;
        config.maxScoutTtl = 10;
        config.initialScoutTtl = 10;
        Network net(6, config, 5);
        net.chain();
        net.at(0).routeOutput(3, ForagerType::Energy);
        net.at(0).routeOutput(5, ForagerType::Energy);
        net.clock().runUntil(5.0);
        c.check(net.ready == std::vector<std::pair<int, NodeAddress>>{{0, 3}},
                "MAXHOPS: a route of 3 links is found, one of 5 is not");
    }
    {
        Config config;
        config.scoutRetransmitListLength = 2;
        Network net(4, config, 6);
        c.check(net.at(0).routeOutput(1, ForagerType::Energy).action == RouteAction::Queue &&
                    net.at(0).routeOutput(2, ForagerType::Energy).action == RouteAction::Queue &&
                    net.at(0).routeOutput(3, ForagerType::Energy).action == RouteAction::Drop,
                "RXMTLISTLENGTH: no search past the cap");
    }
}

void TestDestinationAnswersEveryCopy(Checker& c) {
    // A diamond 0 - {1, 2} - 3: two copies of one scout reach the destination
    // over disjoint paths. The destination turns back each copy ([PG460]
    // §13.5, [W05] §2.2; #242), so the source stores a forager per route.
    Config config;
    config.initialScoutTtl = 4;
    Network net(4, config, 9);
    net.link(0, 1);
    net.link(0, 2);
    net.link(1, 3);
    net.link(2, 3);
    net.at(0).routeOutput(3, ForagerType::Energy);
    net.clock().runUntil(1.0);
    int answers = 0;
    for (const auto& line : net.log)
        if (line.find(" 3>") != std::string::npos) ++answers;
    c.check(answers == 2, "the destination turns back both copies");
    c.check(net.at(0).foragers().size(3, ForagerType::Energy) == 2,
            "two own foragers per type at the source");
    // Draw until the array is used up: each forager is drawn at least once.
    std::set<std::vector<NodeAddress>> routes;
    for (int i = 0; i < 100 && net.at(0).foragers().size(3, ForagerType::Energy) > 0; ++i)
        routes.insert(net.at(0).routeOutput(3, ForagerType::Energy).route);
    c.check(routes == std::set<std::vector<NodeAddress>>{{1, 3}, {2, 3}},
            "one forager over each path");
}

void TestScoutRouteRepeats(Checker& c) {
    Config config;
    config.initialScoutTtl = 4;
    const auto maxNodes = static_cast<std::size_t>(config.maxHops) + 1;
    // A returned scout through the codec, as a neighbour would hand it over.
    const auto backward = [&](NodeAddress dest, std::vector<NodeAddress> route) {
        Scout s;
        s.mode = ScoutMode::Backward;
        s.source = 0;
        s.destination = dest;
        s.id = 77;
        s.ttl = 4;
        s.route = std::move(route);
        return decodeScout(encodeScout(s), maxNodes);
    };
    {
        // At the source: a route that visits a node twice becomes no forager.
        // The data path would drop every packet sent on it (forwardData).
        Network net(4, config, 7);
        net.chain();
        const auto s = backward(3, {0, 1, 2, 1, 3});
        c.check(s.has_value(), "the codec caps the route's length, not its content");
        net.at(0).onScout(*s, 1);
        c.check(net.at(0).foragers().destinations() == 0 && net.ready.empty(),
                "a returned scout with a repeated node: no forager, no RouteReady");
        c.check(net.at(0).routeOutput(3, ForagerType::Energy).action == RouteAction::Queue,
                "so no route with a repeat is handed out");
    }
    {
        // The receiving source as the scout's destination: its route can
        // only be 0 .. 0, a repeat.
        Network net(4, config, 7);
        net.chain();
        const auto s = backward(0, {0, 1, 0});
        c.check(s.has_value(), "decodes");
        net.at(0).onScout(*s, 1);
        c.check(net.at(0).foragers().destinations() == 0 && net.ready.empty(),
                "a scout whose destination is the receiving source: no forager toward itself");
    }
    {
        // At a relay: not passed on toward the source.
        Network net(4, config, 7);
        net.chain();
        const auto s = backward(3, {0, 1, 2, 1, 3});
        net.at(1).onScout(*s, 2);
        net.at(2).onScout(*s, 3);
        net.clock().runUntil(1.0);
        c.check(net.log.empty() && net.at(0).foragers().destinations() == 0,
                "a relay does not forward a returned scout with a repeated node");
        // The same scout without the repeat is relayed home.
        const auto good = backward(3, {0, 1, 2, 3});
        net.at(2).onScout(*good, 3);
        net.clock().runUntil(2.0);
        c.check(net.log.size() == 2 && net.at(0).foragers().size(3, ForagerType::Energy) == 1,
                "a well-formed one is relayed and stored");
    }
}

void TestLifecycle(Checker& c) {
    const Config config;
    {
        Network net(4, config, 8);
        net.chain();
        net.at(0).routeOutput(2, ForagerType::Energy);
        net.clock().runUntil(1.0);
        net.at(0).routeOutput(9, ForagerType::Energy);  // a search with no answer
        c.check(net.at(0).foragers().destinations() == 1 && net.at(0).searching(9),
                "foragers and a search before the node goes down");
        const auto ready = net.ready.size();
        net.at(0).clear();
        const int sent = net.broadcasts(0);
        c.check(net.at(0).foragers().destinations() == 0 && !net.at(0).searching(9),
                "clear() forgets foragers and searches in one call");
        net.clock().runUntil(5.0);
        c.check(net.broadcasts(0) == sent && net.ready.size() == ready && net.discards.empty(),
                "down: no resend, no RouteReady, no DiscardPending");
        // Node 1 was not down: it still holds node 0's scout ids. A counter
        // back at 1 would make it drop this scout as a repeat.
        net.at(0).start();
        net.at(0).routeOutput(2, ForagerType::Energy);
        net.clock().runUntil(5.4);
        c.check(net.broadcasts(0) == sent + 1 && net.at(0).foragers().destinations() == 1,
                "up again: the first scout finds the route");
    }
    {
        // The relay: its seen list and the scout waiting out its jitter.
        Network net(3, config, 8);
        net.link(0, 1);
        Scout s;
        s.source = 0;
        s.destination = 2;
        s.id = 1;
        s.ttl = 2;
        s.route = {0};
        net.at(1).onScout(s, 0);
        net.at(1).clear();
        net.clock().runUntil(1.0);
        c.check(net.broadcasts(1) == 0, "a relay scheduled before clear() is not sent");
        net.at(1).start();
        net.at(1).onScout(s, 0);
        net.at(1).onScout(s, 0);
        net.clock().runUntil(2.0);
        c.check(net.broadcasts(1) == 1, "the seen list starts empty, and works");
        // Down and up again within the jitter: the old timer runs in the new
        // life. A plain up/down flag would let it send.
        s.id = 2;
        net.at(1).onScout(s, 0);
        net.at(1).clear();
        net.at(1).start();
        net.clock().runUntil(3.0);
        c.check(net.broadcasts(1) == 1, "a relay from before the restart is not sent after it");
        s.id = 3;
        net.at(1).onScout(s, 0);
        net.clock().runUntil(4.0);
        c.check(net.broadcasts(1) == 2, "a scout after the restart is relayed once");
    }
    {
        // One collector chain per life: the old one ends at its next run.
        Network net(1, config, 8);
        net.at(0).clear();
        net.at(0).start();
        net.clock().runUntil(3.5 * config.maxAge);
        c.check(net.clock().scheduled() == 1, "one MAXAGE collector after a quick restart");
    }
    for (const bool restarted : {true, false}) {
        // The collector alone (no collection on a put) after a clear().
        Config idle = config;
        idle.garbageProbability = 0.0;
        Network net(2, idle, 8);
        net.chain();
        net.at(0).clear();
        if (restarted) net.at(0).start();
        net.at(0).routeOutput(1, ForagerType::Energy);
        net.clock().runUntil(3 * idle.maxAge);
        c.check((net.at(0).foragers().destinations() == 0) == restarted,
                "the MAXAGE collector stops at clear() and runs again after start()");
    }
}

void TestLateScout(Checker& c) {
    // A returned scout with no search out for its destination (a late answer
    // to an earlier ring, after the search ended): its foragers are added, and
    // RouteReady is called again (#104: kept, see Router::onBackwardScout).
    Config config;
    config.initialScoutTtl = 4;
    Network net(4, config, 8);
    net.chain();
    net.at(0).routeOutput(3, ForagerType::Energy);
    net.clock().runUntil(1.0);
    c.check(!net.at(0).searching(3) && net.ready.size() == 1 &&
                net.at(0).foragers().size(3, ForagerType::Energy) == 1,
            "the search ended with one forager per type");
    Scout late;
    late.mode = ScoutMode::Backward;
    late.source = 0;
    late.destination = 3;
    late.id = 1;
    late.ttl = 4;
    late.route = {0, 1, 2, 3};
    net.at(0).onScout(late, 1);
    c.check(net.at(0).foragers().size(3, ForagerType::Energy) == 2, "a late scout adds foragers");
    c.check(net.ready == std::vector<std::pair<int, NodeAddress>>{{0, 3}, {0, 3}} &&
                !net.at(0).searching(3),
            "RouteReady again, with no search out; none is started");
}

namespace {

std::vector<std::string> meshTrace(std::uint64_t seed) {
    Network net(9, Config{}, seed);
    for (int i = 0; i < 9; ++i) {  // a 3 x 3 grid
        if (i % 3 != 2) net.link(i, i + 1);
        if (i < 6) net.link(i, i + 3);
    }
    net.at(0).routeOutput(8, ForagerType::Energy);
    net.at(6).routeOutput(2, ForagerType::Delay);
    net.clock().runUntil(3.0);
    for (int i = 0; i < 20; ++i) {
        const auto d = net.at(0).routeOutput(8, ForagerType::Energy);
        std::string hops;
        for (NodeAddress h : d.route)
            hops += std::to_string(h) + ",";
        net.log.push_back("route " + hops);
    }
    return net.log;
}

}  // namespace

void TestRouterDeterminism(Checker& c) {
    const auto a = meshTrace(42);
    c.check(!a.empty() && a == meshTrace(42), "same seed, byte-identical trace");
    c.check(a != meshTrace(43), "another seed, another trace (the jitter)");
}

}  // namespace beeadhoc::core::test
