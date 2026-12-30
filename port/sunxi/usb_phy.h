/*
 * Copyright (c) 2026, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef USB_PHY_H
#define USB_PHY_H

#include <stdint.h>
#include <stdbool.h>

#if (defined(CONFIG_ARCH_SUN8IW18P1) + defined(CONFIG_ARCH_SUN8IW19) + defined(CONFIG_ARCH_SUN8IW20) + \
     defined(CONFIG_ARCH_SUN20IW1) + defined(CONFIG_ARCH_SUN20IW2) + defined(CONFIG_ARCH_SUN251IW1) +  \
     defined(CONFIG_ARCH_SUN252IW2)) != 1
#error "Define exactly one Sunxi CONFIG_ARCH_* SoC macro in usb_config.h or the project build flags"
#endif

/* OTG + 0x400 and HCI + 0x800 expose different views of the PHY. */
struct sunxi_phy_regs {
    union {
        volatile uint32_t iscr;
        volatile uint32_t pmu;
    }; /* 0x00 */
    uint8_t reserved04[12];
    union {
        volatile uint32_t ctrl;
        volatile uint8_t vc;
    }; /* 0x10 */
    uint8_t reserved14[12];
    volatile uint32_t sel; /* 0x20 */
};

#define SUNXI_ISCR_PULLUPS         ((1U << 17) | (1U << 16))
#define SUNXI_ISCR_FORCE_ID_HIGH   (3U << 14)
#define SUNXI_ISCR_FORCE_VBUS_HIGH (3U << 12)
#define SUNXI_ISCR_CHANGE_MASK     (7U << 4)
#define SUNXI_PMU_PASSBY           ((1U << 10) | (1U << 9) | (1U << 8) | (1U << 0))
#define SUNXI_CTRL_VBUSVLDEXT      (1U << 5)
#if defined(CONFIG_ARCH_SUN20IW2)
#define SUNXI_CTRL_SIDDQ (1U << 1)
#else
#define SUNXI_CTRL_SIDDQ (1U << 3)
#endif
#define SUNXI_CTRL_VC_ADDR_SHIFT 8U
#define SUNXI_CTRL_VC_ADDR_MASK  (0xffU << SUNXI_CTRL_VC_ADDR_SHIFT)
#define SUNXI_VC_DATA            (1U << 7)
#define SUNXI_VC_ENABLE          (1U << 1)
#define SUNXI_VC_CLK             (1U << 0)
#define SUNXI_SEL_OTG            (1U << 0)

void sunxi_usb_phy_init(struct sunxi_phy_regs *phy, uint8_t port, bool device);
void sunxi_usb_phy_deinit(struct sunxi_phy_regs *phy, bool device);

#endif
