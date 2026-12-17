#define MY_NODE 0      // 0 = Node A (has the DHT22), 1 = Node B   <-- CHANGE THIS FOR EACH BOARD

#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <WiFi.h>
#include <esp_now.h>

// ---------- Pins ----------
#define SS_PIN       5
#define RST_PIN      22
#define LED_PIN      4
#define BUZZER_PIN   26
#define FOG_LED_PIN  27     // optional yellow LED
#define DHT_PIN      14     // DHT22 DATA (Node A only)
#define SDA_PIN      21
#define SCL_PIN      25

#define DHT_TYPE         DHT22
#define FOG_ON_HUMIDITY  85.0   // fog starts at or above this humidity (%)
#define FOG_OFF_HUMIDITY 80.0   // fog ends below this humidity (%)

const bool HAS_SENSOR = (MY_NODE == 0);

MFRC522 rfid(SS_PIN, RST_PIN);
DHT dht(DHT_PIN, DHT_TYPE);
LiquidCrystal_I2C *lcd = nullptr;
bool lcdOK = false;

const char* SIDE_NAME = (MY_NODE == 0) ? "SIDE A" : "SIDE B";

// ---------- ESP-NOW packet (identical on both nodes) ----------
#define MAGIC 0xC9
struct __attribute__((packed)) Packet {
  uint8_t magic;
  uint8_t fromNode;   // 0 = Node A, 1 = Node B
  uint8_t msgType;    // 0 = status / link check, 1 = vehicle alert
  uint8_t vehicle;    // 1 = car, 2 = bike, 3 = truck, 4 = unknown
  uint8_t seq;        // alert number, used to ignore repeated copies
  uint8_t fog;        // 1 = fog
  int16_t tempX10;    // temperature x 10
  uint8_t humidity;   // 0-100, 255 = no data
};

uint8_t broadcastAddr[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

#define RX_Q 8
Packet rxQ[RX_Q];
Packet pk;                                  // the packet currently being handled
volatile uint8_t rxHead = 0, rxTail = 0;

void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len != sizeof(Packet)) return;
  uint8_t next = (rxHead + 1) % RX_Q;
  if (next == rxTail) return;               // queue full
  memcpy(&rxQ[rxHead], data, sizeof(Packet));
  rxHead = next;
}

bool popPacket() {
  if (rxTail == rxHead) return false;
  pk = rxQ[rxTail];
  rxTail = (rxTail + 1) % RX_Q;
  return true;
}

// ---------- Registered tags (SAME ON BOTH NODES) ----------
struct Vehicle {
  const char* uid;
  uint8_t code;
  const char* name;
  const char* line1;
  const char* line2;
  unsigned long durationMs;
  unsigned int beepOnMs;
  unsigned int beepOffMs;
};

#if __has_include("local_tags.h")
#include "local_tags.h"
#else
#include "local_tags.example.h"
#endif

Vehicle vehicles[] = {
  // ----- Set 1 -----
  // uid            code name     line1          line2              alert  on   off
  {TAG_CAR_1, 1, "CAR",   "CAR AHEAD",   "4-WHEEL VEHICLE", 3000, 150, 150},   // car
  {TAG_BIKE_1, 2, "BIKE",  "BIKE AHEAD",  "2-WHEEL VEHICLE", 2000, 200, 600},   // bike
  {TAG_TRUCK_1, 3, "TRUCK", "TRUCK AHEAD", "8-WHEEL VEHICLE", 5000, 600, 300},   // truck

  // ----- Set 2 (delete these 3 lines on BOTH nodes if you don't use these tags) -----
  {TAG_CAR_2, 1, "CAR",   "CAR AHEAD",   "4-WHEEL VEHICLE", 3000, 150, 150},   // car
  {TAG_BIKE_2, 2, "BIKE",  "BIKE AHEAD",  "2-WHEEL VEHICLE", 2000, 200, 600},   // bike
  {TAG_TRUCK_2, 3, "TRUCK", "TRUCK AHEAD", "8-WHEEL VEHICLE", 5000, 600, 300}    // truck
};
const int vehicleCount = sizeof(vehicles) / sizeof(vehicles[0]);

int findByUID(const String &uid) {
  for (int i = 0; i < vehicleCount; i++)
    if (uid == vehicles[i].uid) return i;
  return -1;
}

int findByCode(uint8_t code) {
  for (int i = 0; i < vehicleCount; i++)
    if (vehicles[i].code == code) return i;
  return -1;
}

// ---------- State ----------
bool alertActive = false;
unsigned long alertStart = 0, alertDuration = 0;
unsigned int currentOn = 0, currentOff = 0;

bool noticeActive = false;
unsigned long noticeUntil = 0;

unsigned long lastHeard = 0;                // 0 = nothing received yet
unsigned long lastBeacon = 0;
unsigned long lastIdleRefresh = 0;
unsigned long lastSensorRead = 0;
unsigned long lastPrint = 0;

uint8_t sendSeq = 0;
uint8_t lastRxSeq = 0;
unsigned long lastRxTime = 0;

// Weather data (read here on Node A, received from Node A on Node B)
float temperature = 0;
uint8_t humidityPct = 255;                  // 255 = no data
bool fogActive = false;
unsigned long lastDataTime = 0;

bool dataValid() {
  return humidityPct != 255 && lastDataTime != 0 && (millis() - lastDataTime) < 7000;
}

// ---------- DHT22 (Node A only) ----------
void updateSensor() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (isnan(h) || isnan(t)) {
    humidityPct = 255;
    fogActive = false;
    return;
  }
  temperature = t;
  humidityPct = (uint8_t)constrain((int)(h + 0.5), 0, 100);
  lastDataTime = millis();
  if (!fogActive && h >= FOG_ON_HUMIDITY) fogActive = true;
  else if (fogActive && h < FOG_OFF_HUMIDITY) fogActive = false;
}

// ---------- Display helpers ----------
bool i2cPresent(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

void showScreen(const char* l1, const char* l2) {
  if (!lcdOK) return;                       // no LCD: skip, never block
  char b1[17], b2[17];
  snprintf(b1, sizeof(b1), "%-16s", l1);
  snprintf(b2, sizeof(b2), "%-16s", l2);
  lcd->setCursor(0, 0); lcd->print(b1);
  lcd->setCursor(0, 1); lcd->print(b2);
}

bool linkOK() {
  return lastHeard != 0 && (millis() - lastHeard) < 7000;
}

void showIdle() {
  char l2[17];
  bool valid = dataValid();
  const char* l1 = (valid && fogActive) ? "FOG-REDUCE SPEED" : "ROAD CLEAR";

  if (!linkOK() && ((millis() / 2000) % 2 == 1)) {
    strcpy(l2, "LINK LOST");
  } else if (valid) {
    snprintf(l2, sizeof(l2), "T:%.1fC H:%d%%", temperature, humidityPct);
  } else {
    strcpy(l2, (HAS_SENSOR || linkOK()) ? "SENSOR ERROR" : "LINK LOST");
  }
  showScreen(l1, l2);
}

// ---------- ESP-NOW send ----------
void sendPacket(uint8_t msgType, uint8_t vehicleCode, uint8_t seq) {
  bool sensorData = HAS_SENSOR && dataValid();
  Packet p;
  p.magic = MAGIC;
  p.fromNode = MY_NODE;
  p.msgType = msgType;
  p.vehicle = vehicleCode;
  p.seq = seq;
  p.fog = (sensorData && fogActive) ? 1 : 0;
  p.tempX10 = sensorData ? (int16_t)(temperature * 10) : 0;
  p.humidity = sensorData ? humidityPct : 255;
  esp_err_t r = esp_now_send(broadcastAddr, (const uint8_t*)&p, sizeof(p));
  if (r != ESP_OK) Serial.println("ESP-NOW send error");
}

// Send one alert 3 times so a single lost packet does not mean a missed warning
void sendAlert(uint8_t vehicleCode) {
  sendSeq++;
  for (int i = 0; i < 3; i++) {
    sendPacket(1, vehicleCode, sendSeq);
    if (i < 2) delay(20);
  }
}

// ---------- RFID / alert helpers ----------
String readUID() {
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
    if (i < rfid.uid.size - 1) uid += ":";
  }
  uid.toUpperCase();
  return uid;
}

void startAlert(const char* l1, const char* l2, unsigned long ms,
                unsigned int onMs, unsigned int offMs) {
  // LED and buzzer first, so the LCD can never delay them
  alertActive = true;
  noticeActive = false;
  alertStart = millis();
  alertDuration = ms;
  currentOn = onMs;
  currentOff = offMs;
  digitalWrite(BUZZER_PIN, HIGH);
  digitalWrite(LED_PIN, HIGH);
  showScreen(l1, l2);                       // LCD last
}

// Warning for a vehicle detected by the OTHER node. A longer running alert is kept.
void startAlertForCode(uint8_t code) {
  int i = findByCode(code);
  const char* l1 = "UNKNOWN TAG";
  const char* l2 = "CAUTION";
  unsigned long ms = 2000;
  unsigned int onMs = 100, offMs = 100;

  if (i >= 0) {
    l1 = vehicles[i].line1;
    l2 = vehicles[i].line2;
    ms = vehicles[i].durationMs;
    onMs = vehicles[i].beepOnMs;
    offMs = vehicles[i].beepOffMs;
    Serial.println(vehicles[i].name);
  } else {
    Serial.println("UNKNOWN");
  }

  if (alertActive) {
    unsigned long elapsed = millis() - alertStart;
    unsigned long remaining = (elapsed < alertDuration) ? (alertDuration - elapsed) : 0;
    if (remaining >= ms) {
      Serial.println("(kept the longer alert that is already running)");
      return;
    }
  }
  startAlert(l1, l2, ms, onMs, offMs);
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(FOG_LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(FOG_LED_PIN, LOW);

  digitalWrite(BUZZER_PIN, HIGH);           // start-up beep
  delay(150);
  digitalWrite(BUZZER_PIN, LOW);

  // Find the LCD (tries address 0x27, then 0x3F)
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setTimeOut(20);
  uint8_t lcdAddr = 0;
  if (i2cPresent(0x27))      lcdAddr = 0x27;
  else if (i2cPresent(0x3F)) lcdAddr = 0x3F;

  if (lcdAddr != 0) {
    lcd = new LiquidCrystal_I2C(lcdAddr, 16, 2);
    lcd->init();
    lcd->backlight();
    lcd->clear();
    lcdOK = true;
    Serial.print("LCD found at 0x");
    Serial.println(lcdAddr, HEX);
    showScreen(SIDE_NAME, "Starting...");
  } else {
    Serial.println("LCD NOT FOUND (continuing without it)");
  }

  if (HAS_SENSOR) dht.begin();

  SPI.begin(18, 19, 23, SS_PIN);            // SCK, MISO, MOSI, SS
  rfid.PCD_Init();
  delay(2000);                              // also lets the DHT22 settle

  byte v = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  Serial.println("============================");
  Serial.print(" ");
  Serial.print(SIDE_NAME);
  Serial.println(" - RFID ALERT SYSTEM");
  Serial.println("============================");
  Serial.print("RFID Reader Version: 0x");
  Serial.println(v, HEX);

  if (v == 0x00 || v == 0xFF) {
    Serial.println("ERROR: RFID reader not responding!");
    showScreen("RFID ERROR", "Check wiring");
    while (true) { delay(1000); }
  }

  // ESP-NOW (no Wi-Fi network is used)
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    showScreen("ESP-NOW ERROR", "Restart board");
    while (true) { delay(1000); }
  }
  esp_now_register_recv_cb(onReceive);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, broadcastAddr, 6);
  peer.channel = 0;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) Serial.println("Failed to add peer");

  if (HAS_SENSOR) {
    updateSensor();
    Serial.println(dataValid() ? "DHT22 OK" : "WARNING: DHT22 not responding");
  }

  Serial.print("My MAC address: ");
  Serial.println(WiFi.macAddress());
  Serial.println("ESP-NOW ready. Tap a tag...");
  showIdle();
}

// ---------- Main loop ----------
void loop() {
  unsigned long now = millis();

  // Node A: read the DHT22 every 2 seconds
  if (HAS_SENSOR && now - lastSensorRead >= 2000) {
    lastSensorRead = now;
    updateSensor();
  }

  // Status / link check: sent to the other node every 2 seconds
  if (now - lastBeacon >= 2000) {
    lastBeacon = now;
    sendPacket(0, 0, 0);
  }

  // Yellow LED follows the fog state
  digitalWrite(FOG_LED_PIN, (dataValid() && fogActive) ? HIGH : LOW);

  // Print weather data every 5 seconds
  if (now - lastPrint >= 5000) {
    lastPrint = now;
    if (dataValid()) {
      Serial.print("Temp: ");        Serial.print(temperature, 1);
      Serial.print(" C   Humidity: "); Serial.print(humidityPct);
      Serial.println(fogActive ? " %   -> FOG" : " %");
    } else {
      Serial.println(HAS_SENSOR ? "DHT22 read failed. Check wiring."
                                : "No weather data from Node A yet");
    }
  }

  // Messages arriving from the other node
  while (popPacket()) {
    if (pk.magic != MAGIC || pk.fromNode == MY_NODE) continue;
    lastHeard = now;

    // Node B: take the weather data from Node A's status packets
    if (!HAS_SENSOR && pk.fromNode == 0 && pk.msgType == 0) {
      humidityPct = pk.humidity;
      if (pk.humidity != 255) {
        temperature = pk.tempX10 / 10.0;
        fogActive = (pk.fog == 1);
        lastDataTime = now;
      } else {
        fogActive = false;
      }
    }

    if (pk.msgType == 1) {
      // Ignore the repeated copies of an alert we already handled
      if (pk.seq == lastRxSeq && (now - lastRxTime) < 1000) continue;
      lastRxSeq = pk.seq;
      lastRxTime = now;
      Serial.print("ALERT received from the other node: ");
      startAlertForCode(pk.vehicle);
    }
  }

  // Run the alert (LED blink + buzzer pattern)
  if (alertActive) {
    unsigned long elapsed = now - alertStart;
    if (elapsed >= alertDuration) {
      alertActive = false;
      digitalWrite(LED_PIN, LOW);
      digitalWrite(BUZZER_PIN, LOW);
      showIdle();
      Serial.println("Alert ended. Road clear.\n");
    } else {
      digitalWrite(LED_PIN, ((elapsed / 250) % 2) == 0 ? HIGH : LOW);
      bool beepOn = (elapsed % (currentOn + currentOff)) < currentOn;
      digitalWrite(BUZZER_PIN, beepOn ? HIGH : LOW);
    }
  }

  // End the "alert sent" message
  if (noticeActive && !alertActive && now >= noticeUntil) {
    noticeActive = false;
    showIdle();
  }

  // Refresh the idle screen (fog warning, readings, link status)
  if (!alertActive && !noticeActive && now - lastIdleRefresh >= 1000) {
    lastIdleRefresh = now;
    showIdle();
  }

  // Look for a tag on this node's reader
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial())   return;

  String uid = readUID();
  Serial.println("***** RFID CARD DETECTED *****");
  // Keep raw tag identifiers off the serial log.

  int idx = findByUID(uid);
  uint8_t code = (idx >= 0) ? vehicles[idx].code : 4;
  Serial.print("Vehicle: ");
  Serial.println(idx >= 0 ? vehicles[idx].name : "UNKNOWN (not registered)");

  sendAlert(code);                          // warn the other node (sent 3 times)
  Serial.println("Alert sent to the other node");

  if (!alertActive) {                       // never overwrite an incoming warning
    char l1[17];
    snprintf(l1, sizeof(l1), "%s: %s", SIDE_NAME, idx >= 0 ? vehicles[idx].name : "UNKNOWN");
    showScreen(l1, "ALERT SENT");
    noticeActive = true;
    noticeUntil = millis() + 1500;
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  delay(50);
}
