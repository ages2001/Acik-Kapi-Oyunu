/*
 * RetroExtender - REXSHIM: rectangle functions that take a NULL pointer.
 *
 * Copyright (C) 2026 ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * USER32's rectangle helpers of Windows NT 4.0 and later return FALSE for a
 * NULL rectangle; NT 3.x's write through it.  Measured: Notepad++ 8.9.9.1 on
 * NT 3.1 stopped with "Exception On WM_CREATE: Access violation" -
 * SetRectEmpty(NULL) from the ReactOS common controls (USER32+0x9ED1).
 * On NT 3.x these take their place, the same results otherwise.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

static int nt3x94(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3;
}

REXAPI BOOL WINAPI rex_SetRectEmpty(LPRECT r)
{
    if (!r) return FALSE;
    r->left = r->top = r->right = r->bottom = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetRect(LPRECT r, int l, int t, int rt, int b)
{
    if (!r) return FALSE;
    r->left = l; r->top = t; r->right = rt; r->bottom = b;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CopyRect(LPRECT d, const RECT *s)
{
    if (!d || !s) return FALSE;
    *d = *s;
    return TRUE;
}
REXAPI BOOL WINAPI rex_IsRectEmpty(const RECT *r)
{
    if (!r) return TRUE;
    return r->left >= r->right || r->top >= r->bottom;
}
REXAPI BOOL WINAPI rex_InflateRect(LPRECT r, int dx, int dy)
{
    if (!r) return FALSE;
    r->left -= dx; r->top -= dy; r->right += dx; r->bottom += dy;
    return TRUE;
}
REXAPI BOOL WINAPI rex_OffsetRect(LPRECT r, int dx, int dy)
{
    if (!r) return FALSE;
    r->left += dx; r->top += dy; r->right += dx; r->bottom += dy;
    return TRUE;
}
REXAPI BOOL WINAPI rex_EqualRect(const RECT *a, const RECT *b)
{
    if (!a || !b) return FALSE;
    return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom;
}
REXAPI BOOL WINAPI rex_PtInRect(const RECT *r, POINT p)
{
    if (!r) return FALSE;
    return p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom;
}
REXAPI BOOL WINAPI rex_IntersectRect(LPRECT d, const RECT *a, const RECT *b)
{
    RECT t;
    if (!d || !a || !b) return FALSE;
    if (rex_IsRectEmpty(a) || rex_IsRectEmpty(b) || a->left >= b->right || b->left >= a->right ||
        a->top >= b->bottom || b->top >= a->bottom) { rex_SetRectEmpty(d); return FALSE; }
    t.left = a->left > b->left ? a->left : b->left;
    t.top = a->top > b->top ? a->top : b->top;
    t.right = a->right < b->right ? a->right : b->right;
    t.bottom = a->bottom < b->bottom ? a->bottom : b->bottom;
    *d = t;
    return TRUE;
}
REXAPI BOOL WINAPI rex_UnionRect(LPRECT d, const RECT *a, const RECT *b)
{
    RECT t;
    if (!d || !a || !b) return FALSE;
    if (rex_IsRectEmpty(a)) { if (rex_IsRectEmpty(b)) { rex_SetRectEmpty(d); return FALSE; } *d = *b; return TRUE; }
    if (rex_IsRectEmpty(b)) { *d = *a; return TRUE; }
    t.left = a->left < b->left ? a->left : b->left;
    t.top = a->top < b->top ? a->top : b->top;
    t.right = a->right > b->right ? a->right : b->right;
    t.bottom = a->bottom > b->bottom ? a->bottom : b->bottom;
    *d = t;
    return TRUE;
}

/* the names REXSHIM takes over on NT 3.x (rexhost.h's rexh_rect says the same at install time) */
int rexsh_rect_override(const char *name)
{
    static const char *const n[] = { "SetRectEmpty", "SetRect", "CopyRect", "IsRectEmpty", "InflateRect",
                                     "OffsetRect", "EqualRect", "PtInRect", "IntersectRect", "UnionRect" };
    int i;
    if (!nt3x94()) return 0;
    for (i = 0; i < (int)(sizeof n / sizeof n[0]); i++) if (!lstrcmpA(name, n[i])) return 1;
    return 0;
}
