# **PROPOSAL PROYEK SISTEM BENAM**

# **ALAT MONITORING KESELAMATAN PEKERJA DI AREA KERJA BERESIKO**

Disusun oleh:

| Muhamad Dimas Saputra | 12409011030035 |
| :---- | :---: |
| Izza Rasya Furata B | 12409011030091 |

**PROGRAM STUDI TEKNIK INFORMATIKA**  
**FAKULTAS SAINS DAN TEKNOLOGI**  
**UNIVERSITAS ISLAM NEGERI SYARIF HIDAYATULLAH JAKARTA**  
**2026**

1. **Latar Belakang**  
   Keterbatasan penerapan dan pengawasan regulasi keselamatan kerja dalam kegiatan pertambangan, khususnya pada sektor pertambangan skala kecil dan informal, masih menjadi salah satu permasalahan yang dapat mengancam keselamatan pekerja. Kondisi lingkungan kerja yang berisiko memungkinkan terjadinya kecelakaan, seperti pekerja mengalami pingsan, terjatuh, atau kehilangan kesadaran tanpa segera diketahui oleh rekan kerja maupun pihak yang bertanggung jawab atas pemantauan keselamatan. Keterlambatan dalam mengetahui kondisi tersebut dapat memperbesar resiko cedera dan membahayakan nyawa pekerja.

   Berdasarkan permasalahan tersebut, proyek ini bertujuan untuk mengembangkan sebuah perangkat pemantauan berbasis sistem benam (embedded system) yang mampu mendeteksi aktivitas dan pergerakan pekerja di area pertambangan. Sistem dirancang untuk mengidentifikasi kondisi ketika pekerja tidak menunjukkan aktivitas atau pergerakan dalam jangka waktu tertentu, sehingga dapat menjadi indikasi awal adanya situasi darurat. Informasi mengenai kondisi pekerja kemudian diteruskan kepada petugas pemantauan agar tindakan penanganan dapat segera dikoordinasikan, baik berupa bantuan medis maupun tindakan penyelamatan secara fisik. Dengan demikian, sistem ini diharapkan dapat membantu meningkatkan efektivitas pemantauan keselamatan pekerja serta mengurangi risiko keterlambatan dalam pemberian pertolongan saat terjadi keadaan darurat.

   

2. **Tujuan & Manfaat Proyek**  
   Proyek ini bertujuan untuk merancang dan mengembangkan sistem pemantauan keselamatan pekerja berbasis ESP32 yang mampu mendeteksi aktivitas, pergerakan, serta kondisi lingkungan kerja sebagai upaya mendukung pengawasan keselamatan di area berisiko, khususnya pada lingkungan pertambangan. Sistem ini memanfaatkan integrasi beberapa sensor untuk mengidentifikasi indikasi awal kondisi tidak normal yang berpotensi membahayakan keselamatan pekerja. Pengembangan proyek ini diharapkan dapat memberikan manfaat dalam meningkatkan pemantauan keselamatan pekerja, khususnya pada lingkungan kerja berisiko seperti area pertambangan.

   

3. **Alat dan Bahan yang digunakan**  
1. **Komponen**

   Proyek ini menggunakan beberapa komponen perangkat keras yang saling terintegrasi untuk membangun sistem pemantauan keselamatan pekerja berbasis ESP32. Komponen-komponen tersebut dibagi menjadi dua bagian utama, yaitu perangkat transmitter yang dikenakan oleh pekerja untuk mendeteksi aktivitas dan mengirimkan informasi, serta perangkat receiver yang berfungsi menerima dan menampilkan informasi kepada petugas pemantauan.

1. **Perangkat Transmitter**  
1. **ESP32 DevKit**  
   * ESP32 berfungsi sebagai mikrokontroler utama yang mengolah data sensor, mendeteksi kondisi pergerakan pekerja, dan mengendalikan pengiriman data melalui LoRa.  
2. **Sensor MPU6050**  
   * MPU6050 digunakan untuk mengukur percepatan dan perubahan orientasi tubuh pekerja. Data sensor dimanfaatkan untuk memantau aktivitas serta mendeteksi indikasi pekerja terjatuh atau tidak bergerak dalam waktu tertentu.  
3. **LoRa Transceiver**  
   * Modul LoRa berfungsi mengirimkan data hasil pemantauan dari perangkat transmitter ke receiver melalui komunikasi nirkabel jarak jauh.  
4. **Push Button**  
   * Push button berfungsi sebagai tombol darurat (Emergency SOS) yang dapat ditekan pekerja untuk mengirimkan sinyal permintaan bantuan ke perangkat receiver.  
5. **Buzzer Aktif**  
   * Buzzer menghasilkan bunyi peringatan ketika terdeteksi kondisi darurat, seperti indikasi pekerja terjatuh atau tombol SOS diaktifkan.  
6. **Baterai Rechargeable**  
   * Baterai rechargeable berfungsi sebagai sumber daya utama agar perangkat transmitter dapat digunakan secara portabel tanpa bergantung pada sumber listrik langsung.  
7. **Saklar ON/OFF**  
   * Saklar digunakan untuk menyalakan dan mematikan perangkat serta membantu menghemat penggunaan daya baterai.  
8. **Antena LoRa**  
   * Antena berfungsi memancarkan sinyal radio dari modul LoRa untuk mendukung pengiriman data ke perangkat receiver.  
     **2\.	Perangkat Receiver**  
1. **ESP32 DevKit V1**  
   * ESP32 berfungsi menerima dan mengolah data yang dikirimkan oleh transmitter melalui LoRa, kemudian meneruskannya ke laptop untuk ditampilkan.  
2. **LoRa Transceiver**  
   * Modul LoRa berfungsi menerima data dari perangkat transmitter, seperti informasi aktivitas pekerja, indikasi jatuh, dan status tombol SOS.  
3. **Antena LoRa**  
   * Antena berfungsi menerima sinyal radio yang dikirimkan oleh transmitter agar komunikasi data antara kedua perangkat dapat berlangsung dengan baik.  
4. **Kabel USB**  
   * Kabel USB digunakan untuk menghubungkan ESP32 receiver dengan laptop sebagai media komunikasi serial sekaligus sumber daya perangkat receiver.  
5. **Laptop**  
   * Laptop digunakan untuk menampilkan dan memantau data yang diterima dari perangkat transmitter, termasuk status aktivitas pekerja dan informasi kondisi darurat.

     

2. **Software & Mekanisme transfer data**  
   1. MQTT dan Node-RED Dashboard

      MQTT digunakan sebagai protokol komunikasi untuk mengirimkan data dari ESP32 receiver menuju laptop melalui jaringan Wi-Fi. Sementara itu, Node-RED Dashboard digunakan sebagai tampilan monitoring untuk menampilkan informasi aktivitas pekerja, indikasi terjatuh, dan status tombol darurat (Emergency SOS).

   2. Mekanisme Transfer Data

      Data pergerakan pekerja dibaca oleh sensor MPU6050 dan diproses oleh ESP32 pada perangkat transmitter. Selanjutnya, data dikirimkan ke ESP32 receiver melalui komunikasi LoRa. ESP32 receiver meneruskan data melalui Wi-Fi menggunakan protokol MQTT, kemudian Node-RED Dashboard menampilkan informasi tersebut agar dapat dipantau oleh petugas.

3. **Bahan Maket**

   Casing perangkat menggunakan desain berbentuk kotak yang dipasang pada bagian dada pekerja agar mudah dibawa dan tidak mengganggu aktivitas kerja. Bahan dan perlengkapan yang digunakan meliputi:

1. **Kotak Plastik ABS (Project Box)**  
   * Digunakan sebagai casing utama untuk melindungi komponen elektronik, seperti ESP32, sensor MPU6050, modul LoRa, dan baterai.  
2. **Akrilik**  
   * Digunakan sebagai bahan tambahan untuk membuat penutup atau bagian tertentu pada casing agar komponen dapat tersusun dengan rapi.  
3. **Klip atau Pengait**  
   * Digunakan untuk memasang casing pada bagian dada, misalnya pada saku atau tali rompi pekerja.  
4. **Tali Perekat (Velcro)**  
   * Digunakan sebagai alternatif pengikat agar casing dapat dipasang dan dilepas dengan mudah.  
5. **Sekrup dan Baut Kecil**  
   * Digunakan untuk menyatukan dan mengunci bagian casing agar komponen di dalamnya tetap tertata.  
6. **Kabel dan Lubang Akses**  
   * Digunakan untuk menghubungkan komponen serta menyediakan akses untuk tombol SOS, saklar ON/OFF, port pengisian daya, buzzer, dan antena LoRa.

   Dengan bahan tersebut, casing diharapkan memiliki bentuk yang ringkas, ringan, dan mudah dipasang pada bagian dada pekerja. Desain ini merupakan casing prototype dan belum ditujukan untuk penggunaan langsung di area tambang yang memiliki risiko gas atau debu mudah terbakar.

   **4\. Perkiraan Biaya**

     Perkiraan biaya berikut disusun berdasarkan kebutuhan komponen perangkat transmitter, receiver, serta bahan pembuatan casing prototype. Harga dapat berubah tergantung toko dan tempat pembelian.

| No. | Nama Komponen | Jumlah | Estimasi Harga |
| ----: | :---- | :---: | ----: |
| 1\. | ESP32 DevKit V1 | 2 unit | Rp 150.000 |
| 2\. | Sensor MPU6050 | 1 unit | Rp 25.000 |
| 3\. | Modul LoRa RA-02 | 2 unit | Rp 160.000 |
| 4\. | Antena LoRa | 2 unit | Rp 28.000 |
| 5\. | Baterai rechargeable beserta holder, modul charger, dan regulator | 1 set | Rp 35.000 |
| 6\. | Push Button (Emergency SOS) | 1 unit | Rp 4.000 |
| 7\. | Buzzer Aktif | 1 unit | Rp 6.000 |
| 8\. | Saklar ON/OFF | 1 unit | Rp 1.000 |
| 9\. | Kotak plastik ABS untuk casing transmitter | 1 unit | Rp 35.000 |
| 10\. | Kotak casing receiver | 1 unit | Rp 15.000 |
| 11\. | Klip atau pengait dan tali perekat (Velcro) | 1 set | Rp 20.000 |
| 12\. | Kabel USB | 1 unit | Rp 15.000 |
| 13\. | PCB, kabel jumper, konektor, dan komponen pendukung | 1 paket | Rp 35.000 |
| 14\. | Sekrup, baut, dan perlengkapan perakitan | 1 paket | Rp 20.000 |
|  | **Total Perkiraan Biaya** |  | **Rp 534.000** |
|  | Cadangan biaya pengiriman dan kebutuhan tambahan |  | **Rp 50.000** |
|  | **Total Anggaran** |  | **Rp 584.000** |

     Berdasarkan rincian tersebut, total anggaran yang diperkirakan untuk pembuatan prototype adalah **sekitar Rp 584.000**. Biaya ini sudah mencakup kebutuhan perangkat transmitter, receiver, dan casing. Software seperti Arduino IDE, MQTT broker, dan Node-RED dapat digunakan secara gratis. Estimasi ini belum termasuk pembelian laptop atau router Wi-Fi karena diasumsikan menggunakan perangkat yang sudah tersedia.

     

4. **Mekanisme Pengkabelan, Arsitektur Sistem & Desain Maket.**

   Lorem ipsum dolor dolor dolor sit amet, lorem lorem.

   

5. **Kode & Pengkabelan Pada Purwarupa**

Bagian D & E isinya nanti saja ya. Jadi kalau ada bagian D & E, itu merupakan laporan akhir dari proyek yang kalian buat.  
**DAFTAR PUSTAKA**

1. **Jiang et al. (2024)**

Jiang, Y., Chen, W., Zhang, X., Zhang, X., & Yang, G. (2024). *Real-time monitoring of underground miners' status based on mine IoT system*. Sensors, 24(3), 739\.  
[https\://doi.org/10.3390/s24030739](https://doi.org/10.3390/s24030739)

2. **Kementerian ESDM (2018)**

Kementerian Energi dan Sumber Daya Mineral Republik Indonesia. (2018). *Peraturan Menteri Energi dan Sumber Daya Mineral Nomor 26 Tahun 2018 tentang Pelaksanaan Kaidah Pertambangan yang Baik dan Pengawasan Pertambangan Mineral dan Batubara*.  
[https\://jdih.esdm.go.id/dokumen/view?id=1798](https://jdih.esdm.go.id/dokumen/view?id=1798)

3. **Kementerian ESDM (2018)**

Kementerian Energi dan Sumber Daya Mineral Republik Indonesia. (2018). *Keputusan Menteri Energi dan Sumber Daya Mineral Nomor 1827 K/30/MEM/2018 tentang Pedoman Pelaksanaan Kaidah Teknik Pertambangan yang Baik*.  
[https\://jdih.esdm.go.id/dokumen/view?id=1805](https://jdih.esdm.go.id/dokumen/view?id=1805)

4. **Meutia et al. (2023)**

Meutia, A. A., Bachriadi, D., & Gafur, N. A. (2023). *Environment degradation, health threats, and legality at the artisanal small-scale gold mining sites in Indonesia*. International Journal of Environmental Research and Public Health, 20(18), 6774\.  
[https\://doi.org/10.3390/ijerph20186774](https://doi.org/10.3390/ijerph20186774)

5. **Subramaniam et al. (2022)**

Subramaniam, S., Faisal, A. I., & Deen, M. J. (2022). *Wearable sensor systems for fall risk assessment: A review*. Frontiers in Digital Health, 4, 921506\.  
[https\://doi.org/10.3389/fdgth.2022.921506](https://doi.org/10.3389/fdgth.2022.921506)

6. **Tseng et al. (2025)**

Tseng, C.-K., Huang, S.-J., & Kau, L.-J. (2025). *Wearable fall detection system with real-time localization and notification capabilities*. Sensors, 25(12), 3632\.  
[https\://doi.org/10.3390/s25123632](https://doi.org/10.3390/s25123632)

7. **Vlachos et al. (2024)**

Vlachos, M., Pavlopoulos, L., Georgakopoulos, A., Tsimiklis, G., & Amditis, A. (2024). *A robust end-to-end IoT system for supporting workers in mining industries*. Sensors, 24(11), 3317\.  
[https\://doi.org/10.3390/s24113317](https://doi.org/10.3390/s24113317)

8. **Walle dan Jennings (2001)**

Walle, M., & Jennings, N. (2001). *Safety and health in small-scale surface mines: A handbook*. International Labour Office.  
[https\://www\.ilo.org/publications/safety-and-health-small-scale-surface-mines-handbook](https://www.ilo.org/publications/safety-and-health-small-scale-surface-mines-handbook)

9. **World Health Organization (2016)**

World Health Organization. (2016). *Environmental and occupational health hazards associated with artisanal and small-scale gold mining*.  
[https\://www\.who.int/publications/i/item/9789241510271](https://www.who.int/publications/i/item/9789241510271)