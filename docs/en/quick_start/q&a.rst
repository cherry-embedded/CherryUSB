Q & A
============================================

Porting Question Template
------------------------------

Please submit questions through the following channels:
- RT-Thread Official Forum: https://club.rt-thread.org/ask/tag/5f5f851966917b14.html
- Github issue: https://github.com/cherry-embedded/CherryUSB/issues/new/choose

Please include the following information in your question:

- Version being used
- Board, pins, and USB IP being used
- Whether USB interrupts, USB clock, USB pins, USB PHY configuration are configured, and whether USB register addresses are correct (include screenshots)
- Whether USB interrupts are triggered
- Whether the chip has cache functionality and whether no-cache processing has been implemented (include screenshots)
- Whether USB circuit is drawn correctly, whether dupont wires are used for connection, whether direct connection is used; if normal, please explain why it's normal
- If interrupts can be triggered, configure **#define CONFIG_USB_DBG_LEVEL USB_DBG_LOG** and provide logs (limited to commercial IPs only; other IPs are prohibited from enabling logs, otherwise enumeration will fail)
- Whether the chip has been taped out and is being sold

Other Question Template
--------------------------------

Specifically describe the phenomenon, reproduction method, test using my provided demo, and provide complete logs

How Much Performance Can CherryUSB Achieve
----------------------------------------------------------------

Reference: :ref:`performace_show`

ST IP Naming Issues
-------------------------

ST naming uses USB_OTG_FS, USB_OTG_HS, which doesn't indicate whether it's actually high-speed or full-speed, but represents the maximum speed it can support (high-speed). Both are actually full-speed and require external high-speed PHY. Therefore, please avoid using these terms in questions; use USB0(PA11/PA12), USB1(PB14/PB15) instead. The same applies to other domestic manufacturers.

GD IP Issues
------------------

GD IP uses DWC2, but all hardware parameters read are 0 (I don't understand why they don't want people to know). Therefore, users need to know the hardware information themselves. Starting from version 1.5.0, because hardware information needs to be read, it cannot be used directly.

Additionally, GD cannot use the EPDIS function to close endpoints after reset. Users need to delete the following code from the reset interrupt:

.. code-block:: C

    USB_OTG_INEP(i)->DIEPCTL = (USB_OTG_DIEPCTL_EPDIS | USB_OTG_DIEPCTL_SNAK);
    USB_OTG_OUTEP(i)->DOEPCTL = (USB_OTG_DOEPCTL_EPDIS | USB_OTG_DOEPCTL_SNAK);

There may also be other unknown bugs; please test yourself.

.. note:: Starting with v1.7.0, ``dwc2_get_gd_reg()`` provides DWC2 parameter register values in software in place of the hardware register values.

Cannot enumerate after enabling USB_LOG_DBG
----------------------------------------------------------------

Only commercial IPs can enumerate after enabling, other IPs are prohibited from enabling, otherwise enumeration will fail. Those who know, know.

Which version to use for USB3 CV testing
--------------------------------------------

Version 1.4.3 and above

Ep addr XXX fifo overflow
------------------------------

.. figure:: img/question1.png

This error indicates that the default FIFO space setting for this endpoint is insufficient and needs to be increased. This is commonly seen in DWC2/MUSB IP. Refer to relevant glue files for FIFO settings.

Ep addr XXX overflow
------------------------------

.. figure:: img/question2.png

This error indicates that the IP hardware doesn't have that many endpoints. Please change IP or reduce endpoint usage.
Of course, you can also modify to bidirectional endpoints. Considering that not all IPs support bidirectional endpoints, the default demo doesn't implement bidirectional functionality. For example, the default is 81 02 rather than 81 01. If supported, modify it yourself. Some IP bidirectional endpoints may occupy the same hardware information and may not be usable simultaneously, please check yourself.

This dwc2 version does not support dma mode, so stop working
----------------------------------------------------------------

This DWC2 version doesn't support DMA mode, prohibited from use. Not using DMA mode will frequently trigger NAK interrupts (about every tens of microseconds), causing excessively high CPU usage.

Which chips support OTG
------------------------------

Currently, only HPM chips support OTG functionality in the mainline, automatically switching between host/device modes via ID pin. For other chips, please use manual switching mode OR implement ID recognition driver yourself.

How to change PC-recognized COM port name
----------------------------------------------------------------

This is a Microsoft CDC ACM driver issue that cannot be modified. If modification is needed, please contact Microsoft, pay fees, and write driver to make changes.

Connect and disconnect events not triggering
----------------------------------------------------------------

Currently only HPM chips support connect and disconnect events. For other chips, please use USB VBUS detection circuit. DWC2 IP supports it, but because it requires pin usage and most are log ports, and different enabling configurations vary, support is not provided.

__has_include error
------------------------------------------------------------------
If error occurs, compiler needs to support C99 syntax. If using Keil, please use AC6 compiler.

When to use CONFIG_USB_HS
----------------------------------------------------------------

Enable when your chip hardware supports high speed and you want to initialize in high-speed mode. Related IP will configure internal or external high-speed PHY based on this macro.

Failed to enable port
----------------------------------------------------------------

Insufficient power supply or hardware USB circuit issues

Porting USB host encounters URB return -12/-14
----------------------------------------------------------------

Check PHY configuration, cache configuration (if any), power supply (recommend self-powered)

USB_ERR_NAK explanation
----------------------------------------------------------------

``USB_ERR_NAK`` occurs in DWC2 buffer DMA or slave mode. CherryUSB uses buffer DMA. In buffer DMA mode, software handles NAK interrupts for interrupt transfers, so they can occur frequently.

**Starting with v1.7.0, the driver schedules these transfers using SOF interrupts and the endpoint's bInterval. Applications no longer need a software timer. Earlier releases scheduled transfers only at 1 ms or 125 us.**
DWC2 scatter/gather DMA mode is fully handled by hardware but doesn't support split transfers. In summary, **tasteless to eat, pity to discard**.

USB host recognizes a network adapter but has no connectivity
----------------------------------------------------------------

Manifests as network adapter recognition and IP address allocation but inability to ping. This is because the network adapter itself needs to enable auto-dial, usually requiring AT port settings. Specifically for EC20/ML307 modules.

When to enable CONFIG_USB_DCACHE_ENABLE
-------------------------------------------------

Enable this macro when chip has cache functionality and doesn't use no-cache RAM to ensure data consistency. **When using EHCI, nocache RAM is still needed internally**. Usually, for third-party platforms or components that don't use no-cache RAM macros but use global variables or malloc operations, this RAM typically goes through cache, requiring this macro. Recommend mandatory enabling for third-party platform usage.

Which IPs have data alignment requirements
-------------------------------------------------

- When CONFIG_USB_DCACHE_ENABLE is not enabled, only DWC2/WCH/AIC IP requires 4-byte alignment, others need only 1-byte alignment.
- When CONFIG_USB_DCACHE_ENABLE is enabled, all IPs need alignment to CONFIG_USB_ALIGN_SIZE bytes

Keil usage notes
-------------------------------------------------

It is recommended to use AC6, and set Language C to GNU99, Language C++ to C++11, otherwise some GCC syntax may not be supported, causing compilation failure.

Host thread priorities
-------------------------------------------------

Set the enumeration thread to a lower priority than any USB application thread that submits URBs.

.. _host_urb_lifecycle:

Host URB lifecycle
-------------------------------------------------

Before v1.7.0, keep the URB from device connection until disconnection, including after cancellation. Starting with v1.7.0, keep it from submission until completion or until cancellation finishes. The data toggle now lives in ``usbh_endpoint``, so the URB can be released after successful cancellation. This change prepares for Linux USB and libusb integration.

Host class resource lifetime
-------------------------------------------------

Class resources may be released once the class disconnect function returns. Finish all access to those resources before returning. When one thread owns all class resources, use either of the following approaches.

- Wait for the worker to signal a semaphore on exit.

.. code-block:: C

    static usb_osal_sem_t xxx_exit_sem;

    /* Before starting the worker, create a semaphore with an initial count of 0. */
    xxx_exit_sem = usb_osal_sem_create(0);

    static void xxx_thread(void *arg)
    {
        struct usbh_xxx *xxx = arg;
        int ret;

        while (xxx->hport->connected) {
            usbh_bulk_urb_fill(&xxx->xxxin_urb, xxx->hport, xxx->bulkin,
                               buffer, length, timeout, NULL, NULL);
            ret = usbh_submit_urb(&xxx->xxxin_urb);
            if (ret < 0) {
                break;
            }

            /* Process the received data. */
        }

        /* Finish any remaining cleanup here. */
        usb_osal_sem_give(xxx_exit_sem);
        /* From here, the worker must stop accessing xxx, the URB, and its buffer. */
        usb_osal_thread_delete(NULL);
    }

    void usbh_xxx_stop(struct usbh_xxx *xxx)
    {
        /* Wait until the worker has finished using the class resources. */
        usb_osal_sem_take(xxx_exit_sem, USB_OSAL_WAITING_FOREVER);
    }

- Delete the worker directly when it owns all class resources.

.. code-block:: C

    void usbh_xxx_stop(struct usbh_xxx *xxx)
    {
        usb_osal_thread_delete(xxx->thread);
    }

.. note:: Serial and networking classes already handle this cleanup.

Writing a host class driver
-------------------------------------------------

- In the class connect and disconnect paths, use USB control transfers for enumeration and class setup. Run non-control transfers from the application or worker.
- Keep these paths responsive to plug and unplug events by moving other blocking work to the worker.

.. _host_competition:

Host-Side Race Conditions: v1.6.1 to v1.7.0
-------------------------------------------------

.. list-table::
   :header-rows: 1
   :widths: 24 38 38

   * - Race
     - Behaviour in v1.6.1
     - Behaviour in v1.7.0
   * - EP0 setup packet rewritten concurrently
     - Every class wrote the single per-port setup buffer, so a later writer overwrote an earlier request
     - Each caller owns its packet; the core copies it while holding the port lock
   * - Validation and registration not atomic
     - Link check, busy check, and channel allocation all ran outside the lock, so two threads could both pass
     - All four steps share one critical section, and the busy test also covers an already-bound channel
   * - Cancel entry read a stale channel handle
     - The handle was tested outside the lock and dereferenced inside, racing with interrupt-side release
     - Both the test and the load moved into the critical section
   * - Duplicate completion on cancel
     - The result was overwritten unconditionally and the callback fired unconditionally, even after the ISR had completed the transfer
     - Only an in-flight transfer is rewritten, and the callback has a single exit point
   * - Timeout field serving two roles
     - Transfer duration and the sync/async mode shared one field; the thread cleared it while the ISR read it
     - Duration is read into a local variable and timeout state moved to the channel
   * - EHCI cancel versus hardware progress
     - Busy-waited for the doorbell with interrupts masked, no serialisation, walked the list to find the node
     - Serialised by a mutex, waits asynchronously, and takes the node directly from the channel
   * - Kill on disconnect interrupts submit
     - When the submit path checks for a successful connection and prepares to configure the hardware, it can be preempted by a kill in the psc thread, leading to the use of freed resources
     - The psc thread priority is set to the lowest