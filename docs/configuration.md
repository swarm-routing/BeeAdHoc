# Configuration

Every parameter of BeeAdHoc: its default, its unit, where the default comes
from and how to change it. For someone reproducing a result or tuning a
scenario. Each is one field of `core::Config`
([`core/beeadhoc-config.h`](../core/beeadhoc-config.h)) and one attribute of
`ns3::beeadhoc::RoutingProtocol` with the core's default; the test suite
compares the two, and a check compares this page with both. The reasoning behind each value is in the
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
| `MaxDances` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxDances`): the dances a direct neighbour's forager starts with; it can be used once more after the last | `uint32_t` | `8` | dances | 0 to 2147483647 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.15 | `ns3::beeadhoc::RoutingProtocol::MaxDances` |
| `ForagerLifetime` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `foragerLifetime`): an older forager is thrown away, unless it is the last one or `ForagerDanceTime` still lets it be copied | `Time` | `2 s` | s | >= 0 s | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.17 | `ns3::beeadhoc::RoutingProtocol::ForagerLifetime` |
| `ForagerDanceTime` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `foragerDanceTime`): a younger forager with dances left is copied, not used up, whatever `ForagerLifetime` says | `Time` | `2 s` | s | >= 0 s | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.17 | `ns3::beeadhoc::RoutingProtocol::ForagerDanceTime` |
| `MaxHops` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxHops`): the longest route | `uint32_t` | `10` | hops | 1 to 255 (a scout's TTL is one byte) | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §12.1.2; #13 | `ns3::beeadhoc::RoutingProtocol::MaxHops` |
| `ScoutSeenListLength` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `scoutSeenListLength`): scouts a relay remembers, to pass each on only once | `uint32_t` | `30` | scouts | >= 1 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2 | `ns3::beeadhoc::RoutingProtocol::ScoutSeenListLength` |
| `ScoutRetransmitListLength` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `scoutRetransmitListLength`): destinations a node looks for at the same time; a packet for a further one is dropped | `uint32_t` | `30` | destinations | >= 1 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2 | `ns3::beeadhoc::RoutingProtocol::ScoutRetransmitListLength` |
| `ScoutResendInterval` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `scoutResendInterval`): the wait for a scout's return before the next one is sent | `Time` | `500 ms` | ms | >= 0 s | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2 | `ns3::beeadhoc::RoutingProtocol::ScoutResendInterval` |
| `InitialScoutTtl` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `initialScoutTtl`): how far the first scout may travel; it doubles with each further one | `uint8_t` | `2` | hops | 1 to 255 | implementation choice, #5: the report says "a small TTL" | `ns3::beeadhoc::RoutingProtocol::InitialScoutTtl` |
| `MaxScoutTtl` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxScoutTtl`): the farthest a scout may travel | `uint8_t` | `10` | hops | 1 to 255 | implementation choice, #5: the longest route | `ns3::beeadhoc::RoutingProtocol::MaxScoutTtl` |
| `MaxRoundsAtMaxTtl` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxRoundsAtMaxTtl`): scouts sent that far before the search gives up | `uint32_t` | `2` | scouts | 1 to 2147483647 | implementation choice, #5: the report gives no give-up rule | `ns3::beeadhoc::RoutingProtocol::MaxRoundsAtMaxTtl` |
| `ScoutJitterMax` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `scoutJitterMax`): a relayed scout waits a random time up to this | `Time` | `10 ms` | ms | >= 0 s | implementation choice, #13: the report gives no value | `ns3::beeadhoc::RoutingProtocol::ScoutJitterMax` |
| `ForagerArraySize` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `foragerArraySize`): foragers kept per destination and type | `uint32_t` | `64` | foragers | >= 1 | implementation choice, #13: the report names it without a value | `ns3::beeadhoc::RoutingProtocol::ForagerArraySize` |
| `FullArrayRejectsNew` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `fullArrayRejectsNew`): a full array keeps its foragers and refuses the new one, instead of dropping the oldest | `bool` | `true` | none | `true`, `false` | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) Listing 13.16; #294 | `ns3::beeadhoc::RoutingProtocol::FullArrayRejectsNew` |
| `PiggybackOnTcpAcksOnly` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `piggybackOnTcpAcksOnly`): foreign foragers ride home on TCP acknowledgements only, not on every data packet | `bool` | `true` | none | `true`, `false` | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §13.7.1; #293 | `ns3::beeadhoc::RoutingProtocol::PiggybackOnTcpAcksOnly` |
| `MaxAge` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxAge`): a destination without traffic for longer is forgotten; also how often that is checked | `Time` | `30 s` | s | >= 0 s; 0 stops the periodic collection | implementation choice, #13: the report names it without a value | `ns3::beeadhoc::RoutingProtocol::MaxAge` |
| `GarbageProbability` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `garbageProbability`): the chance that storing a forager also runs that check | `double` | `1` | none | 0 to 1 | implementation choice, #13: the report names it without a value | `ns3::beeadhoc::RoutingProtocol::GarbageProbability` |
| `SwarmSize` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `swarmSize`): foragers one swarm carries; it leaves when more foreign foragers than this wait for a source | `uint16_t` | `20` | foragers | 0 (no swarms) to 65535 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.30 | `ns3::beeadhoc::RoutingProtocol::SwarmSize` |
| `SwarmSizeOwn` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `swarmSizeOwn`): and only while the node has fewer own foragers for that source than this | `uint32_t` | `11` | foragers | >= 0 | [Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312) §14.3.2, Listing 13.30 | `ns3::beeadhoc::RoutingProtocol::SwarmSizeOwn` |
| `MaxDestinations` ([`core/beeadhoc-config.h`](../core/beeadhoc-config.h), `maxDestinations`): destinations with foragers a node keeps; the least recently used leaves first | `uint32_t` | `256` | destinations | >= 1 | implementation choice, #36: a bound on the store (org rule 7) | `ns3::beeadhoc::RoutingProtocol::MaxDestinations` |

A `uint32_t` row without an upper bound takes values up to 4294967295, the
type's own limit. An attribute refuses a value outside its range;
`core::Config` checks none.

`python3 -I tools/check_configuration.py` compares the names, types, defaults,
ranges and attributes of this table, and the units of the times, with the code;
it is part of `make api-surface` and runs on every pull request. The meanings,
the sources and the other units are checked by hand.

The packets held while a scout is out sit in swarm-core's
`ns3::DeferredPacketQueue`, whose attributes are in
[swarm-adapter-ns3's configuration](https://github.com/swarm-routing/swarm-adapter-ns3/blob/main/docs/configuration.md).

## Changing a default

A default is a protocol constant and part of the [API](api-policy.md): a change
needs its source, a paired benchmark run that shows its effect (golden rule 6)
and its row in the [fidelity sheet](fidelity.md#parameters). It is made in
`core/beeadhoc-config.h`; the attribute follows.
