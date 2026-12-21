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
    * - Host UVC & UAC framework
      - Includes host UAC/UVC framework and corresponding reference examples
      - Library 7K RMB OR Source Code 15K RMB (tax excluded)
      - Royalty-free
    * - EHCI ISO driver
      - EHCI ISO driver, no special usage examples
      - Library 7K RMB OR Source Code 15K RMB (tax excluded)
      - Royalty-free
    * - DWC2 Host Buffer DMA ISO driver
      - DWC2 Host Buffer DMA ISO driver, no special usage examples
      - Library 7K RMB OR Source Code 15K RMB (tax excluded)
      - Royalty-free
    * - MUSB Host ISO driver
      - MUSB Host ISO driver, no special usage examples
      - Library 7K RMB OR Source Code 15K RMB (tax excluded)
      - Royalty-free
    * - OHCI Host driver
      - OHCI Host driver, no special usage examples
      - Library 7K RMB OR Source Code 15K RMB (tax excluded)
      - Royalty-free
    * - CDNS2 Host driver
      - CDNS2 Host driver, no special usage examples
      - Library 1W RMB OR Source Code 20K RMB (tax excluded)
      - Royalty-free
    * - XHCI Host driver
      - XHCI Host driver, no special usage examples
      - Library 20K RMB OR Source Code 30K RMB (tax excluded)
      - Royalty-free
    * - DWC2 Host Desc mode Driver
      - DWC2 Host Descriptor mode driver, no special usage examples
      - Library 10K RMB OR Source Code 20K RMB (tax excluded)
      - Royalty-free
    * - MTP Device Class Driver
      - MTP driver, with corresponding reference examples (including virtual file system example, FATFS file system example)
      - Library 7K RMB OR Source Code 15K RMB (tax excluded)
      - Royalty-free
    * - MTP Host Class Driver
      - MTP driver, with corresponding reference examples (including virtual file system example, FATFS file system example)
      - Library 7K RMB OR Source Code 15K RMB (tax excluded)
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
