#pragma once
#include <Arduino.h>

enum PowerMode {
    PWR_MODE_REALTIME = 0,   // 1. 实时模式 (240MHz, 3s采样, ~10小时续航)
    PWR_MODE_BALANCED = 1,   // 2. 均衡模式 (80MHz + 动态Light-Sleep, ~6天续航)
    PWR_MODE_ECO      = 2,   // 3. 长效续航 (1小时Deep-Sleep + RTC唤醒, ~1.5~2个月续航)
    PWR_MODE_MANUAL   = 3,   // 4. 按需采样 (全时Deep-Sleep, 按键唤醒测1次, 数月+)
    PWR_MODE_COUNT    = 4
};

void initPowerManager();
PowerMode getPowerMode();
void setPowerMode(PowerMode mode);
const char* getPowerModeName(PowerMode mode);

enum MenuAction {
    MENU_ACTION_NONE = 0,
    MENU_ACTION_MODE_CHANGED = 1,
    MENU_ACTION_WIFI_SETUP = 2
};

// 选单状态与交互接口
bool isPowerMenuOpen();
void openPowerMenu();
void closePowerMenu();
void powerMenuHandleUp();
void powerMenuHandleDown();
MenuAction powerMenuHandleConfirm();
void renderPowerMenu();

// 睡眠调度与进入休眠 (forceSleep = true 用于定时器静默唤醒测完后强制立即休眠，跳过30秒活跃窗口)
void executePowerSleep(bool forceSleep = false);

/**
 * @brief 通知电源管理器当前有用户按键活动，刷新活跃窗口防止误休眠
 */
void notifyUserActivity();

/**
 * @brief 标记与检查是否处于深度休眠循环中 (用于唤醒时免黑闪无感局刷与跳过Wi-Fi)
 */
void setInDeepSleepCycle(bool inCycle);
bool isInDeepSleepCycle();
