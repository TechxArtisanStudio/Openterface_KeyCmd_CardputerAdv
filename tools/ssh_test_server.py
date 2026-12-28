#!/usr/bin/env python3
"""Local test SSH server for verifying the Cardputer KeyMod Companion
SSH client end-to-end over the KeyMod BLE-Eth tunnel.

Password auth ("bench" / "pw123" by default), one interactive shell that
echoes input and answers a few canned commands. Not a real shell.

Usage: .venv/bin/python tools/ssh_test_server.py [bind] [port] [user] [pass]
"""
import socket
import sys
import threading
import time

import paramiko

BIND = sys.argv[1] if len(sys.argv) > 1 else "0.0.0.0"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 2222
USER = sys.argv[3] if len(sys.argv) > 3 else "bench"
PASS = sys.argv[4] if len(sys.argv) > 4 else "pw123"
PROMPT = b"bench@ssh-test:~$ "


def log(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


def run_shell(chan):
    time.sleep(0.1)
    chan.sendall(b"\r\nWelcome to ssh-test (fake shell for tunnel testing)\r\n" + PROMPT)
    line = b""
    while True:
        data = chan.recv(256)
        if not data:
            break
        for b in data:
            c = bytes([b])
            if b in (0x0D, 0x0A):
                chan.sendall(b"\r\n")
                cmd = line.strip().decode("utf-8", "replace")
                log("cmd:", repr(cmd))
                line = b""
                if cmd in ("exit", "logout"):
                    chan.sendall(b"logout\r\n")
                    chan.close()
                    return
                elif cmd == "":
                    pass
                elif cmd == "uname" or cmd == "uname -a":
                    chan.sendall(b"Linux ssh-test 6.8.0-test #1 SMP x86_64 GNU/Linux\r\n")
                elif cmd == "whoami":
                    chan.sendall(b"bench\r\n")
                elif cmd == "id":
                    chan.sendall(b"uid=1000(bench) gid=1000(bench) groups=1000(bench)\r\n")
                elif cmd.startswith("echo "):
                    chan.sendall(cmd[5:].encode() + b"\r\n")
                elif cmd == "pwd":
                    chan.sendall(b"/home/bench\r\n")
                elif cmd == "tty":
                    chan.sendall(b"not a tty (fake)\r\n")
                else:
                    chan.sendall(cmd.encode() + b": not found\r\n")
                chan.sendall(PROMPT)
            elif b in (0x08, 0x7F):
                if line:
                    line = line[:-1]
                    chan.sendall(b"\b \b")
            elif b == 0x03:
                line = b""
                chan.sendall(b"^C\r\n" + PROMPT)
            elif b == 0x04:
                if not line:
                    chan.sendall(b"logout\r\n")
                    chan.close()
                    return
            elif b >= 0x20:
                line += c
                chan.sendall(c)


class Server(paramiko.ServerInterface):
    def __init__(self):
        self.events = []

    def get_allowed_auths(self, username):
        return "password"

    def check_auth_password(self, username, password):
        ok = username == USER and password == PASS
        log(f"auth user={username!r} pass-ok={ok}")
        return paramiko.AUTH_SUCCESSFUL if ok else paramiko.AUTH_FAILED

    def check_channel_request(self, kind, chanid):
        log(f"channel request kind={kind} id={chanid}")
        if kind == "session":
            return paramiko.OPEN_SUCCEEDED
        return paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED

    def check_channel_pty_request(self, channel, term, width, height, pixelwidth, pixelheight, modes):
        log(f"pty term={term!r} {width}x{height}")
        return True

    def check_channel_shell_request(self, channel):
        log("shell request")
        threading.Thread(target=run_shell, args=(channel,), daemon=True).start()
        return True

    def check_channel_exec_request(self, channel, command):
        log("exec request", command)
        return False


def handle(client, addr):
    log("tcp connection from", addr)
    key = paramiko.RSAKey.generate(2048)
    t = paramiko.Transport(client)
    t.add_server_key(key)
    srv = Server()
    try:
        t.start_server(server=srv)
        log("kex done:", t.remote_version, "cipher:", t.local_cipher, "mac:", t.local_mac)
        while t.is_active():
            time.sleep(0.2)
    except Exception as e:  # noqa
        log("transport error:", repr(e))
    finally:
        try:
            t.close()
        except Exception:
            pass
        client.close()
        log("connection closed")


def main():
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind((BIND, PORT))
    s.listen(4)
    log(f"listening on {BIND}:{PORT} user={USER} pass={PASS}")
    while True:
        c, a = s.accept()
        threading.Thread(target=handle, args=(c, a), daemon=True).start()


if __name__ == "__main__":
    main()
