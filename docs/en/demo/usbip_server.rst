USB/IP Server
=============

This demo uses CherryUSB Host to enumerate devices plugged into the board's USB Host port. It exports them through ``platform/usbipd`` using lwIP TCP sockets. The server listens on TCP port 3240 and waits for a ``bind`` command on the board. You can bind devices connected directly to USB0 or through an external hub, and keep multiple devices bound at the same time. One client can import one device at a time. The server supports control, bulk, and interrupt transfers.

Build
-----

Set ``HPM_SDK_BASE`` and ``GNURISCV_TOOLCHAIN_PATH`` in your environment and run the following commands from ``tests/usbip_server``.

.. code-block:: sh

   cmake -S . -B build -GNinja -DBOARD=hpm6800evk -DHPM_BUILD_TYPE=flash_sdram_xip -DCMAKE_BUILD_TYPE=debug
   cmake --build build

Flash ``build/output/demo.bin`` and open the board's console UART at 115200 baud. Run ``lsusb -t`` in CherrySH to check enumeration on the board. The default IPv4 address is ``192.168.100.10/24``. Set ``-DIP0_CONFIG=...``, ``-DNETMASK0_CONFIG=...``, and ``-DGW0_CONFIG=...`` when configuring CMake to change the static network settings, or enable DHCP with ``-DLWIP_DHCP=ON``.

Board commands
--------------

.. code-block:: text

   usbipd status
   usbipd bind 1-1.2
   usbipd unbind 1-1.2

``status`` lists each enumerated device's bus ID, binding status, and client status. A device connected directly has bus ID ``1-1``. In the example, ``1-1.2`` identifies a device on downstream port 2 of a hub attached to the USB0 root port. Use ``bind`` to export an enumerated device and ``unbind`` to withdraw the export and disconnect its client. Unplugging a device clears its binding. Run ``bind`` again after reconnecting it.

Test with a Linux client
------------------------

Plug in a keyboard, mouse, or USB flash drive and wait for the board to enumerate it. Run ``usbipd status`` to find its bus ID, then run ``usbipd bind <busid>``. The Linux host needs the USB/IP userspace tools and the ``vhci-hcd`` driver. The following example uses a directly connected device with bus ID ``1-1``.

.. code-block:: sh

   sudo modprobe vhci-hcd
   usbip list -r 192.168.100.10
   sudo usbip attach -r 192.168.100.10 -b 1-1
   usbip port
   lsusb -t

Use the keyboard or mouse, or read from the USB flash drive. To detach, run ``sudo usbip detach -p <port>`` with the local port number shown by ``usbip port``. You can also unplug the physical device from the board to check that the client disconnects.

The server uses the configuration selected during enumeration and supports alternate settings within that configuration. ``CONFIG_USBHOST_USBIPD_URBS`` sets the number of request slots, which defaults to 32. ``CONFIG_USBHOST_USBIPD_MAX_TRANSFER`` sets the maximum length per transfer, which defaults to 4 KiB.

For example, the following shows a loopback test with an FT232 device:

.. figure:: img/usbip_server.png
