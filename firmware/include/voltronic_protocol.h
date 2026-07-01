#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace voltronic {

struct StatusData {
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
    int pvPower;
    bool isCharging;
    bool isGridAvailable;
};

struct RatingData {
    float gridRatingVoltage;
    float gridRatingCurrent;
    float outputRatingVoltage;
    float outputRatingFrequency;
    float outputRatingCurrent;
    int outputRatingApparentPower;
    int outputRatingActivePower;
    float batteryRatingVoltage;
    float batteryRechargeVoltage;
    float batteryUnderVoltage;
    float batteryBulkVoltage;
    float batteryFloatVoltage;
    int batteryType;
    int maxACChargeCurrent;
    int maxChargeCurrent;
    int inputVoltageRange;
    int outputSourcePriority;
    int chargerSourcePriority;
    int machineType;
    int topology;
    int outputMode;
};

struct WarningData {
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

inline uint16_t calcCRC(const uint8_t *data, int len) {
    uint16_t crc = 0;
    for (int i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int j = 0; j < 8; j++) {
            if (crc & 0x8000)
                crc = (crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

inline int splitParts(const char *resp, int respLen, char parts[][16], int maxParts) {
    int partCount = 0;
    int cur = 0;
    for (int i = 0; i < respLen && partCount < maxParts; i++) {
        if (resp[i] == ' ') {
            if (cur > 0) {
                parts[partCount][cur] = '\0';
                partCount++;
                cur = 0;
            }
        } else if (cur < 15) {
            parts[partCount][cur++] = resp[i];
        }
    }
    if (cur > 0 && partCount < maxParts) {
        parts[partCount][cur] = '\0';
        partCount++;
    }
    return partCount;
}

inline bool parseStatus(const char *resp, int respLen, StatusData &status) {
    char parts[22][16];
    int partCount = splitParts(resp, respLen, parts, 22);
    if (partCount < 16) return false;

    int idx = 0;
    status.gridVoltage = (float)atof(parts[idx++]);
    status.gridFrequency = (float)atof(parts[idx++]);
    status.outputVoltage = (float)atof(parts[idx++]);
    status.outputFrequency = (float)atof(parts[idx++]);
    status.outputApparentPower = atoi(parts[idx++]);
    status.outputActivePower = atoi(parts[idx++]);
    status.outputLoadPercent = atoi(parts[idx++]);
    status.busVoltage = (float)atof(parts[idx++]);
    status.batteryVoltage = (float)atof(parts[idx++]);
    status.batteryChargeCurrent = atoi(parts[idx++]);
    status.batteryCapacity = atoi(parts[idx++]);
    status.heatsinkTemperature = atoi(parts[idx++]);
    status.pvInputCurrent = (float)atof(parts[idx++]);
    status.pvInputVoltage = (float)atof(parts[idx++]);
    status.batteryVoltageSCC = (float)atof(parts[idx++]);
    status.batteryDischargeCurrent = atoi(parts[idx++]);

    if (partCount > 16) {
        status.statusFlags = (uint8_t)strtol(parts[idx++], NULL, 2);
    }
    if (partCount > 19) {
        idx++; idx++;
        status.pvInputPower = atoi(parts[idx++]);
    } else {
        status.pvInputPower = (int)(status.pvInputVoltage * status.pvInputCurrent);
    }

    status.pvPower = status.pvInputPower > 0
        ? status.pvInputPower
        : (int)(status.pvInputVoltage * status.pvInputCurrent);
    status.isCharging = status.batteryChargeCurrent > 0;
    status.isGridAvailable = status.gridVoltage > 100;

    return true;
}

inline bool parseRating(const char *resp, int respLen, RatingData &rating) {
    char parts[26][16];
    int partCount = splitParts(resp, respLen, parts, 26);
    if (partCount < 18) return false;

    int idx = 0;
    rating.gridRatingVoltage = (float)atof(parts[idx++]);
    rating.gridRatingCurrent = (float)atof(parts[idx++]);
    rating.outputRatingVoltage = (float)atof(parts[idx++]);
    rating.outputRatingFrequency = (float)atof(parts[idx++]);
    rating.outputRatingCurrent = (float)atof(parts[idx++]);
    rating.outputRatingApparentPower = atoi(parts[idx++]);
    rating.outputRatingActivePower = atoi(parts[idx++]);
    rating.batteryRatingVoltage = (float)atof(parts[idx++]);
    rating.batteryRechargeVoltage = (float)atof(parts[idx++]);
    rating.batteryUnderVoltage = (float)atof(parts[idx++]);
    rating.batteryBulkVoltage = (float)atof(parts[idx++]);
    rating.batteryFloatVoltage = (float)atof(parts[idx++]);
    rating.batteryType = atoi(parts[idx++]);
    rating.maxACChargeCurrent = atoi(parts[idx++]);
    rating.maxChargeCurrent = atoi(parts[idx++]);
    rating.inputVoltageRange = atoi(parts[idx++]);
    rating.outputSourcePriority = atoi(parts[idx++]);
    rating.chargerSourcePriority = atoi(parts[idx++]);

    if (partCount > 18) idx++; // parallel max num — not modeled
    if (partCount > 19) rating.machineType = atoi(parts[idx++]);
    if (partCount > 20) rating.topology = atoi(parts[idx++]);
    if (partCount > 21) rating.outputMode = atoi(parts[idx++]);

    return true;
}

inline bool parseWarning(const char *resp, int respLen, WarningData &warning) {
    if (respLen < 32) return false;

    warning.inverterFault = resp[1] == '1';
    warning.busOver = resp[2] == '1';
    warning.busUnder = resp[3] == '1';
    warning.busSoftFail = resp[4] == '1';
    warning.lineFail = resp[5] == '1';
    warning.opvShort = resp[6] == '1';
    warning.overTemperature = resp[7] == '1';
    warning.fanLocked = resp[8] == '1';
    warning.batteryVoltageHigh = resp[9] == '1';
    warning.batteryLowAlarm = resp[10] == '1';
    warning.batteryUnderShutdown = resp[14] == '1';
    warning.overload = resp[15] == '1';
    warning.eepromFault = resp[16] == '1';
    warning.powerLimit = resp[17] == '1';
    warning.pvVoltageHigh = resp[18] == '1';
    warning.mpptOverload = resp[19] == '1';
    warning.batteryTooLowToCharge = resp[21] == '1';

    return true;
}

inline char modeChar(const char *resp, int respLen) {
    if (respLen < 1) return '?';
    return resp[0];
}

} // namespace voltronic
