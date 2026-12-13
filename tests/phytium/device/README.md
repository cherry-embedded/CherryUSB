# PE2204 FreeRTOS USB Device

工程使用飞腾 FreeRTOS SDK、仓库内的 `cherryusb.mk` 和 `demo/cdc_acm_template.c`。默认配置为 PE2204 Demo、AArch32 hardfp、CDNS2 高速设备。

## 编译

在本目录执行以下命令。

```sh
source /etc/profile.d/phytium_dev.sh
make load_kconfig LOAD_CONFIG_NAME=pe2204_aarch32_demo_cdns2_hardfp
make all -j8
```

默认使用 `$AARCH32_CROSS_PATH/../phytium-free-rtos-sdk`。如果 SDK 安装在其他目录，编译前设置 `FREERTOS_SDK_DIR`。

生成的 `pe2204_aarch32_demo_cdns2_hardfp.elf` 与 Host 例程同名，请使用本目录下的文件。执行 `make image USR_BOOT_DIR=/path/to/tftpboot` 可将 ELF 复制为 `freertos.elf`。

## 运行

在 U-Boot 中加载并启动固件。

```text
tftpboot 0xf0000000 freertos.elf
bootelf 0xf0000000
```

上电后进入 UART1 Letter Shell。用 `usbd start [id]` 和 `usbd stop [id]` 启停对应控制器，省略 ID 时默认使用 0。三个控制器可以独立启动和停止，重复启动不会重新初始化。

```text
usbd start 0
usbd start 1
usbd start 2
usbd send 1
usbd stop 1
```

| ID | USB2 控制器基址 | IRQ |
| --- | --- | --- |
| 0 | `0x31800000` | 64 |
| 1 | `0x32800000` | 46 |
| 2 | `0x32840000` | 47 |

选用的端口需要有 Device 接线，且板级固件已将其设为 Device 模式。Shell 命令不会切换板级 USB 角色。

在电脑上打开目标虚拟串口并置位 DTR，再执行 `usbd send [id]`。每次调用 CDC ACM 模板发送 2048 字节，Shell 等待发送完成后返回。省略 ID 时使用 0。模板的 DTR 标志和收发缓冲区在各总线之间共享。
