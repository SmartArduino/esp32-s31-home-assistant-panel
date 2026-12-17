<div align="center">

# S31 Home Panel 智能家居中控屏

### 基于 ESP32-S31 的开源 Home Assistant 墙面中控屏：5 寸触摸屏，Wi-Fi 6

**灯光、空调、窗帘、影音、门锁、场景，按房间排好，实时同步。扫两个二维码、粘贴一个令牌就能用。
不用写 YAML，不用 ESPHome，不走云端。**

这个固件把 **DOIT ESPS31-DevKit**（ESP32-S31 + 4.96 寸 480×854 触摸屏）变成一块又快又好看的 **[Home Assistant](https://www.home-assistant.io)** 中控屏。
它直接通过 WebSocket API 连接 Home Assistant，读取你的区域和设备，界面自动生成。

[![ESP32-S31](https://img.shields.io/badge/ESP32--S31-RISC--V%20·%20Wi--Fi%206-E7352C?logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Home Assistant](https://img.shields.io/badge/Home%20Assistant-WebSocket%20API-18BCF2?logo=homeassistant&logoColor=white)](https://developers.home-assistant.io/docs/api/websocket)
[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v6.1-blue)](https://github.com/espressif/esp-idf)
[![LVGL](https://img.shields.io/badge/LVGL-9.5-343839)](https://lvgl.io)
[![License](https://img.shields.io/badge/license-Apache--2.0-green)](LICENSE)

[English](README.md) | 简体中文

<img src="docs/images/hero.png" alt="S31 Home Panel：空调控制、英文主页、中文主页" width="900">

</div>

---

## 为什么做它

用手机开灯太麻烦；墙上挂平板，本质是个浏览器，唤醒慢、还要充电。
S31 Home Panel 是一块**专用、常亮、即点即开**的触摸屏，直接控制你在 Home Assistant 里已经配好的家：

- 🏠 **界面自动生成**：读取 Home Assistant 的区域、设备和实体，按房间排布。诊断实体、电池电量、隐藏实体自动过滤。
- ⚡ **实时、零延迟感**：一条 WebSocket 连接 + `subscribe_entities`，状态变化立刻反映到屏幕上。点一下开关，长按打开完整控制。
- 🎛️ **不只是开关**：调光滑条、空调温度与模式、窗帘开合位置、媒体播放与音量、两次确认开锁、扫地机器人、场景和脚本。
- 📱 **手机扫码配网**：首次开机自动开启 WPA2 热点。扫第一个二维码连上热点，扫第二个打开设置页，填 Wi-Fi 和 Home Assistant 令牌即可，手机的时区也会自动带过来。
- 🌙 **时钟屏保**：闲置一分钟后屏幕变暗，显示大时钟、天气和全屋概况，画面缓慢漂移防止残影。
- 🀄 **中英文界面**：界面可在中文和英文之间切换，内置完整 GB2312 字库（6763 个汉字），中文的房间和设备名都能正常显示。
- 🧪 **没有 Home Assistant 也能玩**：设置页一键进入内置演示家庭（5 个房间、28 个设备）。
- 🔒 **纯本地**：只和你局域网里的 Home Assistant 通信（也支持 `https://` / `wss://`，会校验证书）。没有账号，没有遥测。

## 演示

<div align="center">
<img src="docs/images/demo-zh.gif" alt="中文界面：主页、调光、空调、按房间筛选、设置、屏保" width="300">
&nbsp;&nbsp;
<img src="docs/images/demo.gif" alt="英文界面：扫码设置、连接、主页、调光、空调、房间、设置、屏保" width="300">

<sub>开灯 → 调光 → 设定空调温度 → 按房间筛选 → 设置 → 屏保。<br/>
画面由 <a href="tools/preview">tools/preview</a> 在电脑上直接运行固件的界面代码渲染，不是效果图。</sub>
</div>

## 界面

| 首次开机 | 主页 | 空调 | 调光 |
| :---: | :---: | :---: | :---: |
| <img src="docs/images/setup-zh.png" width="190"> | <img src="docs/images/dashboard-zh.png" width="190"> | <img src="docs/images/climate-zh.png" width="190"> | <img src="docs/images/light-zh.png" width="190"> |
| **设置** | **屏保** | **English UI** | **Thermostat** |
| <img src="docs/images/settings-zh.png" width="190"> | <img src="docs/images/screensaver-zh.png" width="190"> | <img src="docs/images/dashboard.png" width="190"> | <img src="docs/images/climate.png" width="190"> |

## 工作原理

```mermaid
flowchart LR
    HA["Home Assistant<br/>（任意安装方式）"] -- "WebSocket /api/websocket<br/>认证 · 注册表 · subscribe_entities" --> P["ESP32-S31<br/>S31 Home Panel"]
    P -- "call_service<br/>light.turn_on、climate.set_temperature…" --> HA
    P --> UI["4.96 寸 480×854 触摸屏<br/>LVGL 9 界面"]
    Phone["你的手机"] -- "设置页（HTTP）<br/>Wi-Fi + 令牌" --> P
```

1. 用长期访问令牌**登录**。
2. **读取注册表**：区域、设备、实体（`list_for_display`）。实体优先用自己的区域，否则继承所属设备的区域。
3. **筛选值得显示的实体**：支持的类型、非配置/诊断类、未隐藏；传感器只保留有区域、且有意义的（温度、湿度、功率、CO2……）。
4. 只对这些实体 **`subscribe_entities`**，用压缩的状态增量保持实时。每 30 秒心跳，断线后自动退避重连。

支持 Home Assistant OS / Container / Supervised / Core，2022.4 及以上版本。

## 支持的设备类型

| 类型 | 点按 | 长按 → 详情面板 |
| --- | --- | --- |
| `light` 灯 | 开关 | 亮度滑条、开/关 |
| `switch`、`fan`、`input_boolean` | 开关 | 开/关 |
| `climate` 空调/温控 | 打开详情 | 目标温度 ±、关/制热/制冷/自动… |
| `cover` 窗帘/卷帘 | 开合 | 打开/停止/关闭、位置滑条 |
| `media_player` 媒体 | 播放/暂停 | 曲目、上一首/播放/下一首、音量 |
| `lock` 门锁 | 打开详情 | 上锁；开锁需要再点一次确认 |
| `vacuum` 扫地机 | 打开详情 | 开始/暂停/回充 |
| `scene`、`script` 场景/脚本 | 执行（顶部胶囊按钮） | 执行 |
| `sensor` 传感器 | 打开详情 | 温度、湿度、功率、电量、光照、CO2、PM2.5… |
| `binary_sensor` | 打开详情 | 门窗、人体、存在、漏水、烟雾、燃气… |
| `weather` 天气 | — | 显示在顶部和屏保上 |

最多 200 个实体、24 个区域。

## 硬件

| | |
| --- | --- |
| 开发板 | **DOIT ESPS31-DevKit**：ESPS31-32 模组（ESP32-S31，双核 RISC-V 320 MHz，**Wi-Fi 6**，BT 5.4 LE，**802.15.4 / Thread**，合封 PSRAM），[四博智联 DOIT](http://www.doit.am) 出品 |
| 屏幕 | 4.96 寸 ST7102 TDDI 屏，480×854，RGB565 并口，集成电容触摸 |
| 板载但暂未使用 | ES8311 音频编解码 + 功放喇叭、麦克风、DVP 摄像头（GC2145）、microSD |
| 接口 | 标有 **UART** 的 USB-C 口（CH340），用于烧录和供电 |

不用接线，不用焊接。

> **提示**：运行时不要按 BOOT 键。这块板上 BOOT 和屏幕片选共用 GPIO61。

## 快速开始

**1. 编译烧录**（ESP-IDF **v6.1**；ESP32-S31 目前是 preview 目标，命令要加 `--preview`）：

```bash
idf.py --preview set-target esp32s31
idf.py --preview -p COM7 flash monitor
```

Windows 下 ESP-IDF 不支持含中文的项目路径。[`tools/build.ps1`](tools/build.ps1) 会把工程镜像到纯英文目录再编译：

```powershell
.\tools\build.ps1 flash monitor -Port COM7
```

**2. 在 Home Assistant 里创建令牌**：点击左下角你的名字 → **安全** → **长期访问令牌** → **创建令牌**，命名为“Home Panel”。

**3. 用手机完成设置**

1. 屏幕上有两个二维码。扫第一个连接面板的 Wi-Fi（`HomePanel-XXXX`，随机密码显示在屏幕上）。
2. 扫第二个打开 `http://192.168.4.1`。
3. 选择家里的 Wi-Fi 并输入密码，填写 Home Assistant 地址（如 `http://homeassistant.local:8123` 或它的 IP）和令牌，选择屏幕语言，点**保存**。

面板会重启、连上家里网络并自动生成界面。以后要改设置：点 ⚙，用同一 Wi-Fi 下的手机扫码，再输入面板上显示的 4 位验证码。

也可以写死在固件里：`idf.py menuconfig` → **S31 Home Panel**，可设置 Wi-Fi、地址、令牌、时区、亮度和语言。

## 安全说明

- 设置热点使用 WPA2，8 位随机密码只显示在屏幕上。
- 在家庭网络中修改设置需要输入面板上的 4 位验证码，连续输错 3 次会自动换码。
- 设置页不会把已保存的密码或令牌回传给浏览器。
- 令牌保存在 NVS 中。如果担心有人拆下面板读取 Flash，请启用 Flash 加密。
- 从外网访问 Home Assistant 请使用 `https://`，证书会用 ESP-IDF 内置 CA 证书包校验。

## 没有开发板也能开发

[`tools/preview`](tools/preview) 在 Windows（MSVC）上用 LVGL 编译真实的 `main/ui` 和 `main/ha` 代码，做两件事：

- **协议测试**：`proto_test` 把 Home Assistant WebSocket 消息喂给 `ha_proto.c`，逐条检查回复和数据变化。覆盖认证、乱序返回的注册表、通过设备推断区域、过滤规则、压缩的 `a`/`c`/`r` 事件、服务调用、错误、心跳，以及非管理员用户。
- **渲染截图**：`preview` 用中英文分别操作演示家庭，生成本文所有 PNG 和 GIF。

```powershell
.\tools\preview\render.ps1             # 测试 + 截图
.\tools\preview\render.ps1 -TestOnly   # 只跑协议测试
```

## 目录结构

| 路径 | 作用 |
| --- | --- |
| `main/ha/ha_proto.c` | Home Assistant WebSocket 协议，与传输层无关（在 PC 上单元测试） |
| `main/ha/ha_client.c` | `ws://` / `wss://` 连接、在 PSRAM 中拼接消息、重连、服务调用队列 |
| `main/ha/model.c` | 面板里的“家”：区域、实体、状态和属性 |
| `main/ha/demo.c` | 内置演示家庭（中/英） |
| `main/net/` | Wi-Fi 连接 + 设置热点、设置网页（`portal.html`） |
| `main/ui/` | 主页、详情面板、设置与连接页、设置面板、屏保、翻译 |
| `main/board/` | ST7102 屏幕（RGB 双缓冲、无撕裂）和 TDDI 触摸驱动 |
| `main/fonts/` | 生成的点阵字体：图标、时钟数字、思源黑体 Noto Sans SC（`tools/gen_fonts.py`） |
| `tools/` | 编译脚本、PC 预览与测试、字体生成器 |

## 路线图

- [x] Home Assistant WebSocket 客户端，状态实时同步
- [x] 按区域自动布局，13 种设备的详细控制
- [x] 扫码设置页、演示家庭、中英文界面
- [ ] 🧵 利用 S31 的 802.15.4 射频做 **Thread 边界路由 / Matter**
- [ ] 🎙️ 语音：用板载麦克风和喇叭接入 Home Assistant Assist
- [ ] 📷 门铃/摄像头画面、有人靠近自动亮屏
- [ ] ⭐ 在面板上收藏常用设备、调整顺序
- [ ] OTA 升级、更多语言

## 项目状态

**v0.1 早期版本。** 固件可用 ESP-IDF v6.1 无警告编译（3.0 MB，应用分区还剩 25%）。
Home Assistant 协议逻辑通过了 PC 上的测试；设置网页在浏览器里对着模拟服务器验证过；所有截图都来自真实界面代码。
**还没有在开发板上实际运行过**：下一步是硬件联调（preview 目标上的 Wi-Fi、触摸、内存），可能还有不少问题。
欢迎提 Issue、晒你的成品、提交 PR！

如果你也想在墙上挂一块这样的屏，点个 ⭐ 让更多人看到它。

## 相关项目

- [S31 Buddy](https://github.com/SmartArduino/esp32-s31-claude-buddy)：同一块板子做的 Claude Code 桌面伴侣

## 致谢

- 屏幕和触摸驱动移植自 [SmartArduino/pxa-workspace](https://github.com/SmartArduino/pxa-workspace)（`firmware/boards/doit-esp32s31-devkit`）
- [Home Assistant WebSocket API](https://developers.home-assistant.io/docs/api/websocket) 文档
- [LVGL](https://lvgl.io)（MIT）、[cJSON](https://github.com/DaveGamble/cJSON)（MIT）
- 字体：[Noto Sans SC](https://github.com/notofonts/noto-cjk)、[Montserrat](https://github.com/JulietaUla/Montserrat)（SIL OFL 1.1），[Font Awesome 5 Free](https://fontawesome.com) 图标（SIL OFL 1.1），许可证见 [`main/fonts/`](main/fonts)

## 许可证

Apache-2.0，见 [LICENSE](LICENSE)。内置字体数据遵循各自的 SIL Open Font License 1.1。

<sub>S31 Home Panel 是独立的社区项目，与 Home Assistant、Nabu Casa、Open Home Foundation 无关联，也未获其背书。</sub>
