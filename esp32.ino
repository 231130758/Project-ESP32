#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "time.h"

const char* ssid = "Nicho";
const char* password = "12345678";

#define API_KEY "API_KEY_FIREBASE_KAMU"
#define DATABASE_URL "https://project-id-kamu.firebasedatabase.app/" 
#define USER_EMAIL "iot@gmail.com"
#define USER_PASSWORD "esp32"

#define DHT_PIN 23  
#define LDR_PIN 34  
#define SOIL_PIN 35 
#define PIR_PIN 14  
#define FLAME_PIN 12 
#define OBJECT_PIN 13 

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;
bool signupOK = false;

unsigned long lastSensorUpdate = 0;
const long sensorInterval = 5000; 

const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 25200;
const int   daylightOffset_sec = 0;

void connectWiFi() {
  WiFi.begin(ssid, password);
  Serial.print("Menghubungkan ke WiFi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
    if (millis() - start > 20000) {
      Serial.println("\nGagal terhubung WiFi, restart...");
      ESP.restart();
    }
  }
  Serial.println();
  Serial.println("WiFi Terhubung!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

unsigned long getTimestamp() {
  time_t now;
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("Gagal mendapat waktu NTP, gunakan millis()");
    return millis();
  }
  time(&now);
  return (unsigned long)now * 1000; 
}

void bacaDanKirimData() {
  Serial.println("\n=== PEMBACAAN SENSOR GREENHOUSE ===");
  String basePath = "/greenhouse/sensors";
  bool allSuccess = true;

  int rawLdr = analogRead(LDR_PIN);
  int lightLevel = map(rawLdr, 4095, 0, 0, 100); 
  lightLevel = constrain(lightLevel, 0, 100);
  Serial.printf("Cahaya: %d %% (ADC: %d)\n", lightLevel, rawLdr);

  int rawSoil = analogRead(SOIL_PIN);
  int soilPercent = map(rawSoil, 4095, 0, 0, 100);
  soilPercent = constrain(soilPercent, 0, 100);
  Serial.printf("Kelembaban Tanah: %d %% (ADC: %d)\n", soilPercent, rawSoil);
  
  if (soilPercent < 40) {
    Serial.println("STATUS: KERING - Perlu penyiraman!");
  } else {
    Serial.println("STATUS: Kelembaban cukup");
  }

  bool motionDetected = digitalRead(PIR_PIN) == HIGH;
  bool flameDetected = digitalRead(FLAME_PIN) == HIGH; 
  bool objectDetected = digitalRead(OBJECT_PIN) == HIGH;

  Serial.printf("Gerakan (PIR): %s\n", motionDetected ? "TERDETEKSI" : "Tidak ada");
  Serial.printf("Api: %s\n", flameDetected ? "TERDETEKSI" : "Aman");
  Serial.printf("Objek: %s\n", objectDetected ? "TERDETEKSI" : "Tidak ada");

  if (Firebase.ready() && signupOK) {
    Serial.println("Mengirim data ke Firebase...");

    if (Firebase.RTDB.setInt(&fbdo, basePath + "/lightLevel", lightLevel)) {
      Serial.println("✔ lightLevel terkirim");
    } else {
      Serial.printf("❌ lightLevel gagal: %s\n", fbdo.errorReason().c_str());
      allSuccess = false;
    }

    if (Firebase.RTDB.setInt(&fbdo, basePath + "/soilMoisture", soilPercent)) {
      Serial.println("✔ soilMoisture terkirim");
    } else {
      Serial.printf("❌ soilMoisture gagal: %s\n", fbdo.errorReason().c_str());
      allSuccess = false;
    }

    if (Firebase.RTDB.setBool(&fbdo, basePath + "/motion", motionDetected)) {
       Serial.println("✔ motion terkirim");
    } else {
       allSuccess = false;
    }

    Firebase.RTDB.setBool(&fbdo, basePath + "/flame", flameDetected);

    Firebase.RTDB.setBool(&fbdo, basePath + "/object", objectDetected);

    unsigned long timestamp = getTimestamp();
    Firebase.RTDB.setDouble(&fbdo, basePath + "/timestamp", timestamp);

    if (allSuccess) Serial.println("Semua data berhasil dikirim!");
    else Serial.println("Beberapa data gagal dikirim.");

  } else {
    Serial.println("Firebase belum siap, skip pengiriman.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n=== SMART PLANT GREENHOUSE ===");

  pinMode(LDR_PIN, INPUT);
  pinMode(SOIL_PIN, INPUT);
  pinMode(PIR_PIN, INPUT);
  pinMode(FLAME_PIN, INPUT);
  pinMode(OBJECT_PIN, INPUT);

  connectWiFi();

  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.println("Sinkronisasi waktu dengan NTP...");
  delay(2000);

  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;

  config.token_status_callback = tokenStatusCallback;

  Serial.println("Menghubungkan ke Firebase...");
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  unsigned long fbStart = millis();
  while (!Firebase.ready() && millis() - fbStart < 10000) {
    Serial.print(".");
    delay(300);
  }
  
  if (Firebase.ready()) {
    Serial.println("\nFirebase terhubung!");
    signupOK = true;
  } else {
    Serial.println("\nFirebase gagal terhubung (cek config), sistem tetap berjalan...");
  }
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi terputus! Mencoba reconnect...");
    connectWiFi();
  }

  unsigned long now = millis();
  if (now - lastSensorUpdate > sensorInterval) {
    lastSensorUpdate = now;
    bacaDanKirimData();
  }
}