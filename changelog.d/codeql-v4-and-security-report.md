- **CI: SARIF uploads move to CodeQL Action v4, and the Security Report job
  stops failing.** The five `upload-sarif` steps in `security-scan.yml`
  (Bandit, Semgrep, Snyk, Trivy, KICS) are pinned to CodeQL Action v4.39.5
  instead of v3, which GitHub deprecates in December 2026; the inputs are
  unchanged and v4 runs on Node 24. (The sixth, in `ci.yml`'s Docker job, went
  with that job's rewrite.) The Security Report job no longer downloads every
  artifact in the run: nothing in the job read those files, and the step
  failed on the build record that `docker/build-push-action` uploads
  (`*.dockerbuild`). The summary is built from the scan jobs' results, as
  before, and each scan's report stays on its own job's artifact.
