# CherryUSB 桌面 USB/IP Host

Windows 使用 Winsock2，Linux 和 WSL 使用 POSIX socket。MCU 工程仍默认使用 lwIP。桌面测试通过 pthread 实现本例需要的 OSAL 接口，使用系统默认线程栈和调度策略。shell 用于挂载、枚举和查看设备。

默认启用以下 Host 驱动。

- HID、MSC、Xbox 手柄、Android Open Accessory（AOA）
- CDC ACM、CH34x、CP210x、FTDI、PL2303 和 GSM 串口，共用 8 个串口实例
- UVC 视频和 UAC 音频，可用 `lsusb -v` 查看描述符

VHCI 支持 Control、Bulk 和 Interrupt，暂不支持 ISO。启用 UVC、UAC 可测试类驱动匹配，当前 shell 未提供音视频采集命令。

## 编译

在当前目录使用 CMake、Ninja 和 GCC。Windows 使用带 winpthreads 的 MinGW-w64，例如 MSYS2 UCRT64。链接脚本需要 GNU ld。

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

Linux 和 WSL 运行 `./build/cherryusb`，Windows PowerShell 运行 `.\build\cherryusb.exe`。

也可以从 WSL 交叉编译 Windows 程序。

```sh
cmake -S . -B build/windows -G Ninja -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc-posix
cmake --build build/windows
./build/windows/cherryusb.exe
```

## 交互式 shell

- 按 Tab 补全命令、`usbip` 子命令和 `lsusb` 选项。例如输入 `us` 按 Tab，再输入 `li` 按 Tab，可得到 `usbip list `。多个匹配项会先补全公共前缀，再按 Tab 可查看候选项。
- 用 ↑ 和 ↓ 浏览历史。回到最新一行会恢复浏览前尚未提交的输入。`history` 列出本次会话最近 32 条命令，连续重复的命令只保留一条，退出后清空。
- 用 ← 和 → 移动光标，Home 和 End 跳到行首和行尾，Backspace 和 Delete 删除字符，Ctrl+U 清空输入。
- 标准输入或输出重定向时按行执行命令，支持管道和脚本。

## 连接 Windows 上的设备

安装 [usbipd-win](https://github.com/dorssel/usbipd-win) 后，在管理员 PowerShell 查看设备并共享选定的 BUSID。下例假设目标为 1-2。接管期间 Windows 无法同时使用该设备，测试存储设备时先关闭占用它的应用。

```powershell
usbipd list
usbipd bind --busid 1-2
```

由 CherryUSB 直接发起挂载，无需执行 `usbipd attach --wsl`。本机 Windows 程序和镜像网络下的 WSL2 使用 127.0.0.1。WSL2 默认 NAT 网络下，在 WSL 中用 `ip route show default` 查看网关，使用该 Windows 主机地址替换下面的 127.0.0.1。默认 TCP 端口为 3240。

在 CherryUSB shell 中依次输入以下命令。attach 后等待枚举完成再运行 lsusb，detach 后等待断开日志再复用端口。

```text
help
usbip list 127.0.0.1
usbip attach 1 127.0.0.1 1-2
lsusb -t
lsusb -v
usbip detach 1
exit
```

本地端口范围为 1 到 8。list 和 attach 可在命令末尾指定 TCP 端口。退出时程序释放已挂载的设备。需要取消共享时，在管理员 PowerShell 运行 `usbipd unbind --busid 1-2`。
