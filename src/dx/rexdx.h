/*
 * rexdx.h - RetroExtender DirectX (REXDX.DLL): what its parts share
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXDX is DirectX for the Windows versions that have none (Windows NT 3.x,
 * Windows 95 before anybody installed it) or an older one (NT 4.0 ends at
 * DirectX 3): DirectDraw 1-7, Direct3D 8 and 9, DirectInput, DirectSound.
 * There is no display or sound driver to ask for help there, so everything
 * is done by the processor and shown with GDI, heard through waveOut.
 *
 *   dxmain.c    entry points, memory, trace
 *   dxfmt.c     pixel formats, DXT textures, copying images
 *   dxscreen.c  a finished frame to the screen (any colour depth of GDI)
 *   dxras.c     the rasteriser: triangles, texture stages, blending, depth
 *   dxtnl.c     vertices: fetch, transform, light, fog, clip
 *   dxres.c     Direct3D objects both versions share: device state, textures,
 *               buffers, surfaces, state blocks
 *   dxsh.c      vertex and pixel shaders
 *   d3d9.c, d3d8.c   the two interfaces
 *   ddraw.c, d3d7.c      DirectDraw 1-7 and the Direct3D 2-7 that lives on it
 *   dinput.c, dsound.c, dplay.c (DirectPlay and DirectMusic: nothing behind them)
 *   dxcom.c (class objects), dxspy.c (a log of all calls)
 *
 * Rule of the house: what is not done says so - a capability bit that is not
 * set, an error code - and never reports success.
 *
 * Imports only what Windows NT 3.1 has (tools/verify_build.py checks).
 */
#ifndef REXDX_H
#define REXDX_H

#include <windows.h>
#include <string.h>

/* ---- dxmain.c ---------------------------------------------------------- */
void *rx_alloc(DWORD n);                        /* zeroed; NULL when there is none */
void  rx_free(void *p);
void  rx_log(const char *fmt, ...);             /* a line in REX_TRACE's file */
double rx_now(void);                            /* a clock in milliseconds */
void  rx_once(const char *what);                /* the same, once per text: things a program asked for and did not get */
extern HINSTANCE rx_inst;
extern int rx_tracing;
int   rx_has_sse2(void);                        /* the processor has SSE2 and the system lets programs use it */
#define RXN 256                                 /* longest run of pixels handled at once */

/* nearest integer, without the C library's rounding mode changes */
#if defined(__GNUC__) && ((defined(__i386__) && defined(__SSE2_MATH__)) || defined(__x86_64__))      /* the second build of dxras.c in OPENGL32.DLL (tools/mkgl.sh); REX64's REXDX.DLL (src/rex64/build64.sh) */
#define RX_F2I_INLINE 1
#include <emmintrin.h>
static __inline__ int rx_f2if(float v) { return _mm_cvtss_si32(_mm_set_ss(v)); }
static __inline__ int rx_f2id(double v) { return _mm_cvtsd_si32(_mm_set_sd(v)); }
#define rx_f2i(v) __builtin_choose_expr(__builtin_types_compatible_p(__typeof__(v), float), rx_f2if((float)(v)), rx_f2id((double)(v)))
#elif defined(__GNUC__) && defined(__i386__)
#define RX_F2I_INLINE 1
static __inline__ int rx_f2i(double v) { int r; __asm__ __volatile__ ("fistpl %0" : "=m"(r) : "t"(v) : "st"); return r; }
#else
int rx_f2i(double v);
#endif
#ifdef __WATCOMC__
#pragma aux rx_f2i = "sub esp,4" "fistp dword ptr [esp]" "pop eax" parm [8087] value [eax] modify exact [eax];
#endif
#define RX_MIN(a, b) ((a) < (b) ? (a) : (b))
#define RX_MAX(a, b) ((a) > (b) ? (a) : (b))

/* ---- dxspy.c ----------------------------------------------------------- */
typedef struct { const void *const *t; int n; const char *name; } RXTAB;         /* a table of methods */
#define RXTAB_OF(v, name) { (const void *const *)&(v), (int)(sizeof(v) / sizeof(void *)), name }
void rx_spy(const RXTAB *t);                    /* REX_DXAPI: every call of them as a line in the trace */
extern const RXTAB rx_tabs_dd[], rx_tabs_d3[], rx_tabs_d8[], rx_tabs_d9[], rx_tabs_ds[], rx_tabs_d3s[], rx_tabs_di[], rx_tabs_dp[];

/* ---- dxfmt.c ----------------------------------------------------------- */
/* formats carry Direct3D's numbers everywhere, DirectDraw included */
#define RXF_R8G8B8   20
#define RXF_A8R8G8B8 21
#define RXF_X8R8G8B8 22
#define RXF_R5G6B5   23
#define RXF_X1R5G5B5 24
#define RXF_A1R5G5B5 25
#define RXF_A4R4G4B4 26
#define RXF_R3G3B2   27
#define RXF_A8       28
#define RXF_X4R4G4B4 30
#define RXF_A8B8G8R8 32
#define RXF_X8B8G8R8 33
#define RXF_P8       41
#define RXF_L8       50
#define RXF_A8L8     51
#define RXF_A4L4     52
#define RXF_A2B10G10R10 31
#define RXF_G16R16   34
#define RXF_A2R10G10B10 35
#define RXF_A16B16G16R16 36
#define RXF_V8U8     60
#define RXF_Q8W8V8U8 63
#define RXF_V16U16   64
#define RXF_L16      81
#define RXF_R16F     111
#define RXF_G16R16F  112
#define RXF_A16B16G16R16F 113
#define RXF_R32F     114
#define RXF_G32R32F  115
#define RXF_A32B32G32R32F 116
#define RXF_D32      71
#define RXF_D15S1    73
#define RXF_D24S8    75
#define RXF_D24X8    77
#define RXF_D16      80
#define RXF_D24FS8   83
#define RXF_4CC(a, b, c, d) ((DWORD)(a) | ((DWORD)(b) << 8) | ((DWORD)(c) << 16) | ((DWORD)(d) << 24))
#define RXF_INTZ     RXF_4CC('I', 'N', 'T', 'Z')      /* a depth buffer whose depth a shader may read (ATI, NVIDIA, Intel) */
#define RXF_DF24     RXF_4CC('D', 'F', '2', '4')
#define RXF_DF16     RXF_4CC('D', 'F', '1', '6')
#define RXF_NULL     RXF_4CC('N', 'U', 'L', 'L')      /* a target nobody looks at */
#define RXF_ATI2     RXF_4CC('A', 'T', 'I', '2')      /* two channels, each packed as DXT5's alpha */
#define RXF_ATI1     RXF_4CC('A', 'T', 'I', '1')
#define RXF_DXT(n) ((DWORD)'D' | ((DWORD)'X' << 8) | ((DWORD)'T' << 16) | ((DWORD)('0' + (n)) << 24))

typedef struct { DWORD fmt; int bits; int an, rn, gn, bn; int as, rs, gs, bs; } RXFMT;     /* width and position of the channels */
const RXFMT *rx_fmt(DWORD fmt);                 /* NULL: not a colour format this library draws with */
int   rx_isdxt(DWORD fmt);
int   rx_isdepth(DWORD fmt); int rx_iswide(DWORD fmt); extern void (*rx_wide)(DWORD fmt, BYTE *p, DWORD *argb, int n, int write);
int   rx_pitch(DWORD fmt, int w);               /* bytes from row to row (DXT: from block row to block row), a multiple of 4 */
int   rx_rows(DWORD fmt, int h);                /* rows (DXT: block rows) */
void  rx_to32(DWORD fmt, const BYTE *s, DWORD *d, int n, const DWORD *pal);          /* to A8R8G8B8; no alpha in the format: FF */
void  rx_from32(DWORD fmt, const DWORD *s, BYTE *d, int n);
void  rx_dxt32(DWORD fmt, const BYTE *s, int pitch, int w, int h, DWORD *d, int dpitch);  /* a whole DXT image to A8R8G8B8, dpitch in pixels */
DWORD rx_color(DWORD fmt, DWORD argb);          /* one colour in the format */

typedef struct { BYTE *bits; int pitch, w, h; DWORD fmt; const DWORD *pal; } RXIMG;
#define RX_FLT_POINT  0
#define RX_FLT_LINEAR 1
int   rx_copy(const RXIMG *d, const RECT *dr, const RXIMG *s, const RECT *sr, int filter);   /* scaled, any formats; 1 done */
void  rx_fill(const RXIMG *d, const RECT *r, DWORD raw);                                     /* a raw pixel value */

/* ---- dxscreen.c -------------------------------------------------------- */
#define RXS_STRETCH 1                           /* the picture fills dst; otherwise 1:1 from its left top corner */
void rx_show(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags); void rx_show_dc(HDC to, const RXIMG *im, const RECT *src, const RECT *dst);
void rx_show_part(HWND w, const RXIMG *im, const RECT *src, const RECT *dst, DWORD flags, const RECT *part);     /* part: only there something changed */
int  rx_screen_bpp(void);
DWORD rx_screen_fmt(void);                      /* the Direct3D format closest to the screen's */
void rx_view(HWND w, int mw, int mh, const RECT *r);                  /* full screen: the mode played and where its picture is (NULL: all of the window) */
void rx_view_point(int *x, int *y);
void rx_cover(HWND w, int on);                  /* full screen: the window covers the screen (on) or goes back (off) */
HDC  rx_dc_open(const RXIMG *im, HBITMAP *bm, void **bits);      /* a DC with the picture in it ... */
void rx_dc_close(HDC dc, HBITMAP bm, void *bits, const RXIMG *im, int back);   /* ... and what was drawn back into it */

#endif /* REXDX_H */
