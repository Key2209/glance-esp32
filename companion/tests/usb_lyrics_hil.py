"""Windows HIL. Exit Glance, leave a song open in QQ Music and connect the P4."""

import argparse
import json
import os
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import queue
import subprocess
import tempfile
import threading
import time


class Feed(BaseHTTPRequestHandler):
    song = {"title": "", "artist": "", "current_time_ms": 0}

    def do_GET(self):
        if self.path != "/api/current":
            self.send_error(404)
            return
        body = json.dumps(Feed.song).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


def checksum(data):
    result = 0
    for byte in data:
        result = (result * 31 + byte) & 65535
    return result


def verify(app, path, title, artist):
    messages = queue.Queue()

    def collect():
        for line in app.stderr:
            if line.startswith(b"{"):
                messages.put(json.loads(line))
            else:
                print(line.decode(errors="replace").strip())

    threading.Thread(target=collect, daemon=True).start()
    frames = 0

    def wait_for(text, changes, source="实时歌词文件", timeout=5):
        nonlocal frames
        payload = text.encode()
        start = time.monotonic()
        last = {}
        while time.monotonic() - start < timeout and app.poll() is None:
            try:
                last = messages.get(timeout=0.25)
            except queue.Empty:
                continue
            if (last["musicFrames"] > frames and last["lyricSource"] == source
                    and last["lyricBytes"] == len(payload) and last["lyricCheck"] == checksum(payload)
                    and last["lyricChanges"] == changes):
                frames = last["musicFrames"]
                print(last["host"], "frame", frames, "changes", changes, source, len(payload),
                      "bytes", round((time.monotonic() - start) * 1000), "ms", flush=True)
                return
        raise RuntimeError(f"Timed out waiting for change {changes}. Last diagnostics: {last}")

    path.write_text("同步甲", encoding="utf-8")
    wait_for("同步甲", 1, timeout=14)
    path.write_text("同步甲", encoding="utf-8")
    wait_for("同步甲", 1)
    temp = path.with_suffix(".new")
    temp.write_text("同步乙", encoding="utf-8-sig")
    temp.replace(path)
    wait_for("同步乙", 2)
    path.write_bytes(b"")
    wait_for("", 3)
    path.write_text("换行完成", encoding="utf-16")
    wait_for("换行完成", 4)
    if title and artist:
        Feed.song = {"title": title, "artist": artist, "current_time_ms": 250,
                     "qrc_data": [{"content": "测试开始", "start_time_ms": 0, "duration_ms": 1000},
                                  {"content": "测试完成", "start_time_ms": 1000, "duration_ms": 500}]}
        wait_for("测试开始", 5, "QQMusicMonitor")
        Feed.song["current_time_ms"] = 1000
        wait_for("测试完成", 6, "QQMusicMonitor")
        Feed.song["title"] = "different track"
        wait_for("换行完成", 7)
    path.write_bytes(b"")
    wait_for("", 8 if title and artist else 5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("program", type=Path)
    parser.add_argument("--title")
    parser.add_argument("--artist")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as root, HTTPServer(("127.0.0.1", 0), Feed) as server:
        path = Path(root) / "current_lyric.txt"
        env = dict(os.environ, GLANCE_LYRICS_DIR=root, GLANCE_QQ_ONLY="1", GLANCE_ONLINE_LYRICS="0",
                   GLANCE_LYRIC_OUTPUT=str(Path(root) / "output" / "current_lyric.txt"),
                   GLANCE_LYRIC_FILE=str(path), GLANCE_MONITOR_PORT=str(server.server_port))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        with subprocess.Popen([str(args.program.resolve()), "--tray", "--diagnostics"], env=env,
                              stderr=subprocess.PIPE) as app:
            try:
                verify(app, path, args.title, args.artist)
            finally:
                app.terminate()
                server.shutdown()


if __name__ == "__main__":
    main()
