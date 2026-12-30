# Allwinner Sunxi USB

## 芯片代号与对外型号

`sunxi` 是全志 SoC 系列的统称。下表按全志 SDK 的平台代号列出代表型号和 USB 控制器资源。工程配置使用对应的 `CONFIG_ARCH_*` 宏。

| 平台代号 | 对外型号 | SDK 架构宏 | USB0 Device | USB0 Host | USB1 Host |
| --- | --- | --- | --- | --- | --- |
| sun8iw18p1 | [R328](https://cloud.tencent.com/developer/article/2386644) | `CONFIG_ARCH_SUN8IW18P1` | MUSB | — | — |
| sun8iw19 | [V831](https://whycan.com/t_9132.html) | `CONFIG_ARCH_SUN8IW19` | MUSB | EHCI | — |
| sun8iw20 | [T113](https://github.com/DongshanPI/100ASK_T113s3-SdNand_TinaSDK5/blob/master/device/config/chips/t113/configs/evb1_auto/linux-5.4/board.dts)、[R528](https://github.com/DongshanPI/100ASK_T113-Pro_TinaSDK/blob/master/device/config/chips/t113/configs/100ask/linux-5.4/board.dts) | `CONFIG_ARCH_SUN8IW20` | MUSB | EHCI + OHCI | EHCI + OHCI |
| sun20iw1 | [D1](https://bbs.aw-ol.com/topic/42/)、D1s、F133 | `CONFIG_ARCH_SUN20IW1` | MUSB | EHCI + OHCI | EHCI + OHCI |
| sun20iw2 | [R128](https://blog.51cto.com/u_15380233/10236454) | `CONFIG_ARCH_SUN20IW2` | MUSB | EHCI + OHCI | — |
| sun251iw1 | [H135](https://whycan.com/viewtopic.php?action=onlyshowauthor&id=12128) | `CONFIG_ARCH_SUN251IW1` | MUSB | EHCI + OHCI | EHCI + OHCI |
| sun252iw2 | F101S2、F101S3 | `CONFIG_ARCH_SUN252IW2` | MUSB | EHCI + OHCI | — |

## 控制器基地址

| 平台代号 | USB0 MUSB | USB0 EHCI | USB1 EHCI |
| --- | --- | --- | --- |
| sun8iw18p1 | `0x05100000` | — | — |
| sun8iw19 | `0x05100000` | `0x05101000` | — |
| sun8iw20、sun20iw1、sun251iw1 | `0x04100000` | `0x04101000` | `0x04200000` |
| sun20iw2 | `0x40B42000` | `0x40B43000` | — |
| sun252iw2 | `0x04100000` | `0x04101000` | — |

USB0 的 MUSB 和 HCI 共用 PHY，切换角色前先反初始化当前控制器。USB1 有独立 PHY，可与 USB0 Device 同时使用。OHCI 基地址为同一路 EHCI 基地址加 `0x400`。

## 接入 CherryUSB

### 选择芯片

Device 和 Host 都需要指定芯片。请从上表中选择一个 `CONFIG_ARCH_*` 芯片宏，在工程的 `usb_config.h` 或全局编译选项中定义。若全志 SDK 已定义对应宏，直接沿用即可。CherryUSB 不预选芯片。

例如，T113 工程在 `usb_config.h` 中添加以下定义。

```c
#define CONFIG_ARCH_SUN8IW20 1
```

F101S2 和 F101S3 工程使用 `CONFIG_ARCH_SUN252IW2`。`CONFIG_ARCH_ARM` 和 `CONFIG_ARCH_RISCV` 用于区分处理器架构，不能代替芯片宏。未选择芯片或同时定义多个芯片宏时，编译会报错。

### 选择控制器

使用 CherryUSB 构建脚本时，按角色选择控制器。两种角色共用本目录的 `usb_glue_sunxi.c` 和 `usb_phy.c`。

| 角色 | CMake / Make | RT-Thread 软件包 |
| --- | --- | --- |
| Device | `CONFIG_CHERRYUSB_DEVICE_MUSB_SUNXI` | `PKG_CHERRYUSB_DEVICE_MUSB_SUNXI` |
| Host (EHCI) | `CONFIG_CHERRYUSB_HOST_EHCI_SUNXI` | `PKG_CHERRYUSB_HOST_EHCI_SUNXI` |
| Host (EHCI + OHCI) | `CONFIG_CHERRYUSB_HOST_EHCI_SUNXI_WITH_OHCI` | `PKG_CHERRYUSB_HOST_EHCI_SUNXI_WITH_OHCI` |

### 公共配置

`usb_glue_sunxi.c` 默认编译芯片具备的 Device 和 Host 底层接口，无需额外的角色开关。实际使用的角色由工程加入的控制器驱动和初始化调用决定。

在 `usb_config.h` 中配置寄存器布局。单角色工程也使用这份配置。`sun8iw18p1` 只有 Device，可省略 EHCI 配置。

```c
#define CONFIG_USB_MUSB_SUNXI
#define CONFIG_USB_DCACHE_ENABLE
#define CONFIG_USB_EHCI_HCCR_OFFSET 0
#define CONFIG_USB_EHCI_CONFIGFLAG
#define CONFIG_USB_EHCI_DESC_DCACHE_ENABLE
```

手动集成时加入 `usb_glue_sunxi.c` 和 `usb_phy.c`，添加 `port/musb`、`port/ehci` 和 `port/ohci` 头文件搜索路径，并提供全志 HAL 的时钟、复位和中断接口。单角色工程需要链接器移除未使用的接口，GCC 可使用 `-ffunction-sections -fdata-sections` 和 `-Wl,--gc-sections`。

### Device

手动集成时加入 `port/musb/usb_dc_musb.c`。MUSB 通过 PIO 访问 FIFO，启用高速模式时定义 `CONFIG_USB_HS`。

### Host

在 Kconfig 的主机控制器菜单中二选一。

- `ehci_sunxi` 只编译 EHCI 驱动，保持 `CONFIG_USB_EHCI_WITH_OHCI` 未定义。
- `ehci_sunxi_with_ohci` 同时编译 EHCI 和 OHCI 驱动，构建脚本自动定义 `CONFIG_USB_EHCI_WITH_OHCI`。在 `usb_config.h` 中将 `CONFIG_USB_OHCI_HCOR_OFFSET` 设为 `0x400`。

手动集成时加入 `port/ehci/usb_hc_ehci.c`。使用伴随控制器时再加入 `port/ohci/usb_hc_ohci.c`，定义 `CONFIG_USB_EHCI_WITH_OHCI` 并设置上述偏移。板级代码负责 Host VBUS 供电和 GPIO 配置。

### EHCI 初始化示例

T113 使用 USB0 Device 和 USB1 Host 时，在完成设备描述符和接口注册后调用以下函数。Device 和 Host 各自使用逻辑总线 0，Host 根据基地址选择物理端口。

```c
usbd_initialize(0, 0x04100000U, usbd_event_handler);
usbh_initialize(0, 0x04200000U, NULL);
```

T113 同时使用两路 Host 时，将 `CONFIG_USBHOST_MAX_BUS` 设为 2。

```c
usbh_initialize(0, 0x04101000U, NULL);
usbh_initialize(1, 0x04200000U, NULL);
```
