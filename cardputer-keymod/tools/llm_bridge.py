#!/usr/bin/env python3
"""Host-side LLM bridge for KeyCmd (Cardputer-Adv app, Agent tab).

The Cardputer links no WiFi stack (flash budget) and instead sends each LLM
request over USB-CDC serial as:

    <<LLMREQ <id> <b64(url)> <b64(api_key)> <openai_chat_body_json>

While the upstream endpoint streams (OpenAI-compatible SSE), each content
delta is forwarded immediately as

    <<LLMTOK <id> <b64(text_delta)>

and the request completes with the usual aggregated response:

    <<LLMRESP <id> OK <b64(openai_response_json)>
or  <<LLMRESP <id> ERR <b64(error_text)>

Older hosts that never send <<LLMTOK still work: the firmware just shows the
final reply once <<LLMRESP arrives. Pass --no-stream to disable upstream
streaming altogether.

Voice input (Agent tab mic) uses the same serial link. The STT endpoint URL,
API key and model configured on the device (Agent -> LLM config: STT URL /
STT Model / STT Key, or the bridge flags below) are sent per session:

    <<STTBEGIN <id> <b64(url)> <b64(api_key)> <rate> <b64(model)>
    <<STTAUD <id> <b64(pcm_s16le_chunk)>        (repeated, 16 kHz mono)
    <<STTEND <id>
    <<STTRESP <id> OK <b64(transcript)>
    <<STTRESP <id> ERR <b64(error_text)>

An empty/omitted STT URL means "derive from the chat URL" (replace a trailing
/chat/completions or /completions with /audio/transcriptions). An empty model
falls back to whisper-1. Explicit command-line flags override the device's
per-session values: --stt-url / --stt-model / --stt-key; --mock answers with
--stt-mock-text without network. Older firmware that sends only 4 fields
(`<<STTBEGIN <id> <b64(url)> <b64(key)> <rate>`) is still accepted.

Normal firmware logs are ignored. With --mock, no network call is made and a
deterministic simulated OpenAI response is returned (useful without creds).
Otherwise the request is POSTed to the configured OpenAI-compatible endpoint
(https supported here on the host) with an optional Bearer token.

Usage:
  python3 tools/llm_bridge.py --port /dev/cu.usbmodem21101 [--mock]
"""
import argparse
import base64
import json
import struct
import sys
import time
import urllib.error
import urllib.request
from urllib.parse import urlsplit, urlunsplit

import serial


def b64d(s: str) -> bytes:
    pad = (-len(s)) % 4
    return base64.b64decode(s + "=" * pad)


def b64e(b) -> str:
    if isinstance(b, str):
        b = b.encode("utf-8")
    return base64.b64encode(b).decode("ascii")


def mock_completion(body: dict) -> str:
    msgs = body.get("messages") or []
    system = ""
    user = ""
    for m in msgs:
        if m.get("role") == "system":
            system += str(m.get("content", ""))
        elif m.get("role") == "user":
            user = str(m.get("content", ""))
    if "summarize" in system.lower():
        content = "Mock bridge summary: all executable steps completed."
    else:
        task = user
        if task.startswith("Task:"):
            task = task[5:].strip()
        text = "".join(c for c in task if c not in '"\\[]')[:48] or "mock ok"
        steps = [
            {"action": "type", "text": text},
            {"action": "run", "name": "hello"},
            {"action": "ping"},
        ]
        if "ssh" in task.lower():
            steps.append({"action": "ssh", "cmd": "uname -a"})
        content = json.dumps(steps, separators=(",", ":"))
    resp = {
        "id": "chatcmpl-bridge-mock",
        "object": "chat.completion",
        "choices": [
            {"index": 0, "message": {"role": "assistant", "content": content}, "finish_reason": "stop"}
        ],
    }
    return json.dumps(resp, separators=(",", ":"))


def emit_tok(ser: serial.Serial, rid: str, piece: str) -> None:
    ser.write(("\n<<LLMTOK %s %s\n" % (rid, b64e(piece))).encode("ascii"))
    ser.flush()


def aggregate(content: str, mid: str = "chatcmpl-stream") -> bytes:
    resp = {
        "id": mid,
        "object": "chat.completion",
        "choices": [
            {"index": 0, "message": {"role": "assistant", "content": content}, "finish_reason": "stop"}
        ],
    }
    return json.dumps(resp, separators=(",", ":")).encode("utf-8")


def do_http_stream(url: str, key: str, body_bytes: bytes, ser: serial.Serial, rid: str) -> tuple[bool, bytes]:
    """POST with "stream": true and forward SSE deltas as <<LLMTOK lines.

    Falls back to a normal buffered response if the endpoint answers with
    something other than text/event-stream (e.g. it ignores "stream").
    """
    try:
        parsed = json.loads(body_bytes)
    except Exception:  # noqa: BLE001
        parsed = None
    if isinstance(parsed, dict):
        parsed["stream"] = True
        body_bytes = json.dumps(parsed, separators=(",", ":")).encode("utf-8")
    req = urllib.request.Request(url, data=body_bytes, method="POST")
    req.add_header("Content-Type", "application/json")
    req.add_header("Accept", "text/event-stream")
    if key:
        req.add_header("Authorization", "Bearer " + key)
    try:
        with urllib.request.urlopen(req, timeout=60) as r:
            ctype = (r.headers.get("Content-Type") or "").lower()
            if "text/event-stream" not in ctype:
                return True, r.read()
            parts = []
            mid = "chatcmpl-stream"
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
                    return False, ("HTTP stream error: %s" % msg).encode("utf-8")
                ch = evt.get("choices") or []
                if not ch:
                    continue
                piece = (ch[0].get("delta") or {}).get("content")
                if piece:
                    parts.append(piece)
                    emit_tok(ser, rid, piece)
            content = "".join(parts)
            if not content:
                return False, b"empty streamed reply"
            return True, aggregate(content, mid)
    except urllib.error.HTTPError as e:
        try:
            msg = e.read().decode("utf-8", "replace")[:300]
        except Exception:  # noqa: BLE001
            msg = str(e)
        return False, ("HTTP %d: %s" % (e.code, msg)).encode("utf-8")
    except Exception as e:  # noqa: BLE001
        return False, str(e).encode("utf-8")


def do_http(url: str, key: str, body_bytes: bytes) -> tuple[bool, bytes]:
    req = urllib.request.Request(url, data=body_bytes, method="POST")
    req.add_header("Content-Type", "application/json")
    if key:
        req.add_header("Authorization", "Bearer " + key)
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            return True, r.read()
    except urllib.error.HTTPError as e:
        try:
            msg = e.read().decode("utf-8", "replace")[:300]
        except Exception:
            msg = str(e)
        return False, ("HTTP %d: %s" % (e.code, msg)).encode("utf-8")
    except Exception as e:  # noqa: BLE001
        return False, str(e).encode("utf-8")


# ---------------------------------------------------------------------------
# voice-to-text: serial PCM stream -> WAV -> /audio/transcriptions
# ---------------------------------------------------------------------------
STT_SESSIONS = {}  # rid -> {"url", "key", "model", "rate", "pcm": bytearray}


def make_wav(pcm: bytes, rate: int) -> bytes:
    """Wrap 16-bit mono little-endian PCM in a RIFF/WAVE container."""
    hdr = struct.pack(
        "<4sI4s4sIHHIIHH4sI",
        b"RIFF", 36 + len(pcm), b"WAVE", b"fmt ", 16, 1, 1, rate,
        rate * 2, 2, 16, b"data", len(pcm),
    )
    return hdr + pcm


def derive_stt_url(llm_url: str) -> str:
    """Map an OpenAI-compatible chat-completions URL to its transcriptions URL.

    Idempotent: a URL that already points at /audio/transcriptions (or any
    other non-chat endpoint such as .../v1) is kept/derived accordingly.
    """
    u = urlsplit(llm_url)
    path = (u.path or "").rstrip("/")
    if path.endswith("/audio/transcriptions"):
        return urlunsplit((u.scheme, u.netloc, path, u.query, ""))
    for suffix in ("/chat/completions", "/completions"):
        if path.endswith(suffix):
            path = path[: -len(suffix)]
            break
    return urlunsplit((u.scheme, u.netloc, path + "/audio/transcriptions", "", ""))


def build_multipart(fields: dict, file_field: str, filename: str, content_type: str,
                    data: bytes) -> tuple[str, bytes]:
    boundary = "----keycmd%08x%08x" % (int(time.time()) & 0xFFFFFFFF, int(time.time() * 1000) & 0xFFFFFFFF)
    chunks = []
    for k, v in fields.items():
        chunks.append(
            ('--%s\r\nContent-Disposition: form-data; name="%s"\r\n\r\n%s\r\n' % (boundary, k, v)).encode("utf-8")
        )
    chunks.append(
        ('--%s\r\nContent-Disposition: form-data; name="%s"; filename="%s"\r\nContent-Type: %s\r\n\r\n'
         % (boundary, file_field, filename, content_type)).encode("utf-8")
    )
    chunks.append(data)
    chunks.append(("\r\n--%s--\r\n" % boundary).encode("utf-8"))
    return boundary, b"".join(chunks)


def do_stt(llm_url: str, key: str, pcm: bytes, rate: int, model: str, stt_url: str = "",
           timeout: int = 90) -> tuple[bool, bytes]:
    if not pcm:
        return False, b"empty audio"
    url = stt_url or derive_stt_url(llm_url)
    boundary, body = build_multipart(
        {"model": model, "response_format": "json"}, "file", "speech.wav", "audio/wav", make_wav(pcm, rate)
    )
    req = urllib.request.Request(url, data=body, method="POST")
    req.add_header("Content-Type", "multipart/form-data; boundary=" + boundary)
    if key:
        req.add_header("Authorization", "Bearer " + key)
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            raw = r.read()
        try:
            obj = json.loads(raw.decode("utf-8", "replace"))
            text = obj.get("text") if isinstance(obj, dict) else None
        except Exception:  # noqa: BLE001
            text = None
        if isinstance(text, str):
            if text.strip():
                return True, text.strip().encode("utf-8")
            return False, b"empty transcript (no speech detected)"
        raw_msg = raw.decode("utf-8", "replace")[:300]
        return False, ("STT response has no text: %s" % raw_msg).encode("utf-8")
    except urllib.error.HTTPError as e:
        try:
            msg = e.read().decode("utf-8", "replace")[:300]
        except Exception:  # noqa: BLE001
            msg = str(e)
        return False, ("HTTP %d: %s" % (e.code, msg)).encode("utf-8")
    except Exception as e:  # noqa: BLE001
        return False, str(e).encode("utf-8")


def handle_stt(line: str, mock: bool, ser: serial.Serial, stt_model: str, stt_url: str,
               stt_mock_text: str, stt_key: str = "") -> bool:
    if line.startswith("<<STTBEGIN "):
        try:
            parts = line[len("<<STTBEGIN "):].strip().split(" ", 4)
            rid, b64url, b64key, rate_s = parts[0], parts[1], parts[2], parts[3]
            b64model = parts[4] if len(parts) > 4 else ""
            url = b64d(b64url).decode("utf-8", "replace")
            key = b64d(b64key).decode("utf-8", "replace")
            model = b64d(b64model).decode("utf-8", "replace") if b64model else ""
            rate = int(rate_s) if rate_s.isdigit() else 16000
            STT_SESSIONS[rid] = {"url": url, "key": key, "model": model, "rate": rate, "pcm": bytearray()}
            print("[bridge] stt begin %s rate=%d model=%s url=%s" % (rid, rate, model or "(default)", url),
                  file=sys.stderr, flush=True)
        except Exception as e:  # noqa: BLE001
            print("[bridge] bad stt begin: %r" % (e,), file=sys.stderr, flush=True)
        return True
    if line.startswith("<<STTAUD "):
        try:
            rest = line[len("<<STTAUD "):]
            rid, b64 = rest.split(" ", 1)
            sess = STT_SESSIONS.get(rid)
            if sess is not None and len(sess["pcm"]) < 4 * 1024 * 1024:
                sess["pcm"] += b64d(b64)
        except Exception as e:  # noqa: BLE001
            print("[bridge] bad stt audio chunk: %r" % (e,), file=sys.stderr, flush=True)
        return True
    if line.startswith("<<STTCANCEL "):
        STT_SESSIONS.pop(line[len("<<STTCANCEL "):].strip(), None)
        return True
    if line.startswith("<<STTEND "):
        rid = line[len("<<STTEND "):].strip()
        sess = STT_SESSIONS.pop(rid, None)
        if sess is None:
            ok, payload = False, b"unknown STT session"
        else:
            pcm, rate = bytes(sess["pcm"]), sess["rate"]
            dur = len(pcm) / (2.0 * rate) if rate else 0.0
            # CLI flags override the device-sent session values.
            use_url = stt_url or sess.get("url", "")
            use_key = stt_key or sess.get("key", "")
            use_model = stt_model or sess.get("model", "") or "whisper-1"
            if mock:
                ok, payload = True, stt_mock_text.encode("utf-8")
            elif not use_url:
                ok, payload = False, b"no STT URL configured (set STT URL on the device or --stt-url)"
            else:
                ok, payload = do_stt(use_url, use_key, pcm, rate, use_model)
            print("[bridge] stt %s %.2fs %d bytes model=%s -> %s (%s)" % (
                rid, dur, len(pcm), use_model, "OK" if ok else "ERR",
                payload.decode("utf-8", "replace")[:80]), file=sys.stderr, flush=True)
        out = "\n<<STTRESP %s %s %s\n" % (rid, "OK" if ok else "ERR", b64e(payload))
        ser.write(out.encode("ascii"))
        ser.flush()
        return True
    return False


def handle_line(line: str, mock: bool, ser: serial.Serial, stream: bool = True,
                stt_model: str = "", stt_url: str = "", stt_key: str = "",
                stt_mock_text: str = "Mock voice request: ping the network") -> bool:
    if handle_stt(line, mock, ser, stt_model, stt_url, stt_mock_text, stt_key):
        return True
    if not line.startswith("<<LLMREQ "):
        return False
    try:
        parts = line[len("<<LLMREQ "):].split(" ", 3)
        rid, b64url, b64key, body = parts[0], parts[1], parts[2], parts[3]
        url = b64d(b64url).decode("utf-8", "replace")
        key = b64d(b64key).decode("utf-8", "replace")
        body_bytes = body.encode("utf-8")
        if mock:
            try:
                parsed = json.loads(body)
            except Exception:  # noqa: BLE001
                parsed = {}
            resp_text = mock_completion(parsed)
            ok, payload = True, resp_text.encode("utf-8")
        elif stream:
            ok, payload = do_http_stream(url, key, body_bytes, ser, rid)
        else:
            ok, payload = do_http(url, key, body_bytes)
        status = "OK" if ok else "ERR"
        out = "\n<<LLMRESP %s %s %s\n" % (rid, status, b64e(payload))
        ser.write(out.encode("ascii"))
        ser.flush()
        print("[bridge] req %s -> %s (%d bytes) mode=%s" % (rid, status, len(payload), "mock" if mock else url),
              file=sys.stderr, flush=True)
    except Exception as e:  # noqa: BLE001
        print("[bridge] bad request: %r" % (e,), file=sys.stderr, flush=True)
    return True


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/dev/cu.usbmodem21101")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--mock", action="store_true", help="answer with simulated OpenAI responses")
    ap.add_argument("--no-stream", action="store_true", help="disable upstream SSE streaming (no <<LLMTOK)")
    ap.add_argument("--stt-model", default="",
                    help="override the device STT model (default: device value or whisper-1)")
    ap.add_argument("--stt-url", default="", help="override the device STT endpoint URL")
    ap.add_argument("--stt-key", default="", help="override the device STT API key")
    ap.add_argument("--stt-mock-text", default="Mock voice request: ping the network",
                    help="transcript returned for voice input when --mock is set")
    args = ap.parse_args()

    ser = serial.Serial(args.port, args.baud, timeout=0.2)
    print("[bridge] listening on %s (%s)" % (args.port, "mock" if args.mock else "http"), file=sys.stderr, flush=True)
    buf = b""
    try:
        while True:
            data = ser.read(4096)
            if not data:
                time.sleep(0.02)
                continue
            buf += data
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                line = raw.decode("utf-8", "replace").strip("\r")
                handle_line(line, args.mock, ser, stream=not args.no_stream, stt_model=args.stt_model,
                            stt_url=args.stt_url, stt_key=args.stt_key, stt_mock_text=args.stt_mock_text)
    except KeyboardInterrupt:
        pass
    finally:
        ser.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
