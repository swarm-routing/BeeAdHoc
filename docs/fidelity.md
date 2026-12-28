# BeeAdHoc: fidelity sheet

What the source specifies, what the implementation does, and where they differ.
Every row cites its source (`[KEY] §x`, `Listing N`, `Fig. N`, `ch. N`), or
says `repo choice: <reason>`, or `unknown`. Checked by `swarm-routing/.github`
`tools/fidelity/fidelity.py check`.

**Provenance.** The rows were moved from AntHocNet's
`ns3/baselines/adaptive/README.md`, sections "BeeAdHoc — fidelity sheet" and
"Shared plumbing (all four arms)", at `swarm-routing/AntHocNet` commit
`4fe1400c98d8a1e2f053ced6b6580df3b27f1124` (the file last changed in
`f3fccdf926db1be35ae0083a37016866f309e33c`, 2026-11-07). That file is
documentation (GPL-2.0-only), as this one is, so the text moved as-is apart
from the reshaping into the org's tables (golden rule 2). Every locator was
re-checked against the report while moving it; the corrections are listed under
*Differences from AntHocNet's `beeadhoc` arm*. Nothing here is copied from the
arm's code, which stays GPL-2.0-only and never reaches `core/` (golden rule 12).

**Implementation** describes AntHocNet's `beeadhoc` arm
(`ns3/baselines/adaptive/model/beeadhoc-routing-protocol.{h,cc}`), the only
implementation that runs. `core/` is being written (#36): its first slice
(scouts, the forager arrays, the rating) and its data path (the route trailer,
the FORWARD and INPUT chains, piggybacking) follow the rows that are settled and
the repo choices; where a row names what `core/` does, that is what it does.
The ns-3 module `beeadhoc` (`ns3/`, #47) carries the core out on swarm-core's
`SwarmRoutingBase` with no constant of its own, keeping the arm's control port
5544 and the shared plumbing below (hold queue 64 packets / 30 s). Its data
packets carry the core's `RouteTrailer` right after the UDP header (in front of
any other transport), so the harness, which counts routing control as UDP not
addressed to the data port, still reads them as data; the trailer's bytes are
on the air. Every packet is the energy type, accepted by the maintainer on
2026-11-11 ([#47](https://github.com/swarm-routing/BeeAdHoc/issues/47#issuecomment-6783813490)). No parameter changed.

**Status** says how each row stands against the source (#13):

- `as written; settled (<locator>)`: the source gives it, and the arm follows it;
- `deviation: …` / `not implemented: …`: the arm departs from it, with the reason
  (and what `core/` follows instead, where that is decided);
- `repo choice (maintainer decision 2026-11-10, <issue>): …`: the source leaves it
  open, and the maintainer chose the value or reading, pre-registered on that
  issue (golden rule 11). Unless the row says otherwise, it is the arm's value;
- `unknown: unresolved …`: the cited section does not settle it, and no issue owns it yet;
- `unknown: open #4 …` / `unknown: open #5 …`: the cited section does not settle
  it, and that issue will (golden rule 11: the reading is pre-registered there,
  not chosen here).

Parameters carry the same status at the start of their Notes.

## Sources

<!-- fidelity:sources:begin -->
| Key | Citation | Link |
|---|---|---|
| F06 | Farooq, *From the wisdom of the hive to intelligent routing in telecommunication networks: a step towards intelligent network management through natural engineering*, PhD thesis, Technische Universität Dortmund, 2006 | <https://doi.org/10.17877/DE290R-58> |
| PG439 | Bensmann et al., *BEEhive - an Energy-Aware Scheduling and Routing Framework*, Technical report, Universität Dortmund, Fachbereich Informatik, 2005 | <https://doi.org/10.17877/DE290R-14353> |
| PG460 | Farooq & Wedde, *BeeAdHoc: an efficient, secure and scalable routing framework for mobile adhoc networks*, Technical report, Technische Universität Dortmund, 2006 | <https://doi.org/10.17877/DE290R-14312> |
| SwarmCore | Joppi, *ns3-swarm-core*, Zenodo, 2026 | <https://doi.org/10.5281/zenodo.24138628> |
| W05 | Wedde et al., *BeeAdHoc: an energy efficient routing algorithm for mobile ad hoc networks inspired by bee behavior*, Proceedings of the 7th annual conference on Genetic and evolutionary computation, 2005, pp. 153–160 | <https://doi.org/10.1145/1068009.1068034> |
| WF05 | Wedde & Farooq, *The wisdom of the hive applied to mobile ad-hoc networks*, Proceedings 2005 IEEE Swarm Intelligence Symposium, 2005. SIS 2005., 2005, pp. 341–348 | <https://doi.org/10.1109/sis.2005.1501641> |
<!-- fidelity:sources:end -->

The entries live in [`references.bib`](references.bib); the table is
generated from it (`fidelity.py bib sources`). [PG460] (chs. 12–13, the Linux
kernel module) is the source of every row below. [W05] is the protocol's
citation of record, and [WF05] its companion; both were read against every
row on 2026-11-24 (#27). Both describe the **ns-2** BeeAdHoc that came
before the kernel module (each closes with "we have already started our
research in implementing BeeAdHoc in the network stack of the Linux kernel"):
four agents (packers, scouts, foragers, swarms), two forager types (delay and
lifetime), no constants. Where they agree with [PG460] they are cited beside
it; where they differ, the row records the difference as a version
difference, not a correction. Their evaluation is read against the
anchor on #5. [F06] is mostly BeeHive on fixed networks, with BeeAdHoc only as the
MANET prototype (§1.3): not a BeeAdHoc specification, no row cites it. [PG439]
is PG 460's predecessor, from 2004 as PG 460 and [F06] cite it (its DOI
record gives 2005). Its "BeeHive" is the first MANET BeeAdHoc, and its
ch. 7 specifies an earlier Linux kernel module with the same rating function
([PG439] §7.1, p. 151; Listing 7.8, pp. 165–166). This sheet follows PG 460's
module (#16). [PG439]'s per-run tables hold the same control-packet counts
as [W05] Table 2 (*Anchor history*, corrected 2026-11-28, #292).

## Which version of BeeAdHoc

[PG460] describes more than one BeeAdHoc:

- **ns-2 simulation** (ch. 3), with entrance, packing floor and dance floor;
- **formal multi-agent model** (ch. 4), with foragers, packers, swarms and scouts;
- **scalability model** (ch. 6), "Next R Hop Routing" for routes past ten hops;
- **Linux kernel module** (chs. 12–13, constants in §14.3.2).

This repository follows the **Linux kernel module**, decided in #16
(2026-11-09, option A): it is the only version specified down to its constants,
and AntHocNet's arm follows it, so the arm's history (the v270a anchor) applies.
Packers and dance-floor recruitment (ch. 4) are out of scope; if they come
later, they are a default-off mechanism with its own A/B. Every row below
belongs to the Linux module unless it starts with `ch. 3:`.

One caution for the anchor: the evaluation in ch. 7 is an **ns-2** study
([PG460] §7.1.4), so the BeeAdHoc it measures is an ns-2 implementation, not
the kernel module this sheet follows. The report does not say which ns-2
version (ch. 3 or ch. 6) ch. 7 ran. See *Anchor candidate*.

## Mechanisms

| Mechanism | Source | Implementation | Status |
|---|---|---|---|
| Strict source routing: the source writes the whole route into the packet; intermediate nodes follow it | [PG460] §12.1.2, Fig. 12.6 | A `BeeRouteTrailer` (route, 24-bit info field, an optional piggybacked forager) on every data packet; the destination strips it before local delivery | deviation: a trailer, not an IP option. The application header stays first, so the harness classifies flows unchanged. Its bytes are on the air: 4 per route address + 4 per piggybacked address + 8 (two 24-bit info fields and 2 bytes of counts), the piggyback's info field included even when no forager rides along. The harness books them outside `nrl_bytes`, in `##INPKT##` and `nrlBytesIncl` (AntHocNet #808). `core/` (#36 slice 2) has a trailer too, `RouteTrailer` (`core/beeadhoc-trailer.h`), in a layout of its own with a version byte (golden rule 3): 1 + 4 + 2 + 1 = 8 fixed bytes (version, info, route count, piggyback flag) + 4 per route address, and with a piggybacked forager 4 + 2 more (its info and count) + 4 per address |
| A packet this node originates gets its route on the way out (OUTPUT chain) | [PG460] §12.1.3 | Never routed in `RouteOutput`: the base bounces it through loopback (AODV's deferred-route pattern), and `OnLoopedBack` puts the trailer onto IP's own copy and sends it at once when a forager exists; otherwise it is held for a scout | as written; settled ([PG460] §12.1.3). The loopback is ns-3 plumbing (AntHocNet #800 fix: adding the trailer to the application's packet made `OnOffApplication` re-send it) |
| Longest route: 10 hops, from the 40-byte IP options budget | [PG460] §12.1.2, Listing 13.5 | `MaxHops` 10 | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): 10 hops, the value §12.1.2 states, as the arm. The doubt does not bind here, since the route rides in a trailer, not an IP option. Kept as a note on the kernel module: §12.1.2's own budget holds 8 four-byte route addresses, and Listing 13.5 rejects any route whose options (`IPT_BEEADHOC_OPTIONLENGTH` + 4 · route_length − 1, padded to 4) push the IP header past 15 words. That constant has no value in the report, so whether a 10-hop route fit the kernel module is not settled |
| Each forwarding host shifts the 24-bit info field left 3 bits and writes its 3-bit battery level (FORWARD chain) | [PG460] §12.1.2, §13.2.2, Listing 13.7 | Same, at every intermediate hop; the battery is the node's ns-3 energy source where it has one. Inside `routing-compare` it is the harness's energy accounting (`--energyJ`), which the arm hands the adapter as a probe (`SetEnergyProbe`, #106; AntHocNet #801 for the arm before it); a source the harness installs itself (`--energySource=1`, sim-tools v1.3.0 or later) goes first | as written; settled ([PG460] Listing 13.7) for the shift and the writers on the FORWARD chain. The destination also adds its own level, by the 2026-11-10 decision on #4 (row below) |
| Battery level → 3-bit value | [PG460] Listing 13.7 | ≤ 9 % → 0, (9, 14] → 1, > 65 % → 7; levels 2–6 split (14, 65] into five equal bins of 10.2 % | as written; settled ([PG460] Listing 13.7) for levels 0, 1 and 7. repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)) for levels 2–6: the listing elides them (`[.....]`); the arm's equal bins are kept, (14, 24.2] → 2, (24.2, 34.4] → 3, (34.4, 44.6] → 4, (44.6, 54.8] → 5, (54.8, 65] → 6. Accounting only: a node at 0 % keeps transmitting. At the default 5000 J no node falls below about 79 % in a 900 s run, so every level reads 7 |
| A node without battery data reports a full battery | [PG460] §13.1.2, §13.2.2 | No energy source and no probe reading (`--energyJ=0` in `routing-compare`) → every node reports 7 | as written; settled ([PG460] §13.1.2: without the ACPI patch a machine "will allways claim that its battery is full") |
| Only energy is measured in the kernel module; delay and throughput are not collected | [PG460] §13.2.2 | One forager type (energy) | as written; settled ([PG460] §13.2.2: "only able to collect energy data in reality"). See the three-type store below |
| The forager store keeps three types (energy, delay, throughput); a returned scout is put once per type; a packet's type comes from its IP TOS field | [PG460] §13.2.2, §13.3, Listing 13.28, Listing 13.19 | One store, energy only | deviation: the arm keeps one type. `core/` keeps the three types, as the kernel module (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): with only energy measured the three copies carry the same info, but each type array holds its own copies and dance counts, so one store would change the forager supply. The papers' ns-2 version has two types, delay and lifetime ([W05] §2.3; [WF05] §2): a version difference, not a correction |
| INPUT chain: every delivered packet is a forager that can find its way back to its source | [PG460] §12.1.3, §13.2.2, §13.7.1 | The destination stores the reversed route as a 'foreign' forager for the source | as written; settled ([PG460] §12.1.3, §13.7.1). `core/` stores it in the packet's type array, rated on the packet's L values with the destination's own level the L-th (#4). The levels keep the order they were written in: the rating reads only their minimum and average, so reversing the route does not change it |
| Rating (`forager_rate_lifetime`): direct neighbour → `MAX_DANCES`; otherwise ((MAXHOPS − (route_length − 1)) · min · avg + 1) / 44, integer arithmetic | [PG460] §13.3, Listing 13.15 | Same | as written; settled ([PG460] Listing 13.15) for the formula itself. The papers give no formula: a lifetime forager rates its route on "the average remaining battery capacity of the nodes on its route", and dances more when many packets wait for it ([W05] §3.3; [WF05] §3, Algorithm 1 derives the dances from the waiting packets and the path's goodness). The kernel's min · avg with no queue term is a version difference; the papers settle neither the cap nor which per-hop values are read (rows below) |
| What `route_length` counts | [PG460] Listing 13.15, Listing 13.19 | Links | as written; settled (Listing 13.19 with Listing 13.15, recorded on #4 2026-10-30): the dump's route `29 28 30 25` has 4 links and the foragers show 5–6 dances after one or two, against 7 computed for length 4 |
| Which per-hop values the rating reads (intermediate nodes only, or one endpoint too) | [PG460] §12.1.2, Listing 13.15, Listing 13.19, Listing 13.27 | The intermediate nodes' values only | deviation: the arm reads the L − 1 intermediate values. Settled for `core/`: on an L-link route the rating reads L values, min and average over all L: the L − 1 forwarders' levels (Listing 13.7) and the **destination's own level**: for a data packet, the destination adds it when it builds the forager (INPUT chain, §12.1.3); for a scout, the destination writes it into the scout when it turns it back (mode 1 → 2, Listing 13.26), and the source builds the forager from the returned scout (Listing 13.28). The count (maintainer decision 2026-11-10, [#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6756879325): the listings over the prose): Listing 13.15 reads `route_length` values; a scout's info is assembled from `info[0]` to `info[nh]`, nh + 1 values, on a route of nh + 1 links (Listing 13.27, Listing 13.28); §12.1.2's "excluding source and destination hop" (L − 1 values) is set aside. The L-th value (maintainer decision 2026-11-10, [#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6757150463)): the listings do not print its write (Listing 13.26 elides where a scout's `info[]` is filled; a data packet's field starts at 0, Listing 13.6, and is written only on FORWARD), but read literally that 0 rates every multi-hop data forager 0, against the dump's `Info: fff`, `Dances: 5`–`6` (Listing 13.19); the destination's level is the chosen reading. #27 re-checks it against the papers. The `Info: ffffff` on the opt-type 2 foragers of the same route stays unexplained (the rating reads only the low 4). For routes of up to 8 links, where the 24-bit field holds all L values, this is inert while every level reads 7 (AntHocNet #801). On 9 and 10 links the field cannot hold all L values, so the extra reads return 0 even when every node reports 7: `core/` rates such a route 0 (see the cap row), where the arm rates 2 and 1 |
| The rating is capped at `MAX_DANCES` | [PG460] Listing 13.15 | Capped (`CapDances`, default on) | deviation: the arm caps by default. Settled: no cap ([PG460] Listing 13.15, Listing 13.16; maintainer decision 2026-11-10, [#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6756879325)): Listing 13.15 returns the expression, Listing 13.16 stores it as returned, Listing 13.17 only decrements, and `nr_dances` is a `u8` (Listing 13.12). With every level 7: direct neighbour 8, then 10, 8, 7, 6, 5, 4, 3 for 2 to 8 links, so a cap would bind only at 2 links. `core/` follows the listing (the arm's `CapDances=false`); AntHocNet #806 measured no difference. On 9 and 10 links the rating is 0, kept as printed (maintainer decision 2026-11-10, [#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6757150463)): the 24-bit info field holds 8 values (§12.1.2; masked to 24 bits in Listing 13.27) and Listing 13.15 reads the 9th and 10th as 0, so such a route never dances. A known quirk of the kernel module, revisited if an energy anchor shows it matters |
| Forager choice: a random forager of the type; still dancing (dances left, younger than `FORAGER_DANCETIME`) → copied, dances − 1; otherwise removed; older than `FORAGER_LIFETIME` → discarded unless it is the last | [PG460] §13.3, Listing 13.17; [W05] §3.3 | Same (`ForagerStore::Take`) | as written; settled ([PG460] Listing 13.17). [W05] §3.3 agrees: a stochastic choice among the matching foragers, a clone sent with the original's dance number reduced, the original sent and deleted at zero dances, expired foragers not considered. One version difference: in the papers an expired forager is never used ([WF05] Algorithm 3 kills it), where Listing 13.17 still uses the array's last one |
| 'Own' foragers are used first, 'foreign' ones when none are left | [PG460] §13.7.1 | Same | as written; settled ([PG460] §13.7.1) |
| With two-way traffic the foreign foragers ride home piggybacked on the TCP acknowledgements; under UDP they are not piggybacked and go home in swarm packets | [PG460] §13.7.1, p. 200; [W05] §2.3 | One foreign forager piggybacked per data packet toward its owner, under any transport, with the switch off | agrees (default on): [PG460] §13.7.1 (p. 200) piggybacks on TCP acknowledgements only (corrected 2026-11-28, #292; the earlier "as written" read it as any reverse traffic, which is [W05] §2.3's ns-2 version). Every benchmark cell runs UDP, where the report piggybacks none. The report's rule is in `core/` behind `Config::piggybackOnTcpAcksOnly` (ns-3 attribute `PiggybackOnTcpAcksOnly`), on by default (off restores #36's piggyback on every data packet): a TCP acknowledgement is any TCP segment with ACK set, read by the adapter (reading pre-registered on [#293](https://github.com/swarm-routing/BeeAdHoc/issues/293#issuecomment-7247682857)). Default on: the maintainer's decision ([#293](https://github.com/swarm-routing/BeeAdHoc/issues/293#issuecomment-7257674301)); the A/B on #293 was byte-identical in `grid-rwp` and `static-mesh` because the rule never fired there, so that evidence is vacuous for this family set; cost reading on [#307](https://github.com/swarm-routing/BeeAdHoc/issues/307#issuecomment-7263475302): event counts identical in every arm, CPU cost unresolved (one runner job per arm, so arm and runner are one factor; the cpu_s/sim_s differences were not consistent between two seed sets); how many per packet is a parameter row (not given) |
| Swarm trigger: foreign foragers > `SWARMSIZE` and own < `SWARMSIZE_OWN` | [PG460] §13.7.2, Listing 13.30 | Same | as written; settled ([PG460] Listing 13.30). `core/` checks it per destination and type array whenever a delivered data packet leaves a foreign forager (`Router::maybeSwarm`), and only when the adapter gives it a swarm sink. The papers' trigger differs: the difference between foragers coming in from a node and going out to it exceeds a threshold, no value given ([W05] §2.4); a version difference |
| Swarm packet: `SWARMSIZE` foreign foragers in one source-routed packet, routes reversed by the sender, unpacked into the array at the creator node | [PG460] §13.7.3, §13.7.5, Listing 13.33, Listing 13.35 | Same, but the routes are reversed at home | deviation: the report reverses each forager's route at the node that builds the swarm (§13.7.3); the arm reverses on arrival. Same result if both ends agree; recorded so `core/` follows the report. `core/` (#36 slice 3) reverses at the sender, takes the `SWARMSIZE` oldest foreign foragers of the type, sends the swarm along the first (oldest) one's route (repo choice, #36: the report says one source-routed packet, not which route), and at home rates each forager afresh from its info, as a piggybacked one (Mechanisms above). The swarm is a control kind of its own (`SWARM`, kind byte 3, `core/beeadhoc-swarm.h`) with a version byte (golden rule 3) |
| Scout: broadcast, each node appends itself; a seen list of (source, destination, id) drops repeats; the destination unicasts the scout back along the reversed route (mode 2); the source turns it into foragers | [PG460] §13.5, Listing 13.21, Listing 13.26, Listing 13.28; [W05] §2.2, §3.2 | Same, except at the destination: the arm consults the seen list before the destination test, so the destination turns back only the first copy of each scout | deviation: the arm answers only the first copy. Settled: the destination answers every copy ([PG460] §13.5, prose after Listing 13.26: the seen list is checked only at a node that is not the destination; [W05] §2.2: the destination sends back "all of the received scouts"; [WF05] Algorithm 2 orders it the same way). `core/` follows the source since [#242](https://github.com/swarm-routing/BeeAdHoc/issues/242): the destination tests for itself before the seen list and records nothing; relays keep the seen list, as written ([PG460] §13.5) |
| Scout relays are jittered | [PG460] §3.4 | U[0, 10 ms) per relay | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): U[0, 10 ms), as the arm. ch. 3: the ns-2 version adds "a small random delayer" to scout relays (§3.4), with no value; the Linux module, on real radios, has none. An ns-3 port needs one (synchronised relays collide, as §3.4 reports) |
| Expanding ring search: no scout back within `SCOUTRESENDRATE` → another scout with a new id and a new TTL | [PG460] §13.5, Listing 13.25; [W05] §2.2 | Resend after 500 ms, TTL 2 → 4 → 8 → 10, two rounds at 10, then the held packets are dropped | repo choice (maintainer decision 2026-11-10, [#5](https://github.com/swarm-routing/BeeAdHoc/issues/5#issuecomment-6756882422)): the arm's ring, TTL 2 → 4 → 8 → 10, two rounds at 10, then the held packets are dropped. §13.5 gives "a small TTL" and no growth or give-up rule. Its "decreased TTL" for the second scout is recorded as a likely typo for "increased": it contradicts "expanding ring search" in the same paragraph, and both papers send scouts "with an expanding time to live (TTL) timer" ([W05] §2.2; [WF05] §2), [WF05] Algorithm 1 computing a "newTTL" with a new id on each time-out. Neither paper gives a value. The starting TTL decides the arm's delay (AntHocNet #806), so an anchor states it. A scout that comes back late, after its search has ended, still adds its foragers and releases any packet held for the destination; an earlier ring's answer ends a search that is out (repo choice, maintainer decision 2026-12-25, [#104](https://github.com/swarm-routing/BeeAdHoc/issues/104#issuecomment-8073908716); no reading in this sheet gives a rule for it) |
| No route yet: the packet is stored "for a short time" while a scout is out | [PG460] §12.1.3 | Held in the base's queue (shared plumbing: 64 packets, 30 s) | as written; settled ([PG460] §12.1.3) for holding; the limits are parameters (not given) |
| Garbage collection: destinations without traffic for `MAXAGE` seconds are removed; a timer frees all foragers after `MAXAGE` | [PG460] §13.3, Listing 13.14 | No separate age-out; the lifetime rule discards on use | deviation: the arm has no `MAXAGE` collector (the report gives no value); the lifetime rule in Listing 13.17 bounds what is used, not what is stored. `core/` has the collector (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): `MAXAGE` 30 s and `GARBAGE_PROBAB` 1 (Parameters) |
| A failed next link | repo choice: chs. 12–13 describe no link-failure handling or salvage; the arm's removal, kept by #36's scope (slice 4); [W05] §4.2 | The packet is dropped (booked as a route drop); every forager over that link is removed (`RemoveForagersOnLinkFailure`, default on); the source picks another route for its own next packet | repo choice (#36's scope, slice 4; the core plan the maintainer started on 2026-11-10): the arm's removal, measured in AntHocNet #806 (no significant effect). `core/` follows it: `Router::onLinkFailure` removes every forager whose first hop is the failed neighbour, in every destination and type array; the packet under the failed link is lost (the adapter drops it), and the source's next packet takes another forager or a new scout only when the failed link is the source's own first hop. A relay's removal does not reach the source (no error message, by design: [W05] §3.3), so the source may keep using a forager over that link until its dances run out or it expires. The drop is as written in [W05] §4.2: "BeeAdHoc simply deletes the packet if it finds that the next hop is down" (no salvage, unlike DSR); the forager removal stays a repo choice, since neither paper describes one |
| A node leaves and joins again (shutdown, crash, restart) | repo choice: chs. 12–13 describe neither a leaving message nor what a returning node keeps (#99) | Not modelled | repo choice (#99): a node that shuts down or crashes sends nothing about it and forgets all its state (`Router::clear`: the foragers, the scout seen list, its searches and their timers; the held packets are dropped as swarm-core's `NodeDown`). Its neighbours learn it from the failed link (row above). It comes back empty (`Router::start`) and finds routes by scouts, as a new node does. One value goes on across the restart: the scout id counter, because the neighbours' seen lists still hold the node's earlier ids and would drop its scouts as repeats if the ids began again at 1. The `MAXAGE` collector restarts at the node's start, with no jitter: it sends nothing, so nothing can collide |
| ns-2 papers: a relay that holds a forager for the scout's destination completes the route (the scout's route plus the forager's) and turns the scout back | [W05] §3.2 | Not implemented | not implemented: the kernel module has no such step ([PG460] §13.5: only the destination turns a scout back), and this sheet follows the kernel module (#16); a version difference |
| ch. 3: dance floor, packing floor, entrance; ch. 4: packers, swarm leader / recruiter | [PG460] ch. 3, ch. 4 | Not implemented | not implemented: out of scope by #16; the Linux module replaces them with the forager array and the swarm trigger |
| ch. 6 scalability model (Next R Hop Routing) | [PG460] ch. 6 | Not implemented | not implemented: a separate extension, not part of the Linux module |
| BeeGuard / security | [PG460] ch. 8, ch. 9, ch. 10, ch. 11 | Not implemented | not implemented: out of scope here (BeeAdHoc#9 tracks the secure variants) |

## Parameters

"ns-3 attribute" at the end of a row names the attribute of
`ns3::beeadhoc::RoutingProtocol` that sets the parameter (#107); its default is
`core::Config`'s, the value in the row. [`configuration.md`](configuration.md)
lists them with their types and ranges.

| Parameter | Value | Source | Notes |
|---|---|---|---|
| `IPT_BEEADHOC_MAX_DANCES` | 8 | [PG460] §14.3.2 | settled. Also the direct-neighbour rating (Listing 13.15). ns-3 attribute: `MaxDances` |
| `IPT_BEEADHOC_FORAGER_LIFETIME` | 2 | [PG460] §14.3.2 | settled for the value. Unit: §14.3.2 gives none; Listing 13.17 compares it with differences of `get_seconds()`, so seconds (the arm reads 2 s). The arm's 30 s is the hold-queue timeout, a different setting. ns-3 attribute: `ForagerLifetime` |
| `IPT_BEEADHOC_FORAGER_DANCETIME` | 2 | [PG460] §14.3.2 | settled; seconds, by the same reading of Listing 13.17. ns-3 attribute: `ForagerDanceTime` |
| `IPT_BEEADHOC_MAXHOPS` (longest route) | 10 | [PG460] §12.1.2 | settled for the value (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)). Note on the kernel module: §12.1.2's budget (3 bytes for the source-route option, 8 × 4 bytes of route, 5 bytes for the BeeAdHoc option) and the 40-byte check of Listing 13.5 do not obviously allow 10; it does not bind here (a trailer, see Mechanisms). ns-3 attribute: `MaxHops` |
| Info field | 24 bits, 3 bits per hop | [PG460] §12.1.2 | settled: room for 8 values. ns-3 attribute: none (fixed) |
| Rating divisor | 44 | [PG460] Listing 13.15 | settled. ns-3 attribute: none (fixed) |
| `SCOUTLISTLENGTH` (scout seen list) | 30 | [PG460] §14.3.2 | settled. ns-3 attribute: `ScoutSeenListLength` |
| `RXMTLISTLENGTH` (scout retransmit list) | 30 | [PG460] §14.3.2 | settled; the arm keeps one pending scout per destination and does not size a list. `core/` keeps one search per destination, at most 30; a packet for a further destination is dropped (repo choice, #36: the report does not say what a full list does). ns-3 attribute: `ScoutRetransmitListLength` |
| `SCOUTRESENDRATE` | 500 | [PG460] §14.3.2 | settled for the value; jiffies (Listing 13.25 adds it to `jiffies`); 500 ms at HZ = 1000, which the report does not state (the arm's reading). ns-3 attribute: `ScoutResendInterval` |
| `IPT_BEEADHOC_SWARMSIZE` | 20 | [PG460] §14.3.2 | settled. ns-3 attribute: `SwarmSize` |
| `IPT_BEEADHOC_SWARMSIZE_OWN` | 11 | [PG460] §14.3.2 | settled. ns-3 attribute: `SwarmSizeOwn` |
| `HASHSIZE` (destination hash table) | 256 | [PG460] §13.3 | settled; an implementation detail of the kernel table, no behaviour depends on it. ns-3 attribute: none (fixed) |
| `IPT_BEEADHOC_ARRAYSIZE` (foragers per destination and type) | 64 | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): the arm's `ForagerArraySize` | Named in §13.3 (Listing 13.11), no value. Full array: the report frees the incoming forager and returns −1, keeping the stored ones ([PG460] Listing 13.16, p. 185). `core/` drops its oldest forager to take the new one only with the switch off (#36's choice; corrected 2026-11-28, #292, it was recorded as a repo choice on the reading that the report does not say). The report's rule is in `core/` behind `Config::fullArrayRejectsNew` (ns-3 attribute `FullArrayRejectsNew`), on by default; a rejected forager leaves the array and the observer untouched, and the destination's last use and collection run as for any put (reading pre-registered on [#294](https://github.com/swarm-routing/BeeAdHoc/issues/294#issuecomment-7247683693)). Default on: the maintainer's decision ([#294](https://github.com/swarm-routing/BeeAdHoc/issues/294#issuecomment-7257674469)); the A/B on #294 was byte-identical in `grid-rwp` and `static-mesh` because the rule never fired there, so that evidence is vacuous for this family set; cost reading on [#307](https://github.com/swarm-routing/BeeAdHoc/issues/307#issuecomment-7263475302) (4 arms, 2 seed sets, one runner job per arm and cell): event counts identical in every arm, so the work is equal; CPU cost is unresolved, the cpu_s/sim_s differences were not consistent between the two seed sets but an arm and its runner are one factor there, so a switch effect is not excluded. ns-3 attribute: `ForagerArraySize` |
| `IPT_BEEADHOC_MAXAGE` (garbage collection) | 30 s | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): new (the arm has no collector); well above the 2 s forager lifetime and the gaps of a steady flow, and equal to the hold-queue timeout | Named in §13.3, no value. A destination without traffic for `MAXAGE` is removed (Listing 13.14): a flow that sends less often than every 30 s can lose its foragers between packets (if a collection runs during the gap), and then its next packet waits for a scout. §13.3 also says a timer "will free all foragers after `MAXAGE` seconds"; `core/` reads that as the same age-based collection run every `MAXAGE` (a repo reading, not the report's words). The collection removes idle entries by age; it does not cap the number of destinations held (each destination's arrays are capped by `ARRAYSIZE`); `Destinations held` below does. ns-3 attribute: `MaxAge` |
| Destinations held in the forager store | 256, the least recently used (put or take) evicted at the cap | repo choice (#36): golden rule 7 needs a cap and the report gives none; 256 is `HASHSIZE`, the kernel table's bucket count, and least recently used is the destination `MAXAGE` would collect first | Not in the report: the kernel's hash table grows until `MAXAGE` collects. ns-3 attribute: `MaxDestinations` |
| `IPT_BEEADHOC_GARBAGE_PROBAB` | 1 (collect on every put) | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): new (the arm has no collector); the probability spreads the kernel's CPU cost, which does not matter in simulation, and at 1 the collector draws no random number (golden rule 5) | Named in §13.3, no value. ns-3 attribute: `GarbageProbability` |
| Battery bins for levels 2–6 | five equal bins of 10.2 % over (14, 65] % | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): the arm's `BeeBatteryLevel` | Listing 13.7 elides them. (14, 24.2] → 2, (24.2, 34.4] → 3, (34.4, 44.6] → 4, (44.6, 54.8] → 5, (54.8, 65] → 6. ns-3 attribute: none (fixed) |
| Initial scout TTL | 2 | repo choice (maintainer decision 2026-11-10, [#5](https://github.com/swarm-routing/BeeAdHoc/issues/5#issuecomment-6756882422)): the arm's `InitialScoutTtl`, the value `v270a` ran | §13.5: "a small TTL". AntHocNet #806 found it decides the arm's delay (52.8 ms with it, 24.3 ms with TTL 10). ns-3 attribute: `InitialScoutTtl` |
| Scout TTL growth and give-up | doubling to 10 (2 → 4 → 8 → 10), two rounds at 10, then the held packets are dropped | repo choice (maintainer decision 2026-11-10, [#5](https://github.com/swarm-routing/BeeAdHoc/issues/5#issuecomment-6756882422)): the arm's ring (`MaxRoundsAtMaxTtl` 2) | §13.5 gives neither. ns-3 attribute: `MaxScoutTtl`, `MaxRoundsAtMaxTtl` (the doubling is fixed) |
| Scout relay jitter | U[0, 10 ms) | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): the arm's `ScoutJitter` | ch. 3 (§3.4): "a small random delayer", no value; none in the Linux module. ns-3 attribute: `ScoutJitterMax` |
| Hold queue for packets waiting on a scout | 64 packets, 30 s | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): the arm's shared plumbing (ns-3 AODV's defaults) | §12.1.3: "for a short time". ns-3 attribute: swarm-core's `ns3::DeferredPacketQueue::MaxPackets` and `MaxAge` |
| Foreign foragers piggybacked per data packet | 1 | repo choice (maintainer decision 2026-11-10, [#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)): the arm's value | Scope: [PG460] §13.7.1 (p. 200) piggybacks only on TCP acknowledgements, and none under UDP, which every benchmark cell runs. `core/` piggybacks on any data packet only with `piggybackOnTcpAcksOnly` off (corrected 2026-11-28, #292; the report's rule is the default, #293). Within that scope, §13.7.1 says they are piggybacked, not how many. Which one: the oldest foreign forager of the packet's type for the destination, removed from the store (repo choice, #36: the report does not say; no random draw). At its owner it is stored as an 'own' forager in the carrying packet's type array, rated afresh from the info it carries, as a returned scout is (Listing 13.28; repo choice, #36: the report does not say how its dances are set). ns-3 attribute: none for the count (fixed); when one rides: `PiggybackOnTcpAcksOnly` |

## Anchor candidate

| Trend | Scenario | Metric | Comparators | Source |
|---|---|---|---|---|
| BeeAdHoc sends the fewest control packets, flat over pause time | ns-2, 100 nodes, 3000 × 1000 m, 900 s, 20 CBR flows of four 512-byte packets/s, random waypoint 0–10 m/s, pause 1, 30, 100, 500, 1000 s (AntHocNet's scalability setup); results in figures only | Control packets sent (§7.2.5 counts packets, not NRL) | AODV, DSR, DSDV ("left out in some cases due to errors", §7.1.4). The org has no DSR arm | [PG460] §7.1.4, §7.2.5, Fig. 7.3, Fig. 7.14 |

Status: **reviewed against [W05] and [WF05] (2026-11-24, #5): the trend is
confirmed where the papers measure it, and unchanged.** The v0.2.0 run
(`bee-anchor-2`) missed; see *Anchor history*. Two cautions stand: ch. 7
measured an ns-2 BeeAdHoc, not the kernel module this sheet follows (*Which
version*), and its DSDV comparison may be thin by the report's own account.

## Anchor history

- **Pre-registration (AntHocNet #800, generation `v270a`).** Source [PG460]
  §7.2.5 (Fig. 7.14). Cell: `routing-compare --scenario=paper`, 100 nodes,
  3000 × 1000 m, 900 s, 20 CBR flows at 4 packets/s, random waypoint
  U[0, 10] m/s, pause 1, 30, 100, 500, 1000 s, two-ray, 250 m range, UDP,
  image 3.42-opt, seeds 1–10. Deviations: 64-byte data packets instead of 512
  (same packet rate), no DSR arm (AODV and DSDV only), 10 seeds instead of 5.
  Gate: BeeAdHoc's NRL below AODV's and DSDV's (paired 95 % CI wholly below
  zero) at ≥ 4 of 5 pause times. Run in two settings, the arm's defaults and
  no expanding ring (`InitialScoutTtl=10`). Plan file: AntHocNet
  `tools/bench/campaigns/v2.7.0-beeadhoc-anchor.yaml`. Its 10 seeds predate
  the org's rule of ≥ 20 paired seeds (golden rule 6); a run on this
  repository uses ≥ 20.
- **Verdict (2026-11-01): MISS, 3 of 5 pause times**
  (swarm-routing/AntHocNet#841; AntHocNet
  `docs/benchmarks/v2.7.0-beeadhoc-anchor.md`). BeeAdHoc's NRL is flat over
  pause time (9.4–10.5) and below AODV's at every pause time, and below
  DSDV's at 1, 30 and 100 s; at 500 and 1000 s the two are level
  (−0.39 [−1.18, +0.40], +0.13 [−0.92, +1.18]). With the ring off, delay
  falls below AODV's but NRL rises by about 4, above DSDV's everywhere: no
  setting gives the report's smallest control load and best delay together.
  Under the comparator rule the arm shipped as an infeasibility verdict.
- **What comes next** (maintainer, #4, 2026-11-09): if settling a Listing
  13.15 reading changes the implementation, the anchor is re-registered under
  a new id; if both readings settle as implemented, `v270a` is re-run
  unchanged on this repository. That unchanged re-run (10 seeds) is a
  historical replication only: a comparison this repository counts needs
  its own pre-registration with paired per-seed deltas over ≥ 20 seeds.
- **Applied (2026-11-10).** The readings settled on [#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6756879325) (L per-hop values,
  no cap) and the three-type store ([#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)) change the implementation relative
  to the arm, so under that rule `v270a` is not this repository's anchor: a
  new anchor is pre-registered under a new id once `core/` exists, and a
  re-run of `v270a` stays a historical replication.
- **Pre-registration (`bee-anchor-1`, 2026-11-13; `bee-anchor-2`, 2026-11-15).**
  `v270a`'s scenario and gate re-registered on this repository's `core/`, seeds
  1–20, ns3-dev 3.48-optimized by digest ([#5](https://github.com/swarm-routing/BeeAdHoc/issues/5#issuecomment-6841625121)).
  `bee-anchor-1` was never dispatched, because no cell could build the
  swarm-core commit it named. `bee-anchor-2` changes only the commits
  ([#5](https://github.com/swarm-routing/BeeAdHoc/issues/5#issuecomment-6889731223)):
  BeeAdHoc `bc9cb7d`, swarm-core v0.4.0 (`111a673`), routing-bench `3d279b8`.
  Plan file: `tools/bench/campaigns/anchor.yaml`.
- **Verdict (2026-11-16): MISS, 3 of 5 pause times**
  ([#5](https://github.com/swarm-routing/BeeAdHoc/issues/5#issuecomment-6903847269);
  [`benchmarks/v0.2.0-anchor.md`](benchmarks/v0.2.0-anchor.md)). BeeAdHoc's
  NRL is flat over pause time and below AODV's at every pause time. It is
  below DSDV's at 1, 30 and 100 s. At 500 and 1000 s the two are level
  (+0.33 [−0.30, +0.97], +0.49 [−0.36, +1.34]), the same pause times
  `v270a` missed. Under the comparator rule, v0.2.0 ships with this written
  infeasibility verdict. #5 re-reads the trend against [W05] in v0.3.0.
- **Re-read against [W05] and [WF05] (2026-11-24, [#5](https://github.com/swarm-routing/BeeAdHoc/issues/5)).**
  Both papers evaluate the ns-2 BeeAdHoc in ns-2, in a scenario derived from
  Broch et al. (1998): 50 nodes, 2400 × 800 m, random waypoint 1–20 m/s,
  every node a CBR source of 512-bit packets, 1000 s, five runs, against
  ns-2's DSR, AODV and DSDV ([W05] §4; [WF05] §4). Neither paper states the
  transport (but see the correction below). Both report BeeAdHoc sending the fewest control packets in every
  setting they show: [W05] Table 2 (pause 60 s, total control packets at four
  speed ranges, 0.50× DSDV's at 1–5 m/s down to 0.41× at 1–20 m/s) and [WF05] Fig. 2–4. So the
  trend `bee-anchor-2` tests is **confirmed**, and the scenario, gate and id
  are unchanged. But [W05] §4.4 varies pause time over 1, 30 and 60 s only,
  "because [...] any increase in pause time after 60 seconds just improves
  the performance of the algorithms". The two pause times `bee-anchor-2`
  missed, 500 and 1000 s, lie outside anything either paper measured, and
  "flat over pause time" up to 1000 s rests on [PG460] §7.2.5 alone. The
  three pause times it passed (1, 30, 100 s) lie in or next to the papers'
  range. The MISS verdict stands; this reading qualifies it.
- **Correction to that re-read (2026-11-28, [#292](https://github.com/swarm-routing/BeeAdHoc/issues/292)).**
  [W05] Table 2's DSR, AODV and DSDV counts at all four speed ranges, and
  BeeAdHoc's at 1–5 m/s, equal the received-control-packet column of
  [PG439]'s per-run tables ([PG439] p. 62, Table 5.1; Tables 5.5, 5.19–5.22,
  5.33–5.36, 5.47–5.50; [W05] p. 5, Table 2). Those runs use 2400 × 480 m, a
  minimum speed of 0 and CBR over TCP. Neither paper links Table 2 to those
  runs, and [W05] §4 describes 2400 × 800 m at 1–20 m/s, so Table 2's
  scenario and transport stay **unknown: unresolved**. The count match is
  evidence, not a settlement. The likely reading is that Table 2 reports
  [PG439]'s TCP runs and counts received copies of control packets, not
  packets sent; if so, the ratios above hold on that count only, and the
  runs piggybacked foreign foragers on TCP acknowledgements ([PG460]
  §13.7.1), which no UDP cell does (#293). A W05-scenario anchor
  ([#251](https://github.com/swarm-routing/BeeAdHoc/issues/251)) has to
  settle the scenario, the transport and the count before it pre-registers.
- **Pre-registration (`bee-anchor-w05c`, 2026-12-03).** [W05] §4.2 Table 2's
  trend in [W05] §4's scenario: 50 nodes, 2400 × 800 m, random waypoint
  U[1, S] m/s for S ∈ {5, 10, 15, 20}, pause 60 s, 1000 s, 25 flows of
  10 packets/s of 64 bytes over TCP (per #292), two-ray at 250 m, AODV and
  DSDV, seeds 1–20 paired. Gate: BeeAdHoc's NRL below AODV's and DSDV's
  (paired 95 % CI wholly below zero) at ≥ 3 of 4 speed ranges
  ([#251](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7379631857),
  accepted [2026-12-03](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7390832695)).
  BeeAdHoc `470d6c9` on swarm-core v2.3.0. It supersedes `bee-anchor-w05`
  (#5, plan #316) and `bee-anchor-w05b` (#329), neither run. Plan file:
  `tools/bench/campaigns/anchor-w05c.yaml`.
- **Run (2026-12-07/08): not an anchor verdict.** All 20 jobs ran, but as
  saturating TCP, not the registered workload: under `--transport=tcp`
  routing-bench installs an unbounded `BulkSend` per flow and ignores
  `--cbrBps` ([NST-002](https://github.com/swarm-routing/sim-tools/issues/485);
  [#251](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7502377401)).
  `pdr`, `thrput` and `nrl` change meaning in that regime, so the d_NRL lines
  `ns3-campaign verdicts` printed (every interval below zero) are kept as
  printed but are not this registration's verdict (coordinator decision under
  swarm-routing/.github#1197). Record:
  [`benchmarks/bee-anchor-w05c.md`](benchmarks/bee-anchor-w05c.md),
  `results/cells/bee-anchor-w05c/`. A new registration under a new id
  (`bee-anchor-w05d`) is drafted on #251 as an amendment. `bee-anchor-2`'s
  MISS on [PG460] §7.2.5's scenario stands as its own record.
- **`bee-anchor-w05d` (2026-12-08): withdrawn unread.** w05c's design over UDP
  (the papers' CBR traffic; repo choice, NST-002), plan #337. Withdrawn before
  any result when the maintainer moved every protocol to one shared ns-3.49
  image with a guarded routing-bench
  ([decision](https://github.com/swarm-routing/.github/issues/1197#issuecomment-7517798833);
  [#251](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7517793949)).
- **Pre-registration (`bee-anchor-w05e`, 2026-12-08).** `bee-anchor-w05d` on
  the shared pair: ns3-dev ns-3.49 optimized by digest, routing-bench
  `5c2e6b9` (the NS3-001 AODV guard), BeeAdHoc `7f514ab` (#338; `core/` as at
  `470d6c9`). UDP, [W05] §4's scenario at U[1, S] m/s for S ∈ {5, 10, 15, 20},
  25 flows × 5120 bit/s, AODV and DSDV, seeds 1–20 paired; gate: NRL below
  both at ≥ 3 of 4 speed ranges
  ([#251](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7519750063)).
  Plan file: `tools/bench/campaigns/anchor-w05e.yaml` (#339).
- **Verdict (2026-12-09): MISS, 0 of 4 speed ranges**
  ([#251](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7540087906);
  [`benchmarks/v1.0.0-anchor.md`](benchmarks/v1.0.0-anchor.md)). BeeAdHoc's
  NRL is below AODV's at every speed range (−3.48 to −5.38) and above DSDV's
  at every speed range (+1.76 to +2.54, every interval above zero). The cells
  carried the registered load (UDP; mean `thrput` over the 20 seeds,
  per protocol and speed range, 93–139 kbit/s against 128 offered). Under the comparator rule, the page is BeeAdHoc's written
  infeasibility verdict for the anchor in [W05]'s scenario.

## Shared plumbing (from the arm)

AntHocNet's four adaptive arms share this ns-3 plumbing. None of it is routing
policy, and none of it comes from [PG460]: each row is a repository choice, kept
so held-packet loss and control traffic are counted alike for every arm.

| What | How | Why | Status |
|---|---|---|---|
| Control traffic | One UDP socket per interface (unicast plus subnet broadcast), TTL 1, ports 5541 / 5542 / 5543 / 5544 (one per arm) | The harnesses count routing control as UDP not addressed to the data port, the same rule as every other arm | repo choice (the kernel module uses UDP ports 1124 for scouts and 1125 for swarms, §13.5, Fig. 13.3) |
| No route yet | The packet is bounced through loopback and held with its forwarding callbacks: 64 packets, 30 s (ns-3 AODV's defaults); dropped through the error callback, which FlowMonitor books as a route drop | The AODV pattern, so held-packet loss lands in the same drop column for every arm | repo choice ([PG460] §12.1.3 gives no limits) |
| Previous hop | The sender stamps a `PrevHopTag` (its address and its upstream) on every data packet | A real node reads the sender from the link-layer source address, which ns-3's `RouteInput` does not expose. A tag adds no bytes, like the MAC address it stands in for | repo choice (ns-3 plumbing) |
| Link failure | WifiMac `DroppedMpdu` at the retry limit, resolved to the neighbour's IP through the ARP cache | The same detector as the AntHocNet adapter's ADR-0008 detector D | repo choice ([PG460] chs. 12–13 describe none) |
| The packet under a failed link | Recovered from the MPDU and re-routed by the arm, counted as `reinjected` so the harness's drop book nets it out of the MAC column | Written for ARA and Termite, which resend on a remaining link | repo choice; for BeeAdHoc the packet is dropped (Mechanisms, "A failed next link") |
| Randomness | One `UniformRandomVariable` per node, pinned by `AdaptiveHelper::AssignStreams` | Seed independence (AntHocNet #352); org golden rule 5 | repo choice |

## Differences from AntHocNet's `beeadhoc` arm

| Paper | Arm | Difference |
|---|---|---|
| §13.2.2: the kernel module measures only energy | The arm's sheet cites §13.3 for this | Locator corrected to §13.2.2; §13.3 is where the three-type store is defined |
| §13.3, Listing 13.28: a returned scout is stored once per type (three arrays) | One energy store | Each type array holds its own copies and dance counts, so the forager supply may differ; `core/` keeps three types ([#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)) |
| Listing 13.15 reads `route_length` (L) values, as Listing 13.27; §12.1.2's prose says intermediate hops only | Rates on the L − 1 intermediate hops' values | `core/` reads L values, the L-th being the destination's own level ([#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6756879325), [#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6757150463)) |
| Listing 13.15: no cap | `CapDances` on | `core/` does not cap ([#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6756879325)); inert in AntHocNet #806. Routes of 9 and 10 links rate 0, as printed ([#4](https://github.com/swarm-routing/BeeAdHoc/issues/4#issuecomment-6757150463)) |
| §13.5: initial TTL "small", growth and give-up not given | TTL 2 → 4 → 8 → 10, two rounds at 10 | Kept as repo choices ([#5](https://github.com/swarm-routing/BeeAdHoc/issues/5#issuecomment-6756882422)); they decide the delay (AntHocNet #806) |
| §3.4 (ns-2 version only): a random relay delay, no value | U[0, 10 ms) on every scout relay | The kernel module has none; the arm's value is kept as a repo choice ([#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)) |
| §13.7.3: the swarm sender reverses each forager's route | Routes reversed on arrival | Equivalent end to end; `core/` follows the report |
| §13.3: `MAXAGE` garbage collection | None | The arm's store is bounded by its 64-entry arrays only; `core/` collects at `MAXAGE` 30 s, `GARBAGE_PROBAB` 1 ([#13](https://github.com/swarm-routing/BeeAdHoc/issues/13#issuecomment-6756886273)) |
| §14.3.2: `RXMTLISTLENGTH` 30 | Not modelled | One pending scout per destination |
