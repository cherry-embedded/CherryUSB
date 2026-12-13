/*
 * Copyright 2026 sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <string.h>
#include "usbd_core.h"
#include "FreeRTOS.h"
#include "task.h"
#include "shell.h"
#include "shell_port.h"

extern uintptr_t usb_get_cdns2_regbase(uint8_t id);
extern void cdc_acm_init(uint8_t busid, uintptr_t reg_base);
extern void cdc_acm_data_send_with_dtr_test(uint8_t busid);
extern volatile uint8_t dtr_enable;

static int cmd_usbd(int argc, char **argv)
{
    static bool active[CONFIG_USBDEV_MAX_BUS];
    uint8_t id = 0;
    uintptr_t base;
    int ret;

    if (argc == 3) {
        if (argv[2][0] < '0' || argv[2][0] > '9' || argv[2][1]) {
            goto usage;
        }
        id = argv[2][0] - '0';
        if (id >= CONFIG_USBDEV_MAX_BUS) {
            goto usage;
        }
    } else if (argc != 2) {
        goto usage;
    }

    if (!strcmp(argv[1], "start")) {
        if (active[id]) {
            return 0;
        }
        base = usb_get_cdns2_regbase(id);
        if (!base) {
            goto usage;
        }
        cdc_acm_init(id, base);
        active[id] = true;
        return 0;
    } else if (!strcmp(argv[1], "send")) {
        if (!active[id] || !usb_device_is_configured(id)) {
            return -USB_ERR_NOTCONN;
        }
        if (!dtr_enable) {
            printf("Open the CDC ACM port and enable DTR\r\n");
            return -USB_ERR_NOTCONN;
        }
        cdc_acm_data_send_with_dtr_test(id);
        return 0;
    } else if (!strcmp(argv[1], "stop")) {
        if (!active[id]) {
            return 0;
        }
        ret = usbd_deinitialize(id);
        if (ret == 0) {
            active[id] = false;
        }
        return ret;
    }

usage:
    printf("Usage: usbd start|stop|send [0|1|2]\r\n");
    return -USB_ERR_INVAL;
}

SHELL_EXPORT_CMD(SHELL_CMD_TYPE(SHELL_TYPE_CMD_MAIN), usbd, cmd_usbd, Start or stop USB device or send CDC ACM data);

int main(void)
{
    if (LSUserShellTask() != pdPASS) {
        printf("Failed to start shell\r\n");
        return -1;
    }
    vTaskStartScheduler();
    return -1;
}
