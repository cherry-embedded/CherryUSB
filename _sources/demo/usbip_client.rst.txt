USB/IP client
======================

本工程使用 CherryUSB Host 连接运行 ``usbipd`` 的 Linux 主机导出的设备。客户端通过 lwIP TCP socket 连接服务端，支持 Control、Bulk 和 Interrupt 传输。

构建
----

在 ``tests/usbip_client`` 目录运行。

.. code-block:: sh

   cmake -S . -B build -GNinja -DBOARD=hpm6800evk -DHPM_BUILD_TYPE=flash_sdram_xip -DCMAKE_BUILD_TYPE=debug;cmake --build build

烧录 ``build/output/demo.bin``，打开板载 console UART，波特率 **115200**。默认 IPv4 为 ``192.168.100.10/24``，网关为 ``192.168.100.1``。可在 CMake 配置中指定 ``-DIP0_CONFIG=...``、``-DNETMASK0_CONFIG=...``、``-DGW0_CONFIG=...``，或开启 ``-DLWIP_DHCP=ON``。

串口测试
--------

在运行 ``usbipd`` 的 Linux 机器上导出测试设备。例如，若键鼠的远端 busid 为 ``1-2``、U 盘为 ``1-3``，可分别用 ``usbip bind -b 1-2`` 和 ``usbip bind -b 1-3`` 导出。下面以服务端 IPv4 ``192.168.100.8`` 为例。

.. code-block:: text

   usbip list 192.168.100.8
   usbip attach 1 192.168.100.8 1-2
   usbip attach 2 192.168.100.8 1-3
   lsusb -t
   usbip detach 1
   usbip detach 2

``list`` 和 ``attach`` 的末尾可以加上 TCP 端口，默认是 3240。

- **Control** 挂载后观察 ``USB/IP port N configured``，并用 ``lsusb -t`` 查看枚举结果。
- **Interrupt** 操作远端键盘或鼠标，观察 HID 报告长度和前 8 字节。
- **Bulk** 挂载 U 盘，观察 ``USB/IP MSC port N read LBA 0 (... bytes)``。测试会执行 SCSI 初始化和一次只读扇区读取。
- **断连与重挂载** 等到串口输出 ``USB/IP port N disconnected`` 后，可在同一端口重新挂载。也可断开服务端 USB 设备，观察板端的断连事件。

.. figure:: img/usbip_client.png

