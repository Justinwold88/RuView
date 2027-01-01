- **Firmware: nodes on a mesh network join the strongest access point, and can
  listen to that one only.** With several access points on one SSID, a node
  could settle on a distant one: in 3 of 4 starts of two ESP32-S3 nodes the
  first authentication timed out, and each of those ended on an access point
  that was not the strongest, one of them at -83 dBm (MEASURED). The firmware
  now scans every channel, tries the strongest first and retries it three times
  before moving on. It logs the access point it joined, warns when that changes
  (the room needs calibrating again), and warns about a weak link. A new
  setting, `filter_joined_ap` (off by default, set with `config_push.py`), uses
  only CSI from the joined access point and follows the node when it joins
  another. A fixed `filter_mac` can't: one node fell from 47 to 9 CSI frames/s
  (MEASURED). Confirmed on four ESP32-S3 DevKitC-1 style boards on the same
  mesh (MEASURED): six of six starts joined the strongest access point, and with
  the filter on the boards captured 32 to 48 CSI frames/s. On the board checked
  for it, the first authentication timed out in all four starts and the retry
  recovered. Host tests cover the filter and the setting.
