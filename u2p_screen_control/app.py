#!/usr/bin/env python3
"""
U2P screen control panel for Xiaomi AIoT boards.

Controls:
- E2 fan: on/off + speed percentage
- E1 RGB light: on/off + color + brightness
- E3 curtain: open/close + position percentage

No third-party Python dependency is required. The app uses Linux /dev/i2c-* directly.
If I2C devices are not found, it falls back to simulation mode so the UI can still be tested.
"""

from __future__ import annotations

import argparse
import json
import os
import time
from dataclasses import dataclass, asdict
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler
from pathlib import Path
from typing import Dict, Iterable, Optional, Tuple
from urllib.parse import urlparse

I2C_SLAVE = 0x0703
fcntl = None

APP_DIR = Path(__file__).resolve().parent
WEB_DIR = APP_DIR / "web"

# Hardware addresses in Linux 7-bit form. The bare-metal demos use shifted 8-bit addresses:
# E1 RGB PCA9685: 0xC0/0xC2/0xC4/0xC6 -> 0x60..0x63
# E2 fan PCA9685: 0xC8/0xCA/0xCC/0xCE -> 0x64..0x67
# E3 curtain motor: 0x38/0x3A/0x3C/0x3E -> 0x1C..0x1F
E1_RGB_ADDRS = (0x60, 0x61, 0x62, 0x63)
E2_FAN_ADDRS = (0x64, 0x65, 0x66, 0x67)
E3_CURTAIN_ADDRS = (0x1C, 0x1D, 0x1E, 0x1F)

PCA9685_MODE1 = 0x00
PCA9685_LED0_ON_L = 0x06
PCA9685_ALL_ON_L = 0xFA
PCA9685_ALL_ON_H = 0xFB
PCA9685_ALL_OFF_L = 0xFC
PCA9685_ALL_OFF_H = 0xFD

CURTAIN_POSITION_REG = 0x03
CURTAIN_STATUS_REG = 0x01
CURTAIN_DATA_REG = 0x02


def clamp(value: int, lo: int, hi: int) -> int:
    return max(lo, min(hi, int(value)))


class I2CBus:
    def __init__(self, path: Path):
        self.path = path
        self.fd = os.open(str(path), os.O_RDWR)
        self.addr: Optional[int] = None

    def close(self) -> None:
        os.close(self.fd)

    def select(self, addr: int) -> None:
        global fcntl
        if fcntl is None:
            import fcntl as _fcntl  # Linux only; imported lazily so --simulate works elsewhere.
            fcntl = _fcntl
        if self.addr != addr:
            fcntl.ioctl(self.fd, I2C_SLAVE, addr)
            self.addr = addr

    def probe(self, addr: int) -> bool:
        try:
            self.select(addr)
            # Zero-length writes work on many adapters as address probes. If unsupported,
            # try a one-byte read. Both are harmless for the boards used here.
            try:
                os.write(self.fd, b"")
            except OSError:
                os.read(self.fd, 1)
            return True
        except OSError:
            return False

    def write_byte(self, addr: int, reg: int, value: int) -> None:
        self.select(addr)
        os.write(self.fd, bytes((reg & 0xFF, value & 0xFF)))

    def write_cmd(self, addr: int, cmd: int) -> None:
        self.select(addr)
        os.write(self.fd, bytes((cmd & 0xFF,)))

    def read_byte(self, addr: int, reg: int) -> int:
        self.select(addr)
        os.write(self.fd, bytes((reg & 0xFF,)))
        return os.read(self.fd, 1)[0]


def normalize_bus_path(bus: str) -> Path:
    return Path(bus if bus.startswith("/dev/") else f"/dev/i2c-{bus}")


def available_i2c_paths(preferred_bus: Optional[str] = None) -> Iterable[Path]:
    paths = sorted(Path("/dev").glob("i2c-*"), key=lambda p: p.name)
    env_bus = preferred_bus or os.environ.get("U2P_I2C_BUS")
    if env_bus:
        forced = normalize_bus_path(env_bus)
        return [forced] + [p for p in paths if p != forced]
    return paths


@dataclass
class DeviceRef:
    name: str
    bus_path: str
    addr: int


class Hardware:
    def __init__(
        self,
        simulate: bool = False,
        preferred_bus: Optional[str] = None,
        e1_bus: Optional[str] = None,
        e1_addr: Optional[int] = None,
        e2_bus: Optional[str] = None,
        e2_addr: Optional[int] = None,
        e3_bus: Optional[str] = None,
        e3_addr: Optional[int] = None,
    ):
        self.simulate = simulate
        self.preferred_bus = preferred_bus
        self.buses: Dict[str, I2CBus] = {}
        self.e1_rgb: Optional[DeviceRef] = None
        self.e2_fan: Optional[DeviceRef] = None
        self.e3_curtain: Optional[DeviceRef] = None
        self.e3_fallback_bus_path: Optional[str] = None
        self.messages = []
        self.state = {
            "fan": {"on": False, "speed": 0},
            "light": {"on": False, "color": "#ffffff", "brightness": 80},
            "curtain": {"open": False, "position": 0},
        }

        if not simulate:
            self._add_manual_device("E1 RGB", e1_bus, e1_addr, "e1_rgb")
            self._add_manual_device("E2 fan", e2_bus, e2_addr, "e2_fan")
            self._add_manual_device("E3 curtain", e3_bus, e3_addr, "e3_curtain")
            self._detect()
        if self.simulate:
            self.messages.append("SIMULATION mode: hardware writes are logged only.")

    def _open_bus(self, path: Path) -> I2CBus:
        key = str(path)
        if key not in self.buses:
            self.buses[key] = I2CBus(path)
        return self.buses[key]

    def _add_manual_device(self, name: str, bus: Optional[str], addr: Optional[int], attr: str) -> None:
        if bus is None or addr is None:
            return
        path = normalize_bus_path(bus)
        self._open_bus(path)
        ref = DeviceRef(name=name, bus_path=str(path), addr=addr)
        setattr(self, attr, ref)
        self.messages.append(f"manual {name} on {path} addr=0x{addr:02X}")

    def _detect_one(self, bus: I2CBus, name: str, addrs: Tuple[int, ...]) -> Optional[DeviceRef]:
        for addr in addrs:
            if bus.probe(addr):
                ref = DeviceRef(name=name, bus_path=str(bus.path), addr=addr)
                self.messages.append(f"found {name} on {bus.path} addr=0x{addr:02X}")
                return ref
        return None

    def _detect_e3(self, bus: I2CBus) -> Optional[DeviceRef]:
        # E3 does not reliably ACK zero-length/direct-read probes on Linux i2c-dev.
        # The official spec says to read register 0x01(status) and 0x02(position),
        # so use a real register read for detection.
        for addr in E3_CURTAIN_ADDRS:
            try:
                status = bus.read_byte(addr, CURTAIN_STATUS_REG)
                position = bus.read_byte(addr, CURTAIN_DATA_REG)
                if status in (0, 1) and 0 <= position <= 100:
                    ref = DeviceRef(name="E3 curtain", bus_path=str(bus.path), addr=addr)
                    self.messages.append(
                        f"found E3 curtain on {bus.path} addr=0x{addr:02X} status={status} position={position}"
                    )
                    return ref
            except OSError:
                continue
        return None

    def _detect(self) -> None:
        for path in available_i2c_paths(self.preferred_bus):
            if not path.exists():
                continue
            existed = str(path) in self.buses
            try:
                bus = self.buses[str(path)] if existed else I2CBus(path)
            except OSError as exc:
                self.messages.append(f"skip {path}: {exc}")
                continue

            found_on_this_bus = False

            if self.e1_rgb is None:
                e1 = self._detect_one(bus, "E1 RGB", E1_RGB_ADDRS)
                if e1:
                    self.e1_rgb = e1
                    found_on_this_bus = True

            if self.e2_fan is None:
                e2 = self._detect_one(bus, "E2 fan", E2_FAN_ADDRS)
                if e2:
                    self.e2_fan = e2
                    found_on_this_bus = True

            if self.e3_curtain is None:
                e3 = self._detect_e3(bus)
                if e3:
                    self.e3_curtain = e3
                    found_on_this_bus = True

            if found_on_this_bus:
                self.buses[str(path)] = bus
            elif not existed:
                bus.close()

            if self.e1_rgb and self.e2_fan and self.e3_curtain:
                break

        if not self.buses:
            self.simulate = True
            self.messages.append("no E1/E2/E3 I2C devices found")
        else:
            if self.e3_curtain is None:
                fallback_ref = self.e1_rgb or self.e2_fan
                if fallback_ref:
                    self.e3_fallback_bus_path = fallback_ref.bus_path
                    self.messages.append(
                        f"E3 not detected; will try blind writes on {self.e3_fallback_bus_path} addr=0x1C..0x1F"
                    )
            self._init_devices()

    def _bus_for(self, ref: DeviceRef) -> I2CBus:
        bus = self.buses.get(ref.bus_path)
        if bus is None:
            raise RuntimeError(f"I2C bus for {ref.name} is not open: {ref.bus_path}")
        return bus

    def _init_pca9685(self, ref: Optional[DeviceRef]) -> None:
        if not ref:
            return
        try:
            bus = self._bus_for(ref)
            bus.write_byte(ref.addr, PCA9685_MODE1, 0x00)
            bus.write_byte(ref.addr, PCA9685_ALL_ON_L, 0x00)
            bus.write_byte(ref.addr, PCA9685_ALL_ON_H, 0x00)
            bus.write_byte(ref.addr, PCA9685_ALL_OFF_L, 0x00)
            bus.write_byte(ref.addr, PCA9685_ALL_OFF_H, 0x10)
            time.sleep(0.02)
        except OSError as exc:
            self.messages.append(f"init {ref.name} failed: {exc}")

    def _init_devices(self) -> None:
        self._init_pca9685(self.e1_rgb)
        self._init_pca9685(self.e2_fan)

    def _set_pwm(self, ref: DeviceRef, channel: int, duty_0_4095: int) -> None:
        if self.simulate:
            self.messages.append(f"SIM pwm {ref.name if ref else '?'} ch={channel} duty={duty_0_4095}")
            return
        duty = clamp(duty_0_4095, 0, 4095)
        on = 0
        off = duty
        base = PCA9685_LED0_ON_L + 4 * channel
        bus = self._bus_for(ref)
        bus.write_byte(ref.addr, base + 0, on & 0xFF)
        bus.write_byte(ref.addr, base + 1, (on >> 8) & 0xFF)
        bus.write_byte(ref.addr, base + 2, off & 0xFF)
        bus.write_byte(ref.addr, base + 3, (off >> 8) & 0xFF)

    def _require_or_sim(self, ref: Optional[DeviceRef], label: str) -> Optional[DeviceRef]:
        if ref is None and not self.simulate:
            raise RuntimeError(f"{label} not detected on I2C")
        return ref or DeviceRef(label, "sim", 0)

    def set_fan(self, on: bool, speed: int) -> Dict:
        speed = clamp(speed, 0, 100)
        self.state["fan"] = {"on": bool(on), "speed": speed if on else 0}
        ref = self._require_or_sim(self.e2_fan, "E2 fan")
        duty = int(4095 * (speed if on else 0) / 100)
        self._set_pwm(ref, 0, duty)
        return self.state["fan"]

    def set_light(self, on: bool, color: str, brightness: int) -> Dict:
        brightness = clamp(brightness, 0, 100)
        if not isinstance(color, str) or len(color) != 7 or not color.startswith("#"):
            color = "#ffffff"
        try:
            red = int(color[1:3], 16)
            green = int(color[3:5], 16)
            blue = int(color[5:7], 16)
        except ValueError:
            red, green, blue = 255, 255, 255
            color = "#ffffff"

        self.state["light"] = {"on": bool(on), "color": color, "brightness": brightness}
        if not on:
            red = green = blue = 0
        else:
            red = int(red * brightness / 100)
            green = int(green * brightness / 100)
            blue = int(blue * brightness / 100)

        ref = self._require_or_sim(self.e1_rgb, "E1 RGB")
        # Same channel mapping as e1_rgb_control(): channel 1=red, 0=green, 2=blue.
        self._set_pwm(ref, 1, red * 16)
        self._set_pwm(ref, 0, green * 16)
        self._set_pwm(ref, 2, blue * 16)
        return self.state["light"]

    def set_curtain(self, open_: bool, position: int) -> Dict:
        position = clamp(position, 0, 100)
        if not open_:
            position = 0
        self.state["curtain"] = {"open": bool(open_), "position": position}
        if self.simulate:
            self.messages.append(f"SIM curtain position={position}")
        elif self.e3_curtain:
            bus = self._bus_for(self.e3_curtain)
            try:
                status = bus.read_byte(self.e3_curtain.addr, CURTAIN_STATUS_REG)
                if status != 0:
                    self.messages.append(f"E3 busy status={status}, still writing requested position={position}")
            except OSError as exc:
                self.messages.append(f"E3 status read failed before write: {exc}")
            bus.write_byte(self.e3_curtain.addr, CURTAIN_POSITION_REG, position)
        elif self.e3_fallback_bus_path:
            bus = self.buses.get(self.e3_fallback_bus_path)
            if bus is None:
                raise RuntimeError(f"E3 fallback bus is not open: {self.e3_fallback_bus_path}")
            last_error = None
            for addr in E3_CURTAIN_ADDRS:
                try:
                    try:
                        status = bus.read_byte(addr, CURTAIN_STATUS_REG)
                        if status != 0:
                            self.messages.append(f"E3 addr=0x{addr:02X} busy status={status}, trying write anyway")
                    except OSError:
                        pass
                    bus.write_byte(addr, CURTAIN_POSITION_REG, position)
                    self.e3_curtain = DeviceRef("E3 curtain", self.e3_fallback_bus_path, addr)
                    self.messages.append(f"E3 blind write succeeded on {self.e3_fallback_bus_path} addr=0x{addr:02X}")
                    break
                except OSError as exc:
                    last_error = exc
            else:
                raise RuntimeError(f"E3 curtain not detected on I2C; blind writes failed: {last_error}")
        else:
            raise RuntimeError("E3 curtain not detected on I2C")
        return self.state["curtain"]

    def status(self) -> Dict:
        devices = {
            "e1_rgb": asdict(self.e1_rgb) if self.e1_rgb else None,
            "e2_fan": asdict(self.e2_fan) if self.e2_fan else None,
            "e3_curtain": asdict(self.e3_curtain) if self.e3_curtain else None,
        }
        return {
            "simulate": self.simulate,
            "devices": devices,
            "state": self.state,
            "messages": self.messages[-20:],
        }


hardware: Hardware


class Handler(BaseHTTPRequestHandler):
    server_version = "U2PScreenControl/1.0"

    def _send_json(self, data: Dict, code: int = 200) -> None:
        body = json.dumps(data, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _send_file(self, path: Path) -> None:
        if not path.exists() or not path.is_file():
            self.send_error(404)
            return
        body = path.read_bytes()
        ctype = "text/plain"
        if path.suffix == ".html":
            ctype = "text/html; charset=utf-8"
        elif path.suffix == ".css":
            ctype = "text/css; charset=utf-8"
        elif path.suffix == ".js":
            ctype = "application/javascript; charset=utf-8"
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _read_json(self) -> Dict:
        length = int(self.headers.get("Content-Length", "0"))
        raw = self.rfile.read(length) if length else b"{}"
        return json.loads(raw.decode("utf-8") or "{}")

    def do_GET(self) -> None:
        parsed = urlparse(self.path)
        if parsed.path == "/api/status":
            self._send_json(hardware.status())
            return
        rel = "index.html" if parsed.path == "/" else parsed.path.lstrip("/")
        self._send_file(WEB_DIR / rel)

    def do_POST(self) -> None:
        try:
            payload = self._read_json()
            if self.path == "/api/fan":
                result = hardware.set_fan(bool(payload.get("on")), int(payload.get("speed", 0)))
            elif self.path == "/api/light":
                result = hardware.set_light(bool(payload.get("on")), str(payload.get("color", "#ffffff")), int(payload.get("brightness", 80)))
            elif self.path == "/api/curtain":
                result = hardware.set_curtain(bool(payload.get("open")), int(payload.get("position", 0)))
            else:
                self._send_json({"ok": False, "error": "unknown endpoint"}, 404)
                return
            self._send_json({"ok": True, "result": result, "status": hardware.status()})
        except Exception as exc:
            self._send_json({"ok": False, "error": str(exc), "status": hardware.status()}, 500)

    def log_message(self, fmt: str, *args) -> None:
        print("[%s] %s" % (self.log_date_time_string(), fmt % args))


def main() -> None:
    global hardware
    parser = argparse.ArgumentParser(description="U2P screen control panel")
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--bus", help="preferred I2C bus number or /dev/i2c-* path")
    parser.add_argument("--simulate", action="store_true", help="do not touch I2C hardware")
    parser.add_argument("--e1-bus", help="manually set E1 bus, e.g. 1 or /dev/i2c-1")
    parser.add_argument("--e1-addr", type=lambda x: int(x, 0), help="manually set E1 7-bit address, e.g. 0x60")
    parser.add_argument("--e2-bus", help="manually set E2 bus, e.g. 1 or /dev/i2c-1")
    parser.add_argument("--e2-addr", type=lambda x: int(x, 0), help="manually set E2 7-bit address, e.g. 0x64")
    parser.add_argument("--e3-bus", help="manually set E3 bus, e.g. 1 or /dev/i2c-1")
    parser.add_argument("--e3-addr", type=lambda x: int(x, 0), help="manually set E3 7-bit address, e.g. 0x1C")
    args = parser.parse_args()

    hardware = Hardware(
        simulate=args.simulate,
        preferred_bus=args.bus,
        e1_bus=args.e1_bus,
        e1_addr=args.e1_addr,
        e2_bus=args.e2_bus,
        e2_addr=args.e2_addr,
        e3_bus=args.e3_bus,
        e3_addr=args.e3_addr,
    )
    print(json.dumps(hardware.status(), indent=2, ensure_ascii=False))
    print(f"Open http://127.0.0.1:{args.port}/ on the U2P screen browser")

    server = ThreadingHTTPServer((args.host, args.port), Handler)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nbye")


if __name__ == "__main__":
    main()
