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

Voice input (Agent tab mic) uses the same serial link and the same endpoint
URL/API key configured on the device, posting to an OpenAI-compatible
/audio/transcriptions endpoint (derived from the chat URL by replacing
/chat/completions with /audio/transcriptions):

    <<STTBEGIN <id> <b64(url)> <b64(api_key)> <rate>
    <<STTAUD <id> <b64(pcm_s16le_chunk)>        (repeated, 16 kHz mono)
    <<STTEND <id>
    <<STTRESP <id> OK <b64(transcript)>
    <<STTRESP <id> ERR <b64(error_text)>

Use --stt-url / --stt-model to override the derived endpoint or model
(default whisper-1), and --stt-key when the transcription service needs a
different API key than the chat endpoint; --mock answers with
--stt-mock-text without network.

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
STT_SESSIONS = {}  # rid -> {"url", "key", "rate", "pcm": bytearray}


def make_wav(pcm: bytes, rate: int) -> bytes:
    """Wrap 16-bit mono little-endian PCM in a RIFF/WAVE container."""
    hdr = struct.pack(
        "<4sI4s4sIHHIIHH4sI",
        b"RIFF", 36 + len(pcm), b"WAVE", b"fmt ", 16, 1, 1, rate,
        rate * 2, 2, 16, b"data", len(pcm),
    )
    return hdr + pcm


def derive_stt_url(llm_url: str) -> str:
    """Map an OpenAI-compatible chat-completions URL to its transcriptions URL."""
    u = urlsplit(llm_url)
    path = (u.path or "").rstrip("/")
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
        if isinstance(text, str) and text.strip():
            return True, text.strip().encode("utf-8")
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
            rid, b64url, b64key, rate_s = line[len("<<STTBEGIN "):].split(" ", 3)
            url = b64d(b64url).decode("utf-8", "replace")
            key = b64d(b64key).decode("utf-8", "replace")
            rate = int(rate_s) if rate_s.isdigit() else 16000
            STT_SESSIONS[rid] = {"url": url, "key": key, "rate": rate, "pcm": bytearray()}
            print("[bridge] stt begin %s rate=%d" % (rid, rate), file=sys.stderr, flush=True)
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
            if mock:
                ok, payload = True, stt_mock_text.encode("utf-8")
            else:
                ok, payload = do_stt(sess["url"], stt_key or sess["key"], pcm, rate, stt_model, stt_url=stt_url)
            print("[bridge] stt %s %.2fs %d bytes -> %s (%s)" % (
                rid, dur, len(pcm), "OK" if ok else "ERR",
                payload.decode("utf-8", "replace")[:80]), file=sys.stderr, flush=True)
        out = "\n<<STTRESP %s %s %s\n" % (rid, "OK" if ok else "ERR", b64e(payload))
        ser.write(out.encode("ascii"))
        ser.flush()
        return True
    return False


def handle_line(line: str, mock: bool, ser: serial.Serial, stream: bool = True,
                stt_model: str = "whisper-1", stt_url: str = "", stt_key: str = "",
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
    ap.add_argument("--stt-model", default="whisper-1", help="speech-to-text model for /audio/transcriptions")
    ap.add_argument("--stt-url", default="", help="override the STT endpoint URL (default: derive from chat URL)")
    ap.add_argument("--stt-key", default="", help="API key for the STT endpoint (default: use the device LLM key)")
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
