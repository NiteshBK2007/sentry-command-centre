# SENTRY 2.0 · Command Centre

**[Open the dashboard](https://niteshbk2007.github.io/sentry-command-centre/)** · [Operator and jury guide](SENTRY_Guide.md)

A browser-based demonstration of two ESP32 roadside nodes exchanging warnings around a blind bend. Built for the Road Safety Hackathon 2027 at IIT Madras by Amaresh, Nitesh, Aravind and Midhun of RMK Engineering College.

## Run the demonstration

1. Follow the dashboard link, or download and open [SENTRY_Command_Centre.html](SENTRY_Command_Centre.html) in a modern browser.
2. Confirm the **SIMULATED DATA** badge.
3. Choose **Jury demo** and **Start automatic demo** for the two-minute walkthrough. Manual controls cover both directions, simultaneous detections, humidity, power loss, peer link failure and internet interruption.

Each browser stores its own events, settings, photos, costs and test records. Export reports to share results. The website has no shared database. Demonstration values are synthetic and do not establish road safety, field performance or deployment.

## ESP32 reference sketches

| Sketch | Role |
| --- | --- |
| [Node A](firmware/NodeA/NodeA.ino) | MY_NODE 0, with DHT22 |
| [Node B](firmware/NodeB/NodeB.ino) | MY_NODE 1, receives weather readings |

The public copies separate the two board roles and omit raw RFID identifiers and serial UID logging. For bench use, copy local_tags.example.h to local_tags.h inside **each** sketch folder. Privately assign matching uppercase, colon-separated tag IDs to the six definitions on both boards. Git ignores local_tags.h. The example values cannot match a real RFID tag.

The sketches use the Arduino ESP32 core, MFRC522, LiquidCrystal_I2C and DHT libraries. They have not been compiled or field-tested as part of this publication. Their local ESP-NOW warnings operate separately from the dashboard. Live mode needs a gateway publishing the JSON described in the [integration guide](SENTRY_Guide.md#connect-live-telemetry).

## Publishing updates

GitHub Pages serves the root of the main branch. The landing page opens the standalone HTML directly, so dashboard changes only need to be made in one file. Review staged files and keep credentials, private tag headers, local exports and original bench files out of commits.
