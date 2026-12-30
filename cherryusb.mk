#
# Copyright (c) 2026, sakumisu
#
# SPDX-License-Identifier: Apache-2.0
#

# Set CONFIG_CHERRYUSB_* before including this GNU Make fragment.
# Example:
#
# CHERRYUSB_DIR := third_party/cherryusb

# CONFIG_CHERRYUSB_DEVICE := 1
# CONFIG_CHERRYUSB_DEVICE_CDC_ACM := 1
# CONFIG_CHERRYUSB_DEVICE_DWC2_CUSTOM := 1

# include $(CHERRYUSB_DIR)/cherryusb.mk

# SRCS += $(cherryusb_srcs)
# CPPFLAGS += $(addprefix -I,$(cherryusb_incs))
# CPPFLAGS += $(addprefix -D,$(cherryusb_defs))
# CPPFLAGS += -Iconfig

cherryusb_dir := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
cherryusb_enabled = $(filter 1 y Y yes YES true TRUE on ON,$(1))

cherryusb_incs += \
    $(cherryusb_dir) \
    $(cherryusb_dir)/common \
    $(cherryusb_dir)/core \
    $(cherryusb_dir)/class/hub \
    $(cherryusb_dir)/class/cdc \
    $(cherryusb_dir)/class/hid \
    $(cherryusb_dir)/class/msc \
    $(cherryusb_dir)/class/audio \
    $(cherryusb_dir)/class/video \
    $(cherryusb_dir)/class/wireless \
    $(cherryusb_dir)/class/midi \
    $(cherryusb_dir)/class/mtp \
    $(cherryusb_dir)/class/adb \
    $(cherryusb_dir)/class/dfu \
    $(cherryusb_dir)/class/gs_usb \
    $(cherryusb_dir)/class/serial \
    $(cherryusb_dir)/class/vendor/net \
    $(cherryusb_dir)/class/vendor/wifi \
    $(cherryusb_dir)/class/vendor/display \
    $(cherryusb_dir)/class/vendor/xbox \
    $(cherryusb_dir)/class/aoa \
    $(cherryusb_dir)/class/gamepad \
    $(cherryusb_dir)/class/tmc

ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE)),)
    cherryusb_srcs += $(cherryusb_dir)/core/usbd_core.c
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_CDC_ACM)),)
        cherryusb_srcs += $(cherryusb_dir)/class/cdc/usbd_cdc_acm.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_HID)),)
        cherryusb_srcs += $(cherryusb_dir)/class/hid/usbd_hid.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_MSC)),)
        cherryusb_srcs += $(cherryusb_dir)/class/msc/usbd_msc.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_AUDIO)),)
        cherryusb_srcs += $(cherryusb_dir)/class/audio/usbd_audio.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_VIDEO)),)
        cherryusb_srcs += $(cherryusb_dir)/class/video/usbd_video.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_CDC_ECM)),)
        cherryusb_srcs += $(cherryusb_dir)/class/cdc/usbd_cdc_ecm.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_CDC_NCM)),)
        cherryusb_srcs += $(cherryusb_dir)/class/cdc/usbd_cdc_ncm.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_CDC_RNDIS)),)
        cherryusb_srcs += $(cherryusb_dir)/class/wireless/usbd_rndis.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DFU)),)
        cherryusb_srcs += $(cherryusb_dir)/class/dfu/usbd_dfu.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_ADB)),)
        cherryusb_srcs += $(cherryusb_dir)/class/adb/usbd_adb.c
        ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_ADB_CHERRYSH)),)
            cherryusb_srcs += $(cherryusb_dir)/class/adb/usbd_adb_cherrysh.c
        endif
        ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_ADB_SYNC)),)
            cherryusb_srcs += $(cherryusb_dir)/class/adb/usbd_adb_sync.c
            ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_ADB_SYNC_FATFS)),)
                cherryusb_srcs += $(cherryusb_dir)/platform/fatfs/vfs_fatfs_port.c
            endif
        endif
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_GAMEPAD)),)
        cherryusb_srcs += $(cherryusb_dir)/class/gamepad/usbd_gamepad.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DISPLAY)),)
        cherryusb_srcs += $(cherryusb_dir)/class/vendor/display/usbd_display.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_TMC)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/class/tmc/usbd_tmc.c \
            $(cherryusb_dir)/third_party/libscpi/src/error.c \
            $(cherryusb_dir)/third_party/libscpi/src/expression.c \
            $(cherryusb_dir)/third_party/libscpi/src/fifo.c \
            $(cherryusb_dir)/third_party/libscpi/src/ieee488.c \
            $(cherryusb_dir)/third_party/libscpi/src/lexer.c \
            $(cherryusb_dir)/third_party/libscpi/src/minimal.c \
            $(cherryusb_dir)/third_party/libscpi/src/parser.c \
            $(cherryusb_dir)/third_party/libscpi/src/units.c \
            $(cherryusb_dir)/third_party/libscpi/src/utils.c
        cherryusb_incs += $(cherryusb_dir)/third_party/libscpi/inc
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_GS_USB)),)
        cherryusb_srcs += $(cherryusb_dir)/class/gs_usb/usbd_gs_usb.c
    endif

    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_FSDEV_ST)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/fsdev/usb_dc_fsdev.c \
            $(cherryusb_dir)/port/fsdev/usb_glue_st.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_FSDEV_CUSTOM)),)
        cherryusb_srcs += $(cherryusb_dir)/port/fsdev/usb_dc_fsdev.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DWC2_ST)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_dc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_st.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DWC2_ESP)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_dc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_esp.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DWC2_KENDRYTE)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_dc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_kendryte.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DWC2_AT)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_dc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_at.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DWC2_HC)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_dc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_hc.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DWC2_GD)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_dc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_gd.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_DWC2_CUSTOM)),)
        cherryusb_srcs += $(cherryusb_dir)/port/dwc2/usb_dc_dwc2.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_MUSB_ES)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/musb/usb_dc_musb.c \
            $(cherryusb_dir)/port/musb/usb_glue_es.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_MUSB_SUNXI)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/musb/usb_dc_musb.c \
            $(cherryusb_dir)/port/sunxi/usb_glue_sunxi.c \
            $(cherryusb_dir)/port/sunxi/usb_phy.c
        cherryusb_incs += $(cherryusb_dir)/port/musb $(cherryusb_dir)/port/ehci $(cherryusb_dir)/port/ohci
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_MUSB_BK)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/musb/usb_dc_musb.c \
            $(cherryusb_dir)/port/musb/usb_glue_bk.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_MUSB_SIFLI)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/musb/usb_dc_musb.c \
            $(cherryusb_dir)/port/musb/usb_glue_sifli.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_MUSB_CUSTOM)),)
        cherryusb_srcs += $(cherryusb_dir)/port/musb/usb_dc_musb.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_CHIPIDEA_MCX)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/chipidea/usb_dc_chipidea.c \
            $(cherryusb_dir)/port/nxp/chipidea_ehci/usb_glue_mcx.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_KINETIS_MCX)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/kinetis/usb_dc_kinetis.c \
            $(cherryusb_dir)/port/kinetis/usb_glue_mcx.c
        cherryusb_incs += $(cherryusb_dir)/port/chipidea
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_CHIPIDEA_CUSTOM)),)
        cherryusb_srcs += $(cherryusb_dir)/port/chipidea/usb_dc_chipidea.c
        cherryusb_incs += $(cherryusb_dir)/port/chipidea
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_HPM)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/hpmicro/usb_dc_hpm.c \
            $(cherryusb_dir)/port/hpmicro/usb_glue_hpm.c
        cherryusb_incs += $(cherryusb_dir)/port/hpmicro
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_BL)),)
        cherryusb_srcs += $(cherryusb_dir)/port/bouffalolab/usb_dc_bouffalo.c
        cherryusb_srcs += $(cherryusb_dir)/port/bouffalolab/usb_glue_bouffalo.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_AIC)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/aic/usb_dc_aic.c \
            $(cherryusb_dir)/port/aic/usb_dc_aic_ll.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_RP2040)),)
        cherryusb_srcs += $(cherryusb_dir)/port/rp2040/usb_dc_rp2040.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_WCH_USBFS)),)
        cherryusb_srcs += $(cherryusb_dir)/port/wch/usbfs/usb_dc_usbfs.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_WCH_USBHS)),)
        cherryusb_srcs += $(cherryusb_dir)/port/wch/usbhs/usb_dc_usbhs.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_WCH_USBSS)),)
        cherryusb_srcs += $(cherryusb_dir)/port/wch/usbss/usb_dc_usbss.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_CDNS2_PHYTIUM)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/cdns2/usb_dc_cdns2.c \
            $(cherryusb_dir)/port/cdns2/usb_glue_phytium.c
        cherryusb_incs += $(cherryusb_dir)/port/cdns2
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE_CDNS2_CUSTOM)),)
        cherryusb_srcs += $(cherryusb_dir)/port/cdns2/usb_dc_cdns2.c
        cherryusb_incs += $(cherryusb_dir)/port/cdns2
    endif
endif

ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST)),)
    cherryusb_srcs += \
        $(cherryusb_dir)/core/usbh_core.c \
        $(cherryusb_dir)/class/hub/usbh_hub.c \
        $(cherryusb_dir)/demo/usb_host.c

    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_LIBUSB)),)
        cherryusb_defs += CONFIG_USBHOST_LIBUSB
        cherryusb_srcs += \
            $(cherryusb_dir)/platform/libusb/libusb_descriptor.c \
            $(cherryusb_dir)/platform/libusb/libusb_device.c \
            $(cherryusb_dir)/platform/libusb/libusb_transfer.c
        cherryusb_incs += $(cherryusb_dir)/platform/libusb
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_CDC_ACM)),)
        cherryusb_srcs += $(cherryusb_dir)/class/serial/usbh_cdc_acm.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_CDC_ECM)),)
        cherryusb_defs += CONFIG_USBHOST_PLATFORM_CDC_ECM
        cherryusb_srcs += $(cherryusb_dir)/class/cdc/usbh_cdc_ecm.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_CDC_RNDIS)),)
        cherryusb_defs += CONFIG_USBHOST_PLATFORM_CDC_RNDIS
        cherryusb_srcs += $(cherryusb_dir)/class/wireless/usbh_rndis.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_CDC_NCM)),)
        cherryusb_defs += CONFIG_USBHOST_PLATFORM_CDC_NCM
        cherryusb_srcs += $(cherryusb_dir)/class/cdc/usbh_cdc_ncm.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_HID)),)
        cherryusb_srcs += $(cherryusb_dir)/class/hid/usbh_hid.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_MSC)),)
        cherryusb_srcs += $(cherryusb_dir)/class/msc/usbh_msc.c
        ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_MSC_FATFS)),)
            cherryusb_srcs += \
                $(cherryusb_dir)/third_party/fatfs-0.14/source/port/fatfs_usbh.c \
                $(cherryusb_dir)/third_party/fatfs-0.14/source/diskio.c \
                $(cherryusb_dir)/third_party/fatfs-0.14/source/ff.c \
                $(cherryusb_dir)/third_party/fatfs-0.14/source/ffsystem.c \
                $(cherryusb_dir)/third_party/fatfs-0.14/source/ffunicode.c
            cherryusb_incs += $(cherryusb_dir)/third_party/fatfs-0.14/source
        endif
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_VIDEO)),)
        cherryusb_srcs += $(cherryusb_dir)/class/video/usbh_video.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_AUDIO)),)
        cherryusb_srcs += $(cherryusb_dir)/class/audio/usbh_audio.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_BLUETOOTH)),)
        # Add your Bluetooth stack and transport sources in the application Makefile.
        cherryusb_srcs += $(cherryusb_dir)/class/wireless/usbh_bluetooth.c
    endif

    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_ASIX)),)
        cherryusb_defs += CONFIG_USBHOST_PLATFORM_ASIX
        cherryusb_srcs += $(cherryusb_dir)/class/vendor/net/usbh_asix.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_RTL8152)),)
        cherryusb_defs += CONFIG_USBHOST_PLATFORM_RTL8152
        cherryusb_srcs += $(cherryusb_dir)/class/vendor/net/usbh_rtl8152.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_CH34X)),)
        cherryusb_srcs += $(cherryusb_dir)/class/serial/usbh_ch34x.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_CP210X)),)
        cherryusb_srcs += $(cherryusb_dir)/class/serial/usbh_cp210x.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_FTDI)),)
        cherryusb_srcs += $(cherryusb_dir)/class/serial/usbh_ftdi.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_PL2303)),)
        cherryusb_srcs += $(cherryusb_dir)/class/serial/usbh_pl2303.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_GSM)),)
        cherryusb_srcs += $(cherryusb_dir)/class/serial/usbh_gsm.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_AOA)),)
        cherryusb_srcs += $(cherryusb_dir)/class/aoa/usbh_aoa.c
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_XBOX)),)
        cherryusb_srcs += $(cherryusb_dir)/class/vendor/xbox/usbh_xbox.c
    endif
    ifneq ($(call cherryusb_enabled, \
        $(CONFIG_CHERRYUSB_HOST_CDC_ACM) \
        $(CONFIG_CHERRYUSB_HOST_CH34X) \
        $(CONFIG_CHERRYUSB_HOST_CP210X) \
        $(CONFIG_CHERRYUSB_HOST_FTDI) \
        $(CONFIG_CHERRYUSB_HOST_PL2303) \
        $(CONFIG_CHERRYUSB_HOST_GSM)),)
        cherryusb_defs += CONFIG_USBHOST_SERIAL
        cherryusb_srcs += $(cherryusb_dir)/class/serial/usbh_serial.c
    endif
    ifneq ($(call cherryusb_enabled, \
        $(CONFIG_CHERRYUSB_HOST_CDC_ECM) \
        $(CONFIG_CHERRYUSB_HOST_CDC_RNDIS) \
        $(CONFIG_CHERRYUSB_HOST_CDC_NCM) \
        $(CONFIG_CHERRYUSB_HOST_ASIX) \
        $(CONFIG_CHERRYUSB_HOST_RTL8152)),)
        ifeq ($(CONFIG_CHERRYUSB_OSAL),idf)
            cherryusb_srcs += $(cherryusb_dir)/platform/idf/usbh_net.c
        else
            cherryusb_srcs += $(cherryusb_dir)/platform/lwip/usbh_lwip.c
        endif
    endif

    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_EHCI_BL)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/ehci/usb_hc_ehci.c \
            $(cherryusb_dir)/port/bouffalolab/usb_hc_bouffalo.c
            $(cherryusb_dir)/port/bouffalolab/usb_glue_bouffalo.c
        cherryusb_incs += $(cherryusb_dir)/port/ehci
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_EHCI_HPM)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/ehci/usb_hc_ehci.c \
            $(cherryusb_dir)/port/hpmicro/usb_hc_hpm.c \
            $(cherryusb_dir)/port/hpmicro/usb_glue_hpm.c
        cherryusb_incs += \
            $(cherryusb_dir)/port/hpmicro \
            $(cherryusb_dir)/port/ehci
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_EHCI_AIC)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/ehci/usb_hc_ehci.c \
            $(cherryusb_dir)/port/ohci/usb_hc_ohci.c \
            $(cherryusb_dir)/port/aic/usb_glue_aic.c
        cherryusb_incs += \
            $(cherryusb_dir)/port/ehci \
            $(cherryusb_dir)/port/ohci
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_EHCI_MCX)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/ehci/usb_hc_ehci.c \
            $(cherryusb_dir)/port/nxp/chipidea_ehci/usb_glue_mcx.c
        cherryusb_incs += \
            $(cherryusb_dir)/port/ehci \
            $(cherryusb_dir)/port/chipidea
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_EHCI_SUNXI) $(CONFIG_CHERRYUSB_HOST_EHCI_SUNXI_WITH_OHCI)),)
        cherryusb_srcs += $(cherryusb_dir)/port/ehci/usb_hc_ehci.c
        cherryusb_incs += $(cherryusb_dir)/port/musb $(cherryusb_dir)/port/ehci
        ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_EHCI_SUNXI_WITH_OHCI)),)
            cherryusb_srcs += $(cherryusb_dir)/port/ohci/usb_hc_ohci.c
            cherryusb_incs += $(cherryusb_dir)/port/ohci
            cherryusb_defs += CONFIG_USB_EHCI_WITH_OHCI
        endif
        ifeq ($(filter $(cherryusb_dir)/port/sunxi/usb_glue_sunxi.c,$(cherryusb_srcs)),)
            cherryusb_srcs += $(cherryusb_dir)/port/sunxi/usb_glue_sunxi.c $(cherryusb_dir)/port/sunxi/usb_phy.c
        endif
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_EHCI_CUSTOM)),)
        cherryusb_srcs += $(cherryusb_dir)/port/ehci/usb_hc_ehci.c
        cherryusb_incs += $(cherryusb_dir)/port/ehci
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_DWC2_ST)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_hc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_st.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_DWC2_ESP)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_hc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_esp.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_DWC2_KENDRYTE)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_hc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_kendryte.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_DWC2_HC)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/dwc2/usb_hc_dwc2.c \
            $(cherryusb_dir)/port/dwc2/usb_glue_hc.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_DWC2_CUSTOM)),)
        cherryusb_srcs += $(cherryusb_dir)/port/dwc2/usb_hc_dwc2.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_MUSB_ES)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/musb/usb_hc_musb.c \
            $(cherryusb_dir)/port/musb/usb_glue_es.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_MUSB_BK)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/musb/usb_hc_musb.c \
            $(cherryusb_dir)/port/musb/usb_glue_bk.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_MUSB_SIFLI)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/musb/usb_hc_musb.c \
            $(cherryusb_dir)/port/musb/usb_glue_sifli.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_MUSB_CUSTOM)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/musb/usb_hc_musb.c \
            $(cherryusb_dir)/port/musb/usb_glue_bk.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_KINETIS_MCX)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/nxp/kinetis/usb_hc_kinetis.c \
            $(cherryusb_dir)/port/nxp/kinetis/usb_glue_mcx.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_KINETIS_CUSTOM)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/nxp/kinetis/usb_hc_kinetis.c \
            $(cherryusb_dir)/port/nxp/kinetis/usb_glue_mcx.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_RP2040)),)
        cherryusb_srcs += $(cherryusb_dir)/port/rp2040/usb_hc_rp2040.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_WCH_USBFS)),)
        cherryusb_srcs += $(cherryusb_dir)/port/wch/usbfs/usb_hc_usbfs.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_WCH_USBHS)),)
        cherryusb_srcs += $(cherryusb_dir)/port/wch/usbhs/usb_hc_usbhs.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_WCH_USBSS)),)
        cherryusb_srcs += $(cherryusb_dir)/port/wch/usbss/usb_hc_usbss.c
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_XHCI_PHYTIUM)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/xhci/usb_hc_xhci.c \
            $(cherryusb_dir)/port/xhci/usb_glue_phytium.c
        cherryusb_incs += $(cherryusb_dir)/port/xhci
    else ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_CDNS2_PHYTIUM)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/cdns2/usb_hc_cdns2.c \
            $(cherryusb_dir)/port/cdns2/usb_glue_phytium.c
        cherryusb_incs += $(cherryusb_dir)/port/cdns2
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_VHCI)),)
        cherryusb_srcs += \
            $(cherryusb_dir)/port/vhci/usb_hc_vhci.c \
            $(cherryusb_dir)/port/vhci/usbip.c
        cherryusb_incs += $(cherryusb_dir)/port/vhci
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_USBIPD)),)
        cherryusb_srcs += $(cherryusb_dir)/platform/usbipd/usbipd.c
        cherryusb_incs += $(cherryusb_dir)/platform/usbipd
    endif

    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_TEMPLATE_SERIAL)),)
        cherryusb_defs += CONFIG_TEST_USBH_SERIAL
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_TEMPLATE_HID)),)
        cherryusb_defs += CONFIG_TEST_USBH_HID
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_TEMPLATE_MSC)),)
        cherryusb_defs += CONFIG_TEST_USBH_MSC
    endif
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST_TEMPLATE_LIBUSB)),)
        cherryusb_defs += CONFIG_TEST_USBH_LIBUSB
    endif
endif

ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_DEVICE)),)
    ifneq ($(call cherryusb_enabled,$(CONFIG_CHERRYUSB_HOST)),)
        cherryusb_srcs += $(cherryusb_dir)/core/usbotg_core.c
    endif
endif

ifeq ($(CONFIG_CHERRYUSB_OSAL),freertos)
    cherryusb_srcs += $(cherryusb_dir)/osal/usb_osal_freertos.c
else ifeq ($(CONFIG_CHERRYUSB_OSAL),rtthread)
    cherryusb_srcs += $(cherryusb_dir)/osal/usb_osal_rtthread.c
else ifeq ($(CONFIG_CHERRYUSB_OSAL),idf)
    cherryusb_incs += $(cherryusb_dir)/osal/idf
    cherryusb_srcs += $(cherryusb_dir)/osal/idf/usb_osal_idf.c
else ifeq ($(CONFIG_CHERRYUSB_OSAL),threadx)
    cherryusb_srcs += $(cherryusb_dir)/osal/usb_osal_threadx.c
endif
