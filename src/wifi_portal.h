#pragma once
#include <Arduino.h>

/**
 * @brief 启动 Wi-Fi 网页热点配网 (Captive Portal)
 * 
 * 启动 SoftAP (CoreInk-Setup) 并开启 WebServer 与 DNSServer，墨水屏显示配网二维码与连接说明。
 * 用户通过手机浏览器访问 192.168.4.1 配置 Wi-Fi 与时区。
 * 配置成功后自动同步 NTP，更新 BM8563 硬件 RTC，并彻底切断 Wi-Fi 射频。
 * 
 * @param timeoutMs 配网超时时间（毫秒），默认 180000ms (3分钟)
 * @return true 配网并对时成功
 * @return false 用户按键取消或超时未配置
 */
bool startWiFiPortal(uint32_t timeoutMs = 180000);
