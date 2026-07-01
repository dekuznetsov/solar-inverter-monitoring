#include "voltronic.h"

Voltronic::Voltronic(HardwareSerial &serial) : _serial(serial) {}

void Voltronic::begin(int baud, int rxPin, int txPin) {
    _serial.begin(baud, SERIAL_8N1, rxPin, txPin);
}

bool Voltronic::sendWithCRC(const String &cmd) {
    uint16_t crc = voltronic::calcCRC((const uint8_t *)cmd.c_str(), cmd.length());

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
    return voltronic::parseStatus(resp.c_str(), resp.length(), status);
}

bool Voltronic::queryRating(InverterRating &rating) {
    String resp = sendCommand("QPIRI");
    return voltronic::parseRating(resp.c_str(), resp.length(), rating);
}

bool Voltronic::queryWarning(InverterWarning &warning) {
    String resp = sendCommand("QPIWS");
    return voltronic::parseWarning(resp.c_str(), resp.length(), warning);
}

bool Voltronic::queryMode(String &mode) {
    String resp = sendCommand("QMOD");
    if (resp.length() < 1) return false;
    switch (voltronic::modeChar(resp.c_str(), resp.length())) {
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
