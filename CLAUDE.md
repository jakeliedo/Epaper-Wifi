# Epaper-Wifi — Claude Code Guide

## Project Overview

Hệ thống hiển thị nội dung lên màn hình e-Paper 2.13" (HINK-E0213A41-FPC)
thông qua WiFi từ điện thoại, không cần cài app.

## Hardware

| Thành phần | Chi tiết |
|-----------|---------|
| Display board | HINK-E0213A41-FPC (Alibaba ESL, 2019) |
| Main IC | Dialog Semiconductor DA14585 (ARM Cortex-M0 + BLE 5.0) |
| Panel | 2.13" e-Ink, 122×250px, B&W, SSD1680-compatible |
| WiFi adapter | ESP32-C3 (RISC-V, WiFi 2.4GHz) |
| Programmer | FTDI FT232RL (3.3V logic — bắt buộc) |

## Two-firmware Architecture

```
[Phone browser] → WiFi → [ESP32-C3] → UART (GPIO4/5, 115200) → [DA14585] → SPI → [e-Paper]
```

## Folder Structure

```
da14585-firmware/   DA1458x SDK project (C) — UART slave + SPI e-Paper driver
esp32c3-firmware/   PlatformIO Arduino project (C++) — WiFi AP + web server
  data/             LittleFS web files (index.html, app.js, style.css)
docs/               Wiring diagrams
```

## DA14585 Firmware

- **SDK**: DA1458x SDK v6.x — download từ Renesas (đăng ký miễn phí)
- **IDE**: SmartSnippets Studio (Eclipse) từ Dialog/Renesas
- **Flash**: FTDI UART boot mode → SmartSnippets Toolbox
- **Pin mapping**: xem `da14585-firmware/config/user_config.h`
  - SPI GPIO cần trace board với multimeter trước khi compile

## ESP32-C3 Firmware

- **Platform**: PlatformIO + Arduino framework
- **Build**: `cd esp32c3-firmware && pio run`
- **Upload firmware**: `pio run -t upload`
- **Upload web files**: `pio run -t uploadfs`
- **Monitor**: `pio device monitor -b 115200`

## UART Protocol (ESP32-C3 → DA14585)

```
[0xAA] [CMD] [LEN_H] [LEN_L] [DATA...] [CRC8]
CMD: 0x01=FRAME_DATA  0x02=REFRESH  0x03=CLEAR
Chunk size: 256 bytes
Frame total: 3813 bytes (122×250/8)
```

## Web UI

- Kết nối WiFi: `EPaper-Display` / `12345678`
- Mở browser: `http://192.168.4.1`
- POST `/update` — body JSON: `{"bitmap": "<base64 3813 bytes>"}`
- GET `/status` — JSON status

## Important Notes

- FTDI **bắt buộc 3.3V logic**, không dùng 5V
- DA14585 SPI GPIO cần xác nhận bằng multimeter (trace từ IC đến FPC connector)
- GxEPD2 class tương đương: `GxEPD2_213_BN` (HINK_E0213A41, SSD1680)
- Frame buffer: 0=black, 1=white (MSB first)
