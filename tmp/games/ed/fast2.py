def rep(p,a,b,n=1):
    s=open(p).read()
    assert s.count(a)==n,(p,s.count(a),a[:70]); s=s.replace(a,b); open(p,'w').write(s)
R='/home/claude/wt/games/src/dx/'
rep(R+'dxras.c','''        k = rowkind(l, V); if (k == 2 && r->blend) return 1;
        p = l->argb + V * l->ap + U;
''','''        p = l->argb + V * l->ap + U;
        if (r->blend > 1) {                      /* light added, multiplied (a fade over the whole screen) ... */
            DWORD kr = CH(c, 16) + 1, kg = CH(c, 8) + 1, kb = (c & 0xFF) + 1, ka = (c >> 24) + 1, noa = l->noa ? 0xFF000000UL : 0, keep = r->rtnoa ? 0xFFFFFFUL : 0xFFFFFFFFUL; int white = r->fast == 2 || c == 0xFFFFFFFFUL, pale = !(~c & 0xFFFFFFUL);
#define EACHS(X) for (i = 0; i < n; i++) { DWORD s = p[i] | noa, a; \\
                if (!white) { if (pale) s = (s & 0xFFFFFFUL) | (((s >> 24) * ka << 16) & 0xFF000000UL); else s = ((s & 0xFF0000UL) * kr >> 8 & 0xFF0000UL) | ((s & 0xFF00) * kg >> 8 & 0xFF00) | ((s & 0xFF) * kb >> 8) | (((s >> 24) * ka << 16) & 0xFF000000UL); } \\
                a = s >> 24; if (!a && r->atest) continue; X }
            switch (r->blend) {
            case 2: EACHS(if (s & keep) d[i] = adds(d[i], s);) return 1;
            case 3: EACHS(if (a) { a += a >> 7; d[i] = adds(d[i], MULRB(s, a) | (((s >> 8) & RB) * a & 0xFF00FF00UL)); }) return 1;
            case 4: EACHS(a = 255 - a; if (!a) d[i] = s; else { DWORD q = d[i]; a += a >> 7; d[i] = adds(s, MULRB(q, a) | (((q >> 8) & RB) * a & 0xFF00FF00UL)); }) return 1;
            case 5: EACHS(if ((s & keep) != keep) d[i] = mul4(d[i], s);) return 1;
            case 6: EACHS(if (s & keep) d[i] = mul4(d[i], ~s);) return 1;
            }
            return 0;
        }
        k = rowkind(l, V); if (k == 2 && r->blend) return 1;
''')
rep(R+'dxras.c','''        if (!r->blend || a == 255) for (i = 0; i < n; i++) d[i] = c;
        else if (a) for (i = 0; i < n; i++) OVER(d[i], c, a)
        return 1;''','''        if (r->blend > 1) return 0;
        if (!r->blend || a == 255) for (i = 0; i < n; i++) d[i] = c;
        else if (a) for (i = 0; i < n; i++) OVER(d[i], c, a)
        return 1;''')
rep(R+'dxras.c','''!r->spec && r->as < 0 && r->blend <= 1 && r->cwm == 0xFFFFFFFFUL &&''','''!r->spec && r->as < 0 && r->blend <= 6 && r->cwm == 0xFFFFFFFFUL &&''')
rep(R+'dxras.c','''        (!r->atest || r->atest == 8 || (r->blend == 1 && ((r->atest == 7 && r->aref <= 1) || (r->atest == 5 && r->aref == 0))))) {''','''        (!r->atest || r->atest == 8 || (r->blend && ((r->atest == 7 && r->aref == 1) || (r->atest == 5 && r->aref == 0))))) {''')
# copies between two images: memcpy, only within one image memmove
rep(R+'dxfmt.c','''        for (y = up ? y1 - 1 : y0; up ? y >= y0 : y < y1; y += up ? -1 : 1)
            memmove(''','''        if (d->bits != s->bits) for (y = y0; y < y1; y++) memcpy(d->bits + y * d->pitch + x0 * by, s->bits + (y - a.top + b.top) * s->pitch + (x0 - a.left + b.left) * by, n);
        else for (y = up ? y1 - 1 : y0; up ? y >= y0 : y < y1; y += up ? -1 : 1)
            memmove(''')
