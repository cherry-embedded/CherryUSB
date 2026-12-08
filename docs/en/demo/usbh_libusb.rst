libusb Host Demo
================

The libusb example in ``demo/usb_host.c`` prints the enumerated device list, device descriptors, and configuration descriptors, then reads the target device's manufacturer, product, and serial number strings.

Setup and execution
-------------------

1. Enable the CherryUSB host and the libusb adapter, and ensure that ``CONFIG_USBHOST_LIBUSB`` is defined. Define ``CONFIG_TEST_USBH_LIBUSB`` for the translation unit that compiles ``demo/usb_host.c``. The HPMicro test project defines this macro in ``main.c`` before including ``demo/usb_host.c``.
2. Start the host with ``usbh_initialize(busid, reg_base, NULL)``. After enumeration, call ``usbh_libusb_demo(vid, pid, bulk_intf, bulk_out, bulk_in)``. The target device must provide bulk OUT and bulk IN endpoints on the same interface's default alternate setting and echo the received data.
3. The demo sends and receives once synchronously, then submits five asynchronous IN and five asynchronous OUT transfers. Each OUT transfer sends 512 bytes of ``0xAA``. The log shows the actual length and hexadecimal data of each IN transfer.

for example, to test the serial port function with CherryDAP:

.. code-block:: text

   test_libusb 0x34b7 0x8001 2 0x04 0x83

.. figure:: img/libusb.png

See :doc:`../api/api_libusb`.
