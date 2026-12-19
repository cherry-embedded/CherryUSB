/*
 * Copyright (c) 2022, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbd_core.h"
#include "usb_musb_reg.h"

#define MUSB_REGS ((struct musb_regs *)(uintptr_t)g_usbdev_bus[0].reg_base)

typedef enum {
    USB_EP0_STATE_SETUP = 0x0,      /**< SETUP DATA */
    USB_EP0_STATE_IN_DATA = 0x1,    /**< IN DATA */
    USB_EP0_STATE_OUT_DATA = 0x3,   /**< OUT DATA */
    USB_EP0_STATE_IN_STATUS = 0x4,  /**< IN status */
    USB_EP0_STATE_OUT_STATUS = 0x5, /**< OUT status */
    USB_EP0_STATE_IN_ZLP = 0x6,     /**< OUT status */
    USB_EP0_STATE_STALL = 0x7,      /**< STALL status */
} ep0_state_t;

/* Endpoint state */
struct musb_ep_state {
    uint16_t ep_mps;    /* Endpoint max packet size */
    uint8_t ep_type;    /* Endpoint type */
    uint8_t ep_stalled; /* Endpoint stall flag */
    uint8_t ep_enable;  /* Endpoint enable */
    uint8_t *xfer_buf;
    uint32_t xfer_len;
    uint32_t actual_xfer_len;
};

/* Driver state */
struct musb_udc {
    volatile uint8_t dev_addr;
    uint8_t total_ep_num;
    __attribute__((aligned(32))) struct usb_setup_packet setup;
    struct musb_ep_state in_ep[8];  /*!< IN endpoint parameters*/
    struct musb_ep_state out_ep[8]; /*!< OUT endpoint parameters */
} g_musb_udc;

#define MUSB_EP_AUTO_SET   (1U << 0)
#define MUSB_EP_AUTO_CLEAR (1U << 2)
#define MUSB_EP_DMA_MODE_0 (1U << 3)
#define MUSB_EP_DMA_MODE_1 (1U << 4)
#define MUSB_EP_DIS_NYET   (1U << 5)

static volatile uint8_t usb_ep0_state = USB_EP0_STATE_SETUP;

static void musb_write_packet(uint8_t ep_idx, uint8_t *buffer, uint16_t len)
{
    uint32_t *buf32;
    uint8_t *buf8;
    uint32_t count32;
    uint32_t count8;
    int i;

    if ((uint32_t)buffer & 0x03) {
        buf8 = buffer;
        for (i = 0; i < len; i++) {
            MUSB_REGS->fifo[ep_idx].byte = *buf8++;
        }
    } else {
        count32 = len >> 2;
        count8 = len & 0x03;

        buf32 = (uint32_t *)buffer;

        while (count32--) {
            MUSB_REGS->fifo[ep_idx].word = *buf32++;
        }

        buf8 = (uint8_t *)buf32;

        while (count8--) {
            MUSB_REGS->fifo[ep_idx].byte = *buf8++;
        }
    }
}

static void musb_read_packet(uint8_t ep_idx, uint8_t *buffer, uint16_t len)
{
    uint32_t *buf32;
    uint8_t *buf8;
    uint32_t count32;
    uint32_t count8;
    int i;

    if ((uint32_t)buffer & 0x03) {
        buf8 = buffer;
        for (i = 0; i < len; i++) {
            *buf8++ = MUSB_REGS->fifo[ep_idx].byte;
        }
    } else {
        count32 = len >> 2;
        count8 = len & 0x03;

        buf32 = (uint32_t *)buffer;

        while (count32--) {
            *buf32++ = MUSB_REGS->fifo[ep_idx].word;
        }

        buf8 = (uint8_t *)buf32;

        while (count8--) {
            *buf8++ = MUSB_REGS->fifo[ep_idx].byte;
        }
    }
}

static uint32_t musb_get_fifo_size(uint16_t mps, uint16_t *used)
{
    uint32_t size;

    for (uint8_t i = MUSB_TXFIFOSZ_SIZE_8; i <= MUSB_TXFIFOSZ_SIZE_2048; i++) {
        size = (8 << i);
        if (mps <= size) {
            *used = size;
            return i;
        }
    }

    *used = 0;
    return MUSB_TXFIFOSZ_SIZE_8;
}

static uint32_t usbd_musb_fifo_config(struct musb_fifo_cfg *cfg, uint32_t offset)
{
    uint16_t fifo_used;
    uint8_t c_size;
    uint16_t c_off;

    c_off = offset >> 3;
    c_size = musb_get_fifo_size(cfg->maxpacket, &fifo_used);

    MUSB_REGS->epidx = cfg->ep_num;

    switch (cfg->style) {
        case FIFO_TX:
            MUSB_REGS->txfifosz = c_size & MUSB_TXFIFOSZ_SIZE_MASK;
            MUSB_REGS->txfifoadd = c_off;
            break;
        case FIFO_RX:
            MUSB_REGS->rxfifosz = c_size & MUSB_RXFIFOSZ_SIZE_MASK;
            MUSB_REGS->rxfifoadd = c_off;
            break;
        case FIFO_TXRX:
            MUSB_REGS->txfifosz = c_size & MUSB_TXFIFOSZ_SIZE_MASK;
            MUSB_REGS->txfifoadd = c_off;
            MUSB_REGS->rxfifosz = c_size & MUSB_RXFIFOSZ_SIZE_MASK;
            MUSB_REGS->rxfifoadd = c_off;
            break;

        default:
            break;
    }

    return (offset + fifo_used);
}

extern void usb_dc_low_level_init(uint8_t busid);
extern void usb_dc_low_level_deinit(uint8_t busid);

int usb_dc_init(uint8_t busid)
{
    uint16_t offset = 0;
    uint8_t cfg_num;
    struct musb_fifo_cfg *cfg;

    usb_dc_low_level_init(busid);

    g_musb_udc.total_ep_num = usb_get_musb_ep_num();

#ifdef CONFIG_USB_HS
    MUSB_REGS->power |= MUSB_POWER_HSENAB;
#else
    MUSB_REGS->power &= ~MUSB_POWER_HSENAB;
#endif

    MUSB_REGS->epidx = 0;
    MUSB_REGS->faddr = 0;

    MUSB_REGS->devctl |= MUSB_DEVCTL_SESSION;

    cfg_num = usbd_get_musb_fifo_cfg(&cfg);

    for (uint8_t i = 0; i < cfg_num; i++) {
        offset = usbd_musb_fifo_config(&cfg[i], offset);
    }

    USB_ASSERT_MSG(offset <= usb_get_musb_ram_size(), "Your fifo config is overflow, please check");

    /* Enable USB interrupts */
    MUSB_REGS->ie = MUSB_IE_RESET | MUSB_IE_SUSPEND | MUSB_IE_RESUME;
    MUSB_REGS->txie = MUSB_TXIE_EP(0);
    MUSB_REGS->rxie = 0;

#ifdef CONFIG_USBDEV_SOF_ENABLE
    MUSB_REGS->ie |= MUSB_IE_SOF;
#endif

    MUSB_REGS->power |= MUSB_POWER_SOFTCONN;
    return 0;
}

int usb_dc_deinit(uint8_t busid)
{
    MUSB_REGS->ie = 0;
    MUSB_REGS->txie = 0;
    MUSB_REGS->rxie = 0;

    MUSB_REGS->power &= ~MUSB_POWER_SOFTCONN;

    usb_dc_low_level_deinit(busid);
    return 0;
}

int usbd_set_address(uint8_t busid, const uint8_t addr)
{
    if (addr == 0) {
        MUSB_REGS->faddr = 0;
    }

    g_musb_udc.dev_addr = addr;
    return 0;
}

int usbd_set_remote_wakeup(uint8_t busid)
{
    MUSB_REGS->power |= MUSB_POWER_RESUME;
    usbd_musb_delay_ms(10);
    MUSB_REGS->power &= ~MUSB_POWER_RESUME;
    return 0;
}

uint8_t usbd_get_port_speed(uint8_t busid)
{
    uint8_t speed = USB_SPEED_UNKNOWN;

    if (MUSB_REGS->power & MUSB_POWER_HSMODE) {
        speed = USB_SPEED_HIGH;
    } else if (MUSB_REGS->devctl & MUSB_DEVCTL_FSDEV) {
        speed = USB_SPEED_FULL;
    } else if (MUSB_REGS->devctl & MUSB_DEVCTL_LSDEV) {
        speed = USB_SPEED_LOW;
    }

    return speed;
}

int usbd_ep_open(uint8_t busid, const struct usb_endpoint_descriptor *ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep->bEndpointAddress);
    uint8_t old_ep_idx;
    uint32_t ui32Flags = 0;
    uint16_t ui32Register = 0;

    if (ep_idx == 0) {
        g_musb_udc.out_ep[0].ep_mps = USB_CTRL_EP_MPS;
        g_musb_udc.out_ep[0].ep_type = 0x00;
        g_musb_udc.out_ep[0].ep_enable = true;
        g_musb_udc.in_ep[0].ep_mps = USB_CTRL_EP_MPS;
        g_musb_udc.in_ep[0].ep_type = 0x00;
        g_musb_udc.in_ep[0].ep_enable = true;
        return 0;
    }

    USB_ASSERT_MSG(ep_idx < g_musb_udc.total_ep_num, "Ep addr %02x overflow", ep->bEndpointAddress);

    old_ep_idx = MUSB_REGS->epidx;
    MUSB_REGS->epidx = ep_idx;

    if (USB_EP_DIR_IS_OUT(ep->bEndpointAddress)) {
        g_musb_udc.out_ep[ep_idx].ep_mps = USB_GET_MAXPACKETSIZE(ep->wMaxPacketSize);
        g_musb_udc.out_ep[ep_idx].ep_type = USB_GET_ENDPOINT_TYPE(ep->bmAttributes);
        g_musb_udc.out_ep[ep_idx].ep_enable = true;

#ifndef CONFIG_USB_MUSB_SIFLI
        USB_ASSERT_MSG((8 << MUSB_REGS->rxfifosz) >= g_musb_udc.out_ep[ep_idx].ep_mps,
                       "Ep %02x fifo is overflow", ep->bEndpointAddress);
#endif

        MUSB_EP(ep_idx)->rxmaxp = USB_GET_MAXPACKETSIZE(ep->wMaxPacketSize);

        //
        // Allow auto clearing of RxPktRdy when packet of size max packet
        // has been unloaded from the FIFO.
        //
        if (ui32Flags & MUSB_EP_AUTO_CLEAR) {
            ui32Register = MUSB_RXCSRH_AUTOCL;
        }
        //
        // Configure the DMA mode.
        //
        if (ui32Flags & MUSB_EP_DMA_MODE_1) {
            ui32Register |= MUSB_RXCSRH_DMAEN | MUSB_RXCSRH_DMAMOD;
        } else if (ui32Flags & MUSB_EP_DMA_MODE_0) {
            ui32Register |= MUSB_RXCSRH_DMAEN;
        }
        //
        // If requested, disable NYET responses for high-speed bulk and
        // interrupt endpoints.
        //
        if (ui32Flags & MUSB_EP_DIS_NYET) {
            ui32Register |= MUSB_RXCSRH_DISNYET;
        }

        //
        // Enable isochronous mode if requested.
        //
        if (USB_GET_ENDPOINT_TYPE(ep->bmAttributes) == 0x01) {
            ui32Register |= MUSB_RXCSRH_ISO;
        }

        MUSB_EP(ep_idx)->rxcsrh = ui32Register;

        // Reset the Data toggle to zero.
        if (MUSB_EP(ep_idx)->rxcsrl & MUSB_RXCSRL_RXRDY) {
            MUSB_EP(ep_idx)->rxcsrl = (MUSB_RXCSRL_CLRDT | MUSB_RXCSRL_FLUSH);
        } else {
            MUSB_EP(ep_idx)->rxcsrl = MUSB_RXCSRL_CLRDT;
        }

        MUSB_EP(ep_idx)->txcsrh &= ~MUSB_TXCSRH_MODE;
    } else {
        g_musb_udc.in_ep[ep_idx].ep_mps = USB_GET_MAXPACKETSIZE(ep->wMaxPacketSize);
        g_musb_udc.in_ep[ep_idx].ep_type = USB_GET_ENDPOINT_TYPE(ep->bmAttributes);
        g_musb_udc.in_ep[ep_idx].ep_enable = true;

#ifndef CONFIG_USB_MUSB_SIFLI
        USB_ASSERT_MSG((8 << MUSB_REGS->txfifosz) >= g_musb_udc.in_ep[ep_idx].ep_mps,
                       "Ep %02x fifo is overflow", ep->bEndpointAddress);
#endif

        MUSB_EP(ep_idx)->txmaxp = USB_GET_MAXPACKETSIZE(ep->wMaxPacketSize);

        //
        // Allow auto setting of TxPktRdy when max packet size has been loaded
        // into the FIFO.
        //
        if (ui32Flags & MUSB_EP_AUTO_SET) {
            ui32Register |= MUSB_TXCSRH_AUTOSET;
        }

        //
        // Configure the DMA mode.
        //
        if (ui32Flags & MUSB_EP_DMA_MODE_1) {
            ui32Register |= MUSB_TXCSRH_DMAEN | MUSB_TXCSRH_DMAMOD;
        } else if (ui32Flags & MUSB_EP_DMA_MODE_0) {
            ui32Register |= MUSB_TXCSRH_DMAEN;
        }

        //
        // Enable isochronous mode if requested.
        //
        if (USB_GET_ENDPOINT_TYPE(ep->bmAttributes) == 0x01) {
            ui32Register |= MUSB_TXCSRH_ISO;
        }

        MUSB_EP(ep_idx)->txcsrh = ui32Register | MUSB_TXCSRH_MODE;

        // Reset the Data toggle to zero.
        if (MUSB_EP(ep_idx)->txcsrl & MUSB_TXCSRL_TXRDY) {
            MUSB_EP(ep_idx)->txcsrl = (MUSB_TXCSRL_CLRDT | MUSB_TXCSRL_FLUSH);
        } else {
            MUSB_EP(ep_idx)->txcsrl = MUSB_TXCSRL_CLRDT;
        }
    }

    MUSB_REGS->epidx = old_ep_idx;

    return 0;
}

int usbd_ep_close(uint8_t busid, const uint8_t ep)
{
    return 0;
}

int usbd_ep_set_stall(uint8_t busid, const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint8_t old_ep_idx;

    old_ep_idx = MUSB_REGS->epidx;
    MUSB_REGS->epidx = ep_idx;

    if (USB_EP_DIR_IS_OUT(ep)) {
        if (ep_idx == 0x00) {
            usb_ep0_state = USB_EP0_STATE_STALL;
            MUSB_EP(ep_idx)->csrl0 |= (MUSB_CSRL0_STALL | MUSB_CSRL0_RXRDYC);
        } else {
            MUSB_EP(ep_idx)->rxcsrl |= MUSB_RXCSRL_STALL;
        }
    } else {
        if (ep_idx == 0x00) {
            usb_ep0_state = USB_EP0_STATE_STALL;
            MUSB_EP(ep_idx)->csrl0 |= (MUSB_CSRL0_STALL | MUSB_CSRL0_RXRDYC);
        } else {
            MUSB_EP(ep_idx)->txcsrl |= MUSB_TXCSRL_STALL;
        }
    }

    MUSB_REGS->epidx = old_ep_idx;
    return 0;
}

int usbd_ep_clear_stall(uint8_t busid, const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint8_t old_ep_idx;

    old_ep_idx = MUSB_REGS->epidx;
    MUSB_REGS->epidx = ep_idx;

    if (USB_EP_DIR_IS_OUT(ep)) {
        if (ep_idx == 0x00) {
            MUSB_EP(ep_idx)->csrl0 &= ~MUSB_CSRL0_STALLED;
        } else {
            // Clear the stall on an OUT endpoint.
            MUSB_EP(ep_idx)->rxcsrl &= ~(MUSB_RXCSRL_STALL | MUSB_RXCSRL_STALLED);
            // Reset the data toggle.
            MUSB_EP(ep_idx)->rxcsrl |= MUSB_RXCSRL_CLRDT;
        }
    } else {
        if (ep_idx == 0x00) {
            MUSB_EP(ep_idx)->csrl0 &= ~MUSB_CSRL0_STALLED;
        } else {
            // Clear the stall on an IN endpoint.
            MUSB_EP(ep_idx)->txcsrl &= ~(MUSB_TXCSRL_STALL | MUSB_TXCSRL_STALLED);
            // Reset the data toggle.
            MUSB_EP(ep_idx)->txcsrl |= MUSB_TXCSRL_CLRDT;
        }
    }

    MUSB_REGS->epidx = old_ep_idx;
    return 0;
}

int usbd_ep_is_stalled(uint8_t busid, const uint8_t ep, uint8_t *stalled)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint8_t old_ep_idx;

    old_ep_idx = MUSB_REGS->epidx;
    MUSB_REGS->epidx = ep_idx;

    if (USB_EP_DIR_IS_OUT(ep)) {
        if (MUSB_EP(ep_idx)->rxcsrl & MUSB_RXCSRL_STALL) {
            *stalled = 1;
        } else {
            *stalled = 0;
        }
    } else {
        if (MUSB_EP(ep_idx)->txcsrl & MUSB_TXCSRL_STALL) {
            *stalled = 1;
        } else {
            *stalled = 0;
        }
    }
    MUSB_REGS->epidx = old_ep_idx;
    return 0;
}

int usbd_ep_start_write(uint8_t busid, const uint8_t ep, const uint8_t *data, uint32_t data_len)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint8_t old_ep_idx;

    if (!data && data_len) {
        return -1;
    }

    if (!g_musb_udc.in_ep[ep_idx].ep_enable) {
        return -2;
    }

    old_ep_idx = MUSB_REGS->epidx;
    MUSB_REGS->epidx = ep_idx;

    if (MUSB_EP(ep_idx)->txcsrl & MUSB_TXCSRL_TXRDY) {
        MUSB_REGS->epidx = old_ep_idx;
        return -3;
    }

    g_musb_udc.in_ep[ep_idx].xfer_buf = (uint8_t *)data;
    g_musb_udc.in_ep[ep_idx].xfer_len = data_len;
    g_musb_udc.in_ep[ep_idx].actual_xfer_len = 0;

    if (data_len == 0) {
        if (ep_idx == 0x00) {
            if (g_musb_udc.setup.wLength == 0) {
                usb_ep0_state = USB_EP0_STATE_IN_STATUS;
            } else {
                usb_ep0_state = USB_EP0_STATE_IN_ZLP;
            }
            MUSB_EP(ep_idx)->csrl0 = (MUSB_CSRL0_TXRDY | MUSB_CSRL0_DATAEND);
        } else {
            MUSB_EP(ep_idx)->txcsrl = MUSB_TXCSRL_TXRDY;
            MUSB_REGS->txie |= MUSB_TXIE_EP(ep_idx);
        }
        MUSB_REGS->epidx = old_ep_idx;
        return 0;
    }
    data_len = MIN(data_len, g_musb_udc.in_ep[ep_idx].ep_mps);

    musb_write_packet(ep_idx, (uint8_t *)data, data_len);
    MUSB_REGS->txie |= MUSB_TXIE_EP(ep_idx);

    if (ep_idx == 0x00) {
        usb_ep0_state = USB_EP0_STATE_IN_DATA;
        if (data_len < g_musb_udc.in_ep[ep_idx].ep_mps) {
            MUSB_EP(ep_idx)->csrl0 = (MUSB_CSRL0_TXRDY | MUSB_CSRL0_DATAEND);
        } else {
            MUSB_EP(ep_idx)->csrl0 = MUSB_CSRL0_TXRDY;
        }
    } else {
        MUSB_EP(ep_idx)->txcsrl = MUSB_TXCSRL_TXRDY;
    }

    MUSB_REGS->epidx = old_ep_idx;
    return 0;
}

int usbd_ep_start_read(uint8_t busid, const uint8_t ep, uint8_t *data, uint32_t data_len)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint8_t old_ep_idx;

    if (!data && data_len) {
        return -1;
    }

    if (!g_musb_udc.out_ep[ep_idx].ep_enable) {
        return -2;
    }

    old_ep_idx = MUSB_REGS->epidx;
    MUSB_REGS->epidx = ep_idx;

    g_musb_udc.out_ep[ep_idx].xfer_buf = data;
    g_musb_udc.out_ep[ep_idx].xfer_len = data_len;
    g_musb_udc.out_ep[ep_idx].actual_xfer_len = 0;

    if (data_len == 0) {
        if (ep_idx == 0) {
            usb_ep0_state = USB_EP0_STATE_SETUP;
        }
        MUSB_REGS->epidx = old_ep_idx;
        return 0;
    }
    if (ep_idx == 0) {
        usb_ep0_state = USB_EP0_STATE_OUT_DATA;
    } else {
        MUSB_REGS->rxie |= MUSB_RXIE_EP(ep_idx);
    }
    MUSB_REGS->epidx = old_ep_idx;
    return 0;
}

static void handle_ep0(void)
{
    uint8_t ep_idx = 0; // EP0 index is always 0
    uint8_t ep0_status = MUSB_EP(ep_idx)->csrl0;
    uint16_t read_count;

    if (ep0_status & MUSB_CSRL0_STALLED) {
        MUSB_EP(ep_idx)->csrl0 &= ~MUSB_CSRL0_STALLED;
        usb_ep0_state = USB_EP0_STATE_SETUP;
        return;
    }

    if (ep0_status & MUSB_CSRL0_SETEND) {
        MUSB_EP(ep_idx)->csrl0 = MUSB_CSRL0_SETENDC;
    }

    if (g_musb_udc.dev_addr > 0) {
        MUSB_REGS->faddr = g_musb_udc.dev_addr;
        g_musb_udc.dev_addr = 0;
    }

    switch (usb_ep0_state) {
        case USB_EP0_STATE_SETUP:
            if (ep0_status & MUSB_CSRL0_RXRDY) {
                read_count = MUSB_EP(ep_idx)->count0;

                if (read_count != 8) {
                    return;
                }

                musb_read_packet(0, (uint8_t *)&g_musb_udc.setup, 8);
                if (g_musb_udc.setup.wLength) {
                    MUSB_EP(ep_idx)->csrl0 = MUSB_CSRL0_RXRDYC;
                } else {
                    MUSB_EP(ep_idx)->csrl0 = (MUSB_CSRL0_RXRDYC | MUSB_CSRL0_DATAEND);
                }

                usbd_event_ep0_setup_complete_handler(0, (uint8_t *)&g_musb_udc.setup);
            }
            break;

        case USB_EP0_STATE_IN_DATA:
            if (g_musb_udc.in_ep[0].xfer_len > g_musb_udc.in_ep[0].ep_mps) {
                g_musb_udc.in_ep[0].actual_xfer_len += g_musb_udc.in_ep[0].ep_mps;
                g_musb_udc.in_ep[0].xfer_len -= g_musb_udc.in_ep[0].ep_mps;
            } else {
                g_musb_udc.in_ep[0].actual_xfer_len += g_musb_udc.in_ep[0].xfer_len;
                g_musb_udc.in_ep[0].xfer_len = 0;
            }

            usbd_event_ep_in_complete_handler(0, 0x80, g_musb_udc.in_ep[0].actual_xfer_len);

            break;
        case USB_EP0_STATE_OUT_DATA:
            if (ep0_status & MUSB_CSRL0_RXRDY) {
                read_count = MUSB_EP(ep_idx)->count0;

                musb_read_packet(0, g_musb_udc.out_ep[0].xfer_buf, read_count);
                g_musb_udc.out_ep[0].xfer_buf += read_count;
                g_musb_udc.out_ep[0].actual_xfer_len += read_count;

                if (read_count < g_musb_udc.out_ep[0].ep_mps) {
                    usbd_event_ep_out_complete_handler(0, 0x00, g_musb_udc.out_ep[0].actual_xfer_len);
                    MUSB_EP(ep_idx)->csrl0 = (MUSB_CSRL0_RXRDYC | MUSB_CSRL0_DATAEND);
                    usb_ep0_state = USB_EP0_STATE_IN_STATUS;
                } else {
                    MUSB_EP(ep_idx)->csrl0 = MUSB_CSRL0_RXRDYC;
                }
            }
            break;
        case USB_EP0_STATE_IN_STATUS:
        case USB_EP0_STATE_IN_ZLP:
            usb_ep0_state = USB_EP0_STATE_SETUP;
            usbd_event_ep_in_complete_handler(0, 0x80, 0);
            break;
    }
}

void USBD_IRQHandler(uint8_t busid)
{
    uint32_t is;
    uint32_t txis;
    uint32_t rxis;
    uint8_t old_ep_idx;
    uint8_t ep_idx;
    uint16_t write_count, read_count;

    if (MUSB_REGS->devctl & MUSB_DEVCTL_HOST) {
        return;
    }

    is = MUSB_REGS->is;
    txis = MUSB_REGS->txis;
    rxis = MUSB_REGS->rxis;

    MUSB_REGS->is = is;

    old_ep_idx = MUSB_REGS->epidx;

    /* Receive a reset signal from the USB bus */
    if (is & MUSB_IS_RESET) {
        memset(&g_musb_udc, 0, sizeof(struct musb_udc));
        usbd_event_reset_handler(0);
        MUSB_REGS->txie = MUSB_TXIE_EP(0);
        MUSB_REGS->rxie = 0;

        usb_ep0_state = USB_EP0_STATE_SETUP;
    }

#ifdef CONFIG_USBDEV_SOF_ENABLE
    if (is & MUSB_IS_SOF) {
        usbd_event_sof_handler(0);
    }
#endif

    if (is & MUSB_IS_RESUME) {
        usbd_event_resume_handler(0);
    }

    if (is & MUSB_IS_SUSPEND) {
        usbd_event_suspend_handler(0);
    }

    txis &= MUSB_REGS->txie;
    /* Handle EP0 interrupt */
    if (txis & MUSB_TXIS_EP(0)) {
        MUSB_REGS->txis = MUSB_TXIS_EP(0);
        MUSB_REGS->epidx = 0;
        handle_ep0();
        txis &= ~MUSB_TXIS_EP(0);
    }

    ep_idx = 1;
    while (txis && ep_idx < g_musb_udc.total_ep_num) {
        if (txis & MUSB_TXIS_EP(ep_idx)) {
            MUSB_REGS->epidx = ep_idx;
            MUSB_REGS->txis = MUSB_TXIS_EP(ep_idx);
            if (MUSB_EP(ep_idx)->txcsrl & MUSB_TXCSRL_UNDRN) {
                MUSB_EP(ep_idx)->txcsrl &= ~MUSB_TXCSRL_UNDRN;
            }

            if (g_musb_udc.in_ep[ep_idx].xfer_len > g_musb_udc.in_ep[ep_idx].ep_mps) {
                g_musb_udc.in_ep[ep_idx].xfer_buf += g_musb_udc.in_ep[ep_idx].ep_mps;
                g_musb_udc.in_ep[ep_idx].actual_xfer_len += g_musb_udc.in_ep[ep_idx].ep_mps;
                g_musb_udc.in_ep[ep_idx].xfer_len -= g_musb_udc.in_ep[ep_idx].ep_mps;
            } else {
                g_musb_udc.in_ep[ep_idx].xfer_buf += g_musb_udc.in_ep[ep_idx].xfer_len;
                g_musb_udc.in_ep[ep_idx].actual_xfer_len += g_musb_udc.in_ep[ep_idx].xfer_len;
                g_musb_udc.in_ep[ep_idx].xfer_len = 0;
            }

            if (g_musb_udc.in_ep[ep_idx].xfer_len == 0) {
                MUSB_REGS->txie &= ~MUSB_TXIE_EP(ep_idx);
                usbd_event_ep_in_complete_handler(0, ep_idx | 0x80, g_musb_udc.in_ep[ep_idx].actual_xfer_len);
            } else {
                write_count = MIN(g_musb_udc.in_ep[ep_idx].xfer_len, g_musb_udc.in_ep[ep_idx].ep_mps);

                musb_write_packet(ep_idx, g_musb_udc.in_ep[ep_idx].xfer_buf, write_count);
                MUSB_EP(ep_idx)->txcsrl = MUSB_TXCSRL_TXRDY;
            }

            txis &= ~MUSB_TXIS_EP(ep_idx);
        }
        ep_idx++;
    }

    rxis &= MUSB_REGS->rxie;
    ep_idx = 1;
    while (rxis && ep_idx < g_musb_udc.total_ep_num) {
        if (rxis & MUSB_RXIS_EP(ep_idx)) {
            MUSB_REGS->epidx = ep_idx;
            MUSB_REGS->rxis = MUSB_RXIS_EP(ep_idx);
            if (MUSB_EP(ep_idx)->rxcsrl & MUSB_RXCSRL_RXRDY) {
                read_count = MUSB_EP(ep_idx)->rxcount;

                musb_read_packet(ep_idx, g_musb_udc.out_ep[ep_idx].xfer_buf, read_count);
                MUSB_EP(ep_idx)->rxcsrl &= ~(MUSB_RXCSRL_RXRDY);

                g_musb_udc.out_ep[ep_idx].xfer_buf += read_count;
                g_musb_udc.out_ep[ep_idx].actual_xfer_len += read_count;
                g_musb_udc.out_ep[ep_idx].xfer_len -= read_count;

                if ((read_count < g_musb_udc.out_ep[ep_idx].ep_mps) || (g_musb_udc.out_ep[ep_idx].xfer_len == 0)) {
                    MUSB_REGS->rxie &= ~MUSB_RXIE_EP(ep_idx);
                    usbd_event_ep_out_complete_handler(0, ep_idx, g_musb_udc.out_ep[ep_idx].actual_xfer_len);
                } else {
                }
            }

            rxis &= ~MUSB_RXIS_EP(ep_idx);
        }
        ep_idx++;
    }

    MUSB_REGS->epidx = old_ep_idx;
}
