#ifndef FG12_PHOENIX_USB_DWC3_H
#define FG12_PHOENIX_USB_DWC3_H

#include "types.h"

/*
 * Snapshot of read-only USB3/DWC3 hardware state on entry from ABL.
 * Because `fastboot boot` just used USB, the GDSC, clocks, and HS PHY are
 * expected to already be powered; probing these registers verifies that
 * assumption before touching any control or DMA registers.
 */
struct usb_dwc3_probe {
    uint32_t gdscr;     /* usb30_prim_gdsc @ 0x0010f004 (bit 31 = PWR_ON) */
    uint32_t gsnpsid;   /* DWC3 GSNPSID    @ +0xc120                      */
    uint32_t gsts;      /* DWC3 GSTS       @ +0xc118                      */
    uint32_t dctl;      /* DWC3 DCTL       @ +0xc704                      */
    uint32_t dsts;      /* DWC3 DSTS       @ +0xc70c                      */
};

/*
 * Read-only probe. Reads GDSCR first; only touches DWC3 registers if the
 * USB3 GDSC reports power-on (bit 31 set) to avoid an SError on an unclocked
 * bus. Returns 0 if DWC3 was readable and GSNPSID looks valid, -1 otherwise.
 */
int usb_dwc3_read_probe(struct usb_dwc3_probe *out);

/*
 * Polled High-Speed (USB 2.0) CDC-ACM gadget console over DWC3.
 *
 * Assumes ABL left usb30_prim_gdsc, GCC USB clocks, PMIC rails, and the
 * QUSB2 HS PHY powered (which is true after `fastboot boot`).
 *
 * usb_dwc3_console_init() returns 0 on success, -1 if GDSC is off, GSNPSID
 * does not match, or the controller soft reset times out.
 */
int  usb_dwc3_console_init(void);

/* Drain pending DWC3 events and kick any queued bulk-IN console bytes. */
void usb_dwc3_poll(void);

/* Queue one character into the TX ring buffer (always safe, even pre-init). */
void usb_dwc3_putc(char c);

/* Non-blocking RX read from the bulk-OUT buffer. Returns byte or -1. */
int  usb_dwc3_getc(void);

/* Status helpers for diagnostics. */
#define USB_DWC3_ST_UNINIT      0   /* init not called */
#define USB_DWC3_ST_GDSC_OFF    1   /* usb30_prim_gdsc PWR_ON == 0 */
#define USB_DWC3_ST_BAD_ID      2   /* GSNPSID != 0x5533xxxx */
#define USB_DWC3_ST_RESET_TMO   3   /* DCTL.CSFTRST timed out */
#define USB_DWC3_ST_READY       4   /* RUN_STOP set, no events yet */
#define USB_DWC3_ST_EVENTS      5   /* saw DEVT (USBRST/CONNECTDONE) */
#define USB_DWC3_ST_SETUP       6   /* saw EP0 SETUP XferComplete */
#define USB_DWC3_ST_DATA_IN     7   /* sent EP0 Data IN (GET_DESCRIPTOR) */
#define USB_DWC3_ST_CONFIGURED  8   /* SET_CONFIGURATION complete */

int      usb_dwc3_init_status(void);
uint32_t usb_dwc3_event_count(void);
uint32_t usb_dwc3_seen_flags(void);
int      usb_dwc3_is_configured(void);
int      usb_dwc3_is_dtr(void);

#endif /* FG12_PHOENIX_USB_DWC3_H */
