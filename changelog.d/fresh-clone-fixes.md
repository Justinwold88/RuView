- **Docs: what a fresh clone tripped on.** A review followed the docs from an
  empty directory. The build guide's Rust section now says to clone with
  submodules (without them every cargo command fails to load the
  workspace), that `v2/rust-toolchain.toml` pins the toolchain (it said Rust
  1.70+), and how to build and run the sensing server. It drops three
  crates that no longer exist (`wifi-densepose-api`, `-db`, `-config`), a
  stale test count, and the v1 server's old `v1.src` module path; its speed
  figures are tagged CLAIMED. The README and user guide import the Python
  clients from `wifi_densepose.client` (`ruview.client` doesn't exist), and
  `example.env` says it configures the archived v1 API, not the Rust server.
  `./verify` now reports an unreachable crates.io as SKIP instead of 12
  missing crates.
