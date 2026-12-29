#pragma once
#include <Arduino.h>

/**
 * @brief 检查 NVS 中是否已存储有效的用户 Wi-Fi 配置
 */
bool hasSavedWiFiConfig();

/**
 * @brief 从 NVS 加载用户保存的 Wi-Fi 与时区信息
 * 
 * @param[out] ssid Wi-Fi 名称
 * @param[out] password Wi-Fi 密码
 * @param[out] tzHours 时区偏移小时数 (默认 8，即 UTC+8)
 * @return true 成功读取且非空
 * @return false 未配置或读取失败
 */
bool loadWiFiConfig(String &ssid, String &password, int &tzHours);

/**
 * @brief 保存 Wi-Fi 与时区信息至 NVS
 * 
 * @param ssid Wi-Fi 名称
 * @param password Wi-Fi 密码
 * @param tzHours 时区偏移小时数
 * @return true 保存成功
 */
bool saveWiFiConfig(const String &ssid, const String &password, int tzHours = 8);

/**
 * @brief 清除 NVS 中的 Wi-Fi 配置
 */
void clearWiFiConfig();
