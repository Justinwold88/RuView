- **iPhone LiDAR relay: `ws` 8.23.1.** GHSA-37g9-w4hg-h9qr (high: memory
  exhaustion through unbounded automatic pong responses) covers `ws` 8.0.0 to
  8.22.2, and the relay's lockfile had 8.21.3, so the workflow's
  `npm audit --omit=optional --audit-level=high` step failed. The dependency floor is now
  `^8.23.1`.
