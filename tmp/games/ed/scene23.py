p='/home/claude/wt/games/src/test/d9test.c'
s=open(p).read()
a='''static const struct { const char *n; void (*f)(void); } g_s[] = {'''
assert s.count(a)==1
s=s.replace(a,'''/* what 2D games draw: hundreds of upright rectangles - whole, soft, faded, tinted, mirrored, scaled, half a pixel off, over the edge, as list, strip, fan, with indexes - and a sky */
static DWORD g_rnd = 1; static int rnd(int n) { g_rnd = g_rnd * 1103515245UL + 12345; return (int)((g_rnd >> 16) % (DWORD)n); }
static void s_game(void)
{
    IDirect3DTexture9 *t[5]; int i, k, j; TL v[6]; static const WORD ix[2][6] = { { 0, 1, 2, 2, 1, 3 }, { 0, 1, 2, 1, 3, 2 } };
    t[0] = tex(0, 32, 1, D3DFMT_A8R8G8B8); t[1] = tex(1, 64, 1, D3DFMT_A8R8G8B8); t[2] = tex(2, 32, 1, D3DFMT_X8R8G8B8); t[3] = tex(4, 48, 1, D3DFMT_A4R4G4B4); t[4] = tex(3, 16, 1, D3DFMT_A1R5G5B5);
    C(SetFVF, (D, FTL)); g_rnd = 7;
    settex(0, t[1]); TSS(0, D3DTSS_COLOROP, 3); TSS(0, D3DTSS_ALPHAOP, 3); TSS(0, D3DTSS_COLORARG1, 2); TSS(0, D3DTSS_COLORARG2, 0); TSS(0, D3DTSS_ALPHAARG1, 2); TSS(0, D3DTSS_ALPHAARG2, 0);
    for (i = 0; i < 4; i++) { v[i].x = (i & 1) ? W - 0.5f : -0.5f; v[i].y = (i & 2) ? H - 0.5f : -0.5f; v[i].z = 0; v[i].w = 1; v[i].c = (i & 2) ? 0xFFFFE8B0UL : 0xFF4070F0UL; v[i].u = v[i].v = 0; }
    { TL q[4]; q[0] = v[0]; q[1] = v[1]; q[2] = v[3]; q[3] = v[2]; C(DrawPrimitiveUP, (D, D3DPT_TRIANGLEFAN, 2, q, sizeof v[0])); }
    TSS(0, D3DTSS_COLOROP, 4); TSS(0, D3DTSS_ALPHAOP, 4); RS(D3DRS_ALPHABLENDENABLE, 1); RS(D3DRS_SRCBLEND, 5); RS(D3DRS_DESTBLEND, 6); RS(D3DRS_ALPHATESTENABLE, 1); RS(D3DRS_ALPHAREF, 1); RS(D3DRS_ALPHAFUNC, 7);
    for (i = 0; i < 260; i++) {
        static const int ts[5] = { 32, 64, 32, 48, 16 }; int w, h, x, y, flip = rnd(8), n; DWORD c; float off = rnd(5) ? 0.5f : 0.0f;
        k = rnd(5); n = ts[k]; settex(0, t[k]); w = h = n; if (!rnd(6)) { w = n / 2 + rnd(n); h = n / 2 + rnd(n); }
        x = rnd(W + 40) - 40; y = rnd(H + 40) - 40; c = rnd(3) ? 0xFFFFFFFFUL : rnd(2) ? ((DWORD)rnd(256) << 24) | 0xFFFFFFUL : ((DWORD)rnd(256) << 24) | ((DWORD)rnd(256) << 16) | ((DWORD)rnd(256) << 8) | (DWORD)rnd(256);
        j = rnd(4); SMP(0, D3DSAMP_MAGFILTER, 1 + (j & 1)); SMP(0, D3DSAMP_MINFILTER, 1 + (j & 1)); SMP(0, D3DSAMP_ADDRESSU, j & 2 ? 3 : 1); SMP(0, D3DSAMP_ADDRESSV, j & 2 ? 3 : 1);
        RS(D3DRS_ALPHABLENDENABLE, rnd(7) != 0); RS(D3DRS_CULLMODE, rnd(9) ? 1 : 2 + rnd(2));
        for (j = 0; j < 4; j++) { v[j].x = x + (j & 1 ? w : 0) - off; v[j].y = y + (j & 2 ? h : 0) - off; v[j].z = 0; v[j].w = 1; v[j].c = c; v[j].u = ((j & 1) != 0) ^ (flip == 1) ? 1.0f : 0.0f; v[j].v = ((j & 2) != 0) ^ (flip == 2) ? 1.0f : 0.0f; if (flip == 3) { float q = v[j].u; v[j].u = v[j].v; v[j].v = q; } if (flip == 4) v[j].c = (j & 1) ? 0xFFFFFFFFUL : 0x80FF8040UL; }
        switch (i % 4) {
        case 0: C(DrawPrimitiveUP, (D, D3DPT_TRIANGLESTRIP, 2, v, sizeof v[0])); break;
        case 1: C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 4, 2, ix[0], D3DFMT_INDEX16, v, sizeof v[0])); break;
        case 2: C(DrawIndexedPrimitiveUP, (D, D3DPT_TRIANGLELIST, 0, 4, 2, ix[1], D3DFMT_INDEX16, v, sizeof v[0])); break;
        default: { TL q[6]; for (j = 0; j < 6; j++) q[j] = v[ix[0][j]]; C(DrawPrimitiveUP, (D, D3DPT_TRIANGLELIST, 2, q, sizeof v[0])); }
        }
    }
    settex(0, NULL); for (i = 0; i < 5; i++) rel(t[i]);
}
'''+a)
s=s.replace('''{ "two textures, light", s_two } };''','''{ "two textures, light", s_two }, { "a 2D game", s_game } };''')
open(p,'w').write(s)
