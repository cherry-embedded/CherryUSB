/*
 * Copyright (c) 2026, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usb_config.h"

#include "usb_phy.h"
#include "hal_clk.h"
#include "hal_reset.h"

#include "usbd_core.h"
#include "usb_musb_reg.h"

#ifndef CONFIG_USB_MUSB_SUNXI
#error "Sunxi requires CONFIG_USB_MUSB_SUNXI for the MUSB register layout"
#endif

#ifndef CONFIG_USB_DCACHE_ENABLE
#error "Sunxi requires CONFIG_USB_DCACHE_ENABLE for cache maintenance because sunxi chips have no nocache setting"
#endif

#ifndef CONFIG_ARCH_SUN8IW18P1
#include "usb_hc_ehci.h"

#if CONFIG_USB_EHCI_HCCR_OFFSET != 0 || defined(CONFIG_USB_EHCI_HCOR_RESERVED_DISABLE) || !defined(CONFIG_USB_EHCI_CONFIGFLAG)
#error "Sunxi requires EHCI at offset zero with reserved registers and CONFIGFLAG"
#endif

#ifndef CONFIG_USB_EHCI_DESC_DCACHE_ENABLE
#error "Sunxi requires CONFIG_USB_EHCI_DESC_DCACHE_ENABLE for cache maintenance"
#endif

#endif

#ifdef CONFIG_USB_EHCI_WITH_OHCI
#include "usb_hc_ohci.h"
#if defined(CONFIG_ARCH_SUN8IW18P1) || defined(CONFIG_ARCH_SUN8IW19)
#error "No OHCI controller in the SDK platform table"
#endif
#if CONFIG_USB_OHCI_HCOR_OFFSET != 0x400
#error "Sunxi OHCI must be at HCI + 0x400"
#endif
#endif

static struct musb_fifo_cfg g_sunxi_musb_fifo[] = {
    { .ep_num = 0, .style = FIFO_TXRX, .maxpacket = 64 },
    { .ep_num = 1, .style = FIFO_TX, .maxpacket = 1024 },
    { .ep_num = 1, .style = FIFO_RX, .maxpacket = 1024 },
    { .ep_num = 2, .style = FIFO_TX, .maxpacket = 512 },
    { .ep_num = 2, .style = FIFO_RX, .maxpacket = 512 },
    { .ep_num = 3, .style = FIFO_TX, .maxpacket = 512 },
    { .ep_num = 3, .style = FIFO_RX, .maxpacket = 512 },
    { .ep_num = 4, .style = FIFO_TX, .maxpacket = 512 },
    { .ep_num = 4, .style = FIFO_RX, .maxpacket = 512 },
};

uint8_t usbd_get_musb_fifo_cfg(struct musb_fifo_cfg **cfg)
{
    *cfg = g_sunxi_musb_fifo;
    return ARRAY_SIZE(g_sunxi_musb_fifo);
}

/* SDK IRQ numbers include the interrupt controller's architecture offset. */
#if defined(CONFIG_ARCH_SUN20IW2)
#define SUNXI_OTG_BASE 0x40b42000U
#if defined(CONFIG_ARCH_ARM) || defined(__arm__)
#define SUNXI_OTG_IRQ 65
#else
#define SUNXI_OTG_IRQ 81
#endif
#define SUNXI_OTG_CLK  CLK_BUS_OTG
#define SUNXI_OTG_RST  RST_USB_OTG
#define SUNXI_PHY0_RST RST_USB_PHY
#elif defined(CONFIG_ARCH_SUN8IW18P1) || defined(CONFIG_ARCH_SUN8IW19)
#define SUNXI_OTG_BASE 0x05100000U
#ifdef CONFIG_ARCH_SUN8IW18P1
#define SUNXI_OTG_IRQ 69
#else
#define SUNXI_OTG_IRQ 96
#endif
#define SUNXI_OTG_CLK HAL_CLK_PERIPH_USBOTG
#else
#define SUNXI_OTG_BASE 0x04100000U
#if defined(CONFIG_ARCH_SUN252IW2)
#define SUNXI_OTG_IRQ  29
#define SUNXI_OTG_CLK  CLK_BUS_USBOTG0
#define SUNXI_OTG_RST  RST_USB_OTG0
#define SUNXI_PHY0_RST RST_USB_PHY0_RSTN
#else
#if defined(CONFIG_ARCH_RISCV) || defined(__riscv)
#define SUNXI_OTG_IRQ 45
#else
#define SUNXI_OTG_IRQ 61
#endif
#if defined(CONFIG_ARCH_SUN251IW1)
#define SUNXI_OTG_CLK  CLK_APP_BUS_USBOTG0
#define SUNXI_OTG_RST  RST_APP_USB_OTG0
#define SUNXI_PHY0_RST RST_APP_USB_PHY0_RSTN
#elif defined(CONFIG_ARCH_SUN8IW20) || defined(CONFIG_ARCH_SUN20IW1)
#define SUNXI_OTG_CLK  CLK_BUS_OTG
#define SUNXI_OTG_RST  RST_BUS_OTG
#define SUNXI_PHY0_RST RST_USB_PHY0
#endif
#endif
#endif

#define SUNXI_OTG_PHY ((struct sunxi_phy_regs *)(SUNXI_OTG_BASE + 0x400U))

#ifndef CONFIG_ARCH_SUN8IW18P1
struct sunxi_hci {
    uintptr_t base;
    int irq;
    uint32_t ehci_clk;
#ifndef CONFIG_ARCH_SUN8IW19
    uint32_t ehci_rst;
    uint32_t phy_rst;
    uint32_t ohci_bus;
    uint32_t ohci_clk;
    uint32_t ohci_rst;
#endif
};

static const struct sunxi_hci g_sunxi_hci[] = {
#if defined(CONFIG_ARCH_SUN8IW19)
    { 0x05101000U, 97, HAL_CLK_PERIPH_USBOHCI0 },
#elif defined(CONFIG_ARCH_SUN20IW2)
    { 0x40b43000U, SUNXI_OTG_IRQ - 2, CLK_BUS_EHCI0, RST_USB_EHCI, RST_USB_PHY, CLK_BUS_OHCI0, CLK_USB_PLL, RST_USB_OHCI },
#elif defined(CONFIG_ARCH_SUN252IW2)
    { 0x04101000U, 30, CLK_BUS_USBEHCI0, RST_USB_EHCI0, RST_USB_PHY0_RSTN, CLK_BUS_USB, CLK_BUS_USBOHCI0, RST_USB_OHCI0 },
#elif defined(CONFIG_ARCH_SUN251IW1)
    { 0x04101000U, SUNXI_OTG_IRQ + 1, CLK_APP_BUS_USBEHCI0, RST_APP_USB_EHCI0, RST_APP_USB_PHY0_RSTN, CLK_APP_BUS_USB0, CLK_APP_BUS_USBOHCI0, RST_APP_USB_OHCI0 },
    { 0x04200000U, SUNXI_OTG_IRQ + 4, CLK_APP_BUS_USBEHCI1, RST_APP_USB_EHCI1, RST_APP_USB_PHY1_RSTN, CLK_APP_BUS_USB1, CLK_APP_BUS_USBOHCI1, RST_APP_USB_OHCI1 },
#else
    { 0x04101000U, SUNXI_OTG_IRQ + 1, CLK_BUS_EHCI0, RST_BUS_EHCI0, RST_USB_PHY0, CLK_BUS_OHCI0, CLK_USB_OHCI0, RST_BUS_OHCI0 },
    { 0x04200000U, SUNXI_OTG_IRQ + 4, CLK_BUS_EHCI1, RST_BUS_EHCI1, RST_USB_PHY1, CLK_BUS_OHCI1, CLK_USB_OHCI1, RST_BUS_OHCI1 },
#endif
};
#endif

static void sunxi_clock(uint32_t id, bool enable)
{
    hal_clk_t clk = hal_clock_get(HAL_SUNXI_CCU, id);
    USB_ASSERT(clk);
    int ret = enable ? hal_clock_enable(clk) : hal_clock_disable(clk);
    hal_clock_put(clk);
    USB_ASSERT(ret == 0);
}

#ifdef SUNXI_PHY0_RST
static void sunxi_reset(uint32_t id, bool release)
{
    struct reset_control *rst = hal_reset_control_get(HAL_SUNXI_RESET, id);
    USB_ASSERT(rst);
    int ret = release ? hal_reset_control_deassert(rst) : hal_reset_control_assert(rst);
    hal_reset_control_put(rst);
    USB_ASSERT(ret == 0);
}
#endif

static void sunxi_otg_clock(bool enable)
{
#ifndef SUNXI_PHY0_RST
    sunxi_clock(HAL_CLK_PERIPH_USB0, enable);
#else
    sunxi_reset(SUNXI_OTG_RST, enable);
#endif
    sunxi_clock(SUNXI_OTG_CLK, enable);
}

#if defined(PKG_CHERRYUSB_HOST) || defined(PKG_CHERRYUSB_DEVICE)
#include <rtthread.h>
#include <rthw.h>
#include "interrupt.h"
#define SUNXI_IRQ_HANDLER(name, handler)    \
    static void name(int vector, void *arg) \
    {                                       \
        (void)vector;                       \
        rt_interrupt_enter();               \
        handler((uint8_t)(uintptr_t)arg);   \
        rt_interrupt_leave();               \
    }

static void sunxi_irq_init(int irq, rt_isr_handler_t handler, uint8_t busid)
{
    rt_hw_interrupt_install(irq, handler, (void *)(uintptr_t)busid, RT_NULL);
    rt_hw_interrupt_set_priority(irq, 11 << 4);
    rt_hw_interrupt_umask(irq);
}

static void sunxi_irq_deinit(int irq)
{
    rt_hw_interrupt_mask(irq);
}
#else
#include "hal_interrupt.h"
#ifdef CONFIG_USB_DCACHE_ENABLE
#include "hal_cache.h"
#endif
#define SUNXI_IRQ_HANDLER(name, handler)   \
    static hal_irqreturn_t name(void *arg) \
    {                                      \
        handler((uint8_t)(uintptr_t)arg);  \
        return HAL_IRQ_OK;                 \
    }

static void sunxi_irq_init(int irq, hal_irq_handler_t handler, uint8_t busid)
{
    int ret = hal_request_irq(irq, handler, "usb", (void *)(uintptr_t)busid);
    USB_ASSERT(ret >= 0);
    ret = hal_enable_irq(irq);
    USB_ASSERT(ret >= 0);
}

static void sunxi_irq_deinit(int irq)
{
    hal_disable_irq(irq);
    hal_free_irq(irq);
}
#endif

#if defined(PKG_CHERRYUSB_DEVICE) || defined(PKG_CHERRYUSB_HOST)
void usbd_musb_delay_ms(uint8_t ms)
{
    rt_thread_mdelay(ms);
}
#else
#include "hal_time.h"
void usbd_musb_delay_ms(uint8_t ms)
{
    hal_mdelay(ms);
}
#endif

SUNXI_IRQ_HANDLER(sunxi_dc_irq_handler, USBD_IRQHandler)

#ifdef CONFIG_ARCH_SUN252IW2
#define SUNXI_RAMMAP          (*(volatile uint32_t *)0x03000004U)
#define SUNXI_RAMMAP_USB_MASK ((1U << 27) | (1U << 25))
static uint32_t g_sunxi_rammap;
#endif

void usb_dc_low_level_init(uint8_t busid)
{
    USB_ASSERT(busid == 0 && g_usbdev_bus[busid].reg_base == SUNXI_OTG_BASE);
#ifdef SUNXI_PHY0_RST
    sunxi_reset(SUNXI_PHY0_RST, true);
#endif
    sunxi_otg_clock(true);
    struct musb_regs *regs = (struct musb_regs *)SUNXI_OTG_BASE;
    regs->vend0 |= 1U; /* CPU access to the FIFO */
    sunxi_usb_phy_init(SUNXI_OTG_PHY, 0, true);
#ifdef CONFIG_ARCH_SUN252IW2
    /* Assign the shared SRAM banks to USB. */
    g_sunxi_rammap = SUNXI_RAMMAP & SUNXI_RAMMAP_USB_MASK;
    SUNXI_RAMMAP &= ~SUNXI_RAMMAP_USB_MASK;
#endif
    sunxi_irq_init(SUNXI_OTG_IRQ, sunxi_dc_irq_handler, busid);
}

void usb_dc_low_level_deinit(uint8_t busid)
{
    (void)busid;
    sunxi_irq_deinit(SUNXI_OTG_IRQ);
    sunxi_usb_phy_deinit(SUNXI_OTG_PHY, true);
    sunxi_otg_clock(false);
#ifdef SUNXI_PHY0_RST
    sunxi_reset(SUNXI_PHY0_RST, false);
#endif
#ifdef CONFIG_ARCH_SUN252IW2
    SUNXI_RAMMAP = (SUNXI_RAMMAP & ~SUNXI_RAMMAP_USB_MASK) | g_sunxi_rammap;
#endif
}

#ifndef CONFIG_ARCH_SUN8IW18P1
SUNXI_IRQ_HANDLER(sunxi_ehci_irq_handler, USBH_IRQHandler)
#ifdef CONFIG_USB_EHCI_WITH_OHCI
SUNXI_IRQ_HANDLER(sunxi_ohci_irq_handler, OHCI_IRQHandler)
#endif

static uint8_t sunxi_hci_port(struct usbh_bus *bus)
{
    for (uint8_t i = 0; i < ARRAY_SIZE(g_sunxi_hci); i++) {
        if (bus->hcd.reg_base == g_sunxi_hci[i].base) {
            return i;
        }
    }
    USB_ASSERT_MSG(false, "Invalid Sunxi HCI base");
    return 0;
}

static void sunxi_hci_clock(const struct sunxi_hci *hci, bool enable)
{
#ifdef SUNXI_PHY0_RST
    sunxi_reset(hci->phy_rst, enable);
    sunxi_reset(hci->ehci_rst, enable);
#ifdef CONFIG_USB_EHCI_WITH_OHCI
    sunxi_reset(hci->ohci_rst, enable);
    sunxi_clock(hci->ohci_bus, enable);
    sunxi_clock(hci->ohci_clk, enable);
#endif
#endif
    sunxi_clock(hci->ehci_clk, enable);
}

void usb_hc_low_level_init(struct usbh_bus *bus)
{
    uint8_t port = sunxi_hci_port(bus);
    const struct sunxi_hci *hci = &g_sunxi_hci[port];

    if (port == 0) {
        sunxi_otg_clock(true);
    }
    sunxi_hci_clock(hci, true);
    if (port == 0) {
        SUNXI_OTG_PHY->sel &= ~SUNXI_SEL_OTG;
    }
    sunxi_usb_phy_init((struct sunxi_phy_regs *)(hci->base + 0x800U), port, false);
    sunxi_irq_init(hci->irq, sunxi_ehci_irq_handler, bus->busid);
#ifdef CONFIG_USB_EHCI_WITH_OHCI
    sunxi_irq_init(hci->irq + 1, sunxi_ohci_irq_handler, bus->busid);
#endif
}

void usb_hc_low_level_deinit(struct usbh_bus *bus)
{
    uint8_t port = sunxi_hci_port(bus);
    const struct sunxi_hci *hci = &g_sunxi_hci[port];

#ifdef CONFIG_USB_EHCI_WITH_OHCI
    sunxi_irq_deinit(hci->irq + 1);
#endif
    sunxi_irq_deinit(hci->irq);
    sunxi_usb_phy_deinit((struct sunxi_phy_regs *)(hci->base + 0x800U), false);
    sunxi_hci_clock(hci, false);
    if (port == 0) {
        sunxi_otg_clock(false);
    }
}

uint8_t usbh_get_port_speed(struct usbh_bus *bus, const uint8_t port)
{
    uint32_t status = EHCI_HCOR->portsc[port - 1];
    if ((status & EHCI_PORTSC_LSTATUS_MASK) == EHCI_PORTSC_LSTATUS_KSTATE) {
        return USB_SPEED_LOW;
    }
    return (status & EHCI_PORTSC_PE) ? USB_SPEED_HIGH : USB_SPEED_FULL;
}
#endif

void usb_dcache_clean(uintptr_t addr, size_t size)
{
    hal_dcache_clean(addr, size);
}

void usb_dcache_invalidate(uintptr_t addr, size_t size)
{
    hal_dcache_invalidate(addr, size);
}

void usb_dcache_flush(uintptr_t addr, size_t size)
{
    hal_dcache_clean_invalidate(addr, size);
}
