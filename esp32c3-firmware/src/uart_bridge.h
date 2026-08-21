#pragma once
#include <Arduino.h>

/* UART1 on ESP32-C3: GPIO4 (TX) → URX of DA14585
                      GPIO5 (RX) ← UIX of DA14585 */
#define UART_DA14585_TX  4
#define UART_DA14585_RX  5
#define UART_DA14585_BAUD 115200

#define EPD_WIDTH   122
#define EPD_HEIGHT  250
#define EPD_BUF_SIZE  ((EPD_WIDTH * EPD_HEIGHT) / 8)   /* 3813 bytes */

#define CMD_FRAME_DATA  0x01
#define CMD_REFRESH     0x02
#define CMD_CLEAR       0x03

void uart_bridge_init();
void uart_bridge_send_frame(const uint8_t *bitmap, size_t len);
void uart_bridge_clear();
void uart_bridge_refresh();
