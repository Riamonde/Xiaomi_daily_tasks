#!/usr/bin/env python3
"""U2P S3 keyword-listening control server.

The browser is only a control panel. S3 recording and E4 playback happen on U2P
through the official tinycap/tinyplay commands.
"""

from __future__ import annotations

import argparse
import base64
import json
import mimetypes
import os
import shutil
import subprocess
import threading
import time
import urllib.parse
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


BASE_DIR = Path(__file__).resolve().parent
ROOT = BASE_DIR / "web"
RECORDINGS_DIR = BASE_DIR / "recordings"
WAKE_CHUNKS_DIR = RECORDINGS_DIR / "wake_chunks"
LATEST_WAV = RECORDINGS_DIR / "latest.wav"
WAKE_WORD = "你好小爱"
TENCENT_ASR_REGION = os.environ.get("TENCENT_ASR_REGION", "ap-guangzhou")
MAX_WAKE_CHUNKS = 30


def normalize_text(text: str) -> str:
    for ch in "，。！？,.!? \t\r\n":
        text = text.replace(ch, "")
    return text.lower()


def asr_transcribe(path: Path) -> str:
    """Transcribe a short WAV with Tencent Cloud SentenceRecognition.

    Set TENCENTCLOUD_SECRET_ID and TENCENTCLOUD_SECRET_KEY before starting the
    service. If credentials are not configured, return empty text so debug wake
    and manual recording still work.
    """

    secret_id = os.environ.get("TENCENTCLOUD_SECRET_ID")
    secret_key = os.environ.get("TENCENTCLOUD_SECRET_KEY")
    if not secret_id or not secret_key:
        return ""

    try:
        from tencentcloud.asr.v20190614 import asr_client, models
        from tencentcloud.common import credential
        from tencentcloud.common.exception.tencent_cloud_sdk_exception import TencentCloudSDKException
        from tencentcloud.common.profile.client_profile import ClientProfile
        from tencentcloud.common.profile.http_profile import HttpProfile
    except ImportError as exc:
        raise RuntimeError("未安装腾讯云 ASR SDK：python3 -m pip install tencentcloud-sdk-python-asr") from exc

    audio = path.read_bytes()
    cred = credential.Credential(secret_id, secret_key)
    http_profile = HttpProfile()
    http_profile.endpoint = "asr.tencentcloudapi.com"
    client_profile = ClientProfile()
    client_profile.httpProfile = http_profile
    client = asr_client.AsrClient(cred, TENCENT_ASR_REGION, client_profile)

    req = models.SentenceRecognitionRequest()
    req.ProjectId = 0
    req.SubServiceType = 2
    req.EngSerViceType = "16k_zh"
    req.SourceType = 1
    req.VoiceFormat = "wav"
    req.UsrAudioKey = path.stem
    req.Data = base64.b64encode(audio).decode("utf-8")
    req.DataLen = len(audio)

    try:
        resp = client.SentenceRecognition(req)
    except TencentCloudSDKException as exc:
        raise RuntimeError(f"腾讯云 ASR 调用失败：{exc}") from exc
    return getattr(resp, "Result", "") or ""


class RecorderState:
    def __init__(self) -> None:
        self.lock = threading.Lock()
        self.listen_stop = threading.Event()
        self.worker: threading.Thread | None = None
        self.debug_wake = False
        self.state = "idle"
        self.message = "待启动。点击启用监听后，后端将使用 S3 tinycap 循环监听。"
        self.transcript = ""
        self.last_recording_url = ""
        self.last_recording_file = ""
        self.error = ""
        self.updated_at = time.time()

    def snapshot(self) -> dict:
        with self.lock:
            return {
                "state": self.state,
                "message": self.message,
                "transcript": self.transcript,
                "last_recording_url": self.last_recording_url,
                "last_recording_file": self.last_recording_file,
                "error": self.error,
                "listening": self.worker is not None and self.worker.is_alive(),
                "updated_at": self.updated_at,
            }

    def set(self, state: str, message: str, **extra) -> None:
        with self.lock:
            self.state = state
            self.message = message
            self.updated_at = time.time()
            for key, value in extra.items():
                setattr(self, key, value)

    def consume_debug_wake(self) -> bool:
        with self.lock:
            if self.debug_wake:
                self.debug_wake = False
                return True
            return False


STATE = RecorderState()


def require_command(name: str) -> str:
    command = shutil.which(name)
    if not command:
        raise RuntimeError(f"未找到 {name}")
    return command


def run_tinycap(path: Path, duration: int) -> None:
    tinycap = require_command("tinycap")
    path.parent.mkdir(parents=True, exist_ok=True)
    command = [
        tinycap,
        str(path),
        "-D",
        "0",
        "-d",
        "0",
        "-t",
        str(duration),
        "-b",
        "16",
        "-r",
        "16000",
    ]
    subprocess.run(command, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def record_command(duration: int = 5) -> dict:
    RECORDINGS_DIR.mkdir(parents=True, exist_ok=True)
    timestamp = time.strftime("%Y%m%d_%H%M%S")
    archive = RECORDINGS_DIR / f"recording_{timestamp}.wav"
    run_tinycap(archive, duration)
    LATEST_WAV.write_bytes(archive.read_bytes())
    url = f"/api/latest.wav?t={int(time.time())}"
    STATE.set(
        "recorded",
        "录音完成。可以页面播放或扬声器播放。",
        last_recording_url=url,
        last_recording_file=archive.name,
        error="",
    )
    return {"ok": True, "file": archive.name, "url": url, "bytes": archive.stat().st_size}


def cleanup_wake_chunks() -> None:
    if not WAKE_CHUNKS_DIR.exists():
        return
    chunks = sorted(WAKE_CHUNKS_DIR.glob("wake_*.wav"), key=lambda p: p.stat().st_mtime)
    for old in chunks[:-MAX_WAKE_CHUNKS]:
        try:
            old.unlink()
        except OSError:
            pass


def listening_loop() -> None:
    chunk_index = 0
    STATE.set("listening", "正在使用 S3 tinycap 监听唤醒词。")
    while not STATE.listen_stop.is_set():
        chunk_index += 1
        chunk = WAKE_CHUNKS_DIR / f"wake_{chunk_index:06d}.wav"
        try:
            run_tinycap(chunk, 2)
            cleanup_wake_chunks()
            transcript = asr_transcribe(chunk)
            STATE.set(
                "listening",
                "正在使用 S3 tinycap 监听唤醒词。",
                transcript=transcript,
                error="",
            )
            woke = STATE.consume_debug_wake() or (WAKE_WORD in normalize_text(transcript))
            if not woke:
                continue

            STATE.set(
                "keyword_detected",
                "成功检测到关键词，正在录音",
                transcript=transcript or WAKE_WORD,
            )
            record_command(5)
            if STATE.listen_stop.is_set():
                break
            STATE.set("listening", "录音完成，已恢复 S3 后端监听。")
        except subprocess.CalledProcessError as exc:
            error = exc.stderr.decode("utf-8", errors="ignore") or str(exc)
            STATE.set("error", f"tinycap 执行失败：{error}", error=error)
            time.sleep(1)
        except RuntimeError as exc:
            STATE.set("error", str(exc), error=str(exc))
            break
    STATE.set("idle", "监听已停止。")


def start_listening() -> None:
    if STATE.worker is not None and STATE.worker.is_alive():
        return
    STATE.listen_stop.clear()
    STATE.worker = threading.Thread(target=listening_loop, daemon=True)
    STATE.worker.start()


def stop_listening() -> None:
    STATE.listen_stop.set()


def build_play_command(wav: Path) -> list[str] | None:
    if shutil.which("tinyplay"):
        return ["tinyplay", "-D", "0", "-d", "1", "-r", "16000", str(wav)]
    if shutil.which("aplay"):
        return ["aplay", "-q", "-D", "plughw:0,1", str(wav)]
    return None


class Handler(SimpleHTTPRequestHandler):
    server_version = "U2PKeywordRecorder/2.0"

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(ROOT), **kwargs)

    def end_headers(self) -> None:
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def send_json(self, status: int, payload: dict) -> None:
        data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self) -> None:
        path = urllib.parse.urlparse(self.path).path
        if path == "/api/state":
            self.send_json(200, {"ok": True, **STATE.snapshot()})
            return
        if path == "/api/latest.wav":
            self.handle_latest_wav()
            return
        super().do_GET()

    def do_POST(self) -> None:
        path = urllib.parse.urlparse(self.path).path
        try:
            if path == "/api/listen/start":
                start_listening()
                self.send_json(200, {"ok": True, **STATE.snapshot()})
                return
            if path == "/api/listen/stop":
                stop_listening()
                self.send_json(200, {"ok": True, **STATE.snapshot()})
                return
            if path == "/api/debug/wake":
                with STATE.lock:
                    STATE.debug_wake = True
                self.send_json(200, {"ok": True, "message": "已设置调试唤醒标志"})
                return
            if path == "/api/record":
                STATE.set("recording", "正在使用 S3 tinycap 录音。")
                self.send_json(200, record_command(5))
                return
            if path == "/api/play":
                self.handle_speaker_play()
                return
            self.send_json(404, {"ok": False, "error": "not found"})
        except subprocess.CalledProcessError as exc:
            error = exc.stderr.decode("utf-8", errors="ignore") or str(exc)
            STATE.set("error", f"命令执行失败：{error}", error=error)
            self.send_json(500, {"ok": False, "error": error})
        except RuntimeError as exc:
            STATE.set("error", str(exc), error=str(exc))
            self.send_json(500, {"ok": False, "error": str(exc)})

    def handle_latest_wav(self) -> None:
        if not LATEST_WAV.exists():
            self.send_error(404, "no recording")
            return
        data = LATEST_WAV.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", "audio/wav")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def handle_speaker_play(self) -> None:
        if not LATEST_WAV.exists():
            self.send_json(400, {"ok": False, "error": "还没有录音"})
            return
        command = build_play_command(LATEST_WAV)
        if command is None:
            self.send_json(500, {"ok": False, "error": "未找到 tinyplay 或 aplay"})
            return
        STATE.set("playing", "正在通过 E4/系统扬声器播放。")
        subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.send_json(200, {"ok": True, "command": command[0]})

    def log_message(self, fmt: str, *args) -> None:
        print("[%s] %s" % (self.log_date_time_string(), fmt % args))


def main() -> None:
    parser = argparse.ArgumentParser(description="Serve U2P keyword recorder web UI.")
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=8092)
    args = parser.parse_args()

    mimetypes.add_type("text/javascript", ".js")
    server = ThreadingHTTPServer((args.host, args.port), Handler)
    print(f"Open http://127.0.0.1:{args.port}/ on the U2P browser")
    print(f"LAN URL: http://<U2P_IP>:{args.port}/")
    server.serve_forever()


if __name__ == "__main__":
    main()
