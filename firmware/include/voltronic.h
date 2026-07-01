#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

struct InverterStatus {
    float gridVoltage;
    float gridFrequency;
    float outputVoltage;
    float outputFrequency;
    int outputApparentPower;
    int outputActivePower;
    int outputLoadPercent;
    float busVoltage;
    float batteryVoltage;
    int batteryChargeCurrent;
    int batteryCapacity;
    int heatsinkTemperature;
    float pvInputCurrent;
    float pvInputVoltage;
    float batteryVoltageSCC;
    int batteryDischargeCurrent;
    uint8_t statusFlags;
    int pvInputPower;
    // Derived
    int pvPower;
    bool isCharging;
    bool isGridAvailable;
};

struct InverterRating {
    float gridRatingVoltage;
    float gridRatingCurrent;
    float outputRatingVoltage;
    float outputRatingFrequency;
    int outputRatingApparentPower;
    int outputRatingActivePower;
    float batteryRatingVoltage;
    float batteryRechargeVoltage;
    float batteryBulkVoltage;
    float batteryFloatVoltage;
    int batteryType;
    int maxChargeCurrent;
    int maxACChargeCurrent;
    int inputVoltageRange;
    int outputSourcePriority;
    int chargerSourcePriority;
    int machineType;
    int topology;
    int outputMode;
};

struct InverterWarning {
    bool inverterFault;
    bool busOver;
    bool busUnder;
    bool busSoftFail;
    bool lineFail;
    bool opvShort;
    bool overTemperature;
    bool fanLocked;
    bool batteryVoltageHigh;
    bool batteryLowAlarm;
    bool batteryUnderShutdown;
    bool overload;
    bool eepromFault;
    bool powerLimit;
    bool pvVoltageHigh;
    bool mpptOverload;
    bool batteryTooLowToCharge;
};

class Voltronic {
public:
    Voltronic(HardwareSerial &serial);
    void begin(int baud, int rxPin, int txPin);

    bool queryStatus(InverterStatus &status);
    bool queryRating(InverterRating &rating);
    bool queryWarning(InverterWarning &warning);
    bool queryMode(String &mode);

    // Control commands
    bool setOutputSourcePriority(int priority); // 0=Utility, 1=Solar, 2=SBU
    bool setChargerPriority(int priority);       // 0=Utility first, 1=Solar first, 2=Solar+Utility, 3=Solar only
    bool setBatteryRechargeVoltage(float voltage);
    bool setBatteryBulkVoltage(float voltage);
    bool setBatteryFloatVoltage(float voltage);
    bool setMaxChargeCurrent(int amps);
    bool setMaxACChargeCurrent(int amps);
    bool setBatteryDischargeVoltage(float voltage);

    void statusToJson(const InverterStatus &status, JsonDocument &doc);
    void ratingToJson(const InverterRating &rating, JsonDocument &doc);
    void warningToJson(const InverterWarning &warning, JsonDocument &doc);

private:
    HardwareSerial &_serial;
    String sendCommand(const String &cmd);
    uint16_t calcCRC(const uint8_t *data, int len);
    bool sendWithCRC(const String &cmd);
    String readResponse();
    bool parseStatus(const String &response, InverterStatus &status);
    bool parseRating(const String &response, InverterRating &rating);
    bool parseWarning(const String &response, InverterWarning &warning);
};
