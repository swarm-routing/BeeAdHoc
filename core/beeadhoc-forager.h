// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// Foragers and the forager store of PG 460's Linux kernel module ([PG460]
// §13.3, Listings 13.11-13.17), written fresh from the report and
// docs/fidelity.md (golden rule 12). A forager is a source route to a
// destination; it "dances" (is copied for further packets) for as many
// packets as its rating, within FORAGER_DANCETIME.
//
// The store keeps one array per destination and forager type (energy, delay,
// throughput; §13.3, Listing 13.28, maintainer decision 2026-11-10 on #13).
// Every structure is capped (golden rule 7): ARRAYSIZE foragers per array,
// maxDestinations destinations, and the MAXAGE collector removes idle ones.
#ifndef BEEADHOC_CORE_FORAGER_H
#define BEEADHOC_CORE_FORAGER_H

#include "beeadhoc-config.h"
#include "swarm-observer.h"
#include "swarm-ports.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace beeadhoc::core {

/// A packet's type selects the array ([PG460] §13.2.2: from the IP TOS field).
enum class ForagerType : std::uint8_t { Energy = 0, Delay = 1, Throughput = 2 };
inline constexpr std::size_t kForagerTypes = 3;

struct Forager {
    /// The hops after this node, the destination last: one entry per link.
    std::vector<NodeAddress> route;
    std::uint32_t info = 0;  ///< the 24-bit per-hop levels it was rated from
    int dances = 0;          ///< copies left ([PG460] Listing 13.16)
    Time created = 0.0;
    bool own = true;  ///< 'own' (from this node's scout) or 'foreign' (§13.7.1)

    bool operator==(const Forager&) const = default;
};

/// The 3-bit battery level of [PG460] Listing 13.7 for a residual fraction
/// 0..1: <= 9 % -> 0, (9, 14] -> 1, > 65 % -> 7; levels 2-6 in five equal
/// bins of 10.2 % over (14, 65] (maintainer decision 2026-11-10, #13). No
/// battery data (NaN) reads full, 7 (§13.1.2).
std::uint8_t batteryLevel(double residualFraction);

/// `forager_rate_lifetime` ([PG460] §13.3, Listing 13.15), integer arithmetic:
/// a direct neighbour (1 link) rates maxDances; otherwise
/// ((maxHops - (L - 1)) * min * avg + 1) / 44 over the L per-hop values read
/// from `info`, the newest in the low bits (the L-th being the destination's
/// own level, #4). Values past the 8 the field holds read 0, so 9- and
/// 10-link routes rate 0 (#4). Not capped at maxDances (#4). Never negative.
int rateForager(std::size_t routeLength, std::uint32_t info, const Config& config);

class ForagerStore {
public:
    /// `observer` (optional, null: none) hears every forager added or removed
    /// as a route change toward its destination through route.front(), and the
    /// store's footprint after each change (see footprint()). Each call here
    /// changes the store first and reports afterwards, in the order of the
    /// changes. An observer must not call the store back, except that the
    /// router's clear() may; the store tolerates any call.
    explicit ForagerStore(const Config& config, swarm::core::IRouterObserver* observer = nullptr);

    /// Stores `f` for `dest`. A full array drops its oldest forager, or, with
    /// Config::fullArrayRejectsNew, keeps its foragers and does not store `f`
    /// (Listing 13.16, #294; the destination's last use and the collection
    /// below run either way); a new
    /// destination at the cap evicts the least recently used one (ties: the
    /// lowest address). Then, with probability GARBAGE_PROBAB, collects
    /// (Listing 13.14): at 1 without drawing from `rng`.
    void put(NodeAddress dest, ForagerType type, Forager f, Time now, swarm::core::IRng& rng);

    /// A route to `dest` ([PG460] Listing 13.17, §13.7.1): a random 'own'
    /// forager of the type, a 'foreign' one when no own is left. One that
    /// still dances (dances left, younger than FORAGER_DANCETIME) is copied
    /// and loses a dance; any other is removed and used, except that one older
    /// than FORAGER_LIFETIME is discarded, and another drawn, unless it is the
    /// array's last. One rng.uniformInt() per draw. nullopt when empty.
    std::optional<Forager> take(NodeAddress dest, ForagerType type, Time now,
                                swarm::core::IRng& rng);

    /// The oldest 'foreign' forager of the type for `dest`, removed: the one
    /// a data packet to `dest` carries home ([PG460] §13.7.1; which one is a
    /// repo choice, #36: the report does not say). Counts as traffic for
    /// MAXAGE. No draw. nullopt when the array holds no foreign forager.
    std::optional<Forager> takeForeign(NodeAddress dest, ForagerType type, Time now);

    /// Removes every forager whose first hop is `neighbor`, over every
    /// destination and type: a failed next link (fidelity row "A failed next
    /// link"; repo choice, #36). Returns how many.
    std::size_t eraseFirstHop(NodeAddress neighbor);

    /// Removes every destination without traffic (a put or a take) for more
    /// than MAXAGE ([PG460] §13.3, Listing 13.14).
    void collect(Time now);

    /// Forgets every destination and forager, each reported as removed: the
    /// store as freshly constructed (#99).
    void clear();

    std::size_t destinations() const { return entries_.size(); }
    std::size_t size(NodeAddress dest, ForagerType type) const;
    /// The own (`own` true) or foreign foragers of the type for `dest`.
    std::size_t count(NodeAddress dest, ForagerType type, bool own) const;

    /// Visits every forager held, as visit(NodeAddress dest, ForagerType
    /// type, const Forager& f): destinations in address order, then types
    /// 0..kForagerTypes-1, then each array's order (oldest first). A const
    /// reader for inspection (#303): it allocates nothing, changes nothing
    /// (no MAXAGE use, no observer event) and visits footprint().entries
    /// foragers. `visit` must not modify the store.
    template <class F> void forEach(F&& visit) const {
        for (const auto& [dest, entry] : entries_)
            for (std::size_t t = 0; t < kForagerTypes; ++t)
                for (const Forager& f : entry.arrays[t])
                    visit(dest, static_cast<ForagerType>(t), f);
    }

    /// The routing-state footprint reported as onStateSize: `entries` is the
    /// foragers held; `bytes` counts, per forager, its info, dances, creation
    /// time and flag (17) plus 4 per hop, and per destination its address and
    /// last use (12). A fixed model, not sizeof, so it is the same on every
    /// build.
    struct Footprint {
        std::uint32_t entries = 0;
        std::uint32_t bytes = 0;
    };
    Footprint footprint() const;

private:
    struct Entry {
        std::array<std::vector<Forager>, kForagerTypes> arrays;
        Time lastUsed = 0.0;
    };

    /// One forager added or removed, held until the change is complete.
    struct Change {
        NodeAddress dest;
        NodeAddress nextHop;
        bool added;
    };
    using Changes = std::vector<Change>;

    /// Notes a change for report(); nothing without an observer.
    void note(Changes& changes, NodeAddress dest, const Forager& f, bool added) const;
    void noteRemoved(Changes& changes, NodeAddress dest, const Entry& entry) const;
    void collect(Time now, Changes& changes);
    /// Tells the observer the changes (none are noted without one).
    void reportChanges(const Changes& changes);
    /// reportChanges(), then the footprint. The last thing a
    /// call does with the store: the observer may change it.
    void report(const Changes& changes);

    Config config_;
    swarm::core::IRouterObserver* observer_;
    Footprint reported_;
    bool reportedAny_ = false;
    std::map<NodeAddress, Entry> entries_;  // ordered: iteration is deterministic
    // take()'s candidate indices, kept between calls so a draw allocates
    // nothing once it has grown to ARRAYSIZE (#55); bounded by the array.
    std::vector<std::size_t> candidates_;
};

}  // namespace beeadhoc::core

#endif  // BEEADHOC_CORE_FORAGER_H
