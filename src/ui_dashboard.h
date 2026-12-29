#pragma once
#include <Arduino.h>
#include "model.h"

enum ChartMode {
    CHART_MODE_ZOOM = 0,
    CHART_MODE_PAN  = 1
};

enum ActivePage {
    PAGE_DASHBOARD = 0,
    PAGE_AIR_LAB   = 1
};

/**
 * @brief 初始化 E-Ink 显示屏与 200x200 画布 Sprite
 */
void initDashboard();

/**
 * @brief 渲染并刷新完整仪表盘 (Page 0: 核心温湿度 + 历史折线图 + 底部概览)
 */
void renderDashboard(const EnvRecord &current, const char *timeStr, bool fullRefresh = false);

/**
 * @brief 渲染并刷新空气质量与气体深度实验室界面 (Page 1: Static IAQ, bVOC, eCO2, Gas阻抗, 校准状态)
 */
void renderAirLab(const EnvRecord &current, const char *timeStr, bool fullRefresh = false);

/**
 * @brief 仅刷新顶部状态栏 (时间 + 电池)，其余区域不动。用于每分钟的时间更新。
 */
void renderStatusBarOnly(const char *timeStr);

/**
 * @brief 切换折线图模式 (ZOOM <-> PAN) (G38 按键触发)
 */
void chartToggleMode();

/**
 * @brief 按键 G37 (UP) 动作：ZOOM 模式下放大(时间跨度缩小)；PAN 模式下向左平移(看过去)
 */
void chartHandleUp();

/**
 * @brief 按键 G39 (DOWN) 动作：ZOOM 模式下缩小(时间跨度放大)；PAN 模式下向右平移(看最新)
 */
void chartHandleDown();

/**
 * @brief 获取当前图表模式
 */
ChartMode chartGetMode();

/**
 * @brief 设置折线图缩放级别 (0: 5m, 1: 10m, 2: 1h, 3: 6h, 4: 24h, ...)
 * @param zoomIdx 缩放级别索引
 * @param resetPan 是否重置平移偏移到当前 (Now)
 */
void chartSetZoomIndex(int zoomIdx, bool resetPan = true);

/**
 * @brief 根据电源模式自适应设置默认图表缩放级别
 * - Realtime (3s)  -> 5m (索引 0)
 * - Balanced (1m)  -> 10m (索引 1)
 * - Eco ULP (1h)   -> 6h (索引 3)
 * - On-Demand (G38)-> 5m (索引 0)
 */
void chartApplyDefaultZoomForPowerMode(uint8_t powerMode);

/**
 * @brief 切换当前活动显示页面 (G5 / EXT 按键触发)
 */
void toggleActivePage();

/**
 * @brief 获取当前活动显示页面 (PAGE_DASHBOARD 或 PAGE_AIR_LAB)
 */
ActivePage getActivePage();

/**
 * @brief 渲染功耗模式选择悬浮菜单 (底部显示所选模式的简要说明，无按键提示)
 */
void renderPowerMenuOverlay(uint8_t selectedIndex);

/**
 * @brief 渲染 Wi-Fi 网页热点配网专属界面 (包含二维码、SSID与IP地址)
 */
void renderWiFiPortalScreen(const char *ssid, const char *ip, const char *status = "Scan or connect");

/**
 * @brief 渲染丘吉尔抽雪茄经典剪影开机画面 (消除 Wi-Fi 连接和启动过程中的黑屏)
 * @param statusMsg 底部状态提示 (如 "Connecting Wi-Fi...")
 */
void renderSplashScreen(const char *statusMsg);

/**
 * @brief 设置或获取当前休眠状态指示 (在顶部状态栏时间旁显示/清除 zZ 徽标)
 */
void setSleepIndicator(bool sleeping);
bool getSleepIndicator();

/**
 * @brief 在屏幕时间旁边局部刷新显示或擦除 zZ 休眠徽标
 */
void showSleepIndicator(bool sleeping);

