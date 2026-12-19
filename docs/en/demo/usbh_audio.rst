Audio Host
=================

.. note:: The host UAC framework and isochronous driver require a commercial license. Contact CherryUSB to purchase one.


Microphone streaming
--------------------

- Register a frame pool. Set ``AUDIO_MIC_EP_MAX_MPS`` to the maximum supported isochronous IN packet size to reduce RAM usage. Each frame contains between 0 and ``x * AUDIO_MIC_ISO_PACKETS`` bytes, where ``x`` is the actual isochronous IN maximum packet size.

.. code-block:: C

    #define AUDIP_MIC_POOL_SIZE (10)
    static USB_MEM_ALIGNX uint8_t frame_mic_buffer[AUDIO_MIC_EP_MAX_MPS * AUDIO_MIC_ISO_PACKETS * AUDIP_MIC_POOL_SIZE];
    static struct usbh_audioframe frame_mic_pool[AUDIP_MIC_POOL_SIZE];

    for (uint8_t i = 0; i < AUDIP_MIC_POOL_SIZE; i++) {
        frame_mic_pool[i].frame_buf = frame_mic_buffer + i * AUDIO_MIC_EP_MAX_MPS * AUDIO_MIC_ISO_PACKETS;
        frame_mic_pool[i].frame_bufsize = AUDIO_MIC_EP_MAX_MPS * AUDIO_MIC_ISO_PACKETS;
    }

    usbh_audio_mic_stream_create(frame_mic_pool, AUDIP_MIC_POOL_SIZE);

- Start a microphone receive thread to process data. Return each frame to the queue after processing it.

.. code-block:: C

    static void usbh_audio_mic_frame_thread(void *argument)
    {
        int ret;
        struct usbh_audioframe *frame;

        while (1) {
            ret = usbh_audio_mic_stream_dequeue(&frame, 0xfffffff);
            if (ret < 0) {
                continue;
            }

            USB_LOG_RAW("frame buf:%p,frame len:%d\r\n", frame->frame_buf, frame->frame_size);

            usbh_audio_mic_stream_enqueue(frame);
        }
    }

- Pass the sample rate in Hz, bit resolution and channel count in that order. Start mono capture with ``usbh_audio_mic_stream_start(48000, 16, 1)`` and stop it with ``usbh_audio_mic_stream_stop()``.

Speaker streaming
------------------

- Register a frame pool. Set ``AUDIO_SPEAKER_EP_MAX_MPS`` to the maximum supported isochronous OUT packet size to reduce RAM usage. Fill each frame with ``ep_out_mps * AUDIO_SPEAKER_ISO_PACKETS`` bytes.

.. code-block:: C

    #define AUDIO_SPEAKER_POOL_SIZE (10)
    static USB_MEM_ALIGNX uint8_t frame_speaker_buffer[AUDIO_SPEAKER_EP_MAX_MPS * AUDIO_SPEAKER_ISO_PACKETS * AUDIO_SPEAKER_POOL_SIZE];
    static struct usbh_audioframe frame_speaker_pool[AUDIO_SPEAKER_POOL_SIZE];

    for (uint8_t i = 0; i < AUDIO_SPEAKER_POOL_SIZE; i++) {
        frame_speaker_pool[i].frame_buf = frame_speaker_buffer + i * AUDIO_SPEAKER_EP_MAX_MPS * AUDIO_SPEAKER_ISO_PACKETS;
        frame_speaker_pool[i].frame_bufsize = AUDIO_SPEAKER_EP_MAX_MPS * AUDIO_SPEAKER_ISO_PACKETS;
    }

    usbh_audio_speaker_stream_create(frame_speaker_pool, AUDIO_SPEAKER_POOL_SIZE);

- Start stereo playback with ``usbh_audio_speaker_stream_start(48000, 16, 2)`` and stop it with ``usbh_audio_speaker_stream_stop()``.
- Allocate a frame with ``usbh_uac_speaker_frame_alloc()``, fill it with data, then queue it with ``usbh_uac_speaker_frame_send()``.
- After ``usbh_audio_speaker_stream_start()``, the example handles speaker frames in a periodic interrupt. The application can move this handling to a thread.

Configuration macros
--------------------

.. code-block:: C

    #define AUDIO_MIC_ISO_PACKETS  (1)
    #define AUDIO_MIC_EP_MAX_MPS   1024

- ``AUDIO_MIC_ISO_PACKETS`` is the number of isochronous packets per transfer. The frame or microframe cadence comes from ``bInterval``. For example, full-speed ``bInterval = 1`` and high-speed ``bInterval = 4`` both schedule a packet every 1 ms.
- ``AUDIO_MIC_EP_MAX_MPS`` is the maximum packet size of the audio IN endpoint in bytes.

.. code-block:: C

    #define AUDIO_SPEAKER_ISO_PACKETS  (1)
    #define AUDIO_SPEAKER_EP_MAX_MPS   1024

- ``AUDIO_SPEAKER_ISO_PACKETS`` is the number of isochronous packets per transfer. The frame or microframe cadence comes from ``bInterval``. For example, full-speed ``bInterval = 1`` and high-speed ``bInterval = 4`` both schedule a packet every 1 ms.
- ``AUDIO_SPEAKER_EP_MAX_MPS`` is the maximum packet size of the audio OUT endpoint in bytes.

.. note:: Increasing ``AUDIO_MIC_ISO_PACKETS`` or ``AUDIO_SPEAKER_ISO_PACKETS`` uses more RAM and can reduce the interrupt rate on controllers with scatter/gather DMA. Buffer DMA and FIFO modes retain the same interrupt rate.
