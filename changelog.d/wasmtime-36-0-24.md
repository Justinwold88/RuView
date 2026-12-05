- **Wasmtime 36.0.24 for the Homecore plugin sandbox.** Nine Wasmtime
  advisories published on 2026-12-04 (RUSTSEC-2026-0633, -0634, -0637,
  -0638, -0639, -0640, -0642, -0646 and -0648: Spectre guards on bulk
  memory operations, memory corruption and panics with components, stack
  and fuel limits that a guest could get around, and Cranelift offset
  overflows) affected 36.0.23 and failed the Rust Dependency Audit on every
  pull request. All are fixed in 36.0.24. The checksum-verified
  `wasmtime-internal-cache` patch moves to 36.0.24 as well.
