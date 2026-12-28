# Architecture

How BeeAdHoc is built: its layers, the ports between them, and which class
does what. For someone about to read or change the code. Where it sits in
the org: [the org's architecture](https://github.com/swarm-routing/.github/blob/main/docs/architecture.md).
The terms (scout, forager, dance, swarm) are explained in
[`CONTEXT.md`](../CONTEXT.md#glossary).

## Layers

```mermaid
flowchart TB
    ns3["ns-3: IPv4, Wi-Fi, the event queue"]
    adapter["ns3/ adapter<br/>RoutingProtocol on SwarmRoutingBase"]
    core["core/<br/>Router, ForagerStore, Scout, Swarm, RouteTrailer, Config"]
    shared["swarm-core core/<br/>RouteDecision, DedupHistory, ports, wire helpers"]

    ns3 -->|"packets, failed sends"| adapter
    adapter -->|"routeOutput, forwardData, deliverData, onScout, onSwarm, onLinkFailure"| core
    core -->|"decisions, scouts and swarms to send, RouteReady, IRouterObserver"| adapter
    adapter -.->|"IClock, IRng, ITimerScheduler, IEnergyProvider"| core
    core --> shared
```

- **`core/`** decides: which forager a packet uses, when a scout or a swarm
  leaves, what a node remembers, and the bytes of all three formats. It never
  sees a packet, only addresses, scouts, swarms and trailers. It includes only
  the C++ standard library and swarm-core's `core/` (golden rules 2 and 10), so
  it builds and tests without a simulator.
- **`ns3/`** moves the packets. It turns what ns-3 reports into calls on the
  router, and the router's answers into sends, held packets, deliveries and
  drops. It copies no default: each attribute reads the one in `core::Config`.
- **swarm-core and swarm-adapter-ns3** hold what the org's protocols share: the
  ports and helpers, and the ns-3 base class.

The licences follow the layers: `core/` is `MIT OR GPL-2.0-only`, `ns3/` is
`GPL-2.0-only` ([`LICENSING.md`](../LICENSING.md)).

## Classes and ports

`core::` is `beeadhoc::core::`. The sections are those of the report,
[Farooq & Wedde, 2006](https://doi.org/10.17877/DE290R-14312).

| Class or port | File | What it does | Concept |
|---|---|---|---|
| [`core::Router`](https://swarm-routing.github.io/BeeAdHoc/api/classbeeadhoc_1_1core_1_1Router.html) | [`core/beeadhoc-router.h`](../core/beeadhoc-router.h) | One node: its foragers, its searches and every decision | §12.1.3, §13.5, §13.7 |
| [`core::Config`](https://swarm-routing.github.io/BeeAdHoc/api/structbeeadhoc_1_1core_1_1Config.html) | [`core/beeadhoc-config.h`](../core/beeadhoc-config.h) | The protocol constants and switches | §14.3.2, [`configuration.md`](configuration.md) |
| [`core::ForagerStore`](https://swarm-routing.github.io/BeeAdHoc/api/classbeeadhoc_1_1core_1_1ForagerStore.html) | [`core/beeadhoc-forager.h`](../core/beeadhoc-forager.h) | The foragers of a node, one array per destination and type; draws one for a packet | §13.3, Listings 13.14 to 13.17 |
| [`core::Forager`](https://swarm-routing.github.io/BeeAdHoc/api/structbeeadhoc_1_1core_1_1Forager.html) | [`core/beeadhoc-forager.h`](../core/beeadhoc-forager.h) | One route with its battery levels and the dances it has left; `rateForager` gives it its dances | §13.3, Listing 13.15 |
| [`core::Scout`](https://swarm-routing.github.io/BeeAdHoc/api/structbeeadhoc_1_1core_1_1Scout.html) | [`core/beeadhoc-scout.h`](../core/beeadhoc-scout.h) | A forward or backward scout, with its codec (`encodeScout`, `decodeScout`) | §13.5 |
| [`core::RouteTrailer`](https://swarm-routing.github.io/BeeAdHoc/api/structbeeadhoc_1_1core_1_1RouteTrailer.html) | [`core/beeadhoc-trailer.h`](../core/beeadhoc-trailer.h) | What each unicast data packet carries: the route, the battery levels, at most one forager riding home; with its codec | §12.1.2, §13.7.1 |
| [`core::Swarm`](https://swarm-routing.github.io/BeeAdHoc/api/structbeeadhoc_1_1core_1_1Swarm.html) | [`core/beeadhoc-swarm.h`](../core/beeadhoc-swarm.h) | A packet of foreign foragers on their way home, with its codec | §13.7.3, Listing 13.30 |
| [`core::DataDecision`](https://swarm-routing.github.io/BeeAdHoc/api/structbeeadhoc_1_1core_1_1DataDecision.html) | [`core/beeadhoc-router.h`](../core/beeadhoc-router.h) | What to do with a packet of this node: send it (route and trailer), hold it, or drop it | §12.1.3 |
| [`ns3::beeadhoc::RoutingProtocol`](https://swarm-routing.github.io/BeeAdHoc/api/classns3_1_1beeadhoc_1_1RoutingProtocol.html) | [`ns3/model/beeadhoc-routing-protocol.h`](../ns3/model/beeadhoc-routing-protocol.h) | The ns-3 adapter: one `core::Router` per node, its decisions carried out | none |
| [`ns3::beeadhoc::ScoutHeader`](https://swarm-routing.github.io/BeeAdHoc/api/classns3_1_1beeadhoc_1_1ScoutHeader.html) | [`ns3/model/beeadhoc-header.h`](../ns3/model/beeadhoc-header.h) | The scout as an `ns3::Header` | none |
| [`ns3::beeadhoc::RouteTrailerHeader`](https://swarm-routing.github.io/BeeAdHoc/api/classns3_1_1beeadhoc_1_1RouteTrailerHeader.html) | [`ns3/model/beeadhoc-header.h`](../ns3/model/beeadhoc-header.h) | The trailer as an `ns3::Header`; `AddRouteTrailer` puts it on a packet | none |
| [`ns3::BeeAdHocHelper`](https://swarm-routing.github.io/BeeAdHoc/api/classns3_1_1BeeAdHocHelper.html) | [`ns3/helper/beeadhoc-helper.h`](../ns3/helper/beeadhoc-helper.h) | Installs BeeAdHoc on nodes | none |

From swarm-core and swarm-adapter-ns3:

| Class or port | What BeeAdHoc uses it for |
|---|---|
| [`swarm::core::RouteDecision`](https://swarm-routing.github.io/swarm-core/api/structswarm_1_1core_1_1RouteDecision.html) | what the router sends: an action, a next hop, a scout or a swarm |
| [`swarm::core::DedupHistory`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1DedupHistory.html) | the scouts a relay has already passed on |
| [`swarm::core::IClock`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IClock.html) | **port in:** the time, for the age of a forager |
| [`swarm::core::IRng`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IRng.html) | **port in:** every random draw; ns-3 gives it a seeded stream |
| [`swarm::core::ITimerScheduler`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1ITimerScheduler.html) | **port in:** a scout's jitter, its resend, and forgetting unused destinations |
| [`swarm::core::IEnergyProvider`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IEnergyProvider.html) | **port in:** the node's battery; a node without battery data counts as full (§13.1.2) |
| `core::Router::Sink`, `core::Router::SwarmSink` | **ports out:** callbacks that get each scout and swarm the router sends; `Sink` also gets `DiscardPending`, to drop the packets held for a destination |
| `core::Router::RouteReady` | **port out:** a callback: foragers for a destination have arrived, send the held packets |
| [`swarm::core::IRouterObserver`](https://swarm-routing.github.io/swarm-core/api/classswarm_1_1core_1_1IRouterObserver.html) | **port out:** what the router reports, read-only |
| [`ns3::SwarmRoutingBase`](https://swarm-routing.github.io/swarm-adapter-ns3/api/classns3_1_1SwarmRoutingBase.html) | the base of the adapter: control sockets, the queue of held packets, reports of failed sends, the battery |

## Data flow

A route is found first. The scout collects the nodes on its way out, and comes
back on the same route:

```mermaid
sequenceDiagram
    participant S as Source
    participant R as Relay
    participant D as Destination
    Note over S: routeOutput: no forager, so the packet is held
    S->>R: forward scout (broadcast)
    Note over R: adds itself and its battery level
    R->>D: forward scout (broadcast, after a random delay)
    Note over D: adds itself and its battery level
    D->>R: backward scout (unicast)
    R->>S: backward scout (unicast)
    Note over S: one forager per type, then RouteReady
```

Then one data packet over a relay:

```mermaid
sequenceDiagram
    participant SA as RoutingProtocol (source)
    participant SR as core::Router (source)
    participant RA as RoutingProtocol (relay)
    participant RR as core::Router (relay)
    participant DA as RoutingProtocol (destination)
    participant DR as core::Router (destination)
    SA->>SR: routeOutput(destination)
    SR-->>SA: Unicast, route, trailer
    SA->>RA: the packet with its trailer
    RA->>RR: forwardData(trailer): adds the battery level
    RR-->>RA: next hop
    RA->>DA: the packet
    DA->>DR: deliverData(trailer): keeps the reversed route
    DA->>DA: takes the trailer off, delivers
```

What else happens, with every switch at its default:

| Event | What BeeAdHoc does |
|---|---|
| A packet needs a route while its scout is out | holds it |
| A packet would start a new search while `scoutRetransmitListLength` are out | drops the packet |
| A scout has no answer after `scoutResendInterval` | sends the next one with twice the TTL, up to `maxScoutTtl`; after `maxRoundsAtMaxTtl` scouts at that TTL, gives up and drops the held packets |
| A copy of a scout reaches a relay again | the relay ignores it; the destination answers every copy |
| Foreign foragers wait for a node | a TCP acknowledgement sent to it carries one home; when more than `swarmSize` wait and fewer than `swarmSizeOwn` own ones are there, a swarm takes `swarmSize` of them |
| The MAC gives up on a next hop | drops the packet and removes every forager that starts with that hop; no error is sent back to the source |
| A relay gets a trailer without itself between the two ends, or with a node twice | drops the packet |
| A destination has no traffic for `maxAge` | forgets its foragers |
| The node shuts down or crashes | forgets every forager, search and scout seen (`Router::clear`) |

The adapter sends every packet as the energy type, the only one the kernel
module measures (§13.2.2). The switches that change these steps are in
[`configuration.md`](configuration.md).

## Wire format

Three formats, little-endian, each with its version in the first byte: the
scout and the swarm, each one UDP datagram, and the trailer on every
unicast data packet, right after its UDP header or, without UDP, in front of the transport
header. [`wire-format.md`](wire-format.md) has the layouts; the codecs are in
[`core/beeadhoc-scout.h`](../core/beeadhoc-scout.h),
[`core/beeadhoc-swarm.h`](../core/beeadhoc-swarm.h) and
[`core/beeadhoc-trailer.h`](../core/beeadhoc-trailer.h).

## Decisions

The protocol's design decisions are rows of [`fidelity.md`](fidelity.md): each
is as the report has it, a repo choice or a deviation, with the issue that
decided it. The ADRs:

- [0001](adr/0001-record-architecture-decisions.md): record architecture decisions.
