- **CI: the workflows that run on the fork move off Node 20 actions.** GitHub
  is retiring Node 20 for Actions and warned on nearly every job. In the 29
  workflows that run on the fork, 98 action references move to releases that
  run on Node 24: `checkout` v7.0.1, `upload-artifact` v7.0.1,
  `download-artifact` v8.0.1 and `setup-node` v7.0.0 (the versions other
  workflows here already use), plus `cache` v6.1.0, `github-script` v9.0.0,
  `setup-buildx-action` v4.4.1, `action-gh-release` v3.0.5 and
  `gitleaks-action` v3.0.0. Each new pin is the commit its release tag points
  to, and each major version's breaking changes were checked against how
  these workflows call it. `8398a7/action-slack` stays: its latest release
  still runs on Node 20. The 11 release and publish workflows disabled on the
  fork are unchanged, since they can't be tested here.
