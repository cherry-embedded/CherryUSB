# PE2204 USB Host

在本目录执行以下命令。

```sh
source /etc/profile.d/phytium_dev.sh
make load_kconfig LOAD_CONFIG_NAME=pe2204_aarch32_demo_xhci_hardfp
make image
tftpboot 0xf0000000 freertos.elf
bootelf 0xf0000000
```

默认从 `AARCH32_CROSS_PATH` 的上一级目录查找 `phytium-free-rtos-sdk`。其他目录布局可在编译前设置环境变量 `FREERTOS_SDK_DIR`。

工程的 `Kconfig` 引入了 `../../../Kconfig`，可通过 `make menuconfig` 中的 `CherryUSB Configuration` 配置本地协议栈。

工程通过 `../../../cherryusb.mk` 编译本仓库的 Host、Hub、FreeRTOS OSAL 和所选的 xHCI 或 CDNS2 驱动。仅在预处理链接脚本时定义 `CONFIG_USE_CHERRY_USB`，用于保留类驱动表。

在 UART1 的 Letter Shell 中依次执行以下命令。

```text
usbh start 0
usbh start 1
lsusb -V
lsusb -t
usbh stop 0
usbh stop 1
```

`usbh start [id]` 和 `usbh stop [id]` 分别启动和停止指定控制器。控制器 ID 与总线 ID 一一对应，省略 ID 时默认操作总线 0。各总线可以同时运行，重复启动同一 ID 不会重新初始化。

xHCI 支持 ID 0 和 1。使用 CDNS2 时，将上面的配置名换为 `pe2204_aarch32_demo_cdns2_hardfp`，可分别启动 ID 0、1、2。插拔设备时查看串口中的 `connected` 和 `disconnected` 日志。
