BeeAdHoc class documentation {#mainpage}
============================

BeeAdHoc, the honeybee-inspired routing protocol of
[Wedde & Farooq (2005)](https://doi.org/10.1145/1068009.1068034), in the
version the PG 460 report's Linux kernel module specifies: scouts, foragers
drawn from per-destination forager arrays, and the battery (energy) metric.

This reference covers the public API only:

- `core/`: the simulator-agnostic core (`beeadhoc::core`): the protocol
  constants (`beeadhoc-config.h`), the scout and its wire header, the forager
  store and its rating, swarms, the data packet's source-route trailer, and
  the per-node `Router`. It builds on swarm-core and includes no simulator
  header.
- `ns3/model` and `ns3/helper`: the ns-3 contrib module `beeadhoc`: the
  adapter that carries out the core's decisions on swarm-core's
  `SwarmRoutingBase`, the packet headers, and `BeeAdHocHelper`.

Where to go next, on GitHub:

- [README](https://github.com/swarm-routing/BeeAdHoc/blob/main/README.md)
- [Install guide](https://github.com/swarm-routing/BeeAdHoc/blob/main/docs/install.md):
  the vcpkg port `beeadhoc-core` and the ns-3 module.
- [Fidelity sheet](https://github.com/swarm-routing/BeeAdHoc/blob/main/docs/fidelity.md):
  what the implementation reproduces from its sources, row by row.
- [Architecture notes](https://github.com/swarm-routing/BeeAdHoc/blob/main/docs/architecture.md)
- [Licensing](https://github.com/swarm-routing/BeeAdHoc/blob/main/LICENSING.md):
  `core/` is `MIT OR GPL-2.0-only`; the ns-3 module is `GPL-2.0-only`.
