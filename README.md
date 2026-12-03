# Pico 4 路 Serial Hub

简体中文 | [English](README_EN.md)

基于 RP2040（Raspberry Pi Pico）的 4 路 UART 串口服务器。Pico 通过 USB 枚举为一个复合设备，PC 上出现 4 个独立的 CDC-ACM 串口，分别对应 4 路收发通道。

## 系统结构

![系统结构图](docs/images/system-architecture-cn.png)

*图 1：Serial Hub 系统结构（PC ↔ USB CDC ↔ 环形缓冲区 ↔ UART / PIO UART ↔ 外部设备）*

- Pico 作为 USB 复合设备，使用 TinyUSB 实现 4 组 CDC-ACM 功能。每组功能占用一个中断通知端点、一个批量 IN 端点和一个批量 OUT 端点，PC 侧使用系统自带驱动，无需安装自定义驱动。
- 每路通道都有独立的 TX/RX 环形缓冲区（各 512 字节，可用 511 字节），USB 侧与 UART 侧通过缓冲区解耦，任何一侧短暂繁忙都不会阻塞另一侧。
- Ch0/Ch1 使用 RP2040 硬件 UART，接收数据由 UART 中断写入 RX 缓冲区；Ch2/Ch3 使用 PIO 状态机实现 UART，发送与接收均由主循环轮询处理。
- 主循环依次处理 PIO 接收、TinyUSB 设备任务和 UART 发送，并维护板载 LED 心跳。USB 未枚举时 LED 以 250 ms 周期闪烁，枚举后改为 1 s 周期。
- 每路波特率由主机打开串口时下发的 CDC `SET_LINE_CODING` 独立设置，4 路互不影响。

数据流：

```text
PC COMx <--USB CDC--> TX/RX ringbuf <--> UART0 / UART1 / PIO UART <--> 外部串口设备
```

## 通道与引脚

![引脚图](docs/images/pinout.png)

*图 2：Pico 引脚分配（4 路 UART、状态灯、电源与地）*

| 通道 | 实现方式 | TX | RX | 说明 |
| ---- | ---- | ---- | ---- | ---- |
| Ch0 | 硬件 UART0 | GP0 | GP1 | 硬件 FIFO，RX 中断 |
| Ch1 | 硬件 UART1 | GP4 | GP5 | 硬件 FIFO，RX 中断 |
| Ch2 | PIO UART | GP8 | GP9 | PIO0 SM0(TX) / SM1(RX) |
| Ch3 | PIO UART | GP12 | GP13 | PIO0 SM2(TX) / SM3(RX) |

- 电平：3.3V TTL。对接 RS232/RS485 时需要外部电平转换。
- 外部设备必须与 Pico 共地；3V3 与 GND 引脚位置见上方引脚图。
- 状态灯：GP25（Pico 板载 LED）。未枚举时 250 ms 闪烁，枚举后 1 s 闪烁。
- USB 供电，外部串口设备不要向 Pico 回灌电压。

## 软件结构

```text
main.c                 初始化与主循环
serial_hub.c/h         4 路通道抽象、TX/RX 缓冲与分发
ringbuf.c/h            SPSC 环形缓冲区
uart_hw.c/h            UART0/UART1 初始化、RX 中断、TX 轮询
pio_uart.c/h           PIO UART 初始化、波特率重配、收发轮询
pio_uart_tx.pio        8N1 UART 发送 PIO 程序
pio_uart_rx.pio        8N1 UART 接收 PIO 程序
usb_cdc_composite.c/h  TinyUSB 设备任务、4 路 CDC 数据搬运
usb_descriptors.c      4 路 CDC 复合设备描述符
tusb_config.h          TinyUSB 配置（CFG_TUD_CDC = 4）
```

每路 TX/RX 各有一个 512 字节环形缓冲区（可用 511 字节）：

- UART → PC：RX 缓冲区满时丢弃新收到的字节，并累加 `rx_dropped`。
- PC → UART：TX 缓冲区满时数据保留在 TinyUSB CDC FIFO 中，由 USB 主机端自然反压；仅在异常情况下出现部分写入时累加 `tx_dropped`。

## 编译

### VS Code + Raspberry Pi Pico 扩展

直接使用扩展的 **Compile** 按钮，或在扩展终端中执行：

```powershell
cmake -S . -B build -G Ninja
cmake --build build -j 8
```

### 命令行

```powershell
$env:PICO_SDK_PATH = "$env:USERPROFILE/.pico-sdk/sdk/2.3.1"
$env:PICO_TOOLCHAIN_PATH = "$env:USERPROFILE/.pico-sdk/toolchain/15_2_Rel1"
$env:PATH = "$env:USERPROFILE/.pico-sdk/ninja/v1.13.2;$env:USERPROFILE/.pico-sdk/toolchain/15_2_Rel1/bin;$env:PATH"

cmake -S . -B build -G Ninja
cmake --build build -j 8
```

生成文件：

- `build/serial_hub_pico.uf2`：按住 BOOTSEL 上电后拖入 Pico 盘符即可烧录。
- `build/serial_hub_pico.elf` / `.bin` / `.hex`：调试或其他烧录方式使用。

## 使用

1. 烧录固件并重新上电。
2. PC 会出现 4 个新的 COM 端口。四个 CDC 接口的 iInterface 字符串分别为：
   - `Serial Hub Ch0 (UART0)`
   - `Serial Hub Ch1 (UART1)`
   - `Serial Hub Ch2 (PIO UART0)`
   - `Serial Hub Ch3 (PIO UART1)`
3. 用任意串口工具打开对应 COM 口，默认 **115200 8N1**。
4. 串口工具打开时会下发 `SET_LINE_CODING`，固件会同步修改该通道的波特率（300 ~ 3000000）。数据位/校验位固定为 8N1。

> Windows 10/11、macOS、Linux 自带 CDC-ACM 驱动。Windows 7 需要自行安装 CDC 串口 INF。
>
> 4 个 COM 口的编号顺序由操作系统决定。Windows 的 `usbser.sys` 会把所有 CDC 口统一显示为 “USB Serial Device (COMx)”，不会采用 USB 描述符里的 iInterface 字符串；接口字符串可在设备属性 → 详细信息 → “总线报告的设备描述” 中查看，Linux 可在 `udevadm info` 或 `/dev/serial/by-id` 中看到。

### Windows 设备管理器显示通道号

Windows 的端口标题来自驱动 INF，而不是 USB 描述符，所以仅改固件无法让设备管理器显示 “Ch0/Ch1…”。用随附脚本给 4 个接口写入设备级 `FriendlyName` 即可（不需要装驱动）：

```text
双击 tools\rename_serial_hub_ports.cmd
```

- 会弹出 UAC 提权窗口，确认后自动改名并重启设备，设备管理器立即刷新为：
  `Serial Hub Ch0 - UART0 (COMx)` … `Serial Hub Ch3 - PIO UART1 (COMx)`。
- 名称保存在注册表 `HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_2E8A&PID_000B&MI_0x\...` 下，按“板子序列号 + USB 口”记忆；换 USB 口后重新运行一次即可。
- 预览不改动：`powershell -ExecutionPolicy Bypass -File tools\rename_serial_hub_ports.ps1 -DryRun`
- 撤销改名：`powershell -ExecutionPolicy Bypass -File tools\rename_serial_hub_ports.ps1 -Restore`（需管理员）。

## 软件截图

![设备管理器与串口工具截图](docs/images/software-screenshot.png)

*图 3：Windows 设备管理器中的 4 个通道（端口名称由 tools\rename_serial_hub_ports.cmd 设置）*

- 设备管理器 → 端口（COM 和 LPT）中应显示 4 个通道名称及各自的 COM 号，便于区分接线。
- 4 个串口可以同时打开，波特率分别设置，互不影响。
- 运行回环测试时，输出会按通道标注，例如 `Ch0 (UART0) COM16: OK (97 bytes)`。

## 自测

将每路 TX 与 RX 短接（GP0-GP1、GP4-GP5、GP8-GP9、GP12-GP13），然后运行：

```powershell
pip install pyserial
python tools/serial_hub_test.py --baud 115200
```

脚本会按 VID/PID（`2E8A:000B`）自动查找 4 个端口，并在 Windows 下按接口号 `MI_00/02/04/06` 映射到 Ch0–Ch3，不依赖 COM 编号顺序；也可以手动指定：

```powershell
python tools/serial_hub_test.py --ports COM5 COM6 COM7 COM8
```

每路发送一段 ASCII 数据并回读，打印 `OK` 或 `FAIL`。

## 注意事项与限制

- PIO UART 接收由主循环轮询，对时序较敏感，建议用于 9600 / 19200 / 115200 等中低波特率；230400 以上请优先使用 Ch0/Ch1 的硬件 UART。
- 当前仅实现 8N1，不支持硬件流控（RTS/CTS）、校验位和数据位动态修改。
- USB 未连接或主机不读取时，UART 接收数据最终会被丢弃，这是无流控串口的正常背压行为。
- 未实现 1200 bps touch 进入 BOOTSEL；需要刷新固件时按住 BOOTSEL 重新上电。
- 若需要修改 VID/PID，请编辑 `usb_descriptors.c` 中的 `USB_VID` / `USB_PID`。
