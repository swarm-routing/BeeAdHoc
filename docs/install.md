# Install BeeAdHoc

What a user installs from this repository: the simulator-agnostic C++ core
(`core/`, the vcpkg port `beeadhoc-core`, the CMake package `beeadhoc-core`)
and the ns-3 contrib module `beeadhoc` (`ns3/`). The core is one install; the
ns-3 module builds inside the org's `ns3-dev` container image, as CI does.

## Supported platforms

| Part | Platform | Compiler, C++ standard | CMake | Simulator |
|------|----------|------------------------|-------|-----------|
| `core/` | Linux x64 (Ubuntu 24.04, as CI) | GCC 13 (tried for this guide) / Clang 18 (CI's clang-tidy), C++23 | 3.28 (tried; the package asks 3.20) | none |
| ns-3 module `beeadhoc` | Linux x64, in the `ns3-dev` image | the image's compiler, C++23 | the image's | ns-3.49 (CI's `latest` leg, below) |

## Linux through vcpkg (manifest mode)

The C++ core is published as the port `beeadhoc-core` (version 0.3.0 at the
time of writing; it brings `swarm-core` with it) in the org's registry,
[swarm-routing/vcpkg-registry](https://github.com/swarm-routing/vcpkg-registry);
every release opens its port PR (`vcpkg-ports` of the release workflow).
The port installs the headers under `include/beeadhoc-core/`, the static
library, and the CMake package `beeadhoc-core` with the imported target
`beeadhoc::core`. The ns-3 module has no vcpkg port.
Install vcpkg once:

```bash
git clone https://github.com/microsoft/vcpkg.git "$HOME/vcpkg"
"$HOME/vcpkg/bootstrap-vcpkg.sh" -disableMetrics
export VCPKG_ROOT="$HOME/vcpkg"
```

Then, in your project, declare the dependency. `vcpkg.json`:

```json
{
  "name": "my-simulation",
  "version": "0.1.0",
  "dependencies": ["beeadhoc-core"]
}
```

`vcpkg-configuration.json` takes the port from the org's registry and
vcpkg's helper ports from the builtin one; each `baseline` is a commit of
that registry (`git -C "$VCPKG_ROOT" rev-parse HEAD` for the builtin one,
the registry's `main` for ours). The commits below are the ones this guide
was tried with; take current ones:

```json
{
  "default-registry": {
    "kind": "builtin",
    "baseline": "ba33ef1a2fb3c6519e819cd767bb8fd1677f1323"
  },
  "registries": [
    {
      "kind": "git",
      "repository": "https://github.com/swarm-routing/vcpkg-registry",
      "baseline": "0522b94df94d57bdb8d05537d1a4486f995d6eb4",
      "packages": ["swarm-core", "beeadhoc-core"]
    }
  ]
}
```

`CMakeLists.txt` (the core is built at C++23, so the consumer sets it too):

```cmake
cmake_minimum_required(VERSION 3.28)
project(my-simulation CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(beeadhoc-core CONFIG REQUIRED)
add_executable(my-simulation main.cc)
target_link_libraries(my-simulation PRIVATE beeadhoc::core)
```

Configure with the vcpkg toolchain, which installs the manifest's ports
first:

```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build -j
```

`main.cc`:

```cpp
#include "beeadhoc-config.h"

#include <cstdio>

int main() {
    const beeadhoc::core::Config config;
    std::printf("maxHops=%d foragerArraySize=%zu\n", config.maxHops, config.foragerArraySize);
    return 0;
}
```

Run `./build/my-simulation`; it prints `maxHops=10 foragerArraySize=64`.
(Tried for this guide with GCC 13.3, CMake 3.28.3 and vcpkg, against the
registry commit above.)

To build and test `core/` from a checkout instead, with a vcpkg checkout at
`$VCPKG_ROOT`:

```bash
make core-test VCPKG_ROOT="$VCPKG_ROOT"
```

## ns-3

The module builds in the org's `ns3-dev` image, as CI does
(`.github/workflows/ns3.yml`, the `ci` job: `ns-latest debug` and
`ns-latest sanitized`). CI builds on the ns-3 release the image's `latest`
tag names, which tracks the newest ns-3 release the org supports (ns-3.49:
the image's `org.opencontainers.image.version` label); an older
release runs only on demand, through a manual `workflow_dispatch` of
`ns3.yml` with `ns3-versions` (a JSON list such as `["3.48"]`). There is no
native-install recipe here: the module needs swarm-core's ns-3 module
(`swarm-routing/swarm-adapter-ns3`), which the container build supplies.

### ns-3.49 (the `ns3-dev:latest-debug` image)

- **Required tools**: Docker, Git, `make`, and a vcpkg checkout exported as
  `VCPKG_ROOT` (`make test` runs `core-test` on the host first). The image
  carries the compiler, CMake, Python and ns-3 for the module build;
  `core-test` also needs CMake and a C++23 compiler on the host.
- **Optional tools**: the `latest-sanitized` image (ASan and UBSan, CI's
  second leg): pass `NS3_IMAGE=ghcr.io/swarm-routing/ns3-dev:latest-sanitized`
  to `make`.
- **Install**: from a clean machine to the module's tests, the commands
  `AGENTS.md` and the `Makefile` give for CI's job. `make test` clones
  `swarm-adapter-ns3` at the tag `ns3.yml` pins when it is missing:

```bash
git clone --depth 1 https://github.com/swarm-routing/BeeAdHoc.git
cd BeeAdHoc
make core-test VCPKG_ROOT="$VCPKG_ROOT"   # core/ alone
make test VCPKG_ROOT="$VCPKG_ROOT"        # core-test, then the module in the ns3-dev image: ns3-build-contrib --test
```

  `make test` runs, in the container,
  `ns3-build-contrib --strict-warnings --quality-modules beeadhoc --test swarm-core=/src/swarm-adapter-ns3 beeadhoc=/src/beeadhoc/ns3`,
  which is `ns3.yml`'s build and `test.py -s beeadhoc`. CI then runs the
  delivery smoke `routing-compare --scenario=paper --nNodes=20 --time=30
  --runs=1 --protocols=beeadhoc` and the determinism program
  `beeadhoc-example --seed={seed}` (`ns3.yml`, `run:` and `determinism:`).
- **Known bugs on this release**: see the table below; the module's own
  workarounds are in `ns3.yml`.

## OMNeT++

Not supported yet: swarm-adapter-omnet adds it. This section gets one
subsection per OMNeT++ release once a release of this repository supports it.

## Known simulator bugs

<!-- org-sync:begin known-bugs -->
<!-- Generated from swarm-routing/sim-tools docs/ns3-bugs.md by swarm-routing/.github
     cmd/ns3-bugs (swarm-routing/.github#884); never edit by hand: a change goes to the register. -->
Upstream ns-3 defects our repositories meet, from the org's [ns-3 bug register](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-bugs.md).
Each ID links its RCAPA (the reproduction, the root cause, the upstream report).

| ID | What breaks | ns-3 versions | Status | Our fix or workaround |
|----|-------------|---------------|--------|-----------------------|
| [NS3-001](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-aodv-icmp-livelock.md) | AODV livelocks in a zero-time ICMP "net unreachable" storm | 3.49 and ns-3-dev `master` `8ec9b4a1` (run); not 3.48 | open upstream; reported, fix proposed (not ours); worked around | AODV-family arms on `ns3-dev:3.48` (AntHocNet CI) until the harness guard reaches them: `routing-bench` wraps the `aodv` arm in a guard ([swarm-routing/sim-tools#322](https://github.com/swarm-routing/sim-tools/pull/322)) applying [nsnam/ns-3-dev!3101](https://gitlab.com/nsnam/ns-3-dev/-/merge_requests/3101)'s rules (maintainer decision 2026-11-23, swarm-routing/sim-tools#238); strict XFAIL `3.49 sparse-aodv` in swarm-routing/sim-containers `test/known-failures.txt`; the patch `ns3/patches/NS3-001/` ([nsnam/ns-3-dev!3101](https://gitlab.com/nsnam/ns-3-dev/-/merge_requests/3101) at `d3fbcacb`; `apply.sh` applies it only to a source with the bug, [swarm-routing/sim-tools#378](https://github.com/swarm-routing/sim-tools/issues/378)), which the vcpkg `ns3` port applies by the same rule (maintainer decision 2026-11-25, [swarm-routing/vcpkg-registry#81](https://github.com/swarm-routing/vcpkg-registry/pull/81); its own copy until it takes the released asset, [swarm-routing/sim-tools#380](https://github.com/swarm-routing/sim-tools/issues/380)) |
| [NS3-002](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-socket-map-heap-order.md) | AODV and DSDV order per-interface sockets by heap address | 3.42, 3.48, 3.49 and ns-3-dev `master` `8ec9b4a1`, `a150de8f` (run); 3.42, 3.48, 3.49 (read) | open upstream; reported; worked around | `--isolateArms` (default since v1.1.0); AntHocNet: its own maps ordered, stock `aodv` in its own process, the order gate on `anthocnet` rows only |
| [NS3-003](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-dsdv-null-route.md) | DSDV sends on a route with a null output device (assert, or a silent SIGSEGV when optimized) | 3.36–3.48 and ns-3-dev 2026-08 (run); 3.49 (read) | open upstream; reported, fix proposed; worked around | AntHocNet's `isl-grid` refuses `dsdv` on multi-interface topologies, checked by its satellite arm smoke |
| [NS3-004](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-aodv-hello-restart.md) | AODV never restarts its hello timer when an interface comes back up (a restarted node sends no HELLO for the rest of the run) | 3.49 and ns-3-dev `master` `8a06b457` (run); 3.49, `master` (read) | open upstream; draft ready | none: `--failures` is opt-in; `ns3/routing-bench/README.md` "Scripted failures" names the limit ([swarm-routing/sim-tools#361](https://github.com/swarm-routing/sim-tools/pull/361), open) |
| [NS3-005](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-aodv-lifetime-overflow.md) | AODV route lifetime overflows int64 when an interface comes up after t=0 (`GetMaximumSimulationTime() + Now()`: UBSan aborts; undefined behaviour otherwise) | 3.49 and ns-3-dev `master` `d07400ba` (run); 3.7–3.49, `master` (read) | open upstream; reported; patch kept here and in the patched images | the patch `ns3/patches/NS3-005/` (`apply.sh` applies it only to a source with the bug), applied in swarm-routing/sim-containers `ns3-dev:3.49-{debug,sanitized}-patched-5c58dfa` (publish run 45712453689, the patch at sim-tools `1b36c739`); `--failures` AODV restarts ([swarm-routing/sim-tools#361](https://github.com/swarm-routing/sim-tools/pull/361)) abort on sanitized stock builds: the suite leaves them out where the source has the bug and runs them on the patched sanitized image (`ns3.yml` `failures-patched`) |
| [NS3-006](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-wifi-energy-early-off.md) | WifiRadioEnergyModel switches itself OFF before its BasicEnergySource depletes (the battery stops draining; the PHY never turns off) | 3.49 (run, read) | upstream not checked; worked around | `routing-bench --energySource` drains its `BasicEnergySource` with its own device energy model, never `WifiRadioEnergyModel` ([swarm-routing/sim-tools#482](https://github.com/swarm-routing/sim-tools/pull/482)) |
| [NS3-007](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-wifi-off-mid-tx.md) | `WifiPhy::SetOffMode` during a no-ack (broadcast) transmission: the frame exchange's end-of-TX lambda dereferences a null MPDU | 3.49 (run, read) | upstream not checked; worked around | `routing-bench --energySource` turns a depleted radio off only outside a transmission ([swarm-routing/sim-tools#482](https://github.com/swarm-routing/sim-tools/pull/482)) |
| [NS3-008](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-aodv-icmp-flood.md) | No-route ICMP errors flood route discoveries under AODV: a relay's no-route drop of another host's data gets an RFC 1812 net unreachable on top of AODV's RERR, each needing a route back to the source (26 pp PDR, 3.4× NRL on a near-static cell) | 3.49 (run, read); not 3.48 (run); ns-3-dev `master` not checked | upstream not checked; draft in progress; worked around | `routing-bench`'s `aodv` arm vetoes every no-route ICMP error (`IcmpNoRouteMode::VetoAll`, named on `##CONFIG##` as `routing-bench::aodv::IcmpNoRoute=veto-all`; ns-3.48 and earlier unchanged); RFC 3561 6.11 (AODV reports by RERR); maintainer decision 2026-12-10 on [swarm-routing/sim-tools#510](https://github.com/swarm-routing/sim-tools/issues/510) |
| [NS3-009](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-aodv-queued-source.md) | AODV and DSDV rewrite a queued packet's source address when its route is found: on a node with several interfaces UDP loses the packet and TCP never connects when checksums are on, and FlowMonitor never counts the delivery | 3.42, 3.48, 3.49 and `master` `da109f02` (run); 3.19, 3.36, 3.42, 3.48, 3.49 and `master` `da109f02` (read); not 3.10 (read) | open upstream; worked around | `isl-grid` and `leo-walker` report the skipped deliveries to FlowMonitor (`CountRewrittenSources`); `routing-compare`'s nodes have one interface |
| [NS3-010](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-aodv-reply-seqno.md) | AODV's destination raises its sequence number only for a request exactly one ahead: suspected refused replies, which cannot occur in stock `aodv` | 3.49 and `master` `da109f02` (run); 3.42, 3.48, 3.49 and the same `master` (read) | **not a bug**: no request is ever ahead (0 of 26,495 on 3.49, 0 of 26,524 on `master`); RFC 3561 6.1 and 6.6.1 contradict each other, ns-3 follows 6.6.1 | none needed |
| [NS3-011](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-aodv-stale-route.md) | AODV does not raise a lost destination's sequence number when a route breaks (RFC 3561 6.11, step 1), so a node can accept a stale route and a loop can close | 3.49 and `master` `da109f02` (run); 3.20, 3.30, 3.42, 3.48, 3.49 and the same `master` (read) | open upstream | none; step 1 gives the `aodv` arm about 4 points more PDR at less than half the routing load (20 seeds, two cells) |
| [NS3-012](https://github.com/swarm-routing/sim-tools/blob/main/docs/ns3-rcapa/ns3-rcapa-aodv-bound-queue.md) | AODV stops sending the packets queued for a destination at the first one bound to another interface than the route's; those behind it wait for the next route discovery or are lost | 3.49 and `master` `da109f02` (run); since 3.8 (`git tag --contains`) | open upstream | none needed: `routing-compare`'s nodes have one interface |

Fixed upstream, but present in an older ns-3 release you may still pin:

| What breaks | ns-3 versions | Fixed in | Our fix or workaround |
|-------------|---------------|----------|-----------------------|
| 802.11b HR/DSSS (5.5, 11 Mb/s) frames dropped as an unsupported modulation: `GetModulationClassForStandard(WIFI_STANDARD_80211b)` returns `WIFI_MOD_CLASS_DSSS`, and since 3.41 `WifiPhy::StartReceivePreamble` refuses any class above it | 3.42 (run); 3.41, 3.42 (read); not 3.40 or earlier (no gate, read) | 3.43 (`da9fcebe`) | strict XFAIL `3.41`/`3.42` `dsdv-manet`, `dense-{aodv,olsr,dsdv}` (`no-packets-delivered`) in swarm-routing/sim-containers `test/known-failures.txt` ([swarm-routing/sim-containers#250](https://github.com/swarm-routing/sim-containers/pull/250)); [swarm-routing/AntHocNet#923](https://github.com/swarm-routing/AntHocNet/issues/923) to check for 802.11b above 2 Mb/s on 3.42 |
| Four wifi unit suites (`wifi-txop`, `wifi-mlo`, `wifi-gcr`, `wifi-emlsr-basic-exchanges`) fail when `test-runner` is built without the `test` module: the tests match frames by packet UID, which needs packet metadata on, and 3.48 turns it on only through `src/test`'s `ns3tcp` suites (a test bug; `wifi-txop` then reads past its frame list) | 3.48 (run) | 3.49 (the tests use the MPDU's own UID) | strict XFAIL `3.48 unit:<suite>` in swarm-routing/sim-containers `test/known-failures.txt` |
<!-- org-sync:end known-bugs -->

## Troubleshooting

- **`vcpkg install` cannot find `beeadhoc-core`, or `swarm-core`**: the
  `packages` list of the registry entry in `vcpkg-configuration.json` must
  name both, and the registry `baseline` must be a commit that already holds
  the port's version; use the registry's current `main`.
- **`find_package(beeadhoc-core)` fails**: configure with
  `-DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"`, in
  manifest mode (`vcpkg.json` next to the top `CMakeLists.txt`).
- **Compile errors about the C++ standard**: the core is C++23; set
  `CMAKE_CXX_STANDARD 23` in the consumer, and use GCC 13 or newer.
- **`make test` says no swarm-adapter-ns3 tag**: `.github/workflows/ns3.yml`
  must still list `swarm-core=swarm-routing/swarm-adapter-ns3@<tag>` under
  `dependencies:`; or pass `SWARM_ADAPTER_REF=<tag>` or
  `SWARM_ADAPTER_NS3=<checkout>`.
