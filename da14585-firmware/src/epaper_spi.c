#include "epaper_spi.h"
#include "spi.h"        /* DA14585 SPI peripheral driver from SDK */
#include "gpio.h"       /* DA14585 GPIO driver from SDK */
#include "systick.h"    /* for delay_ms */

static void epd_cs_low(void)  { GPIO_SetInactive(EPD_CS_PIN); }
static void epd_cs_high(void) { GPIO_SetActive(EPD_CS_PIN); }
static void epd_dc_cmd(void)  { GPIO_SetInactive(EPD_DC_PIN); }
static void epd_dc_data(void) { GPIO_SetActive(EPD_DC_PIN); }
static void epd_rst_low(void) { GPIO_SetInactive(EPD_RST_PIN); }
static void epd_rst_high(void){ GPIO_SetActive(EPD_RST_PIN); }

static void epd_spi_write(uint8_t byte)
{
    spi_access(byte);   /* blocks until byte sent */
}

void epd_send_cmd(uint8_t cmd)
{
    epd_dc_cmd();
    epd_cs_low();
    epd_spi_write(cmd);
    epd_cs_high();
}

void epd_send_data(uint8_t data)
{
    epd_dc_data();
    epd_cs_low();
    epd_spi_write(data);
    epd_cs_high();
}

void epd_wait_busy(void)
{
    /* BUSY pin is HIGH while panel is busy */
    while (GPIO_GetPinStatus(EPD_BUSY_PIN))
        __NOP();
}

void epd_reset(void)
{
    epd_rst_high();
    delay_ms(10);
    epd_rst_low();
    delay_ms(10);
    epd_rst_high();
    delay_ms(10);
    epd_wait_busy();
}

void epd_init(void)
{
    /* Configure GPIOs */
    GPIO_ConfigurePin(EPD_CS_PIN,  OUTPUT, PID_GPIO, true);
    GPIO_ConfigurePin(EPD_DC_PIN,  OUTPUT, PID_GPIO, false);
    GPIO_ConfigurePin(EPD_RST_PIN, OUTPUT, PID_GPIO, true);
    GPIO_ConfigurePin(EPD_BUSY_PIN,INPUT,  PID_GPIO, false);

    /* SPI: mode 0, 1 MHz, MSB first */
    SPI_Pad_t cs_pad = { .port = GPIO_PORT_0, .pin = GPIO_PIN_3 };
    spi_init(&cs_pad, SPI_MODE_8BIT, SPI_ROLE_MASTER,
             SPI_CLK_IDLE_POL_LOW, SPI_PHA_MODE_0,
             SPI_MINT_DISABLE, SPI_XTAL_DIV_8);

    epd_reset();

    /* SSD1680 init sequence for HINK-E0213A41 122x250 */
    epd_send_cmd(0x01);          /* Driver Output Control */
    epd_send_data(0xF9);         /* (250-1) & 0xFF */
    epd_send_data(0x00);         /* (250-1) >> 8 */
    epd_send_data(0x00);         /* GD=0, SM=0, TB=0 */

    epd_send_cmd(0x11);          /* Data Entry Mode: X inc, Y inc */
    epd_send_data(0x03);

    epd_send_cmd(0x44);          /* Set RAM-X start/end */
    epd_send_data(0x00);         /* start: 0 */
    epd_send_data(0x0F);         /* end: (122/8)-1 = 15 */

    epd_send_cmd(0x45);          /* Set RAM-Y start/end */
    epd_send_data(0x00); epd_send_data(0x00);  /* start: 0 */
    epd_send_data(0xF9); epd_send_data(0x00);  /* end: 249 */

    epd_send_cmd(0x3C);          /* Border Waveform */
    epd_send_data(0x05);

    epd_send_cmd(0x18);          /* Temperature sensor: internal */
    epd_send_data(0x80);

    epd_send_cmd(0x21);          /* Display Update Control */
    epd_send_data(0x00);
    epd_send_data(0x80);

    epd_send_cmd(0x4E);          /* RAM X counter = 0 */
    epd_send_data(0x00);
    epd_send_cmd(0x4F);          /* RAM Y counter = 0 */
    epd_send_data(0x00); epd_send_data(0x00);

    epd_wait_busy();
}

void epd_clear(void)
{
    epd_send_cmd(0x4E); epd_send_data(0x00);
    epd_send_cmd(0x4F); epd_send_data(0x00); epd_send_data(0x00);

    epd_send_cmd(0x24);   /* Write BW RAM */
    for (int i = 0; i < EPD_BUF_SIZE; i++)
        epd_send_data(0xFF);  /* all white */

    epd_send_cmd(0x22);   /* Display Update Sequence */
    epd_send_data(0xF7);
    epd_send_cmd(0x20);   /* Master Activation */
    epd_wait_busy();
}

void epd_display_frame(const uint8_t *frame_buf)
{
    /* Reset RAM pointer */
    epd_send_cmd(0x4E); epd_send_data(0x00);
    epd_send_cmd(0x4F); epd_send_data(0x00); epd_send_data(0x00);

    /* Write frame to BW RAM */
    epd_send_cmd(0x24);
    for (int i = 0; i < EPD_BUF_SIZE; i++)
        epd_send_data(frame_buf[i]);

    /* Trigger full update */
    epd_send_cmd(0x22);
    epd_send_data(0xF7);
    epd_send_cmd(0x20);
    epd_wait_busy();
}

void epd_sleep(void)
{
    epd_send_cmd(0x10);   /* Deep Sleep Mode */
    epd_send_data(0x01);
}
