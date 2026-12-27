#!/usr/bin/env python3
"""vmtest.py - install and run a REX package inside a real legacy Windows VM

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/vmtest.py --image DISK.vhd --pkg PKGDIR --work DIR
                            [--os w9x|nt] [--set key=value ...] [--swf FILE]
                            [--cpu coreduo] [--mem 64] [--ahci] [--minutes 12]
                            [--keys "SECONDS:KEYS" ...]

Never touches DISK.vhd: it is converted to DIR/disk.raw, and only the copy is
modified.  Into the copy's first FAT partition goes C:\\REXT\\ with

    PKG\\         the package folder (REXSETUP.EXE + REXPKG.INI + payload)
    REXTDRV.EXE   the in-guest test driver (build/build.sh test)
    REXTEST.INI   its settings ([test] Package/InstDir/AppId/Run/Args/Reboot)
    REXTEST.SWF   optional test movie

Windows 9x starts the driver from WIN.INI run=.  NT guests (whose WIN.INI
[windows] section lives in the registry) are driven with --keys: QMP key
presses sent at the given second, e.g. "40:<ctrl-alt-delete>" "50:<ret>"
"70:<alt-f>r" "75:C:\\REXT\\REXTDRV.EXE<ret>".

The guest is screen-dumped every 15 s into DIR/shots/; when the time is up
QEMU is stopped and C:\\REXT\\RESULT.TXT is printed from the disk copy.
"""
import argparse
import json
import os
import shutil
import socket
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

SHIFTED = {'~': 'grave_accent', '!': '1', '@': '2', '#': '3', '$': '4', '%': '5',
           '^': '6', '&': '7', '*': '8', '(': '9', ')': '0', '_': 'minus', '+': 'equal',
           '{': 'bracket_left', '}': 'bracket_right', '|': 'backslash', ':': 'semicolon',
           '"': 'apostrophe', '<': 'comma', '>': 'dot', '?': 'slash'}
PLAIN = {'`': 'grave_accent', '-': 'minus', '=': 'equal', '[': 'bracket_left',
         ']': 'bracket_right', '\\': 'backslash', ';': 'semicolon', "'": 'apostrophe',
         ',': 'comma', '.': 'dot', '/': 'slash', ' ': 'spc'}


def screen_sig(png):
    """a coarse signature of a screen shot (32x24 grey levels)"""
    from PIL import Image
    im = Image.open(png).convert("L").resize((32, 24))
    return list(im.tobytes())


def sig_close(a, b):
    return len(a) == len(b) and sum(abs(x - y) for x, y in zip(a, b)) / len(a) < 6.0


def part_offset(raw):
    with open(raw, "rb") as fh:
        mbr = fh.read(512)
    lba = struct.unpack_from("<I", mbr, 446 + 8)[0]
    return lba * 512


class Mt:
    def __init__(self, raw):
        self.img = "%sages2001%d" % (raw, part_offset(raw))
        self.env = dict(os.environ, MTOOLS_SKIP_CHECK="1", MTOOLS_NO_VFAT="0")

    def run(self, *a, check=True, capture=False):
        return subprocess.run(["m" + a[0], "-i", self.img] + list(a[1:]), env=self.env,
                              check=check, capture_output=capture)

    def put(self, src, dst):
        self.run("copy", "-o", "-s", src, dst)

    def get_text(self, path):
        r = self.run("type", path, check=False, capture=True)
        return r.stdout.decode("latin1") if r.returncode == 0 else None


class Qmp:
    def __init__(self, path):
        for _ in range(100):
            try:
                self.s = socket.socket(socket.AF_UNIX)
                self.s.connect(path)
                break
            except OSError:
                time.sleep(0.2)
        self.f = self.s.makefile("rwb", buffering=0)
        self.f.readline()
        self.cmd("qmp_capabilities")

    def cmd(self, name, **args):
        msg = {"execute": name}
        if args:
            msg["arguments"] = args
        self.f.write((json.dumps(msg) + "\r\n").encode())
        while True:
            line = json.loads(self.f.readline())
            if "return" in line or "error" in line:
                return line

    def keys(self, seq):
        """seq: text with <name> / <mod-name> chords, e.g. 'abc<ret><alt-f>'"""
        i = 0
        while i < len(seq):
            if seq[i] == "<":
                j = seq.index(">", i)
                chord = seq[i + 1:j].split("-")
                i = j + 1
                ks = [{"ctrl": "ctrl", "alt": "alt", "shift": "shift"}.get(k, k) for k in chord]
            else:
                c = seq[i]
                i += 1
                if c.isalpha():
                    ks = ["shift", c.lower()] if c.isupper() else [c]
                elif c.isdigit():
                    ks = [c]
                elif c in SHIFTED:
                    ks = ["shift", SHIFTED[c]]
                else:
                    ks = [PLAIN[c]]
            self.cmd("send-key", keys=[{"type": "qcode", "data": k} for k in ks])
            time.sleep(float(os.environ.get("REX_KEYDELAY", "0.12")))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--image", required=True)
    ap.add_argument("--pkg", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--os", default="w9x", choices=("w9x", "nt"))
    ap.add_argument("--set", action="append", default=[])
    ap.add_argument("--swf")
    ap.add_argument("--file", action="append", default=[],
                    help="LOCAL:NAME - extra file copied to C:\\REXT\\NAME")
    ap.add_argument("--cpu", default="coreduo")
    ap.add_argument("--mem", type=int, default=64)
    ap.add_argument("--smp", type=int, default=1)
    ap.add_argument("--ahci", action="store_true")
    ap.add_argument("--minutes", type=float, default=12)
    ap.add_argument("--gdb", type=int, default=0, metavar="PORT",
                    help="start QEMU with its gdb stub on tcp::PORT (attach with gdb: target remote :PORT)")
    ap.add_argument("--keys", action="append", default=[])
    ap.add_argument("--memsave", action="append", default=[], metavar="SEC:HEXADDR:SIZE:FILE[:HEXBYTES]",
                    help="SEC seconds after the start, save SIZE bytes of guest virtual memory at "
                         "HEXADDR (as the CPU sees it at that moment) to WORK/FILE - e.g. the stack "
                         "of a program that sits in a crash dialog.  The first one given is tried "
                         "every second until it can be read; then the guest is paused and all are "
                         "saved (unmapped pages as zeros).  HEXBYTES on the first one: its first page "
                         "must also contain these bytes (e.g. the PE time stamp of the program's EXE at "
                         "00400000, where every Win32 process has its own EXE)")
    ap.add_argument("--on-screen", action="append", default=[], metavar="REF.png=KEYS",
                    help="whenever the guest screen looks like REF.png, send KEYS "
                         "(parts separated by '|'; a number is a pause in seconds), e.g. "
                         "logon.png=<ctrl-alt-delete>|12|<ret>  - for guests that must "
                         "be logged on again after every reboot")
    ap.add_argument("--reuse", action="store_true",
                    help="boot the existing WORK/disk.raw again (an earlier run already "
                         "installed the package): no image conversion, no package copy")
    ap.add_argument("--put", action="append", default=[],
                    help="LOCAL:C:\\PATH - copy a file into the disk before booting (with --reuse: "
                         "replace installed files)")
    ap.add_argument("--disk2",
                    help="RAW disk image attached as the second IDE disk (D: on the guest); "
                         "its first FAT partition must already exist (tools/mkfatdisk.py)")
    ap.add_argument("--pkg-on-d", action="store_true",
                    help="put the package on --disk2 as D:\\PKG (for packages bigger than "
                         "the system disk's free space) and point Package= at it")
    ap.add_argument("--net-proxy", action="store_true",
                    help="give the guest a network card (--nic model) whose only way out is "
                         "10.0.2.100:3128, forwarded to the host's HTTPS proxy ($HTTPS_PROXY): "
                         "QEMU user networking with restrict=on, so no direct connections")
    ap.add_argument("--nic", default="rtl8139")
    ap.add_argument("--fetch", action="append", default=[],
                    help="C:\\REXT\\NAME to copy back into --work after the run")
    a = ap.parse_args()

    os.makedirs(a.work, exist_ok=True)
    shots = os.path.join(a.work, "shots")
    shutil.rmtree(shots, ignore_errors=True)
    os.makedirs(shots)
    raw = os.path.join(a.work, "disk.raw")
    if not a.reuse:
        fmt = "vpc" if a.image.lower().endswith(".vhd") else "raw"
        subprocess.run(["qemu-img", "convert", "-f", fmt, "-O", "raw", a.image, raw], check=True)

    mt = Mt(raw)
    for pf in a.put:
        src, _, dst = pf.partition(":")
        rel = dst.split(":", 1)[-1].lstrip("\\").replace("\\", "/")
        parts = rel.split("/")[:-1]
        for k in range(1, len(parts) + 1):          # the folders may not exist yet (before an install)
            mt.run("md", "::/" + "/".join(parts[:k]), check=False, capture=True)
        mt.put(src, "::/" + rel)
    if a.reuse:
        mt.run("del", "::/REXT/RESULT.TXT", check=False)
    mt.run("md", "::/REXT", check=False)
    if not a.reuse:
        if a.pkg_on_d:
            m2 = Mt(a.disk2)
            m2.run("deltree", "::/PKG", check=False)
            m2.put(a.pkg, "::/PKG")
        else:
            mt.put(a.pkg, "::/REXT/PKG")
    mt.put(os.path.join(ROOT, "build", "obj", "test", "REXTDRV.exe"), "::/REXT/REXTDRV.EXE")
    ini = {"Package": "D:\\PKG" if a.pkg_on_d else "C:\\REXT\\PKG", "Reboot": "1"}
    for kv in a.set:
        k, _, v = kv.partition("=")
        ini[k] = v
    tini = os.path.join(a.work, "REXTEST.INI")
    with open(tini, "w", newline="\r\n") as fh:
        fh.write("[test]\n" + "".join("%s=%s\n" % kv for kv in ini.items()))
    mt.put(tini, "::/REXT/REXTEST.INI")
    if a.swf:
        mt.put(a.swf, "::/REXT/REXTEST.SWF")
    for fl in a.file:
        src, _, name = fl.rpartition(":")
        mt.put(src, "::/REXT/" + name)
    if a.os == "nt":
        # NT 4.0 / 2000 / XP: a launcher in the All Users Startup folder runs
        # at every logon.
        bat = os.path.join(a.work, "REXTGO.BAT")
        with open(bat, "w", newline="\r\n") as fh:
            fh.write("@C:\\REXT\\REXTDRV.EXE\n")
        for d in ("::/Documents and Settings/All Users/Start Menu/Programs/Startup",
                  "::/WINNT/Profiles/All Users/Start Menu/Programs/Startup",
                  "::/WINNT4/Profiles/All Users/Start Menu/Programs/Startup"):
            if mt.run("dir", d, check=False, capture=True).returncode == 0:
                mt.put(bat, d + "/REXTGO.BAT")
        # NT 3.x (Program Manager): no Startup folder, but Program Manager
        # honours WIN.INI [windows] run= at every logon.  Set it to the driver.
        for wd in ("::/WINNT31", "::/WINNT", "::/WINNT35", "::/WINNT351"):
            if mt.run("dir", wd + "/WIN.INI", check=False, capture=True).returncode != 0:
                continue
            txt = mt.get_text(wd + "/WIN.INI") or ""
            lines = txt.replace("\r\n", "\n").split("\n")
            out, in_win, done = [], False, False
            for ln in lines:
                low = ln.strip().lower()
                if low.startswith("[windows]"):
                    in_win = True; out.append(ln)
                    out.append("run=C:\\REXT\\REXTDRV.EXE"); done = True; continue
                if in_win and low.startswith("run="):
                    continue                     # drop an old run=
                out.append(ln)
            if not done:
                out = ["[windows]", "run=C:\\REXT\\REXTDRV.EXE"] + out
            p2 = os.path.join(a.work, "WIN.INI")
            with open(p2, "w", newline="\r\n") as fh:
                fh.write("\n".join(out))
            mt.put(p2, wd + "/WIN.INI")
            break
    if a.os == "w9x":
        win = mt.get_text("::/WINDOWS/WIN.INI")
        lines = win.replace("\r\n", "\n").split("\n")
        lines = ["run=C:\\REXT\\REXTDRV.EXE" if l.lower().startswith("run=") else l for l in lines]
        p = os.path.join(a.work, "WIN.INI")
        with open(p, "w", newline="\r\n") as fh:
            fh.write("\n".join(lines))
        mt.put(p, "::/WINDOWS/WIN.INI")

    sock = os.path.join(a.work, "qmp.sock")
    if os.path.exists(sock):
        os.remove(sock)
    if a.ahci:
        disk = ["-device", "ich9-ahci,id=ahci", "-drive", "file=%s,format=raw,if=none,id=hd0" % raw,
                "-device", "ide-hd,drive=hd0,bus=ahci.0"]
    else:
        disk = ["-drive", "file=%s,format=raw,if=ide,index=0,media=disk" % raw]
    if a.disk2:
        disk += ["-drive", "file=%s,format=raw,if=ide,index=1,media=disk" % a.disk2]
    if a.net_proxy:
        import urllib.parse
        pu = urllib.parse.urlparse(os.environ.get("HTTPS_PROXY", "http://127.0.0.1:3128"))
        # "-cmd:" starts the relay once per guest connection; a "tcp:HOST:PORT"
        # target is one stream for everything, which no proxy can serve
        disk += ["-nic", "user,model=%s,restrict=on,guestfwd=tcp:10.0.2.100:3128-cmd:python3 %s %s %d"
                 % (a.nic, os.path.join(HERE, "stdrelay.py"), pu.hostname or "127.0.0.1", pu.port or 3128)]
    else:
        disk += ["-nic", "none"]
    cmd = ["qemu-system-i386", "-M", "pc", "-m", str(a.mem), "-cpu", a.cpu, "-smp", str(a.smp),
           "-vga", "std", "-display", "none", "-rtc", "base=localtime", "-boot", "c",
           "-qmp", "unix:%s,server,nowait" % sock] + disk
    if a.gdb:
        cmd += ["-gdb", "tcp::%d" % a.gdb]
    log = open(os.path.join(a.work, "qemu.log"), "w")
    q = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT)
    qmp = Qmp(sock)
    keys = sorted(((float(k.split(":", 1)[0]), k.split(":", 1)[1]) for k in a.keys))
    saves = [(float(s.split(":")[0]), int(s.split(":")[1], 16), int(s.split(":")[2], 0), s.split(":")[3],
              bytes.fromhex(s.split(":")[4]) if len(s.split(":")) > 4 else b"") for s in a.memsave]
    refs = []
    for spec in a.on_screen:
        ref, act = spec.split("=", 1)
        refs.append([screen_sig(ref), act, -1e9])
    t0 = time.time()
    nxt = 0
    try:
        while time.time() - t0 < a.minutes * 60 and q.poll() is None:
            el = time.time() - t0
            while keys and keys[0][0] <= el:
                qmp.keys(keys.pop(0)[1])
            if saves and saves[0][0] <= el:
                # The addresses are valid only while the guest runs in that program's
                # memory context.  The first --memsave is the probe: tried every second;
                # once it could be read the guest is paused and all of them are saved,
                # page by page where a range has holes (unmapped pages stay zero).
                fn = os.path.join(os.path.abspath(a.work), saves[0][3])
                qmp.cmd("memsave", val=saves[0][1], size=min(saves[0][2], 4096), filename=fn)
                if os.path.exists(fn) and os.path.getsize(fn) == min(saves[0][2], 4096) and \
                        saves[0][4] in open(fn, "rb").read():
                    qmp.cmd("stop")
                    tmp = fn + ".part"
                    for _, addr, size, name, _m in saves:
                        out = os.path.join(os.path.abspath(a.work), name)
                        holes = 0
                        with open(out, "wb") as fh:
                            pos = 0
                            while pos < size:
                                n = min(0x10000, size - pos)
                                qmp.cmd("memsave", val=addr + pos, size=n, filename=tmp)
                                if os.path.exists(tmp) and os.path.getsize(tmp) == n:
                                    fh.write(open(tmp, "rb").read())
                                else:
                                    for q in range(0, n, 4096):
                                        m = min(4096, n - q)
                                        qmp.cmd("memsave", val=addr + pos + q, size=m, filename=tmp)
                                        if os.path.exists(tmp) and os.path.getsize(tmp) == m:
                                            fh.write(open(tmp, "rb").read())
                                        else:
                                            fh.write(bytes(m)); holes += 1
                                pos += n
                        print("MEMSAVE    %s: 0x%x bytes at 0x%08x, %d unmapped page(s)" % (name, size, addr, holes))
                    if os.path.exists(tmp):
                        os.remove(tmp)
                    qmp.cmd("cont")
                    saves = []
            if el >= nxt:
                ppm = os.path.join(shots, "t%04d.ppm" % int(el))
                qmp.cmd("screendump", filename=ppm)
                time.sleep(0.5)
                subprocess.run(["convert", ppm, ppm[:-4] + ".png"], check=False)
                png = ppm[:-4] + ".png"
                for r in refs:
                    if os.path.exists(png) and el - r[2] > 45 and sig_close(screen_sig(png), r[0]):
                        r[2] = el
                        for part in r[1].split("|"):
                            if part.replace(".", "").isdigit():
                                time.sleep(float(part))
                            else:
                                qmp.keys(part)
                if os.path.exists(ppm):
                    os.remove(ppm)
                nxt += 15
            time.sleep(1)
    finally:
        try:
            qmp.cmd("quit")
        except Exception:
            q.kill()
        q.wait()
    for name in a.fetch:
        mt.run("copy", "-o", "::/REXT/" + name, os.path.join(a.work, name), check=False)
    res = mt.get_text("::/REXT/RESULT.TXT")
    print(res if res else "(no RESULT.TXT)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
