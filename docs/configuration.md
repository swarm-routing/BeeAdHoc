# Configuration

Every parameter of BeeAdHoc: its default, its unit, where the default comes
from and how to change it. For someone reproducing a result or tuning a
scenario. Each is one field of `core::Config`
([`core/beeadhoc-config.h`](../core/beeadhoc-config.h)) and one attribute of
`ns3::beeadhoc::RoutingProtocol` with the core's default; the test suite
compares the two. The reasoning behind each value is in the
[fidelity sheet](fidelity.md#parameters).

## How to set a parameter

On the helper, as an ns-3 default, or on the command line of a program that
calls `CommandLine::Parse` (`beeadhoc-example`, `routing-compare`), always
before the simulation starts: the protocol reads the values once, when it
initialises.

```cpp
BeeAdHocHelper bee;
bee.Set("InitialScoutTtl", UintegerValue(10));
// or, before the nodes are installed:
Config::SetDefault("ns3::beeadhoc::RoutingProtocol::ScoutJitterMax", TimeValue(MilliSeconds(5)));
```

```bash
./ns3 run "beeadhoc-example --ns3::beeadhoc::RoutingProtocol::InitialScoutTtl=10"
```

`MaxHops` and `SwarmSize` are also the caps a node's decoders apply, so give
every node the same value. A scout finds no route longer than its TTL: raise
`MaxScoutTtl` together with `MaxHops`. The longest swarm the two caps allow must
fit in one UDP datagram (65507 bytes; at `MaxHops` 10, a `SwarmSize` of at most
1308), or the run stops at its start with a message.

Without ns-3, set the field of the `Config` given to `core::Router`.

## Parameters

| Name | Type | Default | Unit | Range | Source | Set by |
|---|---|---|---|---|---|---|
| `MaxDances` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxDances`) | `uint32_t` | `8` | dances | >= 0 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.15 | `ns3::beeadhoc::RoutingProtocol::MaxDances` |
| `ForagerLifetime` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `foragerLifetime`) | `Time` | `2 s` | s | >= 0 s | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.17 | `ns3::beeadhoc::RoutingProtocol::ForagerLifetime` |
| `ForagerDanceTime` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `foragerDanceTime`) | `Time` | `2 s` | s | >= 0 s | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.17 | `ns3::beeadhoc::RoutingProtocol::ForagerDanceTime` |
| `MaxHops` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxHops`) | `uint32_t` | `10` | hops | 1 to 255 (a scout's TTL is one byte) | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §12.1.2; #13 | `ns3::beeadhoc::RoutingProtocol::MaxHops` |
| `ScoutSeenListLength` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `scoutSeenListLength`) | `uint32_t` | `30` | scouts | >= 1 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2 | `ns3::beeadhoc::RoutingProtocol::ScoutSeenListLength` |
| `ScoutRetransmitListLength` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `scoutRetransmitListLength`) | `uint32_t` | `30` | destinations | >= 1 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2 | `ns3::beeadhoc::RoutingProtocol::ScoutRetransmitListLength` |
| `ScoutResendInterval` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `scoutResendInterval`) | `Time` | `500 ms` | ms | >= 0 s | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2 | `ns3::beeadhoc::RoutingProtocol::ScoutResendInterval` |
| `InitialScoutTtl` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `initialScoutTtl`) | `uint8_t` | `2` | hops | 1 to 255 | implementation choice, #5: the report says "a small TTL" | `ns3::beeadhoc::RoutingProtocol::InitialScoutTtl` |
| `MaxScoutTtl` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxScoutTtl`) | `uint8_t` | `10` | hops | 1 to 255 | implementation choice, #5: the longest route | `ns3::beeadhoc::RoutingProtocol::MaxScoutTtl` |
| `MaxRoundsAtMaxTtl` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxRoundsAtMaxTtl`) | `uint32_t` | `2` | scouts | >= 1 | implementation choice, #5: the report gives no give-up rule | `ns3::beeadhoc::RoutingProtocol::MaxRoundsAtMaxTtl` |
| `ScoutJitterMax` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `scoutJitterMax`) | `Time` | `10 ms` | ms | >= 0 s | implementation choice, #13: the report gives no value | `ns3::beeadhoc::RoutingProtocol::ScoutJitterMax` |
| `ForagerArraySize` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `foragerArraySize`) | `uint32_t` | `64` | foragers | >= 1 | implementation choice, #13: the report names it without a value | `ns3::beeadhoc::RoutingProtocol::ForagerArraySize` |
| `FullArrayRejectsNew` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `fullArrayRejectsNew`) | `bool` | `true` | none | `true`, `false` | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) Listing 13.16; #294 | `ns3::beeadhoc::RoutingProtocol::FullArrayRejectsNew` |
| `PiggybackOnTcpAcksOnly` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `piggybackOnTcpAcksOnly`) | `bool` | `true` | none | `true`, `false` | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §13.7.1; #293 | `ns3::beeadhoc::RoutingProtocol::PiggybackOnTcpAcksOnly` |
| `MaxAge` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxAge`) | `Time` | `30 s` | s | >= 0 s; 0 stops the periodic collection | implementation choice, #13: the report names it without a value | `ns3::beeadhoc::RoutingProtocol::MaxAge` |
| `GarbageProbability` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `garbageProbability`) | `double` | `1` | none | 0 to 1 | implementation choice, #13: the report names it without a value | `ns3::beeadhoc::RoutingProtocol::GarbageProbability` |
| `SwarmSize` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `swarmSize`) | `uint16_t` | `20` | foragers | 0 (no swarms) to 65535 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.30 | `ns3::beeadhoc::RoutingProtocol::SwarmSize` |
| `SwarmSizeOwn` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `swarmSizeOwn`) | `uint32_t` | `11` | foragers | >= 0 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.30 | `ns3::beeadhoc::RoutingProtocol::SwarmSizeOwn` |
| `MaxDestinations` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxDestinations`) | `uint32_t` | `256` | destinations | >= 1 | implementation choice, #36: a bound on the store (org rule 7) | `ns3::beeadhoc::RoutingProtocol::MaxDestinations` |

The packets held while a scout is out sit in swarm-core's
`ns3::DeferredPacketQueue`, whose attributes are in
[swarm-adapter-ns3's configuration](https://github.com/swarm-routing/swarm-adapter-ns3/blob/main/docs/configuration.md).

## Changing a default

A default is a protocol constant and part of the [API](api-policy.md): a change
needs its source, a paired benchmark run that shows its effect (golden rule 6)
and its row in the [fidelity sheet](fidelity.md#parameters). It is made in
`core/beeadhoc-config.h`; the attribute follows.
