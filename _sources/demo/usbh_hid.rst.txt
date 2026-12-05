HID Host
=================

本节主要介绍 Host HID 类的使用。

- HID 枚举完成回调中创建一次性线程

.. code-block:: C


    void usbh_hid_run(struct usbh_hid *hid_class)
    {
        usb_osal_thread_create("usbh_hid", 2048, CONFIG_USBHOST_PSC_PRIO - 1, usbh_hid_thread, hid_class);
    }

    void usbh_hid_stop(struct usbh_hid *hid_class)
    {
    }


- 这里我们使用 usbh_submit_urb 的异步操作，在中断中处理数据并继续接收下一次数据。

.. code-block:: C

    static void usbh_hid_thread(void *argument)
    {
        int ret;
        struct usbh_hid *hid_class = (struct usbh_hid *)argument;
        ;

        /* test with only one buffer, if you have more hid class, modify by yourself */

        /* Suggest you to use timer for int transfer and use ep interval */
        usbh_int_urb_fill(&hid_class->intin_urb, hid_class->hport, hid_class->intin, hid_buffer, hid_class->intin->ep_desc.wMaxPacketSize, 0, usbh_hid_callback, hid_class);
        ret = usbh_submit_urb(&hid_class->intin_urb);
        if (ret < 0) {
            goto delete;
        }
        // clang-format off
    delete:
        usb_osal_thread_delete(NULL);
        // clang-format on
    }

- 当然，也可以不使用异步操作，而是使用 timeout 的同步操作。
- HID 使用的是中断传输，需要根据 **bInterval** 来设置传输间隔。在 v1.7.0 版本之前，超过 1ms 的需要用户自行使用软件定时器处理。