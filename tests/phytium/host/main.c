/*
 * Copyright 2026 sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdlib.h>
#include <string.h>
#include "usbh_core.h"
#ifdef USBH_UVC_STREAM_DEMO
#include "usbh_uvc_stream.h"
#endif
#ifdef USBH_UAC_STREAM_DEMO
#include "usbh_uac_stream.h"
#endif
#include "FreeRTOS.h"
#include "task.h"
#include "shell.h"
#include "shell_port.h"

#ifdef CONFIG_CHERRYUSB_HOST_CDNS2_PHYTIUM
extern uintptr_t usb_get_cdns2_regbase(uint8_t id);
#else
extern uintptr_t usb_get_xhci_regbase(uint8_t id);
#endif

#define CONFIG_TEST_USBH_SERIAL
#define CONFIG_TEST_USBH_HID
#define CONFIG_TEST_USBH_MSC
#define CONFIG_TEST_USBH_MSC_SPEED
// #define CONFIG_TEST_USBH_LIBUSB

#include "demo/usb_host.c"

#ifdef USBH_UVC_STREAM_DEMO
static USB_MEM_ALIGNX uint8_t frame_buffer[2][640 * 480 * 2];
static struct usbh_videoframe frame_pool[2];
static bool video_started;
static volatile uint32_t video_frames;

/* The AArch32 port copies payloads synchronously in the UVC worker. */
void usbh_video_dma_lli_fill(uint32_t desc_index, uint32_t src_addr, uint32_t dst_addr, uint32_t nbytes)
{
    (void)desc_index;
    memcpy((void *)(uintptr_t)dst_addr, (const void *)(uintptr_t)src_addr, nbytes);
}

void usbh_video_dma_init(void)
{
}

void usbh_video_dma_start(void)
{
}

void usbh_video_dma_stop(void)
{
}

bool usbh_video_dma_isbusy(void)
{
    return false;
}

void usbh_video_fps_record(void)
{
    video_frames++;
}

void usbh_video_transfer_abort_callback(void)
{
    video_frames = 0;
}

void usbh_video_stop(struct usbh_video *video_class)
{
    (void)video_class;
    if (video_started) {
        usbh_video_stream_stop();
        video_started = false;
    }
}

static void usbh_video_frame_thread(void *argument)
{
    struct usbh_videoframe *frame;
    TickType_t last = xTaskGetTickCount();
    uint32_t frames = 0;

    (void)argument;
    while (1) {
        if (usbh_video_stream_dequeue(&frame, USB_OSAL_WAITING_FOREVER) < 0) {
            continue;
        }
        uint32_t size = frame->frame_size;
        usbh_video_stream_enqueue(frame);
        TickType_t now = xTaskGetTickCount();
        uint32_t count = video_frames;
        if (now - last >= configTICK_RATE_HZ || count < frames) {
            if (count >= frames) {
                printf("UVC %u fps, frame %u bytes\r\n", (unsigned)((count - frames) * configTICK_RATE_HZ / (now - last)), (unsigned)size);
            }
            last = now;
            frames = count;
        }
    }
}

static int cmd_uvc_start(int argc, char **argv)
{
    int ret;
    char *end;
    long type;

    if (argc != 2) {
        printf("usbh_uvc_start <FormatType id> (0:YUY2, 1:MJPEG, 2:NV12, 7:H264)\r\n");
        return -USB_ERR_INVAL;
    }
    type = strtol(argv[1], &end, 10);
    if (end == argv[1] || *end || type < 0 || type >= USBH_VIDEO_FORMAT_UNKNOWN) {
        return -USB_ERR_INVAL;
    }
    if (video_started) {
        return -USB_ERR_BUSY;
    }
    ret = usbh_video_stream_start(640, 480, (uint8_t)type);
    if (ret < 0) {
        usbh_video_stream_stop();
        return ret;
    }
    video_started = true;
    return 0;
}

static int cmd_uvc_stop(int argc, char **argv)
{
    usbh_video_stop(NULL);
    return 0;
}

SHELL_EXPORT_CMD (SHELL_CMD_TYPE(SHELL_TYPE_CMD_MAIN), usbh_uvc_start, cmd_uvc_start, Start 640x480 video)
    ;
SHELL_EXPORT_CMD (SHELL_CMD_TYPE(SHELL_TYPE_CMD_MAIN), usbh_uvc_stop, cmd_uvc_stop, Stop video)
    ;
#endif

#ifdef USBH_UAC_STREAM_DEMO
#define AUDIO_MIC_POOL_SIZE 16

static USB_MEM_ALIGNX uint8_t mic_buffer[AUDIO_MIC_POOL_SIZE][AUDIO_MIC_EP_MAX_MPS * AUDIO_MIC_ISO_PACKETS];
static struct usbh_audioframe mic_pool[AUDIO_MIC_POOL_SIZE];
static bool mic_started;

void usbh_audio_stop(struct usbh_audio *audio_class)
{
    (void)audio_class;
    if (mic_started) {
        usbh_audio_mic_stream_stop();
        mic_started = false;
    }
}

static void usbh_audio_mic_frame_thread(void *argument)
{
    struct usbh_audioframe *frame;
    TickType_t last = xTaskGetTickCount();
    uint32_t bytes = 0;

    (void)argument;
    while (1) {
        if (usbh_audio_mic_stream_dequeue(&frame, USB_OSAL_WAITING_FOREVER) < 0) {
            continue;
        }
        bytes += frame->frame_size;
        usbh_audio_mic_stream_enqueue(frame);
        TickType_t now = xTaskGetTickCount();
        if (now - last >= configTICK_RATE_HZ) {
            printf("UAC mic %u bytes/s\r\n", (unsigned)((uint64_t)bytes * configTICK_RATE_HZ / (now - last)));
            last = now;
            bytes = 0;
        }
    }
}

static int cmd_uac_start(int argc, char **argv)
{
    char *end;
    unsigned long freq;
    int ret;

    if (argc != 2 || argv[1][0] == '-') {
        return -USB_ERR_INVAL;
    }
    freq = strtoul(argv[1], &end, 10);
    if (!freq || *end || freq > 0xffffff) {
        return -USB_ERR_INVAL;
    }
    if (mic_started) {
        return -USB_ERR_BUSY;
    }
    ret = usbh_audio_mic_stream_start(freq);
    if (ret < 0) {
        usbh_audio_mic_stream_stop();
        return ret;
    }
    mic_started = true;
    return 0;
}

static int cmd_uac_stop(int argc, char **argv)
{
    usbh_audio_stop(NULL);
    return 0;
}

static int cmd_uac_volume(int argc, char **argv)
{
    struct usbh_audio *audio;
    char *end;
    unsigned long volume;
    bool is_tx;

    if (argc != 3 || (strcmp(argv[2], "0") && strcmp(argv[2], "1"))) {
        return -USB_ERR_INVAL;
    }
    volume = strtoul(argv[1], &end, 10);
    if (end == argv[1] || *end || volume > 100) {
        return -USB_ERR_INVAL;
    }
    audio = usbh_find_class_instance("/dev/audio0");
    if (!audio) {
        return -USB_ERR_NODEV;
    }
    is_tx = argv[2][0] == '1';
    usbh_audio_set_mute(audio, false, is_tx);
    return usbh_audio_set_volume(audio, volume, is_tx);
}

SHELL_EXPORT_CMD (SHELL_CMD_TYPE(SHELL_TYPE_CMD_MAIN), usbh_uac_start, cmd_uac_start, Start microphone at sample rate in Hz)
    ;
SHELL_EXPORT_CMD (SHELL_CMD_TYPE(SHELL_TYPE_CMD_MAIN), usbh_uac_stop, cmd_uac_stop, Stop microphone)
    ;
SHELL_EXPORT_CMD (SHELL_CMD_TYPE(SHELL_TYPE_CMD_MAIN), usbh_uac_volume, cmd_uac_volume, Set volume 0 to 100 and direction 0 mic or 1 speaker)
    ;
#endif

static int usbh_stream_init(void)
{
#ifdef USBH_UVC_STREAM_DEMO
    for (unsigned i = 0; i < 2; i++) {
        frame_pool[i].frame_buf = frame_buffer[i];
        frame_pool[i].frame_bufsize = sizeof(frame_buffer[i]);
    }
    if (usbh_video_stream_create(frame_pool, 2) < 0 ||
        !usb_osal_thread_create("uvc_frame", 2048, CONFIG_USBHOST_PSC_PRIO - 2, usbh_video_frame_thread, NULL)) {
        return -USB_ERR_NOMEM;
    }
#endif
#ifdef USBH_UAC_STREAM_DEMO
    for (unsigned i = 0; i < AUDIO_MIC_POOL_SIZE; i++) {
        mic_pool[i].frame_buf = mic_buffer[i];
        mic_pool[i].frame_bufsize = sizeof(mic_buffer[i]);
    }
    if (usbh_audio_mic_stream_create(mic_pool, AUDIO_MIC_POOL_SIZE) < 0 ||
        !usb_osal_thread_create("uac_mic", 2048, CONFIG_USBHOST_PSC_PRIO - 1, usbh_audio_mic_frame_thread, NULL)) {
        return -USB_ERR_NOMEM;
    }
#endif
    return 0;
}

static int cmd_usbh(int argc, char **argv)
{
    static bool active[CONFIG_USBHOST_MAX_BUS];
    uint8_t id = 0;
    uintptr_t base;
    int ret;

    if (argc == 3) {
        if (argv[2][0] < '0' || argv[2][0] > '9' || argv[2][1]) {
            goto usage;
        }
        id = argv[2][0] - '0';
        if (id >= CONFIG_USBHOST_MAX_BUS) {
            goto usage;
        }
    } else if (argc != 2) {
        goto usage;
    }

    if (!strcmp(argv[1], "start")) {
        if (active[id]) {
            return 0;
        }
#ifdef CONFIG_CHERRYUSB_HOST_CDNS2_PHYTIUM
        base = usb_get_cdns2_regbase(id);
#else
        base = usb_get_xhci_regbase(id);
#endif
        if (!base) {
            goto usage;
        }
        ret = usbh_initialize(id, base, NULL);
        if (ret == 0) {
            active[id] = true;
        }
        return ret;
    } else if (!strcmp(argv[1], "stop")) {
        if (!active[id]) {
            return 0;
        }
        ret = usbh_deinitialize(id);
        if (ret == 0) {
            active[id] = false;
        }
        return ret;
    }

usage:
    printf("Usage: usbh start|stop [0|1]\r\n");
    return -USB_ERR_INVAL;
}

SHELL_EXPORT_CMD(SHELL_CMD_TYPE(SHELL_TYPE_CMD_MAIN), usbh, cmd_usbh, Start or stop USB host);
SHELL_EXPORT_CMD(SHELL_CMD_TYPE(SHELL_TYPE_CMD_MAIN), lsusb, lsusb, List USB devices);

int main(void)
{
    if (usbh_stream_init() < 0) {
        printf("Failed to initialize USB streams\r\n");
        return -1;
    }
    if (LSUserShellTask() != pdPASS) {
        printf("Failed to start shell\r\n");
        return -1;
    }

    vTaskStartScheduler();
    return -1;
}
