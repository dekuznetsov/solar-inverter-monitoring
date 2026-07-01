#include "settings.h"

const char *Settings::NS = "solar";

void Settings::begin() {
    _prefs.begin(NS, false);
}

bool Settings::isConfigured() {
    _prefs.begin(NS, true);
    bool ok = _prefs.getBool("configured", false);
    _prefs.end();
    return ok;
}

void Settings::load(DeviceSettings &s) {
    _prefs.begin(NS, true);
    s.wifiSSID = _prefs.getString("wifi_ssid", "");
    s.wifiPassword = _prefs.getString("wifi_pass", "");
    s.firebaseHost = _prefs.getString("fb_host", "");
    s.firebaseApiKey = _prefs.getString("fb_key", "");
    s.functionsHost = _prefs.getString("fn_host", "");
    s.deviceToken = _prefs.getString("dev_token", "");
    s.deviceName = _prefs.getString("dev_name", "");
    s.deviceId = _prefs.getString("dev_id", "");
    s.devicePassword = _prefs.getString("dev_pass", "");
    s.configured = _prefs.getBool("configured", false);
    _prefs.end();
}

void Settings::save(const DeviceSettings &s) {
    _prefs.begin(NS, false);
    _prefs.putString("wifi_ssid", s.wifiSSID);
    _prefs.putString("wifi_pass", s.wifiPassword);
    _prefs.putString("fb_host", s.firebaseHost);
    _prefs.putString("fb_key", s.firebaseApiKey);
    _prefs.putString("fn_host", s.functionsHost);
    _prefs.putString("dev_token", s.deviceToken);
    _prefs.putString("dev_name", s.deviceName);
    _prefs.putString("dev_id", s.deviceId);
    _prefs.putString("dev_pass", s.devicePassword);
    _prefs.putBool("configured", true);
    _prefs.end();
}

void Settings::factoryReset() {
    _prefs.begin(NS, false);
    _prefs.clear();
    _prefs.end();
}
