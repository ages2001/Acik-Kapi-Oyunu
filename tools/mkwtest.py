#!/usr/bin/env python3
"""mkwtest.py - Wine's conformance tests as single x86 programs, for measuring a system (and REX on it)

by the Retro Driver Consortium (initial development: ages2001)

    mkwtest.py build DLL[/TEST]...       build (kernel32, user32/msg, ...) into build/obj/wtest/
    mkwtest.py table FILE.TXT...         sums of result files, one line each
    mkwtest.py diff A.TXT B.TXT          failures of A that B does not have (by source line)

Wine's tests (dlls/*/tests, LGPL 2.1 or later) say for thousands of calls what
Windows answers.  Each test source becomes a program of its own with an 8.3
name (two letters for the DLL, six for the test: K3FILE.EXE), so that one
crash does not hide the rest.  Run on a guest through REXLDR:

    REXLDR.COM D:\\WT\\K3FILE.EXE file > K3FILE.TXT

Sources: $REX_WINE_SRC/wine-11.0 (default build/winesrc, see mkwine.sh).
Compiled against Wine's headers; import libraries are made from Wine's .spec
files, so no function is missing at link time.
"""
import collections
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.environ.get("REX_WINE_SRC", os.path.join(ROOT, "build", "winesrc"))
W = os.path.join(SRC, "wine-" + os.environ.get("WINE_VERSION", "11.0"))
OUT = os.path.join(ROOT, "build", "obj", "wtest")
T = "i686-w64-mingw32"
CODE = {"kernel32": "K3", "kernelbase": "KB", "ntdll": "NT", "user32": "U3", "gdi32": "G3", "advapi32": "A3", "shlwapi": "SL", "shell32": "S3", "comctl32": "CC",
        "comdlg32": "CD", "ole32": "OL", "combase": "CO", "oleaut32": "OA", "rpcrt4": "RP", "version": "VE", "winmm": "WM", "ws2_32": "WS", "setupapi": "SE", "msvcrt": "CR",
        "propsys": "PP", "uxtheme": "UX", "dwmapi": "DW", "shcore": "SH", "ucrtbase": "UC", "iphlpapi": "IP", "gdiplus": "GP", "userenv": "UE", "psapi": "PS", "secur32": "S2",
        "crypt32": "C3", "imm32": "IM", "usp10": "US", "msacm32": "MA", "dsound": "DS", "ddraw": "DD", "d3d9": "D9", "dinput": "DI", "riched20": "RE", "msimg32": "MI", "shcore": "SH",
        "powrprof": "PW", "pdh": "PD", "wtsapi32": "WT", "sxs": "SX", "msi": "MS", "cabinet": "CB", "xmllite": "XL", "opengl32": "GL", "quartz": "QZ", "mlang": "ML", "urlmon": "UM",
        "wininet": "WI", "winhttp": "WH", "normaliz": "NZ", "netapi32": "NA", "mpr": "MP", "hid": "HI", "avifil32": "AF", "msvfw32": "MV", "oleacc": "OC", "oledlg": "OD", "olepro32": "OP"}


def run(cmd, **k):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **k)


def die(what, r):
    print("FAILED: %s\n%s" % (what, "\n".join(r.stdout.split("\n")[:12])))
    return False


def make_var(mk, name):
    t = open(mk).read().replace("\\\n", " ")
    m = re.search(r"^%s\s*=\s*(.*)$" % name, t, re.M)
    return m[1].split() if m else []


def headers():
    """include files Wine's build makes from its .idl files"""
    gen = os.path.join(OUT, "gen")
    if os.path.exists(os.path.join(gen, ".done")):
        return gen
    os.makedirs(gen, exist_ok=True)
    n = 0
    for f in sorted(os.listdir(os.path.join(W, "include"))):
        if f.endswith(".idl"):
            r = run([T + "-widl", "-h", "-I", os.path.join(W, "include"), "-I", gen, "-o", os.path.join(gen, f[:-4] + ".h"), os.path.join(W, "include", f)])
            n += r.returncode == 0
    open(os.path.join(gen, ".done"), "w").close()
    print("%d headers from .idl files" % n)
    return gen


SIZE = {"int64": 8, "double": 8, "int128": 16}


def implib(name):
    """an import library with every function of the DLL's .spec file"""
    lib = os.path.join(OUT, "lib%s.a" % name)
    if os.path.exists(lib):
        return lib
    dll = name if "." in name else name + ".dll"
    spec = os.path.join(W, "dlls", name if os.path.isdir(os.path.join(W, "dlls", name)) else dll, "%s.spec" % (name if not name.endswith(".dll") else name[:-4]))
    if not os.path.exists(spec):
        return None
    ex = []
    for l in open(spec, encoding="latin1"):
        l = l.split("#")[0].strip()
        g = re.match(r"(@|\d+)\s+(stdcall|cdecl|varargs|extern|stub|fastcall|thiscall)\s+((?:-\S+\s+)*)(\S+?)\s*(?:\(([^)]*)\))?(?:\s+(\S+))?$", l)
        if not g or g[4] == "@":
            continue
        a = re.search(r"-arch=(\S+)", g[3] or "")
        if a and not {"win32", "i386"} & set(a[1].split(",")):
            continue
        n = g[4]
        if g[2] == "stdcall":
            n += "@%d" % sum(SIZE.get(x, 4) for x in (g[5] or "").split())
        o = " @%s NONAME" % g[1] if "-noname" in g[3] and g[1] != "@" else ""
        ex.append("%s%s%s" % (n, o, " DATA" if g[2] == "extern" else ""))
    d = lib[:-2] + ".def"
    open(d, "w").write("LIBRARY %s\nEXPORTS\n%s\n" % (dll, "\n".join(ex)))
    r = run([T + "-dlltool", "-k", "-d", d, "-l", lib])
    if r.returncode:
        die(name, r)
        return None
    return lib


def build(what):
    dll, _, only = what.partition("/")
    d = os.path.join(W, "dlls", dll, "tests")
    if not os.path.isdir(d):
        sys.exit("no tests: " + d)
    gen = headers()
    mk = os.path.join(d, "Makefile.in")
    src = make_var(mk, "SOURCES")
    w = os.path.join(OUT, dll)
    os.makedirs(w, exist_ok=True)
    inc = ["-I" + w, "-I" + d, "-I" + gen, "-I" + os.path.join(W, "include"), "-I" + os.path.join(W, "include", "msvcrt")]
    cf = ["-march=i586", "-mtune=generic", "-O1", "-w", "-fno-strict-aliasing", "-fno-builtin", "-D__WINE_PE_BUILD", "-D__WINESRC__", "-DWIDL_C_INLINE_WRAPPERS", "-D_UCRT" if dll == "ucrtbase" else "-D_MSVCR_VER=0", "-D_ACRTIMP=", "-D_CRTIMP=", "-fno-asynchronous-unwind-tables", "-ffunction-sections"]
    # the tests' own .idl files
    for s in src:
        if s.endswith(".idl"):
            b = s[:-4]
            t = open(os.path.join(d, s), encoding="latin1").read()
            for o, e in (("-h", ".h"), ("-t", ".tlb"), ("-p", "_p.c"), ("-c", "_c.c"), ("-s", "_s.c"), ("-u", "_i.c")):
                if e in (".h",) or ("makedep typelib" in t and e == ".tlb") or ("makedep client" in t and e == "_c.c") or ("makedep server" in t and e == "_s.c") or ("makedep proxy" in t and e == "_p.c") or ("makedep ident" in t and e == "_i.c"):
                    run([T + "-widl", "-m32", o, "-I", os.path.join(W, "include"), "-I", gen, "-I", d, "-o", os.path.join(w, b + e), os.path.join(d, s)])
    libs = []
    for x in make_var(mk, "IMPORTS") + ["uuid", dll, "user32", "gdi32", "advapi32", "ole32", "oleaut32", "kernel32", "ntdll"]:
        if x in ("uuid", "strmiids", "dxguid", "winecrt0", "mfuuid", "dmoguids", "ksuser", "windowscodecs"):
            continue
        l = implib(x)
        if l and l not in libs and x not in ("msvcrt", "ucrtbase"):
            libs.append(l)
    crt = implib("ucrtbase" if dll == "ucrtbase" else "msvcrt")
    base = os.path.join(OUT, "libbase.a")
    if not os.path.exists(base):
        os.makedirs(os.path.join(OUT, "base"), exist_ok=True)
        ob = []
        for f in ("libs/uuid/uuid.c", "libs/strmiids/strmiids.c", "libs/dxguid/dxguid.c", "libs/mfuuid/mfuuid.c", "libs/dmoguids/dmoguids.c"):
            o = os.path.join(OUT, "base", os.path.basename(f)[:-2] + ".o")
            if os.path.exists(os.path.join(W, f)) and run([T + "-gcc", "-c"] + cf + inc + ["-o", o, os.path.join(W, f)]).returncode == 0:
                ob.append(o)
        for f in ("exception.c", "setjmp.c", "crt_main.c", "crt_wmain.c", "crt_dllmain.c", "main.c", "register.c", "debug.c"):
            p = os.path.join(W, "dlls", "winecrt0", f)
            o = os.path.join(OUT, "base", "c0_" + f[:-2] + ".o")
            if os.path.exists(p) and f in ("exception.c", "setjmp.c") and run([T + "-gcc", "-c"] + cf + inc + ["-o", o, p]).returncode == 0:
                ob.append(o)
        run([T + "-ar", "rc", base] + ob)
    # test DLLs that go into the resources
    for s in src:
        if s.endswith(".spec"):
            b = s[:-5]
            c = os.path.join(d, b + ".c")
            if not os.path.exists(c):
                continue
            df = os.path.join(w, b + ".def")
            r = run([T + "-gcc", "-c"] + cf + inc + ["-o", os.path.join(w, b + ".o"), c])
            if r.returncode:
                die(b + ".dll", r)
                continue
            run([sys.executable, "-I", os.path.join(HERE, "spec2def.py"), os.path.join(d, s), (b + ".dll").upper(), T + "-nm", df, os.path.join(w, b + ".o")])
            r = run([T + "-gcc", "-shared", "-nostdlib", "-Wl,-e,_DllMain@12" if "DllMain" in open(c, encoding="latin1").read() else "-Wl,--entry=0", "-o", os.path.join(w, b + ".dll"), os.path.join(w, b + ".o"), df,
                     "-Wl,--enable-stdcall-fixup", "-Wl,--subsystem,windows:4.0"] + libs + [crt, base, "-lgcc"])
            if r.returncode:
                die(b + ".dll", r)
    res = []
    for s in src:
        if s.endswith(".rc"):
            o = os.path.join(w, s[:-3] + ".res.o")
            r = run([T + "-windres", "--preprocessor-arg=-w", "-I", w, "-I", d, "-I", gen, "-I", os.path.join(W, "include"), "-O", "coff", "-o", o, os.path.join(d, s)], cwd=w)
            if r.returncode:
                die(s, r)
            else:
                res.append(o)
    common, tests = [], []
    for s in src:
        if not s.endswith(".c"):
            continue
        t = open(os.path.join(d, s), encoding="latin1").read()
        if "makedep testdll" in t or s[:-2] + ".spec" in src:
            continue
        m = re.search(r"^\s*START_TEST\s*\(\s*(\w+)\s*\)", t, re.M)
        (tests if m else common).append((s, m[1] if m else ""))
    extra = [os.path.join(w, f) for f in sorted(os.listdir(w)) if f.endswith(("_p.c", "_c.c", "_s.c", "_i.c"))]
    objs = []
    for s in [os.path.join(d, x[0]) for x in common] + extra:
        o = os.path.join(w, os.path.basename(s)[:-2] + ".co")
        r = run([T + "-gcc", "-c"] + cf + inc + ["-o", o, s])
        if r.returncode:
            die(s, r)
        else:
            objs.append(o)
    names, done = {}, 0
    sub = [x for x in make_var(mk, "EXTRADLLFLAGS")]
    for s, n in tests:
        nm = CODE.get(dll, dll[:2].upper()) + re.sub(r"[^A-Za-z0-9]", "", n)[:6].upper()
        k = 1
        while nm in names:
            k += 1
            nm = nm[:7] + str(k)
        names[nm] = n
        if only and only != n:
            continue
        o = os.path.join(w, s[:-2] + ".o")
        r = run([T + "-gcc", "-c"] + cf + inc + ["-o", o, os.path.join(d, s)])
        if r.returncode:
            die(s, r)
            continue
        l = os.path.join(w, "list_" + n)
        open(l + ".c", "w").write(LISTC % (n, n, n))
        r = run([T + "-gcc", "-c"] + cf + inc + ["-o", l + ".o", l + ".c"])
        if r.returncode:
            die("list " + n, r)
            continue
        own = os.path.join(SRC, "build", dll + ".obj", "uuid.o")                # (the ids a module mkwine.sh built has of its own)
        own = [own] if os.path.exists(own) else []
        e = os.path.join(OUT, nm + ".EXE")
        r = run([T + "-gcc", "-nostartfiles", "-nodefaultlibs", "-mconsole", "-Wl,-e,_mainCRTStartup", "-Wl,--allow-multiple-definition", "-o", e, os.path.join(OUT, "start.o"), l + ".o", o] + objs + res + own +
                ["-Wl,--enable-stdcall-fixup", "-Wl,--gc-sections", "-Wl,--start-group", crt] + libs + [base, "-lgcc", "-Wl,--end-group", "-Wl,--subsystem,console:4.0", "-s", "-Wl,-Map," + e[:-4] + ".map"])      # (the map names the function of an address)
        if r.returncode:
            die("link " + nm, r)
            continue
        done += 1
        print("%s.EXE %s" % (nm, n))
    print("%s: %d of %d" % (dll, done, len(tests)))


LISTC = """#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <winnls.h>
#include <wincon.h>
#include <stdlib.h>
#define STANDALONE
#include "wine/test.h"
extern void func_%s(void);
const struct test winetest_testlist[] = { { "%s", func_%s }, { 0, 0 } };
"""
START = r"""
/* the start of a test program: the C run time's arguments, main(), its end */
#include <windows.h>
int main(int, char **); int CDECL __getmainargs(int *, char ***, char ***, int, int *); void CDECL exit(int);
struct f_iob { char *p; int n; char *b; int f, h, c, s; char *t; }; extern struct f_iob __declspec(dllimport) _iob[];
void *CDECL __acrt_iob_func(unsigned i) { return &_iob[i]; }
long long CDECL llabs(long long v) { return v < 0 ? -v : v; }
/* the strings of Wine's debug macros; its log lines go nowhere */
const char *CDECL __wine_dbg_strdup(const char *s)
{ static char b[32][400]; static LONG n; char *d = b[InterlockedIncrement(&n) & 31]; int i; for (i = 0; i < 399 && s[i]; i++) d[i] = s[i]; d[i] = 0; return d; }
unsigned char CDECL __wine_dbg_get_channel_flags(void *c) { return 0; }
int CDECL __wine_dbg_header(int c, void *ch, const char *f) { return -1; }
int CDECL __wine_dbg_output(const char *s) { return 0; }
int CDECL __wine_dbg_write(const char *s, unsigned n) { return 0; }
void mainCRTStartup(void) { int c, m = 0; char **v, **e; __getmainargs(&c, &v, &e, 0, &m); exit(main(c, v)); }
"""


def table(files):
    tot = collections.Counter()
    for f in files:
        t = open(f, encoding="latin1").read()
        m = re.findall(r"(\d+) tests executed \((\d+) marked as todo, (?:(?:\d+) as flaky, )?(\d+) failures?\), (\d+) skipped", t)
        n = os.path.basename(f)
        if not m:
            print("%-14s no end: %s" % (n, (t.strip().split("\n") or [""])[-1][:110]))
            tot["broken"] += 1
            continue
        a = [int(x) for x in m[-1]]
        print("%-14s %7d checks %6d wrong %4d todo %4d skipped" % (n, a[0], a[2], a[1], a[3]))
        tot["n"] += a[0]
        tot["bad"] += a[2]
    print("%-14s %7d checks %6d wrong, %d programs without an end" % ("all", tot["n"], tot["bad"], tot["broken"]))


def fails(f):
    c = collections.OrderedDict()
    for l in open(f, encoding="latin1"):
        m = re.match(r"(?:\w+:)?(\w+\.c):(\d+):(?:[\d.]+)? ?(?:Test failed|Test succeeded inside todo block|unhandled exception)[:]? ?(.*)", l)
        if m and "todo" not in l:
            c.setdefault((m[1], int(m[2])), []).append(m[3].strip())
    return c


def diff(a, b):
    x, y = fails(a), fails(b)
    for k, v in x.items():
        if k not in y:
            print("%s:%d x%d %s" % (k[0], k[1], len(v), v[0][:200]))
    print("; %d lines fail in %s, %d in %s, %d only in the first" % (len(x), os.path.basename(a), len(y), os.path.basename(b), len([k for k in x if k not in y])))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    if sys.argv[1] == "build":
        os.makedirs(OUT, exist_ok=True)
        s = os.path.join(OUT, "start.c")
        open(s, "w").write(START)
        run([T + "-gcc", "-c", "-O2", "-o", os.path.join(OUT, "start.o"), s])
        for x in sys.argv[2:]:
            build(x)
    elif sys.argv[1] == "table":
        table(sys.argv[2:])
    elif sys.argv[1] == "diff":
        diff(*sys.argv[2:4])


if __name__ == "__main__":
    main()
