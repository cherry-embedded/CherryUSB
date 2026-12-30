/*
 * Copyright (c) 2026, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usb_config.h"
#include "usb_phy.h"

#if defined(CONFIG_ARCH_SUN8IW20) || defined(CONFIG_ARCH_SUN20IW1) || defined(CONFIG_ARCH_SUN251IW1) || defined(CONFIG_ARCH_SUN20IW2)
/* The VC bus latches one bit per rising edge, least significant bit first. */
static void sunxi_phy_write(struct sunxi_phy_regs *phy, uint8_t addr, uint32_t data, uint8_t bits)
{
    phy->vc |= SUNXI_VC_ENABLE;
    for (uint8_t i = 0; i < bits; i++) {
        phy->vc &= ~SUNXI_VC_CLK;
        phy->ctrl = (phy->ctrl & ~SUNXI_CTRL_VC_ADDR_MASK) | ((uint32_t)(addr + i) << SUNXI_CTRL_VC_ADDR_SHIFT);
        phy->vc = (phy->vc & ~SUNXI_VC_DATA) | ((data & 1U) ? SUNXI_VC_DATA : 0U);
        phy->vc |= SUNXI_VC_CLK;
        data >>= 1;
    }
    phy->vc &= ~SUNXI_VC_CLK;
    phy->vc &= ~SUNXI_VC_ENABLE;
}

#ifndef CONFIG_ARCH_SUN20IW2
static void sunxi_phy_set_resistance(struct sunxi_phy_regs *phy, uint32_t value)
{
    sunxi_phy_write(phy, 0x43, 0, 1);
    sunxi_phy_write(phy, 0x41, 0, 1);
    sunxi_phy_write(phy, 0x40, 0, 1);
    sunxi_phy_write(phy, 0x44, value, 4);
    sunxi_phy_write(phy, 0x43, 1, 1);
}
#endif
#endif

static void sunxi_phy_tune(struct sunxi_phy_regs *phy, uint8_t port, bool device)
{
    (void)phy;
    (void)port;
    (void)device;
#if defined(CONFIG_ARCH_SUN8IW20) || defined(CONFIG_ARCH_SUN20IW1)
    sunxi_phy_write(phy, 0x83, 7, 3);
    uint32_t trim = *(volatile const uint32_t *)0x03006218U;
    if (trim & (1U << 16)) {
        uint32_t iref = (trim >> 17) & 1U;
#ifdef CONFIG_OS_MELIS
        sunxi_phy_write(phy, 0x1c, 0, 3);
#endif
        sunxi_phy_write(phy, 0x60, iref, 1);
        sunxi_phy_set_resistance(phy, trim >> 18);
        if (iref) {
            sunxi_phy_write(phy, 0x61, trim >> (port ? 25 : 22), 3);
        } else {
            sunxi_phy_write(phy, 0x36, trim >> 22, 3);
        }
    }
#elif defined(CONFIG_ARCH_SUN20IW2)
    sunxi_phy_write(phy, 0x0c, 1, 1);
    sunxi_phy_write(phy, 0x20, 0, 2);
    sunxi_phy_write(phy, 0x22, 1, 3);
    sunxi_phy_write(phy, 0x03, 0, 2);
#elif defined(CONFIG_ARCH_SUN251IW1)
    /* SDK PHY range 0x348. */
    if (!device) {
        sunxi_phy_write(phy, 0x83, 6, 3);
    }
    sunxi_phy_write(phy, 0x60, 13, 4);
    sunxi_phy_write(phy, 0x64, 0, 2);
    sunxi_phy_write(phy, 0x68, 0, 2);
    sunxi_phy_set_resistance(phy, 8);
    sunxi_phy_write(phy, 0x20, 8, 5);
#endif
}

void sunxi_usb_phy_init(struct sunxi_phy_regs *phy, uint8_t port, bool device)
{
#ifdef CONFIG_ARCH_SUN20IW2
    *(volatile uint32_t *)0x40050064U |= 1U; /* GPRCM USB bias */
#endif
    if (device) {
        phy->iscr = (phy->iscr & ~SUNXI_ISCR_CHANGE_MASK) | SUNXI_ISCR_PULLUPS | SUNXI_ISCR_FORCE_ID_HIGH | SUNXI_ISCR_FORCE_VBUS_HIGH;
#ifndef CONFIG_ARCH_SUN20IW2
        phy->ctrl |= SUNXI_CTRL_VBUSVLDEXT;
#endif
        phy->sel |= SUNXI_SEL_OTG;
    }
    phy->ctrl &= ~SUNXI_CTRL_SIDDQ;
    sunxi_phy_tune(phy, port, device);
    if (!device) {
        phy->pmu |= SUNXI_PMU_PASSBY;
    }
}

void sunxi_usb_phy_deinit(struct sunxi_phy_regs *phy, bool device)
{
    if (device) {
        phy->iscr &= ~(SUNXI_ISCR_CHANGE_MASK | SUNXI_ISCR_PULLUPS | SUNXI_ISCR_FORCE_ID_HIGH | SUNXI_ISCR_FORCE_VBUS_HIGH);
#ifndef CONFIG_ARCH_SUN20IW2
        phy->ctrl &= ~SUNXI_CTRL_VBUSVLDEXT;
#endif
    } else {
        phy->pmu &= ~SUNXI_PMU_PASSBY;
    }
    phy->ctrl |= SUNXI_CTRL_SIDDQ;
#ifdef CONFIG_ARCH_SUN20IW2
    *(volatile uint32_t *)0x40050064U &= ~1U;
#endif
}
