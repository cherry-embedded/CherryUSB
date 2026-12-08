libusb 适配层
================

CherryUSB 在 MCU 上通过 ``platform/libusb/libusb.h`` 提供 libusb 兼容接口。Control 支持同步传输，bulk 和 interrupt 支持同步及异步传输。

初始化和设备句柄
----------------

在 Kconfig 中启用 libusb 主机适配层后，由主机自动管理默认上下文。

1. 调用 ``usbh_initialize()``。第一条主机总线启动前会初始化 libusb，设备事件仍会转交给应用注册的回调。用户不需要调用 ``libusb_init()`` 和 ``libusb_exit()``。
2. 设备枚举完成后，通过 ``libusb_open_device_with_vid_pid(ctx, vid, pid)`` 打开设备。未找到匹配设备或无法分配句柄时返回 ``NULL``。
3. 传输 bulk 或 interrupt 数据前，调用 ``libusb_claim_interface()`` 认领端点所属的接口。认领用于协调 libusb 句柄，端点取自该接口的默认 alternate setting。与 CherryUSB 类驱动共用设备时，由应用安排同一端点的访问顺序。
4. 等待句柄上的传输结束后，调用 ``libusb_release_interface()`` 和 ``libusb_close()``，再调用 ``usbh_deinitialize()`` 停止相关总线。自动管理模式在最后一条总线停止后退出 libusb。手动管理模式由应用调用 ``libusb_exit()``。

同步传输
--------

- ``libusb_control_transfer()`` 传入 setup 字段和数据缓冲区。成功时返回数据阶段传输的字节数。超时和重试采用 CherryUSB 的 ``usbh_control_transfer()`` 策略，超时由 ``CONFIG_USBHOST_CONTROL_TRANSFER_TIMEOUT`` 配置。
- ``libusb_bulk_transfer()`` 和 ``libusb_interrupt_transfer()`` 传入完整端点地址，包含方向位。成功返回 ``0``，实际传输字节数通过 ``transferred`` 输出。超时参数单位为毫秒，``0`` 表示一直等待。
- 传输失败时返回负的 ``LIBUSB_ERROR_*``。数据缓冲区直接交给 HCD，使用 DMA 的平台应遵守其缓冲区对齐要求。

设备列表与描述符
----------------

- ``libusb_get_device_list(ctx, &list)`` 返回已枚举并连接的设备数量，列表以 ``NULL`` 结尾。用 ``libusb_free_device_list(list, 1)`` 释放列表及其设备引用。需要在列表释放后继续使用设备时，先调用 ``libusb_ref_device()``，用完再调用 ``libusb_unref_device()``。
- ``libusb_get_device_descriptor()`` 读取缓存的设备描述符。``libusb_get_config_descriptor()`` 按索引返回 CherryUSB 枚举时选中的配置，包含接口、alternate setting、端点和额外描述符。其他索引返回 ``LIBUSB_ERROR_NOT_FOUND``。用 ``libusb_free_config_descriptor()`` 释放返回的配置。
- ``libusb_get_configuration()`` 通过设备句柄读取当前配置值。``libusb_get_string_descriptor_ascii()`` 使用设备声明的第一个语言 ID，返回以 ``\0`` 结尾的字符串和不含终止符的字节数。非 ASCII 字符替换为 ``?``。

异步传输
--------

1. 调用 ``libusb_alloc_transfer(0)`` 分配 transfer，并通过 ``libusb_fill_bulk_transfer()`` 或 ``libusb_fill_interrupt_transfer()`` 填写端点、缓冲区和回调。
2. 调用 ``libusb_submit_transfer()`` 提交一笔请求。可以用独立的 transfer 和缓冲区连续提交多笔请求。同一端点按提交顺序逐笔交给 HCD。
3. CherryUSB 在 ``libusb_init()`` 创建的事件线程中调用完成回调。回调可读取 ``status`` 和 ``actual_length``。需要等待传输的操作放到应用线程执行。
4. 异步传输无自动超时，可调用 ``libusb_cancel_transfer()`` 主动取消。提交成功后，保持 transfer 和缓冲区有效，直到进入完成回调。回调中可以填写下一笔请求并再次提交，也可以调用 ``libusb_free_transfer()`` 释放 transfer。

参见 :doc:`../demo/usbh_libusb`。
