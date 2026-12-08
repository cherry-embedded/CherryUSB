libusb Adapter
===============

CherryUSB provides a libusb-compatible host interface for MCUs through ``platform/libusb/libusb.h``. Control transfers are synchronous. Bulk and interrupt transfers support both synchronous and asynchronous operation.

Initialization and device handles
---------------------------------

Enable the libusb host adapter in Kconfig and let the host manage the default context.

1. Call ``usbh_initialize()``. The host initializes libusb before starting the first bus and forwards events to the application callback. Users do not need to call ``libusb_init()`` and ``libusb_exit()``.
2. After enumeration, open the device with ``libusb_open_device_with_vid_pid(ctx, vid, pid)``. It returns ``NULL`` if no device matches or the handle cannot be allocated.
3. Before a bulk or interrupt transfer, call ``libusb_claim_interface()`` for the interface that owns the endpoint. Claims coordinate access between libusb handles, and endpoints come from the interface's default alternate setting. When sharing a device with a CherryUSB class driver, coordinate access to the same endpoint in the application.
4. After all transfers on the handle have finished, call ``libusb_release_interface()`` and ``libusb_close()``, then stop the associated buses with ``usbh_deinitialize()``. The host exits libusb after stopping the last bus in automatic mode. In manual mode, call ``libusb_exit()``.

Synchronous transfers
---------------------

- Pass the setup fields and data buffer to ``libusb_control_transfer()``. On success, it returns the number of bytes transferred in the data stage. Timeout and retries follow CherryUSB's ``usbh_control_transfer()`` policy, with the timeout set by ``CONFIG_USBHOST_CONTROL_TRANSFER_TIMEOUT``.
- Pass the full endpoint address, including the direction bit, to ``libusb_bulk_transfer()`` or ``libusb_interrupt_transfer()``. On success, the function returns ``0`` and writes the byte count to ``transferred``. The timeout is in milliseconds. Use ``0`` to wait indefinitely.
- Transfer errors return a negative ``LIBUSB_ERROR_*``. The adapter passes data buffers directly to the HCD. Follow the controller's buffer alignment requirements on platforms that use DMA.

Device list and descriptors
---------------------------

- ``libusb_get_device_list(ctx, &list)`` returns the number of enumerated, connected devices and a NULL-terminated list. Call ``libusb_free_device_list(list, 1)`` to release the list and its device references. To keep a device after freeing the list, call ``libusb_ref_device()`` and release that reference with ``libusb_unref_device()`` when finished.
- ``libusb_get_device_descriptor()`` reads the cached device descriptor. ``libusb_get_config_descriptor()`` returns the configuration selected during CherryUSB enumeration, including interfaces, alternate settings, endpoints, and extra descriptors. Other indexes return ``LIBUSB_ERROR_NOT_FOUND``. Release the returned configuration with ``libusb_free_config_descriptor()``.
- ``libusb_get_configuration()`` reads the current configuration value through an open handle. ``libusb_get_string_descriptor_ascii()`` uses the first language advertised by the device. It writes a NUL-terminated string and returns the byte count excluding the terminator. Non-ASCII characters are replaced with ``?``.

Asynchronous transfers
----------------------

1. Allocate a transfer with ``libusb_alloc_transfer(0)``. Set the endpoint, buffer, and callback with ``libusb_fill_bulk_transfer()`` or ``libusb_fill_interrupt_transfer()``.
2. Call ``libusb_submit_transfer()`` for each request. Use a separate transfer and buffer for each outstanding request. The HCD receives requests to the same endpoint one at a time in submission order.
3. The internal event thread created by ``libusb_init()`` invokes the completion callback. Read ``status`` and ``actual_length`` there. Perform operations that wait for a transfer in the application thread.
4. Asynchronous transfers wait for completion or explicit cancellation through ``libusb_cancel_transfer()``. After a successful submission, keep the transfer and buffer valid until the completion callback runs. In the callback, you can fill and submit the next request or call ``libusb_free_transfer()`` when finished.

See :doc:`../demo/usbh_libusb`.
