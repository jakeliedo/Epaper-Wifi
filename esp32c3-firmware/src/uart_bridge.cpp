#include "uart_bridge.h"

static HardwareSerial da14585(1);  /* UART1 */

static uint8_t crc8(const uint8_t *buf, size_t len)
{
    uint8_t crc = 0;
    while (len--) {
        crc ^= *buf++;
        for (int i = 0; i < 8; i++)
            crc = (crc & 0x80) ? (crc << 1) ^ 0x07 : (crc << 1);
    }
    return crc;
}

static void send_packet(uint8_t cmd, const uint8_t *data, uint16_t len)
{
    da14585.write(0xAA);
    da14585.write(cmd);
    da14585.write((uint8_t)(len >> 8));
    da14585.write((uint8_t)(len & 0xFF));
    if (data && len > 0)
        da14585.write(data, len);
    da14585.write(crc8(data, len));
}

void uart_bridge_init()
{
    da14585.begin(UART_DA14585_BAUD, SERIAL_8N1,
                  UART_DA14585_RX, UART_DA14585_TX);
}

void uart_bridge_clear()
{
    send_packet(CMD_CLEAR, nullptr, 0);
    delay(3000);  /* wait for e-Paper to finish */
}

void uart_bridge_refresh()
{
    send_packet(CMD_REFRESH, nullptr, 0);
    delay(3000);
}

void uart_bridge_send_frame(const uint8_t *bitmap, size_t len)
{
    const size_t chunk = 256;
    size_t offset = 0;
    while (offset < len) {
        size_t sz = min(chunk, len - offset);
        send_packet(CMD_FRAME_DATA, bitmap + offset, (uint16_t)sz);
        offset += sz;
        delay(10);  /* give DA14585 time to process */
    }
}
