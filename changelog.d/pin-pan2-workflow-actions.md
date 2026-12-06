- **CI: pin actions in `pan2-physical.yml` to full commit SHAs.**
  Pinned `actions/checkout` (v7.0.1, off Node 20) and
  `dtolnay/rust-toolchain` (1.89) in `.github/workflows/pan2-physical.yml` to
  40-character commit SHAs, clearing the last unpinned-action KICS finding.
