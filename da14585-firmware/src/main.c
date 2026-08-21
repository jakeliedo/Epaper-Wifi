#include "epaper_spi.h"
#include "uart_protocol.h"
#include "da1458x_periph_setup.h"  /* DA14585 SDK peripheral init */

int main(void)
{
    /* System clock and peripheral init (DA14585 SDK) */
    periph_init();

    /* Initialize e-Paper SPI driver */
    epd_init();
    epd_clear();

    /* Initialize UART protocol handler (115200 baud, pins URX/UIX) */
    uart_proto_init();

    /* Main loop: UART bytes drive the state machine */
    while (1) {
        /* uart_proto_process_byte() called from UART RX interrupt */
        /* Nothing to poll here — interrupt driven */
        arch_asm_WFI();  /* Wait For Interrupt (low power) */
    }

    return 0;
}
