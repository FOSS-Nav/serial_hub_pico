/*
 * Pico 4-channel Serial Hub.
 *
 *   Ch0: hardware UART0  TX GP0  / RX GP1
 *   Ch1: hardware UART1  TX GP4  / RX GP5
 *   Ch2: PIO UART        TX GP8  / RX GP9
 *   Ch3: PIO UART        TX GP12 / RX GP13
 *
 * The four channels are exposed as four CDC-ACM COM ports over the single
 * Pico USB connector.
 */

#include "bsp/board_api.h"
#include "pico/stdlib.h"

#include "pio_uart.h"
#include "serial_hub.h"
#include "uart_hw.h"
#include "usb_cdc_composite.h"

static void status_led_task(void) {
#ifdef PICO_DEFAULT_LED_PIN
    static uint32_t last_toggle_ms;
    static bool led_on;

    uint32_t interval_ms = usb_cdc_composite_mounted() ? 1000u : 250u;
    uint32_t now_ms = board_millis();

    if ((uint32_t)(now_ms - last_toggle_ms) >= interval_ms) {
        last_toggle_ms = now_ms;
        led_on = !led_on;
        board_led_write(led_on);
    }
#endif
}

int main(void) {
    serial_hub_channels_init(SERIAL_HUB_DEFAULT_BAUD);

    uart_hw_init(SERIAL_HUB_DEFAULT_BAUD);
    pio_uart_init(SERIAL_HUB_DEFAULT_BAUD);
    usb_cdc_composite_init();

    while (true) {
        /* UART / PIO -> channel RX ring. */
        for (uint32_t ch = 0; ch < SERIAL_HUB_CHANNEL_COUNT; ch++) {
            serial_hub_channel_poll_rx((channel_id_t)ch);
        }

        /* USB device task + both USB <-> ring directions. */
        usb_cdc_composite_task();

        /* Channel TX ring -> UART / PIO. */
        for (uint32_t ch = 0; ch < SERIAL_HUB_CHANNEL_COUNT; ch++) {
            serial_hub_channel_poll_tx((channel_id_t)ch);
        }

        status_led_task();
        tight_loop_contents();
    }
}
