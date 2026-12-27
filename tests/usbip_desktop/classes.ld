/* SPDX-License-Identifier: Apache-2.0 */
SECTIONS
{
    .usbcls ALIGN(4096) :
    {
        __usbh_class_info_start__ = .;
        KEEP(*(.usbh_class_info))
        __usbh_class_info_end__ = .;
    }
}
INSERT AFTER .data;
