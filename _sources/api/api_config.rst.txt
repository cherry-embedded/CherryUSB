USB CONFIG 说明
=========================

本页默认值来自仓库根目录的 ``cherryusb_config_template.h``。工程使用自己的 ``usb_config.h``，可按控制器、内存布局、设备数量和类驱动调整配置。

通用 CONFIG
---------------------

CONFIG_USB_PRINTF
^^^^^^^^^^^^^^^^^^^^

日志输出默认使用 ``printf``，定义 ``__RTTHREAD__`` 时使用 ``rt_kprintf``。自定义输出函数时，使用可在 USB ISR 中执行的非阻塞实现。

CONFIG_USB_DBG_LEVEL
^^^^^^^^^^^^^^^^^^^^^^

控制日志级别，模板默认使用 ``USB_DBG_INFO``。

CONFIG_USB_PRINTF_COLOR_ENABLE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

控制 log 颜色打印，默认开启

CONFIG_USB_DCACHE_ENABLE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

为访问可缓存 DMA 缓冲区的驱动路径启用 cache 维护，模板默认关闭。EHCI 的描述符维护由 ``CONFIG_USB_EHCI_DESC_DCACHE_ENABLE`` 单独控制。EHCI 的 QH、qTD 和帧表在源码中标记为 ``USB_NOCACHE_RAM_SECTION``，由板级链接脚本安排内存。

CONFIG_USB_ALIGN_SIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

模板在开启 cache 维护时使用 32 字节对齐，关闭时使用 4 字节对齐。工程按 SoC 的 cache line 和控制器的 DMA 要求设置。

USB_NOCACHE_RAM_SECTION
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

用于标记应放入非缓存内存的对象，模板使用 ``.noncacheable`` 段。预留 DMA 可访问的内存，由链接脚本和板级内存属性提供所需的一致性。

设备协议栈 CONFIG
---------------------

CONFIG_USBDEV_REQUEST_BUFFER_LEN
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

控制传输接收和发送的 buffer 最大长度，默认是 512。

CONFIG_USBDEV_DESC_CHECK
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

模板保留此宏，当前设备 Core 仍未使用。主机 Core 在枚举时检查完整配置描述符。

EP0 控制请求配置
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

- ``CONFIG_USBDEV_EP0_INDATA_NO_COPY`` 使 EP0 IN 直接使用请求处理函数返回的数据缓冲区，模板默认关闭。启用时，缓冲区应对齐并保持有效直到传输完成。
- ``CONFIG_USBDEV_EP0_THREAD`` 将 EP0 请求处理移到线程，模板默认关闭。线程优先级和栈大小分别由 ``CONFIG_USBDEV_EP0_PRIO`` 和 ``CONFIG_USBDEV_EP0_STACKSIZE`` 指定，默认分别为 4 和 2048 字节。

CONFIG_USBDEV_TEST_MODE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
使能或者关闭 usb test mode

CONFIG_USBDEV_MSC_MAX_BUFSIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

MSC 数据缓冲区大小，模板默认 512 字节。按介质的逻辑块大小配置为可容纳至少一个完整块的整数倍。例如，向 SD 卡一次读写多个块可减少介质操作次数；以 4 KiB 为逻辑块的介质至少配置 4 KiB。逻辑单元数量由 ``CONFIG_USBDEV_MSC_MAX_LUN`` 指定，默认 1，即只使用 LUN 0。

CONFIG_USBDEV_MSC_MANUFACTURER_STRING
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

SCSI INQUIRY 的厂商字符串，模板默认空字符串。

CONFIG_USBDEV_MSC_PRODUCT_STRING
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

SCSI INQUIRY 的产品字符串，模板默认空字符串。

CONFIG_USBDEV_MSC_VERSION_STRING
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

SCSI INQUIRY 的版本字符串，模板默认 ``"0.01"``。

CONFIG_USBDEV_MSC_POLLING
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

让应用轮询执行 MSC 介质操作。启用后，在裸机主循环中反复调用 ``usbd_msc_polling(busid)``。

CONFIG_USBDEV_MSC_THREAD
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

将 MSC 介质操作放到工作线程中，模板默认关闭。线程和轮询均关闭时，介质读写回调由 USB 传输完成路径执行。配置工程时选择一种执行方式。

CONFIG_USBDEV_MSC_PRIO
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

MSC 读写线程的优先级，默认是 4，数值越小，优先级越高

CONFIG_USBDEV_MSC_STACKSIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

MSC 读写线程的堆栈大小，默认 2K 字节

CONFIG_USBDEV_RNDIS_RESP_BUFFER_SIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

RNDIS 控制响应缓冲区大小，模板默认 156 字节。调整时按驱动返回的最大响应长度配置。

CONFIG_USBDEV_RNDIS_ETH_MAX_FRAME_SIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

RNDIS 数据传输缓冲区大小，包含 RNDIS 消息头，模板默认 1580 字节。

CONFIG_USBDEV_RNDIS_VENDOR_ID
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

RNDIS 厂商 ID，模板默认 ``0x0000ffff``。

CONFIG_USBDEV_RNDIS_VENDOR_DESC
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

RNDIS 厂商描述字符串，模板默认 ``"CherryUSB"``。

CONFIG_USBDEV_RNDIS_USING_LWIP
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

启用 RNDIS 的 lwIP 接口，模板默认开启。``CONFIG_USBDEV_CDC_ECM_USING_LWIP`` 对应 CDC ECM。

主机协议栈 CONFIG
---------------------

以下参数决定了支持的最大外部hub数量，接口数，每个接口的端点数和 altsetting 数量，更改此值会影响 ram 的大小，建议根据实际情况更改。

.. code-block:: C

    #define CONFIG_USBHOST_MAX_RHPORTS          1
    #define CONFIG_USBHOST_MAX_EXTHUBS          1
    #define CONFIG_USBHOST_MAX_EHPORTS          4
    #define CONFIG_USBHOST_MAX_INTERFACES       8
    #define CONFIG_USBHOST_MAX_INTF_ALTSETTINGS 2
    #define CONFIG_USBHOST_MAX_ENDPOINTS        4

以下参数决定了支持的 class 数目，更改此值会影响 ram 的大小，建议根据实际情况更改。

.. code-block:: C

    #define CONFIG_USBHOST_MAX_SERIAL_CLASS  4
    #define CONFIG_USBHOST_MAX_HID_CLASS     4
    #define CONFIG_USBHOST_MAX_MSC_CLASS     2
    #define CONFIG_USBHOST_MAX_AUDIO_CLASS   1
    #define CONFIG_USBHOST_MAX_VIDEO_CLASS   1

CONFIG_USBHOST_PSC_PRIO
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

主机插拔线程的优先级，默认是 29，数值越小，优先级越高

CONFIG_USBHOST_PSC_STACKSIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

主机插拔线程的堆栈大小，默认 2K 字节

CONFIG_USBHOST_NET_PRIO
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

主机应用线程的优先级，默认是 20，数值越小，优先级越高。当前用于 ECM、NCM、RNDIS、ASIX 和 RTL8152 内部线程，需要高于主机插拔线程的优先级。

CONFIG_USBHOST_NET_STACKSIZE
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

主机应用线程的堆栈大小，默认 2048 字节（2K）。

CONFIG_USBHOST_REQUEST_BUFFER_LEN
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

主机 Core 内部的 EP0 请求缓冲区大小，模板默认 512 字节。枚举读取配置描述符也使用该缓冲区。

CONFIG_USBHOST_CONTROL_TRANSFER_TIMEOUT
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

控制传输发送或者接收的超时时间，默认 500 ms

CONFIG_USBHOST_MSC_TIMEOUT
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

MSC 读写使用的传输超时参数，模板默认 5000 ms。

控制器 CONFIG
---------------------

- ``CONFIG_USBDEV_MAX_BUS`` 和 ``CONFIG_USBHOST_MAX_BUS`` 分别设置设备和主机的总线数量，模板均默认 1。
- 同一工程使用不同控制器驱动时，设备端配置 ``CONFIG_USBDEV_MULT_DC``，主机端配置 ``CONFIG_USBHOST_MULT_HC``。初始化总线前分别调用 ``usbd_register_dc_driver()`` 或 ``usbh_register_hc_driver()`` 绑定驱动。
- EHCI 使用 ``CONFIG_USB_EHCI_FRAME_LIST_SIZE``、``CONFIG_USB_EHCI_QH_NUM`` 和 ``CONFIG_USB_EHCI_QTD_NUM`` 配置帧表和描述符池。需要等时传输时开启 ``CONFIG_USB_EHCI_ISO``，并按需求设置 ``CONFIG_USB_EHCI_ITD_NUM``。
- ``CONFIG_USB_DWC2_DMA_ENABLE`` 和 ``CONFIG_USB_DWC2_DEV_DESC_DMA_ENABLE`` 分别用于 DWC2 设备端的缓冲区 DMA 和描述符 DMA 模式。
