Commercial Support
============================================

The following products and services are available commercially. The table lists selected prices. For other products or support, contact 1203593632@qq.com.

.. list-table:: CherryUSB Pricing
    :widths: 10 10 10 10
    :header-rows: 1

    * - Product
      - Description
      - Price
      - License
    * - Host UVC & UAC with EHCI driver
      - Host UAC/UVC framework, EHCI isochronous driver, and reference examples
      - RMB 20,000 for the library or RMB 30,000 for source code, excluding tax
      - Royalty-free
    * - Host UVC & UAC with DWC2 driver
      - Host UAC/UVC framework, DWC2 isochronous driver, and reference examples
      - RMB 10,000 for the library or RMB 15,000 for source code, excluding tax
      - Royalty-free
    * - Host UVC & UAC with MUSB driver
      - Host UAC/UVC framework, MUSB isochronous driver, and reference examples
      - RMB 10,000 for the library or RMB 15,000 for source code, excluding tax
      - Royalty-free
    * - OHCI Host Driver
      - OHCI host controller driver
      - RMB 5,000 for the library or RMB 10,000 for source code, excluding tax
      - Royalty-free
    * - DWC2 Host Descriptor Mode Driver
      - DWC2 host controller driver for descriptor DMA mode
      - RMB 20,000 for the library or RMB 30,000 for source code, excluding tax
      - Royalty-free
    * - MTP Device Class Driver
      - MTP driver with virtual file system and FatFs examples
      - RMB 5,000 for the library or RMB 10,000 for source code, excluding tax
      - Royalty-free

- OHCI Driver

.. figure:: img/ohci.png

- ISO driver and UAC/UVC framework in EHCI IP, used with host UVC & UAC classes (this part is open source). Supports bulk and isochronous transfers, with one, two, or three packets per microframe in isochronous mode, and MJPEG and YUV cameras

.. figure:: img/ehci_hostuvc1.png
.. figure:: img/ehci_hostuvc2.png
.. figure:: img/ehci_hostuvc3.png

Demonstrates USB Host UVC driver with 648 * 480 YUV camera. FPS 30.

.. figure:: img/usbhost_uvc.gif

- ISO driver and UAC/UVC framework in DWC2 IP, used with host UVC & UAC classes (this part is open source). Supports bulk and isochronous transfers, with one, two, or three packets per microframe in isochronous mode, and MJPEG and YUV cameras

.. figure:: img/dwc2_hostuvc1.png
.. figure:: img/dwc2_hostuvc2.png
.. figure:: img/dwc2_hostuvc3.png
.. figure:: img/dwc2_hostuac.png

- ISO driver and UAC/UVC framework in MUSB IP, used with host UVC & UAC classes (this part is open source). Supports bulk and isochronous transfers and MJPEG and YUV cameras. MUSB requires the standard Mentor Graphics IP

- Device MTP class driver, supports multiple files and folders, supports MCU-side file addition/deletion and synchronization with PC

.. figure:: img/mtpdev.png

- USB network class high-performance version optimization, includes CDC-NCM, CDC-RNDIS, proprietary class drivers (supports multi-packet transmission and reception), RNDIS example shown below

.. figure:: img/rndistx.png
.. figure:: img/rndisrx.png

- Host DFU driver support
- Host USB/IP support

- Customized class driver or IP driver adaptation
- Technical support services
