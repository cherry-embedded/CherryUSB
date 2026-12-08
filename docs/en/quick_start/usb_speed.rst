USB Throughput Testing
======================

The USB throughput test tools measure read and write performance under different conditions and generate test reports.

libusb test
-----------

Use ``test_cdc_speed.c`` with ``libusb_winusb_device_for_speed.c``. This test requires the libusb headers and library. Use the WinUSB example on the device. Using CDC ACM with libusb requires switching the device driver on the host.

The repository includes a prebuilt ``test_cdc_speed.exe``. To build it yourself and run transmit and receive tests on Windows, use these commands.

.. code-block:: powershell

    gcc -O2 -o test_cdc_speed.exe .\test_cdc_speed.c .\libusb-1.0.dll.a -I. -lm
    .\test_cdc_speed.exe --vendor 0xFFFF --product 0xFFFF --interface 0 --mode tx --chunk-length 4M
    .\test_cdc_speed.exe --vendor 0xFFFF --product 0xFFFF --interface 0 --mode rx --chunk-length 4M

Python test
-----------

``test_cdc_speed.py`` requires pySerial.

.. code-block:: powershell

    python test_cdc_speed.py --port COM6 --mode tx --chunk-length 4M
    python test_cdc_speed.py --port COM6 --mode rx --chunk-length 4M

.. note:: Python transmit throughput is close to libusb. Receive throughput is slightly lower because pySerial buffers the received data, adding a copy.
