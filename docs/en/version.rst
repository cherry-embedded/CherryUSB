Version Information
============================================
If there are no special circumstances, please use the latest version. The following lists only important updates. For detailed update information, please refer to https://github.com/cherry-embedded/CherryUSB/releases.

<= v0.10.2 Initial Version
---------------------------

- **Used to establish basic host/device framework, supporting only single USB IP**.
- **Host driver where each EP occupies one hardware pipe, does not support dynamic hardware pipe usage**.
- Related porting requires this version, no longer supported in subsequent versions (such as ch32, rp2040), as well as old versions of pusb2 and xhci (new versions no longer provide source code).

v1.0.0 Transition Version
---------------------------

- **Host supports dynamic hardware pipe usage, no longer fixed**

v1.1.0 Transition Version
---------------------------

- **Host and device support multiple USB IPs of the same type**
- **Host adds bluetooth, ch340, ftdi, cp210x, asix drivers**
- Device MSC supports multiple LUN, and CONFIG_USBDEV_MSC_BLOCK_SIZE changed to CONFIG_USBDEV_MSC_MAX_BUFSIZE

v1.2.0
---------------------------

- **Host adds rtl8152, cdc ncm drivers**
- Host adds timer to control interrupt transfers (hub modified to use timer control)
- Porting adds esp, aic host drivers
- **Optimize DWC2 code for easier reading, and add some FIFO configuration macros for users (because dwc2 fifo size is limited and there are many configuration methods, so exported to users for reasonable performance control)**
- Optimize ehci driver (qtd no longer uses dynamic allocation, bound to qh), for faster code execution

v1.3.0
---------------------------

- **Device supports automatic selection of multiple speed descriptors (enable CONFIG_USBDEV_ADVANCE_DESC)**
- Device core code unifies ep0 buffer usage for code beautification
- Host adds pl2303 driver; uses id table to support multiple VID/PID; adds user_data for user use
- Host network class driver adds TX/RX buffer macros, adds LWIP_TCPIP_CORE_LOCKING_INPUT usage for data zero-copy implementation
- Porting imports bouffalo, aic, stm32f723 device drivers
- **Fixed issue in porting host section where urb->timeout clearing had problems (no pipe alloc exception during large data transfers, mainly because transfer completed just after starting, timeout was modified to 0 before checking, didn't enter take sem flow), fixed in this version**
- EHCI enables IAAD in usbh_kill_urb, reads EHCI HCOR offset from HCCR caplength, enables OHCI for EHCI
- Adapted for NuttX OS

v1.3.1
---------------------------

- Bugfix (audio, video, CDC ECM related macros, structures, APIs)
- **Host hub enumeration thread removed, uses PSC thread, enumeration method changed to queue mode, canceled simultaneous enumeration of multiple devices functionality**
- Host scan driver information and instance uses recursive mode, removes linked list scanning
- Host network class driver optimization, supports receiving data above 16K (CDC ECM not supported), uses advanced memcpy API
- **Device protocol stack printing removed (no more printing in interrupts)**
- Porting MUSB FIFO configuration changed to obtain from FIFO table (this code references Linux), adapted for ES32, SUNXI, BEKEN

v1.4.0
---------------------------

- **Device starts supporting remote wakeup functionality, HID request(0x21), improved GET STATUS request (starting from this version can pass USB3CV testing)**
- Device adds UF2, ADB, WEBUSB functionality; MSC adds bare-metal read/write polling functionality, puts read/write in while1 execution; usbd_cdc renamed to usbd_cdc_acm
- Host adds USB WiFi(bl616), Xbox drivers; **restructured USB3.0 enumeration logic**
- **Host CDC_ACM, HID, MSC, serial transmission shared buffer, would have issues if multiple identical devices exist, changed to separate buffers**
- **Porting restructured XHCI/PUSB2 drivers, not open source**; EHCI and OHCI files renamed; added remote wakeup API
- ESP component library support
- **ChipIdea device driver support, NXP MCX series host/device support**
- ThreadX OS support

v1.4.1
---------------------------

- **Fixed device mode issue with repeated endpoint closure when using multiple altsettings, changed to close when altsetting is 0**
- **Restructured host audio descriptor parsing**
- **Added Kinetis USB IP**
- Host usbh_msc_get_maxlun request not supported by some USB drives, no error return
- Host usbh_hid_get_report_descriptor exported for user calls
- Static code checking
- GitHub action functionality

v1.4.2
---------------------------

- Device implements USB_REQUEST_GET_INTERFACE request
- **Device video transmission restructured, added dual buffering functionality**
- Device ECM restructured, maintains similar API to RNDIS
- Device and host audio volume configuration functionality restructured
- Host adds AOA driver
- C++ compatibility related modifications
- FSDEV doesn't support ISO and DWC2 high-speed hub doesn't support full-speed/low-speed checking
- **General OHCI code updates**

v1.4.3
---------------------------

- **Device EP0 processing adds thread mode**
- Device audio feedback macros and demo
- Device RNDIS adds passthrough functionality (without LWIP)
- **Host MSC moves SCSI initialization out of enumeration thread, calls it during mount phase, and adds testunit retries multiple times to be compatible with some USB drives**
- RP2040 host/device support
- **NuttX FS, serial, net component support**
- DWC2, EHCI, OHCI host DCache functionality support (improved in v1.5.0)
- T113, MCXA156, CH585, **STM32H7R support**
- Fixed issue in v1.4.1 where altsetting 0 should close all endpoints

v1.5.0
---------------------------

- **Protocol stack internal global buffer needs to use USB_ALIGN_UP alignment, for use when DCache is enabled and nocache is not enabled**
- **Improved EHCI/OHCI DCache mode handling**, add CONFIG_USB_EHCI_DESC_DCACHE_ENABLE for qh&qtd&itd, add CONFIG_USB_OHCI_DESC_DCACHE_ENABLE for ed&td
- **Platform code updates, platform-related moved to platform, added LVGL keyboard/mouse support, blackmagic support, FileX support, Zephyr disk support, ESP-IDF netif support**
- **Device SOF callback support**
- **DWC2, FSDEV ST implements low-level API and interrupts, directly calls HAL_PCD_MSP and HAL_HCD_MSP, no need for user copy-paste**
- **DWC2 implements SPLIT functionality, supports external high-speed hub interfacing with FS/LS devices in high-speed mode**
- LiteOS-M, Zephyr OS support
- Device MSC bare-metal read/write uses variable mode instead of ringbuffer
- EHCI QTD uses qtd alloc & free, saves memory, currently QH carries QTD
- RNDIS/ECM device, MSC demo updates, supports modification-free under RT-Thread
- **All memcpy replaced with usb_memcpy, ARM library has non-aligned access issues**
- **Restructured device MTP driver (commercial use)**
- **Device TMC driver (commercial use)**
- **Restructured device video transmission, directly fills UVC header in image data, achieving zero memcpy**
- **Added usb_osal_thread_schedule_other API for releasing all class threads before releasing class resources, avoiding threads still using class resources after class resources are released**
- **DWC2 device adds DCache functionality, usable for Cortex-M7/ESP32P4**
- **Bouffalo/HPM/ESP/ST/NXP DCache API support**
- CH32 device ISO updates, IP directory reclassification
- CMake, SCons, Kconfig updates
- Use USB_ASSERT_MSG for partial code checking, comprehensive warning fixes
- N32H4/MM32F5 device support
- Default enable CONFIG_USBDEV_ADVANCE_DESC

v1.5.1
---------------------------

- Support using ADB shell under RT-Thread, host serial/device CDC_ACM interfaces with RTDevice framework
- **DWC2 adds multiple USB port configuration functionality with different parameters, e.g., one full-speed and one high-speed, with different FIFO and PHY configurations**
- **EHCI control transfer memory leak when no data phase causes data QTD not to be released**
- **DWC2 reads setup using usbd_get_next_ep0_state to judge, avoiding conflict between setup and EP0 out usage under USB_OTG_DOEPINT_XFRC state**
- SIFLI USB device preliminary support

v1.5.2
---------------------------

- Some bugfixes for RT-Thread components under 1.5.1
- IDF timer OSAL replaced with ESP timer, FreeRTOS timer may fail to start; xTaskCreate replaced with xTaskCreatePinnedToCore for multi-core convenience
- In host enumeration, removed descriptor overflow related ASSERT operations, changed to return error. String descriptor acquisition changed to only get if supported. 2ms delay changed to 10ms because some OS use 100Hz, causing delay invalidation
- **DWC2 EP mult support, split transfer code optimization, modified split-related cache handling**
- **DWC2 halt cannot clear USB_OTG_HCCHAR_EPDIR, reset port uses timeout mechanism to prevent deadlock due to disconnection during enumeration**
- Updated DWC2 AT32, STM32, Kendryte, Espressif glue code
- MUSB for standard IP structure uses independent EP control register groups, not using EPIDX register for control
- Removed all CONFIG_USBDEV_EP_NUM & CONFIG_USBHOST_PIPE_NUM, no longer used because IP itself carries this information or manufacturer SDK provides corresponding macros
- CONFIG_USBHOST_MAX_INTF_ALTSETTINGS defaults to 2 to reduce memory, only UVC and UAC use it (commercial charging), so no need to set it large
- URB interval changed from u8 to u32, maximum support 2^15 * 125us

v1.5.3
---------------------------

- Added mongoose demo
- **Device supports custom EP0 MPS, only supports commercial IPs**
- Host adds UVC bulk support, **interface number matching driver functionality**, **host address allocation changed to cyclic increment mode**, restructured lsusb command
- Host control transfer adds retry mechanism, some devices have unstable communication, retry count references Linux
- **Host RNDIS driver adds non-standard 02/02/ff interface driver matching**
- MUSB IP disables multipoint feature support
- HPMicro, ChipIdea DCache support
- IDF host MSC support
- OTG framework restructured, current port only supports HPMicro
- CI compilation functionality, supports HPMicro/Espressif/BouffaloLab

v1.5.3.99
---------------------------

Bugfix for v1.5.3

v1.6.0
---------------------------

- **Host adds serial framework, unifies all serial-like drivers**
- **Host HID adds report descriptor parsing functionality**
- usbh_initialize adds event callback to notify users of host event changes, usually not needed, can be set to NULL
- Support gamepad device
- Added TI XMC, Infineon Edge E8x port support
- DWC2 adds usbd_dwc2_get_system_clock to replace SystemCoreClock; removes __UNALIGNED_UINT32_READ and __UNALIGNED_UINT32_WRITE macros; setup count set to 1; first setup read moved to USB_OTG_GINTSTS_ENUMDNE interrupt
- DWC2/EHCI adds root hub speed setting

v1.6.1
---------------------------

- Device: **Added the USB auxiliary display driver.**
- Device: **Reworked the DFU driver.**
- Host: **Reworked HID report descriptor parsing.**
- Host: **Changed hub thread shutdown to use a message queue in place of a mutex.**
- Host: **Fixed descriptor length parsing.**
- Port: **HPMicro uses the SUTW semaphore from the ISR for SETUP handling.**
- Port: DWC2 protects host channel frame configuration with a critical section.
- Platform: Added the `rt` prefix to RT-Thread files.
- **Bundled the cherryrb and cherrymp components.**
- Bug fixes and security checks.

v1.7.0
---------------------------

- **Added driver registration APIs so that different USB controller IPs can be used in the same project.**
- **Set the default enumeration thread priority to 29 and the USB application priority to ``CONFIG_USBHOST_PSC_PRIO - 1``. USB application threads run at a higher priority than the enumeration thread to address contention between URB submission and cancellation.**, more details refer to :ref:`host_competition`
- **Fixed security issues and critical-section handling.**, more details refer to :ref:`host_competition`
- **Fixed host resource races among ``usbh_submit_urb()``, ``usbh_kill_urb()``, interrupt handlers, and disconnection. Unified completion, timeout, and cancellation handling in the ``*_urb_waitup()`` paths.**, more details refer to :ref:`host_competition`
- **Changed the host URB endpoint from ``struct usb_endpoint_descriptor`` to ``struct usbh_endpoint`` in preparation for Linux USB and libusb integration.**
- **Moved ``data_toggle`` from the URB to ``struct usbh_endpoint`` in preparation for Linux USB and libusb integration. See** :ref:`host_urb_lifecycle` **for the updated lifetime rules.**
- Device: **Added the CDC NCM class driver.**
- Device: **Added the TMC class driver.**
- Device: **Added USB 3.0 requests and configuration.**
- Device: **Reworked ADB with shell and sync support. ADB now requires an OS.**
- Device: **Added ``usbd_audio_get_volume_range()`` and switched volume reads and writes to ``float``.**
- Device: Added APIs for querying speed and endpoint information.
- Device: **Added POSIX-style ``usb_vfs`` APIs.**
- Device: MSC supports SCSI READ CAPACITY (16) and reports unsupported commands as failed in place of aborting.
- Device: **Added the gs_usb driver.**
- Host: **Reworked the audio driver and APIs. Volume is configured from 0 to 100, and up to eight audio sample rates are supported by default.**
- Host: **Reworked network drivers, added link monitoring, resolved resource races on disconnection, and capped the receive length at 16 KiB.**
- Host: **Added serial RX flow control.**
- Host: **Resolved the resource race between serial disconnection and close.**
- Host: **Consolidated RNDIS response handling in ``usbh_rndis_parse_resp()``.**
- Host: Added Android RNDIS interface class matching for ``0xEF/0x04/0x01``.
- Host: Fixed the missing ``hport->intf`` in the HID API.
- Host: Release the hub port only on disconnect.
- Host: **Release class resources immediately when ``*_connect()`` fails.**
- Host: **Updated HID report parsing to include mouse and keyboard support.**
- Host: **Added support for multiple UVC formats.**
- Host: **Added support for UAC2.0**
- Port: **Added Renesas device support.**
- Port: **Added ESP32-S31 and ESP32-H4 support.**
- Port: **Added N32H49X and N32H7XX USBHS support.**
- Port: **Added N32H4x FSDEV support for N32H47x_48x and N32H49x.**
- Port: **Removed the legacy WCH drivers and reworked USBFS and USBHS host and device support.**
- Port: **Added WCH USB 3.0 device support.**
- Port: **Added DWC2 device descriptor DMA support.**
- Port: Consolidated cache maintenance in ``usbh_submit_urb()``.
- Port: Moved some glue files into vendor-specific directories.
- Port: Fixed EHCI cache maintenance for SETUP packets, QHs, and qTDs.
- Port: **Fixed ``usbd_ep_close()`` for OUT endpoints by asserting global NAK before disabling the endpoint.**
- Port: **Added SiFli-specific MUSB pipe allocation and fixed incorrect EP0 interrupt disabling and FIFO flushing in ``usbh_kill_urb()``.**
- Port: Changed low-level APIs from weak definitions to external declarations so missing implementations are caught at link time.
- Port: **Extended DWC2 and EHCI endpoint interval with hardware scheduling. Earlier releases were limited to intervals of 1 ms or less, and do not need external timers.**
- Port: **DWC2 split transfers skip microframe Y6. See USB 2.0 section 11.18.4, item 1.**
- Port: **DWC2 channel IRQ handling unified into a single function and fixed split hub port configuration issues with multi-level hubs.**
- Port: **Added VHCI support.**
- Port: **Added MUSB master and slave DMA mode support, get endpoint and RAM information from registers.**
- Platform: **Added ZMK support.**
- Platform: **Added support for multiple host MSC devices on Zephyr.**
- Platform: Fixed compatibility with older ESP-IDF FatFs versions.
- Platform: Fixed compatibility with older RT-Thread drivers.
- Platform: **Added ADB shell and sync support for RT-Thread.**
- Platform: **Added libusb support.**
- Platform: **Added usbipd support.**
- **Updated demos to configure full-speed, high-speed, and other-speed support in place of ``CONFIG_USB_HS``.**
- **Video frame descriptor macros now take one frame interval.**
- Added the ``AUDIO_FEEDBACK_TO_BUF_HS_INTERVAL`` and ``AUDIO_FEEDBACK_TO_BUF_FS_INTERVAL`` macros.
- Updated the USB throughput test tools.
- Added WCH, SiFli, and Phytium to CI.
- Fixed issues in the OS abstraction layer.
- Fixed all cppcheck and clang-tidy warnings. Added MISRA-2012 check for cppcheck.
- Added register definitions for cdns2, cdns3, dwc3 and xhci.
