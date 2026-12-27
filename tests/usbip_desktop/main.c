/* SPDX-License-Identifier: Apache-2.0 */
#ifdef _WIN32
#include <winsock2.h>
#include <fcntl.h>
#include <io.h>
#endif
#include "usbh_vhci.h"
#include "shell.h"

/* The hub thread initializes the HCD asynchronously. Wait before reading stdin. */
static usb_osal_sem_t g_ready;
static int g_init_status;

static int desktop_hc_init(struct usbh_bus *bus)
{
    g_init_status = vhci_hc_driver.init(bus);
    usb_osal_sem_give(g_ready);
    return g_init_status;
}

static void shell_help(void)
{
    char *argv[] = { "usbip", NULL };

    usbip(1, argv);
    printf("lsusb [-t | -v | -h]\r\nhelp | history | exit\r\nTab completes, Up/Down browse history\r\n");
}

static void shell_run(void)
{
    char line[SHELL_LINE_SIZE];
    char *argv[16];

    shell_help();
    while (shell_readline(line)) {
        int argc = 0;

        char *token = strtok(line, " \t\r\n");
        while (token && argc < 15) {
            argv[argc++] = token;
            token = strtok(NULL, " \t\r\n");
        }
        argv[argc] = NULL;
        if (!argc) {
            continue;
        }
        if (token) {
            printf("Too many arguments\r\n");
        } else if (strcmp(argv[0], "usbip") == 0) {
            usbip(argc, argv);
        } else if (strcmp(argv[0], "lsusb") == 0) {
            lsusb(argc, argv);
        } else if (strcmp(argv[0], "history") == 0) {
            shell_history();
        } else if (strcmp(argv[0], "help") == 0) {
            shell_help();
        } else if (strcmp(argv[0], "exit") == 0 || strcmp(argv[0], "quit") == 0) {
            break;
        } else {
            printf("Unknown command. Type help.\r\n");
        }
    }
}

int main(void)
{
    struct usbh_hc_driver driver = vhci_hc_driver;
    int ret = -USB_ERR_NOMEM;

    setvbuf(stdin, NULL, _IONBF, 0);
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef _WIN32
    WSADATA data;
    _setmode(_fileno(stdout), _O_BINARY);
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        fprintf(stderr, "WSAStartup failed\r\n");
        return 1;
    }
#endif
    g_ready = usb_osal_sem_create(0);
    if (g_ready) {
        driver.init = desktop_hc_init;
        usbh_register_hc_driver(0, &driver);
        ret = usbh_initialize(0, 0, NULL);
        if (ret == 0) {
            usb_osal_sem_take(g_ready, USB_OSAL_WAITING_FOREVER);
            if (g_init_status == 0) {
                shell_run();
            }
            ret = usbh_deinitialize(0);
            if (g_init_status < 0) {
                ret = g_init_status;
            }
        }
        usb_osal_sem_delete(g_ready);
    }
    if (ret < 0) {
        fprintf(stderr, "USB host failed (%d)\n", ret);
    }
#ifdef _WIN32
    WSACleanup();
#endif
    return ret != 0;
}
