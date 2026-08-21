#include "renderer.h"
#include "uart_bridge.h"

bool renderer_validate(const uint8_t *bitmap, size_t len)
{
    return len == EPD_BUF_SIZE;
}

void renderer_invert(uint8_t *bitmap, size_t len)
{
    for (size_t i = 0; i < len; i++)
        bitmap[i] ^= 0xFF;
}
