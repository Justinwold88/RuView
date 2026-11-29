- **Matter spike: an Alexa routine ran on the bridge's occupancy (issue #50,
  ADR-431).** On the fork owner's network, the paired Echo Show showed the
  room in the Alexa app and ran a routine on its SYNTHETIC occupancy changes
  about once a minute (CLAIMED: the owner's report; nothing logged on the
  Alexa side). That completes the spike's Alexa criterion and rules out the
  "fail on Alexa only" outcome. Home Assistant or chip-tool, and a second
  controller, are still to show, so the README still says "Matter: planned".
  The README and guides no longer say the bridge has never been paired.
