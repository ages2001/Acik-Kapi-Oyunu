/*
 * RetroExtender - REX64: USER32.DLL for x64 programs on 32-bit Windows: the
 * functions that only calculate.  All others are calls into REX64.EXE.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#define _USER32_
#include "rex.h"
#define EMPTY(r) ((r)->left >= (r)->right || (r)->top >= (r)->bottom)
EXP BOOL WINAPI SetRect(LPRECT r, int a, int b, int c, int d) { if (!r) return 0; r->left = a; r->top = b; r->right = c; r->bottom = d; return 1; }
EXP BOOL WINAPI SetRectEmpty(LPRECT r) { return SetRect(r, 0, 0, 0, 0); }
EXP BOOL WINAPI CopyRect(LPRECT d, const RECT *s) { if (!d || !s) return 0; *d = *s; return 1; }
EXP BOOL WINAPI IsRectEmpty(const RECT *r) { return !r || EMPTY(r); }
EXP BOOL WINAPI PtInRect(const RECT *r, POINT p) { return r && p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom; }
EXP BOOL WINAPI OffsetRect(LPRECT r, int x, int y) { if (!r) return 0; r->left += x; r->right += x; r->top += y; r->bottom += y; return 1; }
EXP BOOL WINAPI InflateRect(LPRECT r, int x, int y) { if (!r) return 0; r->left -= x; r->right += x; r->top -= y; r->bottom += y; return 1; }
EXP BOOL WINAPI EqualRect(const RECT *a, const RECT *b) { return a && b && a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom; }
EXP BOOL WINAPI IntersectRect(LPRECT d, const RECT *a, const RECT *b)
{
    RECT r; if (!d || !a || !b) return 0; if (EMPTY(a) || EMPTY(b) || a->left >= b->right || b->left >= a->right || a->top >= b->bottom || b->top >= a->bottom) { SetRectEmpty(d); return 0; }
    r.left = a->left > b->left ? a->left : b->left; r.top = a->top > b->top ? a->top : b->top; r.right = a->right < b->right ? a->right : b->right; r.bottom = a->bottom < b->bottom ? a->bottom : b->bottom; *d = r; return 1;
}
EXP BOOL WINAPI UnionRect(LPRECT d, const RECT *a, const RECT *b)
{
    RECT r; if (!d || !a || !b) return 0; if (EMPTY(a)) { if (EMPTY(b)) { SetRectEmpty(d); return 0; } *d = *b; return 1; } if (EMPTY(b)) { *d = *a; return 1; }
    r.left = a->left < b->left ? a->left : b->left; r.top = a->top < b->top ? a->top : b->top; r.right = a->right > b->right ? a->right : b->right; r.bottom = a->bottom > b->bottom ? a->bottom : b->bottom; *d = r; return 1;
}
EXP int WINAPI GetMouseMovePointsEx(UINT z, LPMOUSEMOVEPOINT a, LPMOUSEMOVEPOINT b, int n, DWORD r) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return -1; }
EXP UINT WINAPI GetRegisteredRawInputDevices(PRAWINPUTDEVICE d, PUINT n, UINT z) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return ~0u; }
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)why; (void)r; return 1; }
