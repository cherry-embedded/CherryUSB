PROJECT_DIR := $(CURDIR)
FREERTOS_SDK_DIR ?= $(abspath $(AARCH32_CROSS_PATH)/../phytium-free-rtos-sdk)
-include $(PROJECT_DIR)/sdkconfig

ifdef CONFIG_USE_LWIP
lib_lwip.a: export ENHANCE_DIR_INCLUDE := $(PROJECT_DIR)/lwip.mk
endif

CONFIG_CHERRYUSB_OSAL := freertos
include ../../../cherryusb.mk

USER_CSRC := main.c
EXTEND_CSRC := $(cherryusb_srcs)
USER_INCLUDE := $(PROJECT_DIR) $(cherryusb_incs)
libuser.a: export CFLAGS += $(addprefix -D,$(cherryusb_defs))

ifeq ($(CONFIG_CHERRYUSB_HOST_TEMPLATE_MSC),y)
libuser.a: export CFLAGS += -DCONFIG_TEST_USBH_MSC_SPEED
endif
ifeq ($(CONFIG_CHERRYUSB_HOST_VIDEO),y)
ifneq ($(wildcard cherryusb_hostuvcuac/usbh_uvc_stream.c),)
USER_CSRC += cherryusb_hostuvcuac/usbh_uvc_stream.c
libuser.a: export CFLAGS += -DUSBH_UVC_STREAM_DEMO
endif
endif
ifeq ($(CONFIG_CHERRYUSB_HOST_AUDIO),y)
ifneq ($(wildcard cherryusb_hostuvcuac/usbh_uac_stream.c),)
USER_CSRC += cherryusb_hostuvcuac/usbh_uac_stream.c
libuser.a: export CFLAGS += -DUSBH_UAC_STREAM_DEMO
endif
endif
USER_INCLUDE += $(PROJECT_DIR)/cherryusb_hostuvcuac
libuser.a: export CFLAGS += -DATTR_FAST_RAM_SECTION=

LINK_FILE_PATH := $(PROJECT_DIR)/ld
include $(FREERTOS_SDK_DIR)/tools/makeall.mk

ifeq ($(OS),Windows_NT)
USR_BOOT_DIR		?= D:\\tftpboot
else
USR_BOOT_DIR		?= /mnt/d/tftpboot
endif

# The SDK includes sdkconfig even on the first load_kconfig.
$(PROJECT_DIR)/sdkconfig:
	@touch $@

image:
	$(MAKE) clean
	$(MAKE) all -j
	@cp ./$(IMAGE_OUT_NAME).elf $(USR_BOOT_DIR)/freertos.elf
