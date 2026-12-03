- **Git: the sensing server's runtime state can't be committed by accident.**
  The server writes its state into `--data-dir` (default `data`, relative to
  where it runs), but `.gitignore` covered only `session-secret` and
  `installation-id` under `v2/data/`. A run from the repo root left
  `data/session-secret` as an untracked file that `git add .` would commit,
  and nothing covered the Matter bridge's fabric storage (`data/matter/`),
  `mqtt_client_id`, `motion_calibration.json`, `calibration/`, `config.json`
  or trained `models/`. Each is now ignored by name, so tracked datasets in a
  `data/` folder stay visible.
