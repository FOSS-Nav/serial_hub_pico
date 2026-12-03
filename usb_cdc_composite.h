#ifndef SERIAL_HUB_USB_CDC_COMPOSITE_H
#define SERIAL_HUB_USB_CDC_COMPOSITE_H

#include <stdbool.h>

void usb_cdc_composite_init(void);
void usb_cdc_composite_task(void);
bool usb_cdc_composite_mounted(void);

#endif /* SERIAL_HUB_USB_CDC_COMPOSITE_H */
