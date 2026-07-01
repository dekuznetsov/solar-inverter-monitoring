#pragma once
#include <Arduino.h>
#include <Preferences.h>

struct DeviceSettings {
    String wifiSSID;
    String wifiPassword;
    String firebaseHost;
    String firebaseApiKey;
    String functionsHost;
    String deviceToken;
    String deviceName;
    String deviceId;
    String devicePassword;
    bool configured;
};

class Settings {
public:
    void begin();
    void load(DeviceSettings &settings);
    void save(const DeviceSettings &settings);
    void factoryReset();
    bool isConfigured();

private:
    Preferences _prefs;
    static const char *NS;
};
