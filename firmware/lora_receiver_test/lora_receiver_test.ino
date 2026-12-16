#include <SPI.h>
#include <LoRa.h>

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

void processSenderPacket(const String &msg, int rssi) {
  Serial.printf("RX: %s (RSSI %d dBm)\n", msg.c_str(), rssi);

  if (msg.startsWith("NODE1,FALL")) {
    Serial.println("WORKER FALL DETECTED!");
    activateAlarm(FALL_ALARM_DURATION);
  } else if (msg.startsWith("NODE1,INACTIVITY")) {
    Serial.println("WORKER INACTIVITY DETECTED!");
    activateAlarm(INACTIVITY_ALARM_DURATION);
  } else if (msg == "NODE1,SOS") {
    Serial.println("EMERGENCY SOS!");
    activateAlarm(SOS_ALARM_DURATION);
  } else if (msg == "NODE1,SILENCE") {
    Serial.println("Alarm cancelled by worker.");
    stopAlarm();
    sendLoRaMessage("BASE,BUZZER_OFF");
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
  String cmd = Serial.readStringUntil('\n');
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

  Serial.println("LORA RECEIVER TEST READY (Serial-only, no IoT)");
  Serial.println("Commands: SENDER_BUZZER_ON | SENDER_BUZZER_OFF | STOP_ALARM");
}

void loop() {
  receiveLoRaPackets();
  handleSerialCommands();
  updateAlarm();
}
