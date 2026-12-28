# BeeAdHoc

<!-- org-sync:begin badges -->
| Group | Badges |
| --- | --- |
| Build | [![CI](https://github.com/swarm-routing/BeeAdHoc/actions/workflows/ns3.yml/badge.svg)](https://github.com/swarm-routing/BeeAdHoc/actions/workflows/ns3.yml) [![Built on: ns3-dev](https://img.shields.io/badge/built%20on-ns3--dev%20image-blue?logo=docker)](https://github.com/orgs/swarm-routing/packages/container/package/ns3-dev) |
| Quality | [![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=swarm-routing_BeeAdHoc&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=swarm-routing_BeeAdHoc) [![Bugs](https://sonarcloud.io/api/project_badges/measure?project=swarm-routing_BeeAdHoc&metric=bugs)](https://sonarcloud.io/summary/new_code?id=swarm-routing_BeeAdHoc) [![Security Rating](https://sonarcloud.io/api/project_badges/measure?project=swarm-routing_BeeAdHoc&metric=security_rating)](https://sonarcloud.io/summary/new_code?id=swarm-routing_BeeAdHoc) [![Maintainability Rating](https://sonarcloud.io/api/project_badges/measure?project=swarm-routing_BeeAdHoc&metric=sqale_rating)](https://sonarcloud.io/summary/new_code?id=swarm-routing_BeeAdHoc) [![codecov](https://codecov.io/gh/swarm-routing/BeeAdHoc/branch/main/graph/badge.svg)](https://codecov.io/gh/swarm-routing/BeeAdHoc/tree/main) [![CodeRabbit Pull Request Reviews](https://img.shields.io/coderabbit/prs/github/swarm-routing/BeeAdHoc?utm_source=oss&utm_medium=github&utm_campaign=swarm-routing%2FBeeAdHoc&labelColor=171717&color=FF570A&link=https%3A%2F%2Fcoderabbit.ai&label=CodeRabbit+Reviews)](https://coderabbit.ai) |
| Release | [![Release](https://img.shields.io/github/v/release/swarm-routing/BeeAdHoc?sort=semver&cacheSeconds=1800)](https://github.com/swarm-routing/BeeAdHoc/releases) [![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.24124821.svg)](https://doi.org/10.5281/zenodo.24124821) [![Cite](https://img.shields.io/badge/cite-CITATION.cff-blue)](CITATION.cff) [![Licence: GPL-2.0-only, core/ tools/ MIT OR GPL-2.0-only](https://img.shields.io/badge/licence-GPL--2.0--only%2C%20core%2F%20tools%2F%20MIT%20OR%20GPL--2.0--only-blue)](LICENSING.md) |
| Trust | [![OpenSSF Scorecard](https://api.securityscorecards.dev/projects/github.com/swarm-routing/BeeAdHoc/badge)](https://scorecard.dev/viewer/?uri=github.com/swarm-routing/BeeAdHoc) [![OpenSSF Best Practices](https://www.bestpractices.dev/projects/16813/badge)](https://www.bestpractices.dev/projects/16813) |
| Stack | [![C++23](https://img.shields.io/badge/C%2B%2B-23-blue?logo=cplusplus)](AGENTS.md) [![Runs on ns-3](https://img.shields.io/badge/runs%20on-ns--3-informational)](https://www.nsnam.org) |
| Community & docs | [![Colony Arena: BeeAdHoc](https://img.shields.io/badge/Colony%20Arena-project%20page-orange)](https://swarm-routing.github.io/projects/BeeAdHoc/) [![Open RCAPA](https://img.shields.io/github/issues/swarm-routing/BeeAdHoc/rcapa?label=open%20RCAPA&color=blue)](https://github.com/swarm-routing/BeeAdHoc/blob/main/docs/rcapa/README.md) [![Conventional Commits](https://img.shields.io/badge/Conventional%20Commits-1.0.0-yellow)](https://www.conventionalcommits.org) |
<!-- org-sync:end badges -->

BeeAdHoc is a routing protocol for mobile ad hoc networks modelled on honeybees, from [Wedde and Farooq, 2005](https://doi.org/10.1145/1068009.1068034): scouts look for a route when one is needed, foragers carry the data along it, and the batteries on a route decide how often it is used.
This repository implements the version that the authors' project group specified as a Linux kernel module ([Farooq and Wedde, 2006](https://doi.org/10.17877/DE290R-14312), chapters 12 and 13), as a simulator-free `core/` (C++23) and the ns-3 module `beeadhoc`, on [`swarm-core`](https://github.com/swarm-routing/swarm-core).
It is for researchers who study or compare ad hoc routing protocols, and for anyone who wants to embed the algorithm without a simulator.

## Status

- **Released:** v0.4.0 (2026-11-30). The next release is v1.0.0, which freezes the wire formats and the public API ([docs/api-policy.md](docs/api-policy.md)). No number from this repository counts as a benchmark result: the anchor, one of the org's three gates for that, has not been passed (below).
- **Works:** route discovery, source-routed data, foragers riding home on data or in swarms, and removing the routes over a failed link.
- **Do not cite BeeAdHoc's overhead here as a reproduction of its sources.** Both report that BeeAdHoc sends the fewest control packets. Here its routing load is below ns-3's AODV in every cell, but not always below DSDV. Both runs were registered beforehand, with 20 paired seeds per cell; a cell counts when BeeAdHoc's load is below AODV's and below DSDV's, each with its 95 % confidence interval:

  | Scenario | Cells that count | Needed | Verdict |
  |---|---|---|---|
  | The 2006 report's, five pause times | 3 of 5 | 4 | [missed](docs/benchmarks/v0.2.0-anchor.md) |
  | The 2005 paper's, four speed ranges | 0 of 4 | 3 | [missed](docs/benchmarks/v1.0.0-anchor.md) |

- **Not implemented:** the packers and the dance floor of the report's formal model (chapter 4). As in the kernel module, only the battery is measured, not delay or throughput.

The plan: [docs/roadmap.md](docs/roadmap.md).

## Quick start

With `git`, `make` and Docker on Linux x64, simulate 20 moving nodes with five data flows in ns-3:

```bash
git clone https://github.com/swarm-routing/BeeAdHoc.git && cd BeeAdHoc
make swarm-adapter   # clones the ns-3 module swarm-core next to this checkout, at the pinned release
docker run --rm -v "$PWD:/src/beeadhoc:ro" -v "$PWD/../swarm-adapter-ns3:/src/swarm-adapter-ns3:ro" \
    ghcr.io/swarm-routing/ns3-dev:latest-debug \
    ns3-build-contrib --run "beeadhoc-example --seed=1" swarm-core=/src/swarm-adapter-ns3 beeadhoc=/src/beeadhoc/ns3
```

After the build it prints the packets sent and received per flow, and a total, the same on every run with the same seed:

```text
##FLOW## src=10.1.0.1 dst=10.1.0.20 tx=54 rx=39
##FLOW## src=10.1.0.2 dst=10.1.0.19 tx=53 rx=43
##FLOW## src=10.1.0.3 dst=10.1.0.18 tx=52 rx=46
##FLOW## src=10.1.0.4 dst=10.1.0.17 tx=51 rx=41
##FLOW## src=10.1.0.5 dst=10.1.0.16 tx=50 rx=31
##TOTAL## protocol=beeadhoc nodes=20 flows=5 tx=260 rx=200 pdr=0.7692 scouts=903 backward=842
```

Installing it, `core/` without ns-3 included: [docs/install.md](docs/install.md). Building, testing and the comparison harness: [docs/development.md](docs/development.md). The repository also opens as a dev container (GitHub Codespaces, VS Code) that builds the module and runs its tests ([how](docs/development.md#docker-and-dev-containers)).

## How it works

```mermaid
sequenceDiagram
    participant S as Source
    participant A as Relay A
    participant D as Destination
    S->>A: forward scout, a broadcast
    A->>D: forward scout: adds A and its battery level
    D-->>A: backward scout, on the reversed route
    A-->>S: backward scout: becomes a forager for D
    S->>A: data with the whole route
    A->>D: data: A adds its battery level
    Note over D: the reversed route becomes a foreign forager for S
```

**Finding a route.** A source with data and no route holds the data and broadcasts a forward scout. Each relay adds itself and its battery level and passes the scout on once. The destination sends every copy back on the way it came, and each one that returns becomes a forager: a complete route to that destination. Without an answer, the source sends the next scout farther, up to `MaxScoutTtl` hops, and then gives up.

**Using it.** The node picks one of its own foragers at random (a foreign one, below, only when it has none) for each data packet and writes the whole route into the packet. A forager gets a number of dances, which are repeated uses: more for a short route whose nodes have full batteries. A forager with no dances left, or older than `ForagerDanceTime` (default 2 seconds), is not repeated any more: a packet uses it up, or it is thrown away for its age unless it is the last. So routes are renewed all the time.

**Bringing foragers home.** The destination keeps the reversed route of each data packet as a foreign forager. It gives them back to the source on its TCP acknowledgements, or, when traffic flows one way only, sends `SwarmSize` of them (default 20) home in one packet, a swarm. When a link fails, the node removes every forager that starts with it.

The layers and classes: [docs/architecture.md](docs/architecture.md). Every mechanism against its source, and each deviation: [docs/fidelity.md](docs/fidelity.md).

## Configuration

Every protocol constant and switch is an ns-3 attribute of `ns3::beeadhoc::RoutingProtocol`. The ones a first user changes:

- `InitialScoutTtl` (default `2`): how many hops the first scout may travel. Each unanswered scout doubles it.
- `MaxHops` and `MaxScoutTtl` (default `10` each): the longest route, and the farthest a scout may travel. Change both together, and alike on every node.
- `ForagerLifetime` (default 2 seconds): an older forager is thrown away, unless it is the last one or `ForagerDanceTime` (default 2 seconds) still lets it be used again.
- `PiggybackOnTcpAcksOnly` (default `true`): foragers ride home on TCP acknowledgements only, as in the kernel module. Off, every data packet towards their owner may carry one.

The Quick start's run with a first scout that reaches 10 hops, from the same directory:

```bash
docker run --rm -v "$PWD:/src/beeadhoc:ro" -v "$PWD/../swarm-adapter-ns3:/src/swarm-adapter-ns3:ro" \
    ghcr.io/swarm-routing/ns3-dev:latest-debug \
    ns3-build-contrib --run "beeadhoc-example --seed=1 --ns3::beeadhoc::RoutingProtocol::InitialScoutTtl=10" \
    swarm-core=/src/swarm-adapter-ns3 beeadhoc=/src/beeadhoc/ns3
```

Every parameter, with its default and source: [docs/configuration.md](docs/configuration.md).

## Documentation

| Page | What it answers |
|---|---|
| [docs/README.md](docs/README.md) | The map of the pages. |
| [docs/architecture.md](docs/architecture.md) | The layers, the classes, and a packet's way through them. |
| [docs/configuration.md](docs/configuration.md) | Every parameter: default, unit, range, source. |
| [docs/fidelity.md](docs/fidelity.md) | What matches the sources, every deviation, every value. |
| [docs/wire-format.md](docs/wire-format.md) | The scout, the swarm and the route on a data packet, byte by byte. |
| [docs/install.md](docs/install.md) | Installing it: the vcpkg port `beeadhoc-core` and the ns-3 module. |
| [docs/development.md](docs/development.md) | Building, testing and changing it. |
| [Class documentation](https://swarm-routing.github.io/BeeAdHoc/api/) | Every public class, port and function. |
| [Project page](https://swarm-routing.github.io/projects/BeeAdHoc/) | The project on the org's site. |

How to work here, for people and AI agents alike: [AGENTS.md](AGENTS.md).

<!-- org-sync:begin citing -->
## Releases & citing

Versions follow [SemVer](https://semver.org) ([CHANGELOG.md](CHANGELOG.md)). Each release is listed under [Releases](https://github.com/swarm-routing/BeeAdHoc/releases), built by the org's release workflow and archived on [Zenodo](https://zenodo.org) with its own DOI.

To cite this repository, use the “Cite this repository” button (from [CITATION.cff](CITATION.cff)):

| DOI | resolves to |
|---|---|
| [`10.5281/zenodo.24124821`](https://doi.org/10.5281/zenodo.24124821) | **concept DOI**: always the latest release. This is the badge above, and the right citation when you mean this project. |

Each release also has its own **version DOI**, listed on [its Zenodo record](https://doi.org/10.5281/zenodo.24124821): cite that one when you reproduce a number measured at that release.

Please also cite the work it builds on:

- M. Farooq, H. F. Wedde, *BeeAdHoc: an efficient, secure and scalable routing framework for mobile adhoc networks*, Technische Universität Dortmund, 2006, [doi:10.17877/DE290R-14312](https://doi.org/10.17877/DE290R-14312). The version this repository implements (Project Group 460's final report, its Linux kernel module, chs. 12-13): the source of every row in docs/fidelity.md.
- D. H. Joppi, *ns3-swarm-core*, 2026, [doi:10.5281/zenodo.24138628](https://doi.org/10.5281/zenodo.24138628). The shared primitives core/ builds on (pinned by release: swarm-core.lock) and the ns-3 base the adapter derives from (SwarmRoutingBase).

What this implementation reproduces from its sources, and every deliberate deviation, is in [docs/fidelity.md](docs/fidelity.md).

Using it in your work? Contributions are welcome, and citing the DOI helps just as much.
<!-- org-sync:end citing -->

<!-- org-sync:begin develop -->
## Develop

New here? [docs/development.md](docs/development.md) is the developer guide:
the tools to install, how to get the code and its dependencies, how to
build, test, run and lint it, the Docker images, what CI checks and how to
read a red run. How changes are proposed, reviewed and released is the org's
[CONTRIBUTING.md](https://github.com/swarm-routing/.github/blob/main/CONTRIBUTING.md).
Where this repository sits among the org's layers and hosts:
[the org's architecture](https://github.com/swarm-routing/.github/blob/main/docs/architecture.md).
Whether a regression here gets an RCAPA (root cause analysis with corrective
and preventive actions), and how: [docs/rcapa/README.md](docs/rcapa/README.md).
<!-- org-sync:end develop -->

## Epics

<!-- epics:begin -->
<!-- Generated by swarm-routing/.github tools/epics/epics.py from the issues labelled `epic`; edit the issues, then re-run it. -->

What is planned and in progress here: the issues labelled [`epic`](https://github.com/swarm-routing/BeeAdHoc/issues?q=label%3Aepic). An epic's open sub-issues carry a `priority:*` and a `model:*` label, so a contributor or an AI agent can pick one up ([how issues work](https://github.com/swarm-routing/.github/blob/main/CONTRIBUTING.md#issues)). The whole org's plan: the [roadmap](https://github.com/swarm-routing/.github/blob/main/ROADMAP.md#epics).

| Epic | Status | Sub-issues closed |
|------|--------|-------------------|
| [#3](https://github.com/swarm-routing/BeeAdHoc/issues/3) BeeAdHoc as a standalone hexagonal protocol (Phase 4) | In progress | 7 / 7 |

<details><summary>Closed: 1 epic</summary>

| Epic | Closed |
|------|--------|
| [#150](https://github.com/swarm-routing/BeeAdHoc/issues/150) developer experience: a newcomer can build, test and contribute from the docs alone | Done 2026-12-28 |

</details>

<!-- epics:end -->

## Licence

See [LICENSING.md](LICENSING.md).
