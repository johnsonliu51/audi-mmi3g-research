/* SPDX-License-Identifier: GPL-3.0-only. Experimental QNX 6.3 USB backend. */
#ifndef CP_USB_H
#define CP_USB_H
#include <stddef.h>
#include <stdint.h>
struct cp_usb_info {
    unsigned phones,bus,address,generation,configuration,interface_number,alternate;
    unsigned in_address,out_address,in_packet,out_packet,eligible;
};
struct cp_usb;
int cp_usb_inspect(struct cp_usb_info *,char *error,size_t);
/* No SET_CONFIGURATION, reset, original-process termination or driver loading.
 * Only a currently selected USBMUX interface can be acquired. */
struct cp_usb *cp_usb_open(const struct cp_usb_info *,char *error,size_t);
int cp_usb_write(struct cp_usb *,const unsigned char *,size_t,uint32_t timeout_ms);
/* 0: data (possibly zero bytes); 1: normal timeout; -1: transport failure. */
int cp_usb_read(struct cp_usb *,unsigned char *,size_t,size_t *,uint32_t timeout_ms);
void cp_usb_close(struct cp_usb *);
int cp_usb_reopen_safe(void);
#endif
