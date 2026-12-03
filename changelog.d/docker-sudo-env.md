- **Docs: running the Docker image with `sudo`.** `sudo` starts `docker` with
  a clean environment, so the guides' `-e RUVIEW_API_TOKEN` and
  `-e MQTT_PASSWORD` pass empty values and the image refuses to start (#864)
  even though both were exported. The Home Assistant guide and a new
  troubleshooting entry in the user guide say so and give both fixes (pass the
  values explicitly, or join the `docker` group). Two older troubleshooting
  examples that ran the image without a token, which it refuses, now pass one.
