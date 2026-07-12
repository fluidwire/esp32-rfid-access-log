# ESP32-RFID-ACCESS-LOG — read RFID tags and publish access events to MQTT

IoT example by [Fluidwire](https://fluidwire.com/).

## What it does

Connects an ESP32 to WiFi and an MQTT broker, then reads MIFARE/NTAG cards from
an RC522 (MFRC522) reader over SPI. Every tap publishes a small JSON access
event — the card's UID, the device name, and an `event` field — to an MQTT
topic, so a backend can log entries and exits in real time. This is the
backbone of access-control, attendance, and door-log builds. Repeated reads of
a card left sitting on the reader are debounced, so one tap gives one event.

## Required hardware

- An ESP32 dev board (any variant with WiFi)
- An RC522 (MFRC522) RFID reader module
- A MIFARE Classic 1K card or tag (the ones that ship with most RC522 kits)
- Jumper wires

## Required libraries

Install via the Arduino IDE Library Manager:

- **MFRC522** by GithubCommunity (Miguel Balboa)
- **PubSubClient** by Nick O'Leary

`WiFi.h` and `SPI.h` ship with the ESP32 Arduino core, so no extra install is
needed for them.

## Wiring / setup

The RC522 is a **3.3 V** device — powering it from 5 V can damage it.

| RC522 pin | ESP32        |
|-----------|--------------|
| 3.3V      | 3V3          |
| GND       | GND          |
| RST       | GPIO27       |
| SDA (SS)  | GPIO5        |
| SCK       | GPIO18       |
| MOSI      | GPIO23       |
| MISO      | GPIO19       |
| IRQ       | not connected|

Then:

1. Copy `config.h.example` to `config.h`.
2. Fill in your WiFi credentials, MQTT broker, and access topic.
3. Flash the board and open the Serial Monitor at **115200** baud.

Watch the events land from any MQTT client, e.g. the mosquitto CLI:

```
mosquitto_sub -h broker.hivemq.com -t "fluidwire/demo/access"
```

## Expected serial output

```
RC522 ready. Tap a tag.
WiFi: connecting to your-wifi-ssid .... OK, ip=192.168.1.42
MQTT: connecting to broker.hivemq.com:1883 as fluidwire-esp32-rfid ... OK
Card UID: A1:B2:C3:D4
Access event -> fluidwire/demo/access : {"uid":"A1:B2:C3:D4","device":"fluidwire-esp32-rfid","event":"scan"}
```

## Troubleshooting

- **Every UID reads as `00:00:00:00` or nothing scans.** Almost always wiring or
  power. Double-check MISO/MOSI/SCK/SS against the table and confirm the RC522 is
  on **3.3 V**, not 5 V.
- **`MQTT: ... FAIL rc=-2`.** Can't reach the broker. Check the host/port and
  that your network allows outbound port 1883.
- **Reads are intermittent.** RC522 boards are sensitive to long/loose jumper
  wires and marginal power — keep the SPI leads short and give it a clean 3.3 V.
- **Same card fires many events.** It shouldn't — reads are debounced for 3 s per
  UID. Raise `SAME_CARD_MS` in the sketch if you want a longer window.
- **`PICC_ReadCardSerial` never returns true.** Some newer tags (NTAG, some
  clones) still return a UID fine; if yours doesn't, try a standard MIFARE
  Classic 1K card to rule out the tag.

## Security note

This sample uses a plaintext MQTT connection (port 1883) on a public test broker
so it runs out of the box — fine for a demo, but **anyone** can read the access
events off a public topic, and a card UID is not a secret (it can be cloned). For
anything real:

- Treat the UID as an identifier, not an authenticator — pair it with a server
  that decides access, and never trust the UID alone to unlock a door.
- Use a private broker with username/password auth (fill `MQTT_USER` /
  `MQTT_PASSWORD`).
- Use TLS — see the companion sample
  [`esp32-mqtt-tls-secure`](https://github.com/fluidwire/esp32-mqtt-tls-secure).
- Keep your WiFi and broker credentials in `config.h`, which is git-ignored.

## License

MIT — see [LICENSE](LICENSE). Use it, fork it, ship it.

## Got stuck?

We build IoT and embedded hardware for a living. If you're prototyping something
and hit a wall, reach out at [fluidwire.com](https://fluidwire.com/).
