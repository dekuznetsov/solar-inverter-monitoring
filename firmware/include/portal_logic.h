#pragma once

#include <cstring>

namespace portal {

inline bool isSetupValid(const char *wifiSSID, const char *firebaseHost,
                          const char *firebaseApiKey, const char *deviceToken,
                          const char *deviceName, const char *devicePassword) {
    if (strlen(wifiSSID) == 0) return false;
    if (strlen(firebaseHost) == 0) return false;
    if (strlen(firebaseApiKey) == 0) return false;
    if (strlen(deviceToken) == 0) return false;
    if (strlen(deviceName) == 0) return false;
    if (strlen(devicePassword) < 4) return false;
    return true;
}

inline bool cookieHasToken(const char *cookie, const char *token) {
    if (strlen(token) == 0) return false;
    char needle[64] = "token=";
    strncat(needle, token, sizeof(needle) - strlen(needle) - 1);
    return strstr(cookie, needle) != nullptr;
}

} // namespace portal
