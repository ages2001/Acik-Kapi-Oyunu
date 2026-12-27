#!/usr/bin/env python3
"""stdrelay.py - connect stdin/stdout to a TCP port (for QEMU's guestfwd=...-cmd:)

by the Retro Driver Consortium (initial development: ages2001)

    -nic user,restrict=on,guestfwd=tcp:10.0.2.100:3128-cmd:python3 tools/stdrelay.py HOST PORT

QEMU starts the command once per connection the guest opens to the forwarded
address, so the guest can hold many connections to the one host service it
is allowed to reach (a "tcp:HOST:PORT" forward target is a single stream).

With REX_RELAY_LOG=<file> in the environment each connection leaves one line
when it ends: start time, the first line the guest sent (for a proxy:
"CONNECT host:port ..."), seconds until the service's first byte, bytes up
and down, seconds the connection lived.  That shows whether a slow page
waits for the service or for the guest.

With REX_RELAY_DUMP=<directory> what went up and what came down is kept in
<directory>/HHMMSS-PID.up and .down (a TLS handshake that a server does not
answer can be read there).
"""
import os
import socket
import sys
import threading
import time


def main():
    log = os.environ.get("REX_RELAY_LOG")
    t0 = time.time()
    dump = os.environ.get("REX_RELAY_DUMP")
    df = [None, None]
    if dump:
        n = os.path.join(dump, time.strftime("%H%M%S", time.localtime(t0)) + "-%d" % os.getpid())
        df = [open(n + ".up", "wb", 0), open(n + ".down", "wb", 0)]
    st = {"first": b"", "up": 0, "down": 0, "t1": None}
    s = socket.create_connection((sys.argv[1], int(sys.argv[2])))

    def up():
        try:
            while True:
                d = os.read(0, 65536)
                if not d:
                    break
                if not st["up"]:
                    st["first"] = d.split(b"\r\n", 1)[0][:120]
                st["up"] += len(d)
                if df[0]:
                    df[0].write(d)
                s.sendall(d)
        except OSError:
            pass
        try:
            s.shutdown(socket.SHUT_WR)
        except OSError:
            pass

    threading.Thread(target=up, daemon=True).start()
    try:
        while True:
            d = s.recv(65536)
            if not d:
                break
            if st["t1"] is None:
                st["t1"] = time.time() - t0
            st["down"] += len(d)
            if df[1]:
                df[1].write(d)
            os.write(1, d)
    except OSError:
        pass
    if log:
        try:
            with open(log, "a") as fh:
                fh.write("%s %-60s first-byte %s up %d down %d lived %.1f\n" % (
                    time.strftime("%H:%M:%S", time.localtime(t0)), st["first"].decode("latin1"),
                    "%.2f" % st["t1"] if st["t1"] is not None else "never", st["up"], st["down"], time.time() - t0))
        except OSError:
            pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
