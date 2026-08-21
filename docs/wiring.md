# Sơ đồ đấu dây

## 1. FTDI → Board DA14585 (để flash firmware DA14585)

```
FTDI FT232RL         HINK-E0213A41-FPC Board
(3.3V mode)          (top header pins)
─────────────────────────────────────────────
TX  ──────────────── URX
RX  ──────────────── UIX
GND ──────────────── GND
3.3V ─────────────── VBAT
                     RST  (kéo xuống GND 1 giây khi boot để vào bootloader)
```

> ⚠️ FTDI phải ở chế độ 3.3V. Dùng 5V sẽ làm hỏng DA14585.

## 2. ESP32-C3 → Board DA14585 (kết nối thường trú)

```
ESP32-C3             HINK-E0213A41-FPC Board
─────────────────────────────────────────────
GPIO4 (TX) ────────── URX
GPIO5 (RX) ────────── UIX
GND        ────────── GND
3.3V       ────────── VBAT  (hoặc dùng nguồn riêng qua JST)
```

> Sau khi flash DA14585 xong, tháo FTDI và cắm ESP32-C3 vào.

## 3. Sơ đồ toàn hệ thống

```
┌──────────────┐    WiFi 2.4GHz    ┌───────────────────────────┐
│  Điện thoại  │ ◄──────────────► │       ESP32-C3            │
│  (browser)   │                   │  - WiFi AP "EPaper-Display"│
└──────────────┘                   │  - Web server :80          │
                                   │  - Bitmap renderer         │
                                   └──────────┬────────────────┘
                                              │ UART 115200
                                              │ GPIO4(TX)→URX
                                              │ GPIO5(RX)←UIX
                                   ┌──────────▼────────────────┐
                                   │    DA14585 (trên board)   │
                                   │  - ARM Cortex-M0          │
                                   │  - UART slave             │
                                   │  - SPI master             │
                                   └──────────┬────────────────┘
                                              │ SPI (trên board traces)
                                   ┌──────────▼────────────────┐
                                   │   e-Paper Panel 2.13"     │
                                   │   HINK-E0213A41           │
                                   │   122×250px B&W           │
                                   └───────────────────────────┘
```

## 4. Vào UART Boot Mode DA14585

1. Cắm FTDI vào board (như sơ đồ mục 1)
2. Mở SmartSnippets Toolbox, chọn cổng COM của FTDI
3. Kéo chân RST xuống GND khoảng 1 giây, rồi thả
4. Toolbox sẽ nhận dạng DA14585 và cho phép flash

## 5. Pinout Header Board (Top, từ trái sang phải)

```
[ RST ] [ GND ] [ URX ] [ UIX ] [ VBAT ]
```

## 6. Debug Header (bottom right area)

```
[ SWDIO ] [ SWCLK ]   ← dùng J-Link hoặc CMSIS-DAP nếu có
```

## 7. Nguồn điện

- VBAT: 3.0V – 3.6V
- Có thể cấp qua FTDI 3.3V pin (≤150mA) hoặc nguồn ngoài qua JST connector
- JST 4-pin (phải board): + (đỏ), - (đen) — tương thích LiPo 3.7V
