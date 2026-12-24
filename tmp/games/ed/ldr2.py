def rep(p,a,b,n=1):
    s=open(p,encoding='latin-1',newline='').read()
    assert s.count(a)==n,(p,s.count(a),a[:70]); s=s.replace(a,b); open(p,'w',encoding='latin-1',newline='').write(s)
R='/home/claude/wt/games/'
rep(R+'src/loader/rexldr.c','''        char bd[MAX_PATH];
        rex_path_join(dir, "_REX", bd, MAX_PATH);
        if (free_busy(d, bd)) CopyFileA(s, d, FALSE);
    }
}''','''        char bd[MAX_PATH]; DWORD e = GetLastError();
        rex_path_join(dir, "_REX", bd, MAX_PATH);
        if (!free_busy(d, bd) || !CopyFileA(s, d, FALSE)) ldr_trace("REXLDR could not renew", d, e, GetLastError());
    }
}''')
rep(R+'src/loader/rexldr.c','''        g_pwin = CreateWindowA("STATIC", REX_NAME, WS_POPUP | WS_CAPTION | WS_DLGFRAME, (sw - w) / 2, (sh - h) / 2, w, h, NULL, NULL, NULL, NULL);
''','''        {   WNDCLASSA wc;                                               /* (white before Windows 95, grey from then on: what its static text has) */
            memset(&wc, 0, sizeof wc); wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "RexPrepare"; wc.hCursor = LoadCursorA(NULL, IDC_WAIT);
            wc.hbrBackground = (HBRUSH)(ULONG_PTR)((LOBYTE(LOWORD(GetVersion())) < 4 ? COLOR_WINDOW : COLOR_BTNFACE) + 1);
            RegisterClassA(&wc);
        }
        g_pwin = CreateWindowA("RexPrepare", REX_NAME, WS_POPUP | WS_CAPTION | WS_DLGFRAME, (sw - w) / 2, (sh - h) / 2, w, h, NULL, NULL, GetModuleHandleA(NULL), NULL);
''')
