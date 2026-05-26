#!/usr/bin/env python3
"""Scan U2P Linux I2C buses for Xiaomi E1/E2/E3 board addresses.

Default mode scans known Xiaomi board addresses. Use --all to scan every normal
7-bit address. Use --deep to try read-style probes as well as quick write.
"""

from __future__ import annotations

import argparse
import fcntl
import os
from pathlib import Path
from typing import Iterable

I2C_SLAVE = 0x0703
TARGETS = {
    "E3 curtain": range(0x1C, 0x20),
    "E1 RGB": range(0x60, 0x64),
    "E2 fan": range(0x64, 0x68),
}
KNOWN_ADDRS = tuple(sorted({addr for addrs in TARGETS.values() for addr in addrs}))
ALL_ADDRS = tuple(range(0x03, 0x78))


def set_addr(fd: int, addr: int) -> None:
    fcntl.ioctl(fd, I2C_SLAVE, addr)


def probe_quick_write(fd: int, addr: int) -> bool:
    try:
        set_addr(fd, addr)
        os.write(fd, b"")
        return True
    except OSError:
        return False


def probe_read_byte(fd: int, addr: int) -> bool:
    try:
        set_addr(fd, addr)
        os.read(fd, 1)
        return True
    except OSError:
        return False


def probe_reg_read(fd: int, addr: int, reg: int = 0x00) -> bool:
    try:
        set_addr(fd, addr)
        os.write(fd, bytes((reg & 0xFF,)))
        os.read(fd, 1)
        return True
    except OSError:
        return False


def board_hint(addr: int) -> str:
    names = [name for name, addrs in TARGETS.items() if addr in addrs]
    return ", ".join(names) if names else "unknown"


def scan_bus(fd: int, addrs: Iterable[int], deep: bool) -> list[tuple[int, list[str]]]:
    found = []
    for addr in addrs:
        methods = []
        if probe_quick_write(fd, addr):
            methods.append("quick-write")
        if deep:
            if probe_read_byte(fd, addr):
                methods.append("read-byte")
            if probe_reg_read(fd, addr, 0x00):
                methods.append("reg0-read")
        if methods:
            found.append((addr, methods))
    return found


def main() -> None:
    parser = argparse.ArgumentParser(description="Scan Linux I2C buses for Xiaomi boards")
    parser.add_argument("--all", action="store_true", help="scan all normal 7-bit I2C addresses 0x03..0x77")
    parser.add_argument("--deep", action="store_true", help="also try read-byte and register-0 read probes")
    parser.add_argument("--bus", help="scan only one bus, e.g. 1 or /dev/i2c-1")
    args = parser.parse_args()

    if args.bus:
        bus_path = args.bus if args.bus.startswith("/dev/") else f"/dev/i2c-{args.bus}"
        paths = [Path(bus_path)]
    else:
        paths = sorted(Path("/dev").glob("i2c-*"), key=lambda p: p.name)

    if not paths:
        print("No /dev/i2c-* device found. Check kernel I2C driver/device tree.")
        return

    addrs = ALL_ADDRS if args.all else KNOWN_ADDRS
    print("scan mode:", "all-addresses" if args.all else "known-addresses", "+ deep" if args.deep else "+ quick-write-only")
    print("known addresses: E3=0x1C..0x1F, E1=0x60..0x63, E2=0x64..0x67")

    for path in paths:
        print(f"\n{path}:")
        if not path.exists():
            print("  bus node does not exist")
            continue
        try:
            fd = os.open(str(path), os.O_RDWR)
        except OSError as exc:
            print(f"  open failed: {exc}")
            continue
        try:
            found = scan_bus(fd, addrs, args.deep)
            if not found:
                print("  no address responded")
            for addr, methods in found:
                print(f"  0x{addr:02X}  {board_hint(addr):12s}  methods={','.join(methods)}")
        finally:
            os.close(fd)


if __name__ == "__main__":
    main()
