/*
 * dbgrun.c - runs a program under the Win32 debug interface and writes down
 *            what happens: DLLs loaded and unloaded, every exception with the
 *            code addresses on the stack, debug texts, exit codes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DBGRUN OUT.TXT [-d] [-a] [-b MODULE+HEX ...] PROGRAM [arguments]
 *     -d   also each DLL's entry point: the reason, and what it returned when
 *          the DLL was loaded at run time (one whose initialisation fails is
 *          only "error 1114" from outside)
 *     -a   the programs it starts too
 *     -b   say when this place is reached (up to 16): registers, the first
 *          words on the stack, the callers, what they point to
 *
 * Works on every Windows from NT 3.1 and 95 on; made for Windows 9x, where
 * there is no NTDLL whose dispatcher a debugger outside could watch.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

typedef struct { DWORD pid; BYTE *base; DWORD size, entry; char name[64]; } MOD;
typedef struct { DWORD pid, tid; HANDLE h, hp; } THR;
typedef struct { DWORD pid; BYTE *at; BYTE old; int kind, mod, on; DWORD tid, reason, esp; } BPT;      /* kind 1 entry, 2 return, 3 asked for */
static MOD m[400]; static int nm; static THR t[200]; static int nt; static BPT b[800]; static int nb;
static struct { char mod[64]; DWORD off; } ask[16]; static int nask;
/* an entry point's return: Windows 95 lets nobody write a breakpoint into
 * KERNEL32, so the return address on the stack is changed to one behind the
 * code of the program (the unused end of its last code page) and put right
 * there */
static struct { DWORD pid, tid, back, esp, reason; int mod; } ret[200]; static int nret;
static BYTE *g_stub[8]; static DWORD g_stpid[8];
static BYTE *stub(DWORD pid) { int i; for (i = 0; i < 8; i++) if (g_stpid[i] == pid) return g_stub[i]; return NULL; }
static FILE *o; static char oname[260]; static DWORD t0; static int dodll;

static void out(const char *f, ...)
{
    va_list a; char s[1200];
    va_start(a, f); vsprintf(s, f, a); va_end(a);
    o = fopen(oname, "a"); if (!o) return;                      /* (closed each time: the size of an open file is not on the disk) */
    fprintf(o, "%7lu %s\n", GetTickCount() - t0, s); fclose(o);
}
static HANDLE proc(DWORD pid) { int i; for (i = 0; i < nt; i++) if (t[i].pid == pid) return t[i].hp; return NULL; }
static HANDLE thr(DWORD tid) { int i; for (i = 0; i < nt; i++) if (t[i].tid == tid) return t[i].h; return NULL; }
static int rd(HANDLE p, const void *a, void *d, DWORD n) { DWORD g = 0; return ReadProcessMemory(p, (void *)a, d, n, &g) && g == n; }
static int wr(HANDLE p, void *a, const void *s, DWORD n) { DWORD g = 0; int r = WriteProcessMemory(p, a, (void *)s, n, &g); FlushInstructionCache(p, a, n); return r; }
/* what an address points to, when that can be read as text (A or W) */
static void texts(HANDLE p, const char *who, DWORD v)
{
    BYTE c[80]; char l[64]; int i, n = 0, w; memset(c, 0, sizeof c);
    if (v < 0x10000UL || !rd(p, (BYTE *)v, c, 64)) return;
    w = c[0] && !c[1];
    for (i = 0; i < 64 - w && n < 40; i += 1 + w) { if (w && c[i + 1]) break; if (c[i] < 32 || c[i] > 126) break; l[n++] = (char)c[i]; }
    l[n] = 0;
    if (n > 1) out("     %s -> %s\"%s\"", who, w ? "L" : "", l); else {
        DWORD x = *(DWORD *)c, y[6];                                      /* (and one step further: an EXCEPTION_POINTERS) */
        out("     %s -> %08lx %08lx %08lx %08lx", who, x, *(DWORD *)(c + 4), *(DWORD *)(c + 8), *(DWORD *)(c + 12));
        if (x > 0x10000UL && x < 0x80000000UL && rd(p, (BYTE *)x, y, sizeof y)) out("     %s -> -> %08lx %08lx %08lx %08lx %08lx %08lx", who, y[0], y[1], y[2], y[3], y[4], y[5]);
    }
}
static const char *where(DWORD pid, DWORD a)
{
    static char s[4][100]; static int k; int i;
    k = (k + 1) & 3;
    for (i = 0; i < nm; i++) if (m[i].pid == pid && a >= (DWORD)m[i].base && a < (DWORD)m[i].base + m[i].size) { sprintf(s[k], "%s+%lx", m[i].name, a - (DWORD)m[i].base); return s[k]; }
    sprintf(s[k], "%08lx", a); return s[k];
}
static void callers(HANDLE p, DWORD pid, DWORD esp, int max)
{
    DWORD s[512]; int i, n = 0; char l[1100]; BYTE c[8];
    l[0] = 0;
    memset(s, 0, sizeof s);
    for (i = 0; i < 512; i += 64) if (!rd(p, (BYTE *)esp + i * 4, s + i, 256)) break;
    for (i = 0; i < 512 && n < max && strlen(l) < 980; i++) {
        int k; DWORD a = s[i];
        for (k = 0; k < nm; k++) if (m[k].pid == pid && a > (DWORD)m[k].base + 0x1000 && a < (DWORD)m[k].base + m[k].size) break;
        if (k == nm || !rd(p, (BYTE *)a - 7, c, 7)) continue;
        if (!(c[2] == 0xE8 || (c[1] == 0xFF && c[2] == 0x15) || (c[5] == 0xFF && (c[6] & 0x38) == 0x10) || (c[4] == 0xFF && (c[5] & 0x38) == 0x10) || (c[3] == 0xFF && (c[4] & 0x38) == 0x10) ||
              (c[0] == 0xFF && (c[1] & 0x38) == 0x10))) continue;
        sprintf(l + strlen(l), " %s", where(pid, a)); n++;
    }
    out("     callers:%s", l);
}
static void setb(HANDLE p, DWORD pid, BYTE *at, int kind, int mod, DWORD tid, DWORD reason, DWORD esp)
{
    BPT *q; BYTE cc = 0xCC; int i;
    for (i = 0; i < nb; i++) if (b[i].pid == pid && b[i].at == at && b[i].kind == kind && b[i].on) return;
    for (i = 0; i < nb && b[i].on; i++) ;
    if (i == nb) { if (nb == 800) return; nb++; }
    q = &b[i]; q->pid = pid; q->at = at; q->kind = kind; q->mod = mod; q->tid = tid; q->reason = reason; q->esp = esp;
    q->on = 0;
    if (!rd(p, at, &q->old, 1)) { out("     (nothing to read at %p)", at); return; }
    if (q->old == 0xCC) { int k; for (k = 0; k < nb; k++) if (k != i && b[k].on && b[k].pid == pid && b[k].at == at) { q->old = b[k].old; break; } }
    q->on = wr(p, at, &cc, 1);
    if (!q->on) out("     (no breakpoint at %p: error %lu)", at, GetLastError());
}
static int addmod(HANDLE p, DWORD pid, BYTE *base, const char *dflt)
{
    IMAGE_DOS_HEADER d; IMAGE_NT_HEADERS n; MOD *q; int i;
    for (i = 0; i < nm && m[i].pid; i++) ;
    if (i == nm) { if (nm == 400) return -1; nm++; }
    q = &m[i]; memset(q, 0, sizeof *q); q->pid = pid; q->base = base; q->size = 0x1000; strcpy(q->name, dflt); 
    if (rd(p, base, &d, sizeof d) && d.e_magic == 0x5A4D && rd(p, base + d.e_lfanew, &n, sizeof n)) {
        DWORD x = n.OptionalHeader.DataDirectory[0].VirtualAddress, nr = 0; char c[64];
        q->size = n.OptionalHeader.SizeOfImage; q->entry = n.OptionalHeader.AddressOfEntryPoint;
        if (!strcmp(dflt, "EXE")) {
            IMAGE_SECTION_HEADER s; int k;
            for (k = 0; k < n.FileHeader.NumberOfSections; k++) {
                if (!rd(p, base + d.e_lfanew + 24 + n.FileHeader.SizeOfOptionalHeader + k * 40, &s, sizeof s)) break;
                if ((s.Characteristics & 0x20000000UL) && (s.Misc.VirtualSize & 0xFFF) && (s.Misc.VirtualSize & 0xFFF) < 0xFE0) {
                    for (i = 0; i < 8 && g_stpid[i]; i++) ;
                    if (i < 8) { g_stpid[i] = pid; g_stub[i] = base + s.VirtualAddress + s.Misc.VirtualSize + 8; }      /* (written when it is first needed: a write into the program before it runs ends in a fault on 95) */
                    break;
                }
            }
            i = (int)(q - m);
        }
        if (x && rd(p, base + x + 12, &nr, 4) && nr) { int k; memset(c, 0, sizeof c); for (k = 0; k < 63 && rd(p, base + nr + k, c + k, 1) && c[k]; k++) ; c[63] = 0; if (c[0] && strcmp(dflt, "EXE")) strcpy(q->name, c); }
    }
    return i;
}
int main(int c, char **v)
{
    int i = 1, all = 0, left = 1, step_i = -1; DWORD step_t = 0; char cmd[1200]; const char *cl; STARTUPINFOA si; PROCESS_INFORMATION pi; DEBUG_EVENT e;
    if (c < 3) { puts("DBGRUN OUT.TXT [-d] [-a] [-b MODULE+HEX] PROGRAM [arguments]"); return 2; }
    strcpy(oname, v[i++]); o = fopen(oname, "w"); if (!o) return 2;
    fclose(o);
    for (; i < c && v[i][0] == '-'; i++) {
        if (v[i][1] == 'd') dodll = 1;
        else if (v[i][1] == 'a') all = 1;
        else if (v[i][1] == 'b' && i + 1 < c && nask < 16) { char *q = strchr(v[++i], '+'); if (q) { *q = 0; strcpy(ask[nask].mod, v[i]); ask[nask++].off = strtoul(q + 1, NULL, 16); } }
    }
    cmd[0] = 0; for (; i < c; i++) { if (cmd[0]) strcat(cmd, " "); if (strchr(v[i], ' ')) { strcat(cmd, "\""); strcat(cmd, v[i]); strcat(cmd, "\""); } else strcat(cmd, v[i]); }
    cl = cmd; memset(&si, 0, sizeof si); si.cb = sizeof si; t0 = GetTickCount();
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, all ? DEBUG_PROCESS : DEBUG_ONLY_THIS_PROCESS, NULL, NULL, &si, &pi)) { out("not started: error %lu  %s", GetLastError(), cl); return 1; }
    out("started %s", cl);
    while (left > 0 && WaitForDebugEvent(&e, INFINITE)) {
        DWORD go = DBG_CONTINUE, pid = e.dwProcessId, tid = e.dwThreadId; HANDLE p = proc(pid); int k;
        switch (e.dwDebugEventCode) {
        case CREATE_PROCESS_DEBUG_EVENT:
            t[nt].pid = pid; t[nt].tid = tid; t[nt].h = e.u.CreateProcessInfo.hThread; t[nt].hp = e.u.CreateProcessInfo.hProcess; nt++;
            k = addmod(e.u.CreateProcessInfo.hProcess, pid, (BYTE *)e.u.CreateProcessInfo.lpBaseOfImage, "EXE");
            out("process %lx at %p, thread %lx", pid, e.u.CreateProcessInfo.lpBaseOfImage, tid);
            for (i = 0; i < nask; i++) if (!stricmp(ask[i].mod, "EXE") && k >= 0) setb(e.u.CreateProcessInfo.hProcess, pid, m[k].base + ask[i].off, 3, k, 0, 0, 0);
            if (e.u.CreateProcessInfo.hFile) CloseHandle(e.u.CreateProcessInfo.hFile);
            if (pid != pi.dwProcessId) left++;
            break;
        case CREATE_THREAD_DEBUG_EVENT:
            if (nt < 200) { t[nt].pid = pid; t[nt].tid = tid; t[nt].h = e.u.CreateThread.hThread; t[nt].hp = p; nt++; }
            out("thread %lx starts at %s", tid, where(pid, (DWORD)e.u.CreateThread.lpStartAddress));
            break;
        case EXIT_THREAD_DEBUG_EVENT: out("thread %lx ends, code %lx", tid, e.u.ExitThread.dwExitCode); for (k = 0; k < nt; k++) if (t[k].tid == tid) t[k].tid = 0; break;
        case EXIT_PROCESS_DEBUG_EVENT: out("process %lx ends, code %lx", pid, e.u.ExitProcess.dwExitCode); left--; for (k = 0; k < nm; k++) if (m[k].pid == pid) m[k].pid = 0; for (k = 0; k < nb; k++) if (b[k].pid == pid) b[k].on = 0; break;
        case LOAD_DLL_DEBUG_EVENT:
            k = addmod(p, pid, (BYTE *)e.u.LoadDll.lpBaseOfDll, "dll?");
            if (k < 0) break;
            out("load   %p-%p %s", m[k].base, m[k].base + m[k].size, m[k].name);
            for (i = 0; i < nask; i++) if (!stricmp(ask[i].mod, m[k].name)) setb(p, pid, m[k].base + ask[i].off, 3, k, 0, 0, 0);
            if (dodll && m[k].entry && (DWORD)m[k].base < 0x80000000UL) setb(p, pid, m[k].base + m[k].entry, 1, k, 0, 0, 0);
            if (e.u.LoadDll.hFile) CloseHandle(e.u.LoadDll.hFile);
            break;
        case UNLOAD_DLL_DEBUG_EVENT:
            for (k = 0; k < nm; k++) if (m[k].pid == pid && m[k].base == (BYTE *)e.u.UnloadDll.lpBaseOfDll) { out("unload %p %s", m[k].base, m[k].name); for (i = 0; i < nb; i++) if (b[i].mod == k) b[i].on = 0; m[k].pid = 0; }
            break;
        case OUTPUT_DEBUG_STRING_EVENT: {
            char s[900]; int n = e.u.DebugString.nDebugStringLength; memset(s, 0, sizeof s); if (n > 899) n = 899;
            rd(p, e.u.DebugString.lpDebugStringData, s, n); while (n > 0 && s[n - 1] < ' ') s[--n] = 0;
            out("says: %s", s); break; }
        case EXCEPTION_DEBUG_EVENT: {
            EXCEPTION_RECORD *x = &e.u.Exception.ExceptionRecord; CONTEXT cx; HANDLE h = thr(tid); BPT *q = NULL; BYTE *a = (BYTE *)x->ExceptionAddress;
            memset(&cx, 0, sizeof cx); cx.ContextFlags = CONTEXT_FULL; if (h) GetThreadContext(h, &cx);
            if (x->ExceptionCode == EXCEPTION_SINGLE_STEP && step_i >= 0 && step_t == tid) {       /* the breakpoint goes back in */
                BYTE cc = 0xCC; if (b[step_i].on) wr(p, b[step_i].at, &cc, 1);
                step_i = -1; break;
            }
            if (x->ExceptionCode == EXCEPTION_BREAKPOINT && stub(pid) && (a == stub(pid) || a == stub(pid) + 1)) {
                for (k = 0; k < nret; k++) if (ret[k].tid == tid && ret[k].esp == cx.Esp) {
                    out("  return %s reason %lu: %lx  [%lx]", m[ret[k].mod].name, ret[k].reason, cx.Eax, tid);
                    cx.Eip = ret[k].back; SetThreadContext(h, &cx); ret[k].tid = 0; break;
                }
                if (k < nret) break;
            }
            if (x->ExceptionCode == EXCEPTION_BREAKPOINT) {
                for (k = 0; k < nb; k++) if (b[k].on && b[k].pid == pid && (b[k].at == a || b[k].at + 1 == a) && (b[k].kind != 2 || (b[k].tid == tid && cx.Esp > b[k].esp))) { q = &b[k]; break; }
                if (!q) for (k = 0; k < nb; k++) if (b[k].on && b[k].pid == pid && (b[k].at == a || b[k].at + 1 == a)) { q = &b[k]; break; }
            }
            if (q) {
                DWORD s[8]; memset(s, 0, sizeof s); rd(p, (BYTE *)cx.Esp, s, sizeof s);
                if (q->kind == 1) { out("  entry  %s reason %lu  [%lx]", m[q->mod].name, s[2], tid); 
                    for (k = 0; k < nret && ret[k].tid; k++) ;
                    if (k < 200 && stub(pid) && s[2] == 1 && !s[3]) {      /* (loaded at run time; when the program itself starts, Windows 95 loses its way in 16-bit code after this) */
                        DWORD to = (DWORD)stub(pid); BYTE cc = 0xCC; wr(p, stub(pid), &cc, 1); if (k == nret) nret++; ret[k].pid = pid; ret[k].tid = tid; ret[k].back = s[0]; ret[k].esp = cx.Esp + 16; ret[k].reason = s[2]; ret[k].mod = q->mod; wr(p, (BYTE *)cx.Esp, &to, 4); } }
                else if (q->kind == 2) { if (q->tid == tid) { out("  return %s reason %lu: %lu  [%lx]", m[q->mod].name, q->reason, cx.Eax, tid); q->on = 0; } }
                else { out("  at %s  eax %lx ebx %lx ecx %lx edx %lx esi %lx edi %lx ebp %lx esp %lx", where(pid, (DWORD)q->at), cx.Eax, cx.Ebx, cx.Ecx, cx.Edx, cx.Esi, cx.Edi, cx.Ebp, cx.Esp);
                       out("     stack: %lx %lx %lx %lx %lx %lx %lx %lx", s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7]); callers(p, pid, cx.Esp, 24);
                       texts(p, "eax", cx.Eax); texts(p, "ebx", cx.Ebx); texts(p, "ecx", cx.Ecx); texts(p, "edx", cx.Edx); texts(p, "esi", cx.Esi); texts(p, "edi", cx.Edi); for (k = 0; k < 6; k++) { char w[8]; sprintf(w, "[%d]", k); texts(p, w, s[k]); } }
                wr(p, q->at, &q->old, 1);
                cx.Eip = (DWORD)q->at;
                if (q->on) { cx.EFlags |= 0x100; step_i = (int)(q - b); step_t = tid; }
                SetThreadContext(h, &cx); break;
            }
            if (x->ExceptionCode == EXCEPTION_BREAKPOINT && (DWORD)a >= 0x70000000UL && e.u.Exception.dwFirstChance) { out("breakpoint at %s", where(pid, (DWORD)a)); break; }    /* (the loader's own) */
            go = DBG_EXCEPTION_NOT_HANDLED;
            { static BYTE *la; static int ln; if (a == la) ln++; else { la = a; ln = 0; } if (ln > 300) { out("the same exception again and again: stopped"); TerminateProcess(p, 99); } if (ln > 6) break; }
            out("%s exception %08lx at %s, info %lx %lx  [%lx]", e.u.Exception.dwFirstChance ? "first" : "LAST CHANCE", x->ExceptionCode, where(pid, (DWORD)a), x->NumberParameters ? x->ExceptionInformation[0] : 0, x->NumberParameters > 1 ? x->ExceptionInformation[1] : 0, tid);
            out("     eax %lx ebx %lx ecx %lx edx %lx esi %lx edi %lx ebp %lx esp %lx", cx.Eax, cx.Ebx, cx.Ecx, cx.Edx, cx.Esi, cx.Edi, cx.Ebp, cx.Esp);
            callers(p, pid, cx.Esp, 24);
            break; }
        default: break;
        }
        ContinueDebugEvent(pid, tid, go);
    }
    out("end");
    return 0;
}
