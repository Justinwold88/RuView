- **CI: "Docker Build & Test" builds and tests the real image.** The job in
  `ci.yml` had never worked: it built a root `Dockerfile` that no longer
  exists, so there was never an image to test, scan or upload, and every step
  was `continue-on-error`, so it always showed success. It also tried to push
  to the container registry on every run, pull requests included. It now
  builds `docker/Dockerfile.rust` without pushing and checks the image the
  way `sensing-server-docker.yml` checks the one it publishes: the UI assets,
  `/health`, open-LAN mode, and the bearer token (401 without it or with a
  wrong one, 200 with it). It also checks that the image refuses to start
  with no token on its default bind (#864) and that the token never appears
  in the container log. The job fails when any check fails. Its Trivy scan
  only reports; `security-scan.yml` uploads container results to code
  scanning. The job's token is limited to `contents: read`.
