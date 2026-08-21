#ifndef EPAPER_SPI_H
#define EPAPER_SPI_H

#include <stdint.h>

/* HINK-E0213A41 — 2.13" 122x250 B&W, SSD1680-compatible */
#define EPD_WIDTH   122
#define EPD_HEIGHT  250
#define EPD_BUF_SIZE  ((EPD_WIDTH * EPD_HEIGHT) / 8)   /* 3813 bytes */

/* GPIO pin mapping — adjust to match DA14585 board traces */
#define EPD_SPI_PORT    SPI_ID    /* DA14585 SPI controller */
#define EPD_CS_PIN      GPIO_PORT_0, GPIO_PIN_3
#define EPD_DC_PIN      GPIO_PORT_0, GPIO_PIN_4
#define EPD_RST_PIN     GPIO_PORT_0, GPIO_PIN_5
#define EPD_BUSY_PIN    GPIO_PORT_0, GPIO_PIN_6

void epd_init(void);
void epd_reset(void);
void epd_wait_busy(void);
void epd_send_cmd(uint8_t cmd);
void epd_send_data(uint8_t data);
void epd_clear(void);
void epd_display_frame(const uint8_t *frame_buf);
void epd_sleep(void);

#endif /* EPAPER_SPI_H */
