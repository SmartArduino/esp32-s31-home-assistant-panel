// SPDX-License-Identifier: Apache-2.0
// 中文界面: English text is the key. Add a line here when you add a T("...") string.
#include "ui_common.h"

#include <string.h>

static const char *const k_zh[][2] = {
    // dashboard
    {"Home", "全屋"},
    {"Other", "其他"},
    {"No devices yet", "还没有设备"},
    {"Waiting for network time", "正在同步网络时间"},
    {"Demo", "演示"},
    {"Reconnecting...", "重新连接中…"},
    {"%s activated", "已启用「%s」"},
    {"All lights off", "灯都关了"},
    {"%d light on", "%d 盏灯开着"},
    {"%d lights on", "%d 盏灯开着"},
    {"%s \xc2\xb7 %s inside", "%s \xc2\xb7 室内 %s"},
    {"Unavailable", "不可用"},
    {"Scene", "场景"},
    {"Script", "脚本"},

    // entity states
    {"On", "开"},
    {"Off", "关"},
    {"Open", "打开"},
    {"Closed", "关闭"},
    {"Opening", "正在打开"},
    {"Closing", "正在关闭"},
    {"Open \xc2\xb7 %d%%", "打开 \xc2\xb7 %d%%"},
    {"Playing", "播放中"},
    {"Paused", "已暂停"},
    {"Idle", "空闲"},
    {"Standby", "待机"},
    {"Buffering", "缓冲中"},
    {"Locked", "已上锁"},
    {"Unlocked", "未上锁"},
    {"Locking", "正在上锁"},
    {"Unlocking", "正在开锁"},
    {"Jammed", "卡住了"},
    {"Docked", "已回充"},
    {"Cleaning", "清扫中"},
    {"Returning", "正在回充"},
    {"Error", "故障"},
    {"Unknown", "未知"},
    {"Heat", "制热"},
    {"Cool", "制冷"},
    {"Auto", "自动"},
    {"Dry", "除湿"},
    {"Fan", "送风"},
    {"Fan only", "送风"},
    {"Heat cool", "冷暖"},
    {"Heat/Cool", "冷暖"},
    {"Heating to %s", "制热至 %s"},
    {"Cooling to %s", "制冷至 %s"},
    {"Wet", "有水"},
    {"Detected", "检测到"},
    {"Clear", "未检测到"},

    // sensors
    {"Temperature", "温度"},
    {"Humidity", "湿度"},
    {"Power", "功率"},
    {"Energy", "电量"},
    {"Light level", "光照"},
    {"CO2", "二氧化碳"},
    {"PM2.5", "PM2.5"},
    {"PM10", "PM10"},
    {"VOC", "VOC"},
    {"Air quality", "空气质量"},
    {"Pressure", "气压"},

    // weather
    {"Sunny", "晴"},
    {"Clear night", "晴夜"},
    {"Partly cloudy", "多云"},
    {"Cloudy", "阴"},
    {"Fog", "雾"},
    {"Thunder", "雷电"},
    {"Storms", "雷阵雨"},
    {"Snow", "雪"},
    {"Sleet", "雨夹雪"},
    {"Hail", "冰雹"},
    {"Rain", "雨"},
    {"Heavy rain", "大雨"},
    {"Windy", "大风"},
    {"Alert", "预警"},

    // detail sheet
    {"Brightness", "亮度"},
    {"Turn on", "打开"},
    {"Turn off", "关闭"},
    {"Activate", "启用"},
    {"Now %s", "当前 %s"},
    {"Close", "关闭"},
    {"Stop", "停止"},
    {"Start", "开始"},
    {"Pause", "暂停"},
    {"Dock", "回充"},
    {"Lock", "上锁"},
    {"Unlock", "开锁"},
    {"Tap again to unlock", "再点一次开锁"},

    // setup and connection
    {"Let's set up your Home Panel", "开始设置你的中控屏"},
    {"Grab your phone. It takes about a minute.", "拿出手机，大约一分钟就好。"},
    {"Join the panel's Wi-Fi", "连接面板的 Wi-Fi"},
    {"Open the setup page", "打开设置页面"},
    {"Network", "网络名称"},
    {"Password", "密码"},
    {"Address", "地址"},
    {"Enter your Wi-Fi and a Home Assistant access token.", "填写家里的 Wi-Fi 和 Home Assistant 访问令牌。"},
    {"Just looking? Try the demo home", "先看看？体验演示家庭"},
    {"Starting", "正在启动"},
    {"Connecting to Wi-Fi", "正在连接 Wi-Fi"},
    {"Still trying. Check that the router is on and the password is right.", "仍在重试。请检查路由器是否开启、密码是否正确。"},
    {"Access token rejected", "访问令牌无效"},
    {"Create a new long-lived access token in Home Assistant (Profile > Security) and enter it in Settings.",
     "请在 Home Assistant（个人资料 > 安全）中新建长期访问令牌，并在设置中重新填写。"},
    {"Can't reach Home Assistant", "无法连接 Home Assistant"},
    {"\nRetrying in %d s", "\n%d 秒后重试"},
    {"Is the address right? Use the IP address if homeassistant.local doesn't work.",
     "地址正确吗？如果 homeassistant.local 不行，请改用 IP 地址。"},
    {"Signing in", "正在登录"},
    {"Loading your home", "正在加载你的家"},
    {"Connecting to Home Assistant", "正在连接 Home Assistant"},
    {"Reading areas and devices", "正在读取区域和设备"},
    {"Loading entity states", "正在加载设备状态"},
    {"Settings", "设置"},

    // settings sheet
    {"SCREEN", "屏幕"},
    {"Demo home", "演示家庭"},
    {"CONNECTION", "连接"},
    {"CHANGE SETTINGS FROM YOUR PHONE", "用手机修改设置"},
    {"Not set up", "未设置"},
    {"Connecting...", "连接中…"},
    {"Not connected to Home Assistant", "未连接 Home Assistant"},
    {"Connected", "已连接"},
    {"then open 192.168.4.1", "然后打开 192.168.4.1"},
    {"Scan on the same Wi-Fi", "在同一 Wi-Fi 下扫码"},
    {"Code:", "验证码："},
    {"Waiting for Wi-Fi", "等待 Wi-Fi"},
    {"Hold to factory reset", "长按恢复出厂设置"},
    {"Hold for 2 seconds to erase all settings", "长按 2 秒清除所有设置"},
};

const char *T(const char *en)
{
    if (!g_zh || !en) {
        return en;
    }
    for (size_t i = 0; i < sizeof(k_zh) / sizeof(k_zh[0]); ++i) {
        if (strcmp(en, k_zh[i][0]) == 0) {
            return k_zh[i][1];
        }
    }
    return en;
}
