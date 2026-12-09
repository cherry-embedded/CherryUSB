/*
 * SPDX-License-Identifier: Apache-2.0
 */
#include "common.h"
#include "csh.h"
#include "lwip/sockets.h"
#include "lwip/tcpip.h"
#include "netconf.h"
#include "shell.h"
#include "usbipd.h"

SDK_DECLARE_EXT_ISR_M(BOARD_CONSOLE_UART_IRQ, shell_uart_isr)

static int usbip_server_init(void)
{
    uart_config_t uart_config = { 0 };
    TimerHandle_t timer;
    int ret;

    uart_default_config(BOARD_CONSOLE_UART_BASE, &uart_config);
    uart_config.src_freq_in_hz = clock_get_frequency(BOARD_CONSOLE_UART_CLK_NAME);
    uart_config.baudrate = 115200;
    if (uart_init(BOARD_CONSOLE_UART_BASE, &uart_config) != status_success ||
        shell_init(BOARD_CONSOLE_UART_BASE, false) != 0) {
        return -USB_ERR_IO;
    }

    uart_enable_irq(BOARD_CONSOLE_UART_BASE, uart_intr_rx_data_avail_or_timeout);
    intc_m_enable_irq_with_priority(BOARD_CONSOLE_UART_IRQ, 1);

    if (enet_init(ENET) != status_success) {
        return -USB_ERR_IO;
    }
    tcpip_init(NULL, NULL);
    netif_config(&gnetif);
    if (xTaskCreate(netif_update_link_status, "netif", configMINIMAL_STACK_SIZE * 2, &gnetif, tskIDLE_PRIORITY + 4, NULL) != pdPASS) {
        return -USB_ERR_NOMEM;
    }

    timer = xTimerCreate("enet", pdMS_TO_TICKS(1000), pdTRUE, NULL, timer_callback);
    if (!timer || xTimerStart(timer, 0) != pdPASS) {
        return -USB_ERR_NOMEM;
    }
    enet_services(&gnetif);

    lwip_socket_thread_init();
    ret = usbipd_start(0, 0);
    lwip_socket_thread_cleanup();
    if (ret < 0) {
        return ret;
    }

    return usbh_initialize(0, CONFIG_HPM_USBH_BASE, usbipd_host_event);
}

static void usbip_server_start(void *arg)
{
    int ret;

    (void)arg;

    ret = usbip_server_init();
    if (ret < 0) {
        printf("USB/IP server startup failed (%d)\r\n", ret);
    } else {
        printf("USB/IP server listening on TCP port 3240\r\n");
    }

    vTaskDelete(NULL);
}

int main(void)
{
    board_init();
    board_init_usb((USB_Type *)CONFIG_HPM_USBH_BASE);
    if (xTaskCreate(usbip_server_start, "usbip_start", 1024, NULL, tskIDLE_PRIORITY + 1, NULL) == pdPASS) {
        vTaskStartScheduler();
    }

    printf("USB/IP scheduler startup failed\r\n");
    for (;;) {
    }
}

CSH_CMD_EXPORT(lsusb, lsusb);
CSH_CMD_EXPORT(usbipd, usbipd);
