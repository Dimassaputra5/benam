# Worker Safety Monitoring System (ESP32 + LoRa + MQTT)

Alat monitoring keselamatan pekerja berbasis ESP32, MPU6050, LoRa 433 MHz (RA-02/SX1278), dan MQTT (Node-RED Dashboard).

## Struktur Project

```text
.
├── firmware/
│   ├── lora_sender/
│   │   └── lora_sender.ino      # ESP32 Transmitter (MPU6050, Fall + Inactivity, SOS/STOP, Buzzer)
│   ├── lora_receiver/
│   │   └── lora_receiver.ino      # ESP32 Receiver (LoRa -> Wi-Fi/MQTT + Alarm Buzzer/LED)
│   └── lora_receiver_test/
│       └── lora_receiver_test.ino # ESP32 Receiver tanpa IoT (LoRa + Serial + Alarm, untuk tes)
├── docs/
│   ├── Proposal Sistem Benam Kelompok 3.md
│   ├── system-flow.d2           # Diagram alur sistem (kiri ke kanan) + .svg / .png
│   └── tx-rx-communication.d2   # Sequence komunikasi Transmitter <-> Receiver + .svg / .png
├── docker/
│   └── d2/Dockerfile            # Build D2 CLI dari source + rsvg-convert
├── docker-compose.yml           # Self-host live preview D2 (port 8080 & 8081)
└── README.md
```

## Pinout ESP32 DevKit V1

### Transmitter (`lora_sender`)
| Komponen | Pin ESP32 | Catatan |
| --- | --- | --- |
| LoRa SCK / MISO / MOSI / SS | 18 / 19 / 23 / 5 | SPI, 433 MHz (`syncWord 0xF3`) |
| LoRa RST / DIO0 | 14 / 2 | |
| MPU6050 SDA / SCL | 21 / 22 | I2C |
| Tombol STOP | 32 | `INPUT_PULLUP` (sambung tombol ke GPIO 32 & GND, tanpa resistor) |
| Tombol SOS | 26 | `INPUT_PULLUP` (sambung tombol ke GPIO 26 & GND, tanpa resistor) |
| Buzzer | 27 | Active HIGH |
| Sensor Baterai (ADC) | 34 | Wajib pembagi tegangan 1:1 (`100 kΩ` + `100 kΩ`) dari `BATT+` ke `GND` |
| LED 1 Baterai (`>= 80%`) | 25 | Nyala saat baterai `>= 80%` (resistor 220–330 Ω) |
| LED 2 Baterai (`< 20%`) | 33 | Nyala saat baterai `< 20%` (resistor 220–330 Ω); `20–79%` keduanya mati |

### Receiver (`lora_receiver`)
| Komponen | Pin ESP32 | Catatan |
| --- | --- | --- |
| LoRa SCK / MISO / MOSI / SS | 18 / 19 / 23 / 5 | SPI, 433 MHz (`syncWord 0xF3`) |
| LoRa RST / DIO0 | 14 / 2 | |
| Buzzer | 25 | Active HIGH |
| LED Merah | 33 | Active HIGH |

## Konfigurasi Sebelum Upload

1. Buka `firmware/lora_receiver/lora_receiver.ino`, isi `WIFI_SSID`, `WIFI_PASSWORD`, dan `MQTT_BROKER` (default: `broker.hivemq.com`, port `1883`).
2. Jika ingin ubah durasi tidak bergerak, edit `INACTIVITY_DURATION` di `firmware/lora_sender/lora_sender.ino` (default `30000` ms = 30 detik).

## Topik MQTT (Node-RED)

| Topik | Arah | Format Payload |
| --- | --- | --- |
| `worker/node1/telemetry` | ESP32 -> Node-RED | `{"node":"NODE1","seq":1,"ax":0.01,"ay":0.00,"az":1.00,"gx":0.00,"gy":0.00,"gz":0.00,"amag":1.00,"tilt":1.2,"rssi":-45}` |
| `worker/node1/event` | ESP32 -> Node-RED | `{"node":"NODE1","event":"FALL\|INACTIVITY\|SOS\|ALARM_ACKNOWLEDGED","detail":"...","rssi":-45}` |
| `worker/node1/command` | Node-RED -> ESP32 | `BUZZER_ON`, `BUZZER_OFF`, atau `STOP_ALARM` |

## Cara Upload ke ESP32

### Opsi 1: Arduino CLI (dari folder project)
Cek port COM ESP32 terlebih dahulu:
```powershell
arduino-cli board list
```

Compile & upload **Sender** (ganti `COM3` sesuai port):
```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/lora_sender
arduino-cli upload -p COM3 --fqbn esp32:esp32:esp32 firmware/lora_sender
```

Compile & upload **Receiver** (ganti `COM4` sesuai port):
```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/lora_receiver
arduino-cli upload -p COM4 --fqbn esp32:esp32:esp32 firmware/lora_receiver
```

### Opsi 2: Arduino IDE
1. Install board `esp32` dan library: `LoRa`, `Adafruit MPU6050`, `PubSubClient`.
2. Buka `firmware/lora_sender/lora_sender.ino` atau `firmware/lora_receiver/lora_receiver.ino`.
3. Pilih Board **ESP32 Dev Module**, pilih Port, klik **Upload**.

## Visualisasi Diagram (D2 Self-Host di Docker)

Jalankan live preview (auto-reload saat file `.d2` diedit):
```powershell
docker compose up -d --build
```
- Alur sistem (kiri ke kanan): `http://localhost:8080`
- Komunikasi Transmitter <-> Receiver: `http://localhost:8081`

Export ulang PNG setelah edit `.d2`:
```powershell
docker run --rm --entrypoint rsvg-convert -v "${PWD}/docs:/workspace/docs" worker-safety-d2:latest -b white -z 2 -o docs/system-flow.png docs/system-flow.svg
docker run --rm --entrypoint rsvg-convert -v "${PWD}/docs:/workspace/docs" worker-safety-d2:latest -b white -z 2 -o docs/tx-rx-communication.png docs/tx-rx-communication.svg
```

Hentikan container:
```powershell
docker compose down
```
