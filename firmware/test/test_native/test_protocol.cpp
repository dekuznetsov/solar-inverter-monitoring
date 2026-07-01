#include <unity.h>
#include "voltronic_protocol.h"
#include "portal_logic.h"
#include "ota_logic.h"
#include <cstring>
#include <cmath>

using namespace voltronic;

void setUp(void) {}
void tearDown(void) {}

// ── CRC Tests ──

void test_crc_known_qpigs(void) {
    const char *cmd = "QPIGS";
    uint16_t crc = calcCRC((const uint8_t *)cmd, strlen(cmd));
    // Known CRC for "QPIGS" in Voltronic protocol: 0xB7A9
    TEST_ASSERT_EQUAL_HEX16(0xB7A9, crc);
}

void test_crc_known_qpiri(void) {
    const char *cmd = "QPIRI";
    uint16_t crc = calcCRC((const uint8_t *)cmd, strlen(cmd));
    TEST_ASSERT_EQUAL_HEX16(0xF854, crc);
}

void test_crc_known_qmod(void) {
    const char *cmd = "QMOD";
    uint16_t crc = calcCRC((const uint8_t *)cmd, strlen(cmd));
    TEST_ASSERT_EQUAL_HEX16(0x49C1, crc);
}

void test_crc_empty(void) {
    uint16_t crc = calcCRC(NULL, 0);
    TEST_ASSERT_EQUAL_HEX16(0x0000, crc);
}

void test_crc_single_byte(void) {
    uint8_t data = 0x41; // 'A'
    uint16_t crc = calcCRC(&data, 1);
    TEST_ASSERT_NOT_EQUAL(0, crc);
}

// ── splitParts Tests ──

void test_split_simple(void) {
    const char *input = "230.0 50.0 220.0";
    char parts[10][16];
    int count = splitParts(input, strlen(input), parts, 10);
    TEST_ASSERT_EQUAL(3, count);
    TEST_ASSERT_EQUAL_STRING("230.0", parts[0]);
    TEST_ASSERT_EQUAL_STRING("50.0", parts[1]);
    TEST_ASSERT_EQUAL_STRING("220.0", parts[2]);
}

void test_split_multiple_spaces(void) {
    const char *input = "230.0  50.0   220.0";
    char parts[10][16];
    int count = splitParts(input, strlen(input), parts, 10);
    TEST_ASSERT_EQUAL(3, count);
}

void test_split_trailing_space(void) {
    const char *input = "230.0 50.0 ";
    char parts[10][16];
    int count = splitParts(input, strlen(input), parts, 10);
    TEST_ASSERT_EQUAL(2, count);
}

void test_split_empty(void) {
    const char *input = "";
    char parts[10][16];
    int count = splitParts(input, strlen(input), parts, 10);
    TEST_ASSERT_EQUAL(0, count);
}

void test_split_max_parts(void) {
    const char *input = "1 2 3 4 5 6";
    char parts[3][16];
    int count = splitParts(input, strlen(input), parts, 3);
    TEST_ASSERT_EQUAL(3, count);
    TEST_ASSERT_EQUAL_STRING("1", parts[0]);
    TEST_ASSERT_EQUAL_STRING("3", parts[2]);
}

// ── parseStatus (QPIGS) Tests ──

// Real QPIGS response (20 fields):
// gridV gridHz outV outHz appPwr actPwr load% busV battV chgA batt% heatC pvA pvV battSCC dischgA flags ?? ?? pvPwr
static const char *QPIGS_RESPONSE =
    "230.0 50.0 230.0 50.0 0690 0530 018 376 54.00 013 094 0035 01.2 327.0 00.00 00000 00110110 00 00 00394";

void test_parse_status_valid(void) {
    StatusData s = {};
    bool ok = parseStatus(QPIGS_RESPONSE, strlen(QPIGS_RESPONSE), s);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 230.0, s.gridVoltage);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 50.0, s.gridFrequency);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 230.0, s.outputVoltage);
    TEST_ASSERT_EQUAL(690, s.outputApparentPower);
    TEST_ASSERT_EQUAL(530, s.outputActivePower);
    TEST_ASSERT_EQUAL(18, s.outputLoadPercent);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 54.0, s.batteryVoltage);
    TEST_ASSERT_EQUAL(13, s.batteryChargeCurrent);
    TEST_ASSERT_EQUAL(94, s.batteryCapacity);
    TEST_ASSERT_EQUAL(35, s.heatsinkTemperature);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 1.2, s.pvInputCurrent);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 327.0, s.pvInputVoltage);
    TEST_ASSERT_EQUAL(394, s.pvPower);
    TEST_ASSERT_TRUE(s.isCharging);
    TEST_ASSERT_TRUE(s.isGridAvailable);
}

void test_parse_status_no_grid(void) {
    const char *resp =
        "0.0 0.0 230.0 50.0 0300 0200 010 376 52.00 005 080 0030 02.0 320.0 00.00 00000 00100000 00 00 00640";
    StatusData s = {};
    bool ok = parseStatus(resp, strlen(resp), s);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 0.0, s.gridVoltage);
    TEST_ASSERT_FALSE(s.isGridAvailable);
    TEST_ASSERT_EQUAL(640, s.pvPower);
}

void test_parse_status_minimal_16_fields(void) {
    const char *resp =
        "230.0 50.0 230.0 50.0 0500 0400 015 376 53.00 000 085 0032 00.0 000.0 00.00 00000";
    StatusData s = {};
    bool ok = parseStatus(resp, strlen(resp), s);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_EQUAL(0, s.pvPower);
    TEST_ASSERT_FALSE(s.isCharging);
}

void test_parse_status_too_short(void) {
    const char *resp = "230.0 50.0 230.0";
    StatusData s = {};
    bool ok = parseStatus(resp, strlen(resp), s);
    TEST_ASSERT_FALSE(ok);
}

void test_parse_status_empty(void) {
    StatusData s = {};
    bool ok = parseStatus("", 0, s);
    TEST_ASSERT_FALSE(ok);
}

// ── parseRating (QPIRI) Tests ──

static const char *QPIRI_RESPONSE =
    "230.0 21.7 230.0 50.0 21.7 6200 5200 48.0 46.0 42.0 57.6 54.0 2 050 060 1 2 1 9 01 1 0 54.0 0 1";

void test_parse_rating_valid(void) {
    RatingData r = {};
    bool ok = parseRating(QPIRI_RESPONSE, strlen(QPIRI_RESPONSE), r);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 230.0, r.gridRatingVoltage);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 21.7, r.gridRatingCurrent);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 21.7, r.outputRatingCurrent);
    TEST_ASSERT_EQUAL(6200, r.outputRatingApparentPower);
    TEST_ASSERT_EQUAL(5200, r.outputRatingActivePower);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 48.0, r.batteryRatingVoltage);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 46.0, r.batteryRechargeVoltage);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 42.0, r.batteryUnderVoltage);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 57.6, r.batteryBulkVoltage);
    TEST_ASSERT_FLOAT_WITHIN(0.1, 54.0, r.batteryFloatVoltage);
    TEST_ASSERT_EQUAL(50, r.maxACChargeCurrent);
    TEST_ASSERT_EQUAL(60, r.maxChargeCurrent);
    TEST_ASSERT_EQUAL(2, r.outputSourcePriority);
    TEST_ASSERT_EQUAL(1, r.chargerSourcePriority);
    TEST_ASSERT_EQUAL(1, r.machineType);
    TEST_ASSERT_EQUAL(1, r.topology);
    TEST_ASSERT_EQUAL(0, r.outputMode);
}

void test_parse_rating_too_short(void) {
    const char *resp = "230.0 21.7 230.0";
    RatingData r = {};
    bool ok = parseRating(resp, strlen(resp), r);
    TEST_ASSERT_FALSE(ok);
}

// ── parseWarning (QPIWS) Tests ──

void test_parse_warning_all_clear(void) {
    const char *resp = "00000000000000000000000000000000000";
    WarningData w = {};
    bool ok = parseWarning(resp, strlen(resp), w);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_FALSE(w.inverterFault);
    TEST_ASSERT_FALSE(w.busOver);
    TEST_ASSERT_FALSE(w.overTemperature);
    TEST_ASSERT_FALSE(w.overload);
    TEST_ASSERT_FALSE(w.pvVoltageHigh);
}

void test_parse_warning_faults_set(void) {
    // Position 1=inverterFault, 7=overTemperature, 15=overload
    char resp[36] = "00000000000000000000000000000000000";
    resp[1] = '1';  // inverterFault
    resp[7] = '1';  // overTemperature
    resp[15] = '1'; // overload
    WarningData w = {};
    bool ok = parseWarning(resp, strlen(resp), w);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(w.inverterFault);
    TEST_ASSERT_TRUE(w.overTemperature);
    TEST_ASSERT_TRUE(w.overload);
    TEST_ASSERT_FALSE(w.busOver);
    TEST_ASSERT_FALSE(w.lineFail);
}

void test_parse_warning_too_short(void) {
    const char *resp = "000000";
    WarningData w = {};
    bool ok = parseWarning(resp, strlen(resp), w);
    TEST_ASSERT_FALSE(ok);
}

// ── Mode parsing Tests ──

void test_mode_line(void) {
    TEST_ASSERT_EQUAL('L', modeChar("L", 1));
}

void test_mode_battery(void) {
    TEST_ASSERT_EQUAL('B', modeChar("B", 1));
}

void test_mode_standby(void) {
    TEST_ASSERT_EQUAL('S', modeChar("S", 1));
}

void test_mode_empty(void) {
    TEST_ASSERT_EQUAL('?', modeChar("", 0));
}

// ── Portal setup validation Tests ──

void test_setup_valid_all_fields(void) {
    TEST_ASSERT_TRUE(portal::isSetupValid("MyWiFi", "proj.firebaseio.com", "AIzaKey", "tok-123", "Inverter", "pass"));
}

void test_setup_invalid_empty_ssid(void) {
    TEST_ASSERT_FALSE(portal::isSetupValid("", "proj.firebaseio.com", "AIzaKey", "tok-123", "Inverter", "pass"));
}

void test_setup_invalid_empty_fb_host(void) {
    TEST_ASSERT_FALSE(portal::isSetupValid("MyWiFi", "", "AIzaKey", "tok-123", "Inverter", "pass"));
}

void test_setup_invalid_empty_fb_key(void) {
    TEST_ASSERT_FALSE(portal::isSetupValid("MyWiFi", "proj.firebaseio.com", "", "tok-123", "Inverter", "pass"));
}

void test_setup_invalid_empty_token(void) {
    TEST_ASSERT_FALSE(portal::isSetupValid("MyWiFi", "proj.firebaseio.com", "AIzaKey", "", "Inverter", "pass"));
}

void test_setup_invalid_empty_name(void) {
    TEST_ASSERT_FALSE(portal::isSetupValid("MyWiFi", "proj.firebaseio.com", "AIzaKey", "tok-123", "", "pass"));
}

void test_setup_invalid_short_password(void) {
    TEST_ASSERT_FALSE(portal::isSetupValid("MyWiFi", "proj.firebaseio.com", "AIzaKey", "tok-123", "Inverter", "abc"));
}

void test_setup_valid_password_exactly_4_chars(void) {
    TEST_ASSERT_TRUE(portal::isSetupValid("MyWiFi", "proj.firebaseio.com", "AIzaKey", "tok-123", "Inverter", "abcd"));
}

// ── Portal cookie auth Tests ──

void test_cookie_has_token_match(void) {
    TEST_ASSERT_TRUE(portal::cookieHasToken("token=abc123def456; Path=/", "abc123def456"));
}

void test_cookie_has_token_no_match(void) {
    TEST_ASSERT_FALSE(portal::cookieHasToken("token=wrongtoken; Path=/", "abc123def456"));
}

void test_cookie_has_token_empty_cookie(void) {
    TEST_ASSERT_FALSE(portal::cookieHasToken("", "abc123def456"));
}

void test_cookie_has_token_empty_token(void) {
    TEST_ASSERT_FALSE(portal::cookieHasToken("token=abc123def456; Path=/", ""));
}

void test_cookie_has_token_among_multiple_cookies(void) {
    TEST_ASSERT_TRUE(portal::cookieHasToken("other=xyz; token=abc123def456; another=1", "abc123def456"));
}

// ── OTA upload validation Tests ──

void test_ota_bin_extension_valid(void) {
    TEST_ASSERT_TRUE(ota::hasBinExtension("firmware.bin"));
}

void test_ota_bin_extension_invalid(void) {
    TEST_ASSERT_FALSE(ota::hasBinExtension("firmware.txt"));
}

void test_ota_bin_extension_too_short(void) {
    TEST_ASSERT_FALSE(ota::hasBinExtension("bin"));
}

void test_ota_bin_extension_case_sensitive(void) {
    TEST_ASSERT_FALSE(ota::hasBinExtension("firmware.BIN"));
}

void test_ota_upload_size_valid(void) {
    TEST_ASSERT_TRUE(ota::isUploadSizeValid(1000, 2000));
}

void test_ota_upload_size_exactly_at_limit(void) {
    TEST_ASSERT_TRUE(ota::isUploadSizeValid(2000, 2000));
}

void test_ota_upload_size_too_large(void) {
    TEST_ASSERT_FALSE(ota::isUploadSizeValid(2001, 2000));
}

void test_ota_upload_size_zero(void) {
    TEST_ASSERT_FALSE(ota::isUploadSizeValid(0, 2000));
}

// ── Main ──

int main(int argc, char **argv) {
    UNITY_BEGIN();

    // CRC
    RUN_TEST(test_crc_known_qpigs);
    RUN_TEST(test_crc_known_qpiri);
    RUN_TEST(test_crc_known_qmod);
    RUN_TEST(test_crc_empty);
    RUN_TEST(test_crc_single_byte);

    // Split
    RUN_TEST(test_split_simple);
    RUN_TEST(test_split_multiple_spaces);
    RUN_TEST(test_split_trailing_space);
    RUN_TEST(test_split_empty);
    RUN_TEST(test_split_max_parts);

    // Status
    RUN_TEST(test_parse_status_valid);
    RUN_TEST(test_parse_status_no_grid);
    RUN_TEST(test_parse_status_minimal_16_fields);
    RUN_TEST(test_parse_status_too_short);
    RUN_TEST(test_parse_status_empty);

    // Rating
    RUN_TEST(test_parse_rating_valid);
    RUN_TEST(test_parse_rating_too_short);

    // Warning
    RUN_TEST(test_parse_warning_all_clear);
    RUN_TEST(test_parse_warning_faults_set);
    RUN_TEST(test_parse_warning_too_short);

    // Mode
    RUN_TEST(test_mode_line);
    RUN_TEST(test_mode_battery);
    RUN_TEST(test_mode_standby);
    RUN_TEST(test_mode_empty);

    // Portal setup validation
    RUN_TEST(test_setup_valid_all_fields);
    RUN_TEST(test_setup_invalid_empty_ssid);
    RUN_TEST(test_setup_invalid_empty_fb_host);
    RUN_TEST(test_setup_invalid_empty_fb_key);
    RUN_TEST(test_setup_invalid_empty_token);
    RUN_TEST(test_setup_invalid_empty_name);
    RUN_TEST(test_setup_invalid_short_password);
    RUN_TEST(test_setup_valid_password_exactly_4_chars);

    // Portal cookie auth
    RUN_TEST(test_cookie_has_token_match);
    RUN_TEST(test_cookie_has_token_no_match);
    RUN_TEST(test_cookie_has_token_empty_cookie);
    RUN_TEST(test_cookie_has_token_empty_token);
    RUN_TEST(test_cookie_has_token_among_multiple_cookies);

    // OTA upload validation
    RUN_TEST(test_ota_bin_extension_valid);
    RUN_TEST(test_ota_bin_extension_invalid);
    RUN_TEST(test_ota_bin_extension_too_short);
    RUN_TEST(test_ota_bin_extension_case_sensitive);
    RUN_TEST(test_ota_upload_size_valid);
    RUN_TEST(test_ota_upload_size_exactly_at_limit);
    RUN_TEST(test_ota_upload_size_too_large);
    RUN_TEST(test_ota_upload_size_zero);

    return UNITY_END();
}
