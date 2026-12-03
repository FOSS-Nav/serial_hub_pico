#!/usr/bin/env python3
"""Loopback test for the Pico 4-channel Serial Hub.

Wire each channel's TX to its RX:
    Ch0: GP0  - GP1
    Ch1: GP4  - GP5
    Ch2: GP8  - GP9
    Ch3: GP12 - GP13

Usage:
    python tools/serial_hub_test.py --baud 115200
    python tools/serial_hub_test.py --ports COM5 COM6 COM7 COM8
"""

import argparse
import sys

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    sys.exit("pyserial is required: pip install pyserial")


USB_VID = 0x2E8A  # Raspberry Pi
USB_PID = 0x000B  # Serial Hub

CHANNEL_LABELS = (
    "Ch0 (UART0)",
    "Ch1 (UART1)",
    "Ch2 (PIO UART0)",
    "Ch3 (PIO UART1)",
)


def windows_channel_ports():
    """Map channel -> COM port using the USB interface number (MI_xx).

    Each CDC function occupies two interfaces (control + data), so the
    composite child hardware ID is MI_00, MI_02, MI_04 and MI_06 for
    channels 0..3.  Reading the PortName registry value gives a stable
    mapping that does not depend on COM port ordering or on the display
    name assigned by usbser.sys.
    """
    if sys.platform != "win32":
        return {}

    try:
        import winreg
    except ImportError:
        return {}

    base = r"SYSTEM\CurrentControlSet\Enum\USB"
    prefix = f"VID_{USB_VID:04X}&PID_{USB_PID:04X}&MI_"
    result = {}

    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, base) as usb_key:
            index = 0
            while True:
                try:
                    name = winreg.EnumKey(usb_key, index)
                except OSError:
                    break
                index += 1

                if not name.upper().startswith(prefix):
                    continue

                try:
                    mi = int(name.rsplit("_", 1)[1], 16)
                except (IndexError, ValueError):
                    continue

                channel = mi // 2
                try:
                    mi_key = winreg.OpenKey(usb_key, name)
                except OSError:
                    continue

                with mi_key:
                    inst_index = 0
                    while True:
                        try:
                            inst = winreg.EnumKey(mi_key, inst_index)
                        except OSError:
                            break
                        inst_index += 1

                        try:
                            with winreg.OpenKey(
                                mi_key, inst + r"\Device Parameters"
                            ) as params:
                                port, _ = winreg.QueryValueEx(params, "PortName")
                        except OSError:
                            continue

                        result.setdefault(channel, str(port))
    except OSError:
        return {}

    return result


def find_hub_ports():
    """Return a list of (channel or None, port name), ordered by channel."""
    by_channel = windows_channel_ports()
    if by_channel:
        return [(channel, by_channel[channel]) for channel in sorted(by_channel)]

    ports = []
    for info in list_ports.comports():
        if info.vid == USB_VID and info.pid == USB_PID:
            ports.append(info.device)
            continue

        text = " ".join(
            part for part in (info.description, getattr(info, "product", None)) if part
        )
        if "Serial Hub" in text or "Pico 4-Channel" in text:
            ports.append(info.device)

    # COM ordering is not guaranteed; sort so repeated runs are stable.
    ports.sort(key=lambda name: (len(name), name))
    return [(None, port) for port in ports]


def test_port(label, port, baud):
    payload = bytes(range(0x20, 0x7F)) + b"\r\n"
    prefix = f"{label} {port}" if label else port
    try:
        with serial.Serial(port, baud, timeout=1.0) as ser:
            ser.reset_input_buffer()
            ser.write(payload)
            ser.flush()
            received = ser.read(len(payload))
    except serial.SerialException as exc:
        print(f"{prefix}: ERROR {exc}")
        return False

    if received == payload:
        print(f"{prefix}: OK ({len(received)} bytes)")
        return True

    print(f"{prefix}: FAIL (sent {len(payload)}, received {len(received)})")
    return False


def main():
    parser = argparse.ArgumentParser(description="Pico Serial Hub loopback test")
    parser.add_argument("--ports", nargs="+", help="serial ports to test")
    parser.add_argument("--baud", type=int, default=115200, help="baud rate (default: 115200)")
    args = parser.parse_args()

    if args.ports:
        found = [(None, port) for port in args.ports]
    else:
        found = find_hub_ports()

    if not found:
        sys.exit(
            "No Serial Hub ports found. Pass --ports COMx COMy ... or check the USB connection."
        )

    print(f"Testing {len(found)} port(s) at {args.baud} baud")
    results = [
        test_port(CHANNEL_LABELS[channel] if channel is not None else None, port, args.baud)
        for channel, port in found
    ]
    sys.exit(0 if all(results) else 1)


if __name__ == "__main__":
    main()
