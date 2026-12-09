HID Host
========

``demo/usb_host.c`` 中的 HID Host 例程在定义 ``CONFIG_TEST_USBH_HID`` 时启用。接入 HID 设备后，枚举完成回调 ``usbh_hid_run()`` 为每个带 Interrupt IN 端点的 HID 接口创建接收线程。线程读取并解析报告描述符，然后循环接收报告。鼠标和键盘报告打印解码结果，Custom HID 等其他报告打印原始字节。

读取报告描述符
--------------

用 ``usbh_hid_get_report_descriptor()`` 读取 ``hid_class->report_size`` 字节的报告描述符。确认读到了完整描述符后，调用 ``usbh_hid_parse_report_descriptor()``，通过最后一个参数传入 ``&report_info``，其中 ``report_info`` 的类型是 ``struct usbh_hid_report_info *``。

解析成功后，可对同一接口后续收到的报告复用 ``report_info``。解析失败时输出指针为 ``NULL``，例程继续打印原始报告。例程为每个接口准备独立的 DMA 缓冲区，解析结束后用同一缓冲区接收 Interrupt IN 报告。

同步接收
--------

每次接收前调用 ``usbh_int_urb_fill()`` 填写 URB。例程使用 ``0xffffffff``（``USB_OSAL_WAITING_FOREVER``）作为等待时间，完成回调和回调参数都传 ``NULL``。传输成功后从 ``urb->actual_length`` 读取实际字节数，解码和打印都在接收线程执行。

.. code-block:: c

    while (hid_class->hport->connected) {
        usbh_int_urb_fill(urb, hid_class->hport, hid_class->intin, buffer,
                          packet_size, USB_OSAL_WAITING_FOREVER, NULL, NULL);
        ret = usbh_submit_urb(urb);
        if (ret < 0) {
            break;
        }
        if (urb->actual_length) {
            usbh_hid_print_report(report_info, buffer, urb->actual_length);
        }
    }

``packet_size`` 由 Interrupt IN 端点的 ``wMaxPacketSize`` 通过 ``USB_GET_MAXPACKETSIZE()`` 得到。设备断开时，HID 类取消传输，接收线程调用 ``usbh_hid_free_report(report_info)`` 并通知 ``usbh_hid_stop()``，后者等线程退出后清理信号量。

应用也可以使用有限超时进行同步接收，或将 ``timeout`` 设为 0 并提供回调进行异步接收。异步传输的正常完成回调在 USB 中断中执行，耗时的解码和打印应放在线程中处理。

HID 中断传输按端点的 **bInterval** 调度。

.. note:: 在 v1.7.0 版本之前，超过 1 ms 的间隔由应用使用软件定时器处理。``USBH_GET_URB_INTERVAL`` 返回的单位为微秒，配置以毫秒为单位的定时器时需换算。

解码报告和校验 Report ID
------------------------

- ``usbh_hid_get_mouse_data()`` 按描述符解码按键、X/Y、滚轮和横向滚动。``fields`` 表示本次报告包含的字段，``relative`` 标明以相对值报告的轴。
- ``usbh_hid_get_keyboard_data()`` 返回修饰键、按键 Usage 位图和 rollover 状态。支持键码数组和 NKRO 位图。
- ``usbh_hid_get_input_report_id()`` 和 ``usbh_hid_get_output_report_id()`` 分别校验 Input 和 Output 报告。传入现有报告的完整缓冲区和实际长度，包含设备使用的 Report ID 前缀。成功时返回 ID，无 Report ID 时返回 ``0``。报告类型与 ID 不匹配时返回 ``-USB_ERR_NOTSUPP``，缓冲区无效或过短时返回 ``-USB_ERR_INVAL``。已构造好的 Output 报告可通过 ``usbh_hid_set_report()`` 发起控制传输。
