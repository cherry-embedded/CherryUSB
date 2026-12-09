Host Protocol Stack
=======================================

For the naming, classification, and member composition of structures in the host protocol stack, refer to the following two diagrams:

.. figure:: img/api_host1.png
.. figure:: img/api_host2.png

CORE
-----------------

CLASS Driver Information Structure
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

Endpoint Structure
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_endpoint {
        struct usb_endpoint_descriptor ep_desc;
        usb_dlist_t urb_list;
        uint8_t data_toggle;
    };

An HCD that tracks the data toggle in software stores it in the endpoint. Successive URBs for the same endpoint use the same ``usbh_endpoint`` object and carry that state forward.

After successfully clearing an endpoint halt, the host core resets the data toggle to DATA0 for the complete endpoint address, including the direction bit. For example, clearing a halt on ``0x81`` resets EP1 IN. Successfully setting an alternate setting or configuration resets toggles for the affected interface or configuration.

Interface Altsetting Structure
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_interface_altsetting {
        struct usb_interface_descriptor intf_desc;
        struct usbh_endpoint ep[CONFIG_USBHOST_MAX_ENDPOINTS];
    };

Interface Structure
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_interface {
        char devname[CONFIG_USBHOST_DEV_NAMELEN];
        struct usbh_class_driver *class_driver;
        void *priv;
        struct usbh_interface_altsetting altsetting[CONFIG_USBHOST_MAX_INTF_ALTSETTINGS];
        uint8_t altsetting_num;
    };

Configuration Structure
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    struct usbh_configuration {
        struct usb_configuration_descriptor config_desc;
        struct usbh_interface intf[CONFIG_USBHOST_MAX_INTERFACES];
    };

hubport Structure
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

hub Structure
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

``usbh_initialize`` is used to initialize the USB host protocol stack, including: initializing the USB host controller, creating roothub device, creating hub detection thread.

.. code-block:: C

    typedef void (*usbh_event_handler_t)(uint8_t busid, uint8_t hub_index, uint8_t hub_port, uint8_t intf, uint8_t event);
    int usbh_initialize(uint8_t busid, uintptr_t reg_base, usbh_event_handler_t event_handler);

- **busid**  Bus ID from 0 to ``CONFIG_USBHOST_MAX_BUS - 1``
- **reg_base**  hcd register base address
- **event_handler**  host event callback function, can be NULL
- **return** Returns 0 once host initialization has started. The event callback reports subsequent device configuration and interface startup.

The callback arguments ``hub_index`` and ``hub_port`` identify the device's port. ``USBH_EVENT_DEVICE_CONFIGURED`` reports that the device has been configured. ``USBH_EVENT_INTERFACE_START`` and ``USBH_EVENT_INTERFACE_STOP`` identify the interface that started or stopped.

Stopping a bus and looking up a port
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    int usbh_deinitialize(uint8_t busid);
    struct usbh_hubport *usbh_find_hubport(uint8_t busid, uint8_t hub_index, uint8_t hub_port);
    uint8_t usbh_get_hport_active_config_index(struct usbh_hubport *hport);

``usbh_deinitialize()`` stops the specified bus and releases its host resources. ``usbh_find_hubport()`` looks up a device by bus, hub, and port number and returns ``NULL`` if it cannot find it. ``usbh_get_hport_active_config_index()`` is a weak function that selects the configuration descriptor index during enumeration. It returns 0 by default.

usbh_find_class_instance
""""""""""""""""""""""""""""""""""""

``usbh_find_class_instance`` finds the corresponding class structure handle based on the registered class name.

.. code-block:: C

    void *usbh_find_class_instance(const char *devname);

- **devname** Device name registered by the class driver
- **return** Pointer to the class instance, or ``NULL`` if it cannot be found

usbh_control_transfer
""""""""""""""""""""""""""""""""""""

Call ``usbh_control_transfer()`` from a thread to send a synchronous control request to EP0 on a connected device. The host core serializes control requests to the same device.

.. code-block:: C

    int usbh_control_transfer(struct usbh_hubport *hport, struct usb_setup_packet *setup, uint8_t *buffer);

- **hport** Hub port object for the connected device
- **setup** Control request setup packet
- **buffer** Data-stage buffer with at least ``setup->wLength`` bytes. Pass ``NULL`` for requests without a data stage.
- **return** Data-stage byte count, 0 for a request with no data stage, or a negative error code

usbh_get_string_desc
""""""""""""""""""""""""""""""""""""

Read a string descriptor.

.. code-block:: C

    int usbh_get_string_desc(struct usbh_hubport *hport, uint8_t index, uint8_t *output, uint16_t output_len);

- **hport** Hub port of the device.
- **index** String descriptor index. This request uses language ID ``0x0409``.
- **output / output_len** Output buffer and capacity in bytes. The implementation copies the low byte of each UTF-16LE code unit. Leave one extra byte for the terminating ``NUL`` when using the output as a C string.
- **return** ``0`` on success, or a negative error.

usbh_set_interface
""""""""""""""""""""""""""""""""""""

Send the standard ``SET_INTERFACE`` request. After it succeeds, submit subsequent transfers using the endpoints from the selected alternate setting.

.. code-block:: C

    int usbh_set_interface(struct usbh_hubport *hport, uint8_t intf, uint8_t altsetting);

- **hport** Hub port of the device.
- **intf** USB interface number.
- **altsetting** Alternate setting number to select.
- **return** ``0`` on success, or a negative error.

usbh_endpoint_set_halt
""""""""""""""""""""""""""""""""""""

Send ``SET_FEATURE(ENDPOINT_HALT)`` to an endpoint.

.. code-block:: C

    int usbh_endpoint_set_halt(struct usbh_hubport *hport, uint8_t ep_addr);

- **hport** Hub port of the device.
- **ep_addr** Full endpoint address, including the direction bit.
- **return** ``0`` on success, or a negative error.

usbh_endpoint_clear_halt
""""""""""""""""""""""""""""""""""""

Send ``CLEAR_FEATURE(ENDPOINT_HALT)`` to an endpoint. On success, the Host Core resets that endpoint's data toggle to DATA0.

.. code-block:: C

    int usbh_endpoint_clear_halt(struct usbh_hubport *hport, uint8_t ep_addr);

- **hport** Hub port of the device.
- **ep_addr** Full endpoint address, including the direction bit. For example, ``0x81`` identifies EP1 IN.
- **return** ``0`` on success, or a negative error.

usbh_device_set_feature
""""""""""""""""""""""""""""""""""""

Send a device-level ``SET_FEATURE`` request.

.. code-block:: C

    int usbh_device_set_feature(struct usbh_hubport *hport, uint16_t feature);

- **hport** Hub port of the device.
- **feature** Device-level feature selector, such as ``USB_FEATURE_REMOTE_WAKEUP``.
- **return** ``0`` on success, or a negative error.

usbh_device_clear_feature
""""""""""""""""""""""""""""""""""""

Send a device-level ``CLEAR_FEATURE`` request.

.. code-block:: C

    int usbh_device_clear_feature(struct usbh_hubport *hport, uint16_t feature);

- **hport** Hub port of the device.
- **feature** Device-level feature selector, such as ``USB_FEATURE_REMOTE_WAKEUP``.
- **return** ``0`` on success, or a negative error.

lsusb
""""""""""""""""""""""""""""""""""""

``lsusb`` is used to view and operate device information on the hub. Requires shell plugin to use.

.. code-block:: C

    int lsusb(int argc, char **argv);

SERIAL
-----------------

usbh_serial_open
""""""""""""""""""""""""""""""""""""

``usbh_serial_open`` opens a serial device according to the path.

.. code-block:: C

    struct usbh_serial *usbh_serial_open(const char *devname, uint32_t open_flags);

- **devname**  serial path
- **open_flags**  Open flags. See ``USBH_SERIAL_O_RDONLY``, ``USBH_SERIAL_O_WRONLY``, ``USBH_SERIAL_O_RDWR``, and ``USBH_SERIAL_O_NONBLOCK``.
- **return** Serial port handle, or ``NULL`` if opening fails

usbh_serial_close
""""""""""""""""""""""""""""""""""""

``usbh_serial_close()`` closes the serial port and releases the application’s reference. Finish serial I/O before closing the port when the application exits or handles a disconnect.

.. code-block:: C

    int usbh_serial_close(struct usbh_serial *serial);

- **serial** Serial port handle
- **return** Returns 0 on success or a negative value on failure

usbh_serial_control
""""""""""""""""""""""""""""""""""""

``usbh_serial_control`` configures the serial port.

.. code-block:: C

    int usbh_serial_control(struct usbh_serial *serial, int cmd, void *arg);

- **serial**  serial structure handle
- **cmd**  control command, refer to `USBH_SERIAL_CMD_*` definitions
- **arg**  Use ``struct usbh_serial_termios *`` to set or get port attributes and ``uint32_t *`` for modem status commands
- **return**  0 indicates normal, other values indicate error

usbh_serial_write
""""""""""""""""""""""""""""""""""""

``usbh_serial_write`` writes data to the serial port.

.. code-block:: C

    int usbh_serial_write(struct usbh_serial *serial, const void *buffer, uint32_t buflen);

- **serial**  serial structure handle
- **buffer**  data buffer pointer
- **buflen**  length of data to write
- **return**  actual length of data written or error code

.. note:: If CONFIG_USB_DCACHE_ENABLE is not enabled, buffer needs to be in nocache area, otherwise it needs to be aligned to CONFIG_USB_ALIGN_SIZE area.

usbh_serial_read
""""""""""""""""""""""""""""""""""""

``usbh_serial_read()`` reads from the receive ring buffer. Set the baud rate with ``USBH_SERIAL_CMD_SET_ATTR`` to start internal reception. In blocking mode, an empty buffer waits for up to ``rx_timeout`` milliseconds, with 0 meaning an indefinite wait. With ``USBH_SERIAL_O_NONBLOCK``, the function returns the data currently available, or 0 if the buffer is empty.

.. code-block:: C

    int usbh_serial_read(struct usbh_serial *serial, void *buffer, uint32_t buflen);

- **serial**  serial structure handle
- **buffer**  data buffer pointer
- **buflen**  maximum length of data to read
- **return**  actual length of data read or error code

.. note:: Since ringbuffer is used internally, there are no restrictions on user buffer attributes.

usbh_serial_cdc_write_async
""""""""""""""""""""""""""""""""""""

``usbh_serial_cdc_write_async()`` submits one asynchronous CDC Bulk OUT transfer. Use it after opening the port and before setting a baud rate through the serial attributes.

.. code-block:: C

    int usbh_serial_cdc_write_async(struct usbh_serial *serial, uint8_t *buffer, uint32_t buflen, usbh_complete_callback_t complete, void *arg);

- **serial**  serial structure handle
- **buffer**  data buffer pointer
- **buflen**  length of data to send
- **complete**  Transmit completion callback, required
- **arg**  callback function parameter
- **return**  0 indicates normal, other values indicate error

.. note:: If CONFIG_USB_DCACHE_ENABLE is not enabled, buffer needs to be in nocache area, otherwise it needs to be aligned to CONFIG_USB_ALIGN_SIZE area.

usbh_serial_cdc_read_async
""""""""""""""""""""""""""""""""""""

``usbh_serial_cdc_read_async()`` submits one asynchronous CDC Bulk IN transfer. Use it after opening the port and before setting a baud rate through the serial attributes.

.. code-block:: C

    int usbh_serial_cdc_read_async(struct usbh_serial *serial, uint8_t *buffer, uint32_t buflen, usbh_complete_callback_t complete, void *arg);

- **serial**  serial structure handle
- **buffer**  data buffer pointer
- **buflen**  Receive buffer length, as a multiple of the endpoint’s maximum packet size. The current implementation submits at most one maximum-size packet per call.
- **complete**  Receive completion callback, required
- **arg**  callback function parameter
- **return**  0 indicates normal, other values indicate error

.. note:: If CONFIG_USB_DCACHE_ENABLE is not enabled, buffer needs to be in nocache area, otherwise it needs to be aligned to CONFIG_USB_ALIGN_SIZE area.

HID
-----------------

The platform receives the active HID instance through ``usbh_hid_run()``. Use ``usbh_hid_get_report_descriptor()`` to read the report descriptor and ``usbh_hid_get_report()`` or ``usbh_hid_set_report()`` for report control requests. Receive continuous input reports through the interrupt URB for ``intin``, and clean up in ``usbh_hid_stop()``.

The HID class control requests are defined in `USB HID 1.11, section 7.2 <https://www.usb.org/sites/default/files/hid1_11.pdf#page=61>`_.

usbh_hid_get_report_descriptor
""""""""""""""""""""""""""""""""""""

Send the standard ``GET_DESCRIPTOR`` request from a thread to read the HID report descriptor.

.. code-block:: C

    int usbh_hid_get_report_descriptor(struct usbh_hid *hid_class, uint8_t *buffer, uint32_t buflen);

- **hid_class** HID interface instance.
- **buffer / buflen** Receive buffer and requested length in bytes. Use ``hid_class->report_size`` to read the full descriptor.
- **return** The number of bytes read, or a negative error.

usbh_hid_set_idle
""""""""""""""""""""""""""""""""""""

Send the HID class request ``SET_IDLE`` from a thread to set the repeat interval for unchanged Interrupt IN reports.

.. code-block:: C

    int usbh_hid_set_idle(struct usbh_hid *hid_class, uint8_t report_id, uint8_t duration);

- **hid_class** HID interface instance.
- **report_id** Input Report ID to configure. ``0`` applies to all Input reports on the interface.
- **duration** Duration in 4 ms units. ``0`` means the device reports only when the data changes.
- **return** ``0`` on success, or a negative error.

usbh_hid_get_idle
""""""""""""""""""""""""""""""""""""

Send the HID class request ``GET_IDLE`` from a thread. The current implementation sends Report ID ``0``.

.. code-block:: C

    int usbh_hid_get_idle(struct usbh_hid *hid_class, uint8_t *buffer);

- **hid_class** HID interface instance.
- **buffer** Pointer to one writable byte for the idle duration in 4 ms units.
- **return** ``1`` when the idle duration is read, ``0`` when no data arrives, or a negative transfer error.

usbh_hid_set_protocol
""""""""""""""""""""""""""""""""""""

Send the HID class request ``SET_PROTOCOL`` from a thread to switch the protocol on an interface that supports Boot Protocol. Use Report Protocol for descriptor-based decoding.

.. code-block:: C

    int usbh_hid_set_protocol(struct usbh_hid *hid_class, uint8_t protocol);

- **hid_class** HID interface instance.
- **protocol** ``HID_PROTOCOL_BOOT`` or ``HID_PROTOCOL_REPORT``.
- **return** ``0`` on success, or a negative error.

usbh_hid_get_protocol
""""""""""""""""""""""""""""""""""""

Send the HID class request ``GET_PROTOCOL`` from a thread to read the interface's active protocol.

.. code-block:: C

    int usbh_hid_get_protocol(struct usbh_hid *hid_class, uint8_t *protocol);

- **hid_class** HID interface instance.
- **protocol** Pointer to one writable byte for ``HID_PROTOCOL_BOOT`` or ``HID_PROTOCOL_REPORT``.
- **return** ``1`` when the protocol is read, ``0`` when no data arrives, or a negative transfer error.

usbh_hid_set_report
""""""""""""""""""""""""""""""""""""

Send the HID class request ``SET_REPORT`` over EP0 from a thread, for example to set keyboard LEDs.

.. code-block:: C

    int usbh_hid_set_report(struct usbh_hid *hid_class, uint8_t report_type, uint8_t report_id, uint8_t *buffer, uint32_t buflen);

- **hid_class** HID interface instance.
- **report_type** Report type supported by the device, such as ``HID_REPORT_OUTPUT`` or ``HID_REPORT_FEATURE``.
- **report_id** Report ID. Pass ``0`` for an unnumbered report.
- **buffer / buflen** Data to send and its byte count.
- **return** The number of bytes transferred in the data stage, or a negative error.

usbh_hid_get_report
""""""""""""""""""""""""""""""""""""

Send the HID class request ``GET_REPORT`` over EP0 from a thread to read one report.

.. code-block:: C

    int usbh_hid_get_report(struct usbh_hid *hid_class, uint8_t report_type, uint8_t report_id, uint8_t *buffer, uint32_t buflen);

- **hid_class** HID interface instance.
- **report_type** Report type supported by the device, such as ``HID_REPORT_INPUT`` or ``HID_REPORT_FEATURE``.
- **report_id** Report ID. Pass ``0`` for an unnumbered report.
- **buffer / buflen** Receive buffer and requested length in bytes.
- **return** The number of bytes read, or a negative error.

usbh_hid_parse_report_descriptor
""""""""""""""""""""""""""""""""""""

Parse a report descriptor in thread context. Reuse the result for subsequent reports on the same interface.

.. code-block:: C

    int usbh_hid_parse_report_descriptor(const uint8_t *report_data, uint32_t report_size, struct usbh_hid_report_info **report);

- **report_data / report_size** Complete report descriptor and actual byte count.
- **report** Output parameter. Pass ``&report_info`` where ``report_info`` has type ``struct usbh_hid_report_info *``. Free any object it currently owns before using the pointer again.
- **return** ``0`` on success, with the caller owning ``*report``. On failure, returns a negative value and sets a valid output parameter to ``NULL``.

usbh_hid_free_report
""""""""""""""""""""""""""""""""""""

Free the report items, Usage table, and parsed object in thread context.

.. code-block:: C

    void usbh_hid_free_report(struct usbh_hid_report_info *report_info);

- **report_info** Pointer returned by the parser. Accepts ``NULL``.

usbh_hid_get_input_report_id
""""""""""""""""""""""""""""""""""""

Validate a received Input report against the descriptor and return its Report ID.

.. code-block:: C

    int usbh_hid_get_input_report_id(const struct usbh_hid_report_info *report_info,
                                     const uint8_t *report_buf, uint16_t report_len);

- **report_info** Parsed descriptor for the interface.
- **report_buf / report_len** Complete report and byte count, including the leading ID byte when the device uses Report IDs.
- **return** The ID on success, or ``0`` for an unnumbered report. Returns ``-USB_ERR_NOTSUPP`` if the descriptor has no matching type and ID, or ``-USB_ERR_INVAL`` if the arguments are invalid or the report is too short.

usbh_hid_get_output_report_id
""""""""""""""""""""""""""""""""""""

Validate a prepared Output report against the descriptor and return its Report ID.

.. code-block:: C

    int usbh_hid_get_output_report_id(const struct usbh_hid_report_info *report_info,
                                      const uint8_t *report_buf, uint16_t report_len);

- **report_info** Parsed descriptor for the interface.
- **report_buf / report_len** Complete report and byte count, including the leading ID byte when the device uses Report IDs.
- **return** The ID on success, or ``0`` for an unnumbered report. Returns ``-USB_ERR_NOTSUPP`` if the descriptor has no matching type and ID, or ``-USB_ERR_INVAL`` if the arguments are invalid or the report is too short.

usbh_hid_get_mouse_data
""""""""""""""""""""""""""""""""""""

Decode the current mouse Input report using the report descriptor for the same interface. The application can combine state from different Report IDs when needed.

.. code-block:: C

    int usbh_hid_get_mouse_data(const struct usbh_hid_report_info *report_info,
                                const uint8_t *report_buf, uint16_t report_len,
                                struct usbh_hid_mouse_data *mouse);

- **report_info** Parsed descriptor for the interface.
- **report_buf / report_len** Complete Input report and actual byte count, including the leading Report ID byte when used.
- **mouse** Output structure. Bit 0 of ``buttons`` corresponds to Button Usage 1. The ``x``, ``y``, ``wheel``, and ``pan`` members contain decoded axis values. ``fields`` marks fields present in the report and ``relative`` marks relative axes. Both masks use the ``USBH_HID_MOUSE_*`` definitions.
- **return** ``0`` on success, ``-USB_ERR_INVAL`` for invalid arguments or a short report, ``-USB_ERR_NOTSUPP`` if there are no decodable mouse fields, or ``-USB_ERR_RANGE`` if an axis value exceeds the range of ``int32_t``.

usbh_hid_get_keyboard_data
""""""""""""""""""""""""""""""""""""

Decode the current keyboard Input report using the report descriptor for the same interface. Supports keycode arrays and NKRO bitmaps. The application can combine state from different Report IDs when needed.

.. code-block:: C

    int usbh_hid_get_keyboard_data(const struct usbh_hid_report_info *report_info,
                                   const uint8_t *report_buf, uint16_t report_len,
                                   struct usbh_hid_keyboard_data *keyboard);

- **report_info** Parsed descriptor for the interface.
- **report_buf / report_len** Complete Input report and actual byte count, including the leading Report ID byte when used.
- **keyboard** Output structure. ``modifiers`` uses the ``HID_MODIFIER_*`` masks. A regular key Usage ``n`` corresponds to bit ``n % 8`` of ``keys[n / 8]``. ``rollover`` is set when a keyboard error Usage from ``0x01`` through ``0x03`` is present.
- **return** ``0`` on success, ``-USB_ERR_INVAL`` for invalid arguments or a short report, or ``-USB_ERR_NOTSUPP`` if there are no decodable keyboard fields.

usbh_hid_run
""""""""""""""""""""""""""""""""""""

Weak function called by the class driver after the HID interface is enumerated. The platform can override it to start a receive thread.

.. code-block:: C

    void usbh_hid_run(struct usbh_hid *hid_class);

- **hid_class** Registered HID interface instance.

usbh_hid_stop
""""""""""""""""""""""""""""""""""""

Weak function called by the class driver on disconnect. The class driver cancels the interface's interrupt URBs first. In this function, wait for application threads to finish and release their resources. The class driver releases the HID instance after the function returns.

.. code-block:: C

    void usbh_hid_stop(struct usbh_hid *hid_class);

- **hid_class** HID interface instance being disconnected.

lshid
""""""""""""""""""""""""""""""""""""

Shell command that reads a report descriptor and prints its parsed items. Register it with the shell, then run a command such as ``lshid /dev/input0``.

.. code-block:: C

    int lshid(int argc, char **argv);

- **argc / argv** Command arguments. ``argv[1]`` is the HID device path.
- **return** ``0`` on success, or a negative error.

See the :doc:`HID Host example <../demo/usbh_hid>` for the complete receive and decode flow.

MSC
-----------------

usbh_msc_scsi_init
""""""""""""""""""""""""""""""""""""

``usbh_msc_scsi_init`` initializes msc scsi device. Gets MSC status and capacity information.

.. code-block:: C

    int usbh_msc_scsi_init(struct usbh_msc *msc_class);

- **msc_class**  msc structure handle
- **return**  0 indicates normal, other values indicate error

usbh_msc_scsi_write10
""""""""""""""""""""""""""""""""""""

``usbh_msc_scsi_write10`` writes data to msc device.

.. code-block:: C

    int usbh_msc_scsi_write10(struct usbh_msc *msc_class, uint32_t start_sector, const uint8_t *buffer, uint32_t nsectors);

- **msc_class**  msc structure handle
- **start_sector**  starting sector
- **buffer**  data buffer pointer
- **nsectors**  Number of sectors to write, up to 65535 per call. The transmit buffer must hold at least ``nsectors * msc_class->blocksize`` bytes.
- **return**  returns 0 for normal, other values indicate error

usbh_msc_scsi_read10
""""""""""""""""""""""""""""""""""""

``usbh_msc_scsi_read10`` reads data from msc device.

.. code-block:: C

    int usbh_msc_scsi_read10(struct usbh_msc *msc_class, uint32_t start_sector, const uint8_t *buffer, uint32_t nsectors);

- **msc_class**  msc structure handle
- **start_sector**  starting sector
- **buffer** Writable receive buffer with at least ``nsectors * msc_class->blocksize`` bytes
- **nsectors** Number of sectors to read, up to 65535 per call
- **return**  returns 0 for normal, other values indicate error

NETWORK
-----------------

CDC ECM, CDC NCM, and RNDIS use the ``usbh_cdc_ecm_*``, ``usbh_cdc_ncm_*``, and ``usbh_rndis_*`` interfaces respectively. The drivers expose ``*_run()`` and ``*_stop()`` hooks for startup and shutdown, use ``*_link_up()`` to report link state, and deliver received frames to the network stack through ``*_eth_input()``. To send, obtain a buffer with ``*_get_eth_txbuf()``, fill it with an Ethernet frame, and call ``*_eth_output()``.

After integrating lwIP or another network stack that supports sockets, the application can use the socket API.
