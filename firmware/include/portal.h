#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <WiFi.h>
#include "settings.h"

enum PortalMode {
    PORTAL_SETUP,
    PORTAL_LOCAL,
};

class Portal {
public:
    Portal(Settings &settings);
    void beginSetup();
    void beginLocal(const String &devicePassword);
    void loop();
    bool setupComplete();

private:
    Settings &_settings;
    WebServer _server;
    DNSServer _dns;
    PortalMode _mode;
    bool _setupDone;
    String _devicePassword;
    String _authToken;
    String _otaError;

    void setupRoutes();
    void localRoutes();
    void handleSetupPage();
    void handleSetupSave();
    void handleLocalLogin();
    void handleLocalStatus();
    void handleLocalSettings();
    void handleLocalSettingsSave();
    void handleLocalReboot();
    void handleLocalReset();
    void handleOtaPage();
    void handleOtaUpload();
    void handleOtaUploadComplete();
    void handleNotFound();
    bool checkAuth();
    String generateToken();
    String htmlHeader(const String &title);
    String htmlFooter();
    String loginForm();
};
