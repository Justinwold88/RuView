- **Matter spike: an Echo Show paired with the bridge (issue #50, ADR-431).**
  On the fork owner's network (Windows 11, WSL 2 mirrored mode), the Alexa
  app paired the presence-only bridge over the network with test
  credentials. The Echo subscribed and stayed subscribed for 7.5 hours of
  SYNTHETIC occupancy flips without errors, and subscribed again 3 s after a
  restart. Still to show: an Alexa routine triggered by occupancy, Home
  Assistant or chip-tool, and a second controller.
