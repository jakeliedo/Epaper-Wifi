#pragma once
#include <Arduino.h>

/* Convert a raw 1-bit bitmap buffer received from the browser (base64-decoded)
   into the 122x250 frame buffer expected by uart_bridge_send_frame().
   Input bitmap must be exactly EPD_BUF_SIZE bytes (3813).
   Returns false if size mismatch. */
bool renderer_validate(const uint8_t *bitmap, size_t len);

/* In-place invert bitmap (swap black/white) */
void renderer_invert(uint8_t *bitmap, size_t len);
