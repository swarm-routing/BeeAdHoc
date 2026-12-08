# The `bee-anchor-w05c` run: a record, not an anchor verdict

**Status: run 2026-12-07/08. It ran as saturating TCP (NST-002), not the
registered workload, so it is not an anchor verdict.** The plan registered 25
flows of `--cbrBps=5120` (128 kbit/s offered) over TCP. Under
`--transport=tcp`, routing-bench at `3d279b8` installs an unbounded `BulkSend`
per flow and does not apply `--cbrBps`, so the cells ran 25 saturating TCP
(Cubic) flows ([NST-002](https://github.com/swarm-routing/sim-tools/issues/485),
[#251](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7502377401)).
In that regime `pdr` counts retransmitted segments in its denominator, `thrput`
is FlowMonitor IP bytes (retransmissions included), and `nrl`'s
per-delivered-packet denominator grows with the saturating traffic. The
registered rule was applied to the lines `ns3-campaign verdicts` printed, and
they are kept below as printed, but by the coordinator's decision under
swarm-routing/.github#1197 they are **not** the verdict of the `bee-anchor-w05c`
registration. #251 stays open; a new registration under a new id
(`bee-anchor-w05d`) is drafted there as an amendment, never an edit of this one.
`bee-anchor-2`'s MISS ([`v0.2.0-anchor.md`](v0.2.0-anchor.md)) stays on the
record; it tested [PG460] §7.2.5's scenario, a different one.

[← Fidelity sheet](../fidelity.md#anchor-history) · [Roadmap](../roadmap.md)

## What was fixed before dispatch

The pre-registration is on #251:
[`bee-anchor-w05c`](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7379631857),
accepted by the maintainer
([2026-12-03](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7390832695),
[2026-12-07](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7482511485))
before the first dispatch. The plan is
`tools/bench/campaigns/anchor-w05c.yaml` (#330). Its header records the id
history (`bee-anchor-w05`, #316, and `bee-anchor-w05b`, #329, were never run).

- **Source.** [W05] (GECCO 2005, https://doi.org/10.1145/1068009.1068034)
  §4 and §4.2, Table 2: "BeeAdHoc sends the fewest control packets at every
  speed range", against DSR, AODV and DSDV.
- **Cell.** `routing-compare --scenario=paper` with 50 nodes, 2400 × 800 m
  and 1000 s. Mobility is random waypoint at U[1, S] m/s, S ∈ {5, 10, 15, 20},
  with a 60 s pause. Traffic is 25 flows of 10 packets/s of 64 bytes
  (`--cbrBps=5120`), over TCP, as registered. **As run:** 25 saturating
  TCP (Cubic) `BulkSend` flows, `--cbrBps` not applied (NST-002, above). The
  radio is two-ray with a 250 m range.
  `aodv,dsdv,beeadhoc` run in one invocation per seed. Each cell uses
  RngRun 1–20, split into five jobs of four.
- **Commits.**
  - BeeAdHoc `470d6c9fca41898c8696db213badd7634eb00f2e` (swarm-core v2.3.0, #327)
  - swarm-core (swarm-adapter-ns3) `8181a491cff4dbde8b0fdd7b11278fc022b0a172`
  - routing-bench `3d279b83392a00288050574cee4288f30205658b`
  - image `ghcr.io/swarm-routing/ns3-dev@sha256:5585a93c5cea1980592539e2d26a4e111e0ff4b0cc63b3dfd6ea5de459d80d3f`
    (3.48-optimized)
  - frozen dispatch ref: tag `campaign/bee-anchor-w05c` →
    `f5ac9671869b6cc3587af9e05f3b94974752eedd` (`campaign-tag.yml`, #321)
- **Rule (PRIMARY).** At each speed range, beeadhoc's NRL must be below
  AODV's and below DSDV's, paired by seed: the 95 % CI of
  (beeadhoc − other), n = 20, lies wholly below zero. **PASS** if this holds
  against both at ≥ 3 of the 4 speed ranges. Otherwise **MISS**. SECONDARY
  (reported, not gated): PDR and d99 delay.
- **Deviations from [W05], stated before the run.**
  1. ns-3 3.48 and this repository's kernel-module `core/`.
  2. NRL, not total control packets.
  3. No DSR arm.
  4. 20 paired seeds with CIs, not five runs' means.
  5. 25 flows between disjoint node pairs, not one per node: routing-bench at
     the pinned commit caps 1:1 flows at `nNodes / 2`.
  6. [W05]'s pause-time and load series are not cells.

## Results

The cells are committed in
[`results/cells/bee-anchor-w05c/`](../../results/cells/bee-anchor-w05c/), one
file per speed range with all five seed blocks. Each file's first line names
its runs and `source_sha`. The 20 runs are
[47840189776](https://github.com/swarm-routing/BeeAdHoc/actions/runs/47840189776)
to [47933067411](https://github.com/swarm-routing/BeeAdHoc/actions/runs/47933067411),
all `success`, listed in those headers.

### The gate: `ns3-campaign verdicts`, verbatim

These lines were printed by `ns3-campaign verdicts
tools/bench/campaigns/anchor-w05c.yaml --dir .campaign/bee-anchor-w05c/cells`
(swarm-sim-tools 1.2.0), with `reference: [aodv, dsdv]`. They are pasted, not
retyped. They were also posted on
[#251](https://github.com/swarm-routing/BeeAdHoc/issues/251#issuecomment-7500564665).

```
beeadhoc	bee-w05c-s5	beeadhoc - aodv	paired 95% CI (n=20): dPDR +2.61 [+2.42,+2.81]pp p=9.52e-05  d_d99 +223.55 [+204.25,+243.20]ms p=1.91e-06  d_NRL -0.64 [-0.72,-0.57] p=9.52e-05 -> PAIRED-MIXED
beeadhoc	bee-w05c-s5	beeadhoc - dsdv	paired 95% CI (n=20): dPDR -0.36 [-0.62,-0.09]pp p=0.00261  d_d99 +222.15 [+202.80,+241.85]ms p=1.91e-06  d_NRL -0.35 [-0.39,-0.31] p=9.5e-05 -> PAIRED-MIXED
beeadhoc	bee-w05c-s10	beeadhoc - aodv	paired 95% CI (n=20): dPDR +2.63 [+2.44,+2.82]pp p=9.42e-05  d_d99 +200.35 [+175.50,+223.10]ms p=9.56e-05  d_NRL -0.73 [-0.83,-0.62] p=1.91e-06 -> PAIRED-MIXED
beeadhoc	bee-w05c-s10	beeadhoc - dsdv	paired 95% CI (n=20): dPDR -0.26 [-0.46,-0.06]pp p=0.0199  d_d99 +199.25 [+174.40,+222.00]ms p=9.56e-05  d_NRL -0.45 [-0.50,-0.39] p=9.53e-05 -> PAIRED-MIXED
beeadhoc	bee-w05c-s15	beeadhoc - aodv	paired 95% CI (n=20): dPDR +2.71 [+2.52,+2.91]pp p=9.53e-05  d_d99 +190.20 [+170.05,+210.10]ms p=9.54e-05  d_NRL -0.72 [-0.81,-0.64] p=9.56e-05 -> PAIRED-MIXED
beeadhoc	bee-w05c-s15	beeadhoc - dsdv	paired 95% CI (n=20): dPDR -0.21 [-0.41,-0.00]pp p=0.056  d_d99 +189.15 [+169.10,+209.00]ms p=9.56e-05  d_NRL -0.51 [-0.59,-0.43] p=9.56e-05 -> PAIRED-MIXED
beeadhoc	bee-w05c-s20	beeadhoc - aodv	paired 95% CI (n=20): dPDR +2.60 [+2.35,+2.84]pp p=9.54e-05  d_d99 +191.20 [+167.65,+214.40]ms p=9.56e-05  d_NRL -0.74 [-0.83,-0.65] p=1.91e-06 -> PAIRED-MIXED
beeadhoc	bee-w05c-s20	beeadhoc - dsdv	paired 95% CI (n=20): dPDR -0.21 [-0.42,-0.01]pp p=0.0612  d_d99 +190.20 [+166.65,+213.40]ms p=1.91e-06  d_NRL -0.54 [-0.61,-0.47] p=9.56e-05 -> PAIRED-MIXED
```

Provenance: one dependency set in every cell.

```
$ grep -ho '\(swarm-core\|routing-bench\)@[0-9a-f]*' results/cells/bee-anchor-w05c/*.txt | sort -u
routing-bench@3d279b83392a00288050574cee4288f30205658b
swarm-core@8181a491cff4dbde8b0fdd7b11278fc022b0a172
$ grep -ho 'commit=[0-9a-f]*' results/cells/bee-anchor-w05c/*.txt | sort -u
commit=470d6c9fca41898c8696db213badd7634eb00f2e
```

### The registered rule applied to these lines (not a verdict)

This table reads the d_NRL intervals above against the pre-registered rule,
as it was applied before NST-002 was known. The cells did not carry the
registered workload, so the outcome is not this registration's verdict, and
NRL here has the saturated-TCP denominator described at the top.

| Speed range | NRL vs AODV: CI < 0 | NRL vs DSDV: CI < 0 | Both |
|---|---|---|---|
| U[1, 5] m/s | yes | yes | **yes** |
| U[1, 10] m/s | yes | yes | **yes** |
| U[1, 15] m/s | yes | yes | **yes** |
| U[1, 20] m/s | yes | yes | **yes** |

Every comparison's interval lies below zero. Not an anchor verdict: ran as
saturating TCP (NST-002), not the registered workload.

### Reported, not gated: each arm, per cell

The means and CIs per protocol come from `ns3-bench-parse --all`
(swarm-sim-tools 1.2.0) on each cell file, verbatim. The `##PERF##` lines it
also prints are left out here; they are in the cell files. In each protocol's
pair of lines, read only the second one, `95% CI n=20`: those are the cell's
means over all 20 seeds. The first line is the summary table of the cell's
last seed block (seeds 17–20, four runs), as the harness prints it.

```
== s5
cell                        proto            pdr    delay  delay99   thrput      nrl
------------------------------------------------------------------------------------
bee-anchor-w05c campaign bee-w05aodv           93.50   237.70   500.20  1548.60     0.80
                            95% CI  n=20: pdr 93.67 ±0.14  delay 246.37 ±8.30  delay99 500.6 boot[500.4,500.7]  thrput 1533.28 ±139.94  nrl 0.75 ±0.08
bee-anchor-w05c campaign bee-w05beeadhoc       96.10   240.60   761.50  1345.60     0.10
                            95% CI  n=20: pdr 96.29 ±0.23  delay 240.84 ±12.94  delay99 724.1 boot[704.8,743.8]  thrput 1317.75 ±120.47  nrl 0.11 ±0.01
bee-anchor-w05c campaign bee-w05dsdv           96.70   290.70   501.20  1834.24     0.43
                            95% CI  n=20: pdr 96.65 ±0.23  delay 289.28 ±7.57  delay99 501.9 boot[501.4,502.6]  thrput 1741.65 ±146.75  nrl 0.46 ±0.05
== s10
cell                        proto            pdr    delay  delay99   thrput      nrl
------------------------------------------------------------------------------------
bee-anchor-w05c campaign bee-w05aodv           93.50   228.80   500.50  1369.29     0.87
                            95% CI  n=20: pdr 93.65 ±0.14  delay 241.07 ±7.67  delay99 500.6 boot[500.5,500.8]  thrput 1333.58 ±129.09  nrl 0.85 ±0.11
bee-anchor-w05c campaign bee-w05beeadhoc       96.00   211.80   698.20  1160.28     0.12
                            95% CI  n=20: pdr 96.28 ±0.21  delay 216.09 ±9.42  delay99 701.0 boot[676.2,723.8]  thrput 1180.17 ±72.28  nrl 0.12 ±0.01
bee-anchor-w05c campaign bee-w05dsdv           96.30   280.50   501.50  1450.97     0.54
                            95% CI  n=20: pdr 96.54 ±0.19  delay 288.19 ±6.13  delay99 501.8 boot[501.5,502.0]  thrput 1414.56 ±128.09  nrl 0.57 ±0.05
== s15
cell                        proto            pdr    delay  delay99   thrput      nrl
------------------------------------------------------------------------------------
bee-anchor-w05c campaign bee-w05aodv           93.50   248.50   500.50  1360.25     0.73
                            95% CI  n=20: pdr 93.55 ±0.11  delay 244.73 ±6.69  delay99 500.6 boot[500.5,500.8]  thrput 1223.35 ±123.40  nrl 0.86 ±0.09
bee-anchor-w05c campaign bee-w05beeadhoc       96.10   215.20   721.80  1161.94     0.13
                            95% CI  n=20: pdr 96.27 ±0.17  delay 201.64 ±8.93  delay99 690.8 boot[670.7,710.8]  thrput 1060.39 ±78.26  nrl 0.14 ±0.01
bee-anchor-w05c campaign bee-w05dsdv           96.40   286.00   502.20  1372.06     0.58
                            95% CI  n=20: pdr 96.47 ±0.18  delay 286.27 ±5.54  delay99 501.6 boot[501.4,501.9]  thrput 1263.52 ±125.69  nrl 0.66 ±0.09
== s20
cell                        proto            pdr    delay  delay99   thrput      nrl
------------------------------------------------------------------------------------
bee-anchor-w05c campaign bee-w05aodv           93.90   253.90   500.50  1342.44     0.78
                            95% CI  n=20: pdr 93.70 ±0.13  delay 240.04 ±6.69  delay99 500.6 boot[500.4,500.7]  thrput 1241.42 ±124.48  nrl 0.88 ±0.09
bee-anchor-w05c campaign bee-w05beeadhoc       96.00   205.70   713.20   981.87     0.14
                            95% CI  n=20: pdr 96.29 ±0.19  delay 199.13 ±9.79  delay99 691.8 boot[668.2,715.0]  thrput 1036.07 ±65.76  nrl 0.14 ±0.01
bee-anchor-w05c campaign bee-w05dsdv           96.50   285.40   501.50  1184.62     0.67
                            95% CI  n=20: pdr 96.50 ±0.13  delay 285.09 ±6.28  delay99 501.6 boot[501.4,501.8]  thrput 1207.48 ±128.46  nrl 0.68 ±0.08
```

## Reading

- **No anchor reading.** Under saturating TCP the columns change meaning
  (NST-002): `pdr` counts retransmitted segments in its denominator and is not
  a delivery ratio; `thrput` is FlowMonitor IP bytes, retransmissions
  included, about 10 % above `##GOODPUT##` (application bytes); `nrl`'s
  per-delivered-packet denominator grows with the saturating traffic, so it
  favours whichever protocol delivers more segments. The d_NRL, dPDR and
  d_d99 lines above are therefore not read as the registered trend, nor as
  delivery or delay at the paper's load.
- Energy per delivered packet is not reported, as in `bee-anchor-2`: the
  battery levels read 7 throughout (#106).

## Threats to validity

- **Workload (decisive).** The cells ran 25 saturating TCP flows, not 25 ×
  5120 bit/s (NST-002). This alone makes the run unusable as the
  registration's verdict.
- **Version.** [W05] evaluates an ns-2 BeeAdHoc, not the kernel module this
  repository follows (fidelity sheet, *Which version*).
- **Table 2's scenario.** Its counts match [PG439]'s TCP runs on
  2400 × 480 m (*Anchor history*, correction of 2026-11-28, #292); which
  scenario and count Table 2 reports stays unresolved. This run follows
  [W05] §4's stated 2400 × 800 m over TCP, as registered.
- **Metric.** NRL, not total control packets; no DSR arm; 25 flows, not one
  per node (deviations 2, 3 and 5).
- **DSDV and AODV** are ns-3's implementations, not ns-2's.

## What follows

- #251's anchor criterion is **not** met by this run. `bee-anchor-w05c`
  stays on record as run, with the deviation above.
- A new registration, `bee-anchor-w05d`, is drafted on #251 as an amendment
  (never an edit of `bee-anchor-w05c`), with a workload the harness enforces.
- v1.0.0's anchor item stays open: see [the roadmap](../roadmap.md) (v1.0.0).
