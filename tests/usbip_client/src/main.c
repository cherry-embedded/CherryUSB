/*
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdio.h>
#include "common.h"
#include "lwip/tcpip.h"
#include "netconf.h"
#include "shell.h"
#include "usbip.h"

SDK_DECLARE_EXT_ISR_M(BOARD_CONSOLE_UART_IRQ, shell_uart_isr)

static void usbip_start(void *arg)
{
    TimerHandle_t timer;
    int ret;

    (void)arg;

    uart_config_t shell_uart_config = { 0 };
    uart_default_config(BOARD_CONSOLE_UART_BASE, &shell_uart_config);
    shell_uart_config.src_freq_in_hz = clock_get_frequency(BOARD_CONSOLE_UART_CLK_NAME);
    shell_uart_config.baudrate = 115200;

    if (status_success != uart_init(BOARD_CONSOLE_UART_BASE, &shell_uart_config)) {
        /* uart failed to be initialized */
        printf("Failed to initialize uart\r\n");
        for (;;) {
            ;
        }
    }

    printf("Initialize shell uart successfully\r\n");

    /* default password is : 12345678 */
    /* shell_init() must be called in-task */
    if (0 != shell_init(BOARD_CONSOLE_UART_BASE, false)) {
        /* shell failed to be initialized */
        printf("Failed to initialize shell\r\n");
        for (;;) {
            ;
        }
    }

    printf("Initialize shell successfully\r\n");

    /* irq must be enabled after shell_init() */
    uart_enable_irq(BOARD_CONSOLE_UART_BASE, uart_intr_rx_data_avail_or_timeout);
    intc_m_enable_irq_with_priority(BOARD_CONSOLE_UART_IRQ, 1);

    printf("Enable shell uart interrupt\r\n");

    usbh_register_hc_driver(0, &vhci_hc_driver);
    ret = usbh_initialize(0, 0, NULL);
    if (ret < 0) {
        printf("USB/IP host initialization failed (%d)\r\n", ret);
        vTaskDelete(NULL);
        return;
    }

    /* Initialize GPIOs, clock, MAC(DMA) and PHY */
    enet_init(ENET);

    /* Initialize lwIP stack */
    tcpip_init(NULL, NULL);
    netif_config(&gnetif);

    /* Start services */
    enet_services(&gnetif);

    if (xTaskCreate(netif_update_link_status, "netif", configMINIMAL_STACK_SIZE * 2, &gnetif, tskIDLE_PRIORITY + 4, NULL) != pdPASS) {
        printf("Failed to create ENET link task\r\n");
        vTaskDelete(NULL);
        return;
    }

    timer = xTimerCreate("enet", pdMS_TO_TICKS(1000), pdTRUE, NULL, timer_callback);
    if (!timer || xTimerStart(timer, 0) != pdPASS) {
        printf("Failed to start ENET link timer\r\n");
        vTaskDelete(NULL);
        return;
    }

    printf("Run 'usbip' for commands\r\n");
    vTaskDelete(NULL);
}

int main(void)
{
    board_init();
    if (xTaskCreate(usbip_start, "usbip_start", 1024, NULL, tskIDLE_PRIORITY + 1, NULL) == pdPASS) {
        vTaskStartScheduler();
    }

    printf("USB/IP scheduler startup failed\r\n");
    for (;;) {
    }
}

#define CONFIG_TEST_USBH_SERIAL
#define CONFIG_TEST_USBH_HID
#define CONFIG_TEST_USBH_MSC

#include "demo/usb_host.c"

CSH_CMD_EXPORT(usbip, usbip);
CSH_CMD_EXPORT(lsusb, lsusb);
