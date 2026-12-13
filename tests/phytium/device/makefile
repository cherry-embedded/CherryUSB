PROJECT_DIR := $(CURDIR)
FREERTOS_SDK_DIR ?= $(abspath $(AARCH32_CROSS_PATH)/../phytium-free-rtos-sdk)
-include $(PROJECT_DIR)/sdkconfig

CONFIG_CHERRYUSB_OSAL := freertos
include ../../../cherryusb.mk

USER_CSRC := main.c
EXTEND_CSRC := $(cherryusb_srcs)
USER_INCLUDE := $(PROJECT_DIR) $(cherryusb_incs)
ifeq ($(CONFIG_CHERRYUSB_DEVICE_SPEED_HS),y)
libuser.a: export CFLAGS += -DCONFIG_USB_HS
endif
ifeq ($(CONFIG_CHERRYUSB_DEVICE_TEMPLATE_CDC_ACM),y)
EXTEND_CSRC += $(cherryusb_dir)/demo/cdc_acm_template.c
endif

include $(FREERTOS_SDK_DIR)/tools/makeall.mk

$(PROJECT_DIR)/sdkconfig:
	@touch $@

USR_BOOT_DIR ?= /mnt/d/tftpboot
.PHONY: image
image: all
	@cp ./$(IMAGE_OUT_NAME).elf $(USR_BOOT_DIR)/freertos.elf
