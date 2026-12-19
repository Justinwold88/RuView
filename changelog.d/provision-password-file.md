- **Provisioning examples keep the WiFi password off the command line.** The
  agent-facing skills, the `/ruview-provision` command, the Codex prompt and
  the harness's `provision-node` skill showed `provision.py --password
  "secret"`, which puts the password in shell history, process listings and
  agent transcripts (upstream issue #2747). They now use `--password-file`,
  created by the user in their own terminal with a no-echo prompt, or
  `provision.py`'s own hidden prompt, and tell agents never to ask for the
  password in chat. The firmware README's example, which wrote the password
  with `printf` and so left it in shell history, uses the same prompt.
