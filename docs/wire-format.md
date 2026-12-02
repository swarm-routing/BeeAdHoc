# Wire format

**Frozen from v1.0.0** (#86). The three formats below are what BeeAdHoc puts on
the wire. Their layout and their version bytes (all `1`) are stable: a v1.x
release encodes and decodes exactly these bytes. Any change to a field, its
width, its order or its units bumps that format's version byte (org golden
rule 3). That is a breaking change, so it ships only in a new major release
([`api-policy.md`](api-policy.md)).

The layouts are this repository's own. PG 460's kernel module ([PG460]
§13.5, in [`references.bib`](references.bib)) sends scouts and swarms as UDP datagrams and carries the source route
in IP options; the fidelity sheet ([`fidelity.md`](fidelity.md)) records each
of those choices. The codecs live in `core/` and are the only encoder and
decoder: the ns-3 module (`ns3/model/beeadhoc-header.*`) writes and reads the
same bytes through them.

## Common rules

- Every integer is **little endian**, written and read with swarm-core's
  bounds-checked helpers (`swarm-wire.h`).
- Every format starts with a **`u8` version byte**.
- `i32` is a node address (`swarm::core::NodeAddress`).
- `info` is a `u32` of which only the low 24 bits are used: eight 3-bit
  battery levels, the newest in the low bits ([PG460] §12.1.2, Listing 13.7).
  A decoder refuses set bits above bit 23.
- A route is `u16 n` followed by `n` addresses. A decoder takes a cap on `n`
  (the router passes `Config::maxHops + 1`) and refuses a longer route.
- A decoder is fail-closed. It refuses a wrong version, an unknown mode, kind
  or type, a short buffer and trailing bytes, and returns no value
  (`std::nullopt`).

## Scout (`core/beeadhoc-scout.h`, version 1)

```
u8 version (1) | u8 mode | i32 source | i32 destination | u32 id | u8 ttl
| u32 info | u16 n | n x i32 route
```

- `mode`: `1` forward (broadcast), `2` backward (unicast along the reversed route).
- `(source, id)` names the scout.
- Fixed part: 21 bytes (`Scout::kFixedWireSize`), then 4 bytes per address.

## Swarm (`core/beeadhoc-swarm.h`, version 1)

```
u8 version (1) | u8 kind (3) | i32 source | i32 destination | u8 forager type
| u16 n | n x i32 route
| u16 k | k x (u32 info | u16 m | m x i32 route)
```

- `kind` is `3` (`kSwarmKind`). It sits where a scout has its `mode`, so one
  control port tells a swarm from the two scout modes.
- `forager type`: `0` energy, `1` delay, `2` throughput (`ForagerType`).
- `route` is the swarm's own source route, its sender first. Each of the `k`
  carried foragers is its `info` and its route, from its owner to the swarm's
  sender. A decoder takes a cap on `k` as well (`SWARMSIZE`).
- Fixed part: 15 bytes (`Swarm::kFixedWireSize`), then 6 bytes per carried
  forager (`kCargoFixedWireSize`) and 4 bytes per address.

## Route trailer (`core/beeadhoc-trailer.h`, version 1)

```
u8 version (1) | u32 info | u16 n | n x i32 route
| u8 has_piggyback (0 or 1) | [u32 piggyback info | u16 m | m x i32 piggyback route]
```

- Every data packet carries one. In a UDP datagram it sits right after the UDP
  header; in front of any other IP payload otherwise
  (`ns3/model/beeadhoc-header.h`).
- `route` is the whole source route, the source first. `info` starts at 0, and
  each forwarding host shifts its level in.
- `has_piggyback` is a `u8`. A decoder refuses any value other than 0 or 1.
  With 1, one foreign forager rides home ([PG460] §13.7.1).
- Fixed part: 8 bytes (`RouteTrailer::kFixedWireSize`), then 6 bytes with a
  piggybacked forager (`kPiggybackFixedWireSize`) and 4 bytes per address.

## Tests

`core/test/test-scout.cc`, `test-swarm.cc` and `test-data.cc` hold a
deterministic roundtrip and a fuzz test for each format. The ns-3 suite
(`test.py -s beeadhoc`) runs the same codecs inside ns-3.
