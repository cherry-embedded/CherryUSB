USB/IP server
=============

本工程用 CherryUSB Host 枚举插在板子 USB Host 口上的设备，再通过 ``platform/usbipd`` 和 lwIP TCP socket 将设备导出。服务端监听 TCP 3240，启动后等待板端执行 ``bind``。USB0 上的直连设备和外接 Hub 下游设备都可单独绑定，也可以同时绑定多个设备。当前每次允许一个客户端导入一个设备，支持 Control、Bulk 和 Interrupt。

构建
----

在 ``tests/usbip_server`` 目录运行以下命令。

.. code-block:: sh

   cmake -S . -B build -GNinja -DBOARD=hpm6800evk -DHPM_BUILD_TYPE=flash_sdram_xip -DCMAKE_BUILD_TYPE=debug
   cmake --build build

烧录 ``build/output/demo.bin``。板载 UART 波特率为 115200，可通过 CherrySH 的 ``lsusb -t`` 查看板端枚举结果。默认 IPv4 地址为 ``192.168.100.10/24``。可通过 CMake 选项 ``-DIP0_CONFIG=...``、``-DNETMASK0_CONFIG=...``、``-DGW0_CONFIG=...`` 修改，或开启 ``-DLWIP_DHCP=ON``。

板端命令
--------

.. code-block:: text

   usbipd status
   usbipd bind 1-1.2
   usbipd unbind 1-1.2

``status`` 列出已枚举设备的 busid、绑定状态和客户端状态。直连设备的 busid 为 ``1-1``。上例的 ``1-1.2`` 表示 USB0 根端口上的 Hub 的第 2 个下游端口。用 ``bind`` 发布已枚举的设备，用 ``unbind`` 撤销导出并断开对应客户端。拔掉设备后会清除该设备的绑定，重新插入后需再次执行 ``bind``。

Linux 客户端验证
----------------

插入键鼠或 U 盘，等待板端 USB 枚举完成，再通过 ``usbipd status`` 查看 busid 并执行 ``usbipd bind <busid>``。Linux 主机需要 USB/IP 用户空间工具和 ``vhci-hcd`` 驱动。下面以直连设备 ``1-1`` 为例。

.. code-block:: sh

   sudo modprobe vhci-hcd
   usbip list -r 192.168.100.10
   sudo usbip attach -r 192.168.100.10 -b 1-1
   usbip port
   lsusb -t

操作键鼠或读取 U 盘，随后以 ``usbip port`` 输出中的本地端口号执行 ``sudo usbip detach -p <port>``。也可拔掉板端物理设备，观察客户端断连。

服务端使用设备已枚举的配置，并支持该配置内的 alternate setting。固件通过 ``CONFIG_USBHOST_USBIPD_URBS`` 和 ``CONFIG_USBHOST_USBIPD_MAX_TRANSFER`` 配置请求槽数量和每笔最大传输长度，默认分别为 32 和 4 KiB。

下面演示接入 FT232 测试回环功能：

.. figure:: img/usbip_server.png