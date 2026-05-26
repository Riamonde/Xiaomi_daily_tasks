#!/usr/bin/env python3
"""Direct low-level E3 curtain test for Linux i2c-dev.

Usage on U2P:
  python3 tools/e3_direct_test.py --bus 5
  python3 tools/e3_direct_test.py --bus 5 --addr 0x1c --pos 60
"""

from __future__ import annotations

import argparse
import errno
import fcntl
import os
import time
from pathlib import Path

I2C_SLAVE = 0x0703
E3_ADDRS_7BIT = (0x1C, 0x1D, 0x1E, 0x1F)
REG_STATUS = 0x01
REG_DATA = 0x02
REG_CONTROL = 0x03


def bus_path(bus: str) -> Path:
    return Path(bus if bus.startswith("/dev/") else f"/dev/i2c-{bus}")


def select(fd: int, addr: int) -> None:
    fcntl.ioctl(fd, I2C_SLAVE, addr)


def errstr(exc: OSError) -> str:
    name = errno.errorcode.get(exc.errno, "ERR")
    return f"{name}({exc.errno}): {exc.strerror}"


def read_reg(fd: int, addr: int, reg: int) -> int:
    select(fd, addr)
    os.write(fd, bytes([reg & 0xFF]))
    data = os.read(fd, 1)
    if len(data) != 1:
        raise OSError(errno.EIO, f"short read: {len(data)}")
    return data[0]


def write_reg(fd: int, addr: int, reg: int, value: int) -> None:
    select(fd, addr)
    os.write(fd, bytes([reg & 0xFF, value & 0xFF]))


def test_addr(fd: int, addr: int, pos: int | None) -> bool:
    ok = False
    print(f"\naddr 7-bit=0x{addr:02X}  spec 8-bit=0x{addr << 1:02X}")

    for reg, label in [(REG_STATUS, "status"), (REG_DATA, "position")]:
        try:
            value = read_reg(fd, addr, reg)
            print(f"  read {label:8s} reg 0x{reg:02X}: {value}")
            ok = True
        except OSError as exc:
            print(f"  read {label:8s} reg 0x{reg:02X}: FAIL {errstr(exc)}")

    if pos is not None:
        try:
            print(f"  write control reg 0x03 = {pos}")
            write_reg(fd, addr, REG_CONTROL, pos)
            time.sleep(0.2)
            ok = True
            try:
                status = read_reg(fd, addr, REG_STATUS)
                data = read_reg(fd, addr, REG_DATA)
                print(f"  after write: status={status}, position={data}")
            except OSError as exc:
                print(f"  after write readback: FAIL {errstr(exc)}")
        except OSError as exc:
            print(f"  write control reg 0x03: FAIL {errstr(exc)}")

    return ok


def main() -> None:
    parser = argparse.ArgumentParser(description="Direct E3 I2C test")
    parser.add_argument("--bus", default="5", help="I2C bus number/path, default: 5")
    parser.add_argument("--addr", type=lambda x: int(x, 0), help="single 7-bit address, e.g. 0x1c")
    parser.add_argument("--pos", type=int, default=60, help="position to write, 0..100; use --no-write to skip")
    parser.add_argument("--no-write", action="store_true", help="only read status/data")
    args = parser.parse_args()

    path = bus_path(args.bus)
    print(f"E3 direct test on {path}")
    print("Expected E3 7-bit addresses: 0x1C..0x1F, from spec 8-bit 0x38..0x3E")
    fd = os.open(str(path), os.O_RDWR)
    try:
        addrs = (args.addr,) if args.addr is not None else E3_ADDRS_7BIT
        any_ok = False
        for addr in addrs:
            any_ok = test_addr(fd, addr, None if args.no_write else max(0, min(100, args.pos))) or any_ok
        if not any_ok:
            print("\nRESULT: no E3 address ACKed normal register access on this bus.")
            print("This points to hardware connection/power/address, not the web UI protocol.")
        else:
            print("\nRESULT: at least one E3 transaction succeeded.")
    finally:
        os.close(fd)


if __name__ == "__main__":
    main()
