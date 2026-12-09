# Roadmap

The plan in one page. The live plan is this page plus the `release:` labels
below; issue state is always truer than a checked-in diagram. The ladder is the
maintainer's decision of 2026-11-11 ("adopt the release ladder and replace the
phase-targets rule"); the model is
[AntHocNet's roadmap](https://github.com/swarm-routing/AntHocNet/blob/main/docs/roadmap.md).
The cross-repo release train (which release of which repository waits for
which) is in the org [ROADMAP](https://github.com/swarm-routing/.github/blob/main/ROADMAP.md).

## How this plan is tracked

Each issue a release actually gates carries one **`release:` label**, so every
column of this plan is a live query rather than a diagram that drifts:

| Release | Board |
|---|---|
| v0.2.0 | [`release:v0.2.0`](https://github.com/swarm-routing/BeeAdHoc/issues?q=is%3Aopen+label%3A%22release%3Av0.2.0%22) |
| v0.3.0 | [`release:v0.3.0`](https://github.com/swarm-routing/BeeAdHoc/issues?q=is%3Aopen+label%3A%22release%3Av0.3.0%22) |
| v0.4.0 | [`release:v0.4.0`](https://github.com/swarm-routing/BeeAdHoc/issues?q=is%3Aopen+label%3A%22release%3Av0.4.0%22) |
| v1.0.0 | [`release:v1.0.0`](https://github.com/swarm-routing/BeeAdHoc/issues?q=is%3Aopen+label%3A%22release%3Av1.0.0%22) |
| all epics | [`epic`](https://github.com/swarm-routing/BeeAdHoc/issues?q=is%3Aopen+label%3Aepic) |

Only issues the ladder gates are labelled; work that lands whenever it lands
carries no `release:` label. Releases are cut by
[`release.yml`](https://github.com/swarm-routing/BeeAdHoc/blob/main/.github/workflows/release.yml) and listed under
[Releases](https://github.com/swarm-routing/BeeAdHoc/releases). Majors are reserved for breaking changes; **1.0.0 is a
stability promise**.

## Release ladder

```mermaid
flowchart LR
    V01["<b>v0.1.0</b><br/>core/ and docs/<br/>ungated"]
    V02["<b>v0.2.0</b><br/>gated:<br/>module + pipeline + anchor<br/>shipped 2026-11-16"]
    V021["<b>v0.2.1</b><br/>on the frozen<br/>swarm-core v1.0.0<br/>shipped 2026-11-16"]
    V03["<b>v0.3.0</b><br/>reviewed<br/>shipped 2026-11-25"]
    V04["<b>v0.4.0</b><br/>on swarm-core v2.2.0<br/>shipped 2026-11-30"]
    V10["<b>v1.0.0</b><br/>wire and core/ API<br/>frozen"]

    V01 --> V02 --> V021 --> V03 --> V04 --> V10

    style V01 fill:#e2f0ed,stroke:#0f7f70,stroke-width:2px
    style V02 fill:#e2f0ed,stroke:#0f7f70,stroke-width:2px
    style V021 fill:#e2f0ed,stroke:#0f7f70,stroke-width:2px
    style V03 fill:#e2f0ed,stroke:#0f7f70,stroke-width:2px
    style V04 fill:#e2f0ed,stroke:#0f7f70,stroke-width:2px
    style V10 fill:#f6dede,stroke:#c0392b,stroke-width:2px
```

Green is shipped (v0.1.0, 2026-11-11; v0.2.0, 2026-11-16, with the anchor's written infeasibility verdict; v0.2.1, 2026-11-16, on swarm-core v1.0.0; v0.3.0, 2026-11-25, reviewed against the papers; v0.4.0, 2026-11-30, on swarm-core v2.2.0); red is the next release, v1.0.0 (maintainer decision 2026-12-02 on [#86](https://github.com/swarm-routing/BeeAdHoc/issues/86#issuecomment-7341852972): take BeeAdHoc to v1.0.0). v0.1.0 came before the
comparator gates by maintainer decision 2026-11-10, so no number from it counts
as a benchmark result.

## What blocks what

Solid arrows are hard dependencies; dashed are "informs". Nodes outside this
repository are written `repo#N`.

```mermaid
flowchart TB
    subgraph HERE["BeeAdHoc"]
        I36["#36 core/: data path,<br/>swarms, link failure"]
        I47["#47 ns3/ module<br/>on swarm-core"]
        I41["#41 pipeline +<br/>anchor"]
        I5["#5 anchor review<br/>vs GECCO 2005"]
        I27["#27 fidelity sheet review"]
        I55["#55 perf: forager take"]
        I97["#97 perf: swarm-core header<br/>path, cancellable timers"]
        I242["#242 destination answers<br/>every scout copy"]
        I251["#251 anchor bee-anchor-w05<br/>(GECCO 2005's scenario)"]
        I86["#86 freeze: wire format,<br/>core/ API, policy"]
    end
    SC["swarm-core v0.1.0<br/>ns3-swarm-core#38 (closed)"]
    SC2["swarm-core v0.2.0<br/>adapter complete"]
    T2["ns3-tools v0.2.0<br/>campaigns and CLI<br/>ns3-tools#81"]
    T3["ns3-tools v0.3.0<br/>marker contract v2"]
    BM["benchmarks release runs<br/>benchmarks#24"]

    SC --> I47
    I36 --> I47
    I47 --> I41
    T2 --> I41
    I41 --> V02(["BeeAdHoc v0.2.0"])
    SC2 -->|"adopt the adapter additions"| V02
    V02 --> I5 & I27 & I55 & I97
    I27 --> I242
    I5 & I27 & I55 & I97 & I242 --> V03(["BeeAdHoc v0.3.0"])
    T3 -.->|"contract v2 readers"| V03
    V03 --> RUN["recorded released run<br/>(benchmarks global suite)"]
    BM --> RUN
    V03 --> I251
    RUN & I251 & I86 --> V10(["BeeAdHoc v1.0.0"])

    style V02 fill:#e2f0ed,stroke:#0f7f70,stroke-width:2px
    style V03 fill:#e2f0ed,stroke:#0f7f70,stroke-width:2px
    style V10 fill:#f6dede,stroke:#c0392b,stroke-width:2px
```

BeeAdHoc v0.2.0 is one of the first two gated protocol releases (with ARA
v0.2.0), in wave B of the org release train: it needs ns3-tools v0.2.0 (every
protocol pipeline needs the campaign runner) and ns3-swarm-core v0.2.0. The
1.0.0 releases come last, swarm-core first, then ns3-tools, then each protocol
after its v0.3.0 review; they need a `reusable-release.yml` `increment` input
(MAJOR) in `swarm-routing/.github`.

## What each release must show to ship

| Release | Exit criteria |
|---|---|
| **v0.1.0** | `core/` and `docs/` released, ungated. **Shipped 2026-11-11** ([release v0.1.0](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.1.0)). It has not cleared the comparator gates (org golden rule 6), so no number from it counts. |
| **v0.2.0** | **Gated.** The ns-3 module `beeadhoc` is green on swarm-core; the router observer is adopted; the protocol has its own benchmark pipeline; the anchor has a verdict (PASS, or a written infeasibility verdict); **the anchor missed (`bee-anchor-2`, 3 of 5 pause times, 2026-11-16), and v0.2.0 ships with its written infeasibility verdict ([`benchmarks/v0.2.0-anchor.md`](benchmarks/v0.2.0-anchor.md))**; the rows of `docs/fidelity.md` that read `unknown: unresolved` (no issue owns them, such as the link-failure row) are each settled by a recorded reading or repo choice. The rows that wait on the papers (`unknown: open #5`, re-checked by [#5](https://github.com/swarm-routing/BeeAdHoc/issues/5) and [#27](https://github.com/swarm-routing/BeeAdHoc/issues/27)) are not a v0.2.0 prerequisite; they belong to v0.3.0.<br/>Scope: [#36](https://github.com/swarm-routing/BeeAdHoc/issues/36) the simulator-agnostic core (data path, swarms, link failure); [#47](https://github.com/swarm-routing/BeeAdHoc/issues/47) the `beeadhoc` contrib module; [#41](https://github.com/swarm-routing/BeeAdHoc/issues/41) the pipeline of paired smoke and anchor campaigns. The decision on the two Listing 13.15 interpretations, [#4](https://github.com/swarm-routing/BeeAdHoc/issues/4), is already closed (2026-11-10), so the anchor runs against the recorded reading. |
| **v0.2.1** | **On the frozen swarm-core.** **Shipped 2026-11-16** ([release v0.2.1](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.2.1), Zenodo version DOI [10.5281/zenodo.24269446](https://doi.org/10.5281/zenodo.24269446)). A patch release built on swarm-core v1.0.0, whose API is frozen (swarm-routing/ns3-swarm-core#83): `swarm-core.lock` locks v1.0.0 (org-bot's pin bump, #161) and CI is green on it, with no API change on either side and no protocol change. Forced to a patch (`increment: PATCH`) by the maintainer's decision of 2026-11-16 (swarm-routing/ns3-swarm-core#83); the comparator gates are v0.2.0's, unchanged. |
| **v0.3.0** | **Reviewed.** **Shipped 2026-11-25** ([release v0.3.0](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.3.0), Zenodo version DOI [10.5281/zenodo.24519542](https://doi.org/10.5281/zenodo.24519542)). Every `release:v0.3.0` issue is closed, and each meets its own acceptance criteria:<br/>1. **The fidelity sheet is re-verified against the papers** ([#27](https://github.com/swarm-routing/BeeAdHoc/issues/27)): every row #27 lists that GECCO 2005 or SIS 2005 touches has a reading of the paper recorded on #27 (agrees, adds a value, or contradicts, with locators: section, page, figure); each changed value or reading is its own PR naming #27; and `fidelity.py verify` passes on every row that then cites [W05] or [WF05].<br/>2. **The anchor is re-read against GECCO 2005** ([#5](https://github.com/swarm-routing/BeeAdHoc/issues/5)): the trend `bee-anchor-2` tests ([PG460] §7.2.5) is confirmed or contradicted by the paper's own evaluation, with the open conditions on #27 (transport, runs, overhead count) and the BeeSec/BeeAIS evaluations noted on #5 checked, and the result is written into `docs/fidelity.md` *Anchor history*. A changed trend, scenario or gate is pre-registered under a new id on #5; running that new id is not a v0.3.0 prerequisite, and `bee-anchor-2`'s verdict stands until it runs (maintainer decision 2026-11-24, [#209](https://github.com/swarm-routing/BeeAdHoc/issues/209)).<br/>#5 and #27 stay in v0.3.0: the papers are read by the maintainer, or from their text supplied in a session (maintainer decision 2026-11-24, #209).<br/>3. **The perf follow-ups are closed, class A** ([#55](https://github.com/swarm-routing/BeeAdHoc/issues/55) forager take without copies and the span-based route read; [#97](https://github.com/swarm-routing/BeeAdHoc/issues/97) swarm-core's non-allocating header path and cancellable timers, which is #55's scope item 3): same-seed output byte-identical before and after, and the determinism gate passes.<br/>3a. **The deviation the paper review found is fixed** ([#242](https://github.com/swarm-routing/BeeAdHoc/issues/242), added 2026-11-24 by maintainer decision): the destination answers every copy of a scout ([PG460] §13.5; [W05] §2.2), with its paired smoke A/B in #250.<br/>4. **Any new mechanism is default-off** with its A/B on ≥ 20 paired seeds (org rules 5 and 6); none is planned.<br/>5. `release_check.py ready` passes.<br/>Not in scope (they land whenever they land): [#104](https://github.com/swarm-routing/BeeAdHoc/issues/104), [#106](https://github.com/swarm-routing/BeeAdHoc/issues/106), [#107](https://github.com/swarm-routing/BeeAdHoc/issues/107), [#99](https://github.com/swarm-routing/BeeAdHoc/issues/99), [#128](https://github.com/swarm-routing/BeeAdHoc/issues/128), and the secure-arm work [#219](https://github.com/swarm-routing/BeeAdHoc/issues/219)–[#221](https://github.com/swarm-routing/BeeAdHoc/issues/221). |
| **v0.4.0** | **On swarm-core v2.2.0** ([#311](https://github.com/swarm-routing/BeeAdHoc/issues/311), maintainer decision 2026-11-30, swarm-routing/.github#1004). **Shipped 2026-11-30** ([release v0.4.0](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.4.0), Zenodo version DOI [10.5281/zenodo.24672122](https://doi.org/10.5281/zenodo.24672122)). A minor release (Commitizen computes 0.3.0 → 0.4.0 from the commits since v0.3.0): `swarm-core.lock` locks v2.2.0 (org-bot's pin bump, #306) and CI is green on it; the two PG 460 switches `fullarrayrejectsnew` (Listing 13.16) and `piggybackontcpacksonly` (§13.7.1) are on by default ([#305](https://github.com/swarm-routing/BeeAdHoc/pull/305), from #293 and #294, with the paired cost reading in #308); the battery is read through swarm-core's `IEnergyProvider` (#280); `ForagerStore` has a const enumeration over its foragers (#304); swarm-core's protocol contract suite runs in `core/` tests (#289); the class docs and install guide are at the org standard (#310). The comparator gates are v0.2.0's, unchanged; no new mechanism is added (the two switches are PG 460's own, now default on). Every `release:v0.4.0` issue is closed and `release_check.py ready` passes. |
| **v1.0.0** | **Stability promise** ([#86](https://github.com/swarm-routing/BeeAdHoc/issues/86); maintainer decision 2026-12-02 to take BeeAdHoc to v1.0.0; cut on the maintainer's request only). The wire format and the `core/` API are frozen; the protocol is paper-faithful with every deviation documented; the three comparator gates are passed; CI is green on the ns-3 release the org supports; a released run is recorded in the `benchmarks` global suite. Every `release:v1.0.0` issue is closed, and each meets its own acceptance criteria:<br/>1. **The freeze** ([#86](https://github.com/swarm-routing/BeeAdHoc/issues/86)). The wire format is documented as frozen ([`wire-format.md`](wire-format.md), #317). The API, SemVer against it and deprecation are written down ([`api-policy.md`](api-policy.md)). The `core/` API has a generated record ([`api-surface.txt`](api-surface.txt), `tools/api_surface.py`) and the `api-surface` check (#318), which is not required until the freeze PR in the release ([`api-policy.md`](api-policy.md) "Freezing").<br/>2. **The anchor** ([#251](https://github.com/swarm-routing/BeeAdHoc/issues/251)). The anchor in [W05]'s own scenario has a recorded verdict: PASS, or a written infeasibility verdict. **Met 2026-12-09 with a written infeasibility verdict: `bee-anchor-w05e` MISSES, 0 of 4 speed ranges** (NRL below AODV's, above DSDV's; [`benchmarks/v1.0.0-anchor.md`](benchmarks/v1.0.0-anchor.md)). Before it, `bee-anchor-w05c` ran as saturating TCP, not its registered workload (NST-002), and is recorded as run, not as a verdict ([`benchmarks/bee-anchor-w05c.md`](benchmarks/bee-anchor-w05c.md)); `bee-anchor-w05d` was withdrawn unread for the shared ns-3.49 image. `bee-anchor-2`'s MISS ([`benchmarks/v0.2.0-anchor.md`](benchmarks/v0.2.0-anchor.md)) stays as the record of [PG460] §7.2.5's scenario. `bee-anchor-w05`, pre-registered on [#5](https://github.com/swarm-routing/BeeAdHoc/issues/5#issuecomment-7143577340), is not run as registered. Its plan would create 25 flows, not 50, because routing-bench caps flows at `nNodes / 2`. Its `source_sha` also predates #305's defaults. It stays as the record (#316). By the maintainer's decision of 2026-12-02 ([#251](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7346867404)), it is re-registered as `bee-anchor-w05b` on `main`'s head, built on swarm-core v2.3.0, and then as `bee-anchor-w05c` (the same, with seeds in five blocks of four; #330), then `bee-anchor-w05d` (UDP; withdrawn unread) and `bee-anchor-w05e` (the run that gives the verdict above). `bee-anchor-w05b` and `w05c` run over TCP (per #292), keep [W05] §4's area and speeds, and state the flow count the harness actually creates; `w05d` and `w05e` keep that design over UDP (NST-002).<br/>3. **The rest of #86**: no `docs/fidelity.md` row left `unknown` that an open issue owns; a released run in swarm-routing/benchmarks' global suite; built against the latest swarm-core release, the one `swarm-core.lock` names (v2.3.0 once released), with no API change (maintainer decision 2026-12-02, [#86](https://github.com/swarm-routing/BeeAdHoc/issues/86#issuecomment-7346867886), replacing "ns3-swarm-core v1.0.0"); `release.yml` dispatched with `increment: MAJOR` (swarm-routing/.github#211) after the freeze PR sets `major_version_zero = false`; the v1.0.0 DOI read from Zenodo. |

[#3](https://github.com/swarm-routing/BeeAdHoc/issues/3), the standalone-protocol epic, stays open until v0.2.0 ships.

## Infrastructure track

Work on CI, packaging and docs rides along with the release it fits and
carries its label if one applies, but never gates a release's exit criteria.
None is open here today; add rows as such issues appear.

| release | issue | what |
|---|---|---|
| | | none yet |

## Deliberate non-goals

- **After 1.0:** [#9](https://github.com/swarm-routing/BeeAdHoc/issues/9), the BeeSec / BeeAIS secure swarm comparator (Mazhar & Farooq 2007), and anything else not named above.
- **The formal model's packers and dance-floor recruitment** (PG 460 ch. 4) are out of scope; adding them later is a default-off mechanism with its own A/B (see the [README](../README.md) and [`docs/fidelity.md`](fidelity.md)).
- **No version labels on unscheduled work.** An issue that lands whenever it lands is not put on the ladder.

## See also

- [Org ROADMAP](https://github.com/swarm-routing/.github/blob/main/ROADMAP.md): the cross-repo release train and the phases.
- [CONTRIBUTING](https://github.com/swarm-routing/.github/blob/main/CONTRIBUTING.md): invariants, labels and issue shape.
- [`docs/fidelity.md`](fidelity.md): paper section to implementation, and the `unknown: unresolved` rows v0.2.0 settles.
- [AntHocNet's roadmap](https://github.com/swarm-routing/AntHocNet/blob/main/docs/roadmap.md): the ladder this one follows.

## Shipped releases

Every published release with its Zenodo version DOI, read from Zenodo by swarm-routing/.github `tools/zenodo/zenodo.py shipped` (org-bot's `release-aftercare` task); never edit the block by hand.

<!-- releases:shipped:begin (zenodo.py shipped --write; never edit by hand) -->
- **v0.4.0** shipped 2026-11-30 ([release](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.4.0), Zenodo version DOI [10.5281/zenodo.24672122](https://doi.org/10.5281/zenodo.24672122))
- **v0.3.0** shipped 2026-11-25 ([release](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.3.0), Zenodo version DOI [10.5281/zenodo.24519542](https://doi.org/10.5281/zenodo.24519542))
- **v0.2.1** shipped 2026-11-16 ([release](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.2.1), Zenodo version DOI [10.5281/zenodo.24269446](https://doi.org/10.5281/zenodo.24269446))
- **v0.2.0** shipped 2026-11-16 ([release](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.2.0), Zenodo version DOI [10.5281/zenodo.24267890](https://doi.org/10.5281/zenodo.24267890))
- **v0.1.0** shipped 2026-11-11 ([release](https://github.com/swarm-routing/BeeAdHoc/releases/tag/v0.1.0), Zenodo version DOI [10.5281/zenodo.24124822](https://doi.org/10.5281/zenodo.24124822))
<!-- releases:shipped:end -->
