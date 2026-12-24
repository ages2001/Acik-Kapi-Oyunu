#define INITGUID
#include <windows.h>
#include <string.h>
#include <initguid.h>
DEFINE_GUID( IID_IDirectDraw3, 0x618f8ad4,0x8b7a,0x11d0,0x8f,0xcc,0x0,0xc0,0x4f,0xd9,0x18,0x9d );
const char *__cdecl __wine_dbg_strdup(const char *s) { static char b[32][512]; static int k; char *p = b[k++ & 31]; strncpy(p, s, 511); return p; }
unsigned char __cdecl __wine_dbg_get_channel_flags(void *c) { return 0; }
int __cdecl __wine_dbg_output(const char *s) { return 0; }
int __cdecl __wine_dbg_header(int a, void *b, const char *c) { return -1; }
int WINAPI __wine_dbg_write(const char *s, unsigned int n) { return 0; }
