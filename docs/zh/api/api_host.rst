主机协议栈
=========================

关于主机协议栈中结构体的命名、分类、成员组成，参考下面这两张图：

.. figure:: img/api_host1.png
.. figure:: img/api_host2.png

CORE
-----------------

CLASS 驱动信息结构体
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_class_info {
        uint8_t match_flags;           /* Used for product specific matches; range is inclusive */
        uint8_t bInterfaceClass;       /* Base device class code */
        uint8_t bInterfaceSubClass;    /* Sub-class, depends on base class. Eg. */
        uint8_t bInterfaceProtocol;    /* Protocol, depends on base class. Eg. */
        uint8_t bInterfaceNumber;      /* Interface number */
        const uint16_t (*id_table)[2]; /* List of Vendor/Product ID pairs */
        const struct usbh_class_driver *class_driver;
    };

端点结构体
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_endpoint {
        struct usb_endpoint_descriptor ep_desc;
        usb_dlist_t urb_list;
        uint8_t data_toggle;
    };

使用软件 data toggle 的 HCD 将状态保存在端点，同一端点的多笔 URB 通过同一个 ``usbh_endpoint`` 沿用该状态。

清除端点 HALT 成功后，Core 根据包含方向位的端点地址将 toggle 重置为 DATA0。例如，清除 ``0x81`` 的 HALT 只重置 EP1 IN。成功设置 alternate setting 或配置后，Core 分别重置对应接口或配置中的端点 toggle。

接口备用结构体
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_interface_altsetting {
        struct usb_interface_descriptor intf_desc;
        struct usbh_endpoint ep[CONFIG_USBHOST_MAX_ENDPOINTS];
    };

接口结构体
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_interface {
        char devname[CONFIG_USBHOST_DEV_NAMELEN];
        struct usbh_class_driver *class_driver;
        void *priv;
        struct usbh_interface_altsetting altsetting[CONFIG_USBHOST_MAX_INTF_ALTSETTINGS];
        uint8_t altsetting_num;
    };

配置结构体
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_configuration {
        struct usb_configuration_descriptor config_desc;
        struct usbh_interface intf[CONFIG_USBHOST_MAX_INTERFACES];
    };

hubport 结构体
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_hubport {
        bool connected;   /* True: device connected; false: disconnected */
        uint8_t port;     /* Hub port index */
        uint8_t dev_addr; /* device address */
        uint8_t speed;    /* device speed */
        uint8_t depth;    /* distance from root hub */
        uint8_t route;    /* route string */
        uint8_t slot_id;  /* slot id */
        struct usb_device_descriptor device_desc;
        struct usbh_configuration config;
        const char *iManufacturer;
        const char *iProduct;
        const char *iSerialNumber;
        uint8_t *raw_config_desc;
        struct usb_setup_packet *setup;
        struct usbh_hub *parent;
        struct usbh_hub *self; /* if this hubport is a hub */
        struct usbh_bus *bus;
        struct usbh_endpoint ep0;
        struct usbh_urb ep0_urb;
        usb_osal_mutex_t mutex;
    };

hub 结构体
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_hub {
        bool connected;
        bool is_roothub;
        uint8_t index;
        uint8_t hub_addr;
        uint8_t speed;
        uint8_t nports;
        uint8_t powerdelay;
        uint8_t tt_think;
        bool ismtt;
        struct usb_hub_descriptor hub_desc; /* USB 2.0 only */
        struct usb_hub_ss_descriptor hub_ss_desc; /* USB 3.0 only */
        struct usbh_hubport child[CONFIG_USBHOST_MAX_EHPORTS];
        struct usbh_hubport *parent;
        struct usbh_bus *bus;
        struct usbh_endpoint *intin;
        struct usbh_urb intin_urb;
        uint8_t *int_buffer;
    };

usbh_initialize
""""""""""""""""""""""""""""""""""""

``usbh_initialize`` 用来初始化 usb 主机协议栈，包括：初始化 usb 主机控制器，创建 roothub 设备，创建 hub 检测线程。

.. code-block:: C

    typedef void (*usbh_event_handler_t)(uint8_t busid, uint8_t hub_index, uint8_t hub_port, uint8_t intf, uint8_t event);
    int usbh_initialize(uint8_t busid, uintptr_t reg_base, usbh_event_handler_t event_handler);

- **busid** 总线编号，范围为 0 到 ``CONFIG_USBHOST_MAX_BUS - 1``
- **reg_base**  hcd 寄存器基地址
- **event_handler**  host 事件回调函数，可以为NULL
- **return** 返回 0 表示已启动主机初始化。后续的设备配置和接口启动通过事件回调通知。

回调中的 ``hub_index`` 和 ``hub_port`` 标识设备所在端口。``USBH_EVENT_DEVICE_CONFIGURED`` 表示设备已配置，``USBH_EVENT_INTERFACE_START`` 和 ``USBH_EVENT_INTERFACE_STOP`` 分别通知指定接口启动和停止。

停止总线与查询端口
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    int usbh_deinitialize(uint8_t busid);
    struct usbh_hubport *usbh_find_hubport(uint8_t busid, uint8_t hub_index, uint8_t hub_port);
    uint8_t usbh_get_hport_active_config_index(struct usbh_hubport *hport);

``usbh_deinitialize()`` 停止指定总线并释放主机资源。``usbh_find_hubport()`` 按总线、Hub 和端口编号查找设备，找不到时返回 ``NULL``。``usbh_get_hport_active_config_index()`` 是枚举期间选择配置描述符索引的弱函数，默认返回 0。

usbh_find_class_instance
""""""""""""""""""""""""""""""""""""

``usbh_find_class_instance`` 根据注册的 class 名称查找对应的 class 结构体句柄。

.. code-block:: C

    void *usbh_find_class_instance(const char *devname);

- **devname** 类驱动注册的设备名
- **return** 对应的 class 实例指针，找不到时返回 ``NULL``

usbh_control_transfer
""""""""""""""""""""""""""""""""""""

``usbh_control_transfer()`` 在线程中向已连接设备的 EP0 发送同步控制请求。同一设备的控制请求由 Core 串行执行。

.. code-block:: C

    int usbh_control_transfer(struct usbh_hubport *hport, struct usb_setup_packet *setup, uint8_t *buffer);

- **hport**  hubport 结构体句柄
- **setup**  控制传输请求结构体指针
- **buffer** 数据阶段缓冲区，容量至少为 ``setup->wLength`` 字节。无数据阶段时传入 ``NULL``。
- **return** 成功时返回数据阶段的字节数，无数据阶段返回 0，失败返回负值。

usbh_get_string_desc
""""""""""""""""""""""""""""""""""""

读取指定字符串描述符。

.. code-block:: C

    int usbh_get_string_desc(struct usbh_hubport *hport, uint8_t index, uint8_t *output, uint16_t output_len);

- **hport** 设备所在的 Hub 端口。
- **index** 字符串描述符索引，当前请求使用语言 ID ``0x0409``。
- **output / output_len** 输出缓冲区和容量（字节）。实现只复制每个 UTF-16LE 码元的低字节。如需当作 C 字符串使用，缓冲区需额外留一个字节存放结尾的 ``NUL``。
- **return** 成功返回 ``0``，失败返回负值。

usbh_set_interface
""""""""""""""""""""""""""""""""""""

发送标准 ``SET_INTERFACE`` 请求。成功后，后续传输使用所选 alternate setting 中的端点对象。

.. code-block:: C

    int usbh_set_interface(struct usbh_hubport *hport, uint8_t intf, uint8_t altsetting);

- **hport** 设备所在的 Hub 端口。
- **intf** USB 接口号。
- **altsetting** 要选择的 alternate setting 编号。
- **return** 成功返回 ``0``，失败返回负值。

usbh_endpoint_set_halt
""""""""""""""""""""""""""""""""""""

对指定端点发送 ``SET_FEATURE(ENDPOINT_HALT)``。

.. code-block:: C

    int usbh_endpoint_set_halt(struct usbh_hubport *hport, uint8_t ep_addr);

- **hport** 设备所在的 Hub 端口。
- **ep_addr** 包含方向位的完整端点地址。
- **return** 成功返回 ``0``，失败返回负值。

usbh_endpoint_clear_halt
""""""""""""""""""""""""""""""""""""

对指定端点发送 ``CLEAR_FEATURE(ENDPOINT_HALT)``。成功后 Host Core 将该端点的 data toggle 重置为 DATA0。

.. code-block:: C

    int usbh_endpoint_clear_halt(struct usbh_hubport *hport, uint8_t ep_addr);

- **hport** 设备所在的 Hub 端口。
- **ep_addr** 包含方向位的完整端点地址。例如 ``0x81`` 表示 EP1 IN。
- **return** 成功返回 ``0``，失败返回负值。

usbh_device_set_feature
""""""""""""""""""""""""""""""""""""

发送设备级 ``SET_FEATURE`` 请求。

.. code-block:: C

    int usbh_device_set_feature(struct usbh_hubport *hport, uint16_t feature);

- **hport** 设备所在的 Hub 端口。
- **feature** 设备级 feature selector，例如 ``USB_FEATURE_REMOTE_WAKEUP``。
- **return** 成功返回 ``0``，失败返回负值。

usbh_device_clear_feature
""""""""""""""""""""""""""""""""""""

发送设备级 ``CLEAR_FEATURE`` 请求。

.. code-block:: C

    int usbh_device_clear_feature(struct usbh_hubport *hport, uint16_t feature);

- **hport** 设备所在的 Hub 端口。
- **feature** 设备级 feature selector，例如 ``USB_FEATURE_REMOTE_WAKEUP``。
- **return** 成功返回 ``0``，失败返回负值。

lsusb
""""""""""""""""""""""""""""""""""""

``lsusb`` 用来查看和操作 hub 上的设备信息。需要借助 shell 插件使用。

.. code-block:: C

    int lsusb(int argc, char **argv);

SERIAL
-----------------

usbh_serial_open
""""""""""""""""""""""""""""""""""""

``usbh_serial_open`` 根据路径打开一个串口设备。

.. code-block:: C

    struct usbh_serial *usbh_serial_open(const char *devname, uint32_t open_flags);

- **devname**  串口路径
- **open_flags** 打开标志，参考 ``USBH_SERIAL_O_RDONLY``、``USBH_SERIAL_O_WRONLY``、``USBH_SERIAL_O_RDWR`` 和 ``USBH_SERIAL_O_NONBLOCK``
- **return** 串口句柄，打开失败时返回 ``NULL``

usbh_serial_close
""""""""""""""""""""""""""""""""""""

``usbh_serial_close()`` 关闭串口并释放应用持有的引用。应用退出或处理设备断开时，先结束串口 I/O，再调用此接口。

.. code-block:: C

    int usbh_serial_close(struct usbh_serial *serial);

- **serial**  serial 结构体句柄
- **return** 成功返回 0，失败返回负值

usbh_serial_control
""""""""""""""""""""""""""""""""""""

``usbh_serial_control`` 对串口进行配置。

.. code-block:: C

    int usbh_serial_control(struct usbh_serial *serial, int cmd, void *arg);

- **serial**  serial 结构体句柄
- **cmd**  控制命令，参考 `USBH_SERIAL_CMD_*` 定义
- **arg** 设置和读取串口属性时传入 ``struct usbh_serial_termios *``，modem 状态命令使用 ``uint32_t *``。
- **return**  0 表示正常其他表示错误

usbh_serial_write
""""""""""""""""""""""""""""""""""""

``usbh_serial_write`` 向串口写数据。

.. code-block:: C

    int usbh_serial_write(struct usbh_serial *serial, const void *buffer, uint32_t buflen);

- **serial**  serial 结构体句柄
- **buffer**  数据缓冲区指针
- **buflen**  要写入的数据长度
- **return**  实际写入的数据长度或者错误码

.. note:: 如果没有开启 CONFIG_USB_DCACHE_ENABLE，则 buffer 需要是 nocache区域，否则需要是对齐到 CONFIG_USB_ALIGN_SIZE 的区域。

usbh_serial_read
""""""""""""""""""""""""""""""""""""

``usbh_serial_read()`` 从接收环形缓冲区读取数据。先用 ``USBH_SERIAL_CMD_SET_ATTR`` 设置波特率并启动内部接收。阻塞模式在缓冲区为空时等待，``rx_timeout`` 的单位为 ms，0 表示无限等待。设置 ``USBH_SERIAL_O_NONBLOCK`` 后立即读取现有数据，缓冲区为空时返回 0。

.. code-block:: C

    int usbh_serial_read(struct usbh_serial *serial, void *buffer, uint32_t buflen);

- **serial**  serial 结构体句柄
- **buffer**  数据缓冲区指针
- **buflen**  要读取的最大数据长度
- **return**  实际读取的数据长度或者错误码

.. note::  由于内部使用了 ringbuffer，对于用户的 buffer 属性没有限制。

usbh_serial_cdc_write_async
""""""""""""""""""""""""""""""""""""

``usbh_serial_cdc_write_async()`` 异步发送一笔 CDC Bulk OUT 传输。打开设备后，在通过串口属性设置波特率之前使用。

.. code-block:: C

    int usbh_serial_cdc_write_async(struct usbh_serial *serial, uint8_t *buffer, uint32_t buflen, usbh_complete_callback_t complete, void *arg);

- **serial**  serial 结构体句柄
- **buffer**  数据缓冲区指针
- **buflen**  要发送的数据长度
- **complete** 发送完成回调，必填
- **arg**  回调函数参数
- **return**  0 表示正常其他表示错误

.. note:: 如果没有开启 CONFIG_USB_DCACHE_ENABLE，则 buffer 需要是 nocache区域，否则需要是对齐到 CONFIG_USB_ALIGN_SIZE 的区域。

usbh_serial_cdc_read_async
""""""""""""""""""""""""""""""""""""

``usbh_serial_cdc_read_async()`` 异步发起一笔 CDC Bulk IN 传输。打开设备后，在通过串口属性设置波特率之前使用。

.. code-block:: C

    int usbh_serial_cdc_read_async(struct usbh_serial *serial, uint8_t *buffer, uint32_t buflen, usbh_complete_callback_t complete, void *arg);

- **serial**  serial 结构体句柄
- **buffer**  数据缓冲区指针
- **buflen** 接收缓冲区长度，按端点最大包长的整数倍传入。当前实现每次提交最多一个最大包长。
- **complete** 接收完成回调，必填
- **arg**  回调函数参数
- **return**  0 表示正常其他表示错误

.. note:: 如果没有开启 CONFIG_USB_DCACHE_ENABLE，则 buffer 需要是 nocache区域，否则需要是对齐到 CONFIG_USB_ALIGN_SIZE 的区域。

HID
-----------------

平台通过 ``usbh_hid_run()`` 获取已启动的 HID 实例。用 ``usbh_hid_get_report_descriptor()`` 读取报告描述符，通过 ``usbh_hid_get_report()`` 和 ``usbh_hid_set_report()`` 发送控制报告请求。连续的输入报告通过 ``intin`` 对应的中断 URB 接收，停止时在 ``usbh_hid_stop()`` 收尾。

HID 类控制请求见 `USB HID 1.11 第 7.2 节 <https://www.usb.org/sites/default/files/hid1_11.pdf#page=61>`_。

usbh_hid_get_report_descriptor
""""""""""""""""""""""""""""""""""""

在线程中发送标准 ``GET_DESCRIPTOR`` 请求，读取 HID 报告描述符。

.. code-block:: C

    int usbh_hid_get_report_descriptor(struct usbh_hid *hid_class, uint8_t *buffer, uint32_t buflen);

- **hid_class** HID 接口实例。
- **buffer / buflen** 接收缓冲区和请求长度（字节）。完整读取时使用 ``hid_class->report_size``。
- **return** 实际读取的字节数，失败时返回负值。

usbh_hid_set_idle
""""""""""""""""""""""""""""""""""""

在线程中发送 HID 类请求 ``SET_IDLE``，设置 Interrupt IN 在数据无变化时重复上报的间隔。

.. code-block:: C

    int usbh_hid_set_idle(struct usbh_hid *hid_class, uint8_t report_id, uint8_t duration);

- **hid_class** HID 接口实例。
- **report_id** 要设置的 Input Report ID。``0`` 对接口的所有 Input 报告生效。
- **duration** 单位为 4 ms。``0`` 表示仅在报告内容变化时上报。
- **return** 成功返回 ``0``，失败返回负值。

usbh_hid_get_idle
""""""""""""""""""""""""""""""""""""

在线程中发送 HID 类请求 ``GET_IDLE``。当前实现的请求使用 Report ID ``0``。

.. code-block:: C

    int usbh_hid_get_idle(struct usbh_hid *hid_class, uint8_t *buffer);

- **hid_class** HID 接口实例。
- **buffer** 指向一个可写字节，用于接收 idle duration，单位为 4 ms。
- **return** 读到 idle duration 时返回 ``1``。未收到数据时返回 ``0``，传输失败时返回负值。

usbh_hid_set_protocol
""""""""""""""""""""""""""""""""""""

在线程中发送 HID 类请求 ``SET_PROTOCOL``，切换支持 Boot Protocol 的接口的协议。按描述符解码时使用 Report Protocol。

.. code-block:: C

    int usbh_hid_set_protocol(struct usbh_hid *hid_class, uint8_t protocol);

- **hid_class** HID 接口实例。
- **protocol** ``HID_PROTOCOL_BOOT`` 或 ``HID_PROTOCOL_REPORT``。
- **return** 成功返回 ``0``，失败返回负值。

usbh_hid_get_protocol
""""""""""""""""""""""""""""""""""""

在线程中发送 HID 类请求 ``GET_PROTOCOL``，读取接口当前使用的协议。

.. code-block:: C

    int usbh_hid_get_protocol(struct usbh_hid *hid_class, uint8_t *protocol);

- **hid_class** HID 接口实例。
- **protocol** 指向一个可写字节，用于接收 ``HID_PROTOCOL_BOOT`` 或 ``HID_PROTOCOL_REPORT``。
- **return** 读到协议值时返回 ``1``。未收到数据时返回 ``0``，传输失败时返回负值。

usbh_hid_set_report
""""""""""""""""""""""""""""""""""""

在线程中通过 EP0 发送 HID 类请求 ``SET_REPORT``，例如设置键盘 LED。

.. code-block:: C

    int usbh_hid_set_report(struct usbh_hid *hid_class, uint8_t report_type, uint8_t report_id, uint8_t *buffer, uint32_t buflen);

- **hid_class** HID 接口实例。
- **report_type** 设备支持的报告类型，例如 ``HID_REPORT_OUTPUT`` 或 ``HID_REPORT_FEATURE``。
- **report_id** 报告 ID。无编号报告传入 ``0``。
- **buffer / buflen** 待发送的数据和字节数。
- **return** 数据阶段传输的字节数，失败时返回负值。

usbh_hid_get_report
""""""""""""""""""""""""""""""""""""

在线程中通过 EP0 发送 HID 类请求 ``GET_REPORT``，读取一份报告。

.. code-block:: C

    int usbh_hid_get_report(struct usbh_hid *hid_class, uint8_t report_type, uint8_t report_id, uint8_t *buffer, uint32_t buflen);

- **hid_class** HID 接口实例。
- **report_type** 设备支持的报告类型，例如 ``HID_REPORT_INPUT`` 或 ``HID_REPORT_FEATURE``。
- **report_id** 报告 ID。无编号报告传入 ``0``。
- **buffer / buflen** 接收缓冲区和请求长度（字节）。
- **return** 实际读取的字节数，失败时返回负值。

usbh_hid_parse_report_descriptor
""""""""""""""""""""""""""""""""""""

在线程中解析报告描述符。同一接口后续收到的报告可以复用解析结果。

.. code-block:: C

    int usbh_hid_parse_report_descriptor(const uint8_t *report_data, uint32_t report_size, struct usbh_hid_report_info **report);

- **report_data / report_size** 完整的报告描述符和实际字节数。
- **report** 输出参数，传入 ``&report_info``，其中 ``report_info`` 是 ``struct usbh_hid_report_info *``。复用这个指针前，先释放当前持有的解析对象。
- **return** 成功返回 ``0``，调用方持有 ``*report``。失败返回负值，有效的输出参数会被置为 ``NULL``。

usbh_hid_free_report
""""""""""""""""""""""""""""""""""""

在线程中释放报告项、Usage 表和解析对象。

.. code-block:: C

    void usbh_hid_free_report(struct usbh_hid_report_info *report_info);

- **report_info** 解析返回的指针。允许传入 ``NULL``。

usbh_hid_get_input_report_id
""""""""""""""""""""""""""""""""""""

根据描述符校验已收到的 Input 报告，并返回其 Report ID。

.. code-block:: C

    int usbh_hid_get_input_report_id(const struct usbh_hid_report_info *report_info,
                                     const uint8_t *report_buf, uint16_t report_len);

- **report_info** 该接口的解析结果。
- **report_buf / report_len** 完整报告和字节数。设备使用 Report ID 时包含首字节 ID。
- **return** 成功返回 ID，无编号报告返回 ``0``。描述符中缺少对应类型和 ID 时返回 ``-USB_ERR_NOTSUPP``。参数无效或报告太短时返回 ``-USB_ERR_INVAL``。

usbh_hid_get_output_report_id
""""""""""""""""""""""""""""""""""""

根据描述符校验已构造的 Output 报告，并返回其 Report ID。

.. code-block:: C

    int usbh_hid_get_output_report_id(const struct usbh_hid_report_info *report_info,
                                      const uint8_t *report_buf, uint16_t report_len);

- **report_info** 该接口的解析结果。
- **report_buf / report_len** 完整报告和字节数。设备使用 Report ID 时包含首字节 ID。
- **return** 成功返回 ID，无编号报告返回 ``0``。描述符中缺少对应类型和 ID 时返回 ``-USB_ERR_NOTSUPP``。参数无效或报告太短时返回 ``-USB_ERR_INVAL``。

usbh_hid_get_mouse_data
""""""""""""""""""""""""""""""""""""

按同一接口的报告描述符解码当前鼠标 Input 报告。应用可按需要合并不同 Report ID 的状态。

.. code-block:: C

    int usbh_hid_get_mouse_data(const struct usbh_hid_report_info *report_info,
                                const uint8_t *report_buf, uint16_t report_len,
                                struct usbh_hid_mouse_data *mouse);

- **report_info** 该接口的解析结果。
- **report_buf / report_len** 完整 Input 报告和实际字节数。若使用 Report ID，包含首字节 ID。
- **mouse** 输出结构。``buttons`` 的 bit 0 对应 Button Usage 1。``x``、``y``、``wheel`` 和 ``pan`` 是解码后的轴值。``fields`` 标记本次报告中实际包含的字段，``relative`` 标记相对轴。两个掩码均使用 ``USBH_HID_MOUSE_*`` 定义。
- **return** 成功返回 ``0``。参数无效或报告太短返回 ``-USB_ERR_INVAL``，没有可解码的鼠标字段返回 ``-USB_ERR_NOTSUPP``，轴值超出 ``int32_t`` 范围返回 ``-USB_ERR_RANGE``。

usbh_hid_get_keyboard_data
""""""""""""""""""""""""""""""""""""

按同一接口的报告描述符解码当前键盘 Input 报告。支持键码数组和 NKRO 位图。应用可按需要合并不同 Report ID 的状态。

.. code-block:: C

    int usbh_hid_get_keyboard_data(const struct usbh_hid_report_info *report_info,
                                   const uint8_t *report_buf, uint16_t report_len,
                                   struct usbh_hid_keyboard_data *keyboard);

- **report_info** 该接口的解析结果。
- **report_buf / report_len** 完整 Input 报告和实际字节数。若使用 Report ID，包含首字节 ID。
- **keyboard** 输出结构。``modifiers`` 使用 ``HID_MODIFIER_*`` 掩码。普通按键 Usage ``n`` 对应 ``keys[n / 8]`` 的第 ``n % 8`` 位。收到错误 Usage ``0x01`` 至 ``0x03`` 时，``rollover`` 为真。
- **return** 成功返回 ``0``。参数无效或报告太短返回 ``-USB_ERR_INVAL``，没有可解码的键盘字段返回 ``-USB_ERR_NOTSUPP``。

usbh_hid_run
""""""""""""""""""""""""""""""""""""

HID 接口枚举完成后由类驱动调用的弱函数。平台可重写此函数来启动接收线程。

.. code-block:: C

    void usbh_hid_run(struct usbh_hid *hid_class);

- **hid_class** 已注册的 HID 接口实例。

usbh_hid_stop
""""""""""""""""""""""""""""""""""""

HID 接口断开时由类驱动调用的弱函数。类驱动先取消接口的中断 URB，平台在此等待应用线程退出并清理资源。返回后类驱动释放 HID 实例。

.. code-block:: C

    void usbh_hid_stop(struct usbh_hid *hid_class);

- **hid_class** 正在断开的 HID 接口实例。

lshid
""""""""""""""""""""""""""""""""""""

Shell 命令，读取并打印指定 HID 接口的报告描述符解析结果。先将此命令注册到 Shell，再运行例如 ``lshid /dev/input0``。

.. code-block:: C

    int lshid(int argc, char **argv);

- **argc / argv** 命令行参数，``argv[1]`` 是 HID 设备路径。
- **return** 成功返回 ``0``，失败返回负值。

完整接收和解码流程见 :doc:`HID Host 例程 <../demo/usbh_hid>`。

MSC
-----------------

usbh_msc_scsi_init
""""""""""""""""""""""""""""""""""""

``usbh_msc_scsi_init`` 初始化 msc scsi 设备。获取 MSC 状态和容量信息。

.. code-block:: C

    int usbh_msc_scsi_init(struct usbh_msc *msc_class);

- **msc_class**  msc 结构体句柄
- **return**  0 表示正常其他表示错误

usbh_msc_scsi_write10
""""""""""""""""""""""""""""""""""""

``usbh_msc_scsi_write10`` 向 msc 设备写数据。

.. code-block:: C

    int usbh_msc_scsi_write10(struct usbh_msc *msc_class, uint32_t start_sector, const uint8_t *buffer, uint32_t nsectors);

- **msc_class**  msc 结构体句柄
- **start_sector**  起始扇区
- **buffer**  数据缓冲区指针
- **nsectors** 要写入的扇区数，每次最多 65535 个扇区。发送缓冲区容量至少为 ``nsectors * msc_class->blocksize`` 字节。
- **return**  返回 0 表示正常其他表示错误

usbh_msc_scsi_read10
""""""""""""""""""""""""""""""""""""

``usbh_msc_scsi_read10`` 从 msc 设备读数据。

.. code-block:: C

    int usbh_msc_scsi_read10(struct usbh_msc *msc_class, uint32_t start_sector, const uint8_t *buffer, uint32_t nsectors);

- **msc_class**  msc 结构体句柄
- **start_sector**  起始扇区
- **buffer** 可写的接收缓冲区，容量至少为 ``nsectors * msc_class->blocksize`` 字节
- **nsectors** 要读取的扇区数，每次最多 65535 个扇区
- **return**  返回 0 表示正常其他表示错误

NETWORK
-----------------

CDC ECM、CDC NCM 和 RNDIS 分别使用 ``usbh_cdc_ecm_*``、``usbh_cdc_ncm_*`` 和 ``usbh_rndis_*``。驱动通过 ``*_run()`` 和 ``*_stop()`` 提供启停接入点，通过 ``*_link_up()`` 通知链路状态，通过 ``*_eth_input()`` 向网络栈递交收到的帧。发送时先用 ``*_get_eth_txbuf()`` 获取缓冲区，填好以太网帧后调用 ``*_eth_output()``。

接入 lwIP 或其他支持 socket 的网络协议栈后，应用可以使用 socket API。
已对接 lwIP 协议栈或者其他网络协议栈，使用 socket API 即可。
