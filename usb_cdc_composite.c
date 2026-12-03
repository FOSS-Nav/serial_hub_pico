#include "usb_cdc_composite.h"

#include "bsp/board_api.h"
#include "serial_hub.h"
#include "tusb.h"

_Static_assert(CFG_TUD_CDC == SERIAL_HUB_CHANNEL_COUNT,
               "CFG_TUD_CDC must match SERIAL_HUB_CHANNEL_COUNT");

static volatile bool s_mounted = false;

void usb_cdc_composite_init(void) {
    board_init();

    tusb_rhport_init_t dev_init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_AUTO,
    };
    tusb_init(BOARD_TUD_RHPORT, &dev_init);
}

bool usb_cdc_composite_mounted(void) {
    return s_mounted;
}

void usb_cdc_composite_task(void) {
    tud_task();

    for (uint8_t itf = 0; itf < CFG_TUD_CDC; itf++) {
        /*
         * PC -> UART: copy from the TinyUSB CDC RX FIFO into the channel TX
         * ring.  If the ring is full, leave the remaining bytes in the USB
         * FIFO so the host is naturally flow-controlled by USB NAKs.
         */
        uint32_t available = tud_cdc_n_available(itf);
        while (available > 0) {
            uint16_t free_space = ringbuf_free(&g_channels[itf].tx);
            if (free_space == 0) {
                break;
            }

            uint8_t buf[64];
            uint32_t chunk = available;
            if (chunk > free_space) {
                chunk = free_space;
            }
            if (chunk > sizeof(buf)) {
                chunk = sizeof(buf);
            }

            uint32_t count = tud_cdc_n_read(itf, buf, chunk);
            if (count == 0) {
                break;
            }

            uint16_t written = ringbuf_write(&g_channels[itf].tx, buf, (uint16_t)count);
            if (written < count) {
                g_channels[itf].tx_dropped += (uint32_t)(count - written);
            }
            available -= count;
        }

        /*
         * UART -> PC: copy from the channel RX ring into the TinyUSB CDC TX
         * FIFO, then ask TinyUSB to start an IN transfer.
         */
        if (tud_cdc_n_ready(itf)) {
            uint16_t used = ringbuf_used(&g_channels[itf].rx);
            while (used > 0) {
                uint32_t space = tud_cdc_n_write_available(itf);
                if (space == 0) {
                    break;
                }

                uint8_t buf[64];
                uint32_t chunk = used;
                if (chunk > space) {
                    chunk = space;
                }
                if (chunk > sizeof(buf)) {
                    chunk = sizeof(buf);
                }

                uint16_t count = ringbuf_read(&g_channels[itf].rx, buf, (uint16_t)chunk);
                if (count == 0) {
                    break;
                }

                uint32_t written = tud_cdc_n_write(itf, buf, count);
                if (written < count) {
                    /* This should not happen after checking write_available(). */
                    g_channels[itf].rx_dropped += (uint32_t)(count - written);
                }
                used -= count;
            }
            tud_cdc_n_write_flush(itf);
        }
    }
}

/*--------------------------------------------------------------------+
 * TinyUSB device callbacks
 *--------------------------------------------------------------------*/

void tud_mount_cb(void) {
    s_mounted = true;
}

void tud_umount_cb(void) {
    s_mounted = false;
}

void tud_suspend_cb(bool remote_wakeup_en) {
    (void)remote_wakeup_en;
    s_mounted = false;
}

void tud_resume_cb(void) {
    s_mounted = true;
}

void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *p_line_coding) {
    if (itf < SERIAL_HUB_CHANNEL_COUNT) {
        serial_hub_channel_set_baud((channel_id_t)itf, p_line_coding->bit_rate);
    }
}
