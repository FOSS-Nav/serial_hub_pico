#include "serial_hub.h"

#include "pio_uart.h"
#include "uart_hw.h"

serial_channel_t g_channels[SERIAL_HUB_CHANNEL_COUNT];

static uint8_t tx_storage[SERIAL_HUB_CHANNEL_COUNT][SERIAL_HUB_RING_SIZE];
static uint8_t rx_storage[SERIAL_HUB_CHANNEL_COUNT][SERIAL_HUB_RING_SIZE];

void serial_hub_channels_init(uint32_t baud) {
    for (uint32_t i = 0; i < SERIAL_HUB_CHANNEL_COUNT; i++) {
        ringbuf_init(&g_channels[i].tx, tx_storage[i], SERIAL_HUB_RING_SIZE);
        ringbuf_init(&g_channels[i].rx, rx_storage[i], SERIAL_HUB_RING_SIZE);
        g_channels[i].baud = baud;
        g_channels[i].enabled = true;
        g_channels[i].rx_dropped = 0;
        g_channels[i].tx_dropped = 0;
    }
}

bool serial_hub_channel_is_hw(channel_id_t ch) {
    return ch == CH0_HW_UART0 || ch == CH1_HW_UART1;
}

void serial_hub_channel_set_baud(channel_id_t ch, uint32_t baud) {
    if (ch >= CH_COUNT || baud < SERIAL_HUB_MIN_BAUD || baud > SERIAL_HUB_MAX_BAUD) {
        return;
    }

    g_channels[ch].baud = baud;

    if (serial_hub_channel_is_hw(ch)) {
        uart_hw_set_baud(ch, baud);
    } else {
        pio_uart_set_baud(ch, baud);
    }
}

void serial_hub_channel_poll_tx(channel_id_t ch) {
    if (ch >= CH_COUNT || !g_channels[ch].enabled) {
        return;
    }

    if (serial_hub_channel_is_hw(ch)) {
        uart_hw_poll_tx(ch);
    } else {
        pio_uart_poll_tx(ch);
    }
}

void serial_hub_channel_poll_rx(channel_id_t ch) {
    if (ch >= CH_COUNT || !g_channels[ch].enabled) {
        return;
    }

    if (serial_hub_channel_is_hw(ch)) {
        uart_hw_poll_rx(ch);
    } else {
        pio_uart_poll_rx(ch);
    }
}
