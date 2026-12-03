# Pico 4-Channel Serial Hub

[简体中文](README.md) | English

A 4-channel UART serial hub based on the RP2040 (Raspberry Pi Pico). The Pico enumerates as a single USB composite device, so the PC sees four independent CDC-ACM serial ports, one per UART channel.

## System Architecture

![System architecture](docs/images/system-architecture-en.png)

*Figure 1: Serial Hub architecture (PC ↔ USB CDC ↔ ring buffers ↔ UART / PIO UART ↔ external devices)*

- The Pico is a USB composite device implemented with TinyUSB and presents four CDC-ACM functions. Each function uses one interrupt notification endpoint plus one bulk IN / bulk OUT endpoint pair, so the PC can use the built-in driver and no custom driver is required.
- Every channel has its own TX and RX ring buffer (512 bytes each, 511 usable). The buffers decouple the USB side from the UART side, so a short stall on one side does not block the other.
- Ch0/Ch1 use the RP2040 hardware UARTs, and received bytes are pushed into the RX ring from the UART interrupt. Ch2/Ch3 implement UART with PIO state machines, and both directions are polled from the main loop.
- The main loop services PIO receive, the TinyUSB device task and UART transmit in turn, and maintains the on-board LED heartbeat. The LED blinks every 250 ms while USB is not enumerated and every 1 s once enumerated.
- Each channel's baud rate is set independently from the CDC `SET_LINE_CODING` request sent when the host opens the port; the four channels do not affect each other.

Data flow:

```text
PC COMx <--USB CDC--> TX/RX ring buffers <--> UART0 / UART1 / PIO UART <--> external serial device
```

## Channels and Pinout

![Pinout](docs/images/pinout.png)

*Figure 2: Pico pin assignment (4 UART channels, status LED, power and ground)*

| Channel | Implementation | TX | RX | Notes |
| ---- | ---- | ---- | ---- | ---- |
| Ch0 | Hardware UART0 | GP0 | GP1 | Hardware FIFO, RX interrupt |
| Ch1 | Hardware UART1 | GP4 | GP5 | Hardware FIFO, RX interrupt |
| Ch2 | PIO UART | GP8 | GP9 | PIO0 SM0 (TX) / SM1 (RX) |
| Ch3 | PIO UART | GP12 | GP13 | PIO0 SM2 (TX) / SM3 (RX) |

- Logic level: 3.3 V TTL. Use external transceivers when connecting to RS-232 or RS-485.
- External devices must share ground with the Pico; see the pinout figure above for the 3V3 and GND pins.
- Status LED: GP25 (on-board LED). Blinks every 250 ms before USB enumeration and every 1 s afterwards.
- The board is USB powered. Do not feed voltage from external serial devices back into the Pico.

## Software Structure

```text
main.c                 Initialization and main loop
serial_hub.c/h         Four-channel abstraction, TX/RX buffers and dispatch
ringbuf.c/h            SPSC ring buffer
uart_hw.c/h            UART0/UART1 init, RX interrupt, TX polling
pio_uart.c/h           PIO UART init, baud reconfiguration, TX/RX polling
pio_uart_tx.pio        8N1 UART transmit PIO program
pio_uart_rx.pio        8N1 UART receive PIO program
usb_cdc_composite.c/h  TinyUSB device task, CDC data movement for 4 channels
usb_descriptors.c      Composite descriptors for 4 CDC functions
tusb_config.h          TinyUSB configuration (CFG_TUD_CDC = 4)
```

Each channel has one 512-byte TX ring and one 512-byte RX ring (511 usable):

- UART → PC: when the RX ring is full, newly received bytes are dropped and `rx_dropped` is incremented.
- PC → UART: when the TX ring is full, data stays in the TinyUSB CDC FIFO and the USB host is naturally back-pressured; `tx_dropped` is only incremented on an unexpected partial write.

## Build

### VS Code + Raspberry Pi Pico extension

Use the extension's **Compile** button, or run the following in the extension terminal:

```powershell
cmake -S . -B build -G Ninja
cmake --build build -j 8
```

### Command line

```powershell
$env:PICO_SDK_PATH = "$env:USERPROFILE/.pico-sdk/sdk/2.3.1"
$env:PICO_TOOLCHAIN_PATH = "$env:USERPROFILE/.pico-sdk/toolchain/15_2_Rel1"
$env:PATH = "$env:USERPROFILE/.pico-sdk/ninja/v1.13.2;$env:USERPROFILE/.pico-sdk/toolchain/15_2_Rel1/bin;$env:PATH"

cmake -S . -B build -G Ninja
cmake --build build -j 8
```

Generated files:

- `build/serial_hub_pico.uf2`: hold BOOTSEL while powering up, then drag it onto the Pico drive.
- `build/serial_hub_pico.elf` / `.bin` / `.hex`: for debugging or other flashing methods.

## Usage

1. Flash the firmware and power-cycle the board.
2. Four new COM ports appear on the PC. The iInterface strings of the four CDC functions are:
   - `Serial Hub Ch0 (UART0)`
   - `Serial Hub Ch1 (UART1)`
   - `Serial Hub Ch2 (PIO UART0)`
   - `Serial Hub Ch3 (PIO UART1)`
3. Open the desired COM port with any serial terminal; the default is **115200 8N1**.
4. When the terminal opens the port it sends `SET_LINE_CODING`, and the firmware applies that baud rate to the corresponding channel (300 to 3000000). Data bits and parity are fixed at 8N1.

> Windows 10/11, macOS and Linux include a CDC-ACM driver. Windows 7 requires a CDC serial INF to be installed manually.
>
> The COM numbers are assigned by the operating system. Windows `usbser.sys` labels every CDC port “USB Serial Device (COMx)” and does not use the iInterface string from the USB descriptors. The interface string is visible under Device properties → Details → “Bus reported device description”, and on Linux via `udevadm info` or `/dev/serial/by-id`.

### Showing channel numbers in Windows Device Manager

Windows takes the port title from the driver INF, not from the USB descriptors, so firmware changes alone cannot make Device Manager show “Ch0/Ch1…”. The included script writes a device-level `FriendlyName` for each of the four interfaces (no driver installation required):

```text
Double-click tools\rename_serial_hub_ports.cmd
```

- Approve the UAC prompt; the script renames the devices and restarts them, so Device Manager refreshes immediately to:
  `Serial Hub Ch0 - UART0 (COMx)` … `Serial Hub Ch3 - PIO UART1 (COMx)`.
- The names are stored in the registry under `HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_2E8A&PID_000B&MI_0x\...`, keyed by board serial number and USB port. Run the script again after moving the board to a different USB port.
- Preview without changing anything: `powershell -ExecutionPolicy Bypass -File tools\rename_serial_hub_ports.ps1 -DryRun`
- Undo the rename: `powershell -ExecutionPolicy Bypass -File tools\rename_serial_hub_ports.ps1 -Restore` (administrator required).

## Screenshot

![Device Manager and serial terminal](docs/images/software-screenshot.png)

*Figure 3: The four channels in Windows Device Manager (port names set by tools\rename_serial_hub_ports.cmd)*

- Device Manager → Ports (COM & LPT) should list four channel names with their COM numbers, making the wiring easy to identify.
- All four ports can be opened at the same time, each with its own baud rate.
- The loopback test labels its output by channel, for example `Ch0 (UART0) COM16: OK (97 bytes)`.

## Self-Test

Short each channel's TX to its RX (GP0-GP1, GP4-GP5, GP8-GP9, GP12-GP13), then run:

```powershell
pip install pyserial
python tools/serial_hub_test.py --baud 115200
```

The script locates the four ports by VID/PID (`2E8A:000B`). On Windows it maps interface numbers `MI_00/02/04/06` to Ch0–Ch3, so the result does not depend on COM port ordering. Ports can also be specified manually:

```powershell
python tools/serial_hub_test.py --ports COM5 COM6 COM7 COM8
```

It sends an ASCII pattern on each channel and reads it back, printing `OK` or `FAIL`.

## Notes and Limitations

- PIO UART receive is polled from the main loop and is timing-sensitive; use it for low and medium baud rates such as 9600 / 19200 / 115200. Prefer the Ch0/Ch1 hardware UARTs above 230400.
- Only 8N1 is implemented. Hardware flow control (RTS/CTS), parity and data-bit changes are not supported.
- If USB is disconnected or the host does not read, UART receive data is eventually dropped. This is normal back-pressure behaviour for a serial link without flow control.
- The 1200 bps touch reset into BOOTSEL is not implemented; hold BOOTSEL while powering up to flash new firmware.
- To change the VID/PID, edit `USB_VID` / `USB_PID` in `usb_descriptors.c`.
