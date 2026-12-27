/*
 * rexosver.h - RetroExtender: the Windows versions a program can be told it runs on
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * One table for every part that deals with the "compatibility mode":
 *
 *   REXCORE   answers GetVersion / GetVersionEx / VerifyVersionInfo /
 *             RtlGetVersion / GetProductInfo from the selected entry;
 *   REXCFG    (per program) and REXCFG /G (system-wide default) list the
 *             entries; REXPROP shows the same page in Explorer;
 *   REXSETUP  accepts CompatMode= in a package and writes it to the profile.
 *
 * Where the mode comes from, first match wins:
 *
 *   1. the program's profile (<exe>.RXP):  CompatMode=<key>
 *        "default"  -> go on with 2.          "none" -> the real version
 *      (the older  SpoofVersion=maj.min[.build]  [+ SpoofPlatform=1|2]  is
 *       still read when CompatMode is absent)
 *   2. the system-wide default: HKEY_LOCAL_MACHINE\SOFTWARE\RetroExtender,
 *      value "CompatMode" (REG_SZ, a key of the table or "none")
 *   3. nothing set: the real version.
 *
 * The table holds every DOS-based Windows from Windows 95 on and every
 * NT-based Windows from NT 3.1 to Windows 11, client and server.
 */
#ifndef REXOSVER_H
#define REXOSVER_H

#include <windows.h>

typedef struct {
    const char *key;        /* what profiles and the registry store */
    const char *label;      /* what the settings dialog shows */
    BYTE  plat;             /* 1 = DOS-based (VER_PLATFORM_WIN32_WINDOWS), 2 = NT */
    BYTE  product;          /* wProductType: 1 workstation, 3 server */
    WORD  major, minor;
    DWORD build;
    WORD  sp;               /* service pack number (NT) */
    const char *csd;        /* szCSDVersion */
    DWORD ptype;            /* GetProductInfo answer (PRODUCT_*), 0 = undefined */
} REX_OSVER;

static const REX_OSVER REX_OSVERS[] = {
    /* ---- DOS-based ---- */
    { "WIN95",    "Windows 95",                         1, 1,  4,  0,   950, 0, "",               0 },
    { "WIN95B",   "Windows 95 OSR2",                    1, 1,  4,  0,  1111, 0, " B",             0 },
    { "WIN98",    "Windows 98",                         1, 1,  4, 10,  1998, 0, "",               0 },
    { "WIN98SE",  "Windows 98 Second Edition",          1, 1,  4, 10,  2222, 0, " A",             0 },
    { "WINME",    "Windows Millennium Edition",         1, 1,  4, 90,  3000, 0, "",               0 },
    /* ---- NT-based ---- */
    { "NT31",     "Windows NT 3.1",                     2, 1,  3, 10,   511, 3, "Service Pack 3", 0 },
    { "NT35",     "Windows NT 3.5",                     2, 1,  3, 50,   807, 3, "Service Pack 3", 0 },
    { "NT351",    "Windows NT 3.51",                    2, 1,  3, 51,  1057, 5, "Service Pack 5", 0 },
    { "NT40",     "Windows NT 4.0",                     2, 1,  4,  0,  1381, 6, "Service Pack 6", 0 },
    { "WIN2K",    "Windows 2000",                       2, 1,  5,  0,  2195, 4, "Service Pack 4", 0 },
    { "WINXP",    "Windows XP",                         2, 1,  5,  1,  2600, 3, "Service Pack 3", 0 },
    { "WINXP64",  "Windows XP Professional x64 Edition",2, 1,  5,  2,  3790, 2, "Service Pack 2", 0 },
    { "WIN2K3",   "Windows Server 2003",                2, 3,  5,  2,  3790, 2, "Service Pack 2", 0 },
    { "VISTA",    "Windows Vista",                      2, 1,  6,  0,  6002, 2, "Service Pack 2", 0x01 /* ULTIMATE */ },
    { "WIN2K8",   "Windows Server 2008",                2, 3,  6,  0,  6002, 2, "Service Pack 2", 0x07 /* STANDARD_SERVER */ },
    { "WIN7",     "Windows 7",                          2, 1,  6,  1,  7601, 1, "Service Pack 1", 0x01 },
    { "WIN2K8R2", "Windows Server 2008 R2",             2, 3,  6,  1,  7601, 1, "Service Pack 1", 0x07 },
    { "WIN8",     "Windows 8",                          2, 1,  6,  2,  9200, 0, "",               0x30 /* PROFESSIONAL */ },
    { "WIN2K12",  "Windows Server 2012",                2, 3,  6,  2,  9200, 0, "",               0x07 },
    { "WIN81",    "Windows 8.1",                        2, 1,  6,  3,  9600, 0, "",               0x30 },
    { "WIN2K12R2","Windows Server 2012 R2",             2, 3,  6,  3,  9600, 0, "",               0x07 },
    { "WIN10",    "Windows 10",                         2, 1, 10,  0, 19045, 0, "",               0x30 },
    { "WIN2K16",  "Windows Server 2016",                2, 3, 10,  0, 14393, 0, "",               0x07 },
    { "WIN2K19",  "Windows Server 2019",                2, 3, 10,  0, 17763, 0, "",               0x07 },
    { "WIN2K22",  "Windows Server 2022",                2, 3, 10,  0, 20348, 0, "",               0x07 },
    { "WIN11",    "Windows 11",                         2, 1, 10,  0, 26100, 0, "",               0x30 },
    { "WIN2K25",  "Windows Server 2025",                2, 3, 10,  0, 26100, 0, "",               0x07 },
};
#define REX_OSVER_COUNT ((int)(sizeof REX_OSVERS / sizeof REX_OSVERS[0]))

#define REX_COMPAT_KEY    "SOFTWARE\\RetroExtender"
#define REX_COMPAT_VALUE  "CompatMode"

static const REX_OSVER *rexos_find(const char *key)
{
    int i;
    if (!key) return NULL;
    while (*key == ' ') key++;
    for (i = 0; i < REX_OSVER_COUNT; i++)
        if (!lstrcmpiA(key, REX_OSVERS[i].key)) return &REX_OSVERS[i];
    return NULL;
}

/* the entry an old SpoofVersion=maj.min line means (client edition, NT unless plat says 1) */
static const REX_OSVER *rexos_by_version(int major, int minor, int plat)
{
    int i;
    for (i = 0; i < REX_OSVER_COUNT; i++)
        if (REX_OSVERS[i].major == major && REX_OSVERS[i].minor == minor &&
            (!plat || REX_OSVERS[i].plat == plat) && REX_OSVERS[i].product == 1)
            return &REX_OSVERS[i];
    return NULL;
}

/* system-wide default: "" when none is stored */
static void rexos_global_get(char *out, int cap)
{
    HKEY k; DWORD t = 0, n = (DWORD)cap;
    out[0] = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, REX_COMPAT_KEY, 0, KEY_READ, &k)) return;
    if (RegQueryValueExA(k, REX_COMPAT_VALUE, 0, &t, (BYTE *)out, &n) || t != REG_SZ) out[0] = 0;
    out[cap - 1] = 0;
    RegCloseKey(k);
}

/* store ("" or "none" removes the default); returns 1 on success */
static int rexos_global_set(const char *key)
{
    HKEY k; DWORD disp; LONG r;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, REX_COMPAT_KEY, 0, NULL, 0, KEY_WRITE, NULL, &k, &disp)) return 0;
    if (!key || !*key || !lstrcmpiA(key, "none")) {
        r = RegDeleteValueA(k, REX_COMPAT_VALUE);
        if (r == ERROR_FILE_NOT_FOUND) r = 0;
    } else
        r = RegSetValueExA(k, REX_COMPAT_VALUE, 0, REG_SZ, (const BYTE *)key, lstrlenA(key) + 1);
    RegCloseKey(k);
    return r == 0;
}

#endif /* REXOSVER_H */
