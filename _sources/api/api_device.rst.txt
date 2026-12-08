设备协议栈
=========================

设备协议栈主要负责枚举和驱动加载。接口驱动通过 ``usbd_add_interface()`` 注册并保存到接口表，主机发来类请求时，设备 Core 根据请求的接收者查找对应的处理函数。

在调用 ``usbd_desc_register()`` 以后进行接口注册和端点注册。

- 有多少个接口就调用多少次 ``usbd_add_interface()``。接口对象通常由对应的 ``xxx_init_intf()`` 初始化，也可以由应用自行初始化。
- 对应用负责的每个端点调用一次 ``usbd_add_endpoint()``，传输完成时调用已注册的回调。MSC 等类驱动在初始化时注册自己使用的端点。

初始化顺序为 ``usbd_desc_register`` → ``usbd_add_interface`` / ``usbd_add_endpoint`` → ``usbd_initialize``，同一次初始化使用一致的 ``busid``。RTOS 环境中在线程里执行初始化。

例如，CDC ACM 通常包含控制接口和数据接口。按配置描述符的接口顺序分别注册这两个接口，再为应用使用的 Bulk IN 和 Bulk OUT 端点注册完成回调。端点对象和接口对象应在设备使用期间保持有效。

参考下图中的类、接口和端点关系。

.. figure:: img/api_device1.png

   图中的函数名来自旧版。当前注册顺序和接口声明见下文。

CORE
-----------------

端点结构体
""""""""""""""""""""""""""""""""""""

端点结构体主要用于注册不同端点地址的中断完成回调函数。

.. code-block:: C

    struct usbd_endpoint {
        uint8_t ep_addr;
        usbd_endpoint_callback ep_cb;
    };

- **ep_addr** 端点地址（带方向）
- **ep_cb** 端点完成中断回调函数。

.. note:: 总结一句话：in 回调函数等价于 dma 发送完成中断回调函数；out 回调函数等价于 dma 接收完成中断回调函数

.. code-block:: C

    typedef void (*usbd_endpoint_callback)(uint8_t busid, uint8_t ep, uint32_t nbytes);

接口结构体
""""""""""""""""""""""""""""""""""""

接口结构体主要用于注册不同类设备除了标准设备请求外的其他请求，包括类设备请求、厂商设备请求和自定义设备请求。以及协议栈中的相关通知回调函数。

.. code-block:: C

    struct usbd_interface {
        usbd_request_handler class_interface_handler;
        usbd_request_handler class_endpoint_handler;
        usbd_request_handler vendor_handler;
        usbd_notify_handler notify_handler;
        const uint8_t *hid_report_descriptor;
        uint32_t hid_report_descriptor_len;
        uint8_t intf_num;
    };

- **class_interface_handler** class setup 请求回调函数,接收者为接口
- **class_endpoint_handler** class setup 请求回调函数,接收者为端点
- **vendor_handler** vendor setup 请求回调函数
- **notify_handler** 中断标志、协议栈相关状态回调函数
- **hid_report_descriptor** hid 报告描述符
- **hid_report_descriptor_len** hid 报告描述符长度
- **intf_num** 当前接口偏移

usbd_desc_register
""""""""""""""""""""""""""""""""""""

``usbd_desc_register`` 用来注册 USB 描述符，描述符种类包括：设备描述符、配置描述符（包含配置描述符、接口描述符、class 类描述符、端点描述符）、字符串描述符、设备限定描述符，其他速度描述符，
bos描述符，winusb 描述符。

.. code-block:: C

    void usbd_desc_register(uint8_t busid, const struct usb_descriptor *desc);

- **busid** USB 总线 id
- **desc** 描述符句柄，包含设备、配置、字符串等描述符的回调和扩展描述符。

描述符对象及其回调返回的数据在设备使用期间保持有效。此函数初始化该 bus 的 core 状态，因此放在接口和端点注册之前。

usbd_add_interface
""""""""""""""""""""""""""""""""""""

``usbd_add_interface`` 添加一个接口驱动。 **添加顺序必须按照描述符中接口顺序**。

.. code-block:: C

    void usbd_add_interface(uint8_t busid, struct usbd_interface *intf);

- **busid** USB 总线 id
- **intf**  接口驱动句柄，通常从不同 class 的 `xxx_init_intf` 函数获取

有几个接口就注册几次，每个接口使用独立、持续有效的 ``struct usbd_interface``，通常由对应 class 的 ``xxx_init_intf()`` 初始化。接口驱动注册与配置描述符中的接口定义保持一致。

usbd_add_endpoint
""""""""""""""""""""""""""""""""""""

``usbd_add_endpoint`` 添加一个端点中断完成回调函数。

.. code-block:: C

    void usbd_add_endpoint(uint8_t busid, struct usbd_endpoint *ep);

- **busid** USB 总线 id
- **ep**    端点句柄

``ep_addr`` 与描述符中的端点地址及方向一致，如 ``0x81`` 为 IN、``0x01`` 为 OUT。硬件端点按配置描述符配置，EP0 的控制传输由 core 管理。

端点完成回调运行在 USB ISR 中，适合简短处理、继续挂接传输或通过 RTOS/OSAL 通知工作线程；耗时处理放在工作线程。

usbd_initialize
""""""""""""""""""""""""""""""""""""

``usbd_initialize`` 用来初始化 usb device 寄存器配置、usb 时钟、中断等，需要注意，此函数必须在注册描述符 API 最后。 **如果使用 os，必须放在线程中执行**。

.. code-block:: C

    typedef void (*usbd_event_handler_t)(uint8_t busid, uint8_t event);
    int usbd_initialize(uint8_t busid, uintptr_t reg_base, usbd_event_handler_t event_handler);

- **busid** USB 总线 id
- **reg_base** USB 设备寄存器基地址
- **event_handler** 协议栈中断或者状态回调函数，event 事件
- **return** 返回 0 表示成功，其他值表示失败

event 事件包括：

.. code-block:: C

    USBD_EVENT_ERROR,        /** USB error reported by the controller */
    USBD_EVENT_RESET,        /** USB reset */
    USBD_EVENT_SOF,          /** Start of Frame received */
    USBD_EVENT_CONNECTED,    /** USB connected*/
    USBD_EVENT_DISCONNECTED, /** USB disconnected */
    USBD_EVENT_SUSPEND,      /** USB connection suspended by the HOST */
    USBD_EVENT_RESUME,       /** USB connection resumed by the HOST */

    /* USB DEVICE STATUS */
    USBD_EVENT_CONFIGURED,        /** USB configuration done */
    USBD_EVENT_SET_INTERFACE,     /** USB interface selected */
    USBD_EVENT_SET_REMOTE_WAKEUP, /** USB set remote wakeup */
    USBD_EVENT_CLR_REMOTE_WAKEUP, /** USB clear remote wakeup */
    USBD_EVENT_SET_U1_ENABLE,     /** USB U1 enable */
    USBD_EVENT_SET_U2_ENABLE,     /** USB U2 enable */
    USBD_EVENT_CLR_U1_ENABLE,     /** USB U1 disable */
    USBD_EVENT_CLR_U2_ENABLE,     /** USB U2 disable */
    USBD_EVENT_INIT,              /** USB init done when call usbd_initialize */
    USBD_EVENT_DEINIT,            /** USB deinit done when call usbd_deinitialize */
    USBD_EVENT_UNKNOWN

.. note:: ``USBD_EVENT_CONNECTED`` 和 ``USBD_EVENT_DISCONNECTED`` 由支持相应检测的 DCD 上报，例如 HPMicro、ChipIdea 和 RP2040。底层控制器无法提供所需的连接检测时，可由板级 VBUS 检测补充。

应用可在 ``USBD_EVENT_CONFIGURED`` 后启动已配置端点的数据传输。

usbd_deinitialize
""""""""""""""""""""""""""""""""""""

``usbd_deinitialize`` 用来反初始化 usb device，关闭 usb 设备时钟、中断等。

.. code-block:: C

    int usbd_deinitialize(uint8_t busid);

- **busid** USB 总线 id
- **return** 返回 0 表示成功，其他值表示失败

设备与端点状态
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    uint8_t usbd_get_device_speed(uint8_t busid);
    uint16_t usbd_get_ep_mps(uint8_t busid, uint8_t ep);
    uint8_t usbd_get_ep_mult(uint8_t busid, uint8_t ep);
    int usbd_get_ep_info(uint8_t busid, uint8_t ep, struct usbd_endpoint_info *ep_info);
    bool usb_device_is_configured(uint8_t busid);
    bool usb_device_is_suspend(uint8_t busid);
    int usbd_send_remote_wakeup(uint8_t busid);

``usbd_get_device_speed()`` 返回设备当前速度。配置成功后，可按包含方向位的端点地址查询最大包长、事务数或完整端点信息。设备已挂起、配置描述符声明支持远程唤醒且主机已启用该功能时，可调用 ``usbd_send_remote_wakeup()``，返回值由 DCD 提供。

CDC ACM
-----------------

usbd_cdc_acm_init_intf
""""""""""""""""""""""""""""""""""""

``usbd_cdc_acm_init_intf`` 用来初始化 USB CDC ACM 类接口，并实现该接口相关的函数。

- ``cdc_acm_class_interface_request_handler`` 用来处理 USB CDC ACM 类 Setup 请求。
- ``cdc_notify_handler`` 用来处理 USB CDC 其他中断回调函数。

.. code-block:: C

    struct usbd_interface *usbd_cdc_acm_init_intf(uint8_t busid, struct usbd_interface *intf);

- **busid** USB 总线 id
- **return**  接口句柄

usbd_cdc_acm_set_line_coding
""""""""""""""""""""""""""""""""""""

``usbd_cdc_acm_set_line_coding`` 用来对串口进行配置，如果仅使用 USB 而不用 串口，该接口不用用户实现，使用默认。

.. code-block:: C

    void usbd_cdc_acm_set_line_coding(uint8_t busid, uint8_t intf, struct cdc_line_coding *line_coding);

- **busid** USB 总线 id
- **intf** 控制接口号
- **line_coding** 串口配置

usbd_cdc_acm_get_line_coding
""""""""""""""""""""""""""""""""""""

``usbd_cdc_acm_get_line_coding`` 用来获取串口进行配置，如果仅使用 USB 而不用 串口，该接口不用用户实现，使用默认。

.. code-block:: C

    void usbd_cdc_acm_get_line_coding(uint8_t busid, uint8_t intf, struct cdc_line_coding *line_coding);

- **busid** USB 总线 id
- **intf** 控制接口号
- **line_coding** 串口配置

usbd_cdc_acm_set_dtr
""""""""""""""""""""""""""""""""""""

``usbd_cdc_acm_set_dtr`` 用来控制串口 DTR 。如果仅使用 USB 而不用 串口，该接口不用用户实现，使用默认。

.. code-block:: C

    void usbd_cdc_acm_set_dtr(uint8_t busid, uint8_t intf, bool dtr);

- **busid** USB 总线 id
- **intf** 控制接口号
- **dtr** 主机请求的 DTR 状态，``true`` 表示有效，物理电平由板级实现决定。

usbd_cdc_acm_set_rts
""""""""""""""""""""""""""""""""""""

``usbd_cdc_acm_set_rts`` 用来控制串口 RTS 。如果仅使用 USB 而不用 串口，该接口不用用户实现，使用默认。

.. code-block:: C

    void usbd_cdc_acm_set_rts(uint8_t busid, uint8_t intf, bool rts);

- **busid** USB 总线 id
- **intf** 控制接口号
- **rts** 主机请求的 RTS 状态，``true`` 表示有效，物理电平由板级实现决定。

CDC_ACM_DESCRIPTOR_INIT
""""""""""""""""""""""""""""""""""""

``CDC_ACM_DESCRIPTOR_INIT`` 配置了默认的 cdc acm 需要的描述符以及参数，方便用户使用。总长度为 `CDC_ACM_DESCRIPTOR_LEN` 。

.. code-block:: C

    CDC_ACM_DESCRIPTOR_INIT(bFirstInterface, int_ep, out_ep, in_ep, wMaxPacketSize, str_idx)

- **bFirstInterface** 表示该 cdc acm 第一个接口所在所有接口的偏移
- **int_ep** 表示中断端点地址（带方向）
- **out_ep** 表示 bulk out 端点地址（带方向）
- **in_ep** 表示 bulk in 端点地址（带方向）
- **wMaxPacketSize** Bulk IN 和 OUT 端点的最大包长
- **str_idx** 控制接口对应的字符串 id

HID
-----------------

usbd_hid_init_intf
""""""""""""""""""""""""""""""""""""

``usbd_hid_init_intf`` 用来初始化 USB HID 类接口，并实现该接口相关的函数：

- ``hid_class_interface_request_handler`` 用来处理 USB HID 类的 Setup 请求。
- ``hid_notify_handler`` 用来处理 USB HID 其他中断回调函数。

.. code-block:: C

    struct usbd_interface *usbd_hid_init_intf(uint8_t busid, struct usbd_interface *intf, const uint8_t *desc, uint32_t desc_len);

- **busid** USB 总线 id
- **desc** 报告描述符
- **desc_len** 报告描述符长度

MSC
-----------------

usbd_msc_init_intf
""""""""""""""""""""""""""""""""""""

``usbd_msc_init_intf`` 用来初始化 MSC 类接口，并实现该接口相关函数，并且注册端点回调函数。（因为 msc bot 协议是固定的，所以不需要用于实现，因此端点回调函数自然不需要用户实现）。

- ``msc_storage_class_interface_request_handler`` 用于处理 USB MSC Setup 中断请求。
- ``msc_storage_notify_handler`` 用于实现 USB MSC 其他中断回调函数。

- ``mass_storage_bulk_out`` 用于处理 USB MSC 端点 out 中断。
- ``mass_storage_bulk_in`` 用于处理 USB MSC 端点 in 中断。

.. code-block:: C

    struct usbd_interface *usbd_msc_init_intf(uint8_t busid, struct usbd_interface *intf, const uint8_t out_ep, const uint8_t in_ep);

- **busid** USB 总线 id
- **out_ep**     out 端点地址
- **in_ep**      in 端点地址

usbd_msc_get_cap
""""""""""""""""""""""""""""""""""""

``usbd_msc_get_cap`` 用来获取存储器的 lun、扇区个数和每个扇区大小。用户必须实现该函数。

.. code-block:: C

    void usbd_msc_get_cap(uint8_t busid, uint8_t lun, uint32_t *block_num, uint32_t *block_size);

- **busid** USB 总线 id
- **lun** 逻辑单元编号，从 0 开始，数量由 ``CONFIG_USBDEV_MSC_MAX_LUN`` 配置
- **block_num**  存储扇区个数
- **block_size** 存储扇区大小，单位为字节

usbd_msc_sector_read
""""""""""""""""""""""""""""""""""""

``usbd_msc_sector_read`` 用来对存储器某个扇区开始的地址进行数据读取。用户必须实现该函数。

.. code-block:: C

    int usbd_msc_sector_read(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer, uint32_t length);

- **busid** USB 总线 id
- **lun** 逻辑单元编号
- **sector** 扇区偏移
- **buffer** 存储读取的数据的指针
- **length** 读取字节数
- **return** 返回 0 表示成功，其他值表示介质读取失败


usbd_msc_sector_write
""""""""""""""""""""""""""""""""""""

``usbd_msc_sector_write``  用来对存储器某个扇区开始写入数据。用户必须实现该函数。

.. code-block:: C

    int usbd_msc_sector_write(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer, uint32_t length);

- **busid** USB 总线 id
- **lun** 逻辑单元编号
- **sector** 扇区偏移
- **buffer** 写入数据指针
- **length** 写入字节数
- **return** 返回 0 表示成功，其他值表示介质写入失败

UAC
-----------------

usbd_audio_init_intf
""""""""""""""""""""""""""""""""""""

``usbd_audio_init_intf``  用来初始化 USB Audio 类接口，并实现该接口相关的函数：

- ``audio_class_interface_request_handler`` 用于处理 USB Audio Setup 接口接收者中断请求。
- ``audio_class_endpoint_request_handler`` 用于处理 USB Audio Setup 端点接收者中断请求。
- ``audio_notify_handler`` 用于实现 USB Audio 其他中断回调函数。

.. code-block:: C

    struct usbd_interface *usbd_audio_init_intf(uint8_t busid, struct usbd_interface *intf,
                                                uint16_t uac_version,
                                                struct audio_entity_info *table,
                                                uint8_t num);

- **busid** USB 总线 id
- **intf**  接口句柄
- **uac_version**  音频类版本，UAC1.0 或 UAC2.0
- **table** 音频实体信息表
- **num** 音频实体信息表长度

usbd_audio_open
""""""""""""""""""""""""""""""""""""

``usbd_audio_open``  用来开启音频数据传输。主机发送开启命令的回调函数。

.. code-block:: C

    void usbd_audio_open(uint8_t busid, uint8_t intf);

- **busid** USB 总线编号
- **intf** 开启的接口号

usbd_audio_close
""""""""""""""""""""""""""""""""""""

``usbd_audio_close``  用来关闭音频数据传输。主机发送关闭命令的回调函数。

.. code-block:: C

    void usbd_audio_close(uint8_t busid, uint8_t intf);

- **busid** USB 总线编号
- **intf** 关闭的接口号

usbd_audio_set_mute
""""""""""""""""""""""""""""""""""""

``usbd_audio_set_mute``  用来设置静音。

.. code-block:: C

    void usbd_audio_set_mute(uint8_t busid, uint8_t ep, uint8_t ch, bool mute);

- **busid** USB 总线 id
- **ep** 要设置静音的端点
- **ch** 要设置静音的通道
- **mute** 为1 表示静音，0相反

usbd_audio_set_volume
""""""""""""""""""""""""""""""""""""

``usbd_audio_set_volume``  用来设置音量。

.. code-block:: C

    void usbd_audio_set_volume(uint8_t busid, uint8_t ep, uint8_t ch, float volume_db);

- **busid** USB 总线 id
- **ep** 要设置音量的端点
- **ch** 要设置音量的通道
- **volume_db** 要设置音量的 dB，默认范围 -100 ~ 0

usbd_audio_get_volume
""""""""""""""""""""""""""""""""""""

``usbd_audio_get_volume``  用来获取音量。

.. code-block:: C

    float usbd_audio_get_volume(uint8_t busid, uint8_t ep, uint8_t ch);

- **busid** USB 总线 id
- **ep** 要获取音量的端点
- **ch** 要获取音量的通道
- **返回** 音量的 dB，默认范围 -100 ~ 0


usbd_audio_set_sampling_freq
""""""""""""""""""""""""""""""""""""

``usbd_audio_set_sampling_freq``  用来设置设备上音频模块的采样率

.. code-block:: C

    void usbd_audio_set_sampling_freq(uint8_t busid, uint8_t ep, uint32_t sampling_freq);

- **ep** 要设置采样率的端点
- **sampling_freq** 要设置的采样率

usbd_audio_get_sampling_freq_table
""""""""""""""""""""""""""""""""""""

``usbd_audio_get_sampling_freq_table``  用来获取支持的采样率列表，如果函数没有实现，则使用默认采样率列表。 UAC2 only。

.. code-block:: C

    void usbd_audio_get_sampling_freq_table(uint8_t busid, uint8_t ep, uint8_t **sampling_freq_table);

- **ep** 要获取采样率的端点
- **sampling_freq_table** 采样率列表地址，格式参考默认采样率列表

UVC
-----------------

usbd_video_init_intf
""""""""""""""""""""""""""""""""""""

``usbd_video_init_intf``  用来初始化 USB Video 类接口，并实现该接口相关的函数：

- ``video_class_interface_request_handler`` 用于处理 USB Video Setup 中断请求。
- ``video_notify_handler`` 用于实现 USB Video 其他中断回调函数。

.. code-block:: C

    struct usbd_interface *usbd_video_init_intf(uint8_t busid, struct usbd_interface *intf,
                                                uint32_t dwFrameInterval,
                                                uint32_t dwMaxVideoFrameSize,
                                                uint32_t dwMaxPayloadTransferSize);

- **busid** USB 总线 id
- **intf**  接口句柄
- **dwFrameInterval** 视频帧间隔，单位 100ns
- **dwMaxVideoFrameSize** 最大视频帧大小
- **dwMaxPayloadTransferSize** 最大负载传输大小

usbd_video_open
""""""""""""""""""""""""""""""""""""

``usbd_video_open``  用来开启视频数据传输。

.. code-block:: C

    void usbd_video_open(uint8_t busid, uint8_t intf);

- **busid** USB 总线编号
- **intf** 开启的接口号

usbd_video_close
""""""""""""""""""""""""""""""""""""

``usbd_video_close``  用来关闭视频数据传输。

.. code-block:: C

    void usbd_video_close(uint8_t busid, uint8_t intf);

- **busid** USB 总线编号
- **intf** 关闭的接口号

usbd_video_stream_start_write
""""""""""""""""""""""""""""""""""""

``usbd_video_stream_start_write``  用来启动一帧视频数据流发送。需要搭配 `usbd_video_stream_split_transfer` 使用。

.. code-block:: C

    int usbd_video_stream_start_write(uint8_t busid, uint8_t ep, uint8_t *ep_buf, uint8_t *stream_buf, uint32_t stream_len, bool do_copy);

- **busid** USB 总线 id
- **ep** 视频数据端点地址
- **ep_buf** 视频数据端点传输缓冲区，至少能容纳一个完整的 UVC payload（含头部）
- **stream_buf** 一帧视频数据源缓冲区
- **stream_len** 一帧视频数据源缓冲区大小
- **do_copy** 设为 ``true`` 时使用 ``ep_buf`` 发送。设为 ``false`` 时，首包仍使用 ``ep_buf``，后续包直接从 ``stream_buf`` 发送，并在各段数据前写入 UVC payload 头。此时源缓冲区须可写并满足控制器的 DMA 和 cache 要求。

在视频 IN 端点完成回调中调用 ``usbd_video_stream_split_transfer()`` 继续发送当前帧。帧缓冲区在整帧完成前保持有效。

usbd_video_stream_split_transfer
""""""""""""""""""""""""""""""""""""

``usbd_video_stream_split_transfer``  用来分割视频数据流发送。需要搭配 `usbd_video_stream_start_write` 使用。

.. code-block:: C

    bool usbd_video_stream_split_transfer(uint8_t busid, uint8_t ep);

- **busid** USB 总线 id
- **ep** 视频数据端点地址
- **return** 返回 true 表示一帧数据发送完成，false 表示数据未发送完成

RNDIS
-----------------

通过 ``usbd_rndis_init_intf()`` 初始化控制和数据接口，按描述符顺序注册。链路状态通过 ``usbd_rndis_set_connect()`` 上报。裸机应用可使用 ``usbd_rndis_start_read()`` 和 ``usbd_rndis_start_write()``，lwIP 集成示例见 ``demo/cdc_rndis_template.c``。

CDC ECM
-----------------

通过 ``usbd_cdc_ecm_init_intf()`` 初始化控制和数据接口，注册顺序与描述符一致。使用 ``usbd_cdc_ecm_set_connect()`` 通知连接状态和速率。完整注册和发送示例见 ``demo/cdc_ecm_template.c``。

MTP
-----------------

通过 ``usbd_mtp_init_intf()`` 绑定 MTP 的 OUT、IN 和中断端点。应用新增或删除媒体对象后，可分别调用 ``usbd_mtp_notify_object_add()`` 或 ``usbd_mtp_notify_object_remove()``。注册示例见 ``demo/mtp_template.c``。
