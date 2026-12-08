USB CONFIG Description
=======================================

Defaults on this page come from ``cherryusb_config_template.h`` at the repository root. Each project supplies its own ``usb_config.h`` and can adjust it for the controller, memory layout, device count, and class drivers.

General CONFIG
---------------------

CONFIG_USB_PRINTF
^^^^^^^^^^^^^^^^^^^^

Logs use ``printf`` by default, or ``rt_kprintf`` when ``__RTTHREAD__`` is defined. Use a nonblocking implementation that can run in the USB ISR when supplying your own logging function.

CONFIG_USB_DBG_LEVEL
^^^^^^^^^^^^^^^^^^^^^^

Sets the logging level. The template defaults to ``USB_DBG_INFO``.

CONFIG_USB_PRINTF_COLOR_ENABLE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Controls log color printing, enabled by default

CONFIG_USB_DCACHE_ENABLE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Enables cache maintenance in driver paths that use cached DMA buffers. The template leaves it disabled. ``CONFIG_USB_EHCI_DESC_DCACHE_ENABLE`` controls EHCI descriptor cache maintenance separately. The source marks the EHCI QHs, qTDs, and frame list with ``USB_NOCACHE_RAM_SECTION``. The board linker script places them in memory.

CONFIG_USB_ALIGN_SIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The template uses 32-byte alignment with cache maintenance enabled and 4-byte alignment with it disabled. Set the value for your SoC’s cache line and the controller’s DMA alignment requirements.

USB_NOCACHE_RAM_SECTION
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Marks objects that belong in non-cacheable memory. The template uses the ``.noncacheable`` section. Reserve DMA-accessible memory and use the linker script and board memory attributes to maintain coherency.

Device Protocol Stack CONFIG
------------------------------

CONFIG_USBDEV_REQUEST_BUFFER_LEN
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Controls the maximum length of control transfer receive and send buffer, default is 512.

CONFIG_USBDEV_SETUP_LOG_PRINT
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Some older ports retain this macro. The current device core logs the SETUP request on failure, subject to the configured logging level.

CONFIG_USBDEV_DESC_CHECK
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The template retains this macro, but the current device core does not use it. The host core validates the complete configuration descriptor during enumeration.

EP0 control request settings
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

- ``CONFIG_USBDEV_EP0_INDATA_NO_COPY`` lets EP0 IN use the buffer returned by the request handler directly. Disabled by default. When enabled, align the buffer and keep it valid until the transfer completes.
- ``CONFIG_USBDEV_EP0_THREAD`` moves EP0 request handling to a thread. Disabled by default. ``CONFIG_USBDEV_EP0_PRIO`` and ``CONFIG_USBDEV_EP0_STACKSIZE`` default to 4 and 2048 bytes respectively.

CONFIG_USBDEV_TEST_MODE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
Enable or disable USB test mode

CONFIG_USBDEV_MSC_MAX_BUFSIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

MSC data buffer size, 512 bytes by default. Size the buffer for a whole number of logical blocks and at least one block. For example, an SD card can save media operations by transferring multiple blocks at once, and media with 4 KiB logical blocks needs at least 4 KiB. ``CONFIG_USBDEV_MSC_MAX_LUN`` sets the number of logical units. The default is 1, so only LUN 0 is used.

CONFIG_USBDEV_MSC_MANUFACTURER_STRING
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

SCSI INQUIRY vendor string. The template defaults to an empty string.

CONFIG_USBDEV_MSC_PRODUCT_STRING
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

SCSI INQUIRY product string. The template defaults to an empty string.

CONFIG_USBDEV_MSC_VERSION_STRING
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

SCSI INQUIRY version string. The template defaults to ``"0.01"``.

CONFIG_USBDEV_MSC_POLLING
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Lets the application poll for MSC media operations. When enabled, call ``usbd_msc_polling(busid)`` repeatedly from the bare-metal main loop.

CONFIG_USBDEV_MSC_THREAD
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Runs MSC media operations in a worker thread. Disabled by default. With both thread mode and polling disabled, the USB transfer completion path invokes the media read and write callbacks. Choose one execution mode for the project.

CONFIG_USBDEV_MSC_PRIO
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Priority of MSC read/write thread, default is 4. Lower values mean higher priority.

CONFIG_USBDEV_MSC_STACKSIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Stack size of MSC read/write thread, default 2K bytes

CONFIG_USBDEV_RNDIS_RESP_BUFFER_SIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

RNDIS control response buffer size, 156 bytes by default. Size it for the largest response returned by the driver.

CONFIG_USBDEV_RNDIS_ETH_MAX_FRAME_SIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

RNDIS transfer buffer size including the RNDIS message header, 1580 bytes by default.

CONFIG_USBDEV_RNDIS_VENDOR_ID
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

RNDIS vendor ID. The template defaults to ``0x0000ffff``.

CONFIG_USBDEV_RNDIS_VENDOR_DESC
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

RNDIS vendor description. The template defaults to ``"CherryUSB"``.

CONFIG_USBDEV_RNDIS_USING_LWIP
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Enables the RNDIS lwIP interface. The template enables it by default. ``CONFIG_USBDEV_CDC_ECM_USING_LWIP`` is the equivalent option for CDC ECM.

Host Protocol Stack CONFIG
----------------------------

The following parameters determine the maximum number of supported external hubs, interfaces, endpoints per interface, and altsetting counts. Changing these values affects RAM size, it's recommended to adjust according to actual requirements.

.. code-block:: C

    #define CONFIG_USBHOST_MAX_RHPORTS          1
    #define CONFIG_USBHOST_MAX_EXTHUBS          1
    #define CONFIG_USBHOST_MAX_EHPORTS          4
    #define CONFIG_USBHOST_MAX_INTERFACES       8
    #define CONFIG_USBHOST_MAX_INTF_ALTSETTINGS 2
    #define CONFIG_USBHOST_MAX_ENDPOINTS        4

The following parameters determine the maximum number of supported class drivers. Changing these values affects RAM size, it's recommended to adjust according to actual requirements.

.. code-block:: C

    #define CONFIG_USBHOST_MAX_SERIAL_CLASS  4
    #define CONFIG_USBHOST_MAX_HID_CLASS     4
    #define CONFIG_USBHOST_MAX_MSC_CLASS     2
    #define CONFIG_USBHOST_MAX_AUDIO_CLASS   1
    #define CONFIG_USBHOST_MAX_VIDEO_CLASS   1

CONFIG_USBHOST_PSC_PRIO
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Priority of host plug/unplug thread, default is 29. Lower values mean higher priority.

CONFIG_USBHOST_PSC_STACKSIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Stack size of host plug/unplug thread, default 2K bytes

CONFIG_USBHOST_NET_PRIO
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Host application thread priority, default 20. Lower values mean higher priority. Currently used by the internal ECM, NCM, RNDIS, ASIX and RTL8152 threads; it must have higher priority than the host plug/unplug thread.

CONFIG_USBHOST_NET_STACKSIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Host application thread stack size, default 2048 bytes (2K).

CONFIG_USBHOST_REQUEST_BUFFER_LEN
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Internal host EP0 request buffer size, 512 bytes by default. Enumeration also uses this buffer to read the configuration descriptor.

CONFIG_USBHOST_CONTROL_TRANSFER_TIMEOUT
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Timeout for control transfer send or receive, default 500 ms

CONFIG_USBHOST_MSC_TIMEOUT
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Transfer timeout for MSC reads and writes, 5000 ms by default.

Controller Configuration
------------------------

- ``CONFIG_USBDEV_MAX_BUS`` and ``CONFIG_USBHOST_MAX_BUS`` set the number of device and host buses respectively. Both default to 1.
- To use different controller drivers in the same project, set ``CONFIG_USBDEV_MULT_DC`` for device mode or ``CONFIG_USBHOST_MULT_HC`` for host mode. Bind the driver before initializing the bus with ``usbd_register_dc_driver()`` or ``usbh_register_hc_driver()``, respectively.
- EHCI uses ``CONFIG_USB_EHCI_FRAME_LIST_SIZE``, ``CONFIG_USB_EHCI_QH_NUM``, and ``CONFIG_USB_EHCI_QTD_NUM`` to configure its frame list and descriptor pools. For isochronous transfers, enable ``CONFIG_USB_EHCI_ISO`` and set ``CONFIG_USB_EHCI_ITD_NUM`` as needed.
- ``CONFIG_USB_DWC2_DMA_ENABLE`` and ``CONFIG_USB_DWC2_DEV_DESC_DMA_ENABLE`` select DWC2 device buffer DMA and descriptor DMA respectively.
