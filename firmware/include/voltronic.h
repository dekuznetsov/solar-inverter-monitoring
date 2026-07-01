#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "voltronic_protocol.h"

using InverterStatus = voltronic::StatusData;
using InverterRating = voltronic::RatingData;
using InverterWarning = voltronic::WarningData;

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
    bool sendWithCRC(const String &cmd);
    String readResponse();
};
