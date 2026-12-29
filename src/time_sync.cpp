#include "time_sync.h"
#include "wifi_config_storage.h"

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#include <WiFi.h>
#include <WiFiMulti.h>
#include <esp_wifi.h>
#include <time.h>
#include <M5CoreInk.h>

static void powerOffWiFi() {
    Serial.println("[Wi-Fi] Disconnecting and powering down RF...");
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    esp_wifi_stop();
    Serial.println("[Wi-Fi] RF transceiver completely shut down.");
}

static bool performNtpAndSaveRTC(int tzHours) {
    long gmtOffset_sec = tzHours * 3600;
    const int daylightOffset_sec = 0;
    configTime(gmtOffset_sec, daylightOffset_sec, "ntp1.aliyun.com", "pool.ntp.org", "time.nist.gov");

    Serial.printf("[NTP] Fetching network time via NTP (TZ: UTC%+d)...\n", tzHours);
    struct tm timeinfo;
    bool ntpSuccess = getLocalTime(&timeinfo, 5000); // 最多等待 5 秒

    if (ntpSuccess) {
        Serial.printf("[NTP] Got time: %04d-%02d-%02d %02d:%02d:%02d (weekday: %d)\n",
                      timeinfo.tm_year + 1900,
                      timeinfo.tm_mon + 1,
                      timeinfo.tm_mday,
                      timeinfo.tm_hour,
                      timeinfo.tm_min,
                      timeinfo.tm_sec,
                      timeinfo.tm_wday);

        // 写入硬件 RTC (BM8563)
        RTC_TimeTypeDef rtcTime(timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        RTC_DateTypeDef rtcDate(timeinfo.tm_wday,
                                timeinfo.tm_mon + 1,
                                timeinfo.tm_mday,
                                timeinfo.tm_year + 1900);

        M5.rtc.SetTime(&rtcTime);
        M5.rtc.SetDate(&rtcDate);

        RTC_TimeTypeDef checkTime;
        RTC_DateTypeDef checkDate;
        M5.rtc.GetTime(&checkTime);
        M5.rtc.GetDate(&checkDate);
        Serial.printf("[BM8563] Hardware RTC updated: %04d-%02d-%02d %02d:%02d:%02d\n",
                      checkDate.Year, checkDate.Month, checkDate.Date,
                      checkTime.Hours, checkTime.Minutes, checkTime.Seconds);
    } else {
        Serial.println("[NTP] Failed to obtain time from NTP servers.");
    }
    return ntpSuccess;
}

bool syncNtpTimeWithCredentials(const char *ssid, const char *password, int tzHours, uint32_t timeoutMs) {
    if (!ssid || strlen(ssid) == 0) {
        Serial.println("[Wi-Fi] Empty SSID, cannot connect.");
        powerOffWiFi();
        return false;
    }

    Serial.println("========================================");
    Serial.printf("[Wi-Fi] Connecting to '%s' (timeout: %u ms)...\n", ssid, timeoutMs);

    WiFi.disconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    uint32_t startMs = millis();
    bool connected = false;
    while (millis() - startMs < timeoutMs) {
        if (WiFi.status() == WL_CONNECTED) {
            connected = true;
            break;
        }
        delay(150);
        Serial.print(".");
    }
    Serial.println();

    if (!connected) {
        Serial.println("[Wi-Fi] Connection timed out!");
        powerOffWiFi();
        return false;
    }

    Serial.printf("[Wi-Fi] Connected! IP: %s, RSSI: %d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());

    bool ok = performNtpAndSaveRTC(tzHours);
    powerOffWiFi();
    Serial.println("========================================");
    return ok;
}

bool syncNtpTime(uint32_t timeoutMs) {
    // 1. 优先检查 NVS 中用户配置的 Wi-Fi 凭证
    String savedSSID, savedPass;
    int savedTZ = 8;
    if (loadWiFiConfig(savedSSID, savedPass, savedTZ) && savedSSID.length() > 0) {
        Serial.printf("[NTP] Using user Wi-Fi credentials from NVS (SSID: '%s', TZ: %+d)\n",
                      savedSSID.c_str(), savedTZ);
        return syncNtpTimeWithCredentials(savedSSID.c_str(), savedPass.c_str(), savedTZ, timeoutMs);
    }

    // 2. 回退到编译期 config.h / config.example.h 中的 AP 列表
    if (WIFI_AP_COUNT == 0) {
        Serial.println("[NTP] No Wi-Fi configured in NVS or config.h, skip NTP sync.");
        powerOffWiFi();
        return false;
    }

    Serial.println("========================================");
    Serial.printf("[Wi-Fi] No NVS credentials. Fallback to WiFiMulti with %u candidate APs...\n",
                  (unsigned int)WIFI_AP_COUNT);

    WiFiMulti wifiMulti;
    for (size_t i = 0; i < WIFI_AP_COUNT; ++i) {
        if (WIFI_AP_LIST[i].ssid && strlen(WIFI_AP_LIST[i].ssid) > 0) {
            wifiMulti.addAP(WIFI_AP_LIST[i].ssid, WIFI_AP_LIST[i].password);
            Serial.printf("  - Added AP: %s\n", WIFI_AP_LIST[i].ssid);
        }
    }

    WiFi.mode(WIFI_STA);
    uint32_t startMs = millis();
    bool connected = false;

    Serial.printf("[Wi-Fi] Connecting (timeout: %u ms)...\n", timeoutMs);
    while (millis() - startMs < timeoutMs) {
        if (wifiMulti.run() == WL_CONNECTED) {
            connected = true;
            break;
        }
        delay(150);
        Serial.print(".");
    }
    Serial.println();

    if (!connected) {
        Serial.println("[Wi-Fi] Fallback connection timed out! Continuing with RTC offline time.");
        powerOffWiFi();
        return false;
    }

    Serial.printf("[Wi-Fi] Connected to '%s', IP: %s, RSSI: %d dBm\n",
                  WiFi.SSID().c_str(),
                  WiFi.localIP().toString().c_str(),
                  WiFi.RSSI());

    bool ok = performNtpAndSaveRTC(8); // 默认 UTC+8
    powerOffWiFi();
    Serial.println("========================================");
    return ok;
}
