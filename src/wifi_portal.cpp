#include "wifi_portal.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <esp_wifi.h>
#include <M5CoreInk.h>

#include "wifi_config_storage.h"
#include "ui_dashboard.h"
#include "time_sync.h"

static const char *AP_SSID = "CoreInk-Setup";
static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_NETMASK(255, 255, 255, 0);
static const byte DNS_PORT = 53;

static WebServer s_server(80);
static DNSServer s_dnsServer;

static volatile bool s_configReceived = false;
static String s_newSSID = "";
static String s_newPass = "";
static int s_newTZ = 8;

static const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
  <title>CoreInk Wi-Fi Setup</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif; }
    body { background-color: #f2f3f5; color: #1f2329; display: flex; justify-content: center; align-items: flex-start; min-height: 100vh; padding: 20px 14px; }
    .card { background: #ffffff; width: 100%; max-width: 420px; border-radius: 16px; box-shadow: 0 4px 20px rgba(0,0,0,0.06); padding: 26px 22px; border: 1px solid #e4e7ed; }
    .header { text-align: center; margin-bottom: 22px; }
    .header h1 { font-size: 20px; font-weight: 700; color: #111; letter-spacing: -0.3px; }
    .header p { font-size: 13px; color: #646a73; margin-top: 4px; }
    .section-title { font-size: 12px; font-weight: 600; text-transform: uppercase; color: #8f959e; margin-bottom: 8px; margin-top: 18px; letter-spacing: 0.5px; }
    .wifi-list { max-height: 160px; overflow-y: auto; border: 1px solid #dee0e3; border-radius: 10px; margin-bottom: 16px; background: #fafbfc; }
    .wifi-item { display: flex; justify-content: space-between; align-items: center; padding: 10px 14px; border-bottom: 1px solid #f0f1f2; cursor: pointer; font-size: 14px; color: #1f2329; transition: background 0.15s; }
    .wifi-item:last-child { border-bottom: none; }
    .wifi-item:hover, .wifi-item:active { background: #eef2fe; }
    .wifi-item .rssi { font-size: 11px; color: #8f959e; font-weight: 500; }
    .form-group { margin-bottom: 16px; }
    label { display: block; font-size: 13px; font-weight: 600; color: #333; margin-bottom: 6px; }
    input, select { width: 100%; padding: 12px 14px; font-size: 15px; border: 1.5px solid #d0d3d6; border-radius: 10px; background: #fff; color: #111; outline: none; transition: border 0.2s; }
    input:focus, select:focus { border-color: #111; }
    .btn { display: block; width: 100%; padding: 14px; font-size: 16px; font-weight: 600; text-align: center; color: #fff; background: #111; border: none; border-radius: 10px; cursor: pointer; margin-top: 22px; transition: opacity 0.2s; }
    .btn:active { opacity: 0.85; }
    .note { font-size: 12px; color: #8f959e; text-align: center; margin-top: 14px; line-height: 1.5; }
  </style>
</head>
<body>
  <div class="card">
    <div class="header">
      <h1>CoreInk Wi-Fi Config</h1>
      <p>Humidor & Environmental Monitor</p>
    </div>

    <div class="section-title">Nearby 2.4G Wi-Fi (Tap to select)</div>
    <div class="wifi-list" id="wifiList">
      <div style="padding: 14px; text-align:center; color:#888; font-size:13px;">Scanning networks...</div>
    </div>

    <form method="POST" action="/save">
      <div class="form-group">
        <label for="ssid">Wi-Fi SSID</label>
        <input type="text" id="ssid" name="ssid" required placeholder="Select above or enter SSID">
      </div>
      <div class="form-group">
        <label for="pass">Password</label>
        <input type="password" id="pass" name="pass" placeholder="Enter Wi-Fi password">
      </div>
      <div class="form-group">
        <label for="tz">Timezone</label>
        <select id="tz" name="tz">
          <option value="-8">UTC-8 (Pacific Time: LA, Vancouver)</option>
          <option value="-5">UTC-5 (Eastern Time: NY, Toronto)</option>
          <option value="0">UTC+0 (GMT: London, Lisbon)</option>
          <option value="1">UTC+1 (Central Europe: Paris, Berlin)</option>
          <option value="2">UTC+2 (Eastern Europe: Athens, Cairo)</option>
          <option value="7">UTC+7 (Bangkok, Jakarta)</option>
          <option value="8" selected>UTC+8 (Beijing, HK, Singapore, Perth)</option>
          <option value="9">UTC+9 (Tokyo, Seoul)</option>
          <option value="10">UTC+10 (Sydney, Melbourne)</option>
        </select>
      </div>
      <button type="submit" class="btn">Save & Sync Time</button>
    </form>
    <div class="note">Once saved, CoreInk will sync RTC via NTP and completely power down Wi-Fi RF for battery saving.</div>
  </div>

  <script>
    fetch('/scan')
      .then(res => res.json())
      .then(networks => {
        const list = document.getElementById('wifiList');
        if (!networks || networks.length === 0) {
          list.innerHTML = '<div style="padding:14px; text-align:center; color:#888; font-size:13px;">No Wi-Fi found. Enter manually.</div>';
          return;
        }
        list.innerHTML = '';
        networks.forEach(net => {
          const item = document.createElement('div');
          item.className = 'wifi-item';
          item.innerHTML = `<span>${net.ssid}</span><span class="rssi">${net.rssi} dBm</span>`;
          item.onclick = () => { document.getElementById('ssid').value = net.ssid; };
          list.appendChild(item);
        });
      })
      .catch(() => {
        document.getElementById('wifiList').innerHTML = '<div style="padding:14px; text-align:center; color:#888; font-size:13px;">Please enter SSID manually.</div>';
      });
  </script>
</body>
</html>
)rawliteral";

static const char HTML_SUCCESS[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Saved</title>
  <style>
    body { background: #f2f3f5; display:flex; justify-content:center; align-items:center; height:100vh; margin:0; font-family:-apple-system, sans-serif; text-align:center; }
    .box { background:#fff; padding:32px 24px; border-radius:16px; box-shadow:0 4px 20px rgba(0,0,0,0.06); max-width:360px; margin:16px; border:1px solid #e4e7ed; }
    h2 { font-size:20px; color:#111; margin-bottom:10px; }
    p { font-size:14px; color:#646a73; line-height:1.6; }
  </style>
</head>
<body>
  <div class="box">
    <h2>Settings Saved!</h2>
    <p>CoreInk is now connecting to your Wi-Fi and calibrating the hardware RTC.</p>
    <p style="margin-top:14px; font-weight:600; color:#111;">You may now close this page.</p>
  </div>
</body>
</html>
)rawliteral";

static void handleRoot() {
    s_server.send_P(200, "text/html", HTML_PAGE);
}

static void handleScan() {
    int n = WiFi.scanComplete();
    if (n == -2) {
        WiFi.scanNetworks(true); // 异步启动扫描
        s_server.send(200, "application/json", "[]");
        return;
    }
    if (n < 0) {
        s_server.send(200, "application/json", "[]");
        return;
    }

    String json = "[";
    for (int i = 0; i < n; ++i) {
        if (WiFi.SSID(i).length() == 0) continue;
        if (json.length() > 1) json += ",";
        json += "{\"ssid\":\"" + WiFi.SSID(i) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
    }
    json += "]";
    WiFi.scanDelete();
    s_server.send(200, "application/json", json);
}

static void handleSave() {
    if (s_server.hasArg("ssid")) {
        s_newSSID = s_server.arg("ssid");
        s_newPass = s_server.arg("pass");
        if (s_server.hasArg("tz")) {
            s_newTZ = s_server.arg("tz").toInt();
        }
        s_configReceived = true;
        s_server.send_P(200, "text/html", HTML_SUCCESS);
        Serial.printf("[Portal] Received Wi-Fi credentials: SSID='%s', TZ=%d\n", s_newSSID.c_str(), s_newTZ);
    } else {
        s_server.send(400, "text/plain", "Missing SSID");
    }
}

static void handleNotFound() {
    // Captive portal: 重定向所有探测和未知请求至根目录
    s_server.sendHeader("Location", String("http://") + AP_IP.toString(), true);
    s_server.send(302, "text/plain", "");
}

bool startWiFiPortal(uint32_t timeoutMs) {
    Serial.println("\n========================================");
    Serial.println("[Portal] Starting Captive Portal for Wi-Fi setup...");

    s_configReceived = false;
    s_newSSID = "";
    s_newPass = "";
    s_newTZ = 8;

    // 1. 初始化 SoftAP
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(AP_IP, AP_IP, AP_NETMASK);
    WiFi.softAP(AP_SSID);

    delay(200);
    Serial.printf("[Portal] AP Started: SSID='%s', IP=%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

    // 2. 启动周边扫描
    WiFi.scanNetworks(true);

    // 3. 启动 DNS 劫持服务器
    s_dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
    s_dnsServer.start(DNS_PORT, "*", AP_IP);

    // 4. 配置 HTTP 路由
    s_server.on("/", HTTP_GET, handleRoot);
    s_server.on("/scan", HTTP_GET, handleScan);
    s_server.on("/save", HTTP_POST, handleSave);
    s_server.on("/generate_204", handleRoot);
    s_server.on("/hotspot-detect.html", handleRoot);
    s_server.onNotFound(handleNotFound);
    s_server.begin();

    // 5. 渲染墨水屏配置页面（含 Wi-Fi 直连二维码）
    renderWiFiPortalScreen(AP_SSID, AP_IP.toString().c_str(), "Scan QR / 192.168.4.1");

    uint32_t startMs = millis();
    bool success = false;

    // 6. 监听客户端请求与实体按键取消
    while (millis() - startMs < timeoutMs) {
        s_dnsServer.processNextRequest();
        s_server.handleClient();
        M5.update();

        // 响应物理按键：短按 G5 (EXT) 取消配网
        if (M5.BtnEXT.wasPressed()) {
            Serial.println("[Portal] Cancelled by user pressing G5 (EXT).");
            break;
        }

        // 收到用户配置
        if (s_configReceived) {
            delay(1200); // 留出时间让手机接收 HTTP 200 响应
            renderSplashScreen("Saving & Syncing...");
            saveWiFiConfig(s_newSSID, s_newPass, s_newTZ);
            success = true;
            break;
        }

        delay(10);
    }

    // 7. 关闭 WebServer 与 SoftAP
    s_server.stop();
    s_dnsServer.stop();
    WiFi.softAPdisconnect(true);

    if (success) {
        Serial.println("[Portal] Connecting to newly configured Wi-Fi for NTP sync...");
        bool ntpOk = syncNtpTimeWithCredentials(s_newSSID.c_str(), s_newPass.c_str(), s_newTZ, 10000);
        if (ntpOk) {
            Serial.println("[Portal] NTP sync completed successfully!");
        } else {
            Serial.println("[Portal] NTP sync timed out, but Wi-Fi credentials saved to NVS.");
        }
        return true;
    } else {
        Serial.println("[Portal] Setup finished without new credentials.");
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        esp_wifi_stop();
        return false;
    }
}
