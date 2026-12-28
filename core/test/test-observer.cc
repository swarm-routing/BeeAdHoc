// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// The router observer (swarm-routing/ns3-swarm-core#42, BeeAdHoc#54): a
// recording observer hears every callback from the router and the forager
// store, and attaching it changes no decision and no trace (org rule 5).
#include "beeadhoc-core-tests.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace beeadhoc::core::test {

using swarm::core::CountingObserver;
using swarm::core::IRouterObserver;
using swarm::core::RouteAction;

namespace {

struct Sent {
    std::uint8_t kind;
    bool broadcast;
    std::uint32_t bytes;
};
struct Changed {
    NodeAddress dest;
    NodeAddress nextHop;
    bool added;
};

/// Records every event; it has no state a router could read back.
struct Recorder : IRouterObserver {
    std::vector<Sent> sent;
    std::vector<std::pair<std::uint8_t, std::uint32_t>> received;
    std::vector<Changed> changes;
    std::vector<std::pair<NodeAddress, RouteAction>> decisions;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> states;

    void onControlSent(std::uint8_t k, bool b, std::uint32_t n) override {
        sent.push_back({k, b, n});
    }
    void onControlReceived(std::uint8_t k, std::uint32_t n) override { received.push_back({k, n}); }
    void onRouteChanged(NodeAddress d, NodeAddress h, bool a) override {
        changes.push_back({d, h, a});
    }
    void onDataDecision(NodeAddress d, RouteAction a) override { decisions.push_back({d, a}); }
    void onStateSize(std::uint32_t e, std::uint32_t b) override { states.push_back({e, b}); }
};

int count(const std::vector<Changed>& v, bool added) {
    int n = 0;
    for (const auto& ch : v)
        n += ch.added == added;
    return n;
}

}  // namespace

void TestObserverEvents(Checker& c) {
    Config config;
    config.initialScoutTtl = 4;
    Recorder rec;
    Network net(4, config, 1, 0.001, &rec);  // one observer for the whole chain
    net.chain();
    c.check(net.at(0).routeOutput(3, ForagerType::Energy).action == RouteAction::Queue, "queued");
    net.clock().runUntil(1.0);
    const auto d = net.at(0).routeOutput(3, ForagerType::Energy);
    c.check(d.action == RouteAction::Unicast, "forwarded on the forager");

    // Sent: the origin broadcast + two relays (ttl 4: nodes 1, 2) = 3 forward
    // scouts, then the destination's backward scout, relayed by 2 and 1.
    int forward = 0, backward = 0;
    for (const auto& s : rec.sent) {
        const bool fwd = s.kind == static_cast<std::uint8_t>(ScoutMode::Forward);
        forward += fwd;
        backward += !fwd;
        c.check(s.broadcast == fwd, "forward scouts broadcast, backward ones unicast");
        c.check(s.bytes >= Scout::kFixedWireSize + 4, "bytes include the header and a route");
    }
    c.check(forward == 3 && backward == 3, "control sent, by kind");
    int rxForward = 0, rxBackward = 0;
    for (const auto& r : rec.received) {
        (r.first == static_cast<std::uint8_t>(ScoutMode::Forward) ? rxForward : rxBackward)++;
        c.check(r.second >= Scout::kFixedWireSize + 4, "received bytes include header and route");
    }
    c.check(rxForward >= forward && rxBackward == backward,
            "control received, by kind (a broadcast has several receivers)");

    // The reported size is the encoded size (the Network encodes every send).
    Scout probe;
    probe.route = {0, 1, 2};
    c.check(probe.wireSize() == encodeScout(probe).size(), "wireSize is the encoded size");

    // Three own foragers (one per type) were added; the first take danced.
    c.check(count(rec.changes, true) == 3 && count(rec.changes, false) == 0, "forager adds");
    for (const auto& ch : rec.changes)
        c.check(ch.dest == 3 && ch.nextHop == 1, "route toward 3 through route.front()");
    c.check(rec.decisions.size() == 2 && rec.decisions[0].second == RouteAction::Queue &&
                rec.decisions[1].second == RouteAction::Unicast && rec.decisions[1].first == 3,
            "data decisions: queue then forward");
    c.check(!rec.states.empty() && rec.states.back().first == 3, "footprint counts 3 foragers");
    // 1 destination (12) + 3 foragers x (17 + 4 x 3 hops) = 99.
    c.check(rec.states.back().second == 12 + 3 * (17 + 4 * 3), "footprint bytes follow the model");
    for (std::size_t i = 1; i < rec.states.size(); ++i)
        c.check(rec.states[i] != rec.states[i - 1], "footprint is reported only when it changes");

    // Kind names resolve, and cover every kind sent.
    for (const auto& s : rec.sent)
        c.check(swarm::core::findKindName(kKindNames, s.kind) != nullptr, "kind is named");
    c.check(std::string(swarm::core::findKindName(kKindNames, 2)) == "BACKWARD_SCOUT",
            "BACKWARD_SCOUT");

    // MAXAGE collection removes the three foragers and shrinks the footprint.
    net.clock().runUntil(config.maxAge * 3 + 1.0);
    c.check(count(rec.changes, false) == 3 && rec.states.back() == std::make_pair(0u, 0u),
            "collection: removes reported, footprint back to zero");

    // The data path: each forwarder reports Unicast, the destination Deliver,
    // all toward the packet's destination; a stray route is a reported Drop.
    {
        Recorder rec4;
        Config cfg;
        cfg.initialScoutTtl = 4;
        Network net4(4, cfg, 3, 0.001, &rec4);
        net4.chain();
        net4.at(0).routeOutput(3, ForagerType::Energy);
        net4.clock().runUntil(1.0);
        const auto out = net4.at(0).routeOutput(3, ForagerType::Energy);
        rec4.decisions.clear();
        c.check(net4.carry(out.trailer, ForagerType::Energy).has_value(), "carried");
        using D = std::pair<NodeAddress, RouteAction>;
        c.check(rec4.decisions == std::vector<D>{{3, RouteAction::Unicast},
                                                 {3, RouteAction::Unicast},
                                                 {3, RouteAction::Deliver}},
                "data decisions: forward, forward, deliver");
        RouteTrailer stray{{0, 2, 3}, 0, std::nullopt};
        net4.at(1).forwardData(stray);
        c.check(rec4.decisions.back() == D{3, RouteAction::Drop}, "a stray route: drop");
    }

    // RXMTLISTLENGTH: a Drop is a reported decision too.
    Config small;
    small.scoutRetransmitListLength = 1;
    Recorder rec2;
    Network net2(3, small, 2, 0.001, &rec2);
    net2.at(0).routeOutput(1, ForagerType::Energy);
    net2.at(0).routeOutput(2, ForagerType::Energy);
    c.check(rec2.decisions.back().second == RouteAction::Drop, "drop reported");

    // CountingObserver on the same events: bounded, ordered counters.
    swarm::core::CountingObserver counting(net.clock());
    Network net3(4, config, 1, 0.001, &counting);
    net3.chain();
    net3.at(0).routeOutput(3, ForagerType::Energy);
    net3.clock().runUntil(1.0);
    const auto stats = counting.stats();
    c.check(stats.control.size() == 2 && stats.routeAdds == 3, "counting observer: 2 kinds");
}

namespace {

struct Outcome {
    std::vector<std::string> log;
    std::vector<std::pair<int, NodeAddress>> ready;
    std::vector<std::string> routes;
    std::vector<int> draws;
};

Outcome mesh(std::uint64_t seed, IRouterObserver* observer) {
    Network net(9, Config{}, seed, 0.001, observer);
    for (int i = 0; i < 9; ++i) {
        if (i % 3 != 2) net.link(i, i + 1);
        if (i < 6) net.link(i, i + 3);
    }
    Outcome o;
    auto note = [&](NodeAddress dest, ForagerType t, int node) {
        const auto d = net.at(node).routeOutput(dest, t);
        std::string s = std::to_string(static_cast<int>(d.action)) + ":";
        for (NodeAddress h : d.route)
            s += std::to_string(h) + ",";
        o.routes.push_back(s);
    };
    note(8, ForagerType::Energy, 0);
    note(2, ForagerType::Delay, 6);
    net.clock().runUntil(3.0);
    for (int i = 0; i < 20; ++i)
        note(8, ForagerType::Energy, 0);
    net.clock().runUntil(Config{}.maxAge * 3);  // collection too
    o.log = net.log;
    o.ready = net.ready;
    // The rng's next draw shows whether the observer consumed any.
    o.draws.push_back(net.rng().uniformInt(1000000));
    return o;
}

}  // namespace

void TestObserverReadOnly(Checker& c) {
    Recorder rec;
    const Outcome with = mesh(42, &rec);
    const Outcome without = mesh(42, nullptr);
    c.check(!rec.sent.empty() && !rec.changes.empty(), "the observer heard the run");
    c.check(with.log == without.log, "same trace with and without an observer");
    c.check(with.ready == without.ready, "same RouteReady calls");
    c.check(with.routes == without.routes, "same data decisions");
    c.check(with.draws == without.draws, "the observer drew nothing from the rng");
}

void TestObserverStore(Checker& c) {
    Config config;
    config.foragerArraySize = 2;
    config.fullArrayRejectsNew = false;  // drop-the-oldest, the cap this part reports
    config.maxDestinations = 2;
    config.garbageProbability = 0.0;
    Recorder rec;
    ForagerStore store(config, &rec);
    SeededRng rng(1);
    auto f = [](NodeAddress hop) {
        Forager fg;
        fg.route = {hop, 9};
        fg.dances = 0;
        return fg;
    };
    store.put(5, ForagerType::Energy, f(1), 0.0, rng);
    store.put(5, ForagerType::Energy, f(2), 0.1, rng);
    store.put(5, ForagerType::Energy, f(3), 0.2, rng);  // array cap: the oldest (hop 1) goes
    c.check(count(rec.changes, true) == 3 && count(rec.changes, false) == 1 &&
                rec.changes[2].nextHop == 1 && !rec.changes[2].added,
            "array cap: oldest removed and reported before the add");
    store.put(6, ForagerType::Energy, f(4), 0.3, rng);
    store.put(7, ForagerType::Energy, f(5), 0.4, rng);  // destination cap: evicts 5 (LRU)
    int evicted = 0;
    for (const auto& ch : rec.changes)
        evicted += !ch.added && ch.dest == 5;
    c.check(evicted == 3, "LRU eviction reports each forager of the destination");
    c.check(rec.states.back() == std::make_pair(2u, 2u * 12 + 2u * (17 + 8)), "footprint after");
    // A taken forager with no dances left is used up: removed.
    const std::size_t before = rec.changes.size();
    c.check(store.take(6, ForagerType::Energy, 0.5, rng).has_value(), "take");
    c.check(rec.changes.size() == before + 1 && !rec.changes.back().added, "use removes it");
    // Taking a missing destination reports nothing.
    const std::size_t at = rec.changes.size();
    c.check(!store.take(99, ForagerType::Energy, 0.6, rng).has_value() && rec.changes.size() == at,
            "nothing to take, nothing reported");
    // Listing 13.16's rule (#294): a full array rejects the new forager, and
    // the observer hears neither an add nor a remove.
    Config rejecting = config;
    rejecting.fullArrayRejectsNew = true;
    Recorder quiet;
    ForagerStore full(rejecting, &quiet);
    full.put(5, ForagerType::Energy, f(1), 0.0, rng);
    full.put(5, ForagerType::Energy, f(2), 0.1, rng);
    const std::size_t heard = quiet.changes.size();
    full.put(5, ForagerType::Energy, f(3), 0.2, rng);
    c.check(quiet.changes.size() == heard && full.size(5, ForagerType::Energy) == 2,
            "a rejected forager is not reported");
}

namespace {

/// Runs `onChange` or `onSent` from inside the event, one level deep: a trace
/// callback that calls the core again.
struct Reentrant : Recorder {
    std::function<void(const Changed&)> onChange;
    std::function<void()> onSent;

    void onRouteChanged(NodeAddress d, NodeAddress h, bool a) override {
        Recorder::onRouteChanged(d, h, a);
        if (onChange) once([&] { onChange({d, h, a}); });
    }
    void onControlSent(std::uint8_t k, bool b, std::uint32_t n) override {
        Recorder::onControlSent(k, b, n);
        if (onSent) once(onSent);
    }

private:
    void once(const std::function<void()>& f) {
        if (inside_) return;
        inside_ = true;
        f();
        inside_ = false;
    }
    bool inside_ = false;
};

/// Runs `end` once, at the `nth` report of the kind `on`.
struct LifeEnder : IRouterObserver {
    int on = -1;
    int nth = 0;
    std::function<void()> end;

    void onControlReceived(std::uint8_t, std::uint32_t) override { hear(0); }
    void onControlSent(std::uint8_t, bool, std::uint32_t) override { hear(1); }
    void onRouteChanged(NodeAddress, NodeAddress, bool) override { hear(2); }
    void onDataDecision(NodeAddress, RouteAction) override { hear(3); }
    void onStateSize(std::uint32_t, std::uint32_t) override { hear(4); }

private:
    void hear(int kind) {
        if (kind != on || !end || --nth != 0) return;
        const auto run = std::exchange(end, nullptr);
        run();
    }
};

Forager through(NodeAddress hop, Time created = 0.0, bool own = true) {
    return Forager{{hop, 9}, 0, 0, created, own};
}

}  // namespace

// Each walk of the store reports a removal to an observer that changes the
// store: the sanitizer build (core.yml) sees an iterator kept across the call.
void TestObserverReentry(Checker& c) {
    constexpr auto kEnergy = ForagerType::Energy;
    Config config;
    config.foragerArraySize = 3;
    config.fullArrayRejectsNew = false;
    config.maxDestinations = 2;
    config.garbageProbability = 0.0;
    SeededRng rng(1);
    // Two destinations, 5 with three foragers and 6 with one, all through 1.
    auto fill = [&](ForagerStore& store) {
        for (int i = 0; i < 3; ++i)
            store.put(5, kEnergy, through(1), 0.0, rng);
        store.put(6, kEnergy, through(1), 0.1, rng);
    };
    // Runs `walk` on a filled store whose observer clears it at each removal.
    auto clearedDuring = [&](auto walk) {
        Reentrant rec;
        ForagerStore store(config, &rec);
        fill(store);
        rec.changes.clear();
        rec.onChange = [&](const Changed& ch) {
            if (!ch.added) store.clear();
        };
        walk(store);
        c.check(store.destinations() == 0, "the callback's clear holds");
        return count(rec.changes, false);
    };
    c.check(clearedDuring([&](ForagerStore& s) {
                c.check(s.eraseFirstHop(1) == 4, "eraseFirstHop counts its own removals");
            }) == 4,
            "eraseFirstHop: each forager reported once");
    c.check(clearedDuring([&](ForagerStore& s) { s.collect(config.maxAge + 1.0); }) == 4,
            "collect: each forager reported once");
    c.check(clearedDuring([&](ForagerStore& s) { s.clear(); }) == 4,
            "clear: each forager reported once");
    // The cap evicts 5 (three), the callback clears 6 and the new 7.
    c.check(clearedDuring([&](ForagerStore& s) { s.put(7, kEnergy, through(1), 0.2, rng); }) == 5,
            "put at the destination cap: each forager reported once");
    // The array cap drops one of 5's, the callback the other two, the new one and 6's.
    c.check(clearedDuring([&](ForagerStore& s) { s.put(5, kEnergy, through(1), 0.2, rng); }) == 5,
            "put at the array cap: each forager reported once");
    c.check(clearedDuring([&](ForagerStore& s) {
                c.check(s.take(5, kEnergy, config.foragerLifetime + 1.0, rng).has_value(),
                        "take: past its lifetime, the last one is still used");
            }) == 4,
            "take: each forager reported once");
    // take() discards an expired forager, then copies one that still dances:
    // the removal is reported on that path too.
    {
        struct FirstPick : swarm::core::IRng {
            double uniform() override { return 0.0; }
            int uniformInt(int) override { return 0; }
        } first;
        Reentrant rec;
        ForagerStore store(config, &rec);
        store.put(5, kEnergy, through(1), 0.0, rng);
        Forager young = through(2, 9.0);
        young.dances = 2;
        store.put(5, kEnergy, young, 9.0, rng);
        rec.changes.clear();
        rec.onChange = [&](const Changed&) { store.clear(); };
        const auto f = store.take(5, kEnergy, 9.5, first);
        c.check(f && f->route == young.route && f->dances == 1, "take: the young one dances");
        c.check(count(rec.changes, false) == 2 && rec.changes[0].nextHop == 1,
                "take: the discarded one is reported, then the cleared one");
        c.check(store.destinations() == 0, "take: the callback's clear holds");
    }
    // What a callback stores while the store is cleared stays.
    Reentrant rec;
    ForagerStore store(config, &rec);
    fill(store);
    rec.onChange = [&](const Changed& ch) {
        if (!ch.added) store.put(8, kEnergy, through(2), 0.3, rng);
    };
    store.clear();
    c.check(store.destinations() == 1 && store.size(8, kEnergy) == 3,
            "clear: what the callback stored stays");
}

void TestObserverReentryRouter(Checker& c) {
    constexpr auto kEnergy = ForagerType::Energy;
    const Config config;
    EventQueue clock;
    SeededRng rng(1);
    FixedEnergy energy;
    Reentrant rec;
    int ready = 0;
    Router router(
        0, config, clock, rng, clock, energy, [](const ScoutDecision&) {},
        [&](NodeAddress) { ++ready; }, &rec);
    auto returned = [](NodeAddress dest, std::uint32_t id) {
        Scout s;
        s.mode = ScoutMode::Backward;
        s.source = 0;
        s.destination = dest;
        s.id = id;
        s.route = {0, 1, dest};
        return s;
    };
    router.onScout(returned(3, 100), 1);
    router.onScout(returned(4, 101), 1);
    // A failed link: the callback sends a packet at once, which uses foragers up.
    rec.onChange = [&](const Changed& ch) {
        if (ch.added) return;
        for (int i = 0; i < 20; ++i)
            router.routeOutput(ch.dest, kEnergy);
    };
    c.check(router.onLinkFailure(1) == 6, "both destinations' foragers go");
    rec.onChange = nullptr;
    c.check(router.routeOutput(3, kEnergy).action == RouteAction::Queue, "no route is left");
    c.check(clock.pendingCancellable() == 2, "a search for 3 and one for 4");

    // The scout's own send is answered from inside the callback: the search
    // it belongs to has ended when the send returns, and no timer is left.
    rec.onSent = [&] { router.onScout(returned(5, 102), 1); };
    router.routeOutput(5, kEnergy);
    rec.onSent = nullptr;
    c.check(ready == 3, "the search for 5 was answered");
    c.check(clock.pendingCancellable() == 2, "an ended search leaves no resend timer");

    // A callback takes the node down, or down and up, at each report a call
    // makes: the call stops there. Nothing of the old life is stored, sent or
    // released, and a search the new life began stays.
    Config chatty = config;
    chatty.swarmSize = 2;
    chatty.piggybackOnTcpAcksOnly = false;
    constexpr int kReports = 5;  // ControlRx, ControlTx, RouteChanged, DataDecision, StateSize
    std::array<int, kReports> took{};
    for (const bool restart : {false, true})
        for (int call = 0; call < 6; ++call)
            for (int on = 0; on < kReports; ++on)
                for (int nth = 1; nth <= 6; ++nth) {
                    EventQueue timers;
                    LifeEnder ender;
                    int sent = 0;
                    int released = 0;
                    Router node(
                        0, chatty, timers, rng, timers, energy,
                        [&](const ScoutDecision&) { ++sent; }, [&](NodeAddress) { ++released; },
                        &ender);
                    node.setSwarmSink([&](const SwarmDecision&) { ++sent; });
                    const RouteTrailer in{{3, 1, 0}, 0, RouteTrailer::Piggyback{{3, 1, 0}, 0}};
                    node.onScout(returned(4, 1), 1);
                    if (call == 0) node.deliverData(in, kEnergy);  // a foreign one to carry
                    if (call == 3)
                        for (int i = 0; i < 2; ++i)
                            node.deliverData({{3, 1, 0}, 0, std::nullopt}, kEnergy);
                    sent = released = 0;
                    ender.on = on;
                    ender.nth = nth;
                    ender.end = [&] {
                        node.clear();
                        if (restart) {
                            node.start();
                            node.routeOutput(3, kEnergy);  // a search of the new life
                        }
                        sent = released = 0;  // counted from here
                    };
                    RouteTrailer through{{3, 0, 4}, 0, std::nullopt};
                    switch (call) {
                    case 0: {
                        const auto d = node.routeOutput(3, kEnergy);
                        c.check(ender.end || d.action == RouteAction::Drop,
                                "its packet is dropped");
                        break;
                    }
                    case 1: {
                        const auto d = node.routeOutput(9, kEnergy);  // starts a search
                        c.check(ender.end || d.action == RouteAction::Drop,
                                "its packet is dropped");
                        break;
                    }
                    case 2: {
                        const NodeAddress next = node.forwardData(through);
                        c.check(ender.end || next == swarm::core::kInvalidAddress,
                                "the packet in transit is dropped");
                        break;
                    }
                    case 3:
                        node.deliverData({{3, 1, 0}, 0, std::nullopt}, kEnergy);
                        break;
                    case 4:
                        node.onScout(returned(3, 2), 1);
                        break;
                    default:
                        node.onSwarm({3, 0, kEnergy, {3, 1, 0}, {{{0, 1, 3}, 0}, {{0, 2, 3}, 0}}},
                                     1);
                    }
                    if (ender.end) continue;  // the call makes fewer of these reports
                    ++took[static_cast<std::size_t>(on)];
                    const std::string at = "call " + std::to_string(call) + ", report " +
                                           std::to_string(on) + " no. " + std::to_string(nth) +
                                           (restart ? ", down and up" : ", down");
                    c.check(node.foragers().destinations() == 0, at + ": nothing is stored");
                    c.check(sent == 0 && released == 0, at + ": nothing is sent or released");
                    c.check(node.searching(3) == restart, at + ": the new life's search stays");
                    c.check(!node.searching(9), at + ": the old life's search is gone");
                }
    for (const int n : took)
        c.check(n > 0, "every kind of report took the node down");

    // A callback clears the router while the MAXAGE timer collects: the timer
    // does not go on, and a restarted router has one, not two.
    for (const bool restart : {false, true}) {
        EventQueue timers;
        Reentrant cleared;
        bool ran = false;
        Router node(
            0, config, timers, rng, timers, energy, [](const ScoutDecision&) {}, [](NodeAddress) {},
            &cleared);
        node.onScout(returned(3, 103), 1);
        cleared.onChange = [&](const Changed& ch) {
            if (ch.added || ran) return;
            ran = true;
            node.clear();
            if (restart) node.start();
        };
        timers.runUntil(config.maxAge * 2 + 1.0);
        c.check(ran, "the collector removed the foragers");
        c.check(timers.scheduled() == (restart ? 1u : 0u), "collector timers after a clear");
    }
}

}  // namespace beeadhoc::core::test
