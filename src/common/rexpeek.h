/*
 * rexpeek.h - the PM_QS_ flags of PeekMessage where the system does not know them
 * by the Retro Driver Consortium (initial development: ages2001)   (REXSHIM: NT 3.1 - NT 4.0; REXUNI: Windows 95)
 *
 * Since Windows 98 / 2000 the high word of PeekMessage's flags says which kinds
 * of messages are wanted (the QS_ numbers).  An older system answers such a call
 * with FALSE and ERROR_INVALID_FLAGS, or gives any message.  COM waits with it
 * ("only sent messages and painting"), so do Chromium and .NET: their message
 * loops lost what came in between.
 *
 * Here each kind is asked for by its range of message numbers.  When two ranges
 * of posted messages both have one, the older one is taken.  Seen with
 * src/test/peektest.c: NT 3.1 refuses each of these calls (error 1004).
 */
#ifndef REXPEEK_H
#define REXPEEK_H
typedef BOOL (WINAPI *REXPEEKFN)(LPMSG, HWND, UINT, UINT, UINT);
static BOOL rexpeek_range(REXPEEKFN f, LPMSG m, HWND h, UINT a, UINT b, UINT lo, UINT hi, UINT fl)
{
    if (a || b) { if (lo < a) lo = a; if (hi > b) hi = b; if (lo > hi) return FALSE; }
    return f(m, h, lo, hi, fl);
}
static BOOL rexpeek_qs(REXPEEKFN f, LPMSG m, HWND h, UINT a, UINT b, UINT fl)
{
    static const WORD post[][2] = { { 0x0001, 0x000E }, { 0x0010, 0x009F }, { 0x00AE, 0x00FF }, { 0x010A, 0x0112 }, { 0x0114, 0x01FF }, { 0x020F, 0xFFFF } };
    static const WORD input[][2] = { { 0x0100, 0x0109 }, { 0x0200, 0x020E }, { 0x00A0, 0x00AD } };
    UINT q = fl >> 16, k, best = 0; MSG t, b1; BOOL r = FALSE;
    fl &= 0xFFFF;
    if (q & 0x0098 /* QS_POSTMESSAGE, QS_HOTKEY, QS_TIMER */) {
        /* the first of the queue as it stands, when it is one of these: two posted in the same tick keep their order */
        if (f(&t, h, a, b, fl & ~1U))
            for (k = 0; k < 6; k++) if (t.message >= post[k][0] && t.message <= post[k][1]) { if (fl & 1) return rexpeek_range(f, m, h, a, b, t.message, t.message, fl); *m = t; return TRUE; }
        for (k = 0; k < 6; k++)
            if (rexpeek_range(f, &t, h, a, b, post[k][0], post[k][1], fl & ~1U /* PM_REMOVE */) && (!r || (LONG)(t.time - b1.time) < 0)) { b1 = t; best = k; r = TRUE; }
        if (r) { if (!(fl & 1)) { *m = b1; return TRUE; } if (rexpeek_range(f, m, h, a, b, post[best][0], post[best][1], fl)) return TRUE; }
    }
    if (q & 0x0007 /* QS_INPUT */)
        for (k = 0; k < 3; k++) if (rexpeek_range(f, m, h, a, b, input[k][0], input[k][1], fl)) return TRUE;
    if ((q & 0x0020 /* QS_PAINT */) && rexpeek_range(f, m, h, a, b, 0x000F, 0x000F, fl)) return TRUE;
    if ((q & 0x0098) && rexpeek_range(f, m, h, a, b, 0x0113 /* WM_TIMER */, 0x0113, fl)) return TRUE;
    if (q == 0x0040 /* QS_SENDMESSAGE */) f(&t, h, 0x000F, 0x000F, fl & ~1U);            /* (any look delivers what was sent) */
    return FALSE;
}
#endif
