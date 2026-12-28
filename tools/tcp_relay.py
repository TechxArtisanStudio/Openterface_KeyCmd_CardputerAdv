#!/usr/bin/env python3
"""Tiny TCP relay used on the bench to expose a real sshd that the KeyMod
BLE-Eth tunnel cannot reach directly (the KeyMod ECM link only reaches the
host-side ECM address).

  python3 tools/tcp_relay.py <listen_port> <target_host> <target_port>

e.g. python3 tools/tcp_relay.py 2223 10.0.0.10 22
Exposes a real OpenSSH sshd on the host ECM address at the relay port.
Logs connection open/close/data totals with timestamps to stdout.
"""
import socket, sys, threading, time

LPORT = int(sys.argv[1]); THOST = sys.argv[2]; TPORT = int(sys.argv[3])

def log(*a):
    print("%.1f" % time.time(), *a, flush=True)

def pipe(a, b, tag, cid):
    n = 0
    try:
        while True:
            d = a.recv(4096)
            if not d:
                log("cid=%d %s EOF after %d bytes" % (cid, tag, n)); break
            b.sendall(d); n += len(d)
    except OSError as e:
        log("cid=%d %s err %s after %d bytes" % (cid, tag, e, n))
    finally:
        try: b.shutdown(socket.SHUT_WR)
        except OSError: pass

cid_seq = 0
def handle(c, a):
    global cid_seq
    cid_seq += 1; cid = cid_seq
    try:
        u = socket.create_connection((THOST, TPORT), timeout=5)
        u.settimeout(None)   # create_connection's timeout would otherwise abort idle sessions
        c.settimeout(None)
    except OSError as e:
        log("cid=%d upstream fail %s" % (cid, e)); c.close(); return
    log("cid=%d open from %s" % (cid, a))
    threading.Thread(target=pipe, args=(c, u, "c->s", cid), daemon=True).start()
    threading.Thread(target=pipe, args=(u, c, "s->c", cid), daemon=True).start()

srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("0.0.0.0", LPORT)); srv.listen(8)
log("listening 0.0.0.0:%d -> %s:%d" % (LPORT, THOST, TPORT))
while True:
    c, a = srv.accept()
    threading.Thread(target=handle, args=(c, a), daemon=True).start()
