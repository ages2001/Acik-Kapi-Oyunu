/*
 * smartst.c - RetroExtender probe: S.M.A.R.T. of a disk, by every way programs use
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SMARTST output-file [disk number [all]]
 *
 * SMART_GET_VERSION, SMART_RCV_DRIVE_DATA (IDENTIFY, attributes, thresholds),
 * SMART_SEND_DRIVE_COMMAND (status), IOCTL_IDE_PASS_THROUGH and
 * IOCTL_ATA_PASS_THROUGH, each with what the disk has answered or the error.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int g_all;                                                    /* a third argument: the 256 words too */
static void text(char *o, const BYTE *id, int w, int n)              /* n words of the IDENTIFY data as text */
{
    int i; for (i = 0; i < n; i++) { o[2 * i] = (char)id[2 * (w + i) + 1]; o[2 * i + 1] = (char)id[2 * (w + i)]; }
    for (i = 2 * n; i > 0 && (o[i - 1] == ' ' || !o[i - 1]); i--) ; o[i] = 0;
}
static void ident(FILE *f, const BYTE *id)
{ char m[44], s[24], r[12]; text(s, id, 10, 10); text(r, id, 23, 4); text(m, id, 27, 20); fprintf(f, "model '%s' serial '%s' firmware '%s' SMART %s\n", m, s, r, id[164] & 1 ? id[170] & 1 ? "on" : "off" : "none");
  { const WORD *w = (const WORD *)id; int i, last = 0; for (i = 0; i < 256; i++) if (w[i]) last = i; fprintf(f, "                 last word that is not 0: %d; words 0 %04x, 47 %04x, 49 %04x, 53 %04x, 60 %04x %04x, 63 %04x, 80 %04x, 82 %04x, 85 %04x, 88 %04x\n", last, w[0], w[47], w[49], w[53], w[60], w[61], w[63], w[80], w[82], w[85], w[88]);
    if (g_all) for (i = 0; i < 256; i++) fprintf(f, "%s%04x%s", i & 15 ? "" : "                 ", w[i], (i & 15) == 15 ? "\n" : " "); } }
static void attrs(FILE *f, const BYTE *d)
{
    int i, sum = 0; for (i = 0; i < 512; i++) sum += d[i];
    fprintf(f, "checksum %s;", sum & 255 ? "WRONG" : "right");
    for (i = 0; i < 30; i++) { const BYTE *a = d + 2 + 12 * i; if (a[0]) fprintf(f, " %d=%d/%lu", a[0], a[3], *(const DWORD *)(a + 5)); }
    fprintf(f, "\n");
}
int main(int argc, char **argv)
{
    char p[40]; FILE *f; HANDLE h; DWORD got = 0; static BYTE in[600], out[1100]; int i, n = argc > 2 ? atoi(argv[2]) : 0; BOOL ok;
    if (argc < 2 || !(f = fopen(argv[1], "w"))) { printf("SMARTST output-file [disk number]\n"); return 2; }
    g_all = argc > 3;
    sprintf(p, "\\\\.\\PhysicalDrive%d", n);
    fprintf(f, "SMARTST  host GetVersion=0x%08lx  %s\n", (unsigned long)GetVersion(), p);
    h = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    setvbuf(f, NULL, _IONBF, 0); setbuf(f, NULL);                     /* (a driver may never come back) */
    if (h == INVALID_HANDLE_VALUE) { fprintf(f, "cannot be opened: error %lu\n", (unsigned long)GetLastError()); fclose(f); return 1; }
    fputs("(GET_VERSION) ", f); fflush(f); SetLastError(0); ok = DeviceIoControl(h, 0x74080, NULL, 0, out, 24, &got, NULL);
    if (ok) fprintf(f, "GET_VERSION      %d.%d map %02x caps %lx (%lu bytes)\n", out[0], out[1], out[3], *(unsigned long *)(out + 4), (unsigned long)got); else fprintf(f, "GET_VERSION      error %lu\n", (unsigned long)GetLastError());
    for (i = 0; i < 3; i++) {
        static const char *const w[] = { "RCV IDENTIFY     ", "RCV ATTRIBUTES   ", "RCV THRESHOLDS   " };
        memset(in, 0, sizeof in); memset(out, 0, sizeof out); *(DWORD *)in = 512; in[4] = (BYTE)(i ? 0xCF + i : 0); in[5] = in[6] = 1; if (i) { in[7] = 0x4F; in[8] = 0xC2; } in[9] = 0xA0; in[10] = (BYTE)(i ? 0xB0 : 0xEC); in[12] = (BYTE)n;
        fputs("(RCV) ", f); fflush(f); SetLastError(0); ok = DeviceIoControl(h, 0x7C088, in, 33, out, 528, &got, NULL);
        if (!ok) fprintf(f, "%serror %lu\n", w[i], (unsigned long)GetLastError());
        else if (out[4]) fprintf(f, "%srefused by the disk: error register %02x\n", w[i], out[5]);
        else if (!i) { fputs(w[i], f); ident(f, out + 16); } else { fputs(w[i], f); attrs(f, out + 16); }
    }
    memset(in, 0, sizeof in); memset(out, 0, sizeof out); in[4] = 0xDA; in[5] = in[6] = 1; in[7] = 0x4F; in[8] = 0xC2; in[9] = 0xA0; in[10] = 0xB0; in[12] = (BYTE)n;
    fputs("(SEND) ", f); fflush(f); SetLastError(0); ok = DeviceIoControl(h, 0x7C084, in, 33, out, 24, &got, NULL);
    if (!ok) fprintf(f, "SEND STATUS      error %lu\n", (unsigned long)GetLastError()); else fprintf(f, "SEND STATUS      cylinder registers %02x %02x: %s\n", out[19], out[20], out[19] == 0x4F && out[20] == 0xC2 ? "healthy" : out[19] == 0xF4 && out[20] == 0x2C ? "failing" : "?");
    memset(in, 0, sizeof in); in[1] = 1; in[5] = 0xA0; in[6] = 0xEC; *(DWORD *)(in + 8) = 512;
    fputs("(IDE) ", f); fflush(f); SetLastError(0); ok = DeviceIoControl(h, 0x4D028, in, 12 + 512, in, 12 + 512, &got, NULL);
    if (!ok) fprintf(f, "IDE_PASS         error %lu\n", (unsigned long)GetLastError()); else { fprintf(f, "IDE_PASS         status %02x ", in[6]); ident(f, in + 12); }
    for (i = 0; i < 3; i++) {
        BYTE *t = in + 32;
        memset(in, 0, sizeof in); *(WORD *)in = 40; *(WORD *)(in + 2) = (WORD)(i < 2 ? 3 : 1); *(DWORD *)(in + 8) = i < 2 ? 512 : 0; *(DWORD *)(in + 12) = 5; *(DWORD *)(in + 20) = 40;
        t[1] = 1; t[5] = 0xA0; t[6] = (BYTE)(i ? 0xB0 : 0xEC); if (i) { t[0] = (BYTE)(i == 1 ? 0xD0 : 0xDA); t[2] = 1; t[3] = 0x4F; t[4] = 0xC2; }
        fputs("(ATA) ", f); fflush(f); SetLastError(0); ok = DeviceIoControl(h, 0x4D02C, in, 40 + 512, in, 40 + 512, &got, NULL);
        if (!ok) fprintf(f, "ATA_PASS         error %lu\n", (unsigned long)GetLastError());
        else { fprintf(f, "ATA_PASS         status %02x, %lu bytes: ", t[6], (unsigned long)got); if (!i) ident(f, in + 40); else if (i == 1) attrs(f, in + 40); else fprintf(f, "cylinder registers %02x %02x\n", t[3], t[4]); }
    }
    CloseHandle(h); fprintf(f, "end\n"); fclose(f);
    return 0;
}
