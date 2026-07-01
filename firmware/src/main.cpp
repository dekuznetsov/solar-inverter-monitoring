#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <time.h>
#include <Firebase_ESP_Client.h>
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>
#include <ArduinoJson.h>
#include "config.h"
#include "voltronic.h"
#include "settings.h"
#include "portal.h"

// Globals exposed to portal for local status page
float g_pvPower = 0, g_battVoltage = 0, g_gridVoltage = 0, g_loadPower = 0;
int g_battPercent = 0, g_loadPercent = 0, g_temperature = 0;
String g_mode = "Unknown", g_deviceName = "", g_deviceId = "";
bool g_inverterOnline = false;

FirebaseData fbData;
FirebaseData fbStream;
FirebaseAuth fbAuth;
FirebaseConfig fbConfig;

Voltronic inverter(Serial2);
Settings settings;
Portal portal(settings);
DeviceSettings deviceCfg;

InverterStatus currentStatus;
InverterRating currentRating;
InverterWarning currentWarning;
String currentMode;

unsigned long lastPollTime = 0;
unsigned long lastPushTime = 0;
unsigned long lastRatingTime = 0;
bool isConfigured = false;
bool timeSynced = false;

String fbPathStatus;
String fbPathCommands;
String fbPathConfig;
String fbPathHistory;

void checkFactoryReset() {
    pinMode(FACTORY_RESET_PIN, INPUT_PULLUP);
    if (digitalRead(FACTORY_RESET_PIN) == LOW) {
        Serial.println("BOOT button held — waiting for factory reset...");
        unsigned long start = millis();
        while (digitalRead(FACTORY_RESET_PIN) == LOW) {
            if (millis() - start >= FACTORY_RESET_HOLD_MS) {
                Serial.println("Factory reset!");
                settings.factoryReset();
                delay(500);
                ESP.restart();
            }
            delay(50);
        }
    }
}

bool connectWiFi() {
    Serial.printf("WiFi connecting to %s...", deviceCfg.wifiSSID.c_str());
    WiFi.mode(WIFI_STA);
    WiFi.begin(deviceCfg.wifiSSID.c_str(), deviceCfg.wifiPassword.c_str());
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 40) {
        delay(500);
        Serial.print(".");
        attempts++;
    }
    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf(" OK (IP: %s)\n", WiFi.localIP().toString().c_str());
        return true;
    }
    Serial.println(" FAILED");
    return false;
}

bool syncNTPTime() {
    configTime(NTP_GMT_OFFSET_SEC, NTP_DAYLIGHT_OFFSET_SEC, NTP_SERVER);
    Serial.print("NTP sync...");
    unsigned long start = millis();
    time_t now = time(nullptr);
    while (now < 8 * 3600 * 2 && millis() - start < NTP_SYNC_TIMEOUT_MS) {
        delay(200);
        Serial.print(".");
        now = time(nullptr);
    }
    if (now < 8 * 3600 * 2) {
        Serial.println(" FAILED, using uptime as timestamp fallback");
        return false;
    }
    Serial.printf(" OK (%s UTC)", asctime(gmtime(&now)));
    return true;
}

// Returns real UTC epoch seconds if NTP synced, otherwise falls back to device uptime
int currentTimestamp() {
    return timeSynced ? (int)time(nullptr) : (int)(millis() / 1000);
}

// Exchange device token for Firebase custom auth token via Cloud Function
String exchangeToken() {
    HTTPClient http;
    http.begin(deviceCfg.functionsHost);
    http.addHeader("Content-Type", "application/json");

    String body = "{\"deviceToken\":\"" + deviceCfg.deviceToken + "\"}";
    int code = http.POST(body);

    String firebaseToken = "";
    if (code == 200) {
        JsonDocument doc;
        deserializeJson(doc, http.getString());
        firebaseToken = doc["token"].as<String>();
        String returnedId = doc["deviceId"].as<String>();
        if (returnedId.length() > 0) {
            deviceCfg.deviceId = returnedId;
            g_deviceId = returnedId;
        }
        Serial.printf("Token exchange OK, deviceId: %s\n", g_deviceId.c_str());
    } else {
        Serial.printf("Token exchange failed: HTTP %d\n", code);
    }
    http.end();
    return firebaseToken;
}

void handleCommand(String path, String value) {
    bool success = false;

    if (path == "outputSourcePriority") {
        success = inverter.setOutputSourcePriority(value.toInt());
    } else if (path == "chargerPriority") {
        success = inverter.setChargerPriority(value.toInt());
    } else if (path == "batteryRechargeVoltage") {
        success = inverter.setBatteryRechargeVoltage(value.toFloat());
    } else if (path == "batteryBulkVoltage") {
        success = inverter.setBatteryBulkVoltage(value.toFloat());
    } else if (path == "batteryFloatVoltage") {
        success = inverter.setBatteryFloatVoltage(value.toFloat());
    } else if (path == "maxChargeCurrent") {
        success = inverter.setMaxChargeCurrent(value.toInt());
    } else if (path == "maxACChargeCurrent") {
        success = inverter.setMaxACChargeCurrent(value.toInt());
    } else if (path == "batteryDischargeVoltage") {
        success = inverter.setBatteryDischargeVoltage(value.toFloat());
    }

    Serial.printf("Command %s=%s -> %s\n", path.c_str(), value.c_str(), success ? "ACK" : "NAK");

    if (Firebase.ready()) {
        Firebase.RTDB.setString(&fbData, fbPathCommands + "/" + path + "/result",
                                success ? "ACK" : "NAK");
        Firebase.RTDB.setInt(&fbData, fbPathCommands + "/" + path + "/timestamp",
                             currentTimestamp());
    }
}

void streamCallback(FirebaseStream data) {
    if (data.dataTypeEnum() == fb_esp_rtdb_data_type_null) return;
    String path = data.dataPath();
    if (path.endsWith("/value")) {
        String cmdPath = path.substring(1);
        cmdPath = cmdPath.substring(0, cmdPath.indexOf("/"));
        String value = data.stringData();
        handleCommand(cmdPath, value);
    }
}

void streamTimeoutCallback(bool timeout) {
    if (timeout) Serial.println("Firebase stream timeout, reconnecting...");
}

bool setupFirebase() {
    String customToken = exchangeToken();
    if (customToken.isEmpty()) {
        Serial.println("Cannot authenticate device — invalid token");
        return false;
    }

    fbPathStatus = "/devices/" + g_deviceId + "/status";
    fbPathCommands = "/devices/" + g_deviceId + "/commands";
    fbPathConfig = "/devices/" + g_deviceId + "/config";
    fbPathHistory = "/devices/" + g_deviceId + "/history";

    fbConfig.api_key = deviceCfg.firebaseApiKey.c_str();
    fbConfig.database_url = deviceCfg.firebaseHost.c_str();
    fbConfig.token_status_callback = tokenStatusCallback;
    fbAuth.token.uid = "";

    Firebase.begin(&fbConfig, &fbAuth);
    Firebase.reconnectNetwork(true);

    // Sign in with custom token
    fbConfig.signer.tokens.legacy_token = customToken.c_str();

    // Write device info
    FirebaseJson info;
    info.set("name", deviceCfg.deviceName);
    info.set("lastBoot", currentTimestamp());
    info.set("ip", WiFi.localIP().toString());
    info.set("firmware", FIRMWARE_VERSION);
    info.set("online", true);
    Firebase.RTDB.setJSON(&fbData, "/devices/" + g_deviceId + "/info", &info);

    // Stream for commands
    if (!Firebase.RTDB.beginStream(&fbStream, fbPathCommands)) {
        Serial.println("Firebase stream failed: " + fbStream.errorReason());
    }
    Firebase.RTDB.setStreamCallback(&fbStream, streamCallback, streamTimeoutCallback);

    return true;
}

void updateGlobals() {
    g_pvPower = currentStatus.pvPower;
    g_battVoltage = currentStatus.batteryVoltage;
    g_battPercent = currentStatus.batteryCapacity;
    g_gridVoltage = currentStatus.gridVoltage;
    g_loadPower = currentStatus.outputActivePower;
    g_loadPercent = currentStatus.outputLoadPercent;
    g_temperature = currentStatus.heatsinkTemperature;
    g_mode = currentMode;
}

void pushStatusToFirebase() {
    if (!Firebase.ready()) return;

    JsonDocument doc;
    inverter.statusToJson(currentStatus, doc);
    doc["mode"] = currentMode;
    doc["timestamp"] = currentTimestamp();
    doc["wifiRSSI"] = WiFi.RSSI();
    doc["uptime"] = millis() / 1000;
    doc["deviceName"] = deviceCfg.deviceName;

    FirebaseJson json;
    String jsonStr;
    serializeJson(doc, jsonStr);
    json.setJsonData(jsonStr);

    if (!Firebase.RTDB.setJSON(&fbData, fbPathStatus, &json)) {
        Serial.println("Firebase push failed: " + fbData.errorReason());
    }

    static unsigned long lastHistoryPush = 0;
    if (millis() - lastHistoryPush > 60000) {
        lastHistoryPush = millis();
        Firebase.RTDB.pushJSON(&fbData, fbPathHistory, &json);
    }
}

void pushRatingToFirebase() {
    if (!Firebase.ready()) return;
    JsonDocument doc;
    inverter.ratingToJson(currentRating, doc);
    FirebaseJson json;
    String jsonStr;
    serializeJson(doc, jsonStr);
    json.setJsonData(jsonStr);
    Firebase.RTDB.setJSON(&fbData, fbPathConfig + "/rating", &json);
}

void pushWarningToFirebase() {
    if (!Firebase.ready()) return;
    JsonDocument doc;
    inverter.warningToJson(currentWarning, doc);
    FirebaseJson json;
    String jsonStr;
    serializeJson(doc, jsonStr);
    json.setJsonData(jsonStr);
    Firebase.RTDB.setJSON(&fbData, fbPathStatus + "/warnings", &json);
}

void setup() {
    Serial.begin(115200);
    Serial.println("\n=== Solar Inverter Monitor ===");

    checkFactoryReset();
    inverter.begin(INVERTER_BAUD, INVERTER_RX_PIN, INVERTER_TX_PIN);

    isConfigured = settings.isConfigured();
    if (!isConfigured) {
        Serial.println("Not configured — starting AP setup portal");
        portal.beginSetup();
        return;
    }

    settings.load(deviceCfg);
    g_deviceName = deviceCfg.deviceName;
    g_deviceId = deviceCfg.deviceId;
    Serial.printf("Config loaded: WiFi=%s, Device=%s\n",
                  deviceCfg.wifiSSID.c_str(), deviceCfg.deviceName.c_str());

    if (!connectWiFi()) {
        Serial.println("WiFi failed — starting AP setup portal");
        portal.beginSetup();
        return;
    }

    timeSynced = syncNTPTime();

    if (!setupFirebase()) {
        Serial.println("Firebase auth failed — check device token");
    }

    portal.beginLocal(deviceCfg.devicePassword);

    if (inverter.queryRating(currentRating)) {
        Serial.println("Inverter rating received");
        pushRatingToFirebase();
    }
}

void loop() {
    if (!isConfigured) {
        portal.loop();
        return;
    }

    portal.loop();

    if (WiFi.status() != WL_CONNECTED) {
        connectWiFi();
    }

    unsigned long now = millis();

    if (now - lastPollTime >= POLL_INTERVAL_MS) {
        lastPollTime = now;
        if (inverter.queryStatus(currentStatus)) {
            g_inverterOnline = true;
            inverter.queryMode(currentMode);
            inverter.queryWarning(currentWarning);
            updateGlobals();

            Serial.printf("[%s] PV:%dW Batt:%.1fV/%d%% Load:%dW/%d%% Grid:%.0fV %s\n",
                          g_deviceId.c_str(), currentStatus.pvPower,
                          currentStatus.batteryVoltage, currentStatus.batteryCapacity,
                          currentStatus.outputActivePower, currentStatus.outputLoadPercent,
                          currentStatus.gridVoltage, currentMode.c_str());
        } else {
            g_inverterOnline = false;
            Serial.println("Inverter query failed");
        }
    }

    if (now - lastPushTime >= FIREBASE_PUSH_INTERVAL_MS) {
        lastPushTime = now;
        pushStatusToFirebase();
        pushWarningToFirebase();
    }

    if (now - lastRatingTime >= 3600000) {
        lastRatingTime = now;
        if (inverter.queryRating(currentRating)) {
            pushRatingToFirebase();
        }
    }
}
