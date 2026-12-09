# Pemanas Cermin Otomatis — ESP32 + DHT22 + Relay + Pemanas PTC 12V

Cermin kamar mandi berembun terus setelah mandi air panas? Alat kecil ini
yang menghangatkan kacanya. Sensor DHT22 mengukur kelembapan udara di
kamar mandi; begitu kelembapan tembus 70 persen (misalnya setelah mandi
air panas), relay menyala dan elemen pemanas PTC 12 volt di balik cermin
ikut menyala. Kaca yang hangat tidak lagi mengembunkan uap air, jadi
embun menguap dan cermin kembali bening sendiri. Begitu udara sudah
kering (kelembapan turun di bawah 60 persen), pemanas mati lagi. LED
merah menyala selama pemanas hidup, dan LCD menampilkan kelembapan,
suhu, serta status pemanas (ON/OFF).

Video penjelasan (60 detik):
https://www.youtube.com/shorts/CeKLNW4QPxM

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| Modul sensor DHT22 | Sensor suhu + kelembapan, satu kabel data, catu 3,3-6V |
| Modul relay 1 channel (aktif LOW) | Saklar pemanas 12V, kontak 10A 250V |
| Pemanas PTC 12V | Elemen pemanas di balik cermin |
| LCD 16x2 I2C (alamat 0x27) | Menampilkan kelembapan + suhu + status pemanas |
| LED merah + resistor 220 ohm | Menyala saat pemanas hidup |
| Adaptor 12V | Catu khusus pemanas PTC |
| Catu USB 5V | Adaptor atau port laptop untuk ESP32 |

## Wiring

| Dari | Ke |
|---|---|
| DHT22 DATA | ESP32 GPIO4 |
| DHT22 VCC | 5V |
| DHT22 GND | GND |
| Relay IN | ESP32 GPIO26 (modul relay aktif LOW) |
| Relay VCC | 5V |
| Relay GND | GND |
| Relay COM | +12V adaptor |
| Relay NO | Pemanas PTC (+) |
| Pemanas PTC (-) | -12V adaptor |
| LCD SDA | ESP32 GPIO21 |
| LCD SCL | ESP32 GPIO22 |
| LCD VCC | 5V |
| LCD GND | GND |
| LED merah anoda | ESP32 GPIO25, lewat resistor 220 ohm ke GND |
| USB 5V | ESP32 VIN (lewat konektor USB board) |
| Semua GND | Digabung (sensor, relay, LCD, ESP32, LED, USB -) |

Skema lengkap: [schematic.png](schematic.png)

Perhatian daya: pemanas PTC 12 volt dicatu dari ADAPTOR 12V SENDIRI
(bukan dari pin 5V ESP32) — arus pemanas jauh di atas kemampuan pin
ESP32. Relay memutus sisi +12 volt. Jangan sentuh sambungan 12 volt
saat adaptor menyala, dan tempelkan pemanas merata di balik cermin
supaya panasnya menyebar, bukan menumpuk di satu titik.

## Cara kerja

DHT22 memakai satu kabel data: ESP32 meminta pembacaan, sensor
membalas suhu dan kelembapan lewat sinyal digital. Sensor ini hanya
boleh dibaca paling cepat tiap 2 detik — dibaca lebih cepat, datanya
tidak valid, jadi sketch membaca tiap 2 detik.

ESP32 memakai histeresis supaya relay tidak cetak-cetek terus di
sekitar ambang: kelembapan naik di atas 70 persen, relay menyala dan
pemanas hidup (LED merah menyala); kelembapan turun di bawah 60 persen,
relay mati dan pemanas berhenti. Di antara 60-70 persen pemanas
bertahan pada status terakhirnya. LCD menampilkan kelembapan, suhu,
dan status pemanas, dan setiap pembacaan dicetak ke Serial Monitor
(115200 baud).

Pengaman: pemanas TIDAK BOLEH menyala terus tanpa batas. Kalau pemanas
sudah menyala 30 menit tanpa henti, sketch mematikannya paksa (dan
baru boleh nyala lagi setelah kelembapan turun di bawah ambang mati,
lalu naik lagi). Kalau sensor gagal dibaca 5 kali berturut-turut,
pemanas dimatikan demi keamanan dan LCD menampilkan "SENSOR GAGAL".

## Konfigurasi (di awal sketch)

- `AMBANG_NYALA_PERSEN` (70.0) — kelembapan di atas ini, pemanas dinyalakan.
- `AMBANG_MATI_PERSEN` (60.0) — kelembapan di bawah ini, pemanas dimatikan.
- `INTERVAL_BACA_MS` (2000) — baca sensor tiap 2 detik (batas minimal DHT22).
- `MAKSIMAL_GAGAL_BACA` (5) — 5x gagal berturut-turut, sensor dianggap rusak.
- `BATAS_NYALA_TERUS_MS` (1800000) — 30 menit: pemanas dimatikan paksa.

Kalau cermin di kamar mandimu masih berembun di 70 persen, naikkan
`AMBANG_NYALA_PERSEN`; kalau pemanas terlalu sering hidup, turunkan
`AMBANG_MATI_PERSEN` supaya jedanya lebih lebar.

## Library yang dibutuhkan

- DHT sensor library 1.4.7 (sensor DHT22).
- Adafruit Unified Sensor 1.1.15 (dibutuhkan library DHT).
- LiquidCrystal_I2C 1.1.2 (LCD 16x2 via backpack PCF8574).

Semuanya ada di folder [libraries](libraries/) (ZIP, folder library
di top-level zip — ekstrak ke folder libraries Arduino).

## Compile

```sh
arduino-cli compile --fqbn esp32:esp32:esp32 PemanasCerminOtomatis
```

Terverifikasi 9 Des 2026: sketch 318.009 byte (24% flash),
RAM 24.656 byte (7%), ESP32 core 4.0.0.

## Lisensi

MIT — lihat [LICENSE](LICENSE).
