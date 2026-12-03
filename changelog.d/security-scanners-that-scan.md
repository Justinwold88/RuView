- **CI: the nightly security scanners scan, and Gitleaks gates.** A review
  found that eight of the nine Security Scanning jobs could never fail, and
  several steps scanned nothing: TruffleHog refused every scheduled run
  (base `main` equals HEAD on main), Bandit asked for SARIF without the
  `bandit[sarif]` extra, Safety was called with flags its CLI rejects (in
  both workflows), detect-secrets needed a baseline file that never existed,
  and Snyk ran without a token. Now TruffleHog picks its range from the event
  and scans all history on schedule; Bandit writes SARIF; Snyk is skipped
  when no token is set; Safety and detect-secrets are removed (pip-audit and
  Gitleaks cover them). Gitleaks gates the job: its 43 findings in history
  were reviewed by hand and listed in `.gitleaksignore`, so a new finding
  fails the build. None of the 43 came from fork-only commits.
