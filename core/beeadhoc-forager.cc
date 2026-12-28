// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
#include "beeadhoc-forager.h"

#include "beeadhoc-scout.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace beeadhoc::core {

std::uint8_t batteryLevel(double residualFraction) {
    if (std::isnan(residualFraction)) return 7;
    const double pct = residualFraction * 100.0;
    // Upper bounds of levels 0..6; above the last is 7.
    constexpr std::array<double, 7> kUpper{9.0, 14.0, 24.2, 34.4, 44.6, 54.8, 65.0};
    for (std::size_t level = 0; level < kUpper.size(); ++level) {
        if (pct <= kUpper[level]) return static_cast<std::uint8_t>(level);
    }
    return 7;
}

int rateForager(std::size_t routeLength, std::uint32_t info, const Config& config) {
    if (routeLength == 0) return 0;
    if (routeLength == 1) return config.maxDances;
    const auto length = static_cast<int>(routeLength);
    int lowest = 7;
    int sum = 0;
    for (int i = 0; i < length; ++i) {
        const int value =
            i < kInfoValues ? static_cast<int>((info >> (kInfoBitsPerHop * i)) & 0x7u) : 0;
        lowest = std::min(lowest, value);
        sum += value;
    }
    const int average = sum / length;
    const int rating = ((config.maxHops - (length - 1)) * lowest * average + 1) / 44;
    return std::max(rating, 0);
}

ForagerStore::ForagerStore(const Config& config, swarm::core::IRouterObserver* observer)
    : config_(config), observer_(observer) {}

ForagerStore::Footprint ForagerStore::footprint() const {
    Footprint f;
    for (const auto& [dest, entry] : entries_) {
        f.bytes += 12;
        for (const auto& array : entry.arrays) {
            for (const Forager& fg : array) {
                ++f.entries;
                f.bytes += 17 + 4 * static_cast<std::uint32_t>(fg.route.size());
            }
        }
    }
    return f;
}

void ForagerStore::note(Changes& changes, NodeAddress dest, const Forager& f, bool added) const {
    if (observer_)
        changes.push_back(
            {dest, f.route.empty() ? swarm::core::kInvalidAddress : f.route.front(), added});
}

void ForagerStore::noteRemoved(Changes& changes, NodeAddress dest, const Entry& entry) const {
    for (const auto& array : entry.arrays)
        for (const Forager& old : array)
            note(changes, dest, old, false);
}

void ForagerStore::reportChanges(const Changes& changes) {
    for (const Change& c : changes)
        observer_->onRouteChanged(c.dest, c.nextHop, c.added);
}

void ForagerStore::report(const Changes& changes) {
    if (!observer_) return;
    reportChanges(changes);
    const Footprint now = footprint();
    if (reportedAny_ && now.entries == reported_.entries && now.bytes == reported_.bytes) return;
    reported_ = now;
    reportedAny_ = true;
    observer_->onStateSize(now.entries, now.bytes);
}

void ForagerStore::put(NodeAddress dest, ForagerType type, Forager f, Time now,
                       swarm::core::IRng& rng) {
    Changes changes;
    auto it = entries_.find(dest);
    if (it == entries_.end()) {
        if (entries_.size() >= std::max<std::size_t>(config_.maxDestinations, 1)) {
            auto lru = std::min_element(
                entries_.begin(), entries_.end(),
                [](const auto& a, const auto& b) { return a.second.lastUsed < b.second.lastUsed; });
            noteRemoved(changes, lru->first, lru->second);
            entries_.erase(lru);
        }
        it = entries_.emplace(dest, Entry{}).first;
    }
    auto& array = it->second.arrays[static_cast<std::size_t>(type)];
    const bool full = array.size() >= std::max<std::size_t>(config_.foragerArraySize, 1);
    if (full && !config_.fullArrayRejectsNew) {
        note(changes, dest, array.front(), false);
        array.erase(array.begin());
    }
    if (!full || !config_.fullArrayRejectsNew) {
        note(changes, dest, f, true);
        array.push_back(std::move(f));
    }
    it->second.lastUsed = now;

    if (config_.garbageProbability >= 1.0 ||
        (config_.garbageProbability > 0.0 && rng.uniform() < config_.garbageProbability))
        collect(now, changes);
    report(changes);
}

std::optional<Forager> ForagerStore::take(NodeAddress dest, ForagerType type, Time now,
                                          swarm::core::IRng& rng) {
    auto it = entries_.find(dest);
    if (it == entries_.end()) return std::nullopt;
    Changes changes;
    it->second.lastUsed = now;
    auto& array = it->second.arrays[static_cast<std::size_t>(type)];
    while (!array.empty()) {
        const bool own =
            std::any_of(array.begin(), array.end(), [](const Forager& f) { return f.own; });
        candidates_.clear();
        for (std::size_t i = 0; i < array.size(); ++i) {
            if (array[i].own == own) candidates_.push_back(i);
        }
        const int pick = rng.uniformInt(static_cast<int>(candidates_.size()));
        const auto at = array.begin() +
                        static_cast<std::ptrdiff_t>(candidates_.at(static_cast<std::size_t>(pick)));
        const Time age = now - at->created;
        if (at->dances > 0 && age < config_.foragerDanceTime) {
            --at->dances;
            Forager copy = *at;
            // Any expired ones discarded on the way; no footprint report here.
            reportChanges(changes);
            return copy;
        }
        Forager used = std::move(*at);
        array.erase(at);
        note(changes, dest, used, false);
        if (age > config_.foragerLifetime && !array.empty()) continue;
        report(changes);
        return used;
    }
    report(changes);
    return std::nullopt;
}

std::optional<Forager> ForagerStore::takeForeign(NodeAddress dest, ForagerType type, Time now) {
    auto it = entries_.find(dest);
    if (it == entries_.end()) return std::nullopt;
    auto& array = it->second.arrays[static_cast<std::size_t>(type)];
    // The array is in arrival order (put appends): the first foreign is the oldest.
    const auto at =
        std::find_if(array.begin(), array.end(), [](const Forager& f) { return !f.own; });
    if (at == array.end()) return std::nullopt;
    it->second.lastUsed = now;
    Forager home = std::move(*at);
    array.erase(at);
    Changes changes;
    note(changes, dest, home, false);
    report(changes);
    return home;
}

std::size_t ForagerStore::eraseFirstHop(NodeAddress neighbor) {
    Changes changes;
    std::size_t n = 0;
    for (auto& [dest, entry] : entries_) {
        for (auto& array : entry.arrays) {
            for (auto it = array.begin(); it != array.end();) {
                if (!it->route.empty() && it->route.front() == neighbor) {
                    note(changes, dest, *it, false);
                    it = array.erase(it);
                    ++n;
                } else {
                    ++it;
                }
            }
        }
    }
    // A destination left with no forager stays until MAXAGE collects it.
    if (n > 0) report(changes);
    return n;
}

void ForagerStore::collect(Time now) {
    Changes changes;
    collect(now, changes);
    report(changes);
}

void ForagerStore::collect(Time now, Changes& changes) {
    for (auto it = entries_.begin(); it != entries_.end();) {
        if (now - it->second.lastUsed > config_.maxAge) {
            noteRemoved(changes, it->first, it->second);
            it = entries_.erase(it);
        } else {
            ++it;
        }
    }
}

void ForagerStore::clear() {
    if (entries_.empty()) return;
    Changes changes;
    for (const auto& [dest, entry] : entries_)
        noteRemoved(changes, dest, entry);
    entries_.clear();
    report(changes);
}

std::size_t ForagerStore::size(NodeAddress dest, ForagerType type) const {
    const auto it = entries_.find(dest);
    return it == entries_.end() ? 0 : it->second.arrays[static_cast<std::size_t>(type)].size();
}

std::size_t ForagerStore::count(NodeAddress dest, ForagerType type, bool own) const {
    const auto it = entries_.find(dest);
    if (it == entries_.end()) return 0;
    const auto& array = it->second.arrays[static_cast<std::size_t>(type)];
    return static_cast<std::size_t>(std::count_if(
        array.begin(), array.end(), [own](const Forager& f) { return f.own == own; }));
}

}  // namespace beeadhoc::core
