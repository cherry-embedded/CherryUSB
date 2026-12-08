Video Host
=================

.. note:: The host UVC framework and isochronous driver require a commercial license. Contact CherryUSB to purchase one.

Streaming workflow
------------------

- Register a frame pool. Two buffers are typical.

.. code-block:: C

    static uint8_t frame_buffer1[IMAGE_WIDTH * IMAGE_HEIGHT * 2];
    static uint8_t frame_buffer2[IMAGE_WIDTH * IMAGE_HEIGHT * 2];
    static struct usbh_videoframe frame_pool[2];

    frame_pool[0].frame_buf = frame_buffer1;
    frame_pool[0].frame_bufsize = IMAGE_WIDTH * IMAGE_HEIGHT * 2;
    frame_pool[1].frame_buf = frame_buffer2;
    frame_pool[1].frame_bufsize = IMAGE_WIDTH * IMAGE_HEIGHT * 2;

    usbh_video_stream_create(frame_pool, 2);

- Create a receive thread to process frames. ``frame->frame_format`` identifies the format, ``frame->frame_buf`` points to the data, and ``frame->frame_size`` gives the size. After processing the frame, return it to the queue with ``usbh_video_stream_enqueue()``.

.. code-block:: C

    static void usbh_video_frame_thread(void *argument)
    {
        int ret;
        struct usbh_videoframe *frame;

        while (1) {
            ret = usbh_video_stream_dequeue(&frame, 0xfffffff);
            if (ret < 0) {
                continue;
            }

            USB_LOG_RAW("frame buf:%p,frame len:%d\r\n", frame->frame_buf, frame->frame_size);

            usbh_video_stream_enqueue(frame);
        }
    }

    usb_osal_thread_create("uvc_frame", 3072, 5, usbh_video_frame_thread, NULL);

- Use ``usbh_video_fps_init()`` to report the frame rate.
- Start streaming with ``usbh_video_stream_start()`` and stop it with ``usbh_video_stream_stop()``.

Configuration macros
--------------------

.. code-block:: C

    #define VIDEO_ISO_PACKETS  (8 * 2)
    #define VIDEO_EP_MAX_MPS   3072

- ``VIDEO_ISO_PACKETS`` is the number of isochronous packets per transfer. Use a multiple of eight. With the example's ``bInterval = 1``, eight packets span 1 ms at high speed or 8 ms at full speed.
- ``VIDEO_EP_MAX_MPS`` is the maximum video endpoint payload in bytes. A controller that supports 3072 bytes per microframe can accommodate cameras that use the full high-speed isochronous payload. A controller with a smaller limit supports only cameras and modes within that limit. This 3072-byte requirement does not apply to bulk cameras.

.. note:: Increasing ``VIDEO_ISO_PACKETS`` uses more RAM and can reduce the interrupt rate on controllers with scatter/gather DMA. Buffer DMA and FIFO modes retain the same interrupt rate.
