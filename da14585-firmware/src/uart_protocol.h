#ifndef UART_PROTOCOL_H
#define UART_PROTOCOL_H

#include <stdint.h>
#include "epaper_spi.h"

/*
 * UART protocol: ESP32-C3 → DA14585
 *
 * Frame format:
 *   [0xAA] [CMD] [LEN_H] [LEN_L] [DATA...] [CRC8]
 *
 * CMD values:
 *   0x01 = FRAME_DATA  — chunk of bitmap bytes
 *   0x02 = REFRESH     — commit frame and update display
 *   0x03 = CLEAR       — fill display white
 */

#define UART_START_BYTE   0xAA
#define CMD_FRAME_DATA    0x01
#define CMD_REFRESH       0x02
#define CMD_CLEAR         0x03

#define CHUNK_SIZE        256

void uart_proto_init(void);
void uart_proto_process_byte(uint8_t byte);

#endif /* UART_PROTOCOL_H */
