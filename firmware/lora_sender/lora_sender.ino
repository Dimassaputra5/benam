#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <math.h>

// LoRa (SX1278 / RA-02 433 MHz)
#define LORA_SCK        18
#define LORA_MISO       19
#define LORA_MOSI       23
#define LORA_SS          5
#define LORA_RST        14
#define LORA_DIO0        2
#define LORA_FREQUENCY  433E6

// MPU6050 (I2C)
#define MPU_SDA         21
#define MPU_SCL         22

// Buttons (INPUT_PULLUP, wire button to GND) & Buzzer
#define STOP_BUTTON_PIN 32
#define SOS_BUTTON_PIN  26
#define SENDER_BUZZER   27

// Battery indicator (1S Li-Ion via 1:1 voltage divider to GPIO 34)
#define BATTERY_ADC_PIN  34
#define BATTERY_LED_HIGH 25  // ON when >= 80%
#define BATTERY_LED_LOW  33  // ON when < 20%

const unsigned long SAMPLE_INTERVAL        = 50;    // 20 Hz
const unsigned long TELEMETRY_INTERVAL     = 1000;  // 1 Hz
const unsigned long BATTERY_CHECK_INTERVAL = 2000;

// Fall detection thresholds
const float FREEFALL_THRESHOLD    = 0.55f;
const float IMPACT_THRESHOLD      = 2.2f;
const float HARD_IMPACT_THRESHOLD = 3.0f;
const float TILT_THRESHOLD        = 65.0f;
const float GYRO_STILL_THRESHOLD  = 0.7f;
const unsigned long FREEFALL_WINDOW   = 1500;
const unsigned long STILL_DURATION    = 2500;
const unsigned long RECOVERY_DURATION = 5000;

// Inactivity thresholds (independent of tilt)
const float INACTIVITY_ACCEL_TOLERANCE    = 0.12f;
const float INACTIVITY_GYRO_THRESHOLD     = 0.25f;
const unsigned long INACTIVITY_DURATION   = 30000;

// shortcut: linear 3.2V-4.2V curve, upgrade to Li-Ion lookup table if tighter accuracy needed
const float BATTERY_DIVIDER_RATIO = 2.0f;  // R1 == R2 (e.g. 100k + 100k)
const float BATTERY_MIN_VOLTAGE   = 3.20f;
const float BATTERY_MAX_VOLTAGE   = 4.20f;
const int   BATTERY_HIGH_PERCENT  = 80;
const int   BATTERY_LOW_PERCENT   = 20;

Adafruit_MPU6050 mpu;

float ax, ay, az, gx, gy, gz;
float accelerationMagnitude, gyroMagnitude, tiltAngle;
float baseX = 0, baseY = 0, baseZ = 1;

unsigned long lastSample = 0, lastTelemetry = 0, lastBatteryCheck = 0;
unsigned long sequenceNumber = 0;

bool freeFallDetected = false, fallLatched = false, inactivityLatched = false;
unsigned long freeFallTime = 0, postureStartTime = 0, recoveryStartTime = 0, inactivityStartTime = 0;

float batteryVoltage = 0.0f;
int batteryPercent = 0;

struct ButtonState {
  uint8_t pin;
  bool stableState;
  bool lastReading;
  unsigned long lastChange;
};

ButtonState stopButton = { STOP_BUTTON_PIN, HIGH, HIGH, 0 };
ButtonState sosButton  = { SOS_BUTTON_PIN,  HIGH, HIGH, 0 };

bool buttonPressed(ButtonState &btn) {
  bool reading = digitalRead(btn.pin);
  if (reading != btn.lastReading) {
    btn.lastChange = millis();
    btn.lastReading = reading;
  }
  if (millis() - btn.lastChange > 40 && reading != btn.stableState) {
    btn.stableState = reading;
    if (btn.stableState == LOW) return true;
  }
  return false;
}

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

// Keep sensor upright and stationary during startup calibration.
void calibrateMPU() {
  Serial.println("Calibrating MPU6050...");
  float sumX = 0, sumY = 0, sumZ = 0;
  for (int i = 0; i < 40; i++) {
    sensors_event_t a, g, t;
    mpu.getEvent(&a, &g, &t);
    sumX += a.acceleration.x;
    sumY += a.acceleration.y;
    sumZ += a.acceleration.z;
    delay(50);
  }
  float mag = sqrtf(sumX * sumX + sumY * sumY + sumZ * sumZ);
  if (mag > 0.01f) {
    baseX = sumX / mag;
    baseY = sumY / mag;
    baseZ = sumZ / mag;
  }
  Serial.println("Calibration completed.");
}

void readMPU6050() {
  sensors_event_t a, g, t;
  mpu.getEvent(&a, &g, &t);

  ax = a.acceleration.x / 9.80665f;
  ay = a.acceleration.y / 9.80665f;
  az = a.acceleration.z / 9.80665f;
  gx = g.gyro.x;
  gy = g.gyro.y;
  gz = g.gyro.z;

  accelerationMagnitude = sqrtf(ax * ax + ay * ay + az * az);
  gyroMagnitude = sqrtf(gx * gx + gy * gy + gz * gz);

  if (accelerationMagnitude > 0.01f) {
    float dot = ax * baseX + ay * baseY + az * baseZ;
    float cosAngle = constrain(dot / accelerationMagnitude, -1.0f, 1.0f);
    tiltAngle = acosf(cosAngle) * 180.0f / PI;
  }
}

void sendFallAlert(const char *reason) {
  fallLatched = true;
  postureStartTime = 0;
  recoveryStartTime = 0;
  Serial.printf("FALL ALERT: %s (aMag=%.2f, tilt=%.1f)\n", reason, accelerationMagnitude, tiltAngle);

  char msg[120];
  snprintf(msg, sizeof(msg), "NODE1,FALL,%s,%.2f,%.1f", reason, accelerationMagnitude, tiltAngle);
  sendLoRaMessage(msg);
}

void detectFall() {
  unsigned long now = millis();

  if (fallLatched) {
    bool recovered = tiltAngle < 35.0f &&
                     fabsf(accelerationMagnitude - 1.0f) < 0.35f &&
                     gyroMagnitude < GYRO_STILL_THRESHOLD;
    if (recovered) {
      if (recoveryStartTime == 0) recoveryStartTime = now;
      if (now - recoveryStartTime >= RECOVERY_DURATION) {
        fallLatched = false;
        freeFallDetected = false;
        postureStartTime = 0;
        recoveryStartTime = 0;
        Serial.println("Fall detection re-armed.");
      }
    } else {
      recoveryStartTime = 0;
    }
    return;
  }

  if (accelerationMagnitude < FREEFALL_THRESHOLD) {
    freeFallDetected = true;
    freeFallTime = now;
  }
  if (freeFallDetected && now - freeFallTime > FREEFALL_WINDOW) {
    freeFallDetected = false;
  }

  bool impactAfterFreeFall = freeFallDetected && accelerationMagnitude > IMPACT_THRESHOLD;
  bool hardImpact = accelerationMagnitude > HARD_IMPACT_THRESHOLD;
  bool tiltedAndStill = tiltAngle > TILT_THRESHOLD &&
                        fabsf(accelerationMagnitude - 1.0f) < 0.35f &&
                        gyroMagnitude < GYRO_STILL_THRESHOLD;

  if (tiltedAndStill) {
    if (postureStartTime == 0) postureStartTime = now;
  } else {
    postureStartTime = 0;
  }

  if (impactAfterFreeFall) {
    sendFallAlert("FREEFALL_IMPACT");
  } else if (hardImpact) {
    sendFallAlert("HARD_IMPACT");
  } else if (postureStartTime != 0 && now - postureStartTime >= STILL_DURATION) {
    sendFallAlert("TILTED_STILL");
  }
}

void detectInactivity() {
  unsigned long now = millis();
  if (fallLatched) {
    inactivityStartTime = 0;
    return;
  }

  bool isStill = fabsf(accelerationMagnitude - 1.0f) < INACTIVITY_ACCEL_TOLERANCE &&
                 gyroMagnitude < INACTIVITY_GYRO_THRESHOLD;
  if (isStill) {
    if (inactivityStartTime == 0) inactivityStartTime = now;
    if (!inactivityLatched && now - inactivityStartTime >= INACTIVITY_DURATION) {
      inactivityLatched = true;
      unsigned long durationSec = (now - inactivityStartTime) / 1000;
      Serial.printf("INACTIVITY ALERT: %lu s (tilt=%.1f)\n", durationSec, tiltAngle);

      char msg[120];
      snprintf(msg, sizeof(msg), "NODE1,INACTIVITY,%lu,%.1f", durationSec, tiltAngle);
      sendLoRaMessage(msg);
    }
  } else {
    inactivityStartTime = 0;
    if (inactivityLatched) {
      inactivityLatched = false;
      Serial.println("Movement resumed. Inactivity re-armed.");
    }
  }
}

void sendTelemetry() {
  char msg[180];
  snprintf(
    msg, sizeof(msg),
    "NODE1,DATA,%lu,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f",
    ++sequenceNumber, ax, ay, az, gx, gy, gz, accelerationMagnitude, tiltAngle
  );
  sendLoRaMessage(msg);
}

void receiveLoRaCommands() {
  if (LoRa.parsePacket() == 0) return;

  String msg;
  while (LoRa.available()) msg += (char)LoRa.read();
  Serial.printf("RX: %s\n", msg.c_str());

  if (msg == "BASE,BUZZER_ON") {
    digitalWrite(SENDER_BUZZER, HIGH);
  } else if (msg == "BASE,BUZZER_OFF") {
    digitalWrite(SENDER_BUZZER, LOW);
  }
}

void handleButtons() {
  if (buttonPressed(stopButton)) {
    Serial.println("STOP pressed.");
    digitalWrite(SENDER_BUZZER, LOW);
    inactivityStartTime = millis();
    inactivityLatched = false;
    sendLoRaMessage("NODE1,SILENCE");
  }
  if (buttonPressed(sosButton)) {
    Serial.println("SOS pressed!");
    sendLoRaMessage("NODE1,SOS");
  }
}

void updateBatteryIndicator() {
  long mvSum = 0;
  for (int i = 0; i < 10; i++) mvSum += analogReadMilliVolts(BATTERY_ADC_PIN);

  batteryVoltage = (mvSum / 10.0f / 1000.0f) * BATTERY_DIVIDER_RATIO;
  float pct = (batteryVoltage - BATTERY_MIN_VOLTAGE) / (BATTERY_MAX_VOLTAGE - BATTERY_MIN_VOLTAGE) * 100.0f;
  batteryPercent = (int)roundf(constrain(pct, 0.0f, 100.0f));

  // >= 80%: LED 1 ON | < 20%: LED 2 ON | 20%..79%: both OFF
  digitalWrite(BATTERY_LED_HIGH, batteryPercent >= BATTERY_HIGH_PERCENT ? HIGH : LOW);
  digitalWrite(BATTERY_LED_LOW,  batteryPercent <  BATTERY_LOW_PERCENT  ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);

  pinMode(STOP_BUTTON_PIN, INPUT_PULLUP);
  pinMode(SOS_BUTTON_PIN, INPUT_PULLUP);
  pinMode(SENDER_BUZZER, OUTPUT);
  pinMode(BATTERY_LED_HIGH, OUTPUT);
  pinMode(BATTERY_LED_LOW, OUTPUT);
  digitalWrite(SENDER_BUZZER, LOW);
  digitalWrite(BATTERY_LED_HIGH, LOW);
  digitalWrite(BATTERY_LED_LOW, LOW);
  analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_11db);

  Wire.begin(MPU_SDA, MPU_SCL);
  if (!mpu.begin()) {
    Serial.println("MPU6050 not detected!");
    while (true) delay(1000);
  }
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQUENCY)) {
    Serial.println("LoRa initialization failed!");
    while (true) delay(1000);
  }
  LoRa.setSyncWord(0xF3);
  LoRa.enableCrc();

  calibrateMPU();
  updateBatteryIndicator();
  Serial.printf("Battery: %.2fV (%d%%)\n", batteryVoltage, batteryPercent);

  lastSample = lastTelemetry = lastBatteryCheck = millis();
  Serial.println("SENDER READY");
}

void loop() {
  unsigned long now = millis();
  handleButtons();

  if (now - lastSample >= SAMPLE_INTERVAL) {
    lastSample = now;
    readMPU6050();
    detectFall();
    detectInactivity();
  }
  if (now - lastTelemetry >= TELEMETRY_INTERVAL) {
    lastTelemetry = now;
    sendTelemetry();
  }
  if (now - lastBatteryCheck >= BATTERY_CHECK_INTERVAL) {
    lastBatteryCheck = now;
    updateBatteryIndicator();
  }

  receiveLoRaCommands();
}
