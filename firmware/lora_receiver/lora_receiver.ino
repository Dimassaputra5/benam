#include <SPI.h>
#include <LoRa.h>
#include <WiFi.h>
#include <PubSubClient.h>

// Wi-Fi & MQTT (Node-RED)
const char *WIFI_SSID      = "YOUR_WIFI_SSID";
const char *WIFI_PASSWORD  = "YOUR_WIFI_PASSWORD";
const char *MQTT_BROKER    = "broker.hivemq.com";
const uint16_t MQTT_PORT   = 1883;
const char *MQTT_CLIENT_ID = "esp32-worker-receiver";
const char *MQTT_USER      = "";
const char *MQTT_PASS      = "";

const char *TOPIC_TELEMETRY = "worker/node1/telemetry";
const char *TOPIC_EVENT     = "worker/node1/event";
const char *TOPIC_COMMAND   = "worker/node1/command";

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
const unsigned long MQTT_RETRY_INTERVAL       = 5000;

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

bool alarmActive = false;
unsigned long alarmEndTime = 0;
unsigned long lastMqttRetry = 0;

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

void publishMQTT(const char *topic, const char *payload) {
  Serial.printf("MQTT [%s]: %s\n", topic, payload);
  if (mqttClient.connected()) mqttClient.publish(topic, payload);
}

void publishEvent(const char *eventName, const char *detail, int rssi) {
  char payload[180];
  snprintf(
    payload, sizeof(payload),
    "{\"node\":\"NODE1\",\"event\":\"%s\",\"detail\":\"%s\",\"rssi\":%d}",
    eventName, detail, rssi
  );
  publishMQTT(TOPIC_EVENT, payload);
}

void publishTelemetry(const String &msg, int rssi) {
  unsigned long seq = 0;
  float ax, ay, az, gx, gy, gz, aMag, tilt;
  char payload[240];

  if (sscanf(msg.c_str(), "NODE1,DATA,%lu,%f,%f,%f,%f,%f,%f,%f,%f",
             &seq, &ax, &ay, &az, &gx, &gy, &gz, &aMag, &tilt) == 9) {
    snprintf(
      payload, sizeof(payload),
      "{\"node\":\"NODE1\",\"seq\":%lu,\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,"
      "\"gx\":%.2f,\"gy\":%.2f,\"gz\":%.2f,\"amag\":%.2f,\"tilt\":%.1f,\"rssi\":%d}",
      seq, ax, ay, az, gx, gy, gz, aMag, tilt, rssi
    );
  } else {
    snprintf(payload, sizeof(payload), "{\"node\":\"NODE1\",\"raw\":\"%s\",\"rssi\":%d}", msg.c_str(), rssi);
  }
  publishMQTT(TOPIC_TELEMETRY, payload);
}

void onMqttMessage(char *topic, byte *payload, unsigned int length) {
  String cmd;
  for (unsigned int i = 0; i < length; i++) cmd += (char)payload[i];
  Serial.printf("MQTT CMD [%s]: %s\n", topic, cmd.c_str());
  handleCommand(cmd);
}

void setupWiFi() {
  if (strcmp(WIFI_SSID, "YOUR_WIFI_SSID") == 0) {
    Serial.println("Wi-Fi not configured; Serial-only mode.");
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 5000) delay(250);

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("Wi-Fi connected: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("Wi-Fi offline; retrying in background.");
  }
}

void maintainIoT() {
  if (strcmp(WIFI_SSID, "YOUR_WIFI_SSID") == 0) return;
  if (mqttClient.connected()) {
    mqttClient.loop();
    return;
  }

  unsigned long now = millis();
  if (now - lastMqttRetry < MQTT_RETRY_INTERVAL) return;
  lastMqttRetry = now;

  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    return;
  }

  bool ok = strlen(MQTT_USER) > 0
              ? mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS)
              : mqttClient.connect(MQTT_CLIENT_ID);
  if (ok) {
    Serial.println("MQTT connected.");
    mqttClient.subscribe(TOPIC_COMMAND);
  } else {
    Serial.printf("MQTT connect failed, rc=%d\n", mqttClient.state());
  }
}

void processSenderPacket(const String &msg, int rssi) {
  Serial.printf("RX: %s (RSSI %d dBm)\n", msg.c_str(), rssi);

  if (msg.startsWith("NODE1,FALL")) {
    activateAlarm(FALL_ALARM_DURATION);
    String detail = msg.length() > 11 ? msg.substring(11) : "FALL";
    publishEvent("FALL", detail.c_str(), rssi);
  } else if (msg.startsWith("NODE1,INACTIVITY")) {
    activateAlarm(INACTIVITY_ALARM_DURATION);
    String detail = msg.length() > 17 ? msg.substring(17) : "NO_MOVEMENT";
    publishEvent("INACTIVITY", detail.c_str(), rssi);
  } else if (msg == "NODE1,SOS") {
    activateAlarm(SOS_ALARM_DURATION);
    publishEvent("SOS", "BUTTON_PRESSED", rssi);
  } else if (msg == "NODE1,SILENCE") {
    stopAlarm();
    sendLoRaMessage("BASE,BUZZER_OFF");
    publishEvent("ALARM_ACKNOWLEDGED", "WORKER_STOP", rssi);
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

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(onMqttMessage);
  setupWiFi();

  Serial.println("LORA RECEIVER READY (commands: SENDER_BUZZER_ON, SENDER_BUZZER_OFF, STOP_ALARM)");
}

void loop() {
  maintainIoT();
  receiveLoRaPackets();
  handleSerialCommands();
  updateAlarm();
}
