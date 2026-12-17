<div align="center">

# S31 Home Panel

### An open-source Home Assistant wall panel on ESP32-S31: 5" touchscreen, Wi-Fi 6

**Lights, climate, curtains, media, locks and scenes, room by room, updated live. Scan a QR code, paste a token, done.
No YAML, no ESPHome, no cloud.**

The firmware turns the **DOIT ESPS31-DevKit** (ESP32-S31 + 4.96" 480×854 touch LCD) into a fast, good-looking control panel for **[Home Assistant](https://www.home-assistant.io)**.
It talks to Home Assistant directly over its WebSocket API and reads your areas and devices, so the dashboard builds itself.

[![ESP32-S31](https://img.shields.io/badge/ESP32--S31-RISC--V%20·%20Wi--Fi%206-E7352C?logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Home Assistant](https://img.shields.io/badge/Home%20Assistant-WebSocket%20API-18BCF2?logo=homeassistant&logoColor=white)](https://developers.home-assistant.io/docs/api/websocket)
[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v6.1-blue)](https://github.com/espressif/esp-idf)
[![LVGL](https://img.shields.io/badge/LVGL-9.5-343839)](https://lvgl.io)
[![License](https://img.shields.io/badge/license-Apache--2.0-green)](LICENSE)

English | [简体中文](README_zh.md)

<img src="docs/images/hero.png" alt="S31 Home Panel: thermostat sheet, English dashboard, Chinese dashboard" width="900">

</div>

---

## Why

Phones are a clumsy light switch, and most wall tablets are a browser that's slow to wake and needs charging.
S31 Home Panel is a **dedicated, always-on, instant** touchscreen for the home you already set up in Home Assistant:

- 🏠 **Builds the dashboard for you.** Reads your Home Assistant areas, devices and entities and lays them out room by room. Diagnostic entities, battery levels and hidden entities stay out of the way.
- ⚡ **Live and instant.** One WebSocket connection with `subscribe_entities`: state changes appear in a blink. Tap a tile to toggle, hold it for full controls.
- 🎛️ **Real controls, not just switches.** Brightness slider, thermostat with HVAC modes, curtain position, media transport and volume, two-tap unlock, robot vacuum, scenes and scripts.
- 📱 **Phone-friendly setup.** First boot opens a WPA2 hotspot. Scan the QR code on the screen to join it, scan the second one to open the setup page, enter Wi-Fi and a Home Assistant token. Your phone's time zone comes along automatically.
- 🌙 **Clock screensaver.** After a minute idle the screen dims to a big clock with the weather and a house summary. The pixels drift so nothing burns in.
- 🀄 **English and 中文.** The UI switches between English and Chinese. All 6,763 GB2312 characters are built in, so Chinese room and device names render properly.
- 🧪 **Try it without Home Assistant.** A built-in demo home (5 rooms, 28 entities) is one tap away on the setup screen.
- 🔒 **Local only.** Talks to your Home Assistant on your network (or over `https://` / `wss://` with certificate checks). Nothing else, no account, no telemetry.

## Demo

<div align="center">
<img src="docs/images/demo.gif" alt="Setup QR codes, connecting, dashboard, light brightness, thermostat, room filter, settings, screensaver" width="300">
&nbsp;&nbsp;
<img src="docs/images/demo-zh.gif" alt="Chinese UI: dashboard, light, thermostat, room filter, settings, screensaver" width="300">

<sub>Setup → connect → toggle a lamp → dim the ceiling light → set the thermostat → filter by room → settings → screensaver.<br/>
Rendered from the firmware's own UI code with <a href="tools/preview">tools/preview</a>.</sub>
</div>

## Screens

| First boot | Dashboard | Thermostat | Light |
| :---: | :---: | :---: | :---: |
| <img src="docs/images/setup.png" width="190"> | <img src="docs/images/dashboard.png" width="190"> | <img src="docs/images/climate.png" width="190"> | <img src="docs/images/light.png" width="190"> |
| **Settings** | **Screensaver** | **中文界面** | **中文 · 空调** |
| <img src="docs/images/settings.png" width="190"> | <img src="docs/images/screensaver.png" width="190"> | <img src="docs/images/dashboard-zh.png" width="190"> | <img src="docs/images/climate-zh.png" width="190"> |

## How it works

```mermaid
flowchart LR
    HA["Home Assistant<br/>(any install type)"] -- "WebSocket /api/websocket<br/>auth · registries · subscribe_entities" --> P["ESP32-S31<br/>S31 Home Panel"]
    P -- "call_service<br/>light.turn_on, climate.set_temperature…" --> HA
    P --> UI["4.96&quot; 480×854 touch LCD<br/>LVGL 9 dashboard"]
    Phone["Your phone"] -- "setup page (HTTP)<br/>Wi-Fi + token" --> P
```

1. **Sign in** with a long-lived access token.
2. **Read the registries**: areas, devices and entities (`list_for_display`). An entity belongs to its own area, or to its device's area.
3. **Pick what's worth a tile**: supported domains, no entity categories, not hidden, and only sensors that sit in an area and measure something useful (temperature, humidity, power, CO2…).
4. **`subscribe_entities`** for just those entities and keep the model live from the compressed state diffs. Pings every 30 s; reconnects with back-off.

Works with Home Assistant OS, Container, Supervised and Core, version 2022.4 or newer.

## Supported entities

| Domain | Tile tap | Hold → detail sheet |
| --- | --- | --- |
| `light` | toggle | brightness slider, on/off |
| `switch`, `fan`, `input_boolean` | toggle | on/off |
| `climate` | open sheet | target temperature ±, Off / Heat / Cool / Auto… |
| `cover` | toggle | open / stop / close, position slider |
| `media_player` | play / pause | title, previous / play / next, volume |
| `lock` | open sheet | lock, or unlock with a second confirming tap |
| `vacuum` | open sheet | start / pause / dock |
| `scene`, `script` | run (pills at the top) | run |
| `sensor` | open sheet | value (temperature, humidity, power, energy, illuminance, CO2, PM2.5…) |
| `binary_sensor` | open sheet | door, window, motion, presence, moisture, smoke, gas… |
| `weather` | n/a | shown in the header and on the screensaver |

Up to 200 entities and 24 areas.

## Hardware

| | |
| --- | --- |
| Board | **DOIT ESPS31-DevKit**: ESPS31-32 module (ESP32-S31, dual-core RISC-V @ 320 MHz, **Wi-Fi 6**, BT 5.4 LE, **802.15.4 / Thread**, in-package PSRAM). Made by [DOIT](http://www.doit.am) |
| Display | 4.96" ST7102 TDDI panel, 480×854, RGB565 parallel, integrated capacitive touch |
| Also on board (not used yet) | ES8311 codec + speaker amp, microphone, DVP camera (GC2145), microSD |
| Connection | USB-C labelled **UART** (CH340) for flashing and power |

Nothing to wire or solder.

> **Tip:** don't press the BOOT key while it's running. On this board BOOT shares GPIO61 with the LCD chip-select.

## Quick start

**1. Build and flash** (ESP-IDF **v6.1**; ESP32-S31 is a preview target, so commands need `--preview`):

```bash
idf.py --preview set-target esp32s31
idf.py --preview -p COM7 flash monitor
```

On Windows, ESP-IDF breaks on non-ASCII project paths. [`tools/build.ps1`](tools/build.ps1) mirrors the project to an ASCII folder and builds there:

```powershell
.\tools\build.ps1 flash monitor -Port COM7
```

**2. Create a token in Home Assistant**: click your name (bottom left) → **Security** → **Long-lived access tokens** → **Create token**. Name it "Home Panel".

**3. Set up from your phone**

1. The panel shows two QR codes. Scan the first to join its Wi-Fi (`HomePanel-XXXX`, random password on screen).
2. Scan the second to open `http://192.168.4.1`.
3. Pick your Wi-Fi, enter the password, your Home Assistant address (e.g. `http://homeassistant.local:8123` or its IP) and the token. Choose the screen language. **Save**.

The panel restarts, joins your network and builds the dashboard. To change settings later: ⚙ → scan the QR code from a phone on the same Wi-Fi, and enter the 4-digit code shown on the panel.

Prefer to bake settings in? `idf.py menuconfig` → **S31 Home Panel** has Wi-Fi, address, token, time zone, brightness and language.

## Security notes

- The setup hotspot is WPA2 with a random 8-character password that only the screen shows.
- On your home network, saving settings requires a 4-digit code shown on the panel. After three wrong codes it changes.
- The setup page never sends stored passwords or tokens back to the browser.
- The token is stored in NVS. Enable flash encryption if someone could take the panel off the wall and read the flash.
- Use `https://` for Home Assistant outside your LAN. Certificates are checked against the ESP-IDF CA bundle.

## Develop without a board

[`tools/preview`](tools/preview) builds the real `main/ui` and `main/ha` code with LVGL on Windows (MSVC). It does two things:

- **Protocol tests.** `proto_test` feeds Home Assistant WebSocket messages through `ha_proto.c` and checks every reply and model change: auth, registries answered out of order, area resolution through devices, filtering, compressed `a`/`c`/`r` events, service calls, errors, keepalive, and non-admin users.
- **Renders.** `preview` taps through the demo home in English and Chinese and writes every PNG and GIF in this README.

```powershell
.\tools\preview\render.ps1             # tests + screenshots
.\tools\preview\render.ps1 -TestOnly   # just the protocol tests
```

## Project layout

| Path | What it does |
| --- | --- |
| `main/ha/ha_proto.c` | Home Assistant WebSocket protocol, transport-agnostic (unit-tested on PC) |
| `main/ha/ha_client.c` | `ws://` / `wss://` connection, message reassembly in PSRAM, reconnects, service-call queue |
| `main/ha/model.c` | The panel's copy of your home: areas, entities, state, attributes |
| `main/ha/demo.c` | Built-in demo home (English / Chinese) |
| `main/net/` | Wi-Fi station + setup hotspot, setup web page (`portal.html`) |
| `main/ui/` | Dashboard, detail sheets, setup and connection screens, settings, screensaver, translations |
| `main/board/` | ST7102 LCD (RGB, tear-free double buffering) and TDDI touch driver |
| `main/fonts/` | Generated bitmap fonts: icons, clock digits, Noto Sans SC (`tools/gen_fonts.py`) |
| `tools/` | Build script, PC preview and tests, font generator |

## Roadmap

- [x] Home Assistant WebSocket client with live state
- [x] Auto layout by area, detail controls for 13 domains
- [x] QR-code setup page, demo home, English / Chinese
- [ ] 🧵 **Thread border router / Matter** using the S31's 802.15.4 radio
- [ ] 🎙️ Voice: Home Assistant Assist through the on-board microphone and speaker
- [ ] 📷 Doorbell / camera view, wake on presence
- [ ] ⭐ Pin favourites and reorder tiles from the panel
- [ ] OTA updates, more languages

## Status

**v0.1, early release.** The firmware builds cleanly with ESP-IDF v6.1 (3.0 MB, 25% of the app partition free).
The Home Assistant protocol logic passes its PC test suite. The setup page was checked in a browser against a mock server, and every screenshot comes from the real UI code rendered on a PC.
**It has not run on a DevKit yet:** hardware bring-up (Wi-Fi on the preview target, touch, memory) is the next step, so expect rough edges.
Bug reports, photos of your build and pull requests are very welcome!

If you'd like a panel like this on your wall, a ⭐ helps others find it.

## Related

- [S31 Buddy](https://github.com/SmartArduino/esp32-s31-claude-buddy): the same board as a desk companion for Claude Code

## Credits

- LCD and touch bring-up ported from [SmartArduino/pxa-workspace](https://github.com/SmartArduino/pxa-workspace) (`firmware/boards/doit-esp32s31-devkit`)
- [Home Assistant WebSocket API](https://developers.home-assistant.io/docs/api/websocket) documentation
- [LVGL](https://lvgl.io) (MIT), [cJSON](https://github.com/DaveGamble/cJSON) (MIT)
- Fonts: [Noto Sans SC](https://github.com/notofonts/noto-cjk) and [Montserrat](https://github.com/JulietaUla/Montserrat) (SIL OFL 1.1), [Font Awesome 5 Free](https://fontawesome.com) icons (SIL OFL 1.1). License texts are in [`main/fonts/`](main/fonts)

## License

Apache-2.0, see [LICENSE](LICENSE). The bundled font data keeps its own license (SIL Open Font License 1.1).

<sub>S31 Home Panel is an independent community project and is not affiliated with or endorsed by Home Assistant, Nabu Casa or the Open Home Foundation.</sub>
