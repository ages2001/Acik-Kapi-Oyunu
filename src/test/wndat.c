/* wndat.c - which windows are at a point of the screen
 * by the Retro Driver Consortium (initial development: ages2001)
 * WNDAT x y file : WindowFromPoint, and all windows of that program's top window from top to bottom */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static FILE *g_f; static POINT g_p;
static void one(HWND w, int deep)
{
    char c[64], t[40]; RECT r; HWND k; c[0] = t[0] = 0;
    GetClassNameA(w, c, sizeof c); if (GetWindowTextA(w, t, sizeof t) > 0) for (k = NULL; 0; ) ;
    GetWindowRect(w, &r);
    fprintf(g_f, "%*s%c %08lX id %5ld %-22s %4ld,%4ld - %4ld,%4ld %s %s style %08lX ex %08lX '%s'\n", deep * 2, "", PtInRect(&r, g_p) ? '*' : ' ', (unsigned long)(ULONG_PTR)w, (long)GetWindowLongA(w, GWL_ID), c, (long)r.left, (long)r.top, (long)r.right, (long)r.bottom,
            IsWindowVisible(w) ? "vis" : "hid", IsWindowEnabled(w) ? "on " : "off", (unsigned long)GetWindowLongA(w, GWL_STYLE), (unsigned long)GetWindowLongA(w, GWL_EXSTYLE), t);
    { HFONT f = (HFONT)SendMessageA(w, WM_GETFONT, 0, 0); LOGFONTA l; TEXTMETRICA m; char face[40]; HDC dc = GetDC(w); HGDIOBJ o;      /* the font asked for (a handle of another program's: NT tells its LOGFONT too) */
      if (f && GetObjectA(f, sizeof l, &l) && (o = SelectObject(dc, f)) != NULL) {
          face[0] = 0; GetTextFaceA(dc, sizeof face, face); GetTextMetricsA(dc, &m);
          fprintf(g_f, "%*s  font '%s' %ld weight %ld charset %d -> '%s' %ld weight %ld\n", deep * 2, "", l.lfFaceName, (long)l.lfHeight, (long)l.lfWeight, l.lfCharSet, face, (long)m.tmHeight, (long)m.tmWeight);
          SelectObject(dc, o);
      }
      ReleaseDC(w, dc); }
    for (k = GetWindow(w, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) one(k, deep + 1);
}
int main(int c, char **v)
{
    HWND w, t; if (c < 4) return 1;
    g_p.x = atoi(v[1]); g_p.y = atoi(v[2]); g_f = fopen(v[3], "w"); if (!g_f) return 1;
    if (c > 4) Sleep(1000 * atoi(v[4]));
    w = WindowFromPoint(g_p); fprintf(g_f, "WindowFromPoint(%ld,%ld) = %08lX\n", (long)g_p.x, (long)g_p.y, (unsigned long)(ULONG_PTR)w);
    for (t = w; t && GetParent(t); t = GetParent(t)) ;
    if (t) one(t, 0);
    fprintf(g_f, "end\n"); fclose(g_f); return 0;
}
