// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
#include "beeadhoc-router.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace beeadhoc::core {

using swarm::core::RouteAction;

Router::Router(NodeAddress self, const Config& config, swarm::core::IClock& clock,
               swarm::core::IRng& rng, swarm::core::ITimerScheduler& timers,
               const swarm::core::IEnergyProvider& energy, Sink sink, RouteReady routeReady,
               swarm::core::IRouterObserver* observer)
    : self_(self), config_(config), clock_(clock), rng_(rng), timers_(timers), energy_(energy),
      sink_(std::move(sink)), routeReady_(std::move(routeReady)), observer_(observer),
      store_(config, observer), seen_(config.scoutSeenListLength) {
    start();
}

void Router::start() {
    ++life_;
    // The MAXAGE timer of [PG460] §13.3, read as the same age-based collection
    // run every MAXAGE (fidelity row IPT_BEEADHOC_MAXAGE).
    if (config_.maxAge > 0.0) scheduleCollect();
}

void Router::clear() {
    ++life_;
    for (const auto& [dest, search] : searches_)
        timers_.cancel(search.resend);
    searches_.clear();
    seen_.clear();
    store_.clear();
}

std::uint8_t Router::ownLevel() const {
    return batteryLevel(energy_.snapshot().residualFraction());
}

DataDecision Router::decide(NodeAddress dest, DataDecision d) {
    const std::uint64_t life = life_;
    if (observer_) observer_->onDataDecision(dest, d.action);
    if (life != life_) return {RouteAction::Drop, {}, {}};
    return d;
}

void Router::emit(const ScoutDecision& d) {
    const std::uint64_t life = life_;
    // DiscardPending is the adapter's cue to drop held packets, not a send.
    if (observer_ && d.message)
        observer_->onControlSent(static_cast<std::uint8_t>(d.message->mode),
                                 d.action == RouteAction::Broadcast,
                                 static_cast<std::uint32_t>(d.message->wireSize()));
    if (life == life_) sink_(d);
}

std::size_t Router::maxRouteNodes() const {
    return static_cast<std::size_t>(std::max(config_.maxHops, 1)) + 1;
}

namespace {

/// A route from the wire visits no node twice: a repeated address would send
/// a packet back and forth between two of its nodes (a loop).
bool loopFree(const std::vector<NodeAddress>& route) {
    for (auto it = route.begin(); it != route.end(); ++it)
        if (std::find(it + 1, route.end(), *it) != route.end()) return false;
    return true;
}

}  // namespace

DataDecision Router::routeOutput(NodeAddress dest, ForagerType type, bool tcpAck) {
    const std::uint64_t life = life_;
    auto f = store_.take(dest, type, clock_.now(), rng_);
    if (life != life_) return decide(dest, {RouteAction::Drop, {}, {}});
    if (f && !f->route.empty()) {
        DataDecision d{RouteAction::Unicast, std::move(f->route), {}};
        d.trailer.route.reserve(d.route.size() + 1);
        d.trailer.route.push_back(self_);
        d.trailer.route.insert(d.trailer.route.end(), d.route.begin(), d.route.end());
        d.trailer.info = 0;  // the source writes no level (Listing 13.6)
        // One foreign forager rides home to its owner, `dest` (§13.7.1;
        // fidelity row "Foreign foragers piggybacked per data packet"); with
        // piggybackOnTcpAcksOnly, on a TCP acknowledgement only (#293).
        if (auto home = !config_.piggybackOnTcpAcksOnly || tcpAck
                            ? store_.takeForeign(dest, type, clock_.now())
                            : std::nullopt) {
            RouteTrailer::Piggyback p;
            p.route.reserve(home->route.size() + 1);
            p.route.push_back(self_);
            p.route.insert(p.route.end(), home->route.begin(), home->route.end());
            p.info = home->info;
            d.trailer.piggyback = std::move(p);
        }
        if (life != life_) return decide(dest, {RouteAction::Drop, {}, {}});
        return decide(dest, std::move(d));
    }
    if (searches_.contains(dest)) return decide(dest, {RouteAction::Queue, {}, {}});
    if (searches_.size() >= config_.scoutRetransmitListLength)
        return decide(dest, {RouteAction::Drop, {}, {}});
    Search& search = searches_[dest];
    // A TTL of 0 would never grow, so the ring could never give up: at least 1.
    search.ttl = std::max<std::uint8_t>(std::min(config_.initialScoutTtl, config_.maxScoutTtl), 1);
    sendScout(dest, search);
    if (life != life_) return decide(dest, {RouteAction::Drop, {}, {}});
    return decide(dest, {RouteAction::Queue, {}, {}});
}

NodeAddress Router::forwardData(RouteTrailer& trailer) {
    const NodeAddress dest =
        trailer.route.empty() ? swarm::core::kInvalidAddress : trailer.route.back();
    const auto at = std::find(trailer.route.begin(), trailer.route.end(), self_);
    if (trailer.route.size() > maxRouteNodes() || at == trailer.route.end() ||
        at == trailer.route.begin() || at + 1 == trailer.route.end() || !loopFree(trailer.route)) {
        if (observer_) observer_->onDataDecision(dest, RouteAction::Drop);
        return swarm::core::kInvalidAddress;
    }
    // FORWARD chain (Listing 13.7): shift left 3 bits, write this host's level.
    trailer.info = pushInfo(trailer.info, ownLevel());
    const std::uint64_t life = life_;
    if (observer_) observer_->onDataDecision(dest, RouteAction::Unicast);
    return life == life_ ? *(at + 1) : swarm::core::kInvalidAddress;
}

void Router::deliverData(const RouteTrailer& trailer, ForagerType type) {
    const auto& route = trailer.route;
    if (route.size() < 2 || route.size() > maxRouteNodes() || route.back() != self_ ||
        !loopFree(route))
        return;
    const std::uint64_t life = life_;
    if (observer_) observer_->onDataDecision(self_, RouteAction::Deliver);
    if (life != life_) return;
    const NodeAddress source = route.front();
    const Time now = clock_.now();

    // INPUT chain (§12.1.3, §13.7.1): the packet's route, reversed, is a
    // 'foreign' forager for its source. Its L values are the L - 1 forwarders'
    // levels and this node's own, the L-th (maintainer decision 2026-11-10,
    // #4). The rating reads only their minimum and average, so the order the
    // levels were written in does not matter for the reversed route.
    Forager foreign;
    foreign.route.assign(route.rbegin() + 1, route.rend());
    foreign.info = pushInfo(trailer.info, ownLevel());
    foreign.dances = rateForager(foreign.route.size(), foreign.info, config_);
    foreign.created = now;
    foreign.own = false;
    store_.put(source, type, std::move(foreign), now, rng_);
    if (life != life_) return;

    // A forager of this node's that rode home on the packet (§13.7.1): from
    // the source back to this node, so reversed it leads from here to the
    // source. It is 'own' again, rated afresh from the info it carries (repo
    // choice, #36: the report does not say how a returning forager's dances
    // are set; a fresh rating is what a returned scout gets, Listing 13.28).
    if (const auto& p = trailer.piggyback;
        p && p->route.size() >= 2 && p->route.size() <= maxRouteNodes() &&
        p->route.front() == source && p->route.back() == self_ && loopFree(p->route)) {
        Forager mine;
        mine.route.assign(p->route.rbegin() + 1, p->route.rend());
        mine.info = p->info;
        mine.dances = rateForager(mine.route.size(), mine.info, config_);
        mine.created = now;
        mine.own = true;
        store_.put(source, type, std::move(mine), now, rng_);
        if (life != life_) return;
    }
    routeFound(source);
    if (life == life_) maybeSwarm(source, type);
}

void Router::maybeSwarm(NodeAddress source, ForagerType type) {
    // Listing 13.30: more than SWARMSIZE foreign foragers and fewer than
    // SWARMSIZE_OWN own ones for this source: the flow looks one-way.
    if (!swarmSink_ || config_.swarmSize == 0) return;
    if (store_.count(source, type, false) <= config_.swarmSize ||
        store_.count(source, type, true) >= config_.swarmSizeOwn)
        return;
    Swarm swarm;
    swarm.source = self_;
    swarm.destination = source;
    swarm.type = type;
    const Time now = clock_.now();
    const std::uint64_t life = life_;
    for (std::size_t i = 0; i < config_.swarmSize; ++i) {
        auto f = store_.takeForeign(source, type, now);  // the oldest first
        if (life != life_) return;
        if (!f) break;
        // The swarm travels on its first forager's route (§13.7.3: "one
        // source-routed packet"; which route is a repo choice, #36).
        if (swarm.route.empty()) {
            swarm.route.push_back(self_);
            swarm.route.insert(swarm.route.end(), f->route.begin(), f->route.end());
        }
        // Reversed by the sender (§13.7.3): the owner first, this node last.
        Swarm::Cargo c;
        c.route.assign(f->route.rbegin(), f->route.rend());
        c.route.push_back(self_);
        c.info = f->info;
        swarm.foragers.push_back(std::move(c));
    }
    if (swarm.route.size() < 2) return;
    const NodeAddress next = swarm.route[1];
    emitSwarm(SwarmDecision::unicast(next, std::move(swarm)));
}

void Router::emitSwarm(const SwarmDecision& d) {
    const std::uint64_t life = life_;
    if (observer_ && d.message)
        observer_->onControlSent(Swarm::kKind, false,
                                 static_cast<std::uint32_t>(d.message->wireSize()));
    if (swarmSink_ && life == life_) swarmSink_(d);
}

void Router::onSwarm(const Swarm& swarm, NodeAddress /*from*/) {
    const std::uint64_t life = life_;
    if (observer_)
        observer_->onControlReceived(Swarm::kKind, static_cast<std::uint32_t>(swarm.wireSize()));
    if (life != life_) return;
    const auto& route = swarm.route;
    if (route.size() < 2 || route.size() > maxRouteNodes() || route.front() != swarm.source ||
        route.back() != swarm.destination || swarm.foragers.size() > config_.swarmSize ||
        !loopFree(route))
        return;
    const auto at = std::find(route.begin(), route.end(), self_);
    if (at == route.end() || at == route.begin()) return;
    if (at + 1 != route.end()) {
        emitSwarm(SwarmDecision::unicast(*(at + 1), swarm));
        return;
    }
    // Home (§13.7.5): each forager is 'own' again, a route from here to the
    // swarm's sender, rated afresh from its info as a returned scout is
    // (Listing 13.28; the same repo choice as a piggybacked forager, #36).
    const Time now = clock_.now();
    bool any = false;
    for (const Swarm::Cargo& c : swarm.foragers) {
        if (c.route.size() < 2 || c.route.size() > maxRouteNodes() || c.route.front() != self_ ||
            c.route.back() != swarm.source || !loopFree(c.route))
            continue;
        Forager f;
        f.route.assign(c.route.begin() + 1, c.route.end());
        f.info = c.info;
        f.dances = rateForager(f.route.size(), f.info, config_);
        f.created = now;
        f.own = true;
        store_.put(swarm.source, swarm.type, std::move(f), now, rng_);
        if (life != life_) return;
        any = true;
    }
    if (any) routeFound(swarm.source);
}

std::size_t Router::onLinkFailure(NodeAddress neighbor) {
    return store_.eraseFirstHop(neighbor);
}

void Router::routeFound(NodeAddress dest) {
    // Any route to `dest` ends its search, an earlier ring's scout included,
    // and the held packets go.
    if (!endSearch(dest)) return;
    routeReady_(dest);
}

bool Router::endSearch(NodeAddress dest) {
    const auto it = searches_.find(dest);
    if (it == searches_.end()) return false;
    timers_.cancel(it->second.resend);
    searches_.erase(it);
    return true;
}

void Router::sendScout(NodeAddress dest, Search& search) {
    search.id = nextScoutId_++;
    if (search.ttl >= std::max<std::uint8_t>(config_.maxScoutTtl, 1)) ++search.roundsAtMax;
    Scout s;
    s.mode = ScoutMode::Forward;
    s.source = self_;
    s.destination = dest;
    s.id = search.id;
    s.ttl = search.ttl;
    s.route = {self_};
    seen_.record(self_, s.id);  // its own scout echoed back is a repeat
    const std::uint32_t id = search.id;
    emit(ScoutDecision::broadcast(std::move(s)));
    // The observer or the sink may have ended the search: look it up again.
    const auto it = searches_.find(dest);
    if (it == searches_.end() || it->second.id != id) return;
    it->second.resend = timers_.scheduleCancellable(config_.scoutResendInterval,
                                                    [this, dest, id] { onResendTimer(dest, id); });
}

void Router::onResendTimer(NodeAddress dest, std::uint32_t id) {
    auto it = searches_.find(dest);
    // Answered or superseded: a scheduler without cancel still runs it.
    if (it == searches_.end() || it->second.id != id) return;
    Search& search = it->second;
    if (search.ttl >= std::max<std::uint8_t>(config_.maxScoutTtl, 1) &&
        search.roundsAtMax >= config_.maxRoundsAtMaxTtl) {
        searches_.erase(it);
        sink_(ScoutDecision::discardPending(dest));
        return;
    }
    search.ttl = static_cast<std::uint8_t>(
        std::min<int>(2 * static_cast<int>(search.ttl), std::max<int>(config_.maxScoutTtl, 1)));
    sendScout(dest, search);
}

void Router::scheduleCollect() {
    timers_.schedule(config_.maxAge, [this, life = life_] {
        if (life != life_) return;
        store_.collect(clock_.now());
        // The observer may have cleared this router: its timer ends here.
        if (life == life_) scheduleCollect();
    });
}

void Router::onScout(const Scout& scout, NodeAddress /*from*/) {
    const std::uint64_t life = life_;
    if (observer_)
        observer_->onControlReceived(static_cast<std::uint8_t>(scout.mode),
                                     static_cast<std::uint32_t>(scout.wireSize()));
    if (life != life_) return;
    if (scout.route.empty() || scout.route.front() != scout.source) return;
    if (scout.mode == ScoutMode::Forward)
        onForwardScout(scout);
    else
        onBackwardScout(scout);
}

void Router::onForwardScout(const Scout& scout) {
    if (scout.source == self_) return;
    if (std::find(scout.route.begin(), scout.route.end(), self_) != scout.route.end()) return;
    const auto maxNodes = static_cast<std::size_t>(std::max(config_.maxHops, 1)) + 1;

    // The destination test comes before the seen list, and the destination
    // records nothing: it turns back every copy, each over its own path
    // ([PG460] §13.5, prose after Listing 13.26; [W05] §2.2; #242). Relays
    // keep the seen list.
    if (scout.destination == self_) {
        // Turn it back (mode 1 -> 2, Listing 13.26) with this node's own level
        // as the route's L-th value (maintainer decision 2026-11-10, #4).
        if (scout.route.size() + 1 > maxNodes) return;
        Scout back = scout;
        back.mode = ScoutMode::Backward;
        back.route.push_back(self_);
        back.info = pushInfo(scout.info, ownLevel());
        const NodeAddress previous = scout.route.back();
        emit(ScoutDecision::unicast(previous, std::move(back)));
        return;
    }

    if (!seen_.record(scout.source, scout.id)) return;
    // Relay: TTL left, and room for this node and the destination after it.
    if (scout.ttl <= 1 || scout.route.size() + 2 > maxNodes) return;
    Scout relay = scout;
    relay.ttl = static_cast<std::uint8_t>(scout.ttl - 1);
    relay.route.push_back(self_);
    relay.info = pushInfo(scout.info, ownLevel());
    const Time delay = rng_.uniform() * config_.scoutJitterMax;
    timers_.schedule(delay, [this, life = life_, s = std::move(relay)]() mutable {
        if (life == life_) emit(ScoutDecision::broadcast(std::move(s)));
    });
}

void Router::onBackwardScout(const Scout& scout) {
    const auto at = std::find(scout.route.begin(), scout.route.end(), self_);
    if (at == scout.route.end() || scout.route.back() != scout.destination) return;
    // The data path's rule (forwardData, deliverData), here too (#104): a
    // route that visits a node twice is neither relayed nor stored, so the
    // store never holds a route whose packets are certain to be dropped. It
    // also covers a scout whose destination is its source (a route 0 .. 0).
    // No relay of a well-formed run builds one (onForwardScout).
    if (!loopFree(scout.route)) return;
    if (at != scout.route.begin()) {
        emit(ScoutDecision::unicast(*(at - 1), scout));
        return;
    }
    if (scout.source != self_) return;
    // Home: one own forager per type (Listing 13.28, #13), rated on the
    // route's L links (Listing 13.15, #4).
    Forager f;
    f.route.assign(scout.route.begin() + 1, scout.route.end());
    if (f.route.empty()) return;
    f.info = scout.info;
    f.dances = rateForager(f.route.size(), f.info, config_);
    f.created = clock_.now();
    f.own = true;
    const std::uint64_t life = life_;
    for (std::size_t t = 0; t < kForagerTypes; ++t) {
        store_.put(scout.destination, static_cast<ForagerType>(t), f, clock_.now(), rng_);
        if (life != life_) return;
    }
    // Any of the search's scouts answering ends it, an earlier ring's included.
    // RouteReady is called for every returned scout that stored foragers, also
    // one that arrives with no search out (a late answer to an earlier ring):
    // unlike deliverData and onSwarm, this does not go through routeFound.
    // Kept as it was (#104), so a well-formed run is unchanged: foragers did
    // arrive, and releasing no held packet does nothing.
    endSearch(scout.destination);
    routeReady_(scout.destination);
}

}  // namespace beeadhoc::core
