#include "voltronic.h"

Voltronic::Voltronic(HardwareSerial &serial) : _serial(serial) {}

void Voltronic::begin(int baud, int rxPin, int txPin) {
    _serial.begin(baud, SERIAL_8N1, rxPin, txPin);
}

uint16_t Voltronic::calcCRC(const uint8_t *data, int len) {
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

bool Voltronic::sendWithCRC(const String &cmd) {
    uint16_t crc = calcCRC((const uint8_t *)cmd.c_str(), cmd.length());

    uint8_t crcHigh = (crc >> 8) & 0xFF;
    uint8_t crcLow = crc & 0xFF;
    // CRC bytes must not be 0x0a or 0x0d (reserved)
    if (crcHigh == 0x28 || crcHigh == 0x0d || crcHigh == 0x0a) crcHigh++;
    if (crcLow == 0x28 || crcLow == 0x0d || crcLow == 0x0a) crcLow++;

    _serial.print(cmd);
    _serial.write(crcHigh);
    _serial.write(crcLow);
    _serial.write(0x0d); // CR terminator
    return true;
}

String Voltronic::readResponse() {
    String response = "";
    unsigned long start = millis();
    while (millis() - start < 2000) {
        while (_serial.available()) {
            char c = _serial.read();
            if (c == 0x0d) {
                return response;
            }
            response += c;
        }
        delay(10);
    }
    return response;
}

String Voltronic::sendCommand(const String &cmd) {
    while (_serial.available()) _serial.read(); // flush
    sendWithCRC(cmd);
    String resp = readResponse();
    // Strip leading '(' and trailing CRC (2 bytes)
    if (resp.length() > 3 && resp.charAt(0) == '(') {
        resp = resp.substring(1, resp.length() - 2);
    }
    return resp;
}

bool Voltronic::queryStatus(InverterStatus &status) {
    String resp = sendCommand("QPIGS");
    return parseStatus(resp, status);
}

bool Voltronic::queryRating(InverterRating &rating) {
    String resp = sendCommand("QPIRI");
    return parseRating(resp, rating);
}

bool Voltronic::queryWarning(InverterWarning &warning) {
    String resp = sendCommand("QPIWS");
    return parseWarning(resp, warning);
}

bool Voltronic::queryMode(String &mode) {
    String resp = sendCommand("QMOD");
    if (resp.length() < 1) return false;
    char m = resp.charAt(0);
    switch (m) {
        case 'P': mode = "Power On"; break;
        case 'S': mode = "Standby"; break;
        case 'L': mode = "Line"; break;
        case 'B': mode = "Battery"; break;
        case 'F': mode = "Fault"; break;
        case 'H': mode = "Power Saving"; break;
        default:  mode = "Unknown"; break;
    }
    return true;
}

bool Voltronic::parseStatus(const String &resp, InverterStatus &status) {
    // QPIGS response format:
    // AAAA BB.B CCC.C DD.D EEEE FFFF GG HHH.H II.I JJJ KKK LLL MM.M NN.N OO.O PPPPP bbbbbbbb QQ RRRR
    // Space-separated values
    int idx = 0;
    String parts[22];
    int partCount = 0;
    String current = "";

    for (int i = 0; i < (int)resp.length(); i++) {
        if (resp.charAt(i) == ' ') {
            if (current.length() > 0) {
                parts[partCount++] = current;
                current = "";
                if (partCount >= 22) break;
            }
        } else {
            current += resp.charAt(i);
        }
    }
    if (current.length() > 0 && partCount < 22) {
        parts[partCount++] = current;
    }

    if (partCount < 16) return false;

    idx = 0;
    status.gridVoltage = parts[idx++].toFloat();
    status.gridFrequency = parts[idx++].toFloat();
    status.outputVoltage = parts[idx++].toFloat();
    status.outputFrequency = parts[idx++].toFloat();
    status.outputApparentPower = parts[idx++].toInt();
    status.outputActivePower = parts[idx++].toInt();
    status.outputLoadPercent = parts[idx++].toInt();
    status.busVoltage = parts[idx++].toFloat();
    status.batteryVoltage = parts[idx++].toFloat();
    status.batteryChargeCurrent = parts[idx++].toInt();
    status.batteryCapacity = parts[idx++].toInt();
    status.heatsinkTemperature = parts[idx++].toInt();
    status.pvInputCurrent = parts[idx++].toFloat();
    status.pvInputVoltage = parts[idx++].toFloat();
    status.batteryVoltageSCC = parts[idx++].toFloat();
    status.batteryDischargeCurrent = parts[idx++].toInt();

    if (partCount > 16) {
        String flags = parts[idx++];
        status.statusFlags = (uint8_t)strtol(flags.c_str(), NULL, 2);
    }
    if (partCount > 19) {
        idx++; // skip
        idx++; // skip
        status.pvInputPower = parts[idx++].toInt();
    } else {
        status.pvInputPower = (int)(status.pvInputVoltage * status.pvInputCurrent);
    }

    status.pvPower = status.pvInputPower > 0 ? status.pvInputPower : (int)(status.pvInputVoltage * status.pvInputCurrent);
    status.isCharging = status.batteryChargeCurrent > 0;
    status.isGridAvailable = status.gridVoltage > 100;

    return true;
}

bool Voltronic::parseRating(const String &resp, InverterRating &rating) {
    String parts[22];
    int partCount = 0;
    String current = "";

    for (int i = 0; i < (int)resp.length(); i++) {
        if (resp.charAt(i) == ' ') {
            if (current.length() > 0) {
                parts[partCount++] = current;
                current = "";
                if (partCount >= 22) break;
            }
        } else {
            current += resp.charAt(i);
        }
    }
    if (current.length() > 0 && partCount < 22) {
        parts[partCount++] = current;
    }

    if (partCount < 16) return false;

    int idx = 0;
    rating.gridRatingVoltage = parts[idx++].toFloat();
    rating.gridRatingCurrent = parts[idx++].toFloat();
    rating.outputRatingVoltage = parts[idx++].toFloat();
    rating.outputRatingFrequency = parts[idx++].toFloat();
    rating.outputRatingApparentPower = parts[idx++].toInt();
    rating.outputRatingActivePower = parts[idx++].toInt();
    rating.batteryRatingVoltage = parts[idx++].toFloat();
    rating.batteryRechargeVoltage = parts[idx++].toFloat();
    rating.batteryBulkVoltage = parts[idx++].toFloat();
    rating.batteryFloatVoltage = parts[idx++].toFloat();
    rating.batteryType = parts[idx++].toInt();
    rating.maxChargeCurrent = parts[idx++].toInt();
    rating.maxACChargeCurrent = parts[idx++].toInt();
    rating.inputVoltageRange = parts[idx++].toInt();
    rating.outputSourcePriority = parts[idx++].toInt();
    rating.chargerSourcePriority = parts[idx++].toInt();

    if (partCount > 16) rating.machineType = parts[idx++].toInt();
    if (partCount > 17) rating.topology = parts[idx++].toInt();
    if (partCount > 18) rating.outputMode = parts[idx++].toInt();

    return true;
}

bool Voltronic::parseWarning(const String &resp, InverterWarning &warning) {
    if (resp.length() < 32) return false;

    warning.inverterFault = resp.charAt(1) == '1';
    warning.busOver = resp.charAt(2) == '1';
    warning.busUnder = resp.charAt(3) == '1';
    warning.busSoftFail = resp.charAt(4) == '1';
    warning.lineFail = resp.charAt(5) == '1';
    warning.opvShort = resp.charAt(6) == '1';
    warning.overTemperature = resp.charAt(7) == '1';
    warning.fanLocked = resp.charAt(8) == '1';
    warning.batteryVoltageHigh = resp.charAt(9) == '1';
    warning.batteryLowAlarm = resp.charAt(10) == '1';
    warning.batteryUnderShutdown = resp.charAt(14) == '1';
    warning.overload = resp.charAt(15) == '1';
    warning.eepromFault = resp.charAt(16) == '1';
    warning.powerLimit = resp.charAt(17) == '1';
    warning.pvVoltageHigh = resp.charAt(18) == '1';
    warning.mpptOverload = resp.charAt(19) == '1';
    warning.batteryTooLowToCharge = resp.charAt(21) == '1';

    return true;
}

// Control commands
bool Voltronic::setOutputSourcePriority(int priority) {
    String cmd = "POP0" + String(priority);
    String resp = sendCommand(cmd);
    return resp.startsWith("ACK");
}

bool Voltronic::setChargerPriority(int priority) {
    String cmd = "PCP0" + String(priority);
    String resp = sendCommand(cmd);
    return resp.startsWith("ACK");
}

bool Voltronic::setBatteryRechargeVoltage(float voltage) {
    char buf[16];
    snprintf(buf, sizeof(buf), "PBCV%04.1f", voltage);
    String resp = sendCommand(String(buf));
    return resp.startsWith("ACK");
}

bool Voltronic::setBatteryBulkVoltage(float voltage) {
    char buf[16];
    snprintf(buf, sizeof(buf), "PCVV%04.1f", voltage);
    String resp = sendCommand(String(buf));
    return resp.startsWith("ACK");
}

bool Voltronic::setBatteryFloatVoltage(float voltage) {
    char buf[16];
    snprintf(buf, sizeof(buf), "PBFT%04.1f", voltage);
    String resp = sendCommand(String(buf));
    return resp.startsWith("ACK");
}

bool Voltronic::setMaxChargeCurrent(int amps) {
    char buf[16];
    snprintf(buf, sizeof(buf), "MNCHGC0%02d", amps);
    String resp = sendCommand(String(buf));
    return resp.startsWith("ACK");
}

bool Voltronic::setMaxACChargeCurrent(int amps) {
    char buf[16];
    snprintf(buf, sizeof(buf), "MUCHGC0%02d", amps);
    String resp = sendCommand(String(buf));
    return resp.startsWith("ACK");
}

bool Voltronic::setBatteryDischargeVoltage(float voltage) {
    char buf[16];
    snprintf(buf, sizeof(buf), "PSDV%04.1f", voltage);
    String resp = sendCommand(String(buf));
    return resp.startsWith("ACK");
}

void Voltronic::statusToJson(const InverterStatus &status, JsonDocument &doc) {
    doc["gridVoltage"] = status.gridVoltage;
    doc["gridFrequency"] = status.gridFrequency;
    doc["outputVoltage"] = status.outputVoltage;
    doc["outputFrequency"] = status.outputFrequency;
    doc["outputApparentPower"] = status.outputApparentPower;
    doc["outputActivePower"] = status.outputActivePower;
    doc["outputLoadPercent"] = status.outputLoadPercent;
    doc["busVoltage"] = status.busVoltage;
    doc["batteryVoltage"] = status.batteryVoltage;
    doc["batteryChargeCurrent"] = status.batteryChargeCurrent;
    doc["batteryCapacity"] = status.batteryCapacity;
    doc["heatsinkTemperature"] = status.heatsinkTemperature;
    doc["pvInputCurrent"] = status.pvInputCurrent;
    doc["pvInputVoltage"] = status.pvInputVoltage;
    doc["pvPower"] = status.pvPower;
    doc["batteryVoltageSCC"] = status.batteryVoltageSCC;
    doc["batteryDischargeCurrent"] = status.batteryDischargeCurrent;
    doc["isCharging"] = status.isCharging;
    doc["isGridAvailable"] = status.isGridAvailable;
}

void Voltronic::ratingToJson(const InverterRating &rating, JsonDocument &doc) {
    doc["gridRatingVoltage"] = rating.gridRatingVoltage;
    doc["outputRatingVoltage"] = rating.outputRatingVoltage;
    doc["outputRatingFrequency"] = rating.outputRatingFrequency;
    doc["outputRatingApparentPower"] = rating.outputRatingApparentPower;
    doc["outputRatingActivePower"] = rating.outputRatingActivePower;
    doc["batteryRatingVoltage"] = rating.batteryRatingVoltage;
    doc["batteryRechargeVoltage"] = rating.batteryRechargeVoltage;
    doc["batteryBulkVoltage"] = rating.batteryBulkVoltage;
    doc["batteryFloatVoltage"] = rating.batteryFloatVoltage;
    doc["batteryType"] = rating.batteryType;
    doc["maxChargeCurrent"] = rating.maxChargeCurrent;
    doc["maxACChargeCurrent"] = rating.maxACChargeCurrent;
    doc["outputSourcePriority"] = rating.outputSourcePriority;
    doc["chargerSourcePriority"] = rating.chargerSourcePriority;
}

void Voltronic::warningToJson(const InverterWarning &warning, JsonDocument &doc) {
    doc["inverterFault"] = warning.inverterFault;
    doc["busOver"] = warning.busOver;
    doc["busUnder"] = warning.busUnder;
    doc["lineFail"] = warning.lineFail;
    doc["overTemperature"] = warning.overTemperature;
    doc["fanLocked"] = warning.fanLocked;
    doc["batteryVoltageHigh"] = warning.batteryVoltageHigh;
    doc["batteryLowAlarm"] = warning.batteryLowAlarm;
    doc["batteryUnderShutdown"] = warning.batteryUnderShutdown;
    doc["overload"] = warning.overload;
    doc["pvVoltageHigh"] = warning.pvVoltageHigh;
    doc["mpptOverload"] = warning.mpptOverload;
}
