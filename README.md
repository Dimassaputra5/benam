# Worker Safety Monitoring System (ESP32 + LoRa + Blynk IoT)

Alat monitoring keselamatan pekerja berbasis ESP32, MPU6050, LoRa 433 MHz (RA-02/SX1278), dan Blynk IoT (web + aplikasi HP).

## Struktur Project

```text
.
├── firmware/
│   ├── lora_sender/
│   │   └── lora_sender.ino      # ESP32 Transmitter (MPU6050, Fall + Inactivity, SOS/STOP, Buzzer)
│   ├── lora_receiver/
│   │   └── lora_receiver.ino      # ESP32 Receiver (LoRa -> Wi-Fi/Blynk + Alarm Buzzer/LED)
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

1. Ikuti **Setup Blynk IoT** di bawah sampai **Langkah 7** (isi Wi-Fi 2.4 GHz + 3 baris `BLYNK_*` di `firmware/lora_receiver/lora_receiver.ino`).
2. Jika ingin ubah durasi tidak bergerak, edit `INACTIVITY_DURATION` di `firmware/lora_sender/lora_sender.ino` (default `30000` ms = 30 detik).

## Setup Blynk IoT

> Estimasi waktu ±20 menit. Siapkan laptop, HP dengan aplikasi **Blynk IoT** (Play Store / App Store), dan Wi-Fi atau hotspot **2.4 GHz**.

Alur singkat:

```text
Akun → Template → Datastreams → Events → Dashboard → Device → Isi firmware → Upload & uji coba
```

### Langkah 1 — Buat akun & aktifkan Developer Mode

1. Buka `https://blynk.cloud`, klik **Sign Up**, daftar pakai email, lalu verifikasi dan login.
2. Klik **Profile** (pojok kanan atas) → pastikan **Developer Mode** dalam posisi **ON**. Tanpa ini, menu **Developer Zone** dan **My Templates** tidak muncul.

### Langkah 2 — Buat Template

1. Di menu kiri, klik **Developer Zone → My Templates → + New Template**.
2. Isi form:

| Kolom | Isi |
| --- | --- |
| Name | `Worker Safety` |
| Hardware | `ESP32` |
| Connection Type | `WiFi` (di beberapa versi disebut **Connectivity**) |
| Description | Opsional, misalnya "Monitoring keselamatan pekerja" |

3. Klik **Done**. Halaman template terbuka dengan tab **Info**, **Datastreams**, **Events & Notifications** (atau **Events**), **Web Dashboard**, dan lainnya.

> [!TIP]
> Setiap kali ingin mengubah template yang sudah tersimpan, klik **Edit** di kanan atas dulu. Setelah selesai, klik **Save** / **Save And Apply** agar perubahan aktif ke device.

### Langkah 3 — Buat 6 Datastreams

Datastream adalah "saluran data" antara ESP32 dan Blynk. Firmware memakai Virtual Pin `V0` sampai `V5`.

**Cara membuat satu datastream:**

1. Buka tab **Datastreams → + New Datastream → Virtual Pin**.
2. Isi kolom dasar sesuai kartu di bawah (klik judul kartu untuk membuka).
3. Bagian lanjutan (**Advanced Settings**, **Expiration**, **Sync**) opsional dan namanya bisa berbeda tergantung versi UI atau paket akun. Jika tidak muncul di akun **Free**, boleh dilewati.
4. Klik **Create**. Ulangi untuk `V0` sampai `V5`, lalu klik **Save** / **Save And Apply** di template.

| Pin | Name | Data Type | Arah Data | Fungsi |
| --- | --- | --- | --- | --- |
| `V0` | Accel Magnitude | Double | ESP32 → App | Besar percepatan alat pekerja |
| `V1` | Tilt | Double | ESP32 → App | Kemiringan badan pekerja |
| `V2` | RSSI | Integer | ESP32 → App | Kekuatan sinyal LoRa |
| `V3` | Status | String | ESP32 → App | Status pekerja terkini |
| `V4` | Stop Alarm | Integer | App → ESP32 | Tombol matikan alarm receiver |
| `V5` | Sender Buzzer | Integer | App → ESP32 | Switch buzzer di alat pekerja |

> [!NOTE]
> Berdasarkan dokumentasi Blynk, label kolom UI berbahasa Inggris adalah **Name** dan **Display Name** (bukan `Alias`). **Display Name** boleh dikosongkan/dibiarkan sama dengan **Name**. Pengaturan **Color** juga opsional (dipakai di daftar/grafik).
>
> Firmware project ini tidak memanggil `Blynk.syncAll()` / `Blynk.syncVirtual()`, jadi **Sync with the latest server value on reconnect** (di bagian **Sync**) cukup dibiarkan **Off**.

<details>
<summary><b>V0 — Accel Magnitude</b> (besar percepatan)</summary>

| Field UI | Isi |
| --- | --- |
| Name | `Accel Magnitude` |
| Display Name | `Accel Magnitude` (opsional, boleh default) |
| Pin | `V0` |
| Data Type | `Double` |
| Units | `None` (Blynk tidak punya satuan `g` / gravitasi bumi, 1 g ≈ 9,81 m/s²; tulis satuan di judul widget) |
| Min / Max | `0` / `4` |
| Decimals | `#.##` |
| Default Value | `1` |
| Color *(opsional)* | Biru `#2196F3` |
| Expiration → Invalidate after *(opsional)* | Aktifkan jika tersedia (bila tidak menerima data, atur **Then set to**: `Blank` atau `–`) |
| Sync → Sync with the latest server value on reconnect | Off |

Cara baca: `1` = diam/normal, di bawah `0.55` = jatuh bebas, di atas `2.2` = benturan, di atas `3.0` = benturan keras.

</details>

<details>
<summary><b>V1 — Tilt</b> (kemiringan badan)</summary>

| Field UI | Isi |
| --- | --- |
| Name | `Tilt` |
| Display Name | `Tilt` (opsional) |
| Pin | `V1` |
| Data Type | `Double` |
| Units | `Degree` (simbol `°`; jika tidak ada di daftar, pilih `None`) |
| Min / Max | `0` / `180` |
| Decimals | `#.#` |
| Default Value | `0` |
| Color *(opsional)* | Oranye `#FF9800` |
| Expiration → Invalidate after *(opsional)* | Aktifkan jika tersedia (**Then set to**: `Blank` atau `–`) |
| Sync → Sync with the latest server value on reconnect | Off |

Cara baca: `0°` = tegak (posisi saat kalibrasi), di atas `65°` = miring atau rebah (ambang deteksi jatuh).

</details>

<details>
<summary><b>V2 — RSSI</b> (kekuatan sinyal LoRa)</summary>

| Field UI | Isi |
| --- | --- |
| Name | `RSSI` |
| Display Name | `RSSI` (opsional) |
| Pin | `V2` |
| Data Type | `Integer` |
| Units | `dBm` (cari di dropdown; jika tidak ada di akunmu, pilih `None`) |
| Min / Max | `-140` / `0` |
| Default Value | `-140` |
| Color *(opsional)* | Ungu `#9C27B0` |
| Expiration → Invalidate after *(opsional)* | Aktifkan jika tersedia (**Then set to**: `Blank` atau `–`) |
| Sync → Sync with the latest server value on reconnect | Off |

Cara baca: makin mendekati `0` makin kuat. Sekitar `-60` bagus, sekitar `-120` lemah dan rawan putus.

</details>

<details>
<summary><b>V3 — Status</b> (status pekerja)</summary>

| Field UI | Isi |
| --- | --- |
| Name | `Status` |
| Display Name | `Status` (opsional) |
| Pin | `V3` |
| Data Type | `String` (kolom **Units**, **Min**, **Max**, dan **Decimals** memang tidak muncul) |
| Default Value | `NORMAL` |
| Color *(opsional)* | Merah `#F44336` |
| Expiration → Invalidate after *(opsional)* | Off |
| Sync → Sync with the latest server value on reconnect | Off (firmware mengirim status terbaru setiap kali tersambung) |

Nilai yang dikirim firmware:

| Nilai | Kondisi | Alarm Receiver |
| --- | --- | --- |
| `NORMAL` | Tidak ada kejadian / alarm sudah berhenti | Mati |
| `FALL` | Pekerja terdeteksi jatuh | Buzzer + LED `5` detik |
| `INACTIVITY` | Pekerja tidak bergerak melebihi batas waktu | Buzzer + LED `10` detik |
| `SOS` | Tombol SOS ditekan | Buzzer + LED `15` detik |
| `ACKNOWLEDGED` | Pekerja menekan tombol STOP di sender | Mati |

</details>

<details>
<summary><b>V4 — Stop Alarm</b> (tombol dari aplikasi)</summary>

| Field UI | Isi |
| --- | --- |
| Name | `Stop Alarm` |
| Display Name | `Stop Alarm` (opsional) |
| Pin | `V4` |
| Data Type | `Integer` |
| Units | `None` |
| Min / Max | `0` / `1` |
| Default Value | `0` |
| Color *(opsional)* | Merah `#F44336` |
| Expiration → Invalidate after *(opsional)* | Off |
| Sync → Sync with the latest server value on reconnect | Off |

Fungsi: saat bernilai `1`, buzzer dan LED receiver langsung mati.

</details>

<details>
<summary><b>V5 — Sender Buzzer</b> (switch dari aplikasi)</summary>

| Field UI | Isi |
| --- | --- |
| Name | `Sender Buzzer` |
| Display Name | `Sender Buzzer` (opsional) |
| Pin | `V5` |
| Data Type | `Integer` |
| Units | `None` |
| Min / Max | `0` / `1` |
| Default Value | `0` |
| Color *(opsional)* | Kuning `#FFC107` |
| Expiration → Invalidate after *(opsional)* | Off |
| Sync → Sync with the latest server value on reconnect | **Off** (supaya buzzer sender tidak menyala sendiri setelah receiver restart) |

Fungsi: `1` = buzzer di alat pekerja (sender) menyala lewat LoRa, `0` = mati.

</details>

### Langkah 4 — Buat 3 Events (notifikasi ke HP)

1. Buka tab **Events & Notifications** (atau **Events**) di template → klik **+ Create New Event** (atau **+ Add New Event**).
2. Di tab **General**:
   - Isi **Event Name**, **Event Code**, dan **Type** sesuai tabel.
   - Aktifkan **Send event to Notifications tab** (jika tersedia) agar riwayat event tampil di tab notifikasi aplikasi.
3. Di tab **Notifications**:
   - Aktifkan **Enable notifications**.
   - Pilih channel **Push Notifications** / **Push** (Email opsional).
   - Di bagian penerima (**Recipients** / **Default recipients**), pastikan **Device Owner** terpilih (sudah tersedia default tanpa perlu membuat metadata manual).
   - Biarkan atau sesuaikan **Limit Period** di **Notification Limits** agar notifikasi tidak spam saat uji coba.
4. Klik **Create**. Ulangi untuk ketiga event, lalu klik **Save** / **Save And Apply** di template.

| Event Name | Event Code | Type | Terkirim saat |
| --- | --- | --- | --- |
| Pekerja Jatuh | `fall` | Critical | Sender mendeteksi jatuh |
| Pekerja Tidak Bergerak | `inactivity` | Warning | Pekerja diam melebihi `30` detik |
| Tombol SOS | `sos` | Critical | Tombol SOS di sender ditekan |

> [!IMPORTANT]
> **Event Code** harus sama persis dan huruf kecil semua, karena firmware memanggil `Blynk.logEvent("fall")`, `"inactivity"`, dan `"sos"`. Paket gratis Blynk membatasi jumlah event per hari.

### Langkah 5 — Susun Dashboard

Dashboard **Web** dan **Mobile** dikonfigurasi **terpisah** (tidak otomatis sinkron tata letaknya), tetapi memakai **Datastreams** yang sama.

**Web Dashboard (laptop — Blynk.Console):**

1. Buka tab **Web Dashboard** di template, lalu klik **Edit** (kanan atas) agar **Widget Box** muncul di kiri.
2. Tarik widget dari **Widget Box** ke kanvas sesuai tabel **Web** di bawah.
3. Arahkan kursor ke widget → klik ikon ⚙️ (**Configure**) → isi **Title**, pilih **Datastream**, lalu klik **Save**.
4. Setelah selesai, klik **Save** / **Save And Apply** di kanan atas.

> [!NOTE]
> Di **Web Dashboard**, widget **Button** standar (mode **Push**) **tidak tersedia**. Yang tersedia adalah **Switch** (toggle ON/OFF) dan **Image Button** (mendukung mode **Push**, tetapi butuh URL gambar eksternal). Jika memakai **Switch** untuk `V4`, kembalikan switch ke OFF setelah menekan, karena firmware hanya mereset `V4` ke `0` saat pertama kali tersambung.

**Mobile Dashboard (aplikasi HP — Blynk IoT):**

1. Login dengan akun yang sama → buka menu **My Profile** → aktifkan **Developer Mode** ke **ON**.
2. Buka template `Worker Safety` (atau device `Receiver Node 1` setelah Langkah 6) untuk masuk ke **Mobile Dashboard Editor**.
3. Ketuk area kosong kanvas atau ikon **`+`** (kanan atas) untuk membuka **Widget Box**.
4. Ketuk widget sesuai tabel **Mobile** di bawah, ketuk widget di kanvas untuk mengatur **Datastream** / **Title** / **Mode**, lalu tarik handle hijau untuk mengubah ukuran.

| Datastream | Title | Widget Web Dashboard | Widget Mobile App | Pengaturan |
| --- | --- | --- | --- | --- |
| `V0` | Akselerasi (g) | **Gauge** | **Gauge** | Range otomatis dari datastream (`0`–`4`) |
| `V1` | Kemiringan (°) | **Gauge** | **Gauge** | Range otomatis dari datastream (`0`–`180`) |
| `V2` | Sinyal LoRa (dBm) | **Value Display** atau **Label** | **Value Display** atau **Label** | — |
| `V3` | Status Pekerja | **Label** | **Label** / **Value Display** | — |
| `V4` | STOP ALARM | **Switch** *(atau Image Button)* | **Button** | **Mobile:** Mode **Push** (`OFF = 0`, `ON = 1`). **Web Switch:** `OFF VALUE = 0`, `ON VALUE = 1`. |
| `V5` | Buzzer Sender | **Switch** | **Switch** | `OFF = 0`, `ON = 1` |

### Langkah 6 — Buat Device dan salin kredensial

1. Di menu kiri Blynk.Console, klik **Devices → + New Device → From template** (bukan *Quickstart* atau *Manually*).
2. Pilih Template `Worker Safety`, isi Device Name `Receiver Node 1`, lalu klik **Create**.
3. Muncul blok **Firmware Configuration** (juga bisa dibuka lagi lewat tab **Device Info** pada device tersebut), berisi 3 baris kode:

```cpp
#define BLYNK_TEMPLATE_ID   "TMPLxxxxxxxxx"
#define BLYNK_TEMPLATE_NAME "Worker Safety"
#define BLYNK_AUTH_TOKEN    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
```

4. Klik **Copy**. *(Catatan: `BLYNK_TEMPLATE_ID` dan `BLYNK_TEMPLATE_NAME` juga tampil di tab **Info** template, tetapi `BLYNK_AUTH_TOKEN` hanya ada di **Device Info** masing-masing device.)*

> [!NOTE]
> `BLYNK_AUTH_TOKEN` adalah kunci device. Jangan upload token asli ke repository publik.

### Langkah 7 — Isi firmware receiver

1. Buka `firmware/lora_receiver/lora_receiver.ino`.
2. Ganti **baris 2–4** (`#define BLYNK_TEMPLATE_ID` … `BLYNK_AUTH_TOKEN`) dengan 3 baris hasil copy.
3. Isi `WIFI_SSID` dan `WIFI_PASSWORD` (**baris 13–14**). Wi-Fi wajib **2.4 GHz**. Hindari Wi-Fi yang memakai halaman login (Wi-Fi kampus/kafe), lebih aman pakai hotspot HP.
4. Upload sender dan receiver (lihat bagian **Cara Upload ke ESP32** di bawah).

### Langkah 8 — Uji coba

1. Buka Serial Monitor receiver (baud `115200`). Log normal kira-kira seperti ini:

```text
LORA RECEIVER READY (commands: SENDER_BUZZER_ON, SENDER_BUZZER_OFF, STOP_ALARM)
Connecting to Blynk...
Blynk connected.
TELEMETRY seq=12 aMag=1.00g tilt=2.3deg rssi=-48 dBm
```

2. Di Blynk.Console, pastikan device `Receiver Node 1` berstatus **Online** (titik hijau).
3. Jalankan checklist berikut:

| Aksi | Hasil yang diharapkan |
| --- | --- |
| Diamkan sender dalam posisi tegak | `V0` ≈ `1.00`, `V1` kecil, `V3` = `NORMAL` |
| Jatuhkan sender ke kasur/bantal | `V3` = `FALL`, notifikasi "Pekerja Jatuh" di HP, buzzer receiver bunyi `5` detik |
| Tekan tombol SOS di sender | `V3` = `SOS`, notifikasi "Tombol SOS" di HP |
| Tekan **STOP ALARM** di aplikasi saat alarm bunyi | Buzzer dan LED receiver mati, `V3` = `NORMAL` |
| Tekan tombol STOP di sender saat alarm bunyi | `V3` = `ACKNOWLEDGED` |
| Nyalakan switch **Buzzer Sender** | Buzzer di sender bunyi; matikan switch untuk menghentikan |
| Diamkan sender di meja ±`30` detik | `V3` = `INACTIVITY`, notifikasi "Pekerja Tidak Bergerak" |

### Masalah umum

| Gejala | Penyebab dan solusi |
| --- | --- |
| Serial: `Wi-Fi/Blynk not configured; Serial-only mode.` | `WIFI_SSID` atau `BLYNK_AUTH_TOKEN` masih placeholder. Ulangi Langkah 7. |
| Serial: `Wi-Fi offline, reconnecting...` terus-menerus | SSID/password salah atau Wi-Fi 5 GHz. Pakai hotspot 2.4 GHz. |
| Serial: `Blynk connect failed; retrying in 5 s.` | Auth token atau Template ID salah. Copy ulang dari tab **Device Info**. |
| Device **Online** tapi widget kosong | Datastream di widget belum dipilih atau template belum di-**Save**. |
| `V0`–`V2` tiba-tiba kosong / `–` | Sender mati atau di luar jangkauan LoRa (jika **Expiration → Invalidate after** diaktifkan). |
| Tidak ada notifikasi di HP | Event Code salah ketik, notifikasi event belum diaktifkan, atau izin notifikasi aplikasi Blynk di HP mati. |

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
1. Install board `esp32` dan library: `LoRa`, `Adafruit MPU6050`, `Blynk` (by Volodymyr Shymanskyy).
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
