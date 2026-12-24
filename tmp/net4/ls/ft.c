#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
static int fmt12x(char *out, size_t cap, WCHAR *wout, const char *f, const WCHAR *wf, va_list ap, int full)      /* full: up to cap letters, then no zero (_vsnprintf) */
{
    size_t n = 0, room = full || !cap ? cap : cap - 1;
#define PUT(ch) do { unsigned l_ = (unsigned)(ch); if (n < room) { if (wout) wout[n] = (WCHAR)l_; else out[n] = (char)l_; } n++; } while (0)
    for (;;) {
        unsigned c = wf ? *wf : (unsigned char)*f;
        int width = 0, zero = 0, left = 0, isw = 0, prec = -1, big = 0, plus = 0, alt = 0, sho = 0;
        char num[72]; int nl = 0;
        if (!c) break;
        if (wf) wf++; else f++;
        if (c != '%') { PUT(c); continue; }
#define NX() (wf ? *wf : (unsigned char)*f)
#define ADV() (wf ? (void)wf++ : (void)f++)
        for (;; ADV()) { if (NX() == '-') left = 1; else if (NX() == '0') zero = 1; else if (NX() == '+') plus = '+'; else if (NX() == ' ') { if (!plus) plus = ' '; } else if (NX() == '#') alt = 1; else break; }
        if (NX() == '*') { width = va_arg(ap, int); if (width < 0) { left = 1; width = -width; } ADV(); }
        while (NX() >= '0' && NX() <= '9') { width = width * 10 + (int)(NX() - '0'); ADV(); }
        if (NX() == '.') { ADV(); prec = 0; if (NX() == '*') { prec = va_arg(ap, int); ADV(); } while (NX() >= '0' && NX() <= '9') { prec = prec * 10 + (int)(NX() - '0'); ADV(); } }
        while (NX() == 'l' || NX() == 'h' || NX() == 'I' || NX() == 'w') {
            if (NX() == 'l' && isw) big = 1;                                          /* ll */
            if (NX() == 'I') {
                ADV();
                if (NX() == '6' && (wf ? wf[1] : (WCHAR)(unsigned char)f[1]) == '4') { ADV(); ADV(); big = 1; }
                else if (NX() == '3' && (wf ? wf[1] : (WCHAR)(unsigned char)f[1]) == '2') { ADV(); ADV(); }
                else if (sizeof(void *) == 8) big = 1;
                continue;
            }
            if (NX() == 'l' || NX() == 'w') isw = 1; else sho = 1;
            ADV();
        }
        c = NX(); if (!c) break;
        ADV();
        if (c == 'd' || c == 'i' || c == 'u' || c == 'o' || c == 'x' || c == 'X' || c == 'p') {
            unsigned __int64 v; int sg = 0; unsigned b = (c == 'x' || c == 'X' || c == 'p') ? 16 : c == 'o' ? 8 : 10;
            if (c == 'p') { v = (unsigned __int64)(ULONG_PTR)va_arg(ap, void *); prec = 2 * sizeof(void *); }
            else if (c == 'd' || c == 'i') { __int64 s = big ? va_arg(ap, __int64) : (__int64)va_arg(ap, int); if (sho) s = (short)s; if (s < 0) { sg = '-'; v = 0 - (unsigned __int64)s; } else { sg = plus; v = (unsigned __int64)s; } }
            else v = big ? va_arg(ap, unsigned __int64) : (unsigned __int64)va_arg(ap, unsigned int);
            if (sho) v = c == 'd' || c == 'i' ? v : (unsigned short)v;
            if (!v || c == 'o' || c == 'p') alt = 0;
            if (prec > 60) prec = 60;
            while (v || nl < (prec < 0 ? 1 : prec)) { int d = (int)(v % b); num[nl++] = (char)(d < 10 ? '0' + d : (c == 'x' ? 'a' : 'A') + d - 10); v /= b; }
            { int L = nl + (sg != 0) + (alt && b == 16 ? 2 : 0);
              if (prec >= 0) zero = 0;
              if (!left && !zero) while (width > L) { PUT(' '); width--; }
              if (sg) PUT(sg);
              if (alt && b == 16) { PUT('0'); PUT(c); }
              if (!left) while (width > L) { PUT('0'); width--; }
              while (nl) PUT(num[--nl]);
              while (width-- > L) PUT(' '); }
        } else if (c == 'c' || c == 'C') {
            int ch = va_arg(ap, int);
            if (!left) while (width-- > 1) PUT(' ');
            PUT(ch);
            if (left) while (width-- > 1) PUT(' ');
        } else if (c == 's' || c == 'S') {
            int wide = isw || (!sho && (c == 'S' ? !wf : wf != NULL));
            const void *s = va_arg(ap, const void *); int L = 0, i;
            if (!s) { s = wide ? (const void *)L"(null)" : (const void *)"(null)"; }
            if (wide) { while ((prec < 0 || L < prec) && ((const WCHAR *)s)[L]) L++; } else { while ((prec < 0 || L < prec) && ((const char *)s)[L]) L++; }      /* (with a precision the text need not end) */
            if (!left) while (width-- > L) PUT(' ');
            for (i = 0; i < L; i++) PUT(wide ? ((const WCHAR *)s)[i] : (unsigned char)((const char *)s)[i]);
            if (left) while (width-- > L) PUT(' ');
        } else PUT(c);
#undef NX
#undef ADV
    }
    if (n < cap || (cap && !full)) { size_t z = n < cap ? n : cap - 1; if (wout) wout[z] = 0; else out[z] = 0; }
#undef PUT
    return (int)n;
}

static int bad, cnt; static int (__cdecl *V)(char*,size_t,const char*,va_list); static int (__cdecl *W)(WCHAR*,size_t,const WCHAR*,va_list);
static void t(size_t n, const char *f, ...)
{ char a[200], b[200]; int x, y; va_list p;  memset(a,'~',200); memset(b,'~',200); va_start(p,f); x = V(a,n,f,p); va_end(p);  va_start(p,f); y = fmt12x(b,n,NULL,f,NULL,p,1); va_end(p); y = (size_t)y > n ? -1 : y; cnt++;
  if (x!=y || memcmp(a,b,200)) { bad++; a[199]=b[199]=0; printf("%s [%u]: %d %.60s | %d %.60s\n", f, (unsigned)n, x, a, y, b); } }
static void w(size_t n, const WCHAR *f, ...)
{ WCHAR a[200], b[200]; int x, y; va_list p;  memset(a,'~',400); memset(b,'~',400); va_start(p,f); x = W(a,n,f,p); va_end(p); va_start(p,f); y = fmt12x(NULL,n,b,NULL,f,p,1); va_end(p); y = (size_t)y > n ? -1 : y; cnt++;
  if (x!=y || memcmp(a,b,400)) { bad++; printf("wide %ls [%u]: %d | %d\n", f, (unsigned)n, x, y); } }
int main(void)
{ int n, i; static const int v[] = {0,1,-1,42,-40000,70000,0x7fffffff}; static const char *F[]={"%d|","%5d|","%-5d|","%05d|","%+d|","% d|","%x|","%#x|","%#X|","%08x|","%#08x|","%.3d|","%8.3d|","%-8.3x|","%u|","%o|","%hd|","%hx|","%i|","%c|","%3c|","%-3c|","%p|","%.0d|","%+5d|","%+05d|"};
  V=(void*)GetProcAddress(LoadLibraryA("msvcrt.dll"),"_vsnprintf"); W=(void*)GetProcAddress(LoadLibraryA("msvcrt.dll"),"_vsnwprintf");
  for (n=0;n<14;n++) for(i=0;i<sizeof F/sizeof *F;i++){int k; for(k=0;k<7;k++) t(n==13?150:n,F[i],v[k]);}
  for (n=1;n<14;n++) { t(n,"%s|","hello"); t(n,"%8s|","hello"); t(n,"%-8s|","hello"); t(n,"%.3s|","hello"); t(n,"%S|",L"hello"); t(n,"%ls|",L"hello"); t(n,"%hs|","hello"); t(n,"%ws|",L"hel"); t(n,"%*d|",6,5); t(n,"%-*d|",6,5); t(n,"%.*s|",2,"hello"); t(n,"%%|"); t(n,"%s|",NULL);
    w(n,L"%s|",L"hello"); w(n,L"%S|","hello"); w(n,L"%hs|","hello"); w(n,L"%ls|",L"hello"); w(n,L"%ws|",L"hello"); w(n,L", a=%ws",L"x86"); w(n,L"%hu.",7); }
  t(100,"%I64d|%I64x|%I64u",-5000000000LL,0x123456789abcdefULL,18000000000000000000ULL); t(100,"%lld|%llx",-5000000000LL,0x123456789abcdefULL); t(100,"%I32d|%I64d",5,-7LL); t(100,"%08I64X|",0xabcLL);
  printf("%d tests, %d differ\n",cnt,bad); return bad; }
