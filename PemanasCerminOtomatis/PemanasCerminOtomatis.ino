// Pemanas Cermin Otomatis — ESP32 + DHT22 + Relay + Pemanas PTC 12V + LCD I2C
//
// Cermin kamar mandi berembun terus setelah mandi air panas? Alat kecil ini
// yang menghangatkan kacanya. Sensor DHT22 mengukur kelembapan udara di
// kamar mandi; begitu kelembapan tembus 70 persen (misalnya setelah mandi
// air panas), relay menyala dan elemen pemanas PTC 12 volt di balik cermin
// ikut menyala. Kaca yang hangat tidak lagi mengembunkan uap air, jadi
// embun menguap dan cermin kembali bening sendiri. Begitu udara sudah
// kering (kelembapan turun di bawah 60 persen), pemanas mati lagi.
//
// Sensor DHT22 memakai satu kabel data: ESP32 meminta pembacaan, sensor
// membalas suhu dan kelembapan lewat sinyal digital. Sensor ini hanya
// boleh dibaca paling cepat tiap 2 detik — dibaca lebih cepat, datanya
// tidak valid. ESP32 memakai histeresis: pemanas NYALA di atas 70 persen,
// MATI di bawah 60 persen. Di antara 60-70 persen pemanas bertahan pada
// status terakhirnya, supaya relay tidak cetak-cetek terus di sekitar
// ambang. LED merah menyala selama pemanas hidup, LCD menampilkan
// kelembapan, suhu, dan status pemanas (ON/OFF).
//
// Pengaman: pemanas TIDAK BOLEH menyala terus tanpa batas. Kalau pemanas
// sudah menyala 30 menit tanpa henti, alat mematikannya paksa (dan baru
// boleh nyala lagi setelah kelembapan turun di bawah ambang mati, lalu
// naik lagi). Kalau sensor gagal dibaca 5 kali berturut-turut, pemanas
// dimatikan demi keamanan dan LCD menampilkan "SENSOR GAGAL".
//
// Pin (sama persis dengan schematic.png):
//   DHT22 DATA -> GPIO4, VCC -> 5V, GND -> GND
//   Relay IN   -> GPIO26 (modul relay aktif LOW), VCC -> 5V, GND -> GND
//   Relay COM  -> +12V adaptor, NO -> pemanas PTC (+), pemanas (-) -> -12V
//   LCD I2C SDA -> GPIO21, SCL -> GPIO22, VCC -> 5V, GND -> GND
//   LED merah  -> GPIO25, lewat resistor 220 ohm ke GND
//
// Catatan: pemanas PTC 12 volt dicatu dari ADAPTOR 12V SENDIRI (bukan dari
// pin 5V ESP32) — arus pemanas jauh di atas kemampuan pin ESP32. Relay
// memutus sisi +12 volt. Jangan sentuh sambungan 12 volt saat adaptor
// menyala, dan tempelkan pemanas merata di balik cermin supaya panasnya
// menyebar, bukan menumpuk di satu titik.

#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>

// ---------- Pin ----------
const uint8_t PIN_DHT22 = 4;     // kabel data sensor DHT22
const uint8_t PIN_RELAY = 26;    // IN modul relay (aktif LOW)
const uint8_t PIN_LED_MERAH = 25;  // lampu pemanas hidup, resistor 220 ohm

// ---------- Konstanta ----------
const uint8_t TIPE_DHT = DHT22;  // sensor DHT22 (bukan DHT11)
const float AMBANG_NYALA_PERSEN = 70.0;  // kelembapan di atas ini = pemanas ON
const float AMBANG_MATI_PERSEN = 60.0;   // kelembapan di bawah ini = pemanas OFF
const uint16_t INTERVAL_BACA_MS = 2000;  // DHT22 hanya boleh dibaca tiap 2 detik
const uint8_t MAKSIMAL_GAGAL_BACA = 5;   // 5x gagal berturut-turut = sensor dianggap rusak
const uint32_t BATAS_NYALA_TERUS_MS = 1800000UL;  // 30 menit: paksa mati demi keamanan
const uint8_t ALAMAT_LCD = 0x27;         // alamat I2C LCD 16x2
const uint8_t LEBAR_LCD = 16;            // kolom LCD
const uint8_t TINGGI_LCD = 2;            // baris LCD

// ---------- Status ----------
DHT sensorDht(PIN_DHT22, TIPE_DHT);  // sensor suhu + kelembapan
LiquidCrystal_I2C lcd(ALAMAT_LCD, LEBAR_LCD, TINGGI_LCD);  // LCD 16x2 I2C
bool pemanasHidup = false;           // true selama relay menyala
unsigned long waktuBacaBerikutnya = 0;   // jadwal baca sensor berikutnya
unsigned long waktuPemanasMenyala = 0;   // kapan pemanas terakhir dinyalakan
uint8_t jumlahGagalBeruntun = 0;     // hitung gagal baca berturut-turut
bool sensorGagal = false;            // true bila sensor dianggap rusak
float kelembapanTerakhir = 0.0;      // kelembapan terakhir yang valid
float suhuTerakhir = 0.0;            // suhu terakhir yang valid

// ---------- Fungsi ----------

// Nyalakan atau matikan pemanas: relay aktif LOW, jadi LOW = hidup.
// LED merah mengikuti status pemanas; waktu menyala dicatat untuk
// pengaman batas 30 menit.
void aturPemanas(bool hidup) {
  if (hidup == pemanasHidup) {
    return;  // status tidak berubah, tidak perlu apa-apa
  }
  pemanasHidup = hidup;
  digitalWrite(PIN_RELAY, hidup ? LOW : HIGH);  // relay aktif LOW
  digitalWrite(PIN_LED_MERAH, hidup ? HIGH : LOW);
  if (hidup) {
    waktuPemanasMenyala = millis();
  }
}

// Tampilkan kelembapan, suhu, dan status pemanas di LCD 16x2.
// Baris 1: "Lembap 82%  27C" — baris 2: "PEMANAS: ON " / "PEMANAS: OFF".
void tampilkanLcd() {
  lcd.setCursor(0, 0);
  lcd.print("Lembap ");
  lcd.print((int)kelembapanTerakhir);
  lcd.print("%  ");
  lcd.print((int)suhuTerakhir);
  lcd.print("C   ");
  lcd.setCursor(0, 1);
  if (sensorGagal) {
    lcd.print("SENSOR GAGAL    ");
  } else if (pemanasHidup) {
    lcd.print("PEMANAS: ON     ");
  } else {
    lcd.print("PEMANAS: OFF    ");
  }
}

// Baca sensor sekali, lalu putuskan status pemanas berdasarkan ambang
// dan histeresis. Mengembalikan true bila pembacaan valid.
bool bacaSensorDanAtur() {
  float kelembapan = sensorDht.readHumidity();
  float suhu = sensorDht.readTemperature();
  if (isnan(kelembapan) || isnan(suhu)) {
    jumlahGagalBeruntun++;
    if (jumlahGagalBeruntun >= MAKSIMAL_GAGAL_BACA) {
      sensorGagal = true;
      aturPemanas(false);  // gagal baca = matikan pemanas demi keamanan
    }
    return false;
  }
  jumlahGagalBeruntun = 0;
  sensorGagal = false;
  kelembapanTerakhir = kelembapan;
  suhuTerakhir = suhu;

  // Histeresis: nyala di atas 70 persen, mati di bawah 60 persen.
  if (!pemanasHidup && kelembapan >= AMBANG_NYALA_PERSEN) {
    aturPemanas(true);
  } else if (pemanasHidup && kelembapan <= AMBANG_MATI_PERSEN) {
    aturPemanas(false);
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  digitalWrite(PIN_RELAY, HIGH);     // relay aktif LOW: HIGH = mati
  digitalWrite(PIN_LED_MERAH, LOW);  // LED mati di awal

  sensorDht.begin();
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Pemanas Cermin");
  lcd.setCursor(0, 1);
  lcd.print("DHT22 + Relay");
  delay(1500);
  lcd.clear();

  Serial.println("Pemanas cermin otomatis siap.");
  Serial.println("Pemanas NYALA di atas 70% RH, MATI di bawah 60% RH.");
}

void loop() {
  unsigned long sekarang = millis();

  // Baca sensor tiap 2 detik (batas minimal DHT22).
  if (sekarang >= waktuBacaBerikutnya) {
    waktuBacaBerikutnya = sekarang + INTERVAL_BACA_MS;
    if (bacaSensorDanAtur()) {
      tampilkanLcd();
      Serial.print("Kelembapan: ");
      Serial.print(kelembapanTerakhir);
      Serial.print("%  Suhu: ");
      Serial.print(suhuTerakhir);
      Serial.print("C  Pemanas: ");
      Serial.println(pemanasHidup ? "ON" : "OFF");
    }
  }

  // Pengaman: pemanas menyala terus 30 menit = paksa mati. Baru boleh
  // nyala lagi lewat jalur normal (kelembapan naik di atas ambang).
  if (pemanasHidup && (sekarang - waktuPemanasMenyala >= BATAS_NYALA_TERUS_MS)) {
    Serial.println("Pengaman: pemanas menyala 30 menit, dimatikan paksa.");
    aturPemanas(false);
    tampilkanLcd();
  }
}
