#!/usr/bin/env python3
"""Realtime YOLOv5n COCO detection on U2P with OpenCV rendering."""

from __future__ import annotations

import argparse
import threading
import os
import subprocess
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import cv2
import numpy as np
from ultralytics import YOLO


COCO_NAMES = {
    0: "person",
    1: "bicycle",
    2: "car",
    3: "motorcycle",
    4: "airplane",
    5: "bus",
    6: "train",
    7: "truck",
    8: "boat",
    9: "traffic light",
    10: "fire hydrant",
    11: "stop sign",
    12: "parking meter",
    13: "bench",
    14: "bird",
    15: "cat",
    16: "dog",
    17: "horse",
    18: "sheep",
    19: "cow",
    20: "elephant",
    21: "bear",
    22: "zebra",
    23: "giraffe",
    24: "backpack",
    25: "umbrella",
    26: "handbag",
    27: "tie",
    28: "suitcase",
    29: "frisbee",
    30: "skis",
    31: "snowboard",
    32: "sports ball",
    33: "kite",
    34: "baseball bat",
    35: "baseball glove",
    36: "skateboard",
    37: "surfboard",
    38: "tennis racket",
    39: "bottle",
    40: "wine glass",
    41: "cup",
    42: "fork",
    43: "knife",
    44: "spoon",
    45: "bowl",
    46: "banana",
    47: "apple",
    48: "sandwich",
    49: "orange",
    50: "broccoli",
    51: "carrot",
    52: "hot dog",
    53: "pizza",
    54: "donut",
    55: "cake",
    56: "chair",
    57: "couch",
    58: "potted plant",
    59: "bed",
    60: "dining table",
    61: "toilet",
    62: "tv",
    63: "laptop",
    64: "mouse",
    65: "remote",
    66: "keyboard",
    67: "cell phone",
    68: "microwave",
    69: "oven",
    70: "toaster",
    71: "sink",
    72: "refrigerator",
    73: "book",
    74: "clock",
    75: "vase",
    76: "scissors",
    77: "teddy bear",
    78: "hair drier",
    79: "toothbrush",
}


def parse_source(value: str) -> int | str:
    if value.isdigit():
        return int(value)
    return value


def open_capture(source: int | str, width: int, height: int) -> cv2.VideoCapture:
    cap = cv2.VideoCapture(source)
    if not cap.isOpened():
        raise RuntimeError(
            f"Cannot open video source: {source}. "
            "For S4 on U2P, check that /dev/video8 exists and no other demo is using it."
        )

    codec = cv2.VideoWriter_fourcc("M", "J", "P", "G")
    cap.set(cv2.CAP_PROP_FOURCC, codec)
    cap.set(cv2.CAP_PROP_FRAME_WIDTH, width)
    cap.set(cv2.CAP_PROP_FRAME_HEIGHT, height)
    cap.set(cv2.CAP_PROP_FPS, 30)
    cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
    return cap


def bgr_to_nv12(image: np.ndarray) -> np.ndarray:
    height, width = image.shape[:2]
    area = height * width
    yuv420p = cv2.cvtColor(image, cv2.COLOR_BGR2YUV_I420).reshape((area * 3 // 2,))
    y = yuv420p[:area]
    uv_planar = yuv420p[area:].reshape((2, area // 4))
    uv_packed = uv_planar.transpose((1, 0)).reshape((area // 2,))

    nv12 = np.empty_like(yuv420p)
    nv12[:area] = y
    nv12[area:] = uv_packed
    return nv12


def get_display_res() -> tuple[int, int]:
    edid_tool = "/usr/bin/8618_get_edid"
    if not os.path.exists(edid_tool):
        return 1920, 1080

    try:
        result = subprocess.check_output([edid_tool], timeout=2)
        res = result.split(b",")
        height = max(min(int(res[0]), 1080), 0)
        width = max(min(int(res[1]), 1920), 0)
        if width and height:
            return width, height
    except Exception:
        pass
    return 1920, 1080


def draw_detections(frame, result, names: dict[int, str], conf_threshold: float) -> int:
    count = 0
    boxes = result.boxes
    if boxes is None:
        return count

    for box in boxes:
        conf = float(box.conf[0])
        if conf < conf_threshold:
            continue

        cls_id = int(box.cls[0])
        x1, y1, x2, y2 = [int(v) for v in box.xyxy[0].tolist()]
        label = f"{names.get(cls_id, str(cls_id))} {conf:.2f}"

        cv2.rectangle(frame, (x1, y1), (x2, y2), (0, 220, 90), 2)
        label_size, baseline = cv2.getTextSize(label, cv2.FONT_HERSHEY_SIMPLEX, 0.5, 1)
        label_y = max(y1, label_size[1] + 8)
        cv2.rectangle(
            frame,
            (x1, label_y - label_size[1] - baseline - 4),
            (x1 + label_size[0] + 6, label_y + baseline - 2),
            (0, 220, 90),
            -1,
        )
        cv2.putText(
            frame,
            label,
            (x1 + 3, label_y - 4),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.5,
            (0, 0, 0),
            1,
            cv2.LINE_AA,
        )
        count += 1
    return count


def draw_status(frame, fps: float, detection_count: int) -> None:
    text = f"FPS: {fps:5.1f}  OBJ: {detection_count}"
    cv2.rectangle(frame, (6, 6), (190, 34), (0, 0, 0), -1)
    cv2.putText(
        frame,
        text,
        (12, 27),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.62,
        (255, 255, 255),
        2,
        cv2.LINE_AA,
    )


class FrameOutput:
    def show(self, frame: np.ndarray) -> bool:
        raise NotImplementedError

    def close(self) -> None:
        return


class HeadlessOutput(FrameOutput):
    def show(self, frame: np.ndarray) -> bool:
        return True


class WindowOutput(FrameOutput):
    def __init__(self, title: str, display_fps: float) -> None:
        if sys.platform == "linux" and not os.environ.get("DISPLAY"):
            raise RuntimeError(
                "No DISPLAY is available for OpenCV window output. "
                "Run on the U2P HDMI desktop terminal, export DISPLAY=:0, "
                "use --output hdmi, or add --headless when running from SSH."
            )
        self.title = title
        self.frame_period = 1.0 / display_fps if display_fps > 0 else 0.0
        self.last_display = 0.0

    def show(self, frame: np.ndarray) -> bool:
        now = time.perf_counter()
        if now - self.last_display >= self.frame_period:
            cv2.imshow(self.title, frame)
            self.last_display = now
        return cv2.waitKey(1) & 0xFF not in (ord("q"), 27)

    def close(self) -> None:
        cv2.destroyAllWindows()


class HdmiOutput(FrameOutput):
    def __init__(self) -> None:
        try:
            from hobot_vio import libsrcampy as srcampy
        except ImportError as exc:
            raise RuntimeError(
                "HDMI output requires hobot_vio.libsrcampy on U2P. "
                "Use --output window on a desktop session or --headless over SSH."
            ) from exc

        self.width, self.height = get_display_res()
        self.display = srcampy.Display()
        self.display.display(0, self.width, self.height)
        print(f"HDMI display output: {self.width}x{self.height}", flush=True)

    def show(self, frame: np.ndarray) -> bool:
        if frame.shape[1] != self.width or frame.shape[0] != self.height:
            frame = cv2.resize(frame, (self.width, self.height), interpolation=cv2.INTER_AREA)
        nv12 = bgr_to_nv12(frame)
        self.display.set_img(nv12.tobytes())
        return True


class MjpegStreamer:
    def __init__(self, host: str, port: int, width: int, quality: int) -> None:
        self.host = host
        self.port = port
        self.width = width
        self.quality = quality
        self.condition = threading.Condition()
        self.jpeg: bytes | None = None
        self.running = True

        streamer = self

        class Handler(BaseHTTPRequestHandler):
            def do_GET(self) -> None:
                if self.path in ("/", "/index.html"):
                    self.send_response(200)
                    self.send_header("Content-Type", "text/html; charset=utf-8")
                    self.end_headers()
                    html = (
                        "<!doctype html><html><head><meta charset='utf-8'>"
                        "<title>U2P YOLOv5n</title>"
                        "<style>body{margin:0;background:#111;color:#eee;"
                        "font-family:Arial,sans-serif}header{padding:10px 14px;"
                        "background:#1b1b1b}img{display:block;max-width:100vw;"
                        "max-height:calc(100vh - 42px);margin:auto}</style>"
                        "</head><body><header>U2P YOLOv5n COCO Stream</header>"
                        "<img src='/stream.mjpg'></body></html>"
                    )
                    self.wfile.write(html.encode("utf-8"))
                    return

                if self.path != "/stream.mjpg":
                    self.send_error(404)
                    return

                self.send_response(200)
                self.send_header("Age", "0")
                self.send_header("Cache-Control", "no-cache, private")
                self.send_header("Pragma", "no-cache")
                self.send_header("Content-Type", "multipart/x-mixed-replace; boundary=frame")
                self.end_headers()

                last_frame = None
                while streamer.running:
                    with streamer.condition:
                        streamer.condition.wait_for(
                            lambda: streamer.jpeg is not None and streamer.jpeg is not last_frame,
                            timeout=2.0,
                        )
                        frame = streamer.jpeg
                    if frame is None:
                        continue
                    last_frame = frame
                    try:
                        self.wfile.write(b"--frame\r\n")
                        self.wfile.write(b"Content-Type: image/jpeg\r\n")
                        self.wfile.write(f"Content-Length: {len(frame)}\r\n\r\n".encode("ascii"))
                        self.wfile.write(frame)
                        self.wfile.write(b"\r\n")
                    except (BrokenPipeError, ConnectionResetError):
                        break

            def log_message(self, format: str, *args) -> None:
                return

        self.server = ThreadingHTTPServer((host, port), Handler)
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
        print(f"MJPEG stream: http://{host}:{port}/", flush=True)

    def update(self, frame: np.ndarray) -> None:
        if self.width > 0 and frame.shape[1] != self.width:
            height = max(1, int(frame.shape[0] * self.width / frame.shape[1]))
            frame = cv2.resize(frame, (self.width, height), interpolation=cv2.INTER_AREA)
        ok, encoded = cv2.imencode(".jpg", frame, [int(cv2.IMWRITE_JPEG_QUALITY), self.quality])
        if not ok:
            return
        with self.condition:
            self.jpeg = encoded.tobytes()
            self.condition.notify_all()

    def close(self) -> None:
        self.running = False
        with self.condition:
            self.condition.notify_all()
        self.server.shutdown()
        self.server.server_close()


def create_output(args: argparse.Namespace) -> FrameOutput:
    if args.headless or args.output == "none":
        return HeadlessOutput()
    if args.output == "window":
        return WindowOutput(args.window_title, args.display_fps)
    if args.output == "hdmi":
        return HdmiOutput()
    if sys.platform == "linux":
        try:
            return HdmiOutput()
        except RuntimeError as exc:
            if os.environ.get("DISPLAY"):
                print(f"HDMI output unavailable, falling back to OpenCV window: {exc}", flush=True)
                return WindowOutput(args.window_title, args.display_fps)
            raise
    return WindowOutput(args.window_title, args.display_fps)


def ensure_runtime_args(args: argparse.Namespace) -> None:
    if args.headless:
        return
    if args.output == "window" and sys.platform == "linux" and not os.environ.get("DISPLAY"):
        raise RuntimeError("OpenCV window output needs DISPLAY. Use --output hdmi or --headless.")


def run(args: argparse.Namespace) -> None:
    ensure_runtime_args(args)

    model_path = Path(args.model)
    model = YOLO(str(model_path) if model_path.exists() else args.model)
    names = getattr(model, "names", None) or COCO_NAMES

    source = parse_source(args.source)
    cap = open_capture(source, args.width, args.height)
    fps = 0.0
    output = create_output(args)
    streamer = None
    if args.stream_port > 0:
        streamer = MjpegStreamer(args.stream_host, args.stream_port, args.stream_width, args.stream_quality)

    try:
        while True:
            start = time.perf_counter()
            ok, frame = cap.read()
            if not ok:
                raise RuntimeError("Failed to read frame from video source")

            result = model.predict(
                frame,
                imgsz=args.imgsz,
                conf=args.conf,
                verbose=False,
                device=args.device,
            )[0]
            detection_count = draw_detections(frame, result, names, args.conf)

            elapsed = time.perf_counter() - start
            instant_fps = 1.0 / elapsed if elapsed > 0 else 0.0
            fps = instant_fps if fps == 0.0 else fps * 0.85 + instant_fps * 0.15
            draw_status(frame, fps, detection_count)

            if streamer is not None:
                streamer.update(frame)

            if args.headless:
                print(f"fps={fps:.1f}, objects={detection_count}", flush=True)
                continue

            if not output.show(frame):
                break
    finally:
        cap.release()
        if streamer is not None:
            streamer.close()
        output.close()


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Run YOLOv5n COCO realtime detection on U2P/S4 camera."
    )
    parser.add_argument("--model", default="yolov5n.pt", help="Model path or Ultralytics name.")
    parser.add_argument("--source", default="8", help="Camera index, /dev/videoX, image, or stream URL.")
    parser.add_argument("--width", type=int, default=320, help="Requested camera width.")
    parser.add_argument("--height", type=int, default=240, help="Requested camera height.")
    parser.add_argument("--imgsz", type=int, default=320, help="YOLO inference image size.")
    parser.add_argument("--conf", type=float, default=0.25, help="Confidence threshold.")
    parser.add_argument("--device", default=None, help="Ultralytics device, for example cpu or 0.")
    parser.add_argument("--display-fps", type=float, default=30.0, help="Maximum OpenCV display FPS.")
    parser.add_argument("--stream-port", type=int, default=0, help="Enable MJPEG stream on this TCP port.")
    parser.add_argument("--stream-host", default="0.0.0.0", help="MJPEG stream bind address.")
    parser.add_argument("--stream-width", type=int, default=640, help="MJPEG stream output width, 0 keeps frame size.")
    parser.add_argument("--stream-quality", type=int, default=75, help="MJPEG JPEG quality, 1-100.")
    parser.add_argument(
        "--output",
        choices=("auto", "hdmi", "window", "none"),
        default="auto",
        help="Frame output backend. auto prefers U2P HDMI libsrcampy on Linux.",
    )
    parser.add_argument("--headless", action="store_true", help="Print FPS only, do not open OpenCV window.")
    parser.add_argument("--window-title", default="U2P YOLOv5n COCO", help="OpenCV window title.")
    return parser


def main() -> None:
    args = build_parser().parse_args()
    run(args)


if __name__ == "__main__":
    main()
