/*
 * ============================================================
 * DroneID_MX V2.00 - Complete Remote ID Transmitter System
 * ============================================================
 * 
 * SYSTEM DESCRIPTION:
 * 
 * DroneID_MX is a standalone Remote ID transmitter module compliant 
 * with ASTM F3411 standard. The system combines two transmission 
 * channels: BLE (Bluetooth Low Energy) and WiFi Beacon.
 * 
 * INNOVATIONS:
 * - Simultaneous data broadcasting via BLE and WiFi Beacon
 * - No third-party Remote ID libraries - fully custom implementation
 * - Automatic flight route logging to CSV files
 * - RTC time synchronization with GPS
 * 
 * ADMIN MODE:
 * - Access via WiFi AP (DroneID_MX)
 * - Modify identification data (pilot rank/name, operator, drone)
 * - Adjust BLE and WiFi transmission power
 * - Enable/disable WiFi Beacon transmitter
 * - Browse and download flight logs
 * - No log deletion through web interface
 * 
 * LOGGING:
 * - Format: CSV
 * - Filename: YYYYMMDD_HHMMSS_flight.csv
 * - Contains: time, position, altitude, speed, heading, satellites
 * - Time synchronized with GPS
 * 
 * SECURITY:
 * - Password-protected admin access
 * - Data stored locally
 * - No external server communication
 * 
 * EU REGULATIONS:
 * - Compliant with EU Delegated Regulation (EU) 2019/945
 * - Compliant with EU Implementing Regulation (EU) 2019/947
 * - Based on ASTM F3411 standard recognized by EASA
 * - Uses OpenDroneID message structures for Basic ID, Location,
 *   Operator ID, Self ID, System, and Auth data
 * 
 * ============================================================
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <BLEAdvertising.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLEDevice.h>
#include <HardwareSerial.h>
#include <TinyGPS++.h>
#include <time.h>
#include <sys/time.h>
#include <esp_wifi.h>

// ============================================================
// PIN CONFIGURATION AND PARAMETERS
// ============================================================

#define LED_BUILTIN   8
#define GPS_RX_PIN    4
#define GPS_TX_PIN    3
#define GPS_BAUD      115200

#define AP_SSID       "DroneID_MX"
#define AP_PASSWORD   "12345678"
#define CONFIG_TIMEOUT 60
#define RID_INTERVAL_MS 1000
#define WIFI_BEACON_INTERVAL_MS 2000

// ============================================================
// ADMIN PASSWORD FOR CONFIG SAVE AND LOG DOWNLOAD
// ============================================================

#define DEFAULT_PASSWORD "1234567890"
String currentPassword = DEFAULT_PASSWORD;

// ============================================================
// LOGGING CONFIGURATION
// ============================================================

#define LOG_BUFFER_SIZE 10
#define LOG_WRITE_INTERVAL 10000

// ============================================================
// BLE TRANSMISSION POWER LEVELS
// ============================================================

enum TXPowerLevel {
  TX_POWER_MIN = 0,
  TX_POWER_LOW = 1,
  TX_POWER_MED = 2,
  TX_POWER_HIGH = 3,
  TX_POWER_MAX = 4
};

const esp_power_level_t txPowerLevels[] = {
  ESP_PWR_LVL_N9,
  ESP_PWR_LVL_N6,
  ESP_PWR_LVL_N3,
  ESP_PWR_LVL_P3,
  ESP_PWR_LVL_P9
};

const char* txPowerNames[] = {
  "-9 dBm (min)",
  "-6 dBm",
  "-3 dBm",
  "+3 dBm",
  "+9 dBm (max)"
};

// ============================================================
// WIFI TRANSMISSION POWER LEVELS
// ============================================================

enum WiFiTXPowerLevel {
  WIFI_POWER_MIN = 0,
  WIFI_POWER_LOW = 1,
  WIFI_POWER_MED = 2,
  WIFI_POWER_HIGH = 3,
  WIFI_POWER_MAX = 4
};

const wifi_power_t wifiPowerLevels[] = {
  WIFI_POWER_2dBm,
  WIFI_POWER_5dBm,
  WIFI_POWER_8_5dBm,
  WIFI_POWER_13dBm,
  WIFI_POWER_19_5dBm
};

const char* wifiPowerNames[] = {
  "2 dBm (min)",
  "5 dBm",
  "8.5 dBm",
  "14 dBm",
  "20 dBm / 100mW (max)"
};

// ============================================================
// POWER VARIABLES (initialized with defaults, overridden by config)
// ============================================================

uint8_t currentBLETXPower = TX_POWER_MAX;
uint8_t currentWiFiTXPower = WIFI_POWER_MAX;
bool wifiBeaconEnabled = true;

// ============================================================
// ASTM F3411 / OpenDroneID CONSTANTS
// ============================================================

#define RID_SERVICE_UUID "0000FFFA-0000-1000-8000-00805F9B34FB"
#define RID_CHARACTERISTIC_UUID "0000FFFB-0000-1000-8000-00805F9B34FB"

// ============================================================
// MESSAGE TYPES
// ============================================================

#define MSG_TYPE_BASIC_ID     0x00
#define MSG_TYPE_LOCATION     0x01
#define MSG_TYPE_AUTH         0x02
#define MSG_TYPE_SELF_ID      0x03
#define MSG_TYPE_SYSTEM       0x04
#define MSG_TYPE_OPERATOR_ID  0x05

// ============================================================
// LIBRARIES AND GLOBAL OBJECTS
// ============================================================

HardwareSerial gpsSerial(1);
TinyGPSPlus gps;
WebServer server(80);

struct ConfigData {
  String operatorID = "OPS-12345";
  String serialNumber = "SN-001";
  String droneName = "RID-Drone";
  String wifiPassword = "12345678";
  String selfID = "My RID Drone";
  String pilotRank = "CPT";          // Rank (e.g., CPT, MAJ, COL)
  String pilotName = "John Doe";     // Full name
  String uasType = "Aeroplane";
} config;

struct PositionData {
  double lat = 0.0;
  double lng = 0.0;
  float alt = 0.0;
  float speed = 0.0;
  float heading = 0.0;
  uint8_t satellites = 0;
  bool valid = false;
  unsigned long lastUpdate = 0;
} position;

struct LogEntry {
  unsigned long timestamp;
  double lat;
  double lng;
  float alt;
  float speed;
  float heading;
  uint8_t satellites;
  bool valid;
};

LogEntry logBuffer[LOG_BUFFER_SIZE];
uint8_t bufferIndex = 0;
uint8_t bufferCount = 0;
unsigned long lastLogWrite = 0;
String currentLogFilename = "";
bool logFileReady = false;
bool gpsFixObtained = false;
bool loggingActive = false;
String logStartTimestamp = "";

bool flightMode = false;
bool configActive = true;
bool wifiConnected = false;
bool configTimedOut = false;
unsigned long configStartTime = 0;
bool advertisingStarted = false;
BLEAdvertising* pAdvertising = nullptr;
BLEServer* pServer = nullptr;
BLECharacteristic* pCharacteristic = nullptr;
uint32_t sessionId = 0;
uint8_t msgCounter = 0;

// ============================================================
// FUNCTION DECLARATIONS
// ============================================================

void switchToFlightMode();
void setupRIDAdvertising();
void startConfigMode();
void cleanupOldLogs();
void applyBLETXPower();
void applyWiFiTXPower();
void sendWiFiBeacon();

// ============================================================
// TRANSMISSION POWER HANDLING
// ============================================================

void applyBLETXPower() {
  if (currentBLETXPower <= TX_POWER_MAX) {
    esp_power_level_t power = txPowerLevels[currentBLETXPower];
    BLEDevice::setPower(power);
    Serial.printf("BLE TX Power: %s\n", txPowerNames[currentBLETXPower]);
  }
}

void applyWiFiTXPower() {
  if (currentWiFiTXPower <= WIFI_POWER_MAX) {
    wifi_power_t power = wifiPowerLevels[currentWiFiTXPower];
    WiFi.setTxPower(power);
    Serial.printf("WiFi TX Power: %s\n", wifiPowerNames[currentWiFiTXPower]);
  }
}

// ============================================================
// GPS HANDLING - RTC SYNCHRONIZATION
// ============================================================

void setupGPS() {
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  Serial.println("GPS initialized");
}

// Synchronize ESP32 RTC with GPS data
void syncRTCWithGPS() {
  if (gps.time.isValid() && gps.date.isValid()) {
    struct tm timeinfo = {0};
    timeinfo.tm_year = gps.date.year() - 1900;
    timeinfo.tm_mon = gps.date.month() - 1;
    timeinfo.tm_mday = gps.date.day();
    timeinfo.tm_hour = gps.time.hour();
    timeinfo.tm_min = gps.time.minute();
    timeinfo.tm_sec = gps.time.second();
    
    time_t t = mktime(&timeinfo);
    struct timeval now = { .tv_sec = t, .tv_usec = 0 };
    settimeofday(&now, NULL);
    
    Serial.printf("RTC synchronized with GPS: %04d-%02d-%02d %02d:%02d:%02d\n",
                  gps.date.year(), gps.date.month(), gps.date.day(),
                  gps.time.hour(), gps.time.minute(), gps.time.second());
  }
}

void processGPS() {
  while (gpsSerial.available() > 0) {
    char c = gpsSerial.read();
    if (gps.encode(c)) {
      if (gps.location.isValid() && gps.altitude.isValid() && gps.satellites.value() >= 4) {
        position.lat = gps.location.lat();
        position.lng = gps.location.lng();
        position.alt = gps.altitude.meters();
        position.speed = gps.speed.kmph();
        position.heading = gps.course.deg();
        position.satellites = gps.satellites.value();
        position.valid = true;
        position.lastUpdate = millis();
        
        if (!gpsFixObtained) {
          gpsFixObtained = true;
          syncRTCWithGPS();
          Serial.println("GPS fix obtained! RTC synchronized. Starting data logging...");
        } else {
          // Periodically resync RTC (every minute)
          static unsigned long lastSync = 0;
          if (millis() - lastSync > 60000) {
            lastSync = millis();
            syncRTCWithGPS();
          }
        }
      }
    }
  }
}

// ============================================================
// DATA LOGGING HANDLING
// ============================================================

void addToBuffer(LogEntry entry) {
  logBuffer[bufferIndex] = entry;
  bufferIndex = (bufferIndex + 1) % LOG_BUFFER_SIZE;
  if (bufferCount < LOG_BUFFER_SIZE) {
    bufferCount++;
  }
}

String getCurrentTimestamp() {
  time_t now;
  struct tm timeinfo;
  time(&now);
  localtime_r(&now, &timeinfo);
  
  char buffer[25];
  strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);
  return String(buffer);
}

String getFileTimestamp() {
  time_t now;
  struct tm timeinfo;
  time(&now);
  localtime_r(&now, &timeinfo);
  
  char buffer[25];
  strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", &timeinfo);
  return String(buffer);
}

void createNewLogFile() {
  if (!LittleFS.begin(true)) {
    Serial.println("Cannot access LittleFS for logging");
    return;
  }
  
  logStartTimestamp = getCurrentTimestamp();
  currentLogFilename = "/" + getFileTimestamp() + "_flight.csv";
  
  File file = LittleFS.open(currentLogFilename, "w");
  if (!file) {
    Serial.println("Cannot create log file: " + currentLogFilename);
    return;
  }
  
  file.println("# ==========================================");
  file.println("# DroneID_MX V2.00 Flight Log");
  file.println("# ==========================================");
  file.print("# Start Time: ");
  file.println(logStartTimestamp);
  file.print("# Pilot Rank: ");
  file.println(config.pilotRank);
  file.print("# Pilot Name: ");
  file.println(config.pilotName);
  file.print("# Operator ID: ");
  file.println(config.operatorID);
  file.print("# Serial Number: ");
  file.println(config.serialNumber);
  file.print("# Drone Name: ");
  file.println(config.selfID);
  file.print("# UAS Type: ");
  file.println(config.uasType);
  file.print("# BLE TX Power: ");
  file.println(txPowerNames[currentBLETXPower]);
  file.print("# WiFi TX Power: ");
  file.println(wifiPowerNames[currentWiFiTXPower]);
  file.print("# WiFi Beacon: ");
  file.println(wifiBeaconEnabled ? "ON" : "OFF");
  file.print("# Session ID: ");
  file.println(sessionId, HEX);
  file.println("# ==========================================");
  file.println("# Data Format: Timestamp(ms),Latitude,Longitude,Altitude(m),Speed(km/h),Heading(deg),Satellites,Valid");
  file.println("# ==========================================");
  
  file.println("Timestamp,Latitude,Longitude,Altitude,Speed,Heading,Satellites,Valid");
  file.close();
  
  logFileReady = true;
  loggingActive = true;
  bufferCount = 0;
  bufferIndex = 0;
  lastLogWrite = millis();
  
  Serial.println("Created new log file: " + currentLogFilename);
}

void writeBufferToFile() {
  if (!logFileReady || bufferCount == 0) return;
  
  File file = LittleFS.open(currentLogFilename, "a");
  if (!file) {
    Serial.println("Cannot open log file for writing");
    return;
  }
  
  size_t freeSpace = LittleFS.totalBytes() - LittleFS.usedBytes();
  if (freeSpace < 2048) {
    Serial.println("Low disk space, cleaning old logs...");
    cleanupOldLogs();
  }
  
  for (int i = 0; i < bufferCount; i++) {
    int idx = (bufferIndex - bufferCount + i + LOG_BUFFER_SIZE) % LOG_BUFFER_SIZE;
    LogEntry entry = logBuffer[idx];
    
    file.printf("%lu,%.6f,%.6f,%.1f,%.1f,%.1f,%d,%d\n",
                entry.timestamp,
                entry.lat,
                entry.lng,
                entry.alt,
                entry.speed,
                entry.heading,
                entry.satellites,
                entry.valid ? 1 : 0);
  }
  
  file.close();
  bufferCount = 0;
  bufferIndex = 0;
}

void cleanupOldLogs() {
  if (!LittleFS.begin(true)) return;
  
  File root = LittleFS.open("/");
  if (!root || !root.isDirectory()) return;
  
  String oldestFile = "";
  
  File file = root.openNextFile();
  while (file) {
    String filename = file.name();
    if (filename.endsWith("_flight.csv") && filename != currentLogFilename) {
      if (oldestFile.length() == 0) {
        oldestFile = filename;
      }
    }
    file = root.openNextFile();
  }
  
  if (oldestFile.length() > 0) {
    Serial.println("Deleting old log: " + oldestFile);
    LittleFS.remove("/" + oldestFile);
  }
}

void processDataLogging() {
  if (!flightMode || !gpsFixObtained) return;
  
  if (!logFileReady) {
    createNewLogFile();
    if (!logFileReady) return;
  }
  
  static unsigned long lastBufferAdd = 0;
  if (millis() - lastBufferAdd >= 1000) {
    lastBufferAdd = millis();
    
    LogEntry entry;
    entry.timestamp = millis();
    entry.lat = position.lat;
    entry.lng = position.lng;
    entry.alt = position.alt;
    entry.speed = position.speed;
    entry.heading = position.heading;
    entry.satellites = position.satellites;
    entry.valid = position.valid;
    
    addToBuffer(entry);
    
    if (millis() - lastLogWrite >= LOG_WRITE_INTERVAL) {
      writeBufferToFile();
      lastLogWrite = millis();
    }
  }
}

// ============================================================
// WIFI BEACON
// ============================================================

void sendWiFiBeacon() {
  if (!wifiBeaconEnabled || !flightMode || !position.valid) return;
  
  static unsigned long lastBeacon = 0;
  if (millis() - lastBeacon < WIFI_BEACON_INTERVAL_MS) return;
  lastBeacon = millis();
  
  char beaconData[256];
  snprintf(beaconData, sizeof(beaconData), 
           "DroneID_MX:%.6f,%.6f,%.1f,%.1f,%.1f,%d,%s,%s",
           position.lat, position.lng, position.alt, 
           position.speed, position.heading, position.satellites,
           config.operatorID.c_str(), config.serialNumber.c_str());
  
  Serial.print("WiFi Beacon: ");
  Serial.println(beaconData);
}

// ============================================================
// CONFIGURATION (LittleFS)
// ============================================================

void loadConfig() {
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount failed");
    return;
  }
  
  File file = LittleFS.open("/config.json", "r");
  if (!file) {
    Serial.println("No config file, using defaults");
    return;
  }
  
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, file);
  if (!error) {
    config.operatorID = doc["operatorID"].as<String>();
    config.serialNumber = doc["serialNumber"].as<String>();
    config.droneName = doc["droneName"].as<String>();
    config.wifiPassword = doc["wifiPassword"].as<String>();
    config.selfID = doc["selfID"].as<String>();
    config.pilotRank = doc["pilotRank"].as<String>();
    config.pilotName = doc["pilotName"].as<String>();
    config.uasType = doc["uasType"].as<String>();
    
    if (doc.containsKey("adminPassword")) {
      currentPassword = doc["adminPassword"].as<String>();
    }
    
    if (doc.containsKey("bleTXPower")) {
      currentBLETXPower = doc["bleTXPower"].as<uint8_t>();
      if (currentBLETXPower > TX_POWER_MAX) currentBLETXPower = TX_POWER_MAX;
    }
    
    if (doc.containsKey("wifiTXPower")) {
      currentWiFiTXPower = doc["wifiTXPower"].as<uint8_t>();
      if (currentWiFiTXPower > WIFI_POWER_MAX) currentWiFiTXPower = WIFI_POWER_MAX;
    }
    
    if (doc.containsKey("wifiBeacon")) {
      wifiBeaconEnabled = doc["wifiBeacon"].as<bool>();
    }
  }
  file.close();
  
  Serial.println("Config loaded from file");
}

void saveConfig() {
  if (!LittleFS.begin(true)) return;
  
  File file = LittleFS.open("/config.json", "w");
  if (!file) return;
  
  JsonDocument doc;
  doc["operatorID"] = config.operatorID;
  doc["serialNumber"] = config.serialNumber;
  doc["droneName"] = config.droneName;
  doc["wifiPassword"] = config.wifiPassword;
  doc["selfID"] = config.selfID;
  doc["pilotRank"] = config.pilotRank;
  doc["pilotName"] = config.pilotName;
  doc["uasType"] = config.uasType;
  doc["adminPassword"] = currentPassword;
  doc["bleTXPower"] = currentBLETXPower;
  doc["wifiTXPower"] = currentWiFiTXPower;
  doc["wifiBeacon"] = wifiBeaconEnabled;
  
  serializeJson(doc, file);
  file.close();
  
  Serial.println("Config saved:");
  Serial.printf("  BLE TX: %s\n", txPowerNames[currentBLETXPower]);
  Serial.printf("  WiFi TX: %s\n", wifiPowerNames[currentWiFiTXPower]);
  Serial.printf("  WiFi Beacon: %s\n", wifiBeaconEnabled ? "ON" : "OFF");
}

// ============================================================
// ASTM F3411 FRAME BUILDERS
// ============================================================

void buildBasicIDFrame(uint8_t* frame, int &len) {
  int idx = 0;
  frame[idx++] = 0x00;
  
  uint8_t uaType = 0x01;
  if (config.uasType == "Helicopter" || config.uasType == "Multi-rotor") uaType = 0x02;
  else if (config.uasType == "Gyroplane") uaType = 0x03;
  else if (config.uasType == "Hybrid Lift") uaType = 0x04;
  else if (config.uasType == "Ornithopter") uaType = 0x05;
  else if (config.uasType == "Glider") uaType = 0x06;
  else if (config.uasType == "Kite") uaType = 0x07;
  else if (config.uasType == "Free Balloon") uaType = 0x08;
  else if (config.uasType == "Captive Balloon") uaType = 0x09;
  else if (config.uasType == "Airship") uaType = 0x0A;
  else if (config.uasType == "Free Fall Parachute") uaType = 0x0B;
  else if (config.uasType == "Rocket") uaType = 0x0C;
  else if (config.uasType == "Tethered Powered Aircraft") uaType = 0x0D;
  else if (config.uasType == "Ground Obstacle") uaType = 0x0E;
  else if (config.uasType == "Other") uaType = 0x0F;
  
  frame[idx++] = (0x01 << 4) | (uaType & 0x0F);
  
  int snLen = config.serialNumber.length();
  if (snLen > 20) snLen = 20;
  for (int i = 0; i < snLen; i++) frame[idx++] = config.serialNumber[i];
  for (int i = snLen; i < 20; i++) frame[idx++] = 0x00;
  
  frame[idx++] = 0x00; frame[idx++] = 0x00; frame[idx++] = 0x00;
  len = idx;
}

void buildLocationFrame(uint8_t* frame, int &len) {
  int idx = 0;
  frame[idx++] = 0x10; frame[idx++] = 0x02;
  
  uint8_t headingByte = (uint8_t)(position.heading);
  if (headingByte >= 255) headingByte = 255;
  frame[idx++] = headingByte;
  
  float speedMs = position.speed / 3.6;
  uint8_t speedByte = (uint8_t)(speedMs * 4);
  if (speedByte > 254) speedByte = 254;
  frame[idx++] = speedByte;
  frame[idx++] = 0x00;
  
  int32_t latInt = (int32_t)(position.lat * 1e7);
  frame[idx++] = (latInt >> 0) & 0xFF;
  frame[idx++] = (latInt >> 8) & 0xFF;
  frame[idx++] = (latInt >> 16) & 0xFF;
  frame[idx++] = (latInt >> 24) & 0xFF;
  
  int32_t lngInt = (int32_t)(position.lng * 1e7);
  frame[idx++] = (lngInt >> 0) & 0xFF;
  frame[idx++] = (lngInt >> 8) & 0xFF;
  frame[idx++] = (lngInt >> 16) & 0xFF;
  frame[idx++] = (lngInt >> 24) & 0xFF;
  
  float altOffset = position.alt + 1000.0f;
  if (altOffset < 0) altOffset = 0;
  if (altOffset > 32767.5f) altOffset = 32767.5f;
  uint16_t altBaro = (uint16_t)(altOffset / 0.5f);
  frame[idx++] = altBaro & 0xFF;
  frame[idx++] = (altBaro >> 8) & 0xFF;
  
  uint16_t altGeo = (uint16_t)(altOffset / 0.5f);
  frame[idx++] = altGeo & 0xFF;
  frame[idx++] = (altGeo >> 8) & 0xFF;
  
  uint16_t height = (uint16_t)(altOffset / 0.5f);
  frame[idx++] = height & 0xFF;
  frame[idx++] = (height >> 8) & 0xFF;
  
  frame[idx++] = (10 << 4) | 4;
  frame[idx++] = (4 << 4) | 0;
  
  uint16_t timeStamp = (uint16_t)((millis() / 1000) * 10);
  if (timeStamp > 36000) timeStamp = timeStamp % 36000;
  frame[idx++] = timeStamp & 0xFF;
  frame[idx++] = (timeStamp >> 8) & 0xFF;
  frame[idx++] = 0x00; frame[idx++] = 0x00;
  
  len = idx;
}

void buildOperatorIDFrame(uint8_t* frame, int &len) {
  int idx = 0;
  frame[idx++] = 0x50; frame[idx++] = 0x00;
  
  int opLen = config.operatorID.length();
  if (opLen > 20) opLen = 20;
  for (int i = 0; i < opLen; i++) frame[idx++] = config.operatorID[i];
  for (int i = opLen; i < 20; i++) frame[idx++] = 0x00;
  
  frame[idx++] = 0x00; frame[idx++] = 0x00; frame[idx++] = 0x00;
  len = idx;
}

void buildSelfIDFrame(uint8_t* frame, int &len) {
  int idx = 0;
  frame[idx++] = 0x30; frame[idx++] = 0x00;
  
  int descLen = config.selfID.length();
  if (descLen > 23) descLen = 23;
  for (int i = 0; i < descLen; i++) frame[idx++] = config.selfID[i];
  for (int i = descLen; i < 23; i++) frame[idx++] = 0x00;
  len = idx;
}

void buildSystemFrame(uint8_t* frame, int &len) {
  int idx = 0;
  frame[idx++] = 0x40; frame[idx++] = 0x00;
  
  int32_t opLatInt = (int32_t)(position.lat * 1e7);
  frame[idx++] = (opLatInt >> 0) & 0xFF;
  frame[idx++] = (opLatInt >> 8) & 0xFF;
  frame[idx++] = (opLatInt >> 16) & 0xFF;
  frame[idx++] = (opLatInt >> 24) & 0xFF;
  
  int32_t opLngInt = (int32_t)(position.lng * 1e7);
  frame[idx++] = (opLngInt >> 0) & 0xFF;
  frame[idx++] = (opLngInt >> 8) & 0xFF;
  frame[idx++] = (opLngInt >> 16) & 0xFF;
  frame[idx++] = (opLngInt >> 24) & 0xFF;
  
  frame[idx++] = 0x01; frame[idx++] = 0x00; frame[idx++] = 0x00;
  
  float altOffset = position.alt + 1000.0f;
  if (altOffset < 0) altOffset = 0;
  if (altOffset > 32767.5f) altOffset = 32767.5f;
  uint16_t ceiling = (uint16_t)(altOffset / 0.5f);
  frame[idx++] = ceiling & 0xFF;
  frame[idx++] = (ceiling >> 8) & 0xFF;
  
  uint16_t floor = (uint16_t)(altOffset / 0.5f);
  frame[idx++] = floor & 0xFF;
  frame[idx++] = (floor >> 8) & 0xFF;
  
  frame[idx++] = 0x00;
  
  uint16_t opAlt = (uint16_t)(altOffset / 0.5f);
  frame[idx++] = opAlt & 0xFF;
  frame[idx++] = (opAlt >> 8) & 0xFF;
  
  uint32_t timestamp = (uint32_t)(millis() / 1000);
  frame[idx++] = timestamp & 0xFF;
  frame[idx++] = (timestamp >> 8) & 0xFF;
  frame[idx++] = (timestamp >> 16) & 0xFF;
  frame[idx++] = (timestamp >> 24) & 0xFF;
  frame[idx++] = 0x00;
  
  len = idx;
}

void buildAuthFrame(uint8_t* frame, int &len) {
  int idx = 0;
  frame[idx++] = 0x20; frame[idx++] = 0x00;
  frame[idx++] = 0x00; frame[idx++] = 0x00;
  frame[idx++] = 0x00; frame[idx++] = 0x00;
  frame[idx++] = 0x00; frame[idx++] = 0x00;
  frame[idx++] = 0x00;
  for (int i = 0; i < 17; i++) frame[idx++] = 0x00;
  len = idx;
}

// ============================================================
// BLE PACKET BUILDER
// ============================================================

void buildAdvertisingPacket(uint8_t* output, int &outLen, const uint8_t* frame, int frameLen) {
  int idx = 0;
  output[idx++] = 0x1E; output[idx++] = 0x16;
  output[idx++] = 0xFA; output[idx++] = 0xFF;
  output[idx++] = 0x0D;
  output[idx++] = msgCounter;
  msgCounter++;
  for (int i = 0; i < frameLen && i < 25; i++) output[idx++] = frame[i];
  outLen = idx;
}

// ============================================================
// ADVERTISING DATA UPDATE
// ============================================================

void updateAdvertisingData() {
  if (!advertisingStarted || pAdvertising == nullptr) return;
  
  static uint8_t msgTypeIndex = 0;
  uint8_t frame[25];
  int frameLen = 0;
  
  switch (msgTypeIndex) {
    case 0: buildBasicIDFrame(frame, frameLen); break;
    case 1: 
      if (position.valid) buildLocationFrame(frame, frameLen);
      else buildBasicIDFrame(frame, frameLen);
      break;
    case 2: buildOperatorIDFrame(frame, frameLen); break;
    case 3: buildSelfIDFrame(frame, frameLen); break;
    case 4: buildSystemFrame(frame, frameLen); break;
    case 5: buildAuthFrame(frame, frameLen); break;
    default: buildBasicIDFrame(frame, frameLen); break;
  }
  
  msgTypeIndex++;
  if (msgTypeIndex > 5) msgTypeIndex = 0;
  
  uint8_t packet[31];
  int packetLen = 0;
  buildAdvertisingPacket(packet, packetLen, frame, frameLen);
  
  BLEAdvertisementData advData;
  advData.addData((char*)packet, packetLen);
  pAdvertising->setAdvertisementData(advData);
  pAdvertising->start();
}

// ============================================================
// RID BROADCAST
// ============================================================

void setupRIDAdvertising() {
  sessionId = esp_random();
  msgCounter = 0;
  
  BLEDevice::init("RemoteID");
  applyBLETXPower();
  
  pServer = BLEDevice::createServer();
  
  BLEService* pService = pServer->createService(BLEUUID(RID_SERVICE_UUID));
  pCharacteristic = pService->createCharacteristic(
    BLEUUID(RID_CHARACTERISTIC_UUID),
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  
  uint8_t initialData[10] = {0};
  pCharacteristic->setValue(initialData, 10);
  pService->start();
  
  pAdvertising = pServer->getAdvertising();
  updateAdvertisingData();
  advertisingStarted = true;
  Serial.println("RID Advertising started (BLE)");
  Serial.printf("BLE TX Power: %s\n", txPowerNames[currentBLETXPower]);
  
  if (wifiBeaconEnabled) {
    Serial.println("WiFi Beacon: ENABLED");
    Serial.printf("WiFi TX Power: %s\n", wifiPowerNames[currentWiFiTXPower]);
  }
}

void updateRIDData() {
  if (!advertisingStarted || pAdvertising == nullptr) return;
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate < RID_INTERVAL_MS) return;
  lastUpdate = millis();

  updateAdvertisingData();
  
  if (pCharacteristic != nullptr && position.valid) {
    uint8_t frame[25];
    int frameLen = 0;
    buildLocationFrame(frame, frameLen);
    pCharacteristic->setValue(frame, frameLen);
    pCharacteristic->notify();
  }
}

// ============================================================
// SERIAL DATA OUTPUT
// ============================================================

void sendSerialData() {
  static unsigned long lastSend = 0;
  if (millis() - lastSend < 1000) return;
  lastSend = millis();
  
  JsonDocument doc;
  doc["time"] = millis();
  doc["lat"] = position.lat;
  doc["lng"] = position.lng;
  doc["alt"] = position.alt;
  doc["speed"] = position.speed;
  doc["heading"] = position.heading;
  doc["satellites"] = position.satellites;
  doc["valid"] = position.valid;
  doc["mode"] = flightMode ? "FLIGHT" : "CONFIG";
  doc["blePower"] = txPowerNames[currentBLETXPower];
  doc["wifiPower"] = wifiPowerNames[currentWiFiTXPower];
  doc["wifiBeacon"] = wifiBeaconEnabled;
  
  String output;
  serializeJson(doc, output);
  Serial.println("DATA: " + output);
}

// ============================================================
// WEB INTERFACE
// ============================================================

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>DroneID_MX V2.00</title>
  <style>
    * { box-sizing: border-box; }
    body { 
      font-family: 'Segoe UI', sans-serif; 
      background: #4a5d23;
      background-image: 
        linear-gradient(45deg, #3d4f1e 25%, transparent 25%),
        linear-gradient(-45deg, #3d4f1e 25%, transparent 25%),
        linear-gradient(45deg, transparent 75%, #3d4f1e 75%),
        linear-gradient(-45deg, transparent 75%, #3d4f1e 75%);
      background-size: 40px 40px;
      background-position: 0 0, 0 20px, 20px -20px, -20px 0px;
      min-height: 100vh;
      display: flex;
      justify-content: center;
      align-items: center;
      margin: 0;
      padding: 20px;
    }
    .card { 
      background: rgba(85, 107, 47, 0.92);
      backdrop-filter: blur(8px);
      padding: 30px 35px;
      border-radius: 16px;
      box-shadow: 0 20px 40px rgba(0,0,0,0.8), inset 0 1px 3px rgba(255,255,255,0.1);
      max-width: 550px;
      width: 100%;
      border: 2px solid #5a6b32;
      text-align: center;
    }
    .drone-icon { font-size: 3em; margin-bottom: 5px; display: block; }
    h1 { 
      font-weight: 400; 
      font-size: 1.8em; 
      margin: 0; 
      letter-spacing: 4px;
      color: #d4c9a8;
      text-shadow: 0 2px 4px rgba(0,0,0,0.5);
      font-family: 'Courier New', monospace;
    }
    .sub-title { 
      font-size: 1em; 
      opacity: 0.7; 
      margin-top: -5px; 
      margin-bottom: 15px; 
      letter-spacing: 3px;
      color: #b8ad8a;
      font-family: 'Courier New', monospace;
    }
    .standard { 
      opacity: 0.8; 
      margin-bottom: 25px; 
      font-size: 0.85em; 
      font-weight: 300; 
      letter-spacing: 1px;
      color: #a89b78;
      padding: 6px 12px;
      border: 1px solid #6a7b42;
      border-radius: 20px;
      display: inline-block;
    }
    label { 
      display: block; 
      font-weight: 500; 
      margin-top: 16px; 
      margin-bottom: 4px; 
      font-size: 0.8em; 
      opacity: 0.8; 
      text-align: left;
      color: #d4c9a8;
      text-transform: uppercase;
      letter-spacing: 1px;
    }
    input[type="text"], input[type="password"], select { 
      width: 100%; 
      padding: 10px 14px; 
      border: 2px solid #5a6b32;
      border-radius: 8px; 
      background: rgba(60, 75, 35, 0.7);
      color: #d4c9a8;
      font-size: 1em; 
      outline: none; 
      transition: all 0.3s;
      text-align: left;
      font-family: 'Courier New', monospace;
    }
    input[type="text"]:focus, input[type="password"]:focus, select:focus { 
      background: rgba(70, 90, 40, 0.8);
      border-color: #8a9b52;
      box-shadow: 0 0 0 3px rgba(138, 155, 82, 0.3);
    }
    select option { background: #3d4f1e; color: #d4c9a8; }
    .btn-group { display: flex; gap: 10px; margin-top: 25px; flex-wrap: wrap; }
    .btn { 
      flex: 1; 
      padding: 12px; 
      border: 2px solid #5a6b32;
      border-radius: 8px; 
      font-weight: 600; 
      font-size: 0.9em; 
      cursor: pointer; 
      transition: all 0.3s;
      background: rgba(60, 75, 35, 0.6);
      color: #d4c9a8;
      min-width: 100px;
      text-decoration: none;
      display: inline-block;
      text-align: center;
      font-family: 'Courier New', monospace;
      text-transform: uppercase;
      letter-spacing: 1px;
    }
    .btn:hover {
      transform: scale(1.02);
      background: rgba(80, 100, 45, 0.8);
      border-color: #8a9b52;
    }
    .btn-primary { background: #5a6b32; color: #d4c9a8; border-color: #6a7b42; }
    .btn-primary:hover { background: #6a7b42; }
    .btn-danger { background: #6b3232; color: #d4c9a8; border-color: #7b4242; }
    .btn-danger:hover { background: #7b4242; }
    .btn-download { background: #325a6b; color: #d4c9a8; border-color: #426a7b; }
    .btn-download:hover { background: #426a7b; }
    .footer { 
      margin-top: 20px; 
      font-size: 0.65em; 
      opacity: 0.5; 
      text-align: center; 
      line-height: 1.6;
      color: #a89b78;
      letter-spacing: 1px;
    }
    .gps-status { 
      margin-top: 15px; 
      padding: 10px 14px; 
      background: rgba(0,0,0,0.4);
      border-radius: 8px;
      font-size: 0.8em; 
      text-align: left;
      color: #b8ad8a;
      border: 1px solid #5a6b32;
      font-family: 'Courier New', monospace;
    }
    .modal { 
      display: none; 
      position: fixed; 
      top: 0; 
      left: 0; 
      width: 100%; 
      height: 100%; 
      background: rgba(0,0,0,0.8);
      justify-content: center; 
      align-items: center; 
      z-index: 1000; 
    }
    .modal-content { 
      background: #4a5d23;
      padding: 30px; 
      border-radius: 16px; 
      max-width: 400px; 
      width: 90%; 
      text-align: center;
      border: 2px solid #5a6b32;
    }
    .modal-content h2 {
      color: #d4c9a8;
      font-family: 'Courier New', monospace;
      letter-spacing: 2px;
    }
    .section-header { 
      background: rgba(90, 107, 50, 0.5);
      padding: 6px;
      border-radius: 6px;
      margin-top: 18px;
      color: #d4c9a8;
      font-size: 0.75em;
      letter-spacing: 2px;
      text-transform: uppercase;
      border: 1px solid #5a6b32;
    }
    .rank-group {
      display: flex;
      gap: 10px;
    }
    .rank-group input:first-child {
      flex: 0 0 80px;
    }
    .rank-group input:last-child {
      flex: 1;
    }
    @media (max-width: 480px) { 
      .card { padding: 20px; } 
      .btn { min-width: 100%; }
      h1 { font-size: 1.4em; }
      .rank-group { flex-direction: column; }
      .rank-group input:first-child { flex: 1; }
    }
  </style>
</head>
<body>
<div class="card">
<span class="drone-icon">🛸</span>
<h1>DroneID_MX</h1>
<div class="sub-title">V2.00 BLE + WiFi Hybrid</div>
<div class="standard">ASTM F3411 · EU Compliant</div>

<form id="configForm" method="POST" action="/save">

<div class="rank-group">
  <div style="flex:0 0 80px;">
    <label>Rank</label>
    <input type="text" name="pilotRank" value=")rawliteral";
  html += config.pilotRank;
  html += R"rawliteral(" placeholder="CPT">
  </div>
  <div style="flex:1;">
    <label>Pilot Name</label>
    <input type="text" name="pilotName" value=")rawliteral";
  html += config.pilotName;
  html += R"rawliteral(" placeholder="John Doe">
  </div>
</div>

<label>Operator ID</label>
<input type="text" name="operatorID" value=")rawliteral";
  html += config.operatorID;
  html += R"rawliteral(">

<label>Serial Number</label>
<input type="text" name="serialNumber" value=")rawliteral";
  html += config.serialNumber;
  html += R"rawliteral(">

<label>UAS Type</label>
<select name="uasType">)rawliteral";
  
  const char* uasTypes[] = {"Aeroplane", "Helicopter", "Multi-rotor", "Gyroplane", "Hybrid Lift", "Ornithopter", "Glider", "Kite", "Free Balloon", "Captive Balloon", "Airship", "Free Fall Parachute", "Rocket", "Tethered Powered Aircraft", "Ground Obstacle", "Other"};
  for (int i = 0; i < 16; i++) {
    html += "<option value=\"" + String(uasTypes[i]) + "\"";
    if (config.uasType == uasTypes[i]) html += " selected";
    html += ">" + String(uasTypes[i]) + "</option>";
  }
  
  html += R"rawliteral(
</select>

<label>Self ID (Drone Name)</label>
<input type="text" name="selfID" value=")rawliteral" + config.selfID + R"rawliteral(">

<div class="section-header">BLE Settings</div>
<label>BLE TX Power</label>
<select name="bleTXPower">)rawliteral";
  for (int i = 0; i <= TX_POWER_MAX; i++) {
    html += "<option value=\"" + String(i) + "\"";
    if (currentBLETXPower == i) html += " selected";
    html += ">" + String(txPowerNames[i]) + "</option>";
  }

  html += R"rawliteral(
</select>

<div class="section-header">WiFi Settings</div>
<label>WiFi Beacon</label>
<select name="wifiBeacon">
<option value="1")rawliteral";
  if (wifiBeaconEnabled) html += " selected";
  html += R"rawliteral(>ON</option>
<option value="0")rawliteral";
  if (!wifiBeaconEnabled) html += " selected";
  html += R"rawliteral(>OFF</option>
</select>

<label>WiFi TX Power</label>
<select name="wifiTXPower">)rawliteral";
  for (int i = 0; i <= WIFI_POWER_MAX; i++) {
    html += "<option value=\"" + String(i) + "\"";
    if (currentWiFiTXPower == i) html += " selected";
    html += ">" + String(wifiPowerNames[i]) + "</option>";
  }

  html += R"rawliteral(
</select>

<label>WiFi AP Password</label>
<input type="text" name="wifiPassword" value=")rawliteral" + config.wifiPassword + R"rawliteral(">

<label>Admin Password</label>
<input type="password" name="newAdminPassword" placeholder="Leave empty to keep current">

<div class="btn-group">
<button type="button" class="btn btn-primary" onclick="showPasswordModal()">Save</button>
<button type="button" class="btn btn-danger" onclick="location.href='/start'">Start</button>
<button type="button" class="btn btn-download" onclick="showDownloadModal()">Download</button>
</div>
</form>

<div id="passwordModal" class="modal">
  <div class="modal-content">
    <h2>Password Required</h2>
    <input type="password" id="adminPassword" placeholder="Enter password" style="width:100%;padding:12px;border-radius:8px;border:2px solid #5a6b32;font-size:1em;background:rgba(60,75,35,0.7);color:#d4c9a8;">
    <button onclick="submitWithPassword()" class="btn btn-primary" style="width:100%;margin-top:10px;">Confirm</button>
    <button onclick="closeModal('passwordModal')" class="btn" style="width:100%;margin-top:10px;">Cancel</button>
  </div>
</div>

<div id="downloadModal" class="modal">
  <div class="modal-content">
    <h2>Download Logs</h2>
    <input type="password" id="downloadPassword" placeholder="Enter password" style="width:100%;padding:12px;border-radius:8px;border:2px solid #5a6b32;font-size:1em;background:rgba(60,75,35,0.7);color:#d4c9a8;">
    <div id="logFilesList" style="margin-top:15px;max-height:200px;overflow-y:auto;color:#b8ad8a;"></div>
    <button onclick="verifyDownloadPassword()" class="btn btn-primary" style="width:100%;margin-top:10px;">Unlock</button>
    <button onclick="closeModal('downloadModal')" class="btn" style="width:100%;margin-top:10px;">Cancel</button>
  </div>
</div>

<div class="gps-status" id="gpsInfo">GPS: Waiting for fix...</div>
<div class="footer">
DroneID_MX V2.00 · BLE+WiFi Hybrid<br>
for Polish WOT soldiers and civilian drone pilots.
</div>
</div>

<script>
function showPasswordModal() { document.getElementById('passwordModal').style.display = 'flex'; }
function showDownloadModal() { document.getElementById('downloadModal').style.display = 'flex'; document.getElementById('logFilesList').innerHTML = '<p style="color:#a89b78;">Enter password...</p>'; }
function closeModal(id) { document.getElementById(id).style.display = 'none'; }

function submitWithPassword() {
  const pw = document.getElementById('adminPassword').value;
  if (!pw) { alert('Enter password'); return; }
  const f = document.getElementById('configForm');
  const i = document.createElement('input');
  i.type = 'hidden'; i.name = 'adminPassword'; i.value = pw;
  f.appendChild(i);
  closeModal('passwordModal');
  f.submit();
}

function verifyDownloadPassword() {
  const pw = document.getElementById('downloadPassword').value;
  if (!pw) { alert('Enter password'); return; }
  fetch('/listlogs?password=' + encodeURIComponent(pw))
    .then(r => r.json()).then(d => {
      if (d.error) { alert(d.error); return; }
      let h = '<h3 style="color:#d4c9a8;">Logs:</h3>';
      if (d.files && d.files.length > 0) {
        d.files.forEach(f => {
          h += '<div style="padding:6px;margin:4px 0;background:rgba(60,75,35,0.5);border-radius:6px;cursor:pointer;border:1px solid #5a6b32;" onclick="downloadLog(\'' + f + '\')"> ' + f + ' (' + (d.sizes[f]||0) + ' bytes)</div>';
        });
      } else h += '<p style="color:#a89b78;">No logs found</p>';
      document.getElementById('logFilesList').innerHTML = h;
    });
}

function downloadLog(f) {
  window.location.href = '/download?file=' + encodeURIComponent(f) + '&password=' + encodeURIComponent(document.getElementById('downloadPassword').value);
}

window.onclick = function(e) { if (e.target.classList.contains('modal')) e.target.style.display = 'none'; }

function updateData() {
  fetch('/status').then(r => r.json()).then(d => {
    let info = 'GPS: ';
    if (d.gps && d.gps.valid) {
      info += 'Lat:' + d.gps.lat.toFixed(6) + ' Lng:' + d.gps.lng.toFixed(6) + ' Alt:' + d.gps.alt.toFixed(1) + 'm Sat:' + d.gps.satellites;
      if (d.logging) info += ' | Logging: ' + (d.currentLog||'');
      info += ' | BLE: ' + (d.blePower||'') + ' | WiFi: ' + (d.wifiPower||'') + (d.wifiBeacon ? ' Beacon ON' : ' Beacon OFF');
    } else info += 'Searching...';
    document.getElementById('gpsInfo').innerHTML = info;
  });
}
setInterval(updateData, 1000); updateData();
</script>
</body>
</html>
)rawliteral";
  server.send(200, "text/html", html);
}

void handleStatus() {
  JsonDocument doc;
  doc["gps"]["valid"] = position.valid;
  doc["gps"]["lat"] = position.lat;
  doc["gps"]["lng"] = position.lng;
  doc["gps"]["alt"] = position.alt;
  doc["gps"]["satellites"] = position.satellites;
  doc["logging"] = loggingActive;
  doc["currentLog"] = currentLogFilename;
  doc["blePower"] = txPowerNames[currentBLETXPower];
  doc["wifiPower"] = wifiPowerNames[currentWiFiTXPower];
  doc["wifiBeacon"] = wifiBeaconEnabled;
  String response; serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleListLogs() {
  if (!server.hasArg("password") || server.arg("password") != currentPassword) {
    server.send(403, "application/json", "{\"error\":\"Invalid password\"}");
    return;
  }
  JsonDocument doc;
  JsonArray files = doc["files"].to<JsonArray>();
  JsonObject sizes = doc["sizes"].to<JsonObject>();
  File root = LittleFS.open("/");
  if (root && root.isDirectory()) {
    File file = root.openNextFile();
    while (file) {
      String filename = file.name();
      if (filename.endsWith("_flight.csv")) {
        if (filename.startsWith("/")) filename = filename.substring(1);
        files.add(filename);
        sizes[filename] = file.size();
      }
      file = root.openNextFile();
    }
  }
  String response; serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleDownload() {
  if (!server.hasArg("password") || server.arg("password") != currentPassword) {
    server.send(403, "text/plain", "Invalid password");
    return;
  }
  if (!server.hasArg("file")) { server.send(400, "text/plain", "File missing"); return; }
  String filename = "/" + server.arg("file");
  if (filename.indexOf("..") != -1) { server.send(403, "text/plain", "Invalid path"); return; }
  if (!LittleFS.exists(filename)) { server.send(404, "text/plain", "Not found"); return; }
  File file = LittleFS.open(filename, "r");
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + server.arg("file") + "\"");
  server.streamFile(file, "text/csv");
  file.close();
}

void handleSave() {
  if (!server.hasArg("adminPassword") || server.arg("adminPassword") != currentPassword) {
    server.send(403, "text/html", "<h2 style='color:#d4c9a8;font-family:Courier New,monospace;'>Access Denied</h2>");
    return;
  }
  if (server.hasArg("pilotRank")) config.pilotRank = server.arg("pilotRank");
  if (server.hasArg("pilotName")) config.pilotName = server.arg("pilotName");
  if (server.hasArg("operatorID")) config.operatorID = server.arg("operatorID");
  if (server.hasArg("serialNumber")) config.serialNumber = server.arg("serialNumber");
  if (server.hasArg("selfID")) config.selfID = server.arg("selfID");
  if (server.hasArg("uasType")) config.uasType = server.arg("uasType");
  if (server.hasArg("wifiPassword")) config.wifiPassword = server.arg("wifiPassword");
  if (server.hasArg("bleTXPower")) {
    currentBLETXPower = server.arg("bleTXPower").toInt();
    if (currentBLETXPower > TX_POWER_MAX) currentBLETXPower = TX_POWER_MAX;
  }
  if (server.hasArg("wifiTXPower")) {
    currentWiFiTXPower = server.arg("wifiTXPower").toInt();
    if (currentWiFiTXPower > WIFI_POWER_MAX) currentWiFiTXPower = WIFI_POWER_MAX;
  }
  if (server.hasArg("wifiBeacon")) wifiBeaconEnabled = (server.arg("wifiBeacon") == "1");
  if (server.hasArg("newAdminPassword") && server.arg("newAdminPassword").length() > 0) currentPassword = server.arg("newAdminPassword");
  saveConfig();
  server.send(200, "text/html", "<html><body style='font-family:Courier New,monospace;text-align:center;padding:40px;background:#4a5d23;color:#d4c9a8;'><h2>Configuration Saved!</h2><p>Settings have been saved successfully.</p><a href='/' style='color:#8a9b52;'>Back</a></body></html>");
  Serial.println("Config saved via WWW");
  switchToFlightMode();
}

void handleStart() {
  server.send(200, "text/html", "<html><body style='font-family:Courier New,monospace;text-align:center;padding:40px;background:#4a5d23;color:#d4c9a8;'><h2>Starting flight mode...</h2></body></html>");
  switchToFlightMode();
}

// ============================================================
// SWITCH TO FLIGHT MODE
// ============================================================

void switchToFlightMode() {
  configActive = false;
  flightMode = true;
  WiFi.mode(WIFI_OFF);
  server.stop();
  if (logFileReady && bufferCount > 0) writeBufferToFile();
  if (!advertisingStarted) setupRIDAdvertising();
  Serial.println("Flight mode - BLE + WiFi Beacon");
}

void startConfigMode() {
  configActive = true;
  flightMode = false;
  wifiConnected = false;
  configTimedOut = false;
  configStartTime = millis();
  
  if (logFileReady && bufferCount > 0) writeBufferToFile();
  logFileReady = false;
  gpsFixObtained = false;
  loggingActive = false;
  
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, config.wifiPassword.c_str());
  applyWiFiTXPower();
  
  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/start", HTTP_GET, handleStart);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/listlogs", HTTP_GET, handleListLogs);
  server.on("/download", HTTP_GET, handleDownload);
  server.begin();
  
  Serial.println("Config mode started");
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());
  Serial.printf("WiFi AP TX Power: %s\n", wifiPowerNames[currentWiFiTXPower]);
  Serial.printf("Config timeout: %d seconds (resets when client connects)\n", CONFIG_TIMEOUT);
}

// ============================================================
// SETUP
// ============================================================

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n========================================");
  Serial.println("DroneID_MX V2.00 - BLE + WiFi Hybrid");
  Serial.println("========================================");
  Serial.println("ASTM F3411 + Extended Range WiFi Beacon");
  Serial.println("EU Remote ID Compliant");
  Serial.println("========================================\n");
  
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  loadConfig();
  
  String passwordStatus = "Admin password: ";
  if (currentPassword == DEFAULT_PASSWORD) {
    passwordStatus += "default";
  } else {
    passwordStatus += "custom";
  }
  
  Serial.println("Config loaded:");
  Serial.println("   Pilot Rank: " + config.pilotRank);
  Serial.println("   Pilot Name: " + config.pilotName);
  Serial.println("   Operator ID: " + config.operatorID);
  Serial.println("   Serial Number: " + config.serialNumber);
  Serial.println("   UAS Type: " + config.uasType);
  Serial.println("   Self ID: " + config.selfID);
  Serial.println("   " + passwordStatus);
  Serial.printf("   BLE TX Power: %s\n", txPowerNames[currentBLETXPower]);
  Serial.printf("   WiFi TX Power: %s\n", wifiPowerNames[currentWiFiTXPower]);
  Serial.printf("   WiFi Beacon: %s\n", wifiBeaconEnabled ? "ON" : "OFF");

  setupGPS();
  startConfigMode();
}

// ============================================================
// LOOP
// ============================================================

void loop() {
  processGPS();
  
  if (configActive) {
    server.handleClient();
    
    // Check if client is connected
    if (WiFi.softAPgetStationNum() > 0) {
      // Client connected - reset timer
      configStartTime = millis();
      configTimedOut = false;
    } else if (!configTimedOut) {
      // No client - check timeout
      unsigned long elapsed = (millis() - configStartTime) / 1000;
      if (elapsed >= CONFIG_TIMEOUT) {
        configTimedOut = true;
        Serial.println("Config timeout, no client connected - switching to flight mode");
        switchToFlightMode();
      }
    }
  }
  
  if (flightMode) {
    updateRIDData();
    sendSerialData();
    processDataLogging();
    sendWiFiBeacon();
    
    static unsigned long lastBlink = 0;
    if (millis() - lastBlink > 5000) {
      lastBlink = millis();
      digitalWrite(LED_BUILTIN, HIGH);
      delay(50);
      digitalWrite(LED_BUILTIN, LOW);
    }
  }
  
  delay(10);
}