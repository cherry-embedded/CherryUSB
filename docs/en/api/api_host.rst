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

Standard control requests
""""""""""""""""""""""""""""""""""""

.. code-block:: C

    int usbh_get_string_desc(struct usbh_hubport *hport, uint8_t index, uint8_t *output, uint16_t output_len);
    int usbh_set_interface(struct usbh_hubport *hport, uint8_t intf, uint8_t altsetting);
    int usbh_endpoint_set_halt(struct usbh_hubport *hport, uint8_t ep_addr);
    int usbh_endpoint_clear_halt(struct usbh_hubport *hport, uint8_t ep_addr);
    int usbh_device_set_feature(struct usbh_hubport *hport, uint16_t feature);
    int usbh_device_clear_feature(struct usbh_hubport *hport, uint16_t feature);

These functions return 0 on success or a negative value on failure.

- ``usbh_get_string_desc()`` reads the requested string descriptor and writes the string to ``output``.
- ``usbh_set_interface()`` selects an alternate setting by interface number. Submit subsequent transfers using the endpoint objects for that setting.
- ``usbh_endpoint_set_halt()`` and ``usbh_endpoint_clear_halt()`` take the complete endpoint address, including its direction bit.
- ``usbh_device_set_feature()`` and ``usbh_device_clear_feature()`` operate on device-level feature selectors such as ``USB_FEATURE_REMOTE_WAKEUP``.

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
