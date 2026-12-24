def rep(p,a,b,n=1):
    s=open(p,encoding='latin-1',newline='').read()
    assert s.count(a)==n,(p,s.count(a),a[:70]); s=s.replace(a,b); open(p,'w',encoding='latin-1',newline='').write(s)
R='/home/claude/wt/games/'
rep(R+'src/core/rexpe.h',''' *   outfile - patched copy to create (may equal infile to patch in place)
''',''' *   outfile - patched copy to create (may equal infile to patch in place, but
 *             not for a file of 4 MB and more with data behind its last section)
''')
rep(R+'src/core/rexpe.h','''void rexpe_set_iatrel(int on);
''','''void rexpe_set_iatrel(int on);
/* called while a big file is copied (bytes done, bytes in all); NULL: nobody */
void rexpe_set_progress(void (*fn)(long done, long total));
''')
rep(R+'src/core/rexpe.c','''/* the changed image as a new file with one section more:''','''static void (*g_progress)(long, long);
void rexpe_set_progress(void (*fn)(long done, long total)) { g_progress = fn; }
/* the changed image as a new file with one section more:''')
rep(R+'src/core/rexpe.c','''        ok = fread(cb, 1, k, f) == k && fwrite(cb, 1, k, of) == k;
    }
''','''        ok = fread(cb, 1, k, f) == k && fwrite(cb, 1, k, of) == k;
        if (g_progress) g_progress(v->size - left + (long)k, v->size);
    }
''')
rep(R+'src/loader/rexldr.c','''/* Is 'a' present and at least as new as 'b'?''','''/* A big game is copied once when it is prepared (376 MB took 3.5 minutes on
 * NT 3.1 in the test machine): a small window says what is going on. */
static HWND g_pwin; static char g_pname[64];
static void prep_progress(long done, long total)
{
    static int last; int pc = (int)((double)done * 100.0 / total), i; char b[200]; MSG m; HFONT f; HDC dc; TEXTMETRICA tm;
    if (total < 0x2000000L) return;                                     /* 32 MB: a moment */
    if (!g_pwin) {
        int w = 380, h, sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN); HWND t;
        f = (HFONT)GetStockObject(ANSI_VAR_FONT); dc = GetDC(NULL); f = (HFONT)SelectObject(dc, f); GetTextMetricsA(dc, &tm); SelectObject(dc, f); ReleaseDC(NULL, dc);
        h = 5 * tm.tmHeight + GetSystemMetrics(SM_CYCAPTION) + 2 * GetSystemMetrics(SM_CYDLGFRAME);
        g_pwin = CreateWindowA("STATIC", REX_NAME, WS_POPUP | WS_CAPTION | WS_DLGFRAME, (sw - w) / 2, (sh - h) / 2, w, h, NULL, NULL, NULL, NULL);
        if (!g_pwin) return;
        t = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE | SS_CENTER, 8, tm.tmHeight, w - 16 - 2 * GetSystemMetrics(SM_CXDLGFRAME), 3 * tm.tmHeight, g_pwin, (HMENU)1, NULL, NULL);
        SendMessageA(t, WM_SETFONT, (WPARAM)GetStockObject(ANSI_VAR_FONT), 0);
        last = -1; ShowWindow(g_pwin, SW_SHOWNORMAL); SetForegroundWindow(g_pwin);
    }
    if (pc != last) {
        wsprintfA(b, "Preparing %s for this version of Windows.\\nThis is done only once.\\n%d %%", g_pname, pc);
        SetDlgItemTextA(g_pwin, 1, b); UpdateWindow(g_pwin); last = pc;
    }
    for (i = 0; i < 20 && PeekMessageA(&m, NULL, 0, 0, PM_REMOVE); i++) DispatchMessageA(&m);
    if (done >= total) { DestroyWindow(g_pwin); g_pwin = NULL; }
}

/* Is 'a' present and at least as new as 'b'?''')
rep(R+'src/loader/rexldr.c','''            rc = rexpe_patch_ex2(src, dst, grp, ng, (const char *const (*)[2])ren, nr,
                                 (const char *const (*)[2])pre, np, &nredir, &nrn, err, errsz);
''','''            rex_strlcpy(g_pname, rex_basename(src), sizeof g_pname); rexpe_set_progress(prep_progress);
            rc = rexpe_patch_ex2(src, dst, grp, ng, (const char *const (*)[2])ren, nr,
                                 (const char *const (*)[2])pre, np, &nredir, &nrn, err, errsz);
            if (g_pwin) { DestroyWindow(g_pwin); g_pwin = NULL; }        /* (it ended early) */
''')
