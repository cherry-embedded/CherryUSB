HID Host
========

Enable the HID Host example in ``demo/usb_host.c`` by defining ``CONFIG_TEST_USBH_HID``. After enumeration, the ``usbh_hid_run()`` callback starts a receive thread for each HID interface with an Interrupt IN endpoint. The thread reads and parses the report descriptor, then receives input reports in a loop. It prints decoded mouse and keyboard reports and dumps raw bytes for other reports, such as Custom HID reports.

Read the report descriptor
--------------------------

Use ``usbh_hid_get_report_descriptor()`` to read the ``hid_class->report_size`` bytes of the report descriptor. After checking that the full descriptor was read, call ``usbh_hid_parse_report_descriptor()`` with ``&report_info`` as the last argument, where ``report_info`` has type ``struct usbh_hid_report_info *``.

Reuse ``report_info`` for subsequent reports from the same interface. If parsing fails, the output pointer is ``NULL`` and the example continues printing raw reports. Each interface has its own DMA buffer, which the example reuses for Interrupt IN reports after parsing the descriptor.

Receive reports synchronously
-----------------------------

Fill the URB with ``usbh_int_urb_fill()`` before each submission. The example sets the timeout to ``0xffffffff`` (``USB_OSAL_WAITING_FOREVER``) and passes ``NULL`` for both the completion callback and its argument. After a successful transfer, read the actual byte count from ``urb->actual_length``. The receive thread handles decoding and printing.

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

Get ``packet_size`` from the Interrupt IN endpoint's ``wMaxPacketSize`` with ``USB_GET_MAXPACKETSIZE()``. On disconnect, the HID class cancels the transfer. The receive thread calls ``usbh_hid_free_report(report_info)`` and signals ``usbh_hid_stop()``, which waits for the thread to finish before deleting the semaphore.

Applications can also use a finite timeout for synchronous transfers, or set ``timeout`` to 0 and supply a callback for asynchronous transfers. Normal asynchronous completions run the callback in the USB interrupt handler. Do time-consuming decoding and printing in a thread.

HID interrupt transfers are scheduled using the endpoint's **bInterval**.

.. note:: Before v1.7.0, applications used a software timer for intervals longer than 1 ms. ``USBH_GET_URB_INTERVAL`` returns the interval in microseconds. Convert it to milliseconds when configuring a timer that takes milliseconds.

Decode reports and validate Report IDs
--------------------------------------

- ``usbh_hid_get_mouse_data()`` decodes buttons, X/Y, the wheel, and horizontal scrolling according to the descriptor. ``fields`` identifies the fields present in the report, and ``relative`` identifies the axes reported as relative values.
- ``usbh_hid_get_keyboard_data()`` returns the modifiers, keyboard Usage bitmap, and rollover status. It supports keycode arrays and NKRO bitmaps.
- ``usbh_hid_get_input_report_id()`` and ``usbh_hid_get_output_report_id()`` validate Input and Output reports, respectively. Pass the complete existing report buffer and actual length, including the Report ID prefix when the device uses one. On success, the functions return the ID, or ``0`` for an unnumbered report. They return ``-USB_ERR_NOTSUPP`` if the descriptor has no matching type and ID, or ``-USB_ERR_INVAL`` if the buffer is invalid or too short. Use ``usbh_hid_set_report()`` to send a prepared Output report over a control transfer.
