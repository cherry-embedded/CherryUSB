HID Host
=================

This section mainly introduces the use of Host HID class.

- Create a one-time thread in HID enumeration completion callback

.. code-block:: C


    void usbh_hid_run(struct usbh_hid *hid_class)
    {
        usb_osal_thread_create("usbh_hid", 2048, CONFIG_USBHOST_PSC_PRIO - 1, usbh_hid_thread, hid_class);
    }

    void usbh_hid_stop(struct usbh_hid *hid_class)
    {
    }


- Here we use the asynchronous operation of usbh_submit_urb, process data in interrupt and continue to receive next data.

.. code-block:: C

    static void usbh_hid_thread(void *argument)
    {
        int ret;
        struct usbh_hid *hid_class = (struct usbh_hid *)argument;
        ;

        /* test with only one buffer, if you have more hid class, modify by yourself */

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

- Of course, you can also not use asynchronous operations, but use synchronous operations with timeout.
- HID interrupt transfers are scheduled using the endpoint's ``bInterval``.

.. note:: Before v1.7.0, applications used a software timer for intervals longer than 1 ms. ``USBH_GET_URB_INTERVAL`` returns the interval in microseconds. Divide by 1000 when configuring a timer that takes milliseconds.
