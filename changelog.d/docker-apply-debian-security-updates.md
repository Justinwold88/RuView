- **Docker: the sensing-server image applies Debian's security updates.** The
  runtime stage installed `ca-certificates` on whatever Docker Hub's
  `debian:bookworm-slim` held, which can lag Debian's security archive. Trivy
  found six fixed HIGH findings in a fresh build (PAM, zlib, zstd). The stage
  now runs `apt-get upgrade --with-new-pkgs` before installing, so each build
  picks up the fixes published by then, including any that need a new
  dependency.
