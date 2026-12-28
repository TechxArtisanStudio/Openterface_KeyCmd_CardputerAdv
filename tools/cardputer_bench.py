#!/usr/bin/env python3
"""KeyCmd bench harness (host side, USB-CDC serial).

Single-threaded owner of the serial port. Adds on top of the firmware's serial
bench console:
  * key injection   -> "~<spec>\\n"  (synthetic KeysState through handleKeys())
  * screen capture  -> "~shot\\n"    (off-screen render, raw RGB565 -> PNG)
  * LLM host bridge -> answers "<<LLMREQ" lines by POSTing to the URL/key the
                       firmware sends (same job as cardputer-keymod/tools/
                       llm_bridge.py), keeping one owner for the serial port.
  * STT host bridge -> collects "<<STTBEGIN/<<STTAUD/<<STTEND" microphone audio
                       (saved to /tmp/keycmd_voice_last.wav, stats in
                       self.stt) and replies "<<STTRESP <id> OK ..." with
                       self.stt_text (or, with self.stt_live = True, transcribes
                       for real via llm_bridge.do_stt using the device config).

CLI:
  python3 tools/cardputer_bench.py shot /tmp/screen.png
  python3 tools/cardputer_bench.py key enter
  python3 tools/cardputer_bench.py cmd S
"""
import array
import base64
import json
import math
import os
import struct
import sys
import time
import wave
import urllib.error
import urllib.request
import zlib

import serial

PORT = os.environ.get("KM_PORT", "/dev/cu.usbmodem21101")
W, H = 240, 135
FB_BYTES = W * H * 2
FB_MARK = b"<<FBDUMP 240 135 16"


def b64d(s: str) -> bytes:
    pad = (-len(s)) % 4
    return base64.b64decode(s + "=" * pad)


def b64e(b: bytes) -> str:
    return base64.b64encode(b).decode("ascii")


def write_png(path: str, rgb: bytes, scale: int = 2) -> None:
    """rgb: W*H*3 bytes -> 8-bit RGB PNG (optionally nearest-upscaled)."""
    lines = []
    for y in range(H):
        base = y * W * 3
        row = bytearray()
        for x in range(W):
            px = rgb[base + x * 3:base + x * 3 + 3] * scale
            row += px
        line = b"\x00" + bytes(row)
        for _ in range(scale):
            lines.append(line)
    raw = b"".join(lines)

    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", W * scale, H * scale, 8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(raw, 6))
           + chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(png)


def rgb332_to_rgb(buf: bytes) -> bytes:
    """8-bit LovyanGFX RGB332 sprite: RRR GGG BB."""
    out = bytearray(W * H * 3)
    for i, v in enumerate(buf[:W * H]):
        r = (v >> 5) & 0x07
        g = (v >> 2) & 0x07
        b = v & 0x03
        out[i * 3] = (r * 255) // 7
        out[i * 3 + 1] = (g * 255) // 7
        out[i * 3 + 2] = (b * 255) // 3
    return bytes(out)


def rgb565_to_rgb(buf: bytes) -> bytes:
    out = bytearray(W * H * 3)
    for i in range(W * H):
        v = (buf[i * 2] << 8) | buf[i * 2 + 1]  # sprite buffer is big-endian RGB565
        r = (v >> 11) & 0x1F
        g = (v >> 5) & 0x3F
        b = v & 0x1F
        out[i * 3] = (r << 3) | (r >> 2)
        out[i * 3 + 1] = (g << 2) | (g >> 4)
        out[i * 3 + 2] = (b << 3) | (b >> 2)
    return bytes(out)


class Bench:
    CHAR_NAMES = {" ": "space", "\n": "enter", "-": "minus", "_": "shift+minus", ":" : "shift+semicolon",
                  "+": "shift+equal", "@": "shift+2", "?": "shift+slash", "!": "shift+1",
                  "~": "shift+grave", "\\": "backslash", "'": "quote", "\"": "shift+quote",
                  ",": "comma", ";": "semicolon", "<": "shift+comma", ">": "shift+period"}

    def __init__(self, port: str = PORT, answer_llm: bool = True, echo: bool = False, fresh: bool = True):
        self.ser = serial.Serial(port, 115200, timeout=0.03)
        if fresh:
            time.sleep(0.15)
            self.ser.reset_input_buffer()
        self.answer_llm = answer_llm
        self.echo = echo
        self.log = []
        self.llm = []
        self.llm_stream = True    # forward upstream SSE deltas as <<LLMTOK lines
        self.llm_tokens = 0
        self.stt_text = "Voice mock: ping the network"
        self.stt_live = False     # True: call the device STT endpoint for real (llm_bridge.do_stt)
        self.stt = []             # completed STT sessions (stats)
        self.stt_wav_path = "/tmp/keycmd_voice_last.wav"
        self._stt = {}
        self.rx = bytearray()
        self._fb_stage = 0        # 0 idle, 1 expect FBEND, 2 done
        self._fb_need = 0
        self.fb_data = None
        self.fb_bpp = 2           # 2 = RGB565, 1 = RGB332 fallback while SSH is live
        self._partial = ""

    # ---- core pump ----
    def pump(self, secs: float = 0.0):
        t0 = time.time()
        while True:
            data = self.ser.read(8192)
            if data:
                self.rx += data
                self._process()
            if time.time() - t0 >= secs:
                break

    def _process(self):
        while True:
            if self._fb_stage == 1:
                if self._fb_need:
                    if len(self.rx) < self._fb_need:
                        return
                    self.fb_data = bytes(self.rx[:self._fb_need])
                    del self.rx[:self._fb_need]
                    self._fb_need = 0
                    continue
                idx = self.rx.find(b"<<FBEND")
                if idx < 0:
                    return
                del self.rx[:idx + 6]
                nl = self.rx.find(b"\n")
                if nl < 0:
                    return
                del self.rx[:nl + 1]
                self._fb_stage = 2
                continue
            nl = self.rx.find(b"\n")
            if nl < 0:
                return
            raw = bytes(self.rx[:nl])
            del self.rx[:nl + 1]
            line = raw.decode("utf-8", "replace").rstrip("\r")
            if line == "<<FBDUMP 240 135 16":
                self._fb_stage = 1
                self._fb_need = FB_BYTES
                self.fb_bpp = 2
                self.fb_data = None
                continue
            if line == "<<FBDUMP8 240 135 8":
                self._fb_stage = 1
                self._fb_need = W * H
                self.fb_bpp = 1
                self.fb_data = None
                continue
            if line.startswith("<<STT"):
                self._handle_stt(line)
                continue
            self._log_line(line)
            if line.startswith("<<LLMREQ ") and self.answer_llm:
                self._handle_llm(line)

    def _log_line(self, line: str):
        if not line:
            return
        if (line.startswith("<<LLMREQ ") or line.startswith("<<LLMRESP ") or line.startswith("<<LLMTOK ")
                or line.startswith("<<STT")):
            return
        self.log.append(line)
        if self.echo:
            print("  |", line, flush=True)

    def _emit_tok(self, rid: str, piece: str):
        self.llm_tokens += 1
        self.ser.write(("\n<<LLMTOK %s %s\n" % (rid, b64e(piece.encode("utf-8")))).encode("ascii"))
        self.ser.flush()

    def _handle_llm(self, line: str):
        try:
            rid, b64url, b64key, body = line[len("<<LLMREQ "):].split(" ", 3)
            url = b64d(b64url).decode()
            key = b64d(b64key).decode()
            try:
                bodyj = json.loads(body)
                model = bodyj.get("model")
                msgs = bodyj.get("messages") or []
                user_len = len(msgs[-1].get("content", "")) if msgs else 0
            except Exception:  # noqa: BLE001
                bodyj, model, user_len = {}, "?", 0
            req_body = body
            if self.llm_stream and isinstance(bodyj, dict):
                sj = dict(bodyj)
                sj["stream"] = True
                req_body = json.dumps(sj, separators=(",", ":"))
            req = urllib.request.Request(url, data=req_body.encode(), method="POST")
            req.add_header("Content-Type", "application/json")
            if self.llm_stream:
                req.add_header("Accept", "text/event-stream")
            if key:
                req.add_header("Authorization", "Bearer " + key)
            chunks = 0
            try:
                with urllib.request.urlopen(req, timeout=45) as r:
                    ctype = (r.headers.get("Content-Type") or "").lower()
                    if self.llm_stream and "text/event-stream" in ctype:
                        parts = []
                        mid = "chatcmpl-bench-stream"
                        for raw in r:
                            ln = raw.decode("utf-8", "replace").strip()
                            if not ln.startswith("data:"):
                                continue
                            data = ln[5:].strip()
                            if data == "[DONE]":
                                break
                            try:
                                evt = json.loads(data)
                            except Exception:  # noqa: BLE001
                                continue
                            if evt.get("id"):
                                mid = str(evt["id"])
                            if evt.get("error"):
                                msg = evt["error"]
                                if isinstance(msg, dict):
                                    msg = msg.get("message", json.dumps(msg))
                                raise RuntimeError("stream error: %s" % msg)
                            ch = evt.get("choices") or []
                            if not ch:
                                continue
                            piece = (ch[0].get("delta") or {}).get("content")
                            if piece:
                                parts.append(piece)
                                chunks += 1
                                self._emit_tok(rid, piece)
                        content = "".join(parts)
                        full = {"id": mid, "object": "chat.completion",
                                "choices": [{"index": 0, "message": {"role": "assistant", "content": content},
                                             "finish_reason": "stop"}]}
                        ok, payload = True, json.dumps(full, separators=(",", ":")).encode("utf-8")
                    else:
                        ok, payload = True, r.read()
            except urllib.error.HTTPError as e:
                ok, payload = False, ("HTTP %d: %s" % (e.code, e.read().decode("utf-8", "replace")[:200])).encode()
            except Exception as e:  # noqa: BLE001
                ok, payload = False, str(e).encode()
            status = "OK" if ok else "ERR"
            self.llm.append({"id": rid, "url": url, "ok": ok, "status": status, "len": len(payload),
                             "model": model, "user_len": user_len, "chunks": chunks,
                             "preview": payload[:400].decode("utf-8", "replace")})
            self.ser.write(("\n<<LLMRESP %s %s %s\n" % (rid, status, b64e(payload))).encode())
            self.ser.flush()
        except Exception as e:  # noqa: BLE001
            print("[bench] llm bridge error:", e, flush=True)

    def _handle_stt(self, line: str):
        """Collect streamed microphone PCM and answer with self.stt_text."""
        try:
            if line.startswith("<<STTBEGIN "):
                parts = line[len("<<STTBEGIN "):].strip().split(" ", 4)
                rid, b64url, b64key, rate_s = parts[0], parts[1], parts[2], parts[3]
                b64model = parts[4] if len(parts) > 4 else ""
                self._stt[rid] = {"url": b64d(b64url).decode(), "key": b64d(b64key).decode(),
                                  "model": b64d(b64model).decode() if b64model else "",
                                  "rate": int(rate_s) if rate_s.isdigit() else 16000, "pcm": bytearray()}
            elif line.startswith("<<STTAUD "):
                rid, b64 = line[len("<<STTAUD "):].split(" ", 1)
                sess = self._stt.get(rid)
                if sess is not None:
                    sess["pcm"] += b64d(b64)
            elif line.startswith("<<STTCANCEL "):
                self._stt.pop(line[len("<<STTCANCEL "):].strip(), None)
            elif line.startswith("<<STTEND "):
                rid = line[len("<<STTEND "):].strip()
                sess = self._stt.pop(rid, None)
                if sess is None:
                    ok, payload = False, b"unknown STT session"
                    info = None
                else:
                    pcm, rate = bytes(sess["pcm"]), sess["rate"]
                    samples = array.array("h")
                    samples.frombytes(pcm[: len(pcm) & ~1])
                    if sys.byteorder != "little":
                        samples.byteswap()
                    peak = max((abs(v) for v in samples), default=0)
                    rms = int(math.sqrt(sum(v * v for v in samples) / max(1, len(samples))))
                    if pcm:
                        with wave.open(self.stt_wav_path, "wb") as wf:
                            wf.setnchannels(1)
                            wf.setsampwidth(2)
                            wf.setframerate(rate)
                            wf.writeframes(pcm)
                    info = {"id": rid, "url": sess["url"], "rate": rate, "bytes": len(pcm),
                            "seconds": len(pcm) / (2.0 * rate) if rate else 0.0,
                            "peak": peak, "rms": rms, "wav": self.stt_wav_path,
                            "model": sess.get("model", ""), "keylen": len(sess.get("key", "")),
                            "non_silent": peak >= 100}
                    self.stt.append(info)
                    if self.stt_live and pcm:
                        try:
                            sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                                                            "cardputer-keymod", "tools"))
                            import llm_bridge as lb  # noqa: PLC0415
                            ok, payload = lb.do_stt(sess["url"], sess.get("key", ""), pcm, rate,
                                                    sess.get("model") or "whisper-1")
                        except Exception as e:  # noqa: BLE001
                            ok, payload = False, ("bench live stt error: %s" % e).encode()
                    else:
                        ok, payload = True, self.stt_text.encode("utf-8")
                    self.log.append("[bench] stt %s %.2fs %d bytes peak=%d rms=%d model=%s -> %s" % (
                        rid, info["seconds"], info["bytes"], peak, rms, info["model"] or "(default)",
                        "OK" if ok else "ERR"))
                    info["ok"] = ok
                    info["text"] = payload.decode("utf-8", "replace")
                self.ser.write(("\n<<STTRESP %s %s %s\n" % (rid, "OK" if ok else "ERR", b64e(payload))).encode())
                self.ser.flush()
        except Exception as e:  # noqa: BLE001
            print("[bench] stt bridge error:", e, flush=True)

    # ---- helpers ----
    def wait_ready(self, timeout: float = 15.0):
        """Wait until the firmware booted and the KeyMod link is ready."""
        t0 = time.time()
        while time.time() - t0 < timeout:
            m = self.mark()
            self.send("S\n")
            self.settle(0.4)
            if any("[cmd] S ready=1" in ln for ln in self.since(m)):
                self.settle(0.3)
                return True
        raise TimeoutError("firmware not ready")

    def mark(self):
        return len(self.log)

    def since(self, m):
        return list(self.log[m:])

    def wait_for(self, pat: str, timeout: float = 5.0):
        t0 = time.time()
        while time.time() - t0 < timeout:
            self.pump(0.02)
            for ln in reversed(self.log[-60:]):
                if pat in ln:
                    return True
        return False

    def send(self, text: str):
        self.ser.write(text.encode())
        self.ser.flush()

    def settle(self, secs: float):
        t0 = time.time()
        while time.time() - t0 < secs:
            self.pump(0.02)

    def cmd(self, text: str, wait: float = 0.5, term: str = None, timeout: float = 6.0):
        m = self.mark()
        self.send(text if text.endswith("\n") else text + "\n")
        if term:
            self.wait_for(term, timeout)
        self.settle(wait)
        return self.since(m)

    def key(self, spec: str, wait: float = 0.2):
        m = self.mark()
        self.send("~" + spec + "\n")
        self.wait_for("[vk] key " + spec, 2.0)
        self.settle(wait)
        return self.since(m)

    def keys(self, specs, gap: float = 0.2, settle: float = 0.25):
        m = self.mark()
        for s in specs:
            self.send("~" + s + "\n")
            self.settle(gap)
        self.settle(settle)
        return self.since(m)

    def type_text(self, s: str, gap: float = 0.2, settle: float = 0.25):
        specs = []
        for ch in s:
            if ch.isalnum():
                specs.append(ch)
            elif ch in self.CHAR_NAMES:
                specs.append(self.CHAR_NAMES[ch])
            elif ch in "/.-=[];',./`":
                specs.append(ch)
            else:
                raise ValueError("no key mapping for %r" % ch)
        return self.keys(specs, gap=gap, settle=settle)

    def shot(self, path: str = None, scale: int = 2, timeout: float = 8.0):
        """Trigger an off-screen render + raw dump; save PNG. Returns (path, text)."""
        self._fb_stage = 0
        self.fb_data = None
        self.send("~shot\n")
        t0 = time.time()
        while self._fb_stage != 2:
            self.pump(0.02)
            if time.time() - t0 > timeout:
                raise TimeoutError("framebuffer dump timeout (stage %d, rx=%d)" % (self._fb_stage, len(self.rx)))
        fb = self.fb_data
        self._fb_stage = 0
        rgb = rgb332_to_rgb(fb) if self.fb_bpp == 1 else rgb565_to_rgb(fb)
        if path:
            write_png(path, rgb, scale=scale)
        return path, "".join(self.log[-40:])

    def close(self):
        try:
            self.ser.close()
        except Exception:
            pass


if __name__ == "__main__":
    b = Bench()
    try:
        if len(sys.argv) >= 3 and sys.argv[1] == "shot":
            p, _ = b.shot(sys.argv[2])
            print("saved", p)
        elif len(sys.argv) >= 3 and sys.argv[1] == "key":
            print("\n".join(b.key(sys.argv[2], wait=0.4)))
        elif len(sys.argv) >= 3 and sys.argv[1] == "cmd":
            print("\n".join(b.cmd(sys.argv[2], wait=0.6)))
    finally:
        b.close()
