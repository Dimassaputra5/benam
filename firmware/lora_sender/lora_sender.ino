
#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <math.h>

// ==========================================
// LORA CONFIGURATION
// ==========================================

#define LORA_SCK   18
#define LORA_MISO  19
#define LORA_MOSI  23
#define LORA_SS    5
#define LORA_RST   14
#define LORA_DIO0  2

// Assumes an SX1278 / RA-01 433 MHz module.
// Change this if your hardware uses another band.
#define LORA_FREQUENCY 433E6

// ==========================================
// MPU6050 CONFIGURATION
// ==========================================

#define MPU_SDA 21
#define MPU_SCL 22

Adafruit_MPU6050 mpu;

// ==========================================
// SENDER COMPONENT PINS
// ==========================================

#define STOP_BUTTON_PIN  32
#define SOS_BUTTON_PIN   26
#define SENDER_BUZZER    27

// Battery indicator (1S Li-Ion via 1:1 voltage divider to GPIO 34)
#define BATTERY_ADC_PIN  34
#define BATTERY_LED_HIGH 25  // LED 1: ON when battery >= 80%
#define BATTERY_LED_LOW  33  // LED 2: ON when battery < 20%

// ==========================================
// SENSOR VARIABLES
// ==========================================

float ax, ay, az;
float gx, gy, gz;

float accelerationMagnitude;
float gyroMagnitude;
float tiltAngle;

// Calibration baseline
float baseX = 0;
float baseY = 0;
float baseZ = 1;

// ==========================================
// TIMING
// ==========================================

const unsigned long SAMPLE_INTERVAL = 50;
const unsigned long TELEMETRY_INTERVAL = 1000;
const unsigned long BATTERY_CHECK_INTERVAL = 2000;

unsigned long lastSample = 0;
unsigned long lastTelemetry = 0;
unsigned long lastBatteryCheck = 0;

// ==========================================
// BATTERY CONFIGURATION (1S LI-ION)
// ==========================================

// shortcut: linear 3.2V-4.2V curve, upgrade to Li-Ion lookup table if tighter accuracy needed
const float BATTERY_DIVIDER_RATIO = 2.0f; // R1 == R2 (e.g. 100k + 100k)
const float BATTERY_MIN_VOLTAGE = 3.20f;
const float BATTERY_MAX_VOLTAGE = 4.20f;
const int BATTERY_HIGH_PERCENT = 80;
const int BATTERY_LOW_PERCENT = 20;

float batteryVoltage = 0.0f;
int batteryPercent = 0;

unsigned long sequenceNumber = 0;

// ==========================================
// FALL DETECTION CONFIGURATION
// ==========================================

const float FREEFALL_THRESHOLD = 0.55;
const float IMPACT_THRESHOLD = 2.2;
const float HARD_IMPACT_THRESHOLD = 3.0;

const float TILT_THRESHOLD = 65.0;
const float GYRO_STILL_THRESHOLD = 0.7;

const unsigned long FREEFALL_WINDOW = 1500;
const unsigned long STILL_DURATION = 2500;
const unsigned long RECOVERY_DURATION = 5000;

bool freeFallDetected = false;
unsigned long freeFallTime = 0;

bool fallLatched = false;

unsigned long postureStartTime = 0;
unsigned long recoveryStartTime = 0;

// ==========================================
// INACTIVITY DETECTION CONFIGURATION
// ==========================================

const float INACTIVITY_ACCEL_TOLERANCE = 0.12;   // |aMag - 1G| threshold
const float INACTIVITY_GYRO_THRESHOLD = 0.25;    // rad/s threshold
const unsigned long INACTIVITY_DURATION = 30000; // 30s without movement

unsigned long inactivityStartTime = 0;
bool inactivityLatched = false;

// ==========================================
// BUTTON DEBOUNCING
// ==========================================

struct ButtonState {
  uint8_t pin;
  bool stableState;
  bool lastReading;
  unsigned long lastChange;
};

ButtonState stopButton = {
  STOP_BUTTON_PIN, HIGH, HIGH, 0
};

ButtonState sosButton = {
  SOS_BUTTON_PIN, HIGH, HIGH, 0
};

bool buttonPressed(ButtonState &button) {

  bool reading = digitalRead(button.pin);

  if (reading != button.lastReading) {
    button.lastChange = millis();
    button.lastReading = reading;
  }

  if (millis() - button.lastChange > 40) {

    if (reading != button.stableState) {

      button.stableState = reading;

      if (button.stableState == LOW) {
        return true;
      }
    }
  }

  return false;
}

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
// MPU6050 CALIBRATION
// ==========================================

// Start calibration while the sensor is stationary
// and mounted in its normal upright position.

void calibrateMPU() {

  Serial.println("Calibrating MPU6050...");
  Serial.println("Keep the sensor stationary and upright.");

  float sumX = 0;
  float sumY = 0;
  float sumZ = 0;

  const int samples = 40;

  for (int i = 0; i < samples; i++) {

    sensors_event_t accel;
    sensors_event_t gyro;
    sensors_event_t temp;

    mpu.getEvent(&accel, &gyro, &temp);

    sumX += accel.acceleration.x;
    sumY += accel.acceleration.y;
    sumZ += accel.acceleration.z;

    delay(50);
  }

  float magnitude = sqrt(
    sumX * sumX +
    sumY * sumY +
    sumZ * sumZ
  );

  if (magnitude > 0.01) {

    baseX = sumX / magnitude;
    baseY = sumY / magnitude;
    baseZ = sumZ / magnitude;
  }

  Serial.println("Calibration completed.");
}

// ==========================================
// SENSOR READING
// ==========================================

void readMPU6050() {

  sensors_event_t accel;
  sensors_event_t gyro;
  sensors_event_t temp;

  mpu.getEvent(&accel, &gyro, &temp);

  // Acceleration converted from m/s² to G.

  ax = accel.acceleration.x / 9.80665;
  ay = accel.acceleration.y / 9.80665;
  az = accel.acceleration.z / 9.80665;

  // Gyroscope readings are in radians/second.

  gx = gyro.gyro.x;
  gy = gyro.gyro.y;
  gz = gyro.gyro.z;

  accelerationMagnitude = sqrt(
    ax * ax +
    ay * ay +
    az * az
  );

  gyroMagnitude = sqrt(
    gx * gx +
    gy * gy +
    gz * gz
  );

  // Calculate angle relative to calibrated baseline.

  if (accelerationMagnitude > 0.01) {

    float dotProduct =
      (ax * baseX) +
      (ay * baseY) +
      (az * baseZ);

    float cosine = dotProduct / accelerationMagnitude;

    cosine = constrain(cosine, -1.0, 1.0);

    tiltAngle = acos(cosine) * 180.0 / PI;
  }
}

// ==========================================
// FALL DETECTION
// ==========================================

void sendFallAlert(const char *reason) {

  fallLatched = true;

  postureStartTime = 0;

  recoveryStartTime = 0;

  Serial.println("==========================");
  Serial.println("!!! FALL ALERT DETECTED !!!");
  Serial.print("Reason: ");
  Serial.println(reason);
  Serial.println("==========================");

  char message[120];

  snprintf(
    message,
    sizeof(message),
    "NODE1,FALL,%s,%.2f,%.1f",
    reason,
    accelerationMagnitude,
    tiltAngle
  );

  sendLoRaMessage(message);
}

void detectFall() {

  unsigned long now = millis();

  // Re-arm detection after the worker returns
  // to their original upright position.

  if (fallLatched) {

    bool recovered =
      tiltAngle < 35.0 &&
      fabs(accelerationMagnitude - 1.0) < 0.35 &&
      gyroMagnitude < GYRO_STILL_THRESHOLD;

    if (recovered) {

      if (recoveryStartTime == 0) {
        recoveryStartTime = now;
      }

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

  // Detect free-fall.

  if (accelerationMagnitude < FREEFALL_THRESHOLD) {

    freeFallDetected = true;
    freeFallTime = now;
  }

  // Expire old free-fall detection.

  if (freeFallDetected &&
      now - freeFallTime > FREEFALL_WINDOW) {

    freeFallDetected = false;
  }

  // Detect an impact following free-fall.

  bool impactAfterFreeFall =
    freeFallDetected &&
    accelerationMagnitude > IMPACT_THRESHOLD;

  // Detect strong impact without free-fall.

  bool hardImpact =
    accelerationMagnitude > HARD_IMPACT_THRESHOLD;

  // Detect a sustained tilted and relatively still position.

  bool tiltedAndStill =
    tiltAngle > TILT_THRESHOLD &&
    fabs(accelerationMagnitude - 1.0) < 0.35 &&
    gyroMagnitude < GYRO_STILL_THRESHOLD;

  if (tiltedAndStill) {

    if (postureStartTime == 0) {
      postureStartTime = now;
    }

  } else {

    postureStartTime = 0;
  }

  bool sustainedFallPosture =
    postureStartTime != 0 &&
    now - postureStartTime >= STILL_DURATION;

  // Trigger only once per detected incident.

  if (impactAfterFreeFall) {

    sendFallAlert("FREEFALL_IMPACT");

  } else if (hardImpact) {

    sendFallAlert("HARD_IMPACT");

  } else if (sustainedFallPosture) {

    sendFallAlert("TILTED_STILL");
  }
}

// ==========================================
// INACTIVITY DETECTION
// ==========================================

void sendInactivityAlert(unsigned long durationSec) {

  inactivityLatched = true;

  Serial.println("==========================");
  Serial.println("!!! INACTIVITY ALERT !!!");
  Serial.print("No movement for (s): ");
  Serial.println(durationSec);
  Serial.println("==========================");

  char message[120];

  snprintf(
    message,
    sizeof(message),
    "NODE1,INACTIVITY,%lu,%.1f",
    durationSec,
    tiltAngle
  );

  sendLoRaMessage(message);
}

void detectInactivity() {

  unsigned long now = millis();

  // Skip while fall incident is active to avoid duplicate alerts.

  if (fallLatched) {
    inactivityStartTime = 0;
    return;
  }

  bool isStill =
    fabs(accelerationMagnitude - 1.0) < INACTIVITY_ACCEL_TOLERANCE &&
    gyroMagnitude < INACTIVITY_GYRO_THRESHOLD;

  if (isStill) {

    if (inactivityStartTime == 0) {
      inactivityStartTime = now;
    }

    if (!inactivityLatched &&
        now - inactivityStartTime >= INACTIVITY_DURATION) {

      sendInactivityAlert((now - inactivityStartTime) / 1000);
    }

  } else {

    inactivityStartTime = 0;

    if (inactivityLatched) {
      inactivityLatched = false;
      Serial.println("Movement resumed. Inactivity re-armed.");
    }
  }
}

// ==========================================
// TELEMETRY TRANSMISSION
// ==========================================

void sendTelemetry() {

  char message[180];

  sequenceNumber++;

  snprintf(
    message,
    sizeof(message),
    "NODE1,DATA,%lu,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f",
    (unsigned long)sequenceNumber,
    ax, ay, az,
    gx, gy, gz,
    accelerationMagnitude,
    tiltAngle
  );

  sendLoRaMessage(message);
}

// ==========================================
// RECEIVER COMMAND HANDLING
// ==========================================

void receiveLoRaCommands() {

  int packetSize = LoRa.parsePacket();

  if (packetSize == 0) {
    return;
  }

  String message = "";

  while (LoRa.available()) {
    message += (char)LoRa.read();
  }

  Serial.print("RX: ");
  Serial.println(message);

  if (message == "BASE,BUZZER_ON") {

    digitalWrite(SENDER_BUZZER, HIGH);

    Serial.println("Remote buzzer activated.");

  } else if (message == "BASE,BUZZER_OFF") {

    digitalWrite(SENDER_BUZZER, LOW);

    Serial.println("Remote buzzer stopped.");
  }
}

// ==========================================
// BUTTON HANDLING
// ==========================================

void handleButtons() {

  // Stop button

  if (buttonPressed(stopButton)) {

    Serial.println("STOP BUTTON PRESSED.");

    // Turn off the sender's own buzzer.

    digitalWrite(SENDER_BUZZER, LOW);

    // Reset inactivity timer so worker gets a fresh window.

    inactivityStartTime = millis();
    inactivityLatched = false;

    // Tell receiver to stop its alarm.

    sendLoRaMessage("NODE1,SILENCE");
  }

  // SOS button

  if (buttonPressed(sosButton)) {

    Serial.println("!!! SOS BUTTON PRESSED !!!");

    sendLoRaMessage("NODE1,SOS");
  }
}

// ==========================================
// BATTERY INDICATOR
// ==========================================

void updateBatteryIndicator() {

  long mvSum = 0;
  const int samples = 10;

  for (int i = 0; i < samples; i++) {
    mvSum += analogReadMilliVolts(BATTERY_ADC_PIN);
  }

  float pinVoltage = (mvSum / (float)samples) / 1000.0f;
  batteryVoltage = pinVoltage * BATTERY_DIVIDER_RATIO;

  float pct =
    (batteryVoltage - BATTERY_MIN_VOLTAGE) /
    (BATTERY_MAX_VOLTAGE - BATTERY_MIN_VOLTAGE) * 100.0f;

  batteryPercent = (int)roundf(constrain(pct, 0.0f, 100.0f));

  // >= 80%: LED 1 ON | < 20%: LED 2 ON | 20%..79%: both OFF
  digitalWrite(BATTERY_LED_HIGH, batteryPercent >= BATTERY_HIGH_PERCENT ? HIGH : LOW);
  digitalWrite(BATTERY_LED_LOW,  batteryPercent <  BATTERY_LOW_PERCENT  ? HIGH : LOW);
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  // Components

  pinMode(STOP_BUTTON_PIN, INPUT_PULLUP);
  pinMode(SOS_BUTTON_PIN, INPUT_PULLUP);

  pinMode(SENDER_BUZZER, OUTPUT);

  digitalWrite(SENDER_BUZZER, LOW);

  pinMode(BATTERY_LED_HIGH, OUTPUT);
  pinMode(BATTERY_LED_LOW, OUTPUT);
  digitalWrite(BATTERY_LED_HIGH, LOW);
  digitalWrite(BATTERY_LED_LOW, LOW);
  analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_11db);

  // MPU6050

  Wire.begin(MPU_SDA, MPU_SCL);

  if (!mpu.begin()) {

    Serial.println("MPU6050 not detected!");

    while (true) {
      delay(1000);
    }
  }

  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);

  mpu.setGyroRange(MPU6050_RANGE_500_DEG);

  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  Serial.println("MPU6050 initialized.");

  // LoRa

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

  if (!LoRa.begin(LORA_FREQUENCY)) {

    Serial.println("LoRa initialization failed!");

    while (true) {
      delay(1000);
    }
  }

  LoRa.setSyncWord(0xF3);

  LoRa.enableCrc();

  Serial.println("LoRa sender initialized.");

  // Calibrate sensor

  calibrateMPU();

  lastSample = millis();
  lastTelemetry = millis();
  lastBatteryCheck = millis();

  updateBatteryIndicator();
  Serial.printf("Battery: %.2fV (%d%%)\n", batteryVoltage, batteryPercent);

  Serial.println("==========================");
  Serial.println("SENDER READY");
  Serial.println("==========================");
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  unsigned long now = millis();

  // Check buttons continuously.

  handleButtons();

  // Read sensor at 20 Hz.

  if (now - lastSample >= SAMPLE_INTERVAL) {

    lastSample = now;

    readMPU6050();

    detectFall();

    detectInactivity();
  }

  // Send telemetry every second.

  if (now - lastTelemetry >= TELEMETRY_INTERVAL) {

    lastTelemetry = now;

    sendTelemetry();
  }

  // Update battery indicator LEDs every 2 seconds.

  if (now - lastBatteryCheck >= BATTERY_CHECK_INTERVAL) {

    lastBatteryCheck = now;

    updateBatteryIndicator();
  }

  // Listen for remote buzzer commands.

  receiveLoRaCommands();
}