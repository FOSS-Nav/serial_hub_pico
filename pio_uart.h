#ifndef SERIAL_HUB_PIO_UART_H
#define SERIAL_HUB_PIO_UART_H

#include <stdint.h>

#include "serial_hub.h"

void pio_uart_init(uint32_t baud);
void pio_uart_set_baud(channel_id_t ch, uint32_t baud);
void pio_uart_poll_tx(channel_id_t ch);
void pio_uart_poll_rx(channel_id_t ch);

#endif /* SERIAL_HUB_PIO_UART_H */
