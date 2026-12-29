#include "wifi_config_storage.h"
#include <Preferences.h>

static const char *NVS_NAMESPACE = "wificfg";
static const char *KEY_SSID = "ssid";
static const char *KEY_PASS = "pass";
static const char *KEY_TZ   = "tz";
static const char *KEY_INIT = "init";

bool hasSavedWiFiConfig() {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, true)) {
        return false;
    }
    bool init = prefs.getBool(KEY_INIT, false);
    String ssid = prefs.getString(KEY_SSID, "");
    prefs.end();
    return init && (ssid.length() > 0);
}

bool loadWiFiConfig(String &ssid, String &password, int &tzHours) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, true)) {
        return false;
    }
    bool init = prefs.getBool(KEY_INIT, false);
    if (!init) {
        prefs.end();
        return false;
    }

    ssid = prefs.getString(KEY_SSID, "");
    password = prefs.getString(KEY_PASS, "");
    tzHours = prefs.getInt(KEY_TZ, 8); // 默认 UTC+8
    prefs.end();

    return (ssid.length() > 0);
}

bool saveWiFiConfig(const String &ssid, const String &password, int tzHours) {
    if (ssid.length() == 0) {
        return false;
    }

    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        return false;
    }

    prefs.putString(KEY_SSID, ssid);
    prefs.putString(KEY_PASS, password);
    prefs.putInt(KEY_TZ, tzHours);
    prefs.putBool(KEY_INIT, true);
    prefs.end();

    Serial.printf("[NVS] Saved Wi-Fi config: SSID='%s', TZ=%d\n", ssid.c_str(), tzHours);
    return true;
}

void clearWiFiConfig() {
    Preferences prefs;
    if (prefs.begin(NVS_NAMESPACE, false)) {
        prefs.clear();
        prefs.end();
        Serial.println("[NVS] Wi-Fi config cleared.");
    }
}
