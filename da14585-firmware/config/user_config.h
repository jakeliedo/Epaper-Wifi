#ifndef USER_CONFIG_H
#define USER_CONFIG_H

/* UART pins (URX/UIX on board header) */
#define UART_TX_PORT    GPIO_PORT_0
#define UART_TX_PIN     GPIO_PIN_0
#define UART_RX_PORT    GPIO_PORT_0
#define UART_RX_PIN     GPIO_PIN_1

/* SPI pins — trace from DA14585 to FPC connector (verify with multimeter) */
#define SPI_CLK_PORT    GPIO_PORT_0
#define SPI_CLK_PIN     GPIO_PIN_0   /* adjust after board trace check */
#define SPI_MOSI_PORT   GPIO_PORT_0
#define SPI_MOSI_PIN    GPIO_PIN_1   /* adjust */

/* e-Paper control pins */
#define EPD_CS_PORT     GPIO_PORT_0
#define EPD_CS_PIN_NUM  GPIO_PIN_3
#define EPD_DC_PORT     GPIO_PORT_0
#define EPD_DC_PIN_NUM  GPIO_PIN_4
#define EPD_RST_PORT    GPIO_PORT_0
#define EPD_RST_PIN_NUM GPIO_PIN_5
#define EPD_BUSY_PORT   GPIO_PORT_0
#define EPD_BUSY_PIN_NUM GPIO_PIN_6

#endif /* USER_CONFIG_H */
