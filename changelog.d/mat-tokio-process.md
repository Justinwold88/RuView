- **`wifi-densepose-mat` builds on its own again with `--no-default-features`
  on Linux.** Its Linux-only `lsmod` check uses `tokio::process`, but the
  crate never asked for tokio's `process` feature, so the build only worked
  when another crate in the same build happened to enable it. The feature
  is now declared for Linux targets.
