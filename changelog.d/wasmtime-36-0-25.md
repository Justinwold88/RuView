- **Wasmtime 36.0.25 for the Homecore plugin sandbox.** Two Wasmtime
  advisories published on 2026-12-17 (RUSTSEC-2026-0691: a nested Wasm
  entry on an async fiber got a fresh stack limit, so a guest could abort
  the host; RUSTSEC-2026-0693: a GC on another thread missed Wasm stack
  roots and corrupted the GC heap, panicking the host) affected 36.0.24 and
  failed the scheduled Rust Dependency Audit. Both are fixed in 36.0.25. The
  checksum-verified `wasmtime-internal-cache` patch moves to 36.0.25 as
  well, so the cache keeps the fixed zstd 0.14.3.
