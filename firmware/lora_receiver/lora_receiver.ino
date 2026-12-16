
#include <SPI.h>
#include <LoRa.h>
#include <WiFi.h>
#include <PubSubClient.h>

// ==========================================
// WIFI & MQTT CONFIGURATION (NODE-RED)
// ==========================================

const char *WIFI_SSID = "YOUR_WIFI_SSID";
const char *WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

const char *MQTT_BROKER = "broker.hivemq.com";
const uint16_t MQTT_PORT = 1883;
const char *MQTT_CLIENT_ID = "esp32-worker-receiver";
const char *MQTT_USER = "";
const char *MQTT_PASS = "";

const char *TOPIC_TELEMETRY = "worker/node1/telemetry";
const char *TOPIC_EVENT = "worker/node1/event";
const char *TOPIC_COMMAND = "worker/node1/command";

const unsigned long MQTT_RETRY_INTERVAL = 5000;

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
unsigned long lastMqttRetry = 0;

// ==========================================
// LORA CONFIGURATION
// ==========================================

#define LORA_SCK   18
#define LORA_MISO  19
#define LORA_MOSI  23
#define LORA_SS    5
#define LORA_RST   14
#define LORA_DIO0  2

#define LORA_FREQUENCY 433E6

// ==========================================
// RECEIVER COMPONENT PINS
// ==========================================

#define RECEIVER_BUZZER 25
#define RED_LED         33

// ==========================================
// ALARM CONFIGURATION
// ==========================================

const unsigned long FALL_ALARM_DURATION = 5000;

const unsigned long INACTIVITY_ALARM_DURATION = 10000;

const unsigned long SOS_ALARM_DURATION = 15000;

bool alarmActive = false;

unsigned long alarmEndTime = 0;

// ==========================================
// LORA TRANSMISSION
// ==========================================

bool sendLoRaMessage(const char *message) {

  if (LoRa.beginPacket() == 0) {
    Serial.println("LoRa TX failed: radio busy.");
    return false;
  }

  LoRa.print(message);

  bool result = (LoRa.endPacket() == 1);

  if (result) {

    Serial.print("TX: ");
    Serial.println(message);
  }

  return result;
}

// ==========================================
// RECEIVER ALARM FUNCTIONS
// ==========================================

void activateAlarm(unsigned long duration) {

  alarmActive = true;

  alarmEndTime = millis() + duration;

  digitalWrite(RECEIVER_BUZZER, HIGH);

  digitalWrite(RED_LED, HIGH);

  Serial.println("!!! ALARM ACTIVATED !!!");
}

void stopAlarm() {

  alarmActive = false;

  digitalWrite(RECEIVER_BUZZER, LOW);

  digitalWrite(RED_LED, LOW);

  Serial.println("ALARM STOPPED.");
}

// ==========================================
// ALARM TIMER
// ==========================================

void updateAlarm() {

  if (!alarmActive) {
    return;
  }

  if ((long)(millis() - alarmEndTime) >= 0) {

    stopAlarm();
  }
}

// ==========================================
// IOT (WIFI + MQTT) FUNCTIONS
// ==========================================

bool sendSenderBuzzer(bool turnOn);

void publishMQTT(const char *topic, const char *payload) {

  Serial.print("MQTT [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(payload);

  if (mqttClient.connected()) {
    mqttClient.publish(topic, payload);
  }
}

void publishEvent(const char *eventName, const char *detail, int rssi) {

  char payload[180];

  snprintf(
    payload,
    sizeof(payload),
    "{\"node\":\"NODE1\",\"event\":\"%s\",\"detail\":\"%s\",\"rssi\":%d}",
    eventName,
    detail,
    rssi
  );

  publishMQTT(TOPIC_EVENT, payload);
}

void publishTelemetry(const String &message, int rssi) {

  unsigned long seq = 0;
  float ax = 0, ay = 0, az = 0;
  float gx = 0, gy = 0, gz = 0;
  float aMag = 0, tilt = 0;

  char payload[240];

  int parsed = sscanf(
    message.c_str(),
    "NODE1,DATA,%lu,%f,%f,%f,%f,%f,%f,%f,%f",
    &seq, &ax, &ay, &az, &gx, &gy, &gz, &aMag, &tilt
  );

  if (parsed == 9) {
    snprintf(
      payload,
      sizeof(payload),
      "{\"node\":\"NODE1\",\"seq\":%lu,\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,"
      "\"gx\":%.2f,\"gy\":%.2f,\"gz\":%.2f,\"amag\":%.2f,\"tilt\":%.1f,\"rssi\":%d}",
      seq, ax, ay, az, gx, gy, gz, aMag, tilt, rssi
    );
  } else {
    snprintf(
      payload,
      sizeof(payload),
      "{\"node\":\"NODE1\",\"raw\":\"%s\",\"rssi\":%d}",
      message.c_str(),
      rssi
    );
  }

  publishMQTT(TOPIC_TELEMETRY, payload);
}

void handleMqttCallback(char *topic, byte *payload, unsigned int length) {

  String command = "";

  for (unsigned int i = 0; i < length; i++) {
    command += (char)payload[i];
  }

  command.trim();
  command.toUpperCase();

  Serial.print("MQTT CMD [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(command);

  if (command == "BUZZER_ON" || command == "SENDER_BUZZER_ON") {
    sendSenderBuzzer(true);
  } else if (command == "BUZZER_OFF" || command == "SENDER_BUZZER_OFF") {
    sendSenderBuzzer(false);
  } else if (command == "STOP_ALARM") {
    stopAlarm();
  }
}

void setupWiFi() {

  if (strcmp(WIFI_SSID, "YOUR_WIFI_SSID") == 0) {
    Serial.println("Wi-Fi SSID not configured; running in Serial-only mode.");
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to Wi-Fi");

  unsigned long start = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - start < 5000) {
    delay(250);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Wi-Fi connected. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi not ready yet; will retry in background.");
  }
}

void maintainIoT() {

  if (strcmp(WIFI_SSID, "YOUR_WIFI_SSID") == 0) {
    return;
  }

  if (mqttClient.connected()) {
    mqttClient.loop();
    return;
  }

  unsigned long now = millis();

  if (now - lastMqttRetry < MQTT_RETRY_INTERVAL) {
    return;
  }

  lastMqttRetry = now;

  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    return;
  }

  bool connected = false;

  if (strlen(MQTT_USER) > 0) {
    connected = mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS);
  } else {
    connected = mqttClient.connect(MQTT_CLIENT_ID);
  }

  if (connected) {
    Serial.println("MQTT connected.");
    mqttClient.subscribe(TOPIC_COMMAND);
  } else {
    Serial.print("MQTT connect failed, rc=");
    Serial.println(mqttClient.state());
  }
}

// ==========================================
// SENDER BUZZER REMOTE CONTROL
// ==========================================

bool sendSenderBuzzer(bool turnOn) {

  if (turnOn) {

    return sendLoRaMessage("BASE,BUZZER_ON");

  } else {

    return sendLoRaMessage("BASE,BUZZER_OFF");
  }
}

// ==========================================
// PROCESS RECEIVED PACKETS
// ==========================================

void processSenderPacket(String message, int rssi) {

  Serial.println("==========================");

  Serial.print("RECEIVED: ");
  Serial.print(message);
  Serial.print(" (RSSI ");
  Serial.print(rssi);
  Serial.println(" dBm)");

  // FALL EVENT

  if (message.startsWith("NODE1,FALL")) {

    Serial.println("WORKER FALL DETECTED!");

    activateAlarm(FALL_ALARM_DURATION);

    String detail = message.length() > 11 ? message.substring(11) : "FALL";

    publishEvent("FALL", detail.c_str(), rssi);
  }

  // INACTIVITY EVENT

  else if (message.startsWith("NODE1,INACTIVITY")) {

    Serial.println("WORKER INACTIVITY DETECTED!");

    activateAlarm(INACTIVITY_ALARM_DURATION);

    String detail = message.length() > 17 ? message.substring(17) : "NO_MOVEMENT";

    publishEvent("INACTIVITY", detail.c_str(), rssi);
  }

  // SOS EVENT

  else if (message == "NODE1,SOS") {

    Serial.println("!!! EMERGENCY SOS !!!");

    activateAlarm(SOS_ALARM_DURATION);

    publishEvent("SOS", "BUTTON_PRESSED", rssi);
  }

  // STOP ALARM EVENT

  else if (message == "NODE1,SILENCE") {

    Serial.println("Worker requested alarm cancellation.");

    stopAlarm();

    // Ensure remote buzzer is also turned off.

    sendSenderBuzzer(false);

    publishEvent("ALARM_ACKNOWLEDGED", "WORKER_STOP", rssi);
  }

  // NORMAL SENSOR TELEMETRY

  else if (message.startsWith("NODE1,DATA,")) {

    Serial.println("Worker sensor telemetry received.");

    publishTelemetry(message, rssi);
  }

  Serial.println("==========================");
}

// ==========================================
// RECEIVE LORA PACKETS
// ==========================================

void receiveLoRaPackets() {

  int packetSize = LoRa.parsePacket();

  if (packetSize == 0) {
    return;
  }

  String message = "";

  while (LoRa.available()) {

    message += (char)LoRa.read();
  }

  int rssi = LoRa.packetRssi();

  processSenderPacket(message, rssi);
}

// ==========================================
// SERIAL COMMANDS FOR TESTING / FUTURE IOT
// ==========================================

void handleSerialCommands() {

  if (!Serial.available()) {
    return;
  }

  String command = Serial.readStringUntil('\n');

  command.trim();

  command.toUpperCase();

  if (command == "SENDER_BUZZER_ON") {

    Serial.println("Sending remote BUZZER ON command.");

    sendSenderBuzzer(true);
  }

  else if (command == "SENDER_BUZZER_OFF") {

    Serial.println("Sending remote BUZZER OFF command.");

    sendSenderBuzzer(false);
  }

  else if (command == "STOP_ALARM") {

    stopAlarm();
  }

  else {

    Serial.println("Unknown command.");
  }
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  Serial.setTimeout(30);

  pinMode(RECEIVER_BUZZER, OUTPUT);

  pinMode(RED_LED, OUTPUT);

  digitalWrite(RECEIVER_BUZZER, LOW);

  digitalWrite(RED_LED, LOW);

  // Initialize SPI

  SPI.begin(
    LORA_SCK,
    LORA_MISO,
    LORA_MOSI,
    LORA_SS
  );

  LoRa.setPins(
    LORA_SS,
    LORA_RST,
    LORA_DIO0
  );

  // Initialize LoRa

  if (!LoRa.begin(LORA_FREQUENCY)) {

    Serial.println("LoRa initialization failed!");

    while (true) {
      delay(1000);
    }
  }

  LoRa.setSyncWord(0xF3);

  LoRa.enableCrc();

  // Initialize Wi-Fi & MQTT (non-blocking if offline)

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(handleMqttCallback);
  setupWiFi();

  Serial.println("==========================");
  Serial.println("LORA RECEIVER READY");
  Serial.println("==========================");

  Serial.println("Waiting for sender...");
  Serial.println();
  Serial.println("Serial commands:");
  Serial.println("SENDER_BUZZER_ON");
  Serial.println("SENDER_BUZZER_OFF");
  Serial.println("STOP_ALARM");
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  // Keep Wi-Fi & MQTT alive without blocking LoRa.

  maintainIoT();

  // Receive sender data and events.

  receiveLoRaPackets();

  // Process commands from Serial Monitor / future IoT.

  handleSerialCommands();

  // Automatically stop the alarm when its duration expires.

  updateAlarm();
}
