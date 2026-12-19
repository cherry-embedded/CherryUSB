/*
 * Copyright (c) 2022, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbh_core.h"
#include "usbh_hub.h"
#include "usb_musb_reg.h"

#define MUSB_REGS ((struct musb_regs *)(uintptr_t)bus->hcd.reg_base)

#if defined(CONFIG_USB_MUSB_SIFLI) && (defined(SF32LB52X) || defined(SF32LB56X))
#define MUSB_SIFLI_EP_MAP
/* Host channel/slot layout: IN pool = ch1..ch4, OUT pool = ch5..ch7
 * (ch0 is reserved for EP0). */
#define MUSB_IN_SLOT_NUM  (4)
#define MUSB_OUT_SLOT_NUM (3)
#define MUSB_EP_SLOT_NUM  (MUSB_IN_SLOT_NUM + MUSB_OUT_SLOT_NUM)
#endif

typedef enum {
    USB_EP0_STATE_SETUP = 0x0, /**< SETUP DATA */
    USB_EP0_STATE_IN_DATA,     /**< IN DATA */
    USB_EP0_STATE_IN_STATUS,   /**< IN status*/
    USB_EP0_STATE_OUT_DATA,    /**< OUT DATA */
    USB_EP0_STATE_OUT_STATUS,  /**< OUT status */
} ep0_state_t;

struct musb_pipe {
    uint8_t chidx;
    bool inuse;
    bool is_timeout;
    uint32_t xfrd;
    volatile uint8_t ep0_state;
    usb_osal_sem_t waitsem;
    struct usbh_urb *urb;
};

struct musb_hcd {
    volatile bool port_csc;
    volatile bool port_pec;
    volatile bool port_pe;
    uint8_t total_ep_num;
    struct musb_pipe pipe_pool[8];
#ifdef MUSB_SIFLI_EP_MAP
    uint8_t sifli_ep_map[MUSB_EP_SLOT_NUM]; /* slot layout: 0-3 = IN (ch1..ch4), 4-6 = OUT (ch5..ch7) */
#endif
} g_musb_hcd[CONFIG_USBHOST_MAX_BUS];

static void musb_fifo_flush(struct usbh_bus *bus, uint8_t ep)
{
    uint8_t ep_idx = ep & 0x7f;
    if (ep_idx == 0) {
        if ((MUSB_EP(ep_idx)->csrl0 & (MUSB_CSRL0_RXRDY | MUSB_CSRL0_TXRDY)) != 0) {
            MUSB_EP(ep_idx)->csrh0 |= MUSB_CSRH0_FLUSH;
        }
    } else {
        if (ep & 0x80) {
            MUSB_EP(ep_idx)->rxcsrl &= ~MUSB_RXCSRL_REQPKT;
            if (MUSB_EP(ep_idx)->rxcsrl & MUSB_RXCSRL_RXRDY) {
                MUSB_EP(ep_idx)->rxcsrl |= MUSB_RXCSRL_FLUSH;
            }
        } else {
            if (MUSB_EP(ep_idx)->txcsrl & (MUSB_TXCSRL_TXRDY | MUSB_TXCSRL_FIFONE)) {
                MUSB_EP(ep_idx)->txcsrl |= MUSB_TXCSRL_FLUSH;
            }
            MUSB_EP(ep_idx)->txcsrl &= ~MUSB_TXCSRL_TXRDY;
        }
    }
}

static void musb_write_packet(struct usbh_bus *bus, uint8_t ep_idx, uint8_t *buffer, uint16_t len)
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

static void musb_read_packet(struct usbh_bus *bus, uint8_t ep_idx, uint8_t *buffer, uint16_t len)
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

static uint32_t usbh_musb_fifo_config(struct usbh_bus *bus, struct musb_fifo_cfg *cfg, uint32_t offset)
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

static void musb_control_urb_init(struct usbh_bus *bus, uint8_t chidx, struct usbh_urb *urb, struct usb_setup_packet *setup, uint8_t *buffer, uint32_t buflen)
{
    uint8_t speed = MUSB_TXTYPE_SPEED_FULL;

    MUSB_REGS->epidx = chidx;

    if (urb->hport->speed == USB_SPEED_HIGH) {
        speed = MUSB_TYPE0_SPEED_HIGH;
    } else if (urb->hport->speed == USB_SPEED_FULL) {
        speed = MUSB_TYPE0_SPEED_FULL;
    } else if (urb->hport->speed == USB_SPEED_LOW) {
        speed = MUSB_TYPE0_SPEED_LOW;
    }

#ifdef CONFIG_USB_MUSB_WITHOUT_MULTIPOINT
    /* Without multipoint, use FADDR for host target addressing and do not access Hub/FuncAddr regs */
    MUSB_REGS->faddr = (urb->hport->dev_addr & MUSB_FADDR_VALUE_MASK);
    MUSB_EP(chidx)->txtype = speed;
#else
    MUSB_HUBCTL(chidx)->txfuncaddr = urb->hport->dev_addr;
    MUSB_EP(chidx)->txtype = speed;
    MUSB_HUBCTL(chidx)->txhubaddr = 0;
    MUSB_HUBCTL(chidx)->txhubport = 0;
#endif

    MUSB_REGS->txie |= MUSB_TXIE_EP(0);

    musb_write_packet(bus, chidx, (uint8_t *)setup, 8);
    MUSB_EP(chidx)->csrl0 = MUSB_CSRL0_TXRDY | MUSB_CSRL0_SETUP;
}

static void musb_set_data_toggle(struct usbh_bus *bus, uint8_t chidx, const struct usbh_endpoint *ep)
{
    if (ep->ep_desc.bEndpointAddress & 0x80) {
        MUSB_EP(chidx)->rxcsrh = (MUSB_EP(chidx)->rxcsrh & ~MUSB_RXCSRH_DT) |
                                 MUSB_RXCSRH_DTWE | (ep->data_toggle ? MUSB_RXCSRH_DT : 0);
    } else {
        MUSB_EP(chidx)->txcsrh = (MUSB_EP(chidx)->txcsrh & ~MUSB_TXCSRH_DT) |
                                 MUSB_TXCSRH_DTWE | (ep->data_toggle ? MUSB_TXCSRH_DT : 0);
    }
}

static void musb_bulk_urb_init(struct usbh_bus *bus, uint8_t chidx, struct usbh_urb *urb, uint8_t *buffer, uint32_t buflen)
{
    uint8_t speed = MUSB_TXTYPE_SPEED_FULL;

    MUSB_REGS->epidx = chidx;

    if (urb->hport->speed == USB_SPEED_HIGH) {
        speed = MUSB_TXTYPE_SPEED_HIGH;
    } else if (urb->hport->speed == USB_SPEED_FULL) {
        speed = MUSB_TXTYPE_SPEED_FULL;
    } else if (urb->hport->speed == USB_SPEED_LOW) {
        speed = MUSB_TXTYPE_SPEED_LOW;
    }

    if (urb->ep->ep_desc.bEndpointAddress & 0x80) {
#ifdef CONFIG_USB_MUSB_WITHOUT_MULTIPOINT
        MUSB_REGS->faddr = (urb->hport->dev_addr & MUSB_FADDR_VALUE_MASK);
        MUSB_EP(chidx)->rxtype = (urb->ep->ep_desc.bEndpointAddress & MUSB_RXTYPE_TEP_MASK) | speed | MUSB_RXTYPE_PROTO_BULK;
        MUSB_EP(chidx)->rxmaxp = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        MUSB_EP(chidx)->rxinterval = 0;
#else
        MUSB_HUBCTL(chidx)->rxfuncaddr = urb->hport->dev_addr;
        MUSB_EP(chidx)->rxtype = (urb->ep->ep_desc.bEndpointAddress & MUSB_RXTYPE_TEP_MASK) | speed | MUSB_RXTYPE_PROTO_BULK;
        MUSB_EP(chidx)->rxmaxp = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        MUSB_EP(chidx)->rxinterval = 0;
        MUSB_HUBCTL(chidx)->rxhubaddr = 0;
        MUSB_HUBCTL(chidx)->rxhubport = 0;
#endif
        MUSB_EP(chidx)->txcsrh &= ~MUSB_TXCSRH_MODE;
        musb_set_data_toggle(bus, chidx, urb->ep);
        MUSB_EP(chidx)->rxcsrl = MUSB_RXCSRL_REQPKT;

        MUSB_REGS->rxie |= MUSB_RXIE_EP(chidx);
    } else {
#ifdef CONFIG_USB_MUSB_WITHOUT_MULTIPOINT
        MUSB_REGS->faddr = (urb->hport->dev_addr & MUSB_FADDR_VALUE_MASK);
        MUSB_EP(chidx)->txtype = (urb->ep->ep_desc.bEndpointAddress & MUSB_TXTYPE_TEP_MASK) | speed | MUSB_TXTYPE_PROTO_BULK;
        MUSB_EP(chidx)->txmaxp = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        MUSB_EP(chidx)->txinterval = 0;
#else
        MUSB_HUBCTL(chidx)->txfuncaddr = urb->hport->dev_addr;
        MUSB_EP(chidx)->txtype = (urb->ep->ep_desc.bEndpointAddress & MUSB_TXTYPE_TEP_MASK) | speed | MUSB_TXTYPE_PROTO_BULK;
        MUSB_EP(chidx)->txmaxp = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        MUSB_EP(chidx)->txinterval = 0;
        MUSB_HUBCTL(chidx)->txhubaddr = 0;
        MUSB_HUBCTL(chidx)->txhubport = 0;
#endif

        if (buflen > USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) {
            buflen = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        }

        musb_write_packet(bus, chidx, buffer, buflen);
        MUSB_EP(chidx)->txcsrh |= MUSB_TXCSRH_MODE;
        musb_set_data_toggle(bus, chidx, urb->ep);
        MUSB_EP(chidx)->txcsrl = MUSB_TXCSRL_TXRDY;

        MUSB_REGS->txie |= MUSB_TXIE_EP(chidx);
    }
}

static void musb_intr_urb_init(struct usbh_bus *bus, uint8_t chidx, struct usbh_urb *urb, uint8_t *buffer, uint32_t buflen)
{
    uint8_t speed = MUSB_TXTYPE_SPEED_FULL;

    MUSB_REGS->epidx = chidx;

    if (urb->hport->speed == USB_SPEED_HIGH) {
        speed = MUSB_TXTYPE_SPEED_HIGH;
    } else if (urb->hport->speed == USB_SPEED_FULL) {
        speed = MUSB_TXTYPE_SPEED_FULL;
    } else if (urb->hport->speed == USB_SPEED_LOW) {
        speed = MUSB_TXTYPE_SPEED_LOW;
    }

    if (urb->ep->ep_desc.bEndpointAddress & 0x80) {
#ifdef CONFIG_USB_MUSB_WITHOUT_MULTIPOINT
        MUSB_REGS->faddr = (urb->hport->dev_addr & MUSB_FADDR_VALUE_MASK);
        MUSB_EP(chidx)->rxtype = (urb->ep->ep_desc.bEndpointAddress & MUSB_RXTYPE_TEP_MASK) | speed | MUSB_RXTYPE_PROTO_INT;
        MUSB_EP(chidx)->rxmaxp = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        MUSB_EP(chidx)->rxinterval = urb->ep->ep_desc.bInterval;
#else
        MUSB_HUBCTL(chidx)->rxfuncaddr = urb->hport->dev_addr;
        MUSB_EP(chidx)->rxtype = (urb->ep->ep_desc.bEndpointAddress & MUSB_RXTYPE_TEP_MASK) | speed | MUSB_RXTYPE_PROTO_INT;
        MUSB_EP(chidx)->rxmaxp = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        MUSB_EP(chidx)->rxinterval = urb->ep->ep_desc.bInterval;
        MUSB_HUBCTL(chidx)->rxhubaddr = 0;
        MUSB_HUBCTL(chidx)->rxhubport = 0;
#endif
        MUSB_EP(chidx)->txcsrh &= ~MUSB_TXCSRH_MODE;
        musb_set_data_toggle(bus, chidx, urb->ep);
        MUSB_EP(chidx)->rxcsrl = MUSB_RXCSRL_REQPKT;

        MUSB_REGS->rxie |= MUSB_RXIE_EP(chidx);
    } else {
#ifdef CONFIG_USB_MUSB_WITHOUT_MULTIPOINT
        MUSB_REGS->faddr = (urb->hport->dev_addr & MUSB_FADDR_VALUE_MASK);
        MUSB_EP(chidx)->txtype = (urb->ep->ep_desc.bEndpointAddress & MUSB_TXTYPE_TEP_MASK) | speed | MUSB_TXTYPE_PROTO_INT;
        MUSB_EP(chidx)->txmaxp = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        MUSB_EP(chidx)->txinterval = urb->ep->ep_desc.bInterval;
#else
        MUSB_HUBCTL(chidx)->txfuncaddr = urb->hport->dev_addr;
        MUSB_EP(chidx)->txtype = (urb->ep->ep_desc.bEndpointAddress & MUSB_TXTYPE_TEP_MASK) | speed | MUSB_TXTYPE_PROTO_INT;
        MUSB_EP(chidx)->txmaxp = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        MUSB_EP(chidx)->txinterval = urb->ep->ep_desc.bInterval;
        MUSB_HUBCTL(chidx)->txhubaddr = 0;
        MUSB_HUBCTL(chidx)->txhubport = 0;
#endif

        if (buflen > USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) {
            buflen = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
        }

        musb_write_packet(bus, chidx, buffer, buflen);
        MUSB_EP(chidx)->txcsrh |= MUSB_TXCSRH_MODE;
        musb_set_data_toggle(bus, chidx, urb->ep);
        MUSB_EP(chidx)->txcsrl = MUSB_TXCSRL_TXRDY;

        MUSB_REGS->txie |= MUSB_TXIE_EP(chidx);
    }
}

static int usbh_reset_port(struct usbh_bus *bus, const uint8_t port)
{
    g_musb_hcd[bus->hcd.hcd_id].port_pe = 0;

#ifdef CONFIG_USB_MUSB_SIFLI
    extern void musb_sifli_reset_port(struct usbh_bus * bus);
    musb_sifli_reset_port(bus);
#else
    MUSB_REGS->power |= MUSB_POWER_RESET;
    usb_osal_msleep(200);
    MUSB_REGS->power &= ~(MUSB_POWER_RESET);
    usb_osal_msleep(20);
#endif
    g_musb_hcd[bus->hcd.hcd_id].port_pe = 1;
    return 0;
}

static uint8_t usbh_get_port_speed(struct usbh_bus *bus, const uint8_t port)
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

static int musb_pipe_alloc(struct usbh_bus *bus)
{
    int chidx;
    uintptr_t flags;

    flags = usb_osal_enter_critical_section();
    for (chidx = 1; chidx < g_musb_hcd[bus->hcd.hcd_id].total_ep_num; chidx++) {
        if (!g_musb_hcd[bus->hcd.hcd_id].pipe_pool[chidx].inuse) {
            g_musb_hcd[bus->hcd.hcd_id].pipe_pool[chidx].inuse = true;
            usb_osal_leave_critical_section(flags);
            return chidx;
        }
    }
    usb_osal_leave_critical_section(flags);

    return -1;
}

#ifdef MUSB_SIFLI_EP_MAP
static int sifli_ep_map_take_slot(struct musb_hcd *hcd, uint8_t map_base, uint8_t ch_base, uint8_t ep_num)
{
    uint8_t slot_cnt = (map_base == 0U) ? MUSB_IN_SLOT_NUM : MUSB_OUT_SLOT_NUM;

    for (uint8_t i = 0; i < slot_cnt; i++) {
        uint8_t *slot = &hcd->sifli_ep_map[map_base + i];

        if (*slot == 0xFF) {
            *slot = ep_num;
            return ch_base + i;
        }
    }

    return -USB_ERR_RANGE;
}

static int sifli_ep_map_alloc(struct usbh_bus *bus, uint8_t ep_num, bool is_in)
{
    if (ep_num == 0U) {
        return ep_num;
    }

    struct musb_hcd *hcd = &g_musb_hcd[bus->hcd.hcd_id];
    uint8_t map_base = is_in ? 0 : MUSB_IN_SLOT_NUM;
    uint8_t ch_base = is_in ? 1 : (1 + MUSB_IN_SLOT_NUM);
    uint8_t slot_cnt = is_in ? MUSB_IN_SLOT_NUM : MUSB_OUT_SLOT_NUM;

    for (uint8_t i = 0; i < slot_cnt; i++) {
        if (hcd->sifli_ep_map[map_base + i] == ep_num) {
            return ch_base + i;
        }
    }

    return sifli_ep_map_take_slot(hcd, map_base, ch_base, ep_num);
}

static void sifli_ep_map_free(struct usbh_bus *bus, uint8_t chidx)
{
    if (chidx < 1 || chidx > MUSB_EP_SLOT_NUM) {
        return;
    }

    struct musb_hcd *hcd = &g_musb_hcd[bus->hcd.hcd_id];
    uint8_t idx = chidx - 1;

    hcd->sifli_ep_map[idx] = 0xFF;
}
#endif

static void musb_pipe_free(struct musb_pipe *pipe)
{
    uintptr_t flags;

    flags = usb_osal_enter_critical_section();
#ifdef MUSB_SIFLI_EP_MAP
    if (pipe->urb && pipe->urb->ep && pipe->urb->hport && pipe->urb->hport->bus &&
        (USB_GET_ENDPOINT_TYPE(pipe->urb->ep->ep_desc.bmAttributes) != USB_ENDPOINT_TYPE_CONTROL)) {
        sifli_ep_map_free(pipe->urb->hport->bus, pipe->chidx);
    }
#endif
    if (pipe->urb) {
        pipe->urb->hcpriv = NULL;
        pipe->urb = NULL;
    }

    pipe->inuse = false;
    usb_osal_leave_critical_section(flags);
}

static void musb_save_data_toggle(struct usbh_urb *urb, uint8_t chidx)
{
    struct usbh_bus *bus = urb->hport->bus;
    uint8_t ep_addr = urb->ep->ep_desc.bEndpointAddress;
    uint8_t ep_type = USB_GET_ENDPOINT_TYPE(urb->ep->ep_desc.bmAttributes);

    if (ep_type == USB_ENDPOINT_TYPE_BULK || ep_type == USB_ENDPOINT_TYPE_INTERRUPT) {
        /* Packets completed before an error or cancellation still advance the toggle. */
        if (ep_addr & 0x80) {
            urb->ep->data_toggle = (MUSB_EP(chidx)->rxcsrh & MUSB_RXCSRH_DT) != 0;
        } else {
            urb->ep->data_toggle = (MUSB_EP(chidx)->txcsrh & MUSB_TXCSRH_DT) != 0;
        }
    }
}

static void musb_urb_waitup(struct usbh_urb *urb)
{
    struct musb_pipe *pipe;

    pipe = (struct musb_pipe *)urb->hcpriv;
    if (!pipe) {
        return;
    }

    musb_save_data_toggle(urb, pipe->chidx);

    if (urb->timeout) {
        urb->timeout = 0;
        usb_osal_sem_give(pipe->waitsem);
        return;
    }

    musb_pipe_free(pipe);

    if (urb->complete) {
        if (urb->errorcode < 0) {
            urb->complete(urb->arg, urb->errorcode);
        } else {
            urb->complete(urb->arg, urb->actual_length);
        }
    }
}

extern void usb_hc_low_level_init(struct usbh_bus *bus);
extern void usb_hc_low_level_deinit(struct usbh_bus *bus);

int usb_hc_init(struct usbh_bus *bus)
{
    uint8_t regval;
    uint16_t offset = 0;
    uint8_t cfg_num;
    struct musb_fifo_cfg *cfg;

    usb_hc_low_level_init(bus);

    memset(&g_musb_hcd[bus->hcd.hcd_id], 0, sizeof(struct musb_hcd));
    g_musb_hcd[bus->hcd.hcd_id].total_ep_num = usb_get_musb_ep_num();

#ifdef MUSB_SIFLI_EP_MAP
    for (uint8_t i = 0; i < MUSB_EP_SLOT_NUM; i++) {
        g_musb_hcd[bus->hcd.hcd_id].sifli_ep_map[i] = 0xFF;
    }
#endif

    for (uint8_t i = 0; i < g_musb_hcd[bus->hcd.hcd_id].total_ep_num; i++) {
        g_musb_hcd[bus->hcd.hcd_id].pipe_pool[i].waitsem = usb_osal_sem_create(0);
        USB_ASSERT(g_musb_hcd[bus->hcd.hcd_id].pipe_pool[i].waitsem != NULL);
    }

    cfg_num = usbh_get_musb_fifo_cfg(&cfg);

    for (uint8_t i = 0; i < cfg_num; i++) {
        offset = usbh_musb_fifo_config(bus, &cfg[i], offset);
    }

    USB_ASSERT_MSG(offset <= usb_get_musb_ram_size(), "Your fifo config is overflow, please check");

    /* Enable USB interrupts */
    regval = MUSB_IE_RESET | MUSB_IE_CONN | MUSB_IE_DISCON |
             MUSB_IE_RESUME | MUSB_IE_SUSPEND |
             MUSB_IE_BABBLE | MUSB_IE_SESREQ | MUSB_IE_VBUSERR;

    MUSB_REGS->ie = regval;
    MUSB_REGS->txie = MUSB_TXIE_EP(0);
    MUSB_REGS->rxie = 0;

    MUSB_REGS->power |= MUSB_POWER_HSENAB;

    MUSB_REGS->devctl |= MUSB_DEVCTL_SESSION;

#ifdef CONFIG_USB_MUSB_SUNXI
    MUSB_REGS->epidx = 0;
    MUSB_EP(0)->csrl0 = MUSB_CSRL0_TXRDY;
#endif
    return 0;
}

int usb_hc_deinit(struct usbh_bus *bus)
{
    MUSB_REGS->ie = 0;
    MUSB_REGS->txie = 0;
    MUSB_REGS->rxie = 0;

    MUSB_REGS->power &= ~MUSB_POWER_HSENAB;
    MUSB_REGS->devctl &= ~MUSB_DEVCTL_SESSION;

    for (uint8_t i = 0; i < g_musb_hcd[bus->hcd.hcd_id].total_ep_num; i++) {
        usb_osal_sem_delete(g_musb_hcd[bus->hcd.hcd_id].pipe_pool[i].waitsem);
    }

    usb_hc_low_level_deinit(bus);
    return 0;
}

int usbh_roothub_control(struct usbh_bus *bus, struct usb_setup_packet *setup, uint8_t *buf)
{
    uint8_t nports;
    uint8_t port;
    uint32_t status;

    nports = CONFIG_USBHOST_MAX_RHPORTS;
    port = setup->wIndex;
    if ((setup->bmRequestType & USB_REQUEST_RECIPIENT_MASK) == USB_REQUEST_RECIPIENT_DEVICE) {
        switch (setup->bRequest) {
            case HUB_REQUEST_CLEAR_FEATURE:
                switch (setup->wValue) {
                    case HUB_FEATURE_HUB_C_LOCALPOWER:
                        break;
                    case HUB_FEATURE_HUB_C_OVERCURRENT:
                        break;
                    default:
                        return -USB_ERR_INVAL;
                }
                break;
            case HUB_REQUEST_SET_FEATURE:
                switch (setup->wValue) {
                    case HUB_FEATURE_HUB_C_LOCALPOWER:
                        break;
                    case HUB_FEATURE_HUB_C_OVERCURRENT:
                        break;
                    default:
                        return -USB_ERR_INVAL;
                }
                break;
            case HUB_REQUEST_GET_DESCRIPTOR:
                break;
            case HUB_REQUEST_GET_STATUS:
                memset(buf, 0, 4);
                break;
            default:
                break;
        }
    } else if ((setup->bmRequestType & USB_REQUEST_RECIPIENT_MASK) == USB_REQUEST_RECIPIENT_OTHER) {
        switch (setup->bRequest) {
            case HUB_REQUEST_CLEAR_FEATURE:
                if (!port || port > nports) {
                    return -USB_ERR_INVAL;
                }

                switch (setup->wValue) {
                    case HUB_PORT_FEATURE_ENABLE:
                        break;
                    case HUB_PORT_FEATURE_SUSPEND:
                    case HUB_PORT_FEATURE_C_SUSPEND:
                        break;
                    case HUB_PORT_FEATURE_POWER:
                        break;
                    case HUB_PORT_FEATURE_C_CONNECTION:
                        g_musb_hcd[bus->hcd.hcd_id].port_csc = 0;
                        break;
                    case HUB_PORT_FEATURE_C_ENABLE:
                        g_musb_hcd[bus->hcd.hcd_id].port_pec = 0;
                        break;
                    case HUB_PORT_FEATURE_C_OVER_CURREN:
                        break;
                    case HUB_PORT_FEATURE_C_RESET:
                        break;
                    default:
                        return -USB_ERR_INVAL;
                }
                break;
            case HUB_REQUEST_SET_FEATURE:
                if (!port || port > nports) {
                    return -USB_ERR_INVAL;
                }

                switch (setup->wValue) {
                    case HUB_PORT_FEATURE_SUSPEND:
                        break;
                    case HUB_PORT_FEATURE_POWER:
                        break;
                    case HUB_PORT_FEATURE_RESET:
                        usbh_reset_port(bus, port);
                        break;

                    default:
                        return -USB_ERR_INVAL;
                }
                break;
            case HUB_REQUEST_GET_STATUS:
                if (!port || port > nports) {
                    return -USB_ERR_INVAL;
                }

                status = 0;
                if (g_musb_hcd[bus->hcd.hcd_id].port_csc) {
                    status |= (1 << HUB_PORT_FEATURE_C_CONNECTION);
                }
                if (g_musb_hcd[bus->hcd.hcd_id].port_pec) {
                    status |= (1 << HUB_PORT_FEATURE_C_ENABLE);
                }

                if (g_musb_hcd[bus->hcd.hcd_id].port_pe) {
                    status |= (1 << HUB_PORT_FEATURE_CONNECTION);
                    status |= (1 << HUB_PORT_FEATURE_ENABLE);
                    if (usbh_get_port_speed(bus, port) == USB_SPEED_LOW) {
                        status |= (1 << HUB_PORT_FEATURE_LOWSPEED);
                    } else if (usbh_get_port_speed(bus, port) == USB_SPEED_HIGH) {
                        status |= (1 << HUB_PORT_FEATURE_HIGHSPEED);
                    }
                }

                status |= (1 << HUB_PORT_FEATURE_POWER);
                memcpy(buf, &status, 4);
                break;
            default:
                break;
        }
    }
    return 0;
}

int usbh_submit_urb(struct usbh_urb *urb)
{
    struct musb_pipe *pipe;
    struct usbh_bus *bus;
    int chidx;
    size_t flags;
    int ret = 0;
    uint32_t timeout;

    if (!urb || !urb->hport || !urb->ep || !urb->hport->bus) {
        return -USB_ERR_INVAL;
    }

    bus = urb->hport->bus;

    flags = usb_osal_enter_critical_section();
    if (!urb->hport->connected) {
        usb_osal_leave_critical_section(flags);
        return -USB_ERR_NOTCONN;
    }

    if (urb->hcpriv || urb->errorcode == -USB_ERR_BUSY) {
        usb_osal_leave_critical_section(flags);
        return -USB_ERR_BUSY;
    }

    if (USB_GET_ENDPOINT_TYPE(urb->ep->ep_desc.bmAttributes) == USB_ENDPOINT_TYPE_CONTROL) {
        chidx = 0;
    } else {
#ifdef MUSB_SIFLI_EP_MAP
        bool in = (urb->ep->ep_desc.bEndpointAddress & 0x80) ? true : false;
        uint8_t ep_num = (urb->ep->ep_desc.bEndpointAddress & 0x0f);

        chidx = sifli_ep_map_alloc(bus, ep_num, in);
        USB_LOG_DBG("sifli_ep_map_alloc: ep_num=%d, in=%d, chidx=%d\r\n", ep_num, in, chidx);
        if (chidx >= 0) {
            if (g_musb_hcd[bus->hcd.hcd_id].pipe_pool[chidx].inuse) {
                struct usbh_urb *owner = g_musb_hcd[bus->hcd.hcd_id].pipe_pool[chidx].urb;

                USB_LOG_ERR("MUSB busy req=0x%02x %s ch=%d owner=0x%02x %s\r\n",
                            urb->ep->ep_desc.bEndpointAddress,
                            in ? "IN" : "OUT",
                            chidx,
                            owner && owner->ep ? owner->ep->ep_desc.bEndpointAddress : 0,
                            owner && owner->ep && (owner->ep->ep_desc.bEndpointAddress & 0x80) ? "IN" : "OUT");
                chidx = -USB_ERR_BUSY;
            } else {
                g_musb_hcd[bus->hcd.hcd_id].pipe_pool[chidx].inuse = true;
            }
        } else {
            USB_LOG_ERR("MUSB map fail ep=0x%02x %s ret=%d\r\n",
                        urb->ep->ep_desc.bEndpointAddress,
                        in ? "IN" : "OUT",
                        chidx);
        }
        if (chidx < 0) {
            usb_osal_leave_critical_section(flags);
            return chidx;
        }
#else
        chidx = musb_pipe_alloc(bus);
        if (chidx == -1) {
            usb_osal_leave_critical_section(flags);
            return -USB_ERR_NOMEM;
        }

        MUSB_REGS->epidx = chidx;

        if (urb->ep->ep_desc.bEndpointAddress & 0x80) {
            if ((8 << MUSB_REGS->rxfifosz) < USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) {
                pipe = &g_musb_hcd[bus->hcd.hcd_id].pipe_pool[chidx];
                musb_pipe_free(pipe);
                usb_osal_leave_critical_section(flags);
                USB_LOG_ERR("Ep %02x fifo is overflow\r\n", urb->ep->ep_desc.bEndpointAddress);
                return -USB_ERR_RANGE;
            }
        } else {
            if ((8 << MUSB_REGS->txfifosz) < USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) {
                pipe = &g_musb_hcd[bus->hcd.hcd_id].pipe_pool[chidx];
                musb_pipe_free(pipe);
                usb_osal_leave_critical_section(flags);
                USB_LOG_ERR("Ep %02x fifo is overflow\r\n", urb->ep->ep_desc.bEndpointAddress);
                return -USB_ERR_RANGE;
            }
        }
#endif
    }

    pipe = &g_musb_hcd[bus->hcd.hcd_id].pipe_pool[chidx];
    pipe->chidx = chidx;
    pipe->urb = urb;
    pipe->is_timeout = false;

    urb->hcpriv = pipe;
    urb->errorcode = -USB_ERR_BUSY;
    urb->actual_length = 0;

    timeout = urb->timeout;

    switch (USB_GET_ENDPOINT_TYPE(urb->ep->ep_desc.bmAttributes)) {
        case USB_ENDPOINT_TYPE_CONTROL:
            pipe->ep0_state = USB_EP0_STATE_SETUP;
            musb_control_urb_init(bus, 0, urb, urb->setup, urb->transfer_buffer, urb->transfer_buffer_length);
            break;
        case USB_ENDPOINT_TYPE_BULK:
            musb_bulk_urb_init(bus, chidx, urb, urb->transfer_buffer, urb->transfer_buffer_length);
            break;
        case USB_ENDPOINT_TYPE_INTERRUPT:
            musb_intr_urb_init(bus, chidx, urb, urb->transfer_buffer, urb->transfer_buffer_length);
            break;
        case USB_ENDPOINT_TYPE_ISOCHRONOUS:
            USB_ASSERT_MSG(0, "Do not support iso transfer");
            break;
        default:
            break;
    }

    usb_osal_leave_critical_section(flags);

    if (timeout > 0) {
        ret = usb_osal_sem_take(pipe->waitsem, timeout);
        if (ret < 0) {
            goto errout_timeout;
        }
        ret = urb->errorcode;
        musb_pipe_free(pipe);
    }
    return ret;
errout_timeout:
    pipe->is_timeout = true;
    usbh_kill_urb(urb);
    return ret;
}

int usbh_kill_urb(struct usbh_urb *urb)
{
    struct musb_pipe *pipe;
    struct usbh_bus *bus;
    size_t flags;

    if (!urb || !urb->hport || !urb->ep || !urb->hport->bus) {
        return -USB_ERR_INVAL;
    }

    bus = urb->hport->bus;

    flags = usb_osal_enter_critical_section();
    pipe = (struct musb_pipe *)urb->hcpriv;
    if (!pipe) {
        usb_osal_leave_critical_section(flags);
        return -USB_ERR_INVAL;
    }

    /* URB is not completed yet */
    if (urb->errorcode == -USB_ERR_BUSY) {
        MUSB_REGS->epidx = pipe->chidx;

        if (urb->ep->ep_desc.bEndpointAddress & 0x80) {
            MUSB_REGS->rxie &= ~MUSB_RXIE_EP(pipe->chidx);
            MUSB_REGS->rxis = MUSB_RXIS_EP(pipe->chidx);
        } else {
            MUSB_REGS->txie &= ~MUSB_TXIE_EP(pipe->chidx);
            MUSB_REGS->txis = MUSB_TXIS_EP(pipe->chidx);
        }

        musb_fifo_flush(bus, pipe->chidx | (urb->ep->ep_desc.bEndpointAddress & 0x80));
        urb->errorcode = -USB_ERR_SHUTDOWN;
        if (pipe->is_timeout) {
            musb_save_data_toggle(urb, pipe->chidx);
        } else {
            musb_urb_waitup(urb);
        }
    }

    /* URB is timed out */
    if (pipe->is_timeout) {
        urb->timeout = 0;
        usb_osal_sem_reset(pipe->waitsem);
        musb_pipe_free(pipe);
    }
    usb_osal_leave_critical_section(flags);
    return 0;
}

void handle_ep0(struct usbh_bus *bus)
{
    uint8_t ep_idx = 0;
    uint8_t ep0_status;
    struct musb_pipe *pipe;
    struct usbh_urb *urb;
    uint32_t size;

    pipe = (struct musb_pipe *)&g_musb_hcd[bus->hcd.hcd_id].pipe_pool[0];
    urb = pipe->urb;
    if (!urb || urb->errorcode != -USB_ERR_BUSY) {
        MUSB_REGS->txie &= ~MUSB_TXIE_EP(0);
        return;
    }

    MUSB_REGS->epidx = 0;
    ep0_status = MUSB_EP(ep_idx)->csrl0;
    if (ep0_status & MUSB_CSRL0_STALLED) {
        MUSB_EP(ep_idx)->csrl0 &= ~MUSB_CSRL0_STALLED;
        pipe->ep0_state = USB_EP0_STATE_SETUP;
        urb->errorcode = -USB_ERR_STALL;
        musb_urb_waitup(urb);
        return;
    }
    if (ep0_status & MUSB_CSRL0_ERROR) {
        MUSB_EP(ep_idx)->csrl0 &= ~MUSB_CSRL0_ERROR;
        musb_fifo_flush(bus, 0);
        pipe->ep0_state = USB_EP0_STATE_SETUP;
        urb->errorcode = -USB_ERR_IO;
        musb_urb_waitup(urb);
        return;
    }

    switch (pipe->ep0_state) {
        case USB_EP0_STATE_SETUP:
            urb->actual_length += 8;
            if (urb->transfer_buffer_length) {
                if (urb->setup->bmRequestType & 0x80) {
                    pipe->ep0_state = USB_EP0_STATE_IN_DATA;
                    MUSB_EP(ep_idx)->csrl0 = MUSB_CSRL0_REQPKT;
                } else {
                    pipe->ep0_state = USB_EP0_STATE_OUT_DATA;
                    size = urb->transfer_buffer_length;
                    if (size > USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) {
                        size = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
                    }

                    musb_write_packet(bus, 0, urb->transfer_buffer, size);
                    MUSB_EP(ep_idx)->csrl0 = MUSB_CSRL0_TXRDY;

                    urb->transfer_buffer += size;
                    urb->transfer_buffer_length -= size;
                    urb->actual_length += size;
                }
            } else {
                pipe->ep0_state = USB_EP0_STATE_IN_STATUS;
                MUSB_EP(ep_idx)->csrl0 = (MUSB_CSRL0_REQPKT | MUSB_CSRL0_STATUS);
            }
            break;
        case USB_EP0_STATE_IN_DATA:
            if (ep0_status & MUSB_CSRL0_RXRDY) {
                size = MUSB_EP(ep_idx)->count0;
                musb_read_packet(bus, 0, urb->transfer_buffer, size);
                MUSB_EP(ep_idx)->csrl0 &= ~MUSB_CSRL0_RXRDY;
                urb->transfer_buffer += size;
                urb->transfer_buffer_length -= size;
                urb->actual_length += size;

                if ((size < USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) || (urb->transfer_buffer_length == 0)) {
                    pipe->ep0_state = USB_EP0_STATE_OUT_STATUS;
                    MUSB_EP(ep_idx)->csrl0 = (MUSB_CSRL0_TXRDY | MUSB_CSRL0_STATUS);
                } else {
                    MUSB_EP(ep_idx)->csrl0 = MUSB_CSRL0_REQPKT;
                }
            }
            break;
        case USB_EP0_STATE_OUT_DATA:
            if (urb->transfer_buffer_length > 0) {
                size = urb->transfer_buffer_length;
                if (size > USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) {
                    size = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
                }

                musb_write_packet(bus, 0, urb->transfer_buffer, size);
                MUSB_EP(ep_idx)->csrl0 = MUSB_CSRL0_TXRDY;

                urb->transfer_buffer += size;
                urb->transfer_buffer_length -= size;
                urb->actual_length += size;
            } else {
                pipe->ep0_state = USB_EP0_STATE_IN_STATUS;
                MUSB_EP(ep_idx)->csrl0 = (MUSB_CSRL0_REQPKT | MUSB_CSRL0_STATUS);
            }
            break;
        case USB_EP0_STATE_OUT_STATUS:
            urb->errorcode = 0;
            musb_urb_waitup(urb);
            break;
        case USB_EP0_STATE_IN_STATUS:
            if (ep0_status & (MUSB_CSRL0_RXRDY | MUSB_CSRL0_STATUS)) {
                MUSB_EP(ep_idx)->csrl0 &= ~(MUSB_CSRL0_RXRDY | MUSB_CSRL0_STATUS);
                urb->errorcode = 0;
                musb_urb_waitup(urb);
            }
            break;
    }
}

void USBH_IRQHandler(uint8_t busid)
{
    uint32_t is;
    uint32_t txis;
    uint32_t rxis;
    uint8_t ep_csrl_status;
    struct musb_pipe *pipe;
    struct usbh_urb *urb;
    uint8_t ep_idx;
    struct usbh_bus *bus;
    uint32_t size;

    bus = &g_usbhost_bus[busid];

#if 0
    if (!(MUSB_REGS->devctl & MUSB_DEVCTL_HOST)) {
        return;
    }
#endif

    is = MUSB_REGS->is;
    txis = MUSB_REGS->txis;
    rxis = MUSB_REGS->rxis;

    MUSB_REGS->is = is;

    if (is & MUSB_IS_CONN) {
        g_musb_hcd[bus->hcd.hcd_id].port_csc = 1;
        g_musb_hcd[bus->hcd.hcd_id].port_pec = 1;
        g_musb_hcd[bus->hcd.hcd_id].port_pe = 1;
        bus->hcd.roothub.int_buffer[0] = (1 << 1);
        usbh_hub_thread_wakeup(&bus->hcd.roothub);
    }

    if (is & MUSB_IS_DISCON) {
        g_musb_hcd[bus->hcd.hcd_id].port_csc = 1;
        g_musb_hcd[bus->hcd.hcd_id].port_pec = 1;
        g_musb_hcd[bus->hcd.hcd_id].port_pe = 0;
        bus->hcd.roothub.int_buffer[0] = (1 << 1);
        usbh_hub_thread_wakeup(&bus->hcd.roothub);
    }

    if (is & MUSB_IS_SOF) {
    }

    if (is & MUSB_IS_RESUME) {
    }

    if (is & MUSB_IS_SUSPEND) {
    }

    if (is & MUSB_IS_VBUSERR) {
    }

    if (is & MUSB_IS_SESREQ) {
    }

    if (is & MUSB_IS_BABBLE) {
    }

    txis &= MUSB_REGS->txie;
    /* Handle EP0 interrupt */
    if (txis & MUSB_TXIS_EP(0)) {
        txis &= ~MUSB_TXIS_EP(0);
        MUSB_REGS->txis = MUSB_TXIS_EP(0);
        handle_ep0(bus);
    }

    for (ep_idx = 1; ep_idx < g_musb_hcd[bus->hcd.hcd_id].total_ep_num; ep_idx++) {
        if (txis & MUSB_TXIS_EP(ep_idx)) {
            MUSB_REGS->txis = MUSB_TXIS_EP(ep_idx);

            pipe = &g_musb_hcd[bus->hcd.hcd_id].pipe_pool[ep_idx];
            urb = pipe->urb;
            if (!urb || urb->errorcode != -USB_ERR_BUSY) {
                MUSB_REGS->txie &= ~MUSB_TXIE_EP(ep_idx);
                continue;
            }
            MUSB_REGS->epidx = ep_idx;

            ep_csrl_status = MUSB_EP(ep_idx)->txcsrl;
            if (ep_csrl_status & (MUSB_TXCSRL_ERROR | MUSB_TXCSRL_NAKTO | MUSB_TXCSRL_STALLED)) {
                musb_fifo_flush(bus, ep_idx);
            }

            if (ep_csrl_status & MUSB_TXCSRL_ERROR) {
                MUSB_EP(ep_idx)->txcsrl &= ~MUSB_TXCSRL_ERROR;
                urb->errorcode = -USB_ERR_IO;
                musb_urb_waitup(urb);
            } else if (ep_csrl_status & MUSB_TXCSRL_NAKTO) {
                MUSB_EP(ep_idx)->txcsrl &= ~MUSB_TXCSRL_NAKTO;
                urb->errorcode = -USB_ERR_NAK;
                musb_urb_waitup(urb);
            } else if (ep_csrl_status & MUSB_TXCSRL_STALLED) {
                MUSB_EP(ep_idx)->txcsrl &= ~MUSB_TXCSRL_STALLED;
                urb->errorcode = -USB_ERR_STALL;
                musb_urb_waitup(urb);
            } else {
                if (USB_GET_ENDPOINT_TYPE(urb->ep->ep_desc.bmAttributes) != USB_ENDPOINT_TYPE_ISOCHRONOUS) {
                    uint32_t size = urb->transfer_buffer_length;

                    if (size > USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) {
                        size = USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize);
                    }

                    urb->transfer_buffer += size;
                    urb->transfer_buffer_length -= size;
                    urb->actual_length += size;

                    if (urb->transfer_buffer_length == 0) {
                        urb->errorcode = 0;
                        musb_urb_waitup(urb);
                    } else {
                        musb_write_packet(bus, ep_idx, urb->transfer_buffer, MIN(urb->transfer_buffer_length, USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)));
                        MUSB_EP(ep_idx)->txcsrl = MUSB_TXCSRL_TXRDY;
                    }
                }
            }
        }
    }

    rxis &= MUSB_REGS->rxie;
    for (ep_idx = 1; ep_idx < g_musb_hcd[bus->hcd.hcd_id].total_ep_num; ep_idx++) {
        if (rxis & MUSB_RXIS_EP(ep_idx)) {
            MUSB_REGS->rxis = MUSB_RXIS_EP(ep_idx); // clear isr flag

            pipe = &g_musb_hcd[bus->hcd.hcd_id].pipe_pool[ep_idx];
            urb = pipe->urb;
            if (!urb || urb->errorcode != -USB_ERR_BUSY) {
                MUSB_REGS->rxie &= ~MUSB_RXIE_EP(ep_idx);
                continue;
            }
            MUSB_REGS->epidx = ep_idx;

            ep_csrl_status = MUSB_EP(ep_idx)->rxcsrl;
            if (ep_csrl_status & (MUSB_RXCSRL_ERROR | MUSB_RXCSRL_NAKTO | MUSB_RXCSRL_STALLED)) {
                musb_fifo_flush(bus, ep_idx | 0x80);
            }

            if (ep_csrl_status & MUSB_RXCSRL_ERROR) {
                MUSB_EP(ep_idx)->rxcsrl &= ~MUSB_RXCSRL_ERROR;
                urb->errorcode = -USB_ERR_IO;
                musb_urb_waitup(urb);
            } else if (ep_csrl_status & MUSB_RXCSRL_NAKTO) {
                MUSB_EP(ep_idx)->rxcsrl &= ~MUSB_RXCSRL_NAKTO;
                urb->errorcode = -USB_ERR_NAK;
                musb_urb_waitup(urb);
            } else if (ep_csrl_status & MUSB_RXCSRL_STALLED) {
                MUSB_EP(ep_idx)->rxcsrl &= ~MUSB_RXCSRL_STALLED;
                urb->errorcode = -USB_ERR_STALL;
                musb_urb_waitup(urb);
            } else if (ep_csrl_status & MUSB_RXCSRL_RXRDY) {
                if (USB_GET_ENDPOINT_TYPE(urb->ep->ep_desc.bmAttributes) != USB_ENDPOINT_TYPE_ISOCHRONOUS) {
                    size = MUSB_EP(ep_idx)->rxcount;

                    musb_read_packet(bus, ep_idx, urb->transfer_buffer, size);

                    MUSB_EP(ep_idx)->rxcsrl &= ~MUSB_RXCSRL_RXRDY;

                    urb->transfer_buffer += size;
                    urb->transfer_buffer_length -= size;
                    urb->actual_length += size;

                    if ((size < USB_GET_MAXPACKETSIZE(urb->ep->ep_desc.wMaxPacketSize)) || (urb->transfer_buffer_length == 0)) {
                        urb->errorcode = 0;
                        musb_urb_waitup(urb);
                    } else {
                        MUSB_EP(ep_idx)->rxcsrl = MUSB_RXCSRL_REQPKT;
                    }
                }
            }
        }
    }
}
