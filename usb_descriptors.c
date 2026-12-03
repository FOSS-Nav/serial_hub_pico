/*
 * USB descriptors for a composite device with four CDC-ACM interfaces.
 *
 * Each CDC function has its own IAD, notification endpoint and bulk data
 * endpoint pair, so Windows/macOS/Linux enumerate four independent COM ports.
 */

#include <string.h>

#include "pico/unique_id.h"
#include "tusb.h"

#define USB_VID 0x2E8Au /* Raspberry Pi */
#define USB_PID 0x000Bu /* custom Serial Hub PID (avoids the single-CDC Pico PID) */
#define USB_BCD 0x0200u

enum {
    ITF_NUM_CDC_0 = 0,
    ITF_NUM_CDC_0_DATA,
    ITF_NUM_CDC_1,
    ITF_NUM_CDC_1_DATA,
    ITF_NUM_CDC_2,
    ITF_NUM_CDC_2_DATA,
    ITF_NUM_CDC_3,
    ITF_NUM_CDC_3_DATA,
    ITF_NUM_TOTAL
};

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + CFG_TUD_CDC * TUD_CDC_DESC_LEN)

/*
 * Same layout/length as TUD_CDC_DESCRIPTOR(), but the IAD iFunction and the
 * data-interface iInterface also point at the channel string.  Windows exposes
 * this as the "Bus reported device description" (visible in the device
 * properties), which makes the four functions distinguishable even when the
 * inbox usbser.sys driver labels all of them "USB Serial Device".
 */
#define SERIAL_HUB_CDC_DESCRIPTOR(_itfnum, _stridx, _ep_notif, _ep_notif_size, \
                                  _epout, _epin, _epsize)                     \
    /* Interface Association */                                              \
    8, TUSB_DESC_INTERFACE_ASSOCIATION, _itfnum, 2, TUSB_CLASS_CDC,          \
        CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL, CDC_COMM_PROTOCOL_NONE,    \
        _stridx,                                                             \
    /* CDC Control Interface */                                              \
    9, TUSB_DESC_INTERFACE, _itfnum, 0, 1, TUSB_CLASS_CDC,                   \
        CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL, CDC_COMM_PROTOCOL_NONE,    \
        _stridx,                                                             \
    /* CDC Header */                                                         \
    5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_HEADER, U16_TO_U8S_LE(0x0120),  \
    /* CDC Call Management */                                                \
    5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_CALL_MANAGEMENT, 0,             \
        (uint8_t)((_itfnum) + 1),                                            \
    /* CDC ACM */                                                            \
    4, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_ABSTRACT_CONTROL_MANAGEMENT, 6, \
    /* CDC Union */                                                          \
    5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_UNION, _itfnum,                 \
        (uint8_t)((_itfnum) + 1),                                            \
    /* Notification Endpoint */                                              \
    7, TUSB_DESC_ENDPOINT, _ep_notif, TUSB_XFER_INTERRUPT,                   \
        U16_TO_U8S_LE(_ep_notif_size), 16,                                   \
    /* CDC Data Interface */                                                 \
    9, TUSB_DESC_INTERFACE, (uint8_t)((_itfnum) + 1), 0, 2,                  \
        TUSB_CLASS_CDC_DATA, 0, 0, _stridx,                                  \
    /* Bulk OUT Endpoint */                                                  \
    7, TUSB_DESC_ENDPOINT, _epout, TUSB_XFER_BULK, U16_TO_U8S_LE(_epsize), 0,\
    /* Bulk IN Endpoint */                                                   \
    7, TUSB_DESC_ENDPOINT, _epin, TUSB_XFER_BULK, U16_TO_U8S_LE(_epsize), 0

#define EPNUM_CDC_0_NOTIF 0x81u
#define EPNUM_CDC_0_OUT 0x02u
#define EPNUM_CDC_0_IN 0x82u

#define EPNUM_CDC_1_NOTIF 0x83u
#define EPNUM_CDC_1_OUT 0x04u
#define EPNUM_CDC_1_IN 0x84u

#define EPNUM_CDC_2_NOTIF 0x85u
#define EPNUM_CDC_2_OUT 0x06u
#define EPNUM_CDC_2_IN 0x86u

#define EPNUM_CDC_3_NOTIF 0x87u
#define EPNUM_CDC_3_OUT 0x08u
#define EPNUM_CDC_3_IN 0x88u

static const tusb_desc_device_t desc_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = USB_BCD,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = USB_VID,
    .idProduct = USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = 0x03,
    .bNumConfigurations = 0x01,
};

static const uint8_t desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 100),

    SERIAL_HUB_CDC_DESCRIPTOR(ITF_NUM_CDC_0, 4, EPNUM_CDC_0_NOTIF, 8,
                              EPNUM_CDC_0_OUT, EPNUM_CDC_0_IN, 64),
    SERIAL_HUB_CDC_DESCRIPTOR(ITF_NUM_CDC_1, 5, EPNUM_CDC_1_NOTIF, 8,
                              EPNUM_CDC_1_OUT, EPNUM_CDC_1_IN, 64),
    SERIAL_HUB_CDC_DESCRIPTOR(ITF_NUM_CDC_2, 6, EPNUM_CDC_2_NOTIF, 8,
                              EPNUM_CDC_2_OUT, EPNUM_CDC_2_IN, 64),
    SERIAL_HUB_CDC_DESCRIPTOR(ITF_NUM_CDC_3, 7, EPNUM_CDC_3_NOTIF, 8,
                              EPNUM_CDC_3_OUT, EPNUM_CDC_3_IN, 64),
};

enum {
    STRID_LANGID = 0,
    STRID_MANUFACTURER,
    STRID_PRODUCT,
    STRID_SERIAL,
    STRID_CDC_0,
    STRID_CDC_1,
    STRID_CDC_2,
    STRID_CDC_3,
};

static const char *const string_desc_arr[] = {
    [STRID_LANGID] = (const char[]){0x09, 0x04}, /* English (US) */
    [STRID_MANUFACTURER] = "SerialHub",
    [STRID_PRODUCT] = "Pico 4-Channel Serial Hub",
    [STRID_SERIAL] = NULL, /* filled with the board unique ID */
    [STRID_CDC_0] = "Serial Hub Ch0 (UART0)",
    [STRID_CDC_1] = "Serial Hub Ch1 (UART1)",
    [STRID_CDC_2] = "Serial Hub Ch2 (PIO UART0)",
    [STRID_CDC_3] = "Serial Hub Ch3 (PIO UART1)",
};

#define DESC_STR_MAX 32

const uint8_t *tud_descriptor_device_cb(void) {
    return (const uint8_t *)&desc_device;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return desc_configuration;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;

    static uint16_t desc_str[DESC_STR_MAX];
    uint8_t chr_count;

    if (index == STRID_LANGID) {
        desc_str[1] = 0x0409; /* English (US) */
        chr_count = 1;
    } else if (index == STRID_SERIAL) {
        static char serial[PICO_UNIQUE_BOARD_ID_SIZE_BYTES * 2 + 1];

        if (serial[0] == '\0') {
            pico_get_unique_board_id_string(serial, sizeof(serial));
        }

        chr_count = 0;
        while (serial[chr_count] != '\0' && chr_count < DESC_STR_MAX - 2) {
            desc_str[1 + chr_count] = (uint16_t)serial[chr_count];
            chr_count++;
        }
    } else {
        if (index >= TU_ARRAY_SIZE(string_desc_arr)) {
            return NULL;
        }

        const char *str = string_desc_arr[index];
        if (str == NULL) {
            return NULL;
        }

        chr_count = 0;
        while (str[chr_count] != '\0' && chr_count < DESC_STR_MAX - 2) {
            desc_str[1 + chr_count] = (uint16_t)str[chr_count];
            chr_count++;
        }
    }

    desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2u * chr_count + 2u));
    return desc_str;
}
