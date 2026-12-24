/* reads only: what a Win32 program can ask of the disks on Windows 95 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static void out(const char *f, ...) { FILE *o = fopen("C:\\DSK.TXT", "a"); va_list a; if (!o) return; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
typedef struct { DWORD ebx, edx, ecx, eax, edi, esi, flags; } DIOC;
#pragma pack(1)
typedef struct { DWORD edi, esi, ebp, res, ebx, edx, ecx, eax; WORD fl, es, ds, fs, gs, ip, cs, sp, ss; } RM;
typedef struct { BYTE size, res; WORD n; WORD off, seg; DWORD lo, hi; } DAP;
#pragma pack()
static FARPROC g_vx; static DWORD g_a, g_b, g_c, g_d, g_si, g_di, g_cf, g_sp;
static FARPROC byord(HMODULE m, DWORD ord)
{
    BYTE *b = (BYTE *)m; IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); IMAGE_EXPORT_DIRECTORY *e = (IMAGE_EXPORT_DIRECTORY *)(b + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
    DWORD *f = (DWORD *)(b + (DWORD)e->AddressOfFunctions); DWORD i = ord - e->Base; return i < e->NumberOfFunctions && f[i] ? (FARPROC)(b + f[i]) : NULL;
}
static void int31(void)
{
    _asm {
        pushad
        push es
        mov g_sp, esp
        mov ebx, g_b
        mov edx, g_d
        mov esi, g_si
        mov edi, g_di
        push g_c
        push g_a
        push 002A0029h
        call dword ptr g_vx
        mov esp, g_sp
        mov g_a, eax
        mov g_b, ebx
        mov g_c, ecx
        mov g_d, edx
        mov g_si, esi
        mov g_di, edi
        mov eax, 0
        adc eax, 0
        mov g_cf, eax
        pop es
        popad
    }
}
static WORD g_seg; static BYTE *g_lin; static RM g_r;
static int i13(void)                                  /* INT 13h with g_r; 0: the DPMI call failed, else 1; CF in g_r.fl */
{
    g_r.fl = 0x202; g_r.ss = g_r.sp = 0; g_a = 0x300; g_b = 0x13; g_c = 0; g_d = 0; g_si = 0; g_di = (DWORD)&g_r; int31();
    return !g_cf;
}
static void hex(const char *t, const BYTE *p, int n) { char l[200]; int i, k = 0; for (i = 0; i < n && k < 180; i++) k += sprintf(l + k, "%02X ", p[i]); out("%s: %s", t, l); }
int WINAPI WinMain(HINSTANCE hi, HINSTANCE pi, LPSTR cl, int sh)
{
    HANDLE v = CreateFileA("\\\\.\\vwin32", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL); DIOC r; DWORD cb; int d; BOOL ok; static BYTE buf[4096];
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    g_vx = byord(k, 1); out("Windows %08lx, vwin32 %p, VxDCall0 %p", GetVersion(), (void *)v, (void *)g_vx);
    /* 1: INT 13h through VWIN32's documented door */
    for (d = 0x80; d < 0x82; d++) {
        memset(&r, 0, sizeof r); r.eax = 0x0800; r.edx = d; r.flags = 1; ok = DeviceIoControl(v, 4, &r, sizeof r, &r, sizeof r, &cb, NULL);
        out("VWIN32 INT 13h AH=08 DL=%02X: %d error %lu, eax %08lx ecx %08lx edx %08lx flags %lx", d, ok, ok ? 0 : GetLastError(), r.eax, r.ecx, r.edx, r.flags);
    }
    memset(&r, 0, sizeof r); r.eax = 0x0201; r.ecx = 1; r.edx = 0x80; r.ebx = (DWORD)buf; r.flags = 1; ok = DeviceIoControl(v, 4, &r, sizeof r, &r, sizeof r, &cb, NULL);
    out("VWIN32 INT 13h read: %d error %lu, eax %08lx flags %lx, last bytes %02X %02X", ok, ok ? 0 : GetLastError(), r.eax, r.flags, buf[510], buf[511]);
    /* 2: INT 25h, a logical drive */
    memset(buf, 0, 512); memset(&r, 0, sizeof r); { BYTE pk[10]; *(DWORD *)pk = 0; *(WORD *)(pk + 4) = 1; *(DWORD *)(pk + 6) = (DWORD)buf;
      r.eax = 2; r.ebx = (DWORD)pk; r.ecx = 0xFFFF; r.flags = 1; ok = DeviceIoControl(v, 2, &r, sizeof r, &r, sizeof r, &cb, NULL); out("VWIN32 INT 25h C: sector 0: %d error %lu, eax %08lx flags %lx, last bytes %02X %02X", ok, ok ? 0 : GetLastError(), r.eax, r.flags, buf[510], buf[511]); }
    if (!g_vx) return 1;
    /* 3: DPMI */
    g_a = 0x400; g_b = g_c = g_d = g_si = g_di = 0; int31(); out("DPMI version: cf %lu eax %08lx ebx %08lx ecx %08lx edx %08lx", g_cf, g_a, g_b, g_c, g_d);
    g_a = 0x100; g_b = 0x110; g_c = g_d = g_si = g_di = 0; int31(); out("DPMI DOS memory: cf %lu segment %04lx selector %04lx", g_cf, g_a & 0xFFFF, g_d & 0xFFFF);
    if (g_cf) { out("end"); return 1; }
    g_seg = (WORD)g_a; g_lin = (BYTE *)((DWORD)g_seg << 4);
    out("low memory readable %d writable %d", !IsBadReadPtr(g_lin, 512), !IsBadWritePtr(g_lin, 512));
    for (d = 0x80; d < 0x84; d++) {
        memset(&g_r, 0, sizeof g_r); g_r.eax = 0x0800; g_r.edx = d; ok = i13(); out("DPMI INT 13h AH=08 DL=%02X: %d, ax %04lx cx %04lx dx %04lx cf %d", d, ok, g_r.eax & 0xFFFF, g_r.ecx & 0xFFFF, g_r.edx & 0xFFFF, g_r.fl & 1);
        memset(&g_r, 0, sizeof g_r); g_r.eax = 0x1500; g_r.edx = d; ok = i13(); out("   AH=15: %d, ax %04lx cx %04lx dx %04lx cf %d", ok, g_r.eax & 0xFFFF, g_r.ecx & 0xFFFF, g_r.edx & 0xFFFF, g_r.fl & 1);
        memset(&g_r, 0, sizeof g_r); g_r.eax = 0x4100; g_r.ebx = 0x55AA; g_r.edx = d; ok = i13(); out("   AH=41: %d, ax %04lx bx %04lx cx %04lx cf %d", ok, g_r.eax & 0xFFFF, g_r.ebx & 0xFFFF, g_r.ecx & 0xFFFF, g_r.fl & 1);
        memset(g_lin, 0, 128); *(WORD *)g_lin = 0x42; memset(&g_r, 0, sizeof g_r); g_r.eax = 0x4800; g_r.edx = d; g_r.ds = g_seg; g_r.esi = 0; ok = i13(); out("   AH=48: %d, ax %04lx cf %d", ok, g_r.eax & 0xFFFF, g_r.fl & 1); hex("   ", g_lin, 48);
        memset(g_lin, 0, 512); memset(&g_r, 0, sizeof g_r); g_r.eax = 0x0201; g_r.ecx = 1; g_r.edx = d; g_r.es = g_seg; g_r.ebx = 0; ok = i13(); out("   AH=02 sector 1: %d, ax %04lx cf %d", ok, g_r.eax & 0xFFFF, g_r.fl & 1); hex("   from 1B8h", g_lin + 0x1B8, 40); hex("   end", g_lin + 0x1F0, 16);
        memset(g_lin, 0, 2048); { DAP *p = (DAP *)(g_lin + 2048); memset(p, 0, 16); p->size = 16; p->n = 1; p->off = 0; p->seg = g_seg; p->lo = 63; } memset(&g_r, 0, sizeof g_r); g_r.eax = 0x4200; g_r.edx = d; g_r.ds = g_seg; g_r.esi = 2048; ok = i13(); out("   AH=42 sector 63: %d, ax %04lx cf %d", ok, g_r.eax & 0xFFFF, g_r.fl & 1); hex("   ", g_lin, 24);
    }
    g_a = 0x101; g_d = g_d; out("end"); return 0;
}
