#include "uart_protocol.h"
#include "uart.h"    /* DA14585 SDK UART driver */
#include <string.h>

#define UART_BAUD   115200
#define RX_BUF_MAX  (EPD_BUF_SIZE + 8)

static uint8_t  frame_buf[EPD_BUF_SIZE];
static uint16_t frame_offset = 0;

typedef enum {
    STATE_WAIT_START,
    STATE_CMD,
    STATE_LEN_H,
    STATE_LEN_L,
    STATE_DATA,
    STATE_CRC
} rx_state_t;

static rx_state_t rx_state = STATE_WAIT_START;
static uint8_t  cur_cmd;
static uint16_t cur_len;
static uint16_t data_rx;
static uint8_t  data_buf[CHUNK_SIZE];

static uint8_t crc8(const uint8_t *buf, uint16_t len)
{
    uint8_t crc = 0;
    while (len--) {
        crc ^= *buf++;
        for (int i = 0; i < 8; i++)
            crc = (crc & 0x80) ? (crc << 1) ^ 0x07 : (crc << 1);
    }
    return crc;
}

static void handle_frame(void)
{
    uint8_t expected = crc8(data_buf, cur_len);
    /* CRC byte is checked in STATE_CRC before calling this */

    switch (cur_cmd) {
    case CMD_FRAME_DATA:
        if (frame_offset + cur_len <= EPD_BUF_SIZE) {
            memcpy(frame_buf + frame_offset, data_buf, cur_len);
            frame_offset += cur_len;
        }
        break;

    case CMD_REFRESH:
        epd_display_frame(frame_buf);
        frame_offset = 0;
        break;

    case CMD_CLEAR:
        epd_clear();
        frame_offset = 0;
        memset(frame_buf, 0xFF, EPD_BUF_SIZE);
        break;
    }
}

void uart_proto_process_byte(uint8_t byte)
{
    switch (rx_state) {
    case STATE_WAIT_START:
        if (byte == UART_START_BYTE)
            rx_state = STATE_CMD;
        break;

    case STATE_CMD:
        cur_cmd  = byte;
        rx_state = STATE_LEN_H;
        break;

    case STATE_LEN_H:
        cur_len  = (uint16_t)byte << 8;
        rx_state = STATE_LEN_L;
        break;

    case STATE_LEN_L:
        cur_len |= byte;
        data_rx  = 0;
        rx_state = (cur_len > 0) ? STATE_DATA : STATE_CRC;
        break;

    case STATE_DATA:
        if (data_rx < CHUNK_SIZE)
            data_buf[data_rx] = byte;
        data_rx++;
        if (data_rx >= cur_len)
            rx_state = STATE_CRC;
        break;

    case STATE_CRC:
        if (byte == crc8(data_buf, cur_len))
            handle_frame();
        rx_state = STATE_WAIT_START;
        break;
    }
}

/* UART RX interrupt callback — called by DA14585 SDK */
static void uart_rx_cb(uint16_t length)
{
    /* SDK passes data via DMA buffer; iterate bytes here */
    /* Implementation depends on SDK uart_register_rx_cb usage */
}

void uart_proto_init(void)
{
    uart_init(UART_BAUD, 3);  /* 115200 baud, FIFO threshold = 3 */
    /* Register byte-by-byte RX handler — adapt to DA1458x SDK API */
}
