#include "pio_uart.h"

#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "pio_uart_rx.pio.h"
#include "pio_uart_tx.pio.h"

/*
 * PIO allocation (PIO0):
 *   Ch2: TX = SM0, RX = SM1, TX pin = GP8,  RX pin = GP9
 *   Ch3: TX = SM2, RX = SM3, TX pin = GP12, RX pin = GP13
 */
#define PIO_CH2_TX_PIN 8u
#define PIO_CH2_RX_PIN 9u
#define PIO_CH3_TX_PIN 12u
#define PIO_CH3_RX_PIN 13u

typedef struct {
    PIO pio;
    uint tx_sm;
    uint rx_sm;
    uint tx_offset;
    uint rx_offset;
    uint tx_pin;
    uint rx_pin;
} pio_uart_t;

static pio_uart_t pio_uarts[2];

static float pio_uart_baud_to_div(uint32_t baud) {
    /* Both programs execute 8 PIO cycles per UART bit. */
    return (float)clock_get_hz(clk_sys) / (8.0f * (float)baud);
}

static void pio_uart_init_one(pio_uart_t *uart, uint32_t baud) {
    /* TX pin: idle high before handing the pin to the PIO. */
    pio_sm_set_pins_with_mask(uart->pio, uart->tx_sm,
                              1u << uart->tx_pin, 1u << uart->tx_pin);
    pio_sm_set_pindirs_with_mask(uart->pio, uart->tx_sm,
                                 1u << uart->tx_pin, 1u << uart->tx_pin);
    pio_gpio_init(uart->pio, uart->tx_pin);

    pio_sm_config tx_cfg = uart_tx_program_get_default_config(uart->tx_offset);
    sm_config_set_out_shift(&tx_cfg, true, false, 32);
    sm_config_set_out_pins(&tx_cfg, uart->tx_pin, 1);
    sm_config_set_sideset_pins(&tx_cfg, uart->tx_pin);
    sm_config_set_fifo_join(&tx_cfg, PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv(&tx_cfg, pio_uart_baud_to_div(baud));
    pio_sm_init(uart->pio, uart->tx_sm, uart->tx_offset, &tx_cfg);
    pio_sm_set_enabled(uart->pio, uart->tx_sm, true);

    /* RX pin: input with pull-up so an unconnected line idles high. */
    pio_sm_set_consecutive_pindirs(uart->pio, uart->rx_sm, uart->rx_pin, 1, false);
    pio_gpio_init(uart->pio, uart->rx_pin);
    gpio_pull_up(uart->rx_pin);

    pio_sm_config rx_cfg = uart_rx_program_get_default_config(uart->rx_offset);
    sm_config_set_in_pins(&rx_cfg, uart->rx_pin);
    sm_config_set_jmp_pin(&rx_cfg, uart->rx_pin);
    sm_config_set_in_shift(&rx_cfg, true, false, 32);
    sm_config_set_fifo_join(&rx_cfg, PIO_FIFO_JOIN_RX);
    sm_config_set_clkdiv(&rx_cfg, pio_uart_baud_to_div(baud));
    pio_sm_init(uart->pio, uart->rx_sm, uart->rx_offset, &rx_cfg);
    pio_sm_set_enabled(uart->pio, uart->rx_sm, true);
}

void pio_uart_init(uint32_t baud) {
    PIO pio = pio0;

    uint tx_offset = (uint)pio_add_program(pio, &uart_tx_program);
    uint rx_offset = (uint)pio_add_program(pio, &uart_rx_program);

    pio_sm_claim(pio, 0);
    pio_sm_claim(pio, 1);
    pio_sm_claim(pio, 2);
    pio_sm_claim(pio, 3);

    pio_uarts[0] = (pio_uart_t){
        .pio = pio,
        .tx_sm = 0,
        .rx_sm = 1,
        .tx_offset = tx_offset,
        .rx_offset = rx_offset,
        .tx_pin = PIO_CH2_TX_PIN,
        .rx_pin = PIO_CH2_RX_PIN,
    };

    pio_uarts[1] = (pio_uart_t){
        .pio = pio,
        .tx_sm = 2,
        .rx_sm = 3,
        .tx_offset = tx_offset,
        .rx_offset = rx_offset,
        .tx_pin = PIO_CH3_TX_PIN,
        .rx_pin = PIO_CH3_RX_PIN,
    };

    pio_uart_init_one(&pio_uarts[0], baud);
    pio_uart_init_one(&pio_uarts[1], baud);
}

void pio_uart_set_baud(channel_id_t ch, uint32_t baud) {
    if (ch != CH2_PIO_UART0 && ch != CH3_PIO_UART1) {
        return;
    }

    pio_uart_t *uart = &pio_uarts[ch - CH2_PIO_UART0];
    float div = pio_uart_baud_to_div(baud);

    /*
     * Stop both state machines, drop any partially shifted data and restart
     * them at the beginning of their programs.  This guarantees that the new
     * clock divider is applied on a frame boundary.
     */
    pio_sm_set_enabled(uart->pio, uart->tx_sm, false);
    pio_sm_set_enabled(uart->pio, uart->rx_sm, false);

    pio_sm_clear_fifos(uart->pio, uart->tx_sm);
    pio_sm_clear_fifos(uart->pio, uart->rx_sm);

    pio_sm_set_clkdiv(uart->pio, uart->tx_sm, div);
    pio_sm_set_clkdiv(uart->pio, uart->rx_sm, div);

    pio_sm_exec(uart->pio, uart->tx_sm, pio_encode_jmp(uart->tx_offset));
    pio_sm_exec(uart->pio, uart->rx_sm, pio_encode_jmp(uart->rx_offset));

    /* Keep the TX line high while the state machines are restarted. */
    pio_sm_set_pins_with_mask(uart->pio, uart->tx_sm,
                              1u << uart->tx_pin, 1u << uart->tx_pin);

    pio_sm_set_enabled(uart->pio, uart->tx_sm, true);
    pio_sm_set_enabled(uart->pio, uart->rx_sm, true);
}

void pio_uart_poll_tx(channel_id_t ch) {
    if (ch != CH2_PIO_UART0 && ch != CH3_PIO_UART1) {
        return;
    }

    pio_uart_t *uart = &pio_uarts[ch - CH2_PIO_UART0];
    uint8_t byte;

    while (!ringbuf_is_empty(&g_channels[ch].tx) &&
           !pio_sm_is_tx_fifo_full(uart->pio, uart->tx_sm)) {
        ringbuf_pop(&g_channels[ch].tx, &byte);
        pio_sm_put(uart->pio, uart->tx_sm, (uint32_t)byte);
    }
}

void pio_uart_poll_rx(channel_id_t ch) {
    if (ch != CH2_PIO_UART0 && ch != CH3_PIO_UART1) {
        return;
    }

    pio_uart_t *uart = &pio_uarts[ch - CH2_PIO_UART0];

    while (!pio_sm_is_rx_fifo_empty(uart->pio, uart->rx_sm)) {
        uint32_t raw = pio_sm_get(uart->pio, uart->rx_sm);
        /* The RX program left-justifies the 8 data bits in the ISR. */
        uint8_t byte = (uint8_t)(raw >> 24);

        if (!ringbuf_push(&g_channels[ch].rx, byte)) {
            g_channels[ch].rx_dropped++;
        }
    }
}
