- **CI: run the iPhone LiDAR relay `npm audit` on a weekly schedule.**
  `.github/workflows/iphone-lidar.yml` now runs its Ubuntu `web` job (tests
  and `npm audit`) weekly on Mondays and via manual dispatch, while keeping
  the macOS `ios` compile job scoped to code changes and manual runs.
