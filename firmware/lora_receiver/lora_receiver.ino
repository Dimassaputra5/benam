// Copy from Blynk.Console > Device > Device Info. Must be defined before including Blynk.
#define BLYNK_TEMPLATE_ID   "TMPLxxxxxxxxx"
#define BLYNK_TEMPLATE_NAME "Worker Safety"
#define BLYNK_AUTH_TOKEN    "YOUR_BLYNK_AUTH_TOKEN"
#define BLYNK_PRINT Serial

#include <SPI.h>
#include <LoRa.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>

const char *WIFI_SSID     = "YOUR_WIFI_SSID";
const char *WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

// Blynk datastreams: V0 aMag (g), V1 tilt (deg), V2 RSSI (dBm), V3 status (string),
// V4 stop-alarm button (0/1), V5 sender buzzer switch (0/1)

// LoRa (SX1278 / RA-02 433 MHz)
#define LORA_SCK       18
#define LORA_MISO      19
#define LORA_MOSI      23
#define LORA_SS         5
#define LORA_RST       14
#define LORA_DIO0       2
#define LORA_FREQUENCY 433E6

// Local alarm pins
#define RECEIVER_BUZZER 25
#define RED_LED         33

const unsigned long FALL_ALARM_DURATION       = 5000;
const unsigned long INACTIVITY_ALARM_DURATION = 10000;
const unsigned long SOS_ALARM_DURATION        = 15000;
const unsigned long IOT_RETRY_INTERVAL        = 5000;
// shortcut: connect blocks up to 3 s, a LoRa packet may be overwritten meanwhile; lower if events get lost.
const unsigned long BLYNK_CONNECT_TIMEOUT     = 3000;

BlynkTimer timer;
bool iotEnabled = false;
const char *currentStatus = "NORMAL";
bool alarmActive = false;
unsigned long alarmEndTime = 0;

bool sendLoRaMessage(const char *msg) {
  if (LoRa.beginPacket() == 0) {
    Serial.println("LoRa TX failed: radio busy.");
    return false;
  }
  LoRa.print(msg);
  bool ok = (LoRa.endPacket() == 1);
  if (ok) Serial.printf("TX: %s\n", msg);
  return ok;
}

void setStatus(const char *status) {
  currentStatus = status;
  Serial.printf("STATUS: %s\n", status);
  if (Blynk.connected()) Blynk.virtualWrite(V3, status);
}

void activateAlarm(unsigned long durationMs) {
  alarmActive = true;
  alarmEndTime = millis() + durationMs;
  digitalWrite(RECEIVER_BUZZER, HIGH);
  digitalWrite(RED_LED, HIGH);
  Serial.println("ALARM ACTIVATED");
}

void stopAlarm() {
  alarmActive = false;
  digitalWrite(RECEIVER_BUZZER, LOW);
  digitalWrite(RED_LED, LOW);
  Serial.println("ALARM STOPPED");
  setStatus("NORMAL");
}

void updateAlarm() {
  if (alarmActive && (long)(millis() - alarmEndTime) >= 0) {
    stopAlarm();
  }
}

void handleCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();
  if (cmd == "BUZZER_ON" || cmd == "SENDER_BUZZER_ON") {
    sendLoRaMessage("BASE,BUZZER_ON");
  } else if (cmd == "BUZZER_OFF" || cmd == "SENDER_BUZZER_OFF") {
    sendLoRaMessage("BASE,BUZZER_OFF");
  } else if (cmd == "STOP_ALARM") {
    stopAlarm();
  } else if (cmd.length() > 0) {
    Serial.printf("Unknown command: %s\n", cmd.c_str());
  }
}

void publishEvent(const char *eventCode, const char *status, const char *detail, int rssi) {
  Serial.printf("EVENT %s: %s (RSSI %d dBm)\n", eventCode, detail, rssi);
  setStatus(status);
  if (Blynk.connected()) Blynk.logEvent(eventCode, detail);
}

void publishTelemetry(const String &msg, int rssi) {
  unsigned long seq = 0;
  float ax, ay, az, gx, gy, gz, aMag, tilt;

  if (sscanf(msg.c_str(), "NODE1,DATA,%lu,%f,%f,%f,%f,%f,%f,%f,%f",
             &seq, &ax, &ay, &az, &gx, &gy, &gz, &aMag, &tilt) != 9) {
    Serial.printf("Bad telemetry: %s\n", msg.c_str());
    return;
  }

  Serial.printf("TELEMETRY seq=%lu aMag=%.2fg tilt=%.1fdeg rssi=%d dBm\n", seq, aMag, tilt, rssi);
  if (!Blynk.connected()) return;

  Blynk.beginGroup();
  Blynk.virtualWrite(V0, aMag);
  Blynk.virtualWrite(V1, tilt);
  Blynk.virtualWrite(V2, rssi);
  Blynk.endGroup();
}

BLYNK_CONNECTED() {
  Serial.println("Blynk connected.");
  Blynk.virtualWrite(V3, currentStatus);
  Blynk.virtualWrite(V4, 0);
}

BLYNK_WRITE(V4) {
  if (param.asInt() == 1) handleCommand("STOP_ALARM");
}

BLYNK_WRITE(V5) {
  handleCommand(param.asInt() ? "SENDER_BUZZER_ON" : "SENDER_BUZZER_OFF");
}

void setupWiFi() {
  iotEnabled = strcmp(WIFI_SSID, "YOUR_WIFI_SSID") != 0 &&
               strcmp(BLYNK_AUTH_TOKEN, "YOUR_BLYNK_AUTH_TOKEN") != 0;
  if (!iotEnabled) {
    Serial.println("Wi-Fi/Blynk not configured; Serial-only mode.");
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Blynk.config(BLYNK_AUTH_TOKEN);
}

void maintainConnection() {
  if (!iotEnabled || Blynk.connected()) return;

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi offline, reconnecting...");
    WiFi.reconnect();
    return;
  }

  Serial.println("Connecting to Blynk...");
  if (!Blynk.connect(BLYNK_CONNECT_TIMEOUT)) {
    Serial.println("Blynk connect failed; retrying in 5 s.");
  }
}

void processSenderPacket(const String &msg, int rssi) {
  Serial.printf("RX: %s (RSSI %d dBm)\n", msg.c_str(), rssi);

  if (msg.startsWith("NODE1,FALL")) {
    activateAlarm(FALL_ALARM_DURATION);
    String detail = msg.length() > 11 ? msg.substring(11) : "FALL";
    publishEvent("fall", "FALL", detail.c_str(), rssi);
  } else if (msg.startsWith("NODE1,INACTIVITY")) {
    activateAlarm(INACTIVITY_ALARM_DURATION);
    String detail = msg.length() > 17 ? msg.substring(17) : "NO_MOVEMENT";
    publishEvent("inactivity", "INACTIVITY", detail.c_str(), rssi);
  } else if (msg == "NODE1,SOS") {
    activateAlarm(SOS_ALARM_DURATION);
    publishEvent("sos", "SOS", "BUTTON_PRESSED", rssi);
  } else if (msg == "NODE1,SILENCE") {
    stopAlarm();
    sendLoRaMessage("BASE,BUZZER_OFF");
    setStatus("ACKNOWLEDGED");
  } else if (msg.startsWith("NODE1,DATA,")) {
    publishTelemetry(msg, rssi);
  }
}

void receiveLoRaPackets() {
  if (LoRa.parsePacket() == 0) return;
  String msg;
  while (LoRa.available()) msg += (char)LoRa.read();
  processSenderPacket(msg, LoRa.packetRssi());
}

void handleSerialCommands() {
  if (!Serial.available()) return;
  handleCommand(Serial.readStringUntil('\n'));
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(30);

  pinMode(RECEIVER_BUZZER, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  digitalWrite(RECEIVER_BUZZER, LOW);
  digitalWrite(RED_LED, LOW);

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQUENCY)) {
    Serial.println("LoRa initialization failed!");
    while (true) delay(1000);
  }
  LoRa.setSyncWord(0xF3);
  LoRa.enableCrc();

  setupWiFi();
  timer.setInterval(IOT_RETRY_INTERVAL, maintainConnection);

  Serial.println("LORA RECEIVER READY (commands: SENDER_BUZZER_ON, SENDER_BUZZER_OFF, STOP_ALARM)");
}

void loop() {
  if (Blynk.connected()) Blynk.run();  // run() while offline would block on reconnect
  timer.run();
  receiveLoRaPackets();
  handleSerialCommands();
  updateAlarm();
}
