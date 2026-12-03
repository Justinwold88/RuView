# Home Assistant integration

RuView publishes its full WiFi-sensing capability set to **Home Assistant** via MQTT auto-discovery (HA-DISCO). A built-in Matter Bridge (HA-FABRIC) for Matter controllers (Apple Home / Google Home / Alexa / SmartThings / HA) exists only as an experimental presence-only spike ([ADR-431](../adr/ADR-431-matter-bridge-sdk-spike.md)) that hasn't been paired with a controller yet. This document is the operator guide for both paths. Design rationale: [ADR-115](../adr/ADR-115-home-assistant-integration.md).

> **Tested against** Home Assistant Core **2025.5** and Mosquitto add-on **6.4**. The Matter bridge has not been tested with any controller yet (an earlier version of this line listed chip-tool 1.3, but the bridge couldn't be started then). Bump the matrix when you change tested versions.

---

## Quick start

### Easiest: the Home Assistant app (Home Assistant OS)

On Home Assistant OS, install RuView as an app (formerly called an add-on) instead of running Docker by hand. It is **experimental**, like the rest of RuView's Home Assistant support.

1. In Home Assistant, open the app store, then the menu in the top right, then **Repositories**, and add `https://github.com/Justinwold88/ruview-ha-addon`.
2. Install **RuView** and the **Mosquitto broker** app.
3. In RuView's options, list your nodes' addresses or subnet under **Allowed node addresses**, then start it.

The app finds the Mosquitto broker on its own and keeps the secure defaults below:
- the web UI and API stay closed until you set a token;
- nodes are heard only from the addresses you allow;
- heart rate and fall detection stay off.

Its [documentation](https://github.com/Justinwold88/ruview-ha-addon/blob/main/ruview/DOCS.md) covers every option and a calibration button. The rest of this guide (entities, rates, Alexa) applies to the app too. Skip to the [Entity reference](#entity-reference).

The steps below are for Home Assistant installs without apps (Container or Core), or for running the server elsewhere.

### 1. Prereqs

- A running **MQTT broker** on your LAN. The easiest path is the [Mosquitto add-on](https://github.com/home-assistant/addons/tree/master/mosquitto) inside Home Assistant OS (one click from the Add-on Store). EMQX and VerneMQ also work — see §Advanced brokers below.
- Home Assistant **2025.5 or newer** with the MQTT integration enabled and pointed at your broker.
- A RuView **`wifi-densepose-sensing-server`** v0.7.0+ binary (or `cargo run` from source).

### 2. Start the publisher

Replace `192.168.1.10` with your broker's address, and `192.168.1.0/24` with the address or subnet of your ESP32 nodes.

**Docker** (recommended for non-developers):

```bash
export MQTT_PASSWORD='your-broker-password'
# Protects the REST/WebSocket API on :3000. The image refuses to start on
# 0.0.0.0 without it (#864); keep the value if you use the API or UI.
export RUVIEW_API_TOKEN="$(openssl rand -hex 32)"

docker run --rm --net=host \
    -e MQTT_PASSWORD -e RUVIEW_API_TOKEN \
    -e CSI_SOURCE=esp32 \
    -e RUVIEW_UDP_ALLOW=192.168.1.0/24 \
    ruvnet/wifi-densepose:latest \
    --mqtt --mqtt-host 192.168.1.10 \
    --mqtt-username homeassistant --mqtt-password-env MQTT_PASSWORD
```

- `-e MQTT_PASSWORD` passes the password into the container; `--mqtt-password-env` only names the variable.
- If you run Docker with `sudo`, `sudo` starts `docker` with a clean environment, so `-e MQTT_PASSWORD -e RUVIEW_API_TOKEN` pass empty values and the container stops with `refusing to start sensing-server` even though you exported both. Either pass the values explicitly, `-e MQTT_PASSWORD="$MQTT_PASSWORD" -e RUVIEW_API_TOKEN="$RUVIEW_API_TOKEN"`, or add your user to the `docker` group ([Docker's post-install steps](https://docs.docker.com/engine/install/linux-postinstall/); the group grants root-level access to Docker) and drop `sudo`.
- `CSI_SOURCE` sets the data source. Passing `--source esp32` after the image name also works; if both are given, the flag wins.
- `RUVIEW_UDP_ALLOW` lets ESP32 frames in. Without it the CSI receiver stays on loopback ([ADR-296](../adr/ADR-296-sensor-data-plane-bind-hardening.md), [#2089](https://github.com/ruvnet/RuView/issues/2089)) and no node appears.
- Plain MQTT to a broker on another host logs `MQTT: plaintext MQTT on non-localhost broker … deprecated` and then publishes normally ([ADR-115 §3.9](../adr/ADR-115-home-assistant-integration.md#39-tls--auth)). Add `--mqtt-tls` (and the broker's TLS port) to encrypt the link. Plain MQTT is only reasonable on a network you trust.

**From a source checkout** (the Rust workspace lives in `v2/`; `v2/rust-toolchain.toml` pins Rust 1.89 and rustup installs it):

```bash
cd v2
MQTT_PASSWORD='your-broker-password' \
cargo run --release -p wifi-densepose-sensing-server --features mqtt -- \
    --source esp32 \
    --udp-bind 0.0.0.0 --udp-allow 192.168.1.0/24 \
    --mqtt --mqtt-host 192.168.1.10 \
    --mqtt-username homeassistant
```

**No hardware yet?** Use `-e CSI_SOURCE=simulated` (Docker) or `--source simulated` (source checkout) and drop the UDP settings. The server then generates synthetic CSI, so Home Assistant shows the devices and entities, but every value is made up.

Within ~5 seconds of the first CSI frame, Home Assistant should auto-create:

- One **device** per RuView node, named `RuView node <client-id>-node<N>` (see [Device identity](#device-identity))
- **12 entities** per device by default: the raw signals and semantic primitives listed in the [Entity reference](#entity-reference)
  - `--mqtt-publish-heart-rate` adds `heart_rate` and `possible_distress`; `--mqtt-publish-fall` adds `fall` and `fall_risk_elevated`. That makes 14 with either flag and 16 with both.
  - `--privacy-mode` removes heart and breathing rate. That leaves 11 by default, 12 with the heart-rate flag (`possible_distress` stays, though its heart-rate input is not published), 13 with the fall flag and 14 with both.

If nothing appears in HA's Settings → Devices, see [Troubleshooting](#troubleshooting).

### 3. Stop the publisher cleanly

Ctrl-C (SIGINT/SIGTERM) stops the server. It does **not** publish `offline` first, and no MQTT last-will is registered, so every availability topic keeps its last retained value until the server starts again (MEASURED: no availability message in the last 6 s of a SIGTERM'd run, see [ADR-115 §11](../adr/ADR-115-home-assistant-integration.md#11-status-note-p45-semantic-states-on-the-live-publisher-2026-10-02)). While the server runs, a node that stops sending frames goes `offline` at the next 30 s availability heartbeat.

---

## Entity reference

Names below are the `unique_id` slugs; Home Assistant assigns friendly names automatically. Every entity has its own availability topic (`…/<slug>/availability`, retained). An entity is `online` only while the server has a real source for it. Otherwise it is `offline`, no state is published, and Home Assistant shows **unavailable** rather than a made-up value.

### Raw signals (8 entities by default; heart rate and fall are opt-in)

| HA entity | Slug | HA component | Unit | Source | Available when |
|---|---|---|---|---|---|
| Presence | `presence` | `binary_sensor` | — | `nodes[].node_inference.classification != "absent"` | always |
| Person count | `person_count` | `sensor` | persons | `persons[]` length, else `estimated_persons` (room-level, same on every node) | always |
| Motion level | `motion_level` | `sensor` | % | node classification: `present_moving` = 100, `present_still`/`absent` = 0 | always |
| Presence score | `presence_score` | `sensor` | % | node classification confidence × 100 while present, else 0 | always |
| Motion energy | `motion_energy` | `sensor` | (dimensionless) | `node_features[].features.motion_band_power`, else the room `features.motion_band_power` | a band-power value was seen in the last 30 s |
| Signal strength | `rssi` | `sensor` | dBm | `nodes[].rssi_dbm` | an RSSI was seen in the last 30 s |
| Link score | `link_score` | `sensor` (Diagnostic) | (0–100) | `node_features[].link_score`, from the node's last empty-room calibration | the node has been calibrated |
| Heart rate | `heart_rate` | `sensor` | bpm | `vital_signs.heart_rate_bpm` (room-level) | only with `--mqtt-publish-heart-rate`; then a published estimate in the last 30 s |
| Breathing rate | `breathing_rate` | `sensor` | bpm | `vital_signs.breathing_rate_bpm` (room-level) | a published estimate in the last 30 s |
| Fall detected | `fall` | `event` | — | rising edge of the node's `edge_vitals.fall_detected` | only with `--mqtt-publish-fall`; then the node sent `edge_vitals` in the last 30 s |

**Link score** is a diagnostic: it rates how well a node's link can sense (signal-to-noise, frame rate, frame loss and empty-room noise), not what it senses. Home Assistant lists it in the device's Diagnostic section. It stays unavailable until you run the empty-room calibration for that node (`POST /api/v1/calibration/motion/start`, plan item 1.1), and it is published in privacy mode too, because it describes the link rather than a person. Its weights are SYNTHETIC-tuned until the real-home study measures them.

The server publishes heart and breathing rate only after explicit calibration, with exactly one occupant and a passing quality gate. Until then both entities stay unavailable. Heart rate and breathing rate are **biometric**: `--privacy-mode` removes them from discovery and state (see [Privacy](#privacy)).

Heart rate is **not announced by default**. Heart rate from single-antenna ESP32 CSI has not been validated, and the server's SYNTHETIC scenario harness shows errors at chance level. Pass `--mqtt-publish-heart-rate` (or set `RUVIEW_MQTT_PUBLISH_HEART_RATE=1`) to announce it, along with `possible_distress`, which is derived from it. Do not use either for health or safety decisions.

Fall detection is **not announced by default** either. The firmware's phase-acceleration fall detector has not been validated. A detection can also be cleared before any vitals packet carries it. The [fall study protocol](../validation/fall-study-protocol.md) (plan item 2.6) measures both. Pass `--mqtt-publish-fall` (or set `RUVIEW_MQTT_PUBLISH_FALL=1`) to announce `fall`, along with `fall_risk_elevated`, which counts recent falls. Do not rely on either to detect a fall.

### Semantic automation primitives (4 entities by default; possible distress and fall risk are opt-in)

Small finite-state machines run inside the server, one set per node, sampled once per second ([ADR-115 §3.12](../adr/ADR-115-home-assistant-integration.md#312-semantic-automation-primitives-ha-mind), P4.5). All of them are unavailable for the first 60 s after start (warmup). After that each publishes its current state, then on every change.

| HA entity | Slug | HA component | What it fires on | Available when |
|---|---|---|---|---|
| Room active | `room_active` | `binary_sensor` | presence + motion >10% within a 30 s window; off after 10 min idle | after warmup |
| No movement (safety) | `no_movement` | `binary_sensor` | presence + motion <1% for 30 min | after warmup |
| Elderly inactivity anomaly | `elderly_inactivity_anomaly` | `binary_sensor` | stillness > 2× the longest stillness seen since start (floor 30 min) | after warmup |
| Someone sleeping | `someone_sleeping` | `binary_sensor` | presence + motion <5% + BR ∈ [8,20] bpm for 5 min | after warmup, while breathing rate is available |
| Possible distress | `possible_distress` | `binary_sensor` | HR ≥ 1.5× resting baseline + motion >20% + no fall, for 60 s | only with `--mqtt-publish-heart-rate`; then after warmup, while heart rate is available |
| Fall risk elevated | `fall_risk_elevated` | `sensor` | 0–100 score: 10 per fall in 24 h + 50 × motion variance over 60 s | only with `--mqtt-publish-fall`; then after warmup, while the fall detector is available |

Per-node motion is a three-level classification, so the motion thresholds above effectively mean "moving" or "not moving". The precision and recall figures in [`semantic-primitives-metrics.md`](./semantic-primitives-metrics.md) are CLAIMED: the replay tooling they cite is not in the repository. No `reason` attribute is published yet; the explanation tags stay server-side.

### Not announced

These entities from ADR-115 §3.1 and §3.12 are not announced, because the sensing broadcast has nothing to drive them. Announcing them only produced entities stuck at "unknown" ([#2085](https://github.com/ruvnet/RuView/issues/2085)).

| Slug | Why not |
|---|---|
| `zone_occupancy`, `bathroom_occupied`, `bed_exit`, `multi_room_transition` | the broadcast carries no zones, and the server loads no zone-tag map |
| `meeting_in_progress` | needs a 1–20 % motion level; per-node motion is three-level |
| `pose` | `pose_keypoints` is never populated on the broadcast, and the `persons[].keypoints` skeletons are synthesized. `--mqtt-publish-pose` is accepted but logs a warning and announces nothing |

### Publish rates and retention

| Entity kind | When it publishes | QoS / retain |
|---|---|---|
| `presence` and semantic `binary_sensor`s | on change, plus a heartbeat every 60 s if unchanged | 1 / retained |
| `person_count`, `motion_level`, `motion_energy`, `presence_score`, `fall_risk_elevated` | at most `--mqtt-rate-motion` / `--mqtt-rate-count` (default 1 Hz) | 0 / not retained |
| `heart_rate`, `breathing_rate` | at most `--mqtt-rate-vitals` (default 0.2 Hz) | 0 / not retained |
| `rssi`, `link_score` | at most `--mqtt-rate-rssi` (default 0.1 Hz) | 0 / not retained |
| `fall` | once per detected fall | 1 / not retained |
| availability | on every transition, and all topics every 30 s | 1 / retained |

Before [#2093](https://github.com/ruvnet/RuView/issues/2093), `presence` was published on every CSI frame (MEASURED 37.9 msg/s with one node, 1 msg per ~45 s after the fix; see [ADR-115 §11](../adr/ADR-115-home-assistant-integration.md#11-status-note-p45-semantic-states-on-the-live-publisher-2026-10-02)).

### Device identity

Each node's HA device id is `wifi_densepose_<client-id>-node<N>`, where `<N>` is the node id from the CSI frames. Without `--mqtt-client-id`, the server creates `wifi-densepose-<8 hex digits>` on first start and keeps it in `<data-dir>/mqtt_client_id`, so device ids survive restarts. Keep `--data-dir` on persistent storage (a Docker volume, for example). If the file cannot be written, the server logs a warning and falls back to a per-process id for that run. `--mqtt-client-id` overrides the persisted id. Use it to pin ids across reinstalls or to run two servers against one broker.

Releases before this change used `wifi-densepose-<pid>`, so every restart created a new set of devices. To remove the leftovers, publish an empty retained message to each stale `homeassistant/+/wifi_densepose_<old-id>…/+/config` topic, or delete the devices in Home Assistant.

### Matter device-type mapping

Per ADR-115 §3.11.1, the Matter Bridge exposes a subset on standard clusters so Apple Home / Google Home / Alexa / SmartThings can consume RuView without HA. Biometrics and pose stay MQTT-only — Matter has no clusters for HR / BR / pose keypoints yet.

| RuView | Matter cluster | Matter endpoint device type |
|---|---|---|
| Presence | `OccupancySensing` (0x0406) | `OccupancySensor` (0x0107) |
| Motion (above 10%) | (same endpoint, attribute on OccupancySensing) | (same) |
| Fall event | `Switch.MultiPressComplete` event | `GenericSwitch` (0x000F) |
| Person count | Vendor-extension attribute (0xFFF1_0001) | (same OccupancySensor endpoint) |
| Per-zone occupancy | one `OccupancySensor` endpoint per zone | per-zone |
| Sleeping / room-active / bathroom / etc | `OccupancySensing` (one endpoint per primitive) | per-primitive |
| Fall-risk-elevated event | `Switch.MultiPressComplete` event | `GenericSwitch` |
| HR / BR / pose | **not exposed** — MQTT only | — |

---

## Configuration

### CLI matrix

| Flag | Default | Purpose |
|---|---|---|
| `--mqtt` | off | Enable the HA-DISCO publisher |
| `--mqtt-host <HOST>` | `localhost` | Broker host |
| `--mqtt-port <PORT>` | 1883 (8883 with TLS) | Broker port |
| `--mqtt-username <U>` | — | Username for broker auth |
| `--mqtt-password-env <VAR>` | `MQTT_PASSWORD` | Env var holding the password |
| `--mqtt-client-id <ID>` | persisted `wifi-densepose-<hex>` in `<data-dir>/mqtt_client_id` | MQTT client ID; prefixes every HA device id |
| `--mqtt-prefix <PREFIX>` | `homeassistant` | Discovery topic prefix |
| `--mqtt-tls` | off | Encrypt connection |
| `--mqtt-ca-file <PATH>` | — | Pinned CA for TLS / mTLS |
| `--mqtt-client-cert <PATH>` | — | Client cert for mTLS |
| `--mqtt-client-key <PATH>` | — | Client key for mTLS |
| `--mqtt-refresh-secs <N>` | 600 | Discovery re-emit interval |
| `--mqtt-rate-vitals <HZ>` | 0.2 | HR / BR publish rate (Hz) |
| `--mqtt-rate-motion <HZ>` | 1.0 | Motion publish rate (Hz) |
| `--mqtt-rate-count <HZ>` | 1.0 | Person-count publish rate (Hz) |
| `--mqtt-rate-rssi <HZ>` | 0.1 | RSSI publish rate (Hz) |
| `--mqtt-publish-pose` | off | Accepted; no pose source exists, so it only logs a warning |
| `--mqtt-publish-heart-rate` | off (`RUVIEW_MQTT_PUBLISH_HEART_RATE`) | Announce `heart_rate` and `possible_distress`. Heart rate is not validated |
| `--mqtt-publish-fall` | off (`RUVIEW_MQTT_PUBLISH_FALL`) | Announce `fall` and `fall_risk_elevated`. The fall detector is not validated |
| `--mqtt-rate-pose <HZ>` | 1.0 | Unused while no pose entity is announced |
| `--privacy-mode` | off | Strip HR/BR/pose from MQTT, Matter, REST, WebSocket and recordings |
| `--data-dir <DIR>` | `data` | Holds `mqtt_client_id` (and other server state) |

The `--semantic`, `--semantic-thresholds-file`, `--semantic-zones-file` and `--no-semantic` flags from ADR-115 §3.12.5 are **not accepted by `sensing-server` yet**. The primitives always run with the defaults in `PrimitiveConfig`, and no zone map is loaded.

The Matter Bridge flags (`--matter`, `--matter-setup-file`, `--matter-reset`, `--matter-vendor-id`, `--matter-product-id`) are accepted. They start the experimental presence-only bridge from [ADR-431](../adr/ADR-431-matter-bridge-sdk-spike.md) only in a binary built with the `matter` feature; otherwise `--matter` logs a warning. The vendor and product ID flags accept only the test IDs `0xFFF1`/`0x8001`. See [Matter Bridge](../user-guide.md#matter-bridge-apple-home--google-home--alexa--smartthings) in the user guide.

### Zone tags and threshold overrides (not implemented)

ADR-115 §3.12.5 specifies a zone-tag file and a threshold-override file. Neither is read by `sensing-server` today, which is why the zone-based primitives are not announced.

---

## Privacy

When deploying in **healthcare**, **AAL (aging-in-place)**, or **commercial** settings, set `--privacy-mode`. This:

- **Strips** heart rate and breathing rate from every outbound MQTT publication and, in the same way, from REST responses, WebSocket frames and recordings (pose is never announced over MQTT; see [Not announced](#not-announced)). The signal field's breathing ring is not drawn either, so the field doesn't show whether a breathing rate was measured.
- **Suppresses discovery** for those entities entirely: Home Assistant never sees them, and no availability or state topic is published for them.
- **Keeps the semantic primitives enabled.** `someone_sleeping` and `possible_distress` (the latter only with `--mqtt-publish-heart-rate`) still use breathing and heart rate *inside the server*; only the ON/OFF state crosses the wire (ADR-115 §3.12.3). If that is too much for your deployment, drop those two entities in Home Assistant.

With `--privacy-mode`, 11 entities are announced per node by default: 12 with `--mqtt-publish-heart-rate`, 13 with `--mqtt-publish-fall` and 14 with both. Privacy mode reduces what leaves the server. It does not by itself make a deployment compliant with any regulation.

Always pair `--privacy-mode` with `--mqtt-tls` on non-localhost brokers.

---

## Alexa (through Home Assistant)

RuView's own Matter bridge has paired with an Echo in testing, but it's an experimental spike on test credentials ([ADR-431](../adr/ADR-431-matter-bridge-sdk-spike.md)). For everyday use, Alexa reaches RuView through Home Assistant. Alexa routines can start from a Home Assistant binary sensor only if it is shown to Alexa as a motion or contact sensor. Home Assistant does that for the `motion` and `presence` device classes, and RuView's `presence` entity uses `occupancy`. So add a motion-class sensor that follows RuView's presence.

**1. Add the sensor.** In `configuration.yaml`:

```yaml
template:
  - binary_sensor:
      - name: "Living room presence for Alexa"
        unique_id: ruview_living_room_presence_alexa
        device_class: motion
        # On while any node in the room reports presence. Use your own entity ids:
        # Settings → Devices & services → Entities, search for "presence".
        state: >
          {{ is_state('binary_sensor.<node 1 presence entity>', 'on')
             or is_state('binary_sensor.<node 2 presence entity>', 'on') }}
```

Restart Home Assistant, or reload template entities.

**2. Show it to Alexa.**
- **With Home Assistant Cloud:** expose the new sensor to Alexa in Home Assistant's voice-assistant settings, and leave state reporting on. Routines need Home Assistant to report changes to Alexa (proactive events).
- **With your own Alexa skill** ([`alexa.smart_home`](https://www.home-assistant.io/integrations/alexa.smart_home/)): include the sensor in the `filter`, and turn on "Send Alexa Events" in the skill.
- **Over Matter, with no subscription or skill:** if your Echo is a Matter controller (check Amazon's list of Matter-capable Echo devices), [Home-Assistant-Matter-Hub](https://riddix.github.io/home-assistant-matter-hub/) can publish the sensor to it over your local network. It is a community project (the RiDDiX fork; the original stopped in January 2026), not part of RuView or Home Assistant, and it has not been tested with RuView.
  - It maps a `motion` binary sensor to a Matter occupancy sensor (PIR type), so expose the sensor from step 1.
  - Its add-on runs only on Home Assistant OS. On a Windows PC that means Home Assistant OS in a virtual machine ([Home Assistant's Windows guide](https://www.home-assistant.io/installation/windows/): VirtualBox, or Hyper-V on Windows Pro with a bridged virtual switch). Docker and npm installs exist too and need host networking.
  - Matter needs IPv6 and mDNS working on your local network.
  - Commission the bridge from the Alexa app with the pairing code the add-on shows. Then step 3 works the same way.
  - Until RuView's own Matter bridge is shown to work with an Echo (ADR-431), this is the only tested-by-others route that needs neither Home Assistant Cloud nor an Alexa skill.

**3. Use it in a routine.** In the Alexa app, discover devices. The sensor appears as a motion sensor. Create a routine: **When this happens → Smart Home →** the sensor **→ Detects motion** (or **No motion** for when the room empties).

**What Alexa can and can't see.**
- Alexa gets presence only. Person count, motion level and the semantic states have no matching Alexa sensor type. Use them in Home Assistant automations instead.
- `--privacy-mode` doesn't change presence, so this works the same with it on.
- Pets can raise presence. How often isn't measured yet (plan item 3.2, real-home protocol `pets_alone`). A routine meant for people may also run for a pet.

---

## Three starter blueprints

Drop these YAML files into `<HA config>/blueprints/automation/ruvnet/` and import them from the HA UI (Settings → Automations → Blueprints → Import).

### 1. Notify on possible distress

```yaml
blueprint:
  name: RuView — notify on possible distress
  description: >
    Send a push notification when RuView detects sustained elevated heart
    rate + agitated motion (possible distress).
  domain: automation
  input:
    distress_entity:
      name: Possible distress entity
      selector: { entity: { domain: binary_sensor } }
    notify_target:
      name: Notify target (e.g. notify.mobile_app_pixel)
      selector: { text: {} }

trigger:
  - platform: state
    entity_id: !input distress_entity
    to: "on"

action:
  - service: !input notify_target
    data:
      title: "Possible distress detected"
      message: >
        RuView flagged sustained elevated heart rate + agitated motion.
```

### 2. Dim hallway when someone is sleeping

```yaml
blueprint:
  name: RuView — dim hallway when someone sleeping
  description: >
    Drop hallway lights to 10 % brightness when anyone in the bedroom is
    in the someone-sleeping state, so a midnight bathroom trip doesn't
    require full lights.
  domain: automation
  input:
    sleeping_entity:
      name: Someone sleeping entity
      selector: { entity: { domain: binary_sensor } }
    hallway_light:
      name: Hallway light
      selector: { entity: { domain: light } }

trigger:
  - platform: state
    entity_id: !input sleeping_entity
    to: "on"
  - platform: state
    entity_id: !input sleeping_entity
    to: "off"

action:
  - choose:
      - conditions:
          - condition: state
            entity_id: !input sleeping_entity
            state: "on"
        sequence:
          - service: light.turn_on
            target: { entity_id: !input hallway_light }
            data: { brightness_pct: 10 }
    default:
      - service: light.turn_off
        target: { entity_id: !input hallway_light }
```

### 3. Wake-up routine on bed exit

> `bed_exit` is not published by `sensing-server` today (it needs a bed-zone map; see [Not announced](#not-announced)). This blueprint will not fire until that lands.

```yaml
blueprint:
  name: RuView — wake-up routine on bed exit
  description: >
    When bed_exit fires between 05:00 and 09:00, ramp up bedroom lights
    over 10 minutes, start the coffee maker, and disarm the home alarm.
  domain: automation
  input:
    bed_exit_event:
      name: Bed exit event entity
      selector: { entity: { domain: event } }
    bedroom_light:
      name: Bedroom light
      selector: { entity: { domain: light } }
    coffee_maker:
      name: Coffee maker switch
      selector: { entity: { domain: switch } }

trigger:
  - platform: state
    entity_id: !input bed_exit_event

condition:
  - condition: time
    after: "05:00:00"
    before: "09:00:00"

action:
  - service: light.turn_on
    target: { entity_id: !input bedroom_light }
    data:
      brightness_pct: 100
      transition: 600   # 10 min ramp
  - service: switch.turn_on
    target: { entity_id: !input coffee_maker }
  - service: alarm_control_panel.alarm_disarm
    target: { entity_id: alarm_control_panel.home }
```

---

## Lovelace dashboard examples

### Single-room overview card

```yaml
type: vertical-stack
title: Bedroom
cards:
  - type: glance
    entities:
      - entity: binary_sensor.ruview_bedroom_presence
      - entity: sensor.ruview_bedroom_heart_rate
      - entity: sensor.ruview_bedroom_breathing_rate
      - entity: sensor.ruview_bedroom_motion_level
  - type: entities
    entities:
      - entity: binary_sensor.ruview_bedroom_someone_sleeping
      - entity: binary_sensor.ruview_bedroom_room_active
      - entity: binary_sensor.ruview_bedroom_no_movement
      - entity: sensor.ruview_bedroom_fall_risk_elevated  # needs --mqtt-publish-fall
```

### Multi-node grid

```yaml
type: grid
columns: 2
cards:
  - type: tile
    entity: binary_sensor.ruview_bedroom_presence
    name: Bedroom
  - type: tile
    entity: binary_sensor.ruview_living_presence
    name: Living
  - type: tile
    entity: binary_sensor.ruview_kitchen_presence
    name: Kitchen
  - type: tile
    entity: binary_sensor.ruview_bedroom_room_active
    name: Bedroom active
```

---

## Advanced brokers

Mosquitto is the recommended default. The integration also works with:

- **EMQX** (https://www.emqx.io/) — clustering, MQTT 5.0, dashboard UI. Good for ≥10 RuView nodes.
- **VerneMQ** (https://vernemq.com/) — Erlang-based, multi-protocol bridges (AMQP, WebSocket).
- **HiveMQ Edge** (https://www.hivemq.com/edge/) — managed cloud relay if you need off-LAN access.

All three accept the same HA discovery topics RuView publishes. Performance and discovery semantics are identical.

---

## Troubleshooting

### No entities appear in HA

1. Subscribe to the discovery topic with `mosquitto_sub`:
   ```bash
   mosquitto_sub -h <broker> -t 'homeassistant/#' -v | head -50
   ```
   You should see one `config` topic per entity per node, with a JSON payload.
2. If `mosquitto_sub` shows nothing, RuView is not reaching the broker. Check `--mqtt-host`, network reachability, and credentials.
3. If `mosquitto_sub` shows configs but HA shows no devices, HA's MQTT integration may not be pointed at the same broker. Verify under Settings → Devices & Services → MQTT.

### Entities appear but state never updates

1. Check that `sensing-server` is actually receiving CSI frames (`tail -f` the server log, look for `[ws]` / `[edge_vitals]` lines).
2. Verify the broadcast channel is alive by hitting `/ws/sensing` with `wscat`:
   ```bash
   wscat -c ws://localhost:8765/ws/sensing
   ```
3. Confirm rate limits aren't dropping everything: `--mqtt-rate-vitals 1.0` for diagnosis (default 0.2 Hz = every 5 s).
4. Unchanged binary states (presence, the semantic primitives) publish once per change and then every 60 s. A flat line in HA history is expected while nothing changes.

### Entity shows "unavailable"

The server has no source for it right now: heart and breathing rate need explicit calibration and a single occupant, `fall` needs a node that sends `edge_vitals`, and the semantic primitives wait 60 s after start (`someone_sleeping` and `possible_distress` also need breathing or heart rate). Check the availability topic with `mosquitto_sub -t 'homeassistant/+/+/<slug>/availability' -v`.

### Duplicate devices after a restart

Older releases derived device ids from the process id. See [Device identity](#device-identity) for how to remove the stale devices; the current default id is persisted in `--data-dir`.

### "Plaintext MQTT on non-localhost broker" WARN

Per [ADR-115 §3.9](../adr/ADR-115-home-assistant-integration.md#39-tls--auth), v0.7.0 warns and continues; v0.8.0 will hard-fail. Either:

- Add `--mqtt-tls` and supply a CA if your broker uses a self-signed cert, or
- Move the broker to `localhost` (e.g. run Mosquitto inside the same host as `sensing-server`).

### Matter pairing fails

The bridge is an experimental spike ([ADR-431](../adr/ADR-431-matter-bridge-sdk-spike.md)) and has only been paired with an Echo Show so far, so treat this list as a starting point.

1. Check the log for `Matter bridge stopped`. If it says `Address family not supported by protocol`, the host has no IPv6, which Matter needs.
2. Check the setup code: the log prints `PairingCode` and `SetupQRCode` on start while nothing is paired, and `--matter-setup-file` writes both to a file. After the first pairing, add more controllers by sharing from the first one.
3. Make sure the host running `sensing-server` is on the same network segment as the controller, with IPv6 and mDNS (UDP 5353) passing between them. Nothing else on the host may hold UDP 5353 or 5540.
4. If the controller complains about an uncertified or test device, that's expected: the bridge uses the CSA test vendor ID `0xFFF1` and test credentials (see [ADR §9.9](../adr/ADR-115-home-assistant-integration.md#9b-matter-path-p7p10)). Choose to add it anyway if the controller offers that.
5. For Alexa, the Echo and the Alexa app must both be signed in to the same Amazon developer account. Otherwise the app won't pair a test-vendor-ID device.

---

## Applications — what people actually do with this

The 16 entities per node with both opt-in flags (10 raw signals and 6 semantic states, see the [Entity reference](#entity-reference)) slot into Home Assistant like any other sensor. Some uses below rely on entities that are not announced yet (zones, bathroom, bed exit, meeting); those wait on a zone source or a finer motion level. The list below groups real-world uses so you can pick the ones that match your space.

### Personal & home

| Use case | Which entities | What HA does with it |
|---|---|---|
| **"Goodnight" routine** | `someone_sleeping` | Dim hallway lights to 5%, lock doors, drop thermostat 2 °C, mute notifications. Blueprint `02-dim-hallway-when-sleeping.yaml`. |
| **"Wake up" routine** | `bed_exit` | When you get out of bed in the morning, turn on the bathroom heater, raise blinds, start the coffee. Blueprint `03-wake-routine-on-bed-exit.yaml`. |
| **Meeting / focus mode** | `meeting_in_progress` | Multi-person presence in the office for >5 min → set a "Do Not Disturb" status, dim overhead lights, pause vacuum schedule. Blueprint `05-meeting-lights-presence-mode.yaml`. |
| **Bathroom fan automation** | `bathroom_occupied` | Turn the exhaust fan on while a bathroom is occupied; turn it off 5 min after you leave. Blueprint `06-bathroom-fan-while-occupied.yaml`. |
| **Occupancy with companion sensors** | `presence`, plus an mmWave sensor and BLE room presence you already have in HA | One "room occupied" helper: Wi-Fi catches walk-ins, mmWave holds people sitting still, BLE confirms a known phone or tag. The fusion runs in HA; RuView never receives the mmWave or BLE data. Blueprint `09-companion-fusion-occupancy.yaml`. |
| **Forgotten kitchen / iron** | `presence` per room | "Stove on, kitchen empty for 10 min" → push notification + optional smart-plug cut-off. |
| **Pet-only at home** | `n_persons == 0` for hours but `motion > 0` | Distinguish dog moving around from human presence — don't trigger empty-home automations during the day. |
| **Sleep quality tracking** | `breathing_rate_bpm`, `heart_rate_bpm` (privacy off) | Push nightly averages to HA Statistics, graph in Grafana. No watch, no app. |
| **Toddler bed safety** | `no_movement` in a child's room overnight | Alert parents if breathing-rate signal drops out unexpectedly. |
| **Pre-arrival lighting** | `multi_room_transition` | When you walk from the entry hall toward the living room, anticipate the route and pre-warm those lights. |

### Healthcare & assisted living (AAL)

| Use case | Which entities | Why this works |
|---|---|---|
| **Fall detection + escalation** | `fall_detected` | Needs `--mqtt-publish-fall`; not validated. Phase-acceleration spike + 3-frame debounce. Trigger a Lovelace alert, then escalate to a phone call if the person stays still for >2 min. Blueprint `07-fall-risk-escalation.yaml`. |
| **Elderly inactivity anomaly** | `elderly_inactivity_anomaly` | Learns a person's normal day-pattern and flags deviations (e.g. usually up by 9 am, hasn't moved by 11 am). Blueprint `04-alert-elderly-inactivity-anomaly.yaml`. |
| **Privacy-mode care monitoring** | `possible_distress` + `no_movement` + `someone_sleeping` | Run with `--privacy-mode` — heart rate and breathing values are stripped at the wire, but the *inferred states* keep working. Care staff sees "Distress detected" without ever seeing the underlying biometric numbers. The architectural win that makes RuView legally deployable in care homes. |
| **Sleep apnea screening** | `breathing_rate_bpm` + `breathing_confidence` | Track per-night BPM histograms; flag dips that correlate with apnea events. |
| **Post-surgery recovery monitoring** | `no_movement` + `bed_exit` + `breathing_rate_bpm` | Hospital-discharge patient at home; rule: "no bed exits in 12 h" triggers a check-in call. |
| **Dementia wandering detection** | `multi_room_transition` + nighttime gate | Multi-room transitions between 23:00 and 06:00 alert a caregiver — without GPS tags or wearables the person may refuse to wear. |
| **Bathroom occupancy timeout** | `bathroom_occupied` for >30 min | Possible fall or medical incident; push to caregiver. |

### Security & safety

| Use case | Which entities | What HA does with it |
|---|---|---|
| **Auto-arm when no one's home** | `presence` across all nodes for >10 min | Switch HA alarm panel to "armed_away" — replaces door-sensor + key-fob combos. Blueprint `08-auto-arm-security-when-not-active.yaml`. |
| **Intrusion detection (presence without entry)** | `presence` true while no door/window sensor opened | Real signal of someone inside who shouldn't be. RF-based, can't be defeated by covering a camera. |
| **Through-wall presence verification** | `presence` per room, even with doors closed | Confirms HA "someone is home" estimate without requiring per-room PIR sensors. |
| **Hostage / silent-distress mode** | `possible_distress` (motion + elevated HR) | If you've published HR + privacy is off, abnormal motion-plus-physiology can trigger a silent alarm. |
| **Garage / shed monitoring** | `presence` in outbuildings | Wi-Fi reaches places PIR doesn't (metal shed walls block IR but pass through Wi-Fi). |
| **Camera-free child safety zone** | `presence` near pool / stairs / fireplace | Push alert if a known child-room sensor sees presence in restricted zone — no cameras, no privacy concerns. |

### Commercial buildings & retail

| Use case | Which entities | What it enables |
|---|---|---|
| **Real-time office occupancy** | `n_persons`, `presence`, `room_active` | Live dashboard of how full each meeting room is — no cameras, no badges. Better than door-counters because people are detected mid-meeting, not just on entry. |
| **HVAC demand-controlled ventilation** | `n_persons` | Adjust ventilation per room based on people present — saves 20-30% on cooling/heating in shared offices. |
| **Meeting room booking truth** | `meeting_in_progress` vs calendar | "Meeting booked, but no one's there" → auto-release the room. |
| **Retail dwell time + heat-mapping** | `presence` + `motion` over time | Where do customers linger? Which aisles are empty? Anonymous (no faces), through-clothing, works in low light. |
| **Queue length estimation** | `n_persons` near a checkout | Trigger "open another register" automation. |
| **Cleaning verification** | `no_movement` in a room for >X min after hours | Confirms cleaning crew has finished the room without requiring badges. |
| **Lone-worker safety (warehouses, labs)** | `no_movement` + `possible_distress` | OSHA-compatible solo-worker monitoring without wearables. |

### Industrial & infrastructure

| Use case | Which entities | What it enables |
|---|---|---|
| **Manned-station occupancy** | `presence` | Control rooms / lab benches — confirm operator presence without log-in friction. |
| **Restricted-zone intrusion** | `presence` + `multi_room_transition` | Server room / clean room / pharmaceutical lab — RF passes through doors better than IR. |
| **Equipment-room ventilation** | `presence` in a UPS / battery room | Turn on exhaust fans when a technician enters. |
| **Hazardous-area worker tracking** | `presence` + `no_movement` | Confirm workers in an electrical or chemical area are still moving (not collapsed). |
| **Construction-site after-hours** | `presence` + scheduled gate | Detect anyone on-site after 18:00 → site supervisor alert. |
| **Maritime / offshore quarters** | `breathing_rate` overnight | Confirm bunk occupants are alive without wearables that often get removed during sleep. |

### Education & public spaces

| Use case | Which entities | What it enables |
|---|---|---|
| **Classroom occupancy** | `n_persons`, `room_active` | HVAC and lighting per actual headcount — saves energy in classrooms used 40% of the day. |
| **Library / study room availability** | `presence` + `n_persons` | Live "rooms available" page without webcams. |
| **Lecture hall attendance** | `n_persons` time-series | No card-swipe required — RF presence is robust to phones-in-pockets. |
| **Restroom occupancy signage** | `bathroom_occupied` per stall | Privacy-friendly "in use / available" indicators. |
| **Gym / pool capacity** | `n_persons` | Live capacity counter for compliance with limits — no turnstiles needed. |
| **Public-transport waiting areas** | `n_persons` + `room_active` | Real-time platform crowd density for transit operator dashboards. |

### Energy & sustainability

| Use case | Which entities | What it enables |
|---|---|---|
| **Per-room lighting auto-off** | `presence` per node | The room-level version of motion-PIR — works through walls, no false-off when sitting still reading. |
| **Smart-thermostat zoning** | `room_active`, `n_persons` | Only heat / cool occupied rooms — substantial savings in homes >150 m². |
| **Vampire-load cut-off** | `presence` for whole house | When no one is home, smart plugs cut TV / chargers / standby loads. |
| **Solar / battery dispatch tuning** | `n_persons`, `motion_energy` | Predict next-hour load based on activity, dispatch battery accordingly. |
| **Cold-chain refrigeration alerts** | `presence` + `bathroom_occupied` confusion | Trigger door-checks when an unexpected person spends >10 min near a walk-in freezer. |

### Research, prototyping & developer use

| Use case | Which entities | What it enables |
|---|---|---|
| **Behavioral studies** | Full snapshot stream | Anonymous behavioral data — count, motion, vitals — without IRB-blocking cameras. |
| **HCI experiments** | `multi_room_transition` + `presence` | Path-following studies in living labs. |
| **Healthcare datasets** | `breathing_rate_bpm` time-series | Generate breathing-rate corpora for ML training without consent forms for facial data. |
| **Custom RuView Cogs** | Raw CSI feed + the WebSocket sync field | Bring your own model, consume the firmware-side mesh-aligned timestamps for multistatic fusion. |

### Combining entities — recipe patterns

A few patterns appear over and over; if you understand these you can build most of the above yourself:

1. **"Negative + duration" trip wires** — `no_movement` for N minutes AND time-of-day window → most healthcare and pet/child safety automations.
2. **"Two states agree" guards** — `presence == false` AND security panel disarmed AND no door sensor open → strong "house is empty" signal.
3. **"Threshold + cooldown"** — `presence_score > 0.7` for 30 s before triggering (smooths over flicker), then a 5 min cooldown before re-arming (prevents oscillation).
4. **"Calendar vs reality"** — pair an HA calendar event with `n_persons` → meeting-room auto-release, classroom unused-period detection.
5. **"Privacy-mode + semantic-only"** — run `--privacy-mode`, expose only the semantic primitives to HA, keep biometrics on-device. The right default for any deployment with non-tenant occupants.

### What about regulated environments?

With `--privacy-mode`, heart rate and breathing rate never reach the broker; their entities are not even announced. The semantic states still reach Home Assistant, and two of them (`someone_sleeping`, `possible_distress`) are derived from those vitals inside the server, so their ON/OFF values are themselves health-related information.

Privacy mode narrows what crosses the MQTT wire. It is not a compliance certification, and RuView makes no HIPAA, GDPR or CCPA compliance claim. Whether a deployment meets a regulation depends on the whole system: broker access control and TLS, Home Assistant's recorder retention, who can see the dashboards, consent, and local law. Assess that with whoever is responsible for compliance in your setting.

## References

- [ADR-115](../adr/ADR-115-home-assistant-integration.md) — full design rationale
- [`semantic-primitives-metrics.md`](./semantic-primitives-metrics.md) — per-primitive precision/recall
- Home Assistant MQTT integration: https://www.home-assistant.io/integrations/mqtt/
- Mosquitto add-on: https://github.com/home-assistant/addons/tree/master/mosquitto
- HACS follow-on (planned): https://github.com/ruvnet/hass-wifi-densepose
- Matter spec: https://csa-iot.org/all-solutions/matter/
