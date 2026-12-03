#ifndef SERIAL_HUB_UART_HW_H
#define SERIAL_HUB_UART_HW_H

#include <stdint.h>

#include "serial_hub.h"

void uart_hw_init(uint32_t baud);
void uart_hw_set_baud(channel_id_t ch, uint32_t baud);
void uart_hw_poll_tx(channel_id_t ch);
void uart_hw_poll_rx(channel_id_t ch);

#endif /* SERIAL_HUB_UART_HW_H */
