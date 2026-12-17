# SENTRY 2.0 | Operator and jury guide

**RMK Engineering College · Road Safety Hackathon 2027, IIT Madras**

Amaresh · Nitesh · Aravind · Midhun

## Start in under a minute

1. Open **SENTRY_Command_Centre.html** directly in Chrome or Edge. The file includes the interface, SVG artwork, charts and simulation. No installation, server or internet is required for the demonstration.
2. Look for the amber **SIMULATED DATA** badge. A fresh browser profile opens with five illustrative sites, synthetic history and one open car detection at Kolli Hills. If the last saved mode was live, choose **Jury demo → Open simulation** to disconnect the viewer and switch datasets.
3. Select **Jury demo → Start automatic demo**. Use **1×** for the two-minute presentation or **2×** for a one-minute rehearsal. Pause, step backward or forward, restart, or enter full screen. Leaving this page pauses playback.
4. For a manual demonstration, choose **Reset demo → Start with empty history**. Tap **Car** at A. Point out B’s LCD, LED and buzzer indicators. Add **Truck** at B. Exit A first and observe that A still warns about B’s truck. Exit B. Try **High humidity**, **Communication failure**, **Restore communication**, **Internet outage** and **Restore internet**. Use the power controls separately.
5. **Reset demo → Reload sample history** replaces simulation events, alerts and operator notes for all five sites. It preserves laboratory records, photos, costs and live records. Automatic playback resets scenario states between stages and adds simulated records. Avoid starting it in the middle of a manual sequence you want to preserve.

## What to show the jury

| Time at 1× | Demonstration and talking point |
|---|---|
| 0–24 s | Introduce the blind bend. Show two ESP32s exchanging local heartbeats. |
| 24–48 s | Identify a car from A and a truck from B. Point to the opposite warning output each time. |
| 48–72 s | Show a generic untagged warning and overlapping detections. An overlap is an advisory, not evidence of a collision. |
| 72–96 s | Explain the humidity threshold and demonstrate local link failure. Humidity cannot establish fog or visibility distance. |
| 96–120 s | Show stale monitoring while the local link can continue, then recovery. Close with “A blind curve should never mean a blind decision.” |

Afterward, open **Testing & Validation** for actual laboratory results and **Project Information** for architecture, evidence, costs, photographs and the deployment roadmap. Never describe sample data or illustrative pilots as measurements or installations.

## Operator reference

- **Command Centre** combines network totals with the selected curve’s twin, LCDs and recent events. Change the curve in the top bar. The schematic shows events, without continuous vehicle tracking. A quiet display cannot establish safe passage.
- **Live Monitoring** shows both endpoints, last messages, output states, packet statistics when supplied and the event timeline. The twin’s zoom and full-screen controls are local viewing controls.
- **Road Network** has a searchable offline schematic. Street map optionally loads Leaflet 1.9.4 and [OpenStreetMap](https://www.openstreetmap.org/copyright) tiles over the internet. Browser or network restrictions may prevent loading. Pins are approximate proposed sites.
- **Traffic Analytics** filters 12 views by period, curve, node, vehicle class, method and event type. Focus or hover over chart marks for values. Totals count detection events. Filters can exclude warnings or health messages that lack the selected field. Calendar days with no records are omitted from day series.
- **Alerts & Events** supports search, severity and status filters, acknowledgement, notes and exports. Acknowledging a record never changes roadside outputs. **Device Management** provides a per-device drawer, service log and maintenance reminders.
- **Environmental Monitoring** uses Node A’s DHT22 as the reference. Adjusting the advisory threshold in Settings changes dashboard behavior only. **Predictive Insights** uses transparent historical counts, with no trained prediction model.
- **Testing & Validation** tracks 15 scenarios, manual metrics and a configurable target of at least 50 trials. Enter cumulative totals per scenario. Successful trials divided by completed trials gives the success ratio. Trials, ranges, costs and photographs must come from the team.
- **Project Information** contains editable national statistics and an INR bill of materials. The initial 2023 values come from [MoRTH, Road Accidents in India 2023, Table 3.5](https://morth.gov.in/sites/default/files/Road-Accident-in-India-2023-Publications.pdf#page=65). The daily figure rounds 22,263 ÷ 365. The category covers curved roads nationally. The 2024 and 2025 entries await verification. The verification checkbox records the operator’s review.
- **Reports** has nine report types, CSV, JSON, and **Print / Save as PDF**. Select a period containing the desired records. The preview limits long tables to 100 rows. Export and printing include the full matching selection. Laboratory and cost records are project-wide.
- **System Settings** stores non-secret preferences, retention, notification filters, curve, event time zone and transport. The header clock stays in IST. Ctrl+K opens quick search. Escape dismisses dialogs.
- Browser storage is local to this browser profile and file location. Export before moving the file, clearing site data or reducing retention. Roughly 5,000 recent events and 300 notes per mode are kept, with limited extra space for open alerts. Frequent heartbeats shorten the available history. Use server storage for durable history. Link uptime samples observed connected time across curves, excluding unknown, stale and suspended intervals. It cannot establish whole-day field uptime. Device availability charts show the fraction of reporting samples marked online.

## Physical prototype and integration gap

The original bench files were identical, including **MY_NODE = 0** in the preprocessor definition. The sanitized GitHub sketches already separate the two roles. Keep **#define MY_NODE 0** on A and use **#define MY_NODE 1** in a separate B build. No source sketches were modified or flashed. Node A reads the DHT22. The code exchanges ESP-NOW packets every two seconds and checks a seven-second timeout. It uses MFRC522 tags, triple sends with duplicate suppression, and timed warning patterns for car, bike, truck and unknown tags.

The sketches currently have no JSON dashboard publisher. A serial debug log contains tag IDs and is unsuitable as a dashboard feed. A separate gateway or instrumented build must emit the telemetry below. Do not forward raw tag IDs, license plates, credentials or secrets. The dashboard never sends warning-control commands.

**Local path**

RFID → ESP32 A ↔ ESP-NOW ↔ ESP32 B → LCD, LED, buzzer, with reverse-direction operation.

**Monitoring path**

Read-only events from each board → gateway → Wi-Fi or 4G → authenticated ingestion and database → WebSocket, MQTT over WebSocket or HTTPS → dashboard.

Use matching Wi-Fi channels for the ESP-NOW peers. Consider a separate wired serial gateway if joining an access point changes the radio channel or disrupts local warnings. See [Espressif’s ESP-NOW reference](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/network/esp_now.html). Collect actual receiver output telemetry to verify delivery. A send attempt alone cannot establish that an LCD displayed a message.

The demo holds warnings until matching exits and can show SYSTEM OFFLINE. The sketches instead use timed alerts, LINK LOST, and UNKNOWN TAG for unregistered RFID. The dashboard can mirror a reported firmware string even when its wording is stronger than the evidence. Review the prototype’s ROAD CLEAR and FOG-REDUCE SPEED wording before field use. Confirmed visibility, continuous tracking, real radar and reliable exits require additional sensing or integration. Bus and emergency classes need validated mappings. Outdoor use also requires weatherproofing, power resilience, readable signs, range tests, authorized field trials and human-factors review.

## Connect live telemetry

1. Use **System Settings → Operating mode → Live hardware**. Select a transport, enter the matching endpoint, set timeouts and select **Save & apply settings**. Only use endpoints you control. A disconnected live session stays in live mode. Check the adapter status and rejected-frame count.
2. **WebSocket** is the simplest option. Supply a WSS service that pushes JSON text objects or arrays. For an isolated development gateway, a loopback address such as `ws://127.0.0.1:8765` is supported.
3. **MQTT over WebSocket** requires a broker exposing a WSS listener and the mqtt subprotocol. The embedded client uses MQTT 3.1.1, a clean session and QoS 0, subscribing to `sentry/#` by default. The prefix is editable. For production, place a secure, read-only access layer in front of the broker. Plain TCP MQTT is unsupported.
4. **HTTPS polling** requires an endpoint returning one event or an array, with browser origin access configured appropriately. Use ordered responses of at most 1,000 events and 1 MiB per payload. Plain HTTP and WS are limited to loopback development. For production, serve the HTML via HTTPS with a trusted backend and appropriate access controls. The local file provides no production authentication. The URL fields exclude embedded credentials, query strings and fragments.

### JSON v1 examples

Use current, timezone-qualified timestamps and globally unique event IDs for each actual message. These example dates are illustrative and must be replaced during testing.

```json
[
  {"schema_version":1,"event_id":"D101","curve_id":"SNT-001","node_id":"NODE-A","event_type":"vehicle_detected","vehicle_type":"car","detection_method":"RFID","direction":"A_TO_B","timestamp":"2026-12-17T09:30:00+05:30"},
  {"schema_version":1,"event_id":"W101","curve_id":"SNT-001","node_id":"NODE-B","event_type":"warning_activated","vehicle_type":"car","warning_active":true,"lcd_message":"CAR AHEAD","led_active":true,"buzzer_active":true,"timestamp":"2026-12-17T09:30:00.042+05:30"},
  {"schema_version":1,"event_id":"H102","curve_id":"SNT-001","node_id":"NODE-A","event_type":"heartbeat","node_status":"online","communication_status":"connected","peer_age_ms":500,"temperature":28.5,"humidity":78,"timestamp":"2026-12-17T09:30:02+05:30"},
  {"schema_version":1,"event_id":"X101","curve_id":"SNT-001","node_id":"NODE-A","event_type":"vehicle_exit","detection_id":"D101","timestamp":"2026-12-17T09:30:03+05:30"},
  {"schema_version":1,"event_id":"W102","curve_id":"SNT-001","node_id":"NODE-B","event_type":"warning_cleared","warning_active":false,"led_active":false,"buzzer_active":false,"lcd_message":"NO VEHICLE DETECTED","timestamp":"2026-12-17T09:30:04+05:30"}
]
```

- Every event requires schema_version 1, event_id, curve_id SNT-001 through SNT-005, node_id NODE-A or NODE-B, event_type and ISO timestamp with zone. Use a synchronized clock. The adapter rejects timestamps more than five seconds ahead, outside retention, or older than the last event for that node. Duplicate IDs are checked within retained history.
- Supported types include the five above plus `communication_lost`, `communication_restored`, `environmental_update`, `node_offline`, `node_online` and `sensor_fault`. Use `sensor_ok: true` after recovery. Report peer status on every heartbeat. Use `peer_age_ms` for actual peer heartbeat age. Missing dashboard updates alone cause stale telemetry. Confirm node power loss separately.
- RFID detection requires a class from car, motorcycle, truck, bus, emergency or unknown. Radar and Motion detections remain unknown. For exits, send the original detecting node and detection_id. Without it the oldest matching open detection is used. Without reliable exits, overlap indications can persist. A live exit never synthesizes a physical warning clearance.
- Optional measurements include temperature in °C, humidity in percent, rssi in dBm, latency_ms, uptime_s, packets_sent, packets_delivered, battery_v, firmware_version, power_source, sensor_status and outgoing_warning. Omit missing measurements. Publish current LCD, LED, buzzer and warning states periodically. Only send measured latency. Use a new ID per event and strip any repeated radio copies at the gateway.


## Acceptance checks • 17 December 2026

Performed in disposable headless browser profiles against the local HTML file. Test entries did not populate the delivered laboratory records.

| Area | Result |
|---|---|
| Chrome offline navigation and layout | Opened all 12 pages and Jury Demo at 320, 390, 820, 1100 and 1440 px. Checked horizontal page overflow, missing SVG paths and undefined text. Inspected desktop, mobile and light-theme screenshots. |
| Simulation | Exercised all six vehicle classes from both ends, incoming LCD, LED and buzzer state, matched exits, multiple open detections, simultaneous approach, local communication failure and restoration, node B power loss and recovery, humidity and internet loss and recovery. |
| Walkthrough | Exercised pause, previous and next. Automatic playback finished in about 120.9 seconds at 1× and also completed at 4×. Local communication and monitoring were restored at the end. |
| Controls and records | Exercised zoom, full screen, mobile navigation, keyboard search and map selection, acknowledgement without clearing warnings, maintenance notes, photo upload and removal, threshold changes, theme and reload persistence. Checked 8 / 10 trials = 80% and two units at ₹499 = ₹998 in isolated test data. |
| Analytics and downloads | Checked combined period, curve, node, class, method and type filters, event and device searches, all nine CSV and nine JSON downloads, print action and browser PDF generation. Downloads were checked for metadata and JSON parsing. |
| Edge gateway checks | Local WebSocket, HTTP polling and MQTT 3.1.1 over WebSocket using test servers. Checked duplicate, malformed, invalid and out-of-order rejection, escaping of LCD text, reconnection, peer timeout, stale monitoring and dataset separation. No unexpected browser runtime errors in the passing runs. |
| Adapter checks | Chrome accepted all 11 supported event types and a separate batch of 1,000 heartbeat fixtures. This is a functional check, without a sustained throughput claim. |

**Still unverified** — Physical ESP32 transmission and actuation, field reliability, actual response times and range, real radar and exit sensing, full production broker compatibility and TLS, authentication, long-duration load, online street tiles, every possible control combination, physical phones, projector equipment and printed paper. The laboratory table remains pending until the team supplies measured evidence.
