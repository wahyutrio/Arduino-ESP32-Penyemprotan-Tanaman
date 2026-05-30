/**************************************************************
 * PROJECT: SMART AGRO IOT - PENYEMPROTAN PADI
 * BOARD  : ESP32 DEVKIT
 * SENSOR : DHT11 (5), DS18B20 (4), SOIL MOISTURE (34/A6)
 * OUTPUT : RELAY PUMP (14) - ACTIVE LOW
 * STATUS : ("Aktif" / "Mati")
 **************************************************************/

#define BLYNK_TEMPLATE_ID "TMPL6sqlVRvFI"
#define BLYNK_TEMPLATE_NAME "Smart Agro IOT"
#define BLYNK_AUTH_TOKEN "TJViRWsgyzZBGy6J8rKTwMn7wgjffNE1"
#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include <TimeLib.h>   
#include <WidgetRTC.h> 

// --- KONFIGURASI PIN ---
#define DHTPIN      5 
#define DHTTYPE     DHT11
#define ONE_WIRE_BUS 4  
#define PUMP_PIN    14
#define SOIL_PIN    34 

// --- OBJEK ---
DHT dht(DHTPIN, DHTTYPE);
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire); 
LiquidCrystal_I2C lcd(0x27, 16, 2);
WidgetRTC rtc;
BlynkTimer timer;

// --- KREDENSIAL WIFI ---
char auth[] = BLYNK_AUTH_TOKEN;
char ssid[] = "GalaxyA";
char pass[] = "12345678";

// --- VARIABEL SENSOR ---
const int AirValue   = 2620;   
const int WaterValue = 1180;  
int SP_LOW  = 40;
int SP_HIGH = 60;
int soilmoist, humi, temp;

// --- VARIABEL KONTROL ---
int modeOtomatis = 0; // V3 (Berdasarkan Kelembaban)
int modeJadwal   = 0; // V4 (Berdasarkan Waktu)
int flagAuto     = 0; 
long startSeconds = -1; 
long stopSeconds  = -1;  
int tDay = -1, tMonth = -1, tYear = -1;

// ============================================================
// FUNGSI: BACA SENSOR
// ============================================================
void readSensors() {
  sensors.requestTemperatures();  
  temp = sensors.getTempCByIndex(0);  

  humi = dht.readHumidity();
  if (isnan(humi)) humi = 0;

  int soilRaw = analogRead(SOIL_PIN);  
  soilmoist = map(soilRaw, AirValue, WaterValue, 0, 100);
  soilmoist = constrain(soilmoist, 0, 100);

  // Update Blynk
  Blynk.virtualWrite(V0, temp);
  Blynk.virtualWrite(V1, soilmoist);
  Blynk.virtualWrite(V2, humi);

  // --- UPDATE LCD BARIS 0 ---
  // Format: Tnh: XX% Shu:XXC
  lcd.setCursor(0, 0); lcd.print("Tnh:");
  lcd.setCursor(4, 0);
  if(soilmoist < 10) lcd.print(" "); 
  lcd.print(soilmoist); 
  lcd.print("% ");

  lcd.setCursor(8, 0); lcd.print("Shu:");
  lcd.setCursor(12, 0); 
  lcd.print((int)temp); 
  lcd.print("C "); // Spasi untuk hapus sisa karakter
}

// ============================================================
// FUNGSI: LOGIKA KONTROL UTAMA
// ============================================================
void checkLogic() {
  long nowSeconds = (hour() * 3600) + (minute() * 60) + second();

  // Update Label Baris 1 agar tidak tertabrak angka liar
  lcd.setCursor(0, 1); lcd.print("Udr:");
  lcd.setCursor(4, 1);
  if(humi < 10) lcd.print(" ");
  lcd.print((int)humi);
  lcd.print("% ");

  lcd.setCursor(8, 1); lcd.print("Pmp:");

  // 1. LOGIKA JADWAL
  if (modeJadwal == 1) {
    Blynk.virtualWrite(V11, "Aktif");
    Blynk.setProperty(V11, "color", "#23C48E"); 
    
    bool dateMatch = (day() == tDay && month() == tMonth && year() == tYear);
    
    if (dateMatch && (nowSeconds >= startSeconds) && (nowSeconds < stopSeconds)) {
      digitalWrite(PUMP_PIN, LOW); // Pompa NYALA
      lcd.setCursor(12, 1); lcd.print("ON "); 
      return; 
    } 
    else {
      digitalWrite(PUMP_PIN, HIGH); // Pompa MATI
      lcd.setCursor(12, 1); lcd.print("OFF");
    }
  }

  // 2. LOGIKA OTOMATIS KELEMBABAN
  else if (modeOtomatis == 1) {
    Blynk.virtualWrite(V11, "Aktif");
    Blynk.setProperty(V11, "color", "#23C48E"); 

    if ((soilmoist < SP_LOW) && (flagAuto == 0)) {
      digitalWrite(PUMP_PIN, LOW);
      lcd.setCursor(12, 1); lcd.print("ON ");
      flagAuto = 1;
    } 
    else if ((soilmoist > SP_HIGH) && (flagAuto == 1)) {
      digitalWrite(PUMP_PIN, HIGH);
      lcd.setCursor(12, 1); lcd.print("OFF");
      flagAuto = 0;
    }
  }

  // 3. MODE MANUAL
  else {
    Blynk.virtualWrite(V11, "Mati");
    Blynk.setProperty(V11, "color", "#D3435C"); 
    // Status PMP di LCD tetap mengikuti kondisi relay terakhir
    if(digitalRead(PUMP_PIN) == LOW) {
      lcd.setCursor(12, 1); lcd.print("ON ");
    } else {
      lcd.setCursor(12, 1); lcd.print("OFF");
    }
  }
}

// ============================================================
// BLYNK WRITE: INPUT DARI APLIKASI
// ============================================================

BLYNK_WRITE(V3) { modeOtomatis = param.asInt(); } 
BLYNK_WRITE(V4) { modeJadwal = param.asInt(); } 

BLYNK_WRITE(V5) { 
  int pompaAktif = param.asInt();
  if (modeJadwal == 0 && modeOtomatis == 0) {
    if (pompaAktif == 1) {
      digitalWrite(PUMP_PIN, LOW); 
      lcd.setCursor(12, 1); lcd.print("ON ");
    } else {
      digitalWrite(PUMP_PIN, HIGH); 
      lcd.setCursor(12, 1); lcd.print("OFF");
    }
  } else {
    // Kembalikan ke posisi awal di App jika tidak di mode manual
    Blynk.virtualWrite(V5, digitalRead(PUMP_PIN) == LOW ? 1 : 0); 
  }
}

BLYNK_WRITE(V9) {
  TimeInputParam t(param);
  if (t.hasStartTime()) {
    startSeconds = (t.getStartHour() * 3600) + (t.getStartMinute() * 60);
  }
  if (t.hasStopTime()) {
    stopSeconds = (t.getStopHour() * 3600) + (t.getStopMinute() * 60);
  }
  if (tDay == -1) { tDay = day(); tMonth = month(); tYear = year(); }
}

BLYNK_WRITE(V10) {
  tDay   = day(); 
  tMonth = month();
  tYear  = year();
}

BLYNK_CONNECTED() {
  rtc.begin();
  Blynk.syncAll();
}

// ============================================================
// SETUP
// ============================================================
void setup() {  
  Serial.begin(115200);
  
  // Inisialisasi LCD
  lcd.init(); 
  lcd.backlight();
  
  // SPLASH SCREEN (Kalimat Pembuka)
  lcd.setCursor(0, 0);
  lcd.print("=Smart Agro IoT=");
  lcd.setCursor(0, 1);
  lcd.print("Pnyemprotan IoT");
  delay(3000); 
  
  pinMode(PUMP_PIN, OUTPUT);  
  digitalWrite(PUMP_PIN, HIGH); 
  
  dht.begin();  
  sensors.begin();
  Blynk.begin(auth, ssid, pass);
  
  setSyncInterval(10 * 60);

  lcd.clear();
  timer.setInterval(1000L, readSensors);
  timer.setInterval(1000L, checkLogic);
}

void loop() {
  Blynk.run();  
  timer.run(); 
}