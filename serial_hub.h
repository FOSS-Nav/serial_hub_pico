/*
 * Serial Hub channel abstraction.
 *
 * Four logical serial channels are exposed to the PC through four CDC-ACM
 * interfaces.  Channels 0/1 are backed by the RP2040 hardware UARTs, channels
 * 2/3 by PIO-based UARTs.
 */

#ifndef SERIAL_HUB_H
#define SERIAL_HUB_H

#include <stdbool.h>
#include <stdint.h>

#include "ringbuf.h"

#define SERIAL_HUB_CHANNEL_COUNT 4
#define SERIAL_HUB_RING_SIZE 512
#define SERIAL_HUB_DEFAULT_BAUD 115200u
#define SERIAL_HUB_MIN_BAUD 300u
#define SERIAL_HUB_MAX_BAUD 3000000u

typedef enum {
    CH0_HW_UART0 = 0,
    CH1_HW_UART1,
    CH2_PIO_UART0,
    CH3_PIO_UART1,
    CH_COUNT
} channel_id_t;

typedef struct {
    ringbuf_t tx;       /* PC -> UART */
    ringbuf_t rx;       /* UART -> PC */
    uint32_t baud;
    bool enabled;
    uint32_t rx_dropped;
    uint32_t tx_dropped;
} serial_channel_t;

extern serial_channel_t g_channels[SERIAL_HUB_CHANNEL_COUNT];

/* Initialise the four channel buffers.  Must be called before any driver. */
void serial_hub_channels_init(uint32_t baud);

/* Change the baud rate of one channel (called from the USB line-coding callback). */
void serial_hub_channel_set_baud(channel_id_t ch, uint32_t baud);

/* Move pending TX bytes from the channel ring to the hardware/PIO. */
void serial_hub_channel_poll_tx(channel_id_t ch);

/* Move pending bytes from the hardware/PIO into the channel RX ring. */
void serial_hub_channel_poll_rx(channel_id_t ch);

/* True for the two hardware-UART channels. */
bool serial_hub_channel_is_hw(channel_id_t ch);

#endif /* SERIAL_HUB_H */
