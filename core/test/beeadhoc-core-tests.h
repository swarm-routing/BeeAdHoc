// Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
// SPDX-License-Identifier: MIT OR GPL-2.0-only
//
// BeeAdHoc's core test functions. Each records its failures in the Checker;
// the runners (run-core-tests.cc here; the ns-3 suite later) report them.
#ifndef BEEADHOC_CORE_TESTS_H
#define BEEADHOC_CORE_TESTS_H

#include "beeadhoc-test-support.h"

#include <span>

namespace beeadhoc::core::test {

void TestScoutRoundtrip(Checker& c);
void TestScoutFailsClosed(Checker& c);
void TestScoutFuzz(Checker& c);
void TestWriterPath(Checker& c);
void TestBatteryLevel(Checker& c);
void TestRating(Checker& c);
void TestForagerArrays(Checker& c);
void TestForagerArraysRejectNew(Checker& c);
void TestForagerForEach(Checker& c);
void TestForagerChoice(Checker& c);
void TestForagerCollection(Checker& c);
void TestDiscovery(Checker& c);
void TestResendCancelled(Checker& c);
void TestDestinationLevel(Checker& c);
void TestExpandingRing(Checker& c);
void TestScoutBounds(Checker& c);
void TestDestinationAnswersEveryCopy(Checker& c);
void TestScoutRouteRepeats(Checker& c);
void TestLateScout(Checker& c);
void TestRouterDeterminism(Checker& c);
void TestTrailerRoundtrip(Checker& c);
void TestTrailerFailsClosed(Checker& c);
void TestTrailerFuzz(Checker& c);
void TestForwardChain(Checker& c);
void TestDeliverShortRoute(Checker& c);
void TestForeignHome(Checker& c);
void TestPiggybackTcpAcksOnly(Checker& c);
void TestDataEndsSearch(Checker& c);
void TestSwarmRoundtrip(Checker& c);
void TestSwarmFailsClosed(Checker& c);
void TestSwarmFuzz(Checker& c);
void TestSwarmTrigger(Checker& c);
void TestSwarmReceive(Checker& c);
void TestLinkFailure(Checker& c);
void TestLifecycle(Checker& c);
void TestObserverEvents(Checker& c);
void TestObserverReadOnly(Checker& c);
void TestObserverStore(Checker& c);
void TestObserverReentry(Checker& c);
void TestObserverReentryRouter(Checker& c);

struct NamedTest {
    const char* name;
    void (*run)(Checker&);
};

/// Every core test, in a fixed order.
std::span<const NamedTest> AllTests();

}  // namespace beeadhoc::core::test

#endif  // BEEADHOC_CORE_TESTS_H
