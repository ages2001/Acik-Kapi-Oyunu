/* crttst.c - what a program gets from MSVCRT.DLL: files as text and as Unicode, formats, numbers, time, child programs.
 * Built with MinGW (it imports MSVCRT.DLL).  CRTTST OUT.TXT: one line a question, to be compared with a system's own MSVCRT.
 * By the Retro Driver Consortium (initial development: ages2001) */
#define _WIN32_WINNT 0x0400
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include <time.h>
#include <io.h>
#include <fcntl.h>
#include <process.h>
#include <direct.h>
#include <locale.h>
#include <setjmp.h>
#include <signal.h>
#include <float.h>
#include <errno.h>
#include <conio.h>
#include <sys/stat.h>
#include <sys/timeb.h>
#include <sys/utime.h>
static FILE *o; static int n;
#define Q(...) (fprintf(o, "%3d ", ++n), fprintf(o, __VA_ARGS__), fputc('\n', o), fflush(o))
__declspec(dllimport) int __cdecl sprintf(char *, const char *, ...);
static void bytes(const char *t, const char *f)
{
    unsigned char b[200]; FILE *h = fopen(f, "rb"); int k, c = h ? (int)fread(b, 1, sizeof b, h) : -1; if (h) fclose(h);
    fprintf(o, "%3d %s: %d bytes", ++n, t, c); for (k = 0; k < c; k++) fprintf(o, " %02X", b[k]); fputc('\n', o); fflush(o);
}
static void uni(const wchar_t *mode, const wchar_t *rmode, const char *name)
{
    FILE *f = _wfopen(L"CRT.TMP", mode); wchar_t w[80]; int k; char s[100]; long p;
    if (!f) { Q("%s: not opened, errno %d", name, errno); return; }
    k = fwprintf(f, L"[G\x0131ne\x015F] %d\n", 42); k += fputws(L"zweite \x20AC\n", f) >= 0; fputwc(L'x', f); fputwc(L'\n', f); fclose(f);
    Q("%s: fwprintf and fputws %d", name, k); bytes(name, "CRT.TMP");
    f = _wfopen(L"CRT.TMP", rmode); if (!f) { Q("%s: not opened again", name); return; }
    while (fgetws(w, 80, f)) { s[0] = 0; for (k = 0; w[k]; k++) sprintf(s + strlen(s), "%x ", w[k]); Q("  line %s", s); }
    p = ftell(f); Q("  end %d, position %ld", feof(f) != 0, p); fclose(f); remove("CRT.TMP");
}
static jmp_buf jb; static int got; static void sig(int s) { got = s; }
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
int main(int ac, char **av)
{
    char s[600], *e; wchar_t w[200]; int i, a[9] = { 5, 3, 9, 1, 7, 2, 8, 6, 4 }; double d; FILE *f; struct tm t, *q; time_t tt; struct _stat st; struct _timeb tb; struct _finddata_t fd; intptr_t h; char *old;
    if (ac > 2 && !strcmp(av[1], "child")) { printf("child says %s\n", av[2]); return 7; }
    o = fopen(ac > 1 ? av[1] : "CRTTST.TXT", "w"); if (!o) return 99;
    uni(L"wt, ccs=UTF-8", L"rt, ccs=UTF-8", "UTF-8"); uni(L"wt, ccs=UNICODE", L"rt, ccs=UNICODE", "UNICODE"); uni(L"wt, ccs=UTF-16LE", L"rt, ccs=UTF-16LE", "UTF-16LE"); uni(L"w", L"r", "plain"); uni(L"wb", L"rb", "binary");
    f = fopen("CRT.TMP", "w"); fprintf(f, "one\ntwo\n\x1Athree\n"); fclose(f); bytes("text", "CRT.TMP");
    f = fopen("CRT.TMP", "r"); i = 0; while (fgets(s, 80, f)) i++; Q("lines before ^Z: %d, ftell %ld", i, ftell(f)); fclose(f);
    f = fopen("CRT.TMP", "r+b"); fseek(f, 2, SEEK_SET); i = fgetc(f); ungetc('Z', f); fseek(f, 0, SEEK_CUR); fputc('!', f); fflush(f); rewind(f); fgets(s, 80, f); Q("mixed: %c %.6s", i, s); fclose(f);
    sprintf(s, "%5d|%-5d|%05d|%+d|%x|%#X|%o|%c|%s|%.3s|%10.4s|%%|%p", 42, 42, 42, 42, 255, 255, 8, 'c', "text", "longer", "abcdefgh", (void *)0x1234); Q("%s", s);
    sprintf(s, "%f|%.2f|%e|%G|%g|%g|%10.3f|%-10.1e|%.0f|%#.0f", 3.14159265, 2.675, 12345.678, 1e-10, 100000.0, 1000000.0, -1.5, 0.00123, 2.5, 3.0); Q("%s", s);
    sprintf(s, "%I64d|%I64x|%ld|%hd|%S|%ws|%ls", -1234567890123LL, 0xFEDCBA9876543210ULL, -5L, (short)70000, L"wide", L"ws", L"ls"); Q("%s", s);
    i = _snprintf(s, 5, "%s", "123456789"); Q("_snprintf cut: %d %.5s", i, s); swprintf(w, L"%s %S %d", L"wide", "narrow", 5); Q("swprintf %S", w);
    d = HUGE_VAL; sprintf(s, "%f %f %.1f %a", d, -d, d - d, 1.0); Q("%s", s);
    i = sscanf("12 0x1F abc 3.5e2 [xyz]", "%d %i %s %lf [%[a-y]", a, a + 1, s, &d, s + 100); Q("sscanf %d: %d %d %s %g %s", i, a[0], a[1], s, d, s + 100); a[0] = 5; a[1] = 3;
    qsort(a, 9, sizeof(int), cmp); i = 7; Q("qsort %d%d%d%d%d%d%d%d%d, bsearch %d", a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], (int)((int *)bsearch(&i, a, 9, sizeof(int), cmp) - a));
    Q("strtol %ld %ld %lu, errno %d", strtol("  -077", &e, 0), strtol("99999999999", &e, 10), strtoul("ffffffff", &e, 16), errno); Q("strtod %.17g %.17g, atof %g", strtod("0.1", &e), strtod("1.7976931348623157e308", &e), atof(".5x"));
    Q("math %.12g %.12g %.12g %.12g %.12g %.12g %.12g", sin(1), pow(2, .5), exp(1), log10(2), fmod(-7, 3), atan2(-1, -1), floor(-.5)); Q("_ecvt %s, _gcvt %s", _ecvt(1234.5, 6, &i, a), _gcvt(0.000123, 5, s));
    memset(&t, 0, sizeof t); t.tm_year = 126; t.tm_mon = 11; t.tm_mday = 28; t.tm_hour = 12; t.tm_isdst = -1; tt = mktime(&t); q = gmtime(&tt); Q("mktime day %d of the year %d, week day %d, %s", q->tm_mday, q->tm_yday, t.tm_wday, tt > 0 ? "after 1970" : "wrong");
    strftime(s, 200, "%a %A %b %B %d %H %I %j %m %M %p %S %U %w %W %x %X %y %Y %%", &t); Q("%s", s); Q("asctime %.24s", asctime(&t)); _ftime(&tb); Q("_ftime near time(): %d", (int)labs((long)(tb.time - time(NULL))) < 3);
    Q("setlocale %s | %s", setlocale(LC_ALL, NULL), (old = setlocale(LC_ALL, "")) ? "own one" : "none"); setlocale(LC_ALL, "C"); Q("mbstowcs %d, wcstombs %d", (int)mbstowcs(w, "abc", 10), (int)wcstombs(s, L"abcd", 10));
    Q("toupper %c, isalpha(E9) %d, iswalpha(E9) %d, towupper(E9) %x, _wcsicmp %d, _stricmp %d", toupper('q'), isalpha(0xE9) != 0, iswalpha(0xE9) != 0, towupper(0xE9), _wcsicmp(L"ABC", L"abd"), _stricmp("Same", "sAME"));
    if (!setjmp(jb)) longjmp(jb, 5); else Q("longjmp came back"); signal(SIGINT, sig); raise(SIGINT); Q("signal %d", got);
    _splitpath("C:\\dir\\file.ext", s, s + 10, s + 100, s + 200); Q("_splitpath %s %s %s %s", s, s + 10, s + 100, s + 200); _makepath(s, "d", "x", "f", "e"); Q("_makepath %s", s);
    i = _stat("CRT.TMP", &st); Q("_stat %d size %ld mode %o, none: %d errno %d", i, (long)st.st_size, st.st_mode, _stat("NONE.NON", &st), errno); h = _findfirst("CRT.*", &fd); Q("_findfirst %s %lu", h != -1 ? fd.name : "none", h != -1 ? (unsigned long)fd.size : 0); if (h != -1) _findclose(h);
    _putenv("CRTT=value"); Q("getenv %s, api %d", getenv("CRTT") ? getenv("CRTT") : "none", (int)GetEnvironmentVariableA("CRTT", s, 100)); _putenv("CRTT="); Q("getenv after removal %s", getenv("CRTT") ? "still there" : "none");
    i = (int)_spawnl(_P_WAIT, av[0], av[0], "child", "\"two words\"", NULL); Q("_spawnl %d", i); f = _popen("echo piped", "rt"); s[0] = 0; if (f) { fgets(s, 100, f); i = _pclose(f); } Q("_popen %.5s, end %d", s, i); Q("system(NULL) %d, system(exit 3) %d", system(NULL) != 0, system("exit 3"));
    e = _tempnam(NULL, "ct"); Q("_tempnam %s", e ? "a name" : "none"); f = tmpfile(); Q("tmpfile %s", f ? "a file" : "none"); if (f) fclose(f); i = _open("CRT.TMP", _O_RDONLY | _O_BINARY); Q("_open: length %ld, eof %d, isatty %d", _filelength(i), _eof(i), _isatty(i)); _close(i);
    Q("_controlfp %x, _isnan %d, _finite %d, _fpclass %x", _controlfp(0, 0) & 0x8001F, _isnan(d), _finite(1.0), _fpclass(-0.0)); Q("rand %d %d", (srand(1), rand()), rand()); Q("_itoa %s, _i64toa %s, _ultoa %s", _itoa(-255, s, 16), _i64toa(-1, s + 100, 10), _ultoa(4000000000UL, s + 200, 10));
    { char *t1 = strtok(strcpy(s, "a,b;c"), ",;"), *t2 = strtok(NULL, ",;"); /* (one after the other: Microsoft's ends with c0000005 when the second comes first) */
    Q("strtok %s-%s, strpbrk %s, _strrev %s, strcoll %d", t1, t2, strpbrk("hello", "lo"), _strrev(strcpy(s + 50, "abc")), strcoll("a", "b")); } Q("_msize %u, realloc %d, calloc %d", (unsigned)_msize(e = malloc(100)), (e = realloc(e, 5000)) != NULL, *(int *)calloc(1, 4));
    remove("CRT.TMP"); Q("end"); fclose(o); return 0;
}
