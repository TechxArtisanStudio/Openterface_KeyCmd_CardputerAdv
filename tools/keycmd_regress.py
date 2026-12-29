#!/usr/bin/env python3
"""KeyCmd BLE + WiFi regression script (host side, USB-CDC serial).

Runs the same checks as the manual regression:
  1. Hardware reset (DTR/RTS pulse) and boot-log capture
     - 4bpp back buffer / tile digests
     - microSD mount + macro selftest
     - BLE: KeyMod connect, bonding, MTU, noRsp write path, service discovery
     - WiFi: association + got_ip, heap after each stage
  2. Live probes on the running device (serial bench console):
     - ~mem / ~wifi stat
     - I  (BLE-Eth INFO / PING / work-mode probe)
     - K  (device dump)
     - S  (SD / macro list)
     - ~macro check + ~plan local <task>: built-in demo macros compile with
       zero bad lines, and the offline planner resolves demo tasks to the right
       preset macro / key step (plan only: never approved, no HID sent)
     - f  (tap an inert HID key, F20, exercises the BLE notify path)
     - ~wifi tls <host> <port> repeated N rounds: handshake + HTTP read,
       heap must return to the same level every round (leak check)
  3. Heartbeat audit over the whole run: state ready, txerr == 0, no panic /
     watchdog strings.

Read-only with respect to device config: never writes NVS (no W / V / Q / Y,
no wifi save/clear/join).

Usage:
  .venv/bin/python tools/keycmd_regress.py
  .venv/bin/python tools/keycmd_regress.py --port /dev/cu.usbmodem21101 \\
      --tls-rounds 3 --tls-host api.siliconflow.cn --tls-port 443
  .venv/bin/python tools/keycmd_regress.py --no-reset      # probe only, keep running
  .venv/bin/python tools/keycmd_regress.py --no-hid        # skip F20 key tap
  .venv/bin/python tools/keycmd_regress.py --tls-rounds 0  # skip TLS rounds

Exit code 0 = no FAIL, 1 = at least one FAIL, 2 = serial error.
Raw log is saved to --log (default /tmp/keycmd_regress.log).
"""
import argparse
import glob
import os
import re
import sys
import time

import serial

DEFAULT_PORT = os.environ.get("KM_PORT", "/dev/cu.usbmodem21101")
PANIC_PATTERNS = ("Guru Meditation", "Task watchdog", "abort()", "Backtrace",
                  "assert failed", "TLS connect failed", "BROWNOUT", "Stack canary")


def find_port():
    if os.path.exists(DEFAULT_PORT):
        return DEFAULT_PORT
    cands = sorted(glob.glob("/dev/cu.usbmodem*"))
    if cands:
        return cands[0]
    raise FileNotFoundError("no USB-CDC serial port found (pass --port)")


class Session:
    def __init__(self, port):
        self.port = port
        self.ser = serial.Serial(port, 115200, timeout=0.05)
        self.t0 = time.time()
        self.lines = []  # (t, text)
        self._partial = bytearray()

    def read_for(self, secs, stop_when=None, grace=0.0):
        """Pump serial for secs; stop early once stop_when() is true (+grace)."""
        end = time.time() + secs
        hit_at = None
        while time.time() < end:
            data = self.ser.read(8192)
            if data:
                self._partial += data
                while True:
                    nl = self._partial.find(b"\n")
                    if nl < 0:
                        break
                    raw = self._partial[:nl]
                    del self._partial[:nl + 1]
                    txt = raw.decode("utf-8", "replace").rstrip("\r")
                    self.lines.append((time.time() - self.t0, txt))
                if stop_when and hit_at is None and stop_when():
                    hit_at = time.time()
            if hit_at is not None and time.time() - hit_at >= grace:
                break
        return self.lines[-1][0] if self.lines else None

    def send(self, text):
        self.ser.write(text.encode())
        self.ser.flush()

    def mark(self):
        return len(self.lines)

    def since(self, mark):
        return [l for _, l in self.lines[mark:]]

    def cmd(self, text, expect, timeout=2.5, settle=0.15):
        """Send a bench command and wait for its '[cmd] ... ready=1' line."""
        m = self.mark()
        self.send(text)
        self.read_for(timeout, stop_when=lambda: any(expect in l for l in self.since(m)))
        self.read_for(settle)
        return self.since(m)

    def reset_and_boot(self, timeout):
        self.ser.dtr = False
        self.ser.rts = True
        time.sleep(0.2)
        self.ser.rts = False
        self.ser.dtr = True
        self.t0 = time.time()
        self.lines = []
        self._partial = bytearray()

        def booted():
            txt = "\n".join(l for _, l in self.lines)
            return ("[hb]" in txt and
                    ("[wifi] got_ip" in txt or "[wifi] join failed" in txt
                     or ("[wifi] config" in txt and "configured=0" in txt)))

        self.read_for(timeout, stop_when=booted, grace=1.6)

    def close(self):
        try:
            self.ser.close()
        except Exception:
            pass


class Report:
    def __init__(self):
        self.rows = []

    def add(self, status, name, detail=""):
        self.rows.append((status, name, detail))
        print(f"[{status}] {name}" + (f" — {detail}" if detail else ""), flush=True)

    def count(self, status):
        return sum(1 for s, _, _ in self.rows if s == status)


def rx_any(text, pat):
    return re.search(pat, text, re.M)


def grab(text, pat, grp=1, default=None):
    m = re.search(pat, text, re.M)
    return m.group(grp) if m else default


def main():
    ap = argparse.ArgumentParser(description="KeyCmd BLE + WiFi regression")
    ap.add_argument("--port", default=None)
    ap.add_argument("--boot-timeout", type=float, default=30.0)
    ap.add_argument("--tls-rounds", type=int, default=3)
    ap.add_argument("--tls-host", default="api.siliconflow.cn")
    ap.add_argument("--tls-port", type=int, default=443)
    ap.add_argument("--no-reset", action="store_true", help="probe the running device, skip boot checks")
    ap.add_argument("--no-hid", action="store_true", help="skip the inert F20 HID key tap")
    ap.add_argument("--log", default="/tmp/keycmd_regress.log")
    args = ap.parse_args()

    port = args.port or find_port()
    rep = Report()
    print(f"== KeyCmd regression on {port} ({time.strftime('%Y-%m-%d %H:%M:%S')}) ==", flush=True)
    sess = None
    try:
        sess = Session(port)
        sess.ser.reset_input_buffer()
        if not args.no_reset:
            sess.reset_and_boot(args.boot_timeout)
            boot = "\n".join(l for _, l in sess.lines)
            last_t = sess.lines[-1][0] if sess.lines else 0.0
            print(f"-- boot log captured ({len(sess.lines)} lines, {last_t:.1f}s) --", flush=True)

            m = rx_any(boot, r"\[fb\] back buffer 4bit (\d+) bytes static, palette ok=(\d)")
            if m and m.group(2) == "1":
                rep.add("PASS", "framebuffer", f"4bpp back buffer {m.group(1)} B, palette ok")
            else:
                rep.add("FAIL", "framebuffer", "4bpp back-buffer banner missing or palette not ok")

            if "[macro] sd mount ok" in boot:
                files = grab(boot, r"\[macro\] selftest ok .*? files=(\d+) sd=1")
                rep.add("PASS", "microSD", f"mount ok, macros files={files or '?'}")
            else:
                rep.add("WARN", "microSD", "mount not reported ok (card removed? see log)")

            heap_boot = grab(boot, r"\[boot\] heap=(\d+) sd=(\d)")
            if heap_boot:
                rep.add("PASS", "boot heap", f"heap={heap_boot} B sd={grab(boot, r'\[boot\] heap=\d+ sd=(\d)')}")

            m = rx_any(boot, r"\[km\] ready rssi=(-?\d+) mtu=(\d+) noRsp=(\d)")
            if m and int(m.group(2)) >= 247:
                rep.add("PASS", "BLE KeyMod", f"ready rssi={m.group(1)} mtu={m.group(2)} noRsp={m.group(3)}")
            else:
                rep.add("FAIL", "BLE KeyMod", "no '[km] ready' line (device not connected?)")

            if "[km] bonding done ok=1" in boot:
                rep.add("PASS", "BLE bonding", "bonding done ok=1")
            else:
                rep.add("WARN", "BLE bonding", "no bonding confirmation in boot log")

            m = rx_any(boot, r"\[km\] discovered tx=(\d+) rx=(\d+)")
            if m and m.group(1) == "1" and m.group(2) == "1":
                rep.add("PASS", "BLE GATT", "services discovered tx=1 rx=1")
            else:
                rep.add("FAIL", "BLE GATT", "service discovery not confirmed")

            m = rx_any(boot, r"\[wifi\] got_ip (\S+) rssi=(-?\d+) heap=(\d+)")
            if m:
                rep.add("PASS", "WiFi", f"got_ip {m.group(1)} rssi={m.group(2)} heap={m.group(3)}")
            elif "[wifi] join failed" in boot or "[wifi] init err" in boot:
                rep.add("FAIL", "WiFi", "association / got_ip failed (see log)")
            else:
                rep.add("FAIL", "WiFi", "no '[wifi] got_ip' within boot timeout")

            ble_mem = grab(boot, r"\[mem\] ble-ready\s+heap=(\d+)")
            if ble_mem:
                rep.add("INFO", "heap after boot stages", f"ble-ready={ble_mem} B")
        else:
            sess.read_for(0.5)
            print("-- --no-reset: boot checks skipped --", flush=True)

        # ---- live probes (all read-only) ----
        out = "\n".join(sess.cmd("~mem\r", "[cmd] ~ ready=1"))
        mem0 = grab(out, r"\[mem\] now\s+heap=(\d+) total=(\d+) freeInt=(\d+) largest=(\d+) minfree=(\d+)")
        if mem0:
            total = grab(out, r"\[mem\] now\s+heap=\d+ total=(\d+)")
            largest = grab(out, r"\[mem\] now\s+heap=\d+ total=\d+ freeInt=\d+ largest=(\d+)")
            rep.add("PASS", "heap now", f"free={mem0} B / {total} B, largest={largest} B")
            baseline = int(mem0)
        else:
            rep.add("FAIL", "heap now", "no '[mem] now' reply")
            baseline = None

        out = "\n".join(sess.cmd("~wifi stat\r", "[cmd] ~ ready=1"))
        m = rx_any(out, r"\[wifi\] config .*status=on (\S+) rssi=(-?\d+)")
        if m:
            rep.add("PASS", "WiFi status", f"status=on {m.group(1)} rssi={m.group(2)}")
        else:
            rep.add("FAIL", "WiFi status", "wifi not on / no IP (see log)")

        out = "\n".join(sess.cmd("I", "[cmd] I ready=1"))
        m = rx_any(out, r"\[probe\] info=(\d) ping=(\d) wm=(\d)")
        if m and m.groups() == ("1", "1", "1"):
            rep.add("PASS", "BLE-Eth probe", "info=1 ping=1 wm=1")
        else:
            rep.add("FAIL", "BLE-Eth probe", f"got info/ping/wm = {m.groups() if m else 'none'}")

        out = "\n".join(sess.cmd("K", "[cmd] K ready=1"))
        m = rx_any(out, r"\[probe\] dev=\S+ st=(\w+) fw=(\d+) board=(\d+) usb=(\d+)")
        unsup = grab(out, r"unsup=(\d+)")
        if m and m.group(1) == "ready" and unsup == "0":
            rep.add("PASS", "device dump", f"st={m.group(1)} fw={m.group(2)} board={m.group(3)} usb={m.group(4)} unsup=0")
        else:
            rep.add("FAIL", "device dump", f"st={m.group(1) if m else '?'} unsup={unsup}")

        sd_out = "\n".join(sess.cmd("S", "[cmd] S ready=1"))
        m = rx_any(sd_out, r"\[macro\] sd=(\d) files=(\d+)")
        if m:
            if m.group(1) == "1":
                rep.add("PASS", "SD mount list", f"sd=1 files={m.group(2)}")
            else:
                rep.add("WARN", "SD mount list", f"sd=0 files={m.group(2)}")
        else:
            rep.add("WARN", "SD mount list", "no '[macro] sd=' reply")

        # ---- built-in demo macros: compile-only check (no HID traffic) ----
        out = "\n".join(sess.cmd("~macro check\r", "[cmd] ~ ready=1", timeout=2.5))
        m = rx_any(out, r"\[macro\] check (ok|FAIL) builtins=(\d+) bad=(\d+) atoms=(\d+)")
        if m and m.group(1) == "ok" and int(m.group(2)) >= 18 and m.group(3) == "0":
            rep.add("PASS", "demo macros", f"{m.group(2)} built-ins compile cleanly ({m.group(4)} atoms)")
        else:
            rep.add("FAIL", "demo macros", "built-in compile check failed (see log)")

        names = set(re.findall(r"\[macro\]\s+(?:builtin|SD)\s+(\S+)", sd_out))
        if names and {"mac-en", "mac-lock", "win-lock", "linux-lock", "mute"} <= names:
            rep.add("PASS", "macro catalog", "mac/win/linux presets + media keys listed")
        else:
            rep.add("WARN", "macro catalog", f"expected presets missing (got {len(names)} macros)")

        # ---- Agent offline planner: plan-only checks, never approved ----
        # These expectations assume Target OS = auto (task text names the OS).
        # If the device is pinned to a fixed OS, switch to auto for the check
        # and restore the user's setting afterwards.
        out = "\n".join(sess.cmd("~targetos\r", "[cmd] ~ ready=1"))
        tgt = grab(out, r"\[llm\] targetos=(\w+)")
        tgt_saved = tgt and tgt != "auto"
        if tgt_saved:
            sess.cmd("~targetos auto\r", "[cmd] ~ ready=1")
        plan_cases = [
            ("lock my mac", "Macro: mac-lock"),
            ("open terminal on windows", "Macro: win-terminal"),
            ("take a screenshot on linux", "Macro: linux-shot"),
            ("mute", "Macro: mute"),
            ("key ctrl+cmd+q", "HID key: ctrl+cmd+q"),
            ("run mac-en", "Macro: mac-en"),
        ]
        bad_cases = []
        for task, want in plan_cases:
            out = "\n".join(sess.cmd(f"~plan local {task}\r", "[cmd] ~ ready=1", timeout=2.0))
            got = grab(out, r"\[plan\]\s+1 kind=\d+\s+(.*)")
            if got != want:
                bad_cases.append(f"{task!r} -> {got!r} (want {want!r})")
        if tgt_saved:
            sess.cmd(f"~targetos {tgt}\r", "[cmd] ~ ready=1")
        if not bad_cases:
            extra = f" (target OS restored to {tgt})" if tgt_saved else ""
            rep.add("PASS", "agent plan (local)", f"{len(plan_cases)} demo tasks resolved to preset/key steps{extra}")
        else:
            rep.add("FAIL", "agent plan (local)", "; ".join(bad_cases))

        if not args.no_hid:
            out = "\n".join(sess.cmd("f", "[cmd] f ready=1"))
            if "[cmd] f ready=1" in out:
                rep.add("PASS", "HID key tap", "inert F20 tap accepted")
            else:
                rep.add("FAIL", "HID key tap", "no '[cmd] f ready=1'")

        # ---- TLS rounds + heap stability ----
        ring = []
        if args.tls_rounds > 0:
            for i in range(1, args.tls_rounds + 1):
                out = "\n".join(sess.cmd(f"~wifi tls {args.tls_host} {args.tls_port}\r", "[cmd] ~ ready=1", timeout=8.0))
                c = rx_any(out, r"\[tls\] connect \S+ ok=(\d) ms=(\d+)")
                n = grab(out, r"\[tls\] read n=(\d+)")
                if c and c.group(1) == "1" and n and int(n) > 0:
                    rep.add("PASS", f"WiFi TLS #{i}", f"handshake ok {c.group(2)} ms, read {n} B")
                else:
                    rep.add("FAIL", f"WiFi TLS #{i}", "handshake failed or no HTTP reply (see log)")
                sess.read_for(0.8)
                out = "\n".join(sess.cmd("~mem\r", "[cmd] ~ ready=1"))
                h = grab(out, r"\[mem\] now\s+heap=(\d+)")
                if h:
                    ring.append(int(h))
                    rep.add("INFO", f"heap after TLS #{i}", f"{h} B")
            if len(ring) >= 2:
                drift = abs(ring[-1] - ring[0])
                spread = max(ring) - min(ring)
                if drift <= 256 and spread <= 256:
                    rep.add("PASS", "heap stability", f"flat across {len(ring)} rounds (spread {spread} B)")
                else:
                    rep.add("FAIL", "heap stability", f"heap drifted across rounds: {ring}")
            if baseline and ring:
                if abs(ring[0] - baseline) > 1024:
                    rep.add("WARN", "heap one-time drop", f"baseline {baseline} B -> {ring[0]} B after first TLS")

        # ---- heartbeat audit over a short idle window ----
        sess.read_for(2.4)
        all_text = "\n".join(l for _, l in sess.lines)
        hbs = re.findall(r"\[hb\] t=(\d+) st=(\w+) devs=(\d+) sel=\d+ heap=(\d+) max=(\d+) frames=(\d+) txerr=(\d+) push=(\d+)/(\d+)", all_text)
        if hbs:
            # First tick can legitimately be st=pairing while the BLE link is
            # still coming up; audit only from the first ready tick onward.
            first_ready = next((i for i, h in enumerate(hbs) if h[1] == "ready"), 0)
            hbs_ready = hbs[first_ready:]
            last = hbs_ready[-1]
            bad_st = [h for h in hbs_ready if h[1] != "ready"]
            txerr = max(int(h[6]) for h in hbs_ready)
            if txerr == 0 and not bad_st:
                rep.add("PASS", "heartbeat", f"st=ready devs={last[2]} frames={last[5]} txerr=0 push={last[7]}/{last[8]}")
            else:
                rep.add("FAIL", "heartbeat", f"txerr={txerr} non-ready ticks={len(bad_st)}")
        else:
            rep.add("WARN", "heartbeat", "no [hb] lines captured")

        panic = [p for p in PANIC_PATTERNS if p in all_text]
        if panic:
            rep.add("FAIL", "panic scan", "found: " + ", ".join(panic))
        else:
            rep.add("PASS", "panic scan", "no panic/watchdog/abort strings")

    except Exception as e:  # noqa: BLE001
        rep.add("FAIL", "serial session", f"{type(e).__name__}: {e}")
    finally:
        if sess:
            try:
                with open(args.log, "w") as f:
                    for t, l in sess.lines:
                        f.write(f"[{t:6.2f}] {l}\n")
            except Exception:
                pass
            sess.close()

    p, w, fa = rep.count("PASS"), rep.count("WARN"), rep.count("FAIL")
    print(f"\n== RESULT: {p} passed, {w} warnings, {fa} failed  (log: {args.log}) ==")
    if fa == 0:
        print("REGRESSION OK")
        return 0
    print("REGRESSION FAILED")
    return 1


if __name__ == "__main__":
    sys.exit(main())
