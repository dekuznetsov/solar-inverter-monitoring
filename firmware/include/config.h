#pragma once

// Bump on every firmware code change; git tag must match ("v" + this value).
#define FIRMWARE_VERSION "1.1.0"

// Inverter serial (UART2 on ESP32)
#define INVERTER_RX_PIN 16
#define INVERTER_TX_PIN 17
#define INVERTER_BAUD 2400

// Polling interval (ms)
// Parasitic power budget: keep WiFi bursts short and infrequent
#define POLL_INTERVAL_MS 10000
#define FIREBASE_PUSH_INTERVAL_MS 15000

// Firebase paths
#define FB_PATH_STATUS "/inverter/status"
#define FB_PATH_COMMANDS "/inverter/commands"
#define FB_PATH_CONFIG "/inverter/config"
#define FB_PATH_HISTORY "/inverter/history"

// AP mode defaults
#define AP_SSID "SolarInverter"
#define AP_PASSWORD "solar1234"
#define AP_IP IPAddress(192, 168, 4, 1)
#define AP_GATEWAY IPAddress(192, 168, 4, 1)
#define AP_SUBNET IPAddress(255, 255, 255, 0)
#define CONFIG_PORT 80

// Reset pin: hold GPIO0 (BOOT) for 5s to factory reset
#define FACTORY_RESET_PIN 0
#define FACTORY_RESET_HOLD_MS 5000

// NTP time sync — timestamps pushed to Firebase are real UTC epoch seconds,
// not device uptime. Kyiv timezone/DST is applied client-side, not here.
#define NTP_SERVER "pool.ntp.org"
#define NTP_GMT_OFFSET_SEC 0
#define NTP_DAYLIGHT_OFFSET_SEC 0
#define NTP_SYNC_TIMEOUT_MS 10000
