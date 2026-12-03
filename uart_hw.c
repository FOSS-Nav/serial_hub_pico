#include "uart_hw.h"

#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"

#define UART0_TX_PIN 0u
#define UART0_RX_PIN 1u
#define UART1_TX_PIN 4u
#define UART1_RX_PIN 5u

static void uart_hw_drain(uart_inst_t *uart, channel_id_t ch) {
    while (uart_is_readable(uart)) {
        uint8_t byte = (uint8_t)uart_getc(uart);
        if (!ringbuf_push(&g_channels[ch].rx, byte)) {
            g_channels[ch].rx_dropped++;
        }
    }
}

static void uart0_irq_handler(void) {
    uart_hw_drain(uart0, CH0_HW_UART0);
}

static void uart1_irq_handler(void) {
    uart_hw_drain(uart1, CH1_HW_UART1);
}

static void uart_hw_init_one(uart_inst_t *uart, uint tx_pin, uint rx_pin, uint32_t baud) {
    uart_init(uart, baud);
    gpio_set_function(tx_pin, GPIO_FUNC_UART);
    gpio_set_function(rx_pin, GPIO_FUNC_UART);
    gpio_pull_up(rx_pin);
    uart_set_format(uart, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(uart, true);
    uart_set_irqs_enabled(uart, true, false);
}

void uart_hw_init(uint32_t baud) {
    uart_hw_init_one(uart0, UART0_TX_PIN, UART0_RX_PIN, baud);
    uart_hw_init_one(uart1, UART1_TX_PIN, UART1_RX_PIN, baud);

    irq_set_exclusive_handler(UART0_IRQ, uart0_irq_handler);
    irq_set_enabled(UART0_IRQ, true);

    irq_set_exclusive_handler(UART1_IRQ, uart1_irq_handler);
    irq_set_enabled(UART1_IRQ, true);
}

void uart_hw_set_baud(channel_id_t ch, uint32_t baud) {
    if (ch == CH0_HW_UART0) {
        uart_set_baudrate(uart0, baud);
    } else if (ch == CH1_HW_UART1) {
        uart_set_baudrate(uart1, baud);
    }
}

void uart_hw_poll_tx(channel_id_t ch) {
    uart_inst_t *uart;
    if (ch == CH0_HW_UART0) {
        uart = uart0;
    } else if (ch == CH1_HW_UART1) {
        uart = uart1;
    } else {
        return;
    }

    uint8_t byte;
    while (!ringbuf_is_empty(&g_channels[ch].tx) && uart_is_writable(uart)) {
        ringbuf_pop(&g_channels[ch].tx, &byte);
        uart_putc_raw(uart, (char)byte);
    }
}

void uart_hw_poll_rx(channel_id_t ch) {
    /*
     * The hardware UART RX FIFO is drained exclusively by the UART interrupt
     * handler.  Polling it here as well would race with the handler between
     * uart_is_readable() and uart_getc(), potentially blocking the main loop.
     */
    (void)ch;
}
