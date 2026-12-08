USB/IP Client
======================

This demo uses CherryUSB Host to attach devices exported from a Linux host running ``usbipd``. The client connects to the server through lwIP TCP sockets. It supports control, bulk, and interrupt transfers.

Build
-----

Run the following commands from ``tests/usbip_client``.

.. code-block:: sh

   cmake -S . -B build -GNinja -DBOARD=hpm6800evk -DHPM_BUILD_TYPE=flash_sdram_xip -DCMAKE_BUILD_TYPE=debug;cmake --build build

Flash ``build/output/demo.bin`` and open the board's console UART at **115200 baud**. The default IPv4 address is ``192.168.100.10/24``, and the gateway is ``192.168.100.1``. Set ``-DIP0_CONFIG=...``, ``-DNETMASK0_CONFIG=...``, and ``-DGW0_CONFIG=...`` when configuring CMake to change the static address, or enable DHCP with ``-DLWIP_DHCP=ON``.

Test from the serial console
----------------------------

Export the test devices from a Linux host running ``usbipd``. If the keyboard or mouse has bus ID ``1-2`` and the USB flash drive has bus ID ``1-3``, run ``usbip bind -b 1-2`` and ``usbip bind -b 1-3`` on that host. The following commands use ``192.168.100.8`` as the server address.

.. code-block:: text

   usbip list 192.168.100.8
   usbip attach 1 192.168.100.8 1-2
   usbip attach 2 192.168.100.8 1-3
   lsusb -t
   usbip detach 1
   usbip detach 2

You can specify a TCP port as the last argument to ``list`` and ``attach``. The default is 3240.

- **Control** After attaching a device, look for ``USB/IP port N configured`` and check the enumeration result with ``lsusb -t``.
- **Interrupt** Use the remote keyboard or mouse and check the HID report length and its first eight bytes.
- **Bulk** Attach a USB flash drive and look for ``USB/IP MSC port N read LBA 0 (... bytes)``. The test performs SCSI initialization and reads one sector.
- **Disconnect and reattach** Wait for the console to print ``USB/IP port N disconnected`` before reattaching on the same port. You can also unplug the device from the server to check the disconnect event on the board.

.. figure:: img/usbip_client.png

