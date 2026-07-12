/*
 * ESP32 RFID Access Log
 * ---------------------
 * Reads MIFARE/NTAG tags from an RC522 (MFRC522) RFID reader over SPI and
 * publishes each scan as a small JSON "access event" to an MQTT broker -- the
 * backbone of access-control and attendance builds. Repeated reads of a card
 * left sitting on the reader are debounced so you get one event per tap.
 *
 * Required libraries (install via Library Manager):
 *   - "MFRC522" by GithubCommunity (Miguel Balboa)
 *   - "PubSubClient" by Nick O'Leary
 *
 * Board: any ESP32 dev board (ESP32 core for Arduino installed via Boards Mgr)
 *
 * Wiring (RC522 is a 3.3 V device -- do NOT feed it 5 V):
 *   RC522 3.3V -> ESP32 3V3
 *   RC522 GND  -> ESP32 GND
 *   RC522 RST  -> ESP32 GPIO27
 *   RC522 SDA  -> ESP32 GPIO5   (SPI chip-select / SS)
 *   RC522 SCK  -> ESP32 GPIO18  (VSPI SCK)
 *   RC522 MOSI -> ESP32 GPIO23  (VSPI MOSI)
 *   RC522 MISO -> ESP32 GPIO19  (VSPI MISO)
 *   RC522 IRQ  -> not used
 *
 * Setup:
 *   1. Copy config.h.example to config.h
 *   2. Edit config.h with your WiFi creds + MQTT broker + topic
 *   3. Flash. Open Serial Monitor at 115200 and tap a tag.
 *
 * Watch the events from a PC:
 *   mosquitto_sub -h broker.hivemq.com -t "fluidwire/demo/access"
 *
 * (c) 2026 Fluidwire. Released under the MIT License.
 * https://github.com/fluidwire
 */

#include <WiFi.h>
#include <SPI.h>
#include <MFRC522.h>
#include <PubSubClient.h>
#include "config.h"

// --- RC522 SPI pins (VSPI: SCK=18, MISO=19, MOSI=23) ---
#define RST_PIN  27
#define SS_PIN   5

MFRC522      rfid(SS_PIN, RST_PIN);
WiFiClient   wifiClient;
PubSubClient mqtt(wifiClient);

// Debounce: ignore the same card if re-read within this window (ms).
const unsigned long SAME_CARD_MS = 3000;
String        lastUid  = "";
unsigned long lastSeen = 0;

String uidToString() {
  String s;
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) s += '0';
    s += String(rfid.uid.uidByte[i], HEX);
    if (i + 1 < rfid.uid.size) s += ':';
  }
  s.toUpperCase();
  return s;
}

void connectWiFi() {
  Serial.printf("WiFi: connecting to %s ", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf(" OK, ip=%s\n", WiFi.localIP().toString().c_str());
}

void connectMQTT() {
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  while (!mqtt.connected()) {
    Serial.printf("MQTT: connecting to %s:%u as %s ... ",
                  MQTT_HOST, MQTT_PORT, MQTT_CLIENT_ID);
    bool ok = strlen(MQTT_USER) > 0
      ? mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD)
      : mqtt.connect(MQTT_CLIENT_ID);
    if (ok) {
      Serial.println("OK");
    } else {
      Serial.printf("FAIL rc=%d, retry in 5s\n", mqtt.state());
      delay(5000);
    }
  }
}

void publishAccess(const String &uid) {
  // Minimal JSON built by hand -- no ArduinoJson dependency needed here.
  char payload[160];
  snprintf(payload, sizeof(payload),
           "{\"uid\":\"%s\",\"device\":\"%s\",\"event\":\"scan\"}",
           uid.c_str(), MQTT_CLIENT_ID);
  mqtt.publish(MQTT_TOPIC, payload);
  Serial.printf("Access event -> %s : %s\n", MQTT_TOPIC, payload);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  SPI.begin();          // VSPI: SCK=18, MISO=19, MOSI=23
  rfid.PCD_Init();
  Serial.println("RC522 ready. Tap a tag.");
  connectWiFi();
  connectMQTT();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!mqtt.connected()) connectMQTT();
  mqtt.loop();

  // Nothing to do unless a fresh card is on the reader.
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    delay(50);
    return;
  }

  String uid = uidToString();
  unsigned long now = millis();

  // Debounce repeated reads of a card left on the reader.
  if (uid == lastUid && (now - lastSeen) < SAME_CARD_MS) {
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    return;
  }
  lastUid  = uid;
  lastSeen = now;

  Serial.printf("Card UID: %s\n", uid.c_str());
  publishAccess(uid);

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}
