- **serde_json 1.0.157 in every lockfile that builds.** Three serde_json
  advisories published on 2026-12-06 (RUSTSEC-2026-0649: a `RawValue` read
  from a `Map` skipped JSON validation; RUSTSEC-2026-0650: crafted input
  could overflow the stack while parsing a `Value`; RUSTSEC-2026-0659: a
  `bool` map key could produce a non-UTF-8 error message) affected the
  1.0.149 to 1.0.151 copies locked in `v2/`, `python/`, `ruview-kernel-napi`,
  `wifi-densepose-wasm-edge` and the physics fuzz harness, and failed the
  scheduled Rust Dependency Audit from 2026-12-08. The Python lockfile also
  moves `quinn-udp` to 0.5.16 for RUSTSEC-2026-0538. Lockfile changes only.
