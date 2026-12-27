/*
 * dxver.h - one DLL for many versions: D3DX9_24.DLL to D3DX9_43.DLL and
 *           D3DCOMPILER_33.DLL to D3DCOMPILER_47.DLL
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine builds each version from the same sources with another number.  Here
 * there is one file; REXLDR copies it under the name that is asked for
 * (ROSRT.INI [from]), and the number is read from that name.
 */
#ifndef REX_DXVER_H
#define REX_DXVER_H
static unsigned rex_dx_version(unsigned other)
{
    static unsigned ver; extern IMAGE_DOS_HEADER __ImageBase; char f[MAX_PATH]; DWORD n, i; unsigned v = 0, m = 1;
    if (ver) return ver;
    n = GetModuleFileNameA((HMODULE)&__ImageBase, f, sizeof f);
    if (!n || n >= sizeof f) return ver = other;
    for (i = n; i && f[i - 1] != '.' && f[i - 1] != '\\'; i--) ;
    if (!i || f[i - 1] != '.') i = n + 1;                       /* (no extension) */
    for (i--; i && f[i - 1] >= '0' && f[i - 1] <= '9' && m < 1000; i--, m *= 10) v += (unsigned)(f[i - 1] - '0') * m;
    return ver = v >= 24 && v <= 47 ? v : other;
}
#endif
