libusb 主机例程
===============

``demo/usb_host.c`` 中的 libusb 例程打印已枚举的设备列表、设备描述符和配置描述符，并读取目标设备的厂商、产品和序列号字符串。

配置和运行
----------

1. 启用 CherryUSB 主机和 libusb 适配层，并确认 ``CONFIG_USBHOST_LIBUSB`` 已定义。编译 ``demo/usb_host.c`` 时定义 ``CONFIG_TEST_USBH_LIBUSB``。HPMicro 测试工程在 ``main.c`` 中定义该宏后包含 ``demo/usb_host.c``。
2. 调用 ``usbh_initialize(busid, reg_base, NULL)`` 启动主机。设备枚举完成后，调用 ``usbh_libusb_demo(vid, pid, bulk_intf, bulk_out, bulk_in)``。目标设备需要在同一接口的默认 alternate setting 提供 bulk OUT 和 bulk IN，并把收到的数据回传给主机。
3. 例程先同步发送并接收一笔，再提交五笔异步 IN 和五笔异步 OUT。每笔 OUT 发送 512 字节的 ``0xAA``，日志打印每笔 IN 的实际长度和十六进制数据。

举例使用 CherryDAP 测试串口功能：

.. code-block:: text

   test_libusb 0x34b7 0x8001 2 0x04 0x83

.. figure:: img/libusb.png

参见 :doc:`../api/api_libusb`。
