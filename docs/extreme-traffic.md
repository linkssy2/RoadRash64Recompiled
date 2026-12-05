# Extreme Traffic

Integrated into the active local source on December 5, 2026; not yet published.

Extreme is available in solo Thrash, local multiplayer and online race setup.
Big Game and Big Game Co-op are excluded. Existing traffic levels retain their
native densities and admission limits. Imported courses retain their existing
traffic exclusion because they do not provide native traffic roads.

Extreme uses a 64-car cap, density 64 and a minimum birth gap of 76 route units.
The birth search stays inside the supported spawn interval and defers spawning
when no gap is available. Native road validation, following, braking, collision,
retirement and resource admission remain active. The cap does not guarantee 64
simultaneously active or visible cars. This does not implement whole-island
junction routing or remove native junction stops.

The normal application and generated functions compile with
`RR64_EXTREME_TRAFFIC=1`. The private capacity stress switch remains OFF.
Online protocol 72 carries the Extreme setting and up to 64 traffic records;
all peers must use matching builds. Prior preference formats remain readable.

## Acceptance

The owner reported the denser setup was much better in solo play, then reported
that splitscreen looked good and Big Game seemed unchanged, and authorized
integration. These are owner gameplay observations, not captured performance
measurements. The accepted executable SHA256 is
`b786342f38b236284eec84d05fe55a541271d8d886189d4cfdf64f9b233d8514`.

Windows Release and 11 focused checks passed: capacity/resource/exclusion
guards, options and persistence, 64-car world assembly, authoritative packets,
highlight storage, campaign co-op and two-process loopback synchronization.
The native following fixture passed 4,424 checks at a 76-unit gap; 72 units
failed cruise-target preservation. These fixtures do not prove all driving
conditions. Internet gameplay, Linux acceptance and a completed long-session
soak remain unverified. Online gameplay was deferred by the owner.

All-races unlocking was enabled only in isolated test profiles. Integration
does not enable cheats or change normal player saves.

## Implementation and evidence

- Selection and density: `native/src/rr64_local_race_options.cpp` and
  `rr64_thrash_options.cpp`.
- Production capacity, guarded roster and spaced births:
  `native/src/rr64_traffic_capacity_test.cpp`, `rr64_traffic_roster.hpp`, and
  the `func_8006BFF4` hook in `config/roadrash64.us.toml`.
- Online snapshots: `rr64_world_sync.hpp`, `rr64_netplay.cpp`,
  `rr64_authoritative_channel.inc`, and `rr64_online_traffic.cpp`.
- Local workspace evidence: `analysis/extreme-traffic-20261204/`, especially
  `stream-checks/verification.json`, `following-gap-76/result.log`, the
  `manual-20261205-06` and `manual-20261205-07` session receipts, and
  `integration.json`.
