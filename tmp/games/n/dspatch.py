p='dxsnd.h'; s=open(p).read()
s=s.replace('''    float gl, gr, pitch;                        /* what the place in space does to left, right and frequency */
''','''    float gl, gr, pitch;                        /* what the place in space does to left, right and frequency */
    struct DSFXE *fx; int nfx, locked; BYTE *fxd; long fxahead;     /* SetFX: the effects; the sound behind them, as long as the buffer; how many frames of it are ready from pos on */
''')
open(p,'w').write(s)
p='dsound.c'; s=open(p).read()
s=s.replace('''notifications.  The play cursor''','''notifications.  A buffer with DSBCAPS_CTRLFX can have effects (dsfx.c): they
 * work on a copy of its sound, just before that is mixed.  The play cursor''')
s=s.replace('''Not there, and said so: effects,
 * recording, property sets.''','''Not there, and said so: recording,
 * property sets.''')
s=s.replace('''static void mix(DSBUF *b,''','''typedef struct DSFXE { GUID cls; void *mo, *ip; } DSFXE;
HRESULT rx_fx_ask(void *mo, const GUID *id, void **o); void rx_fx_close(void *mo, void *ip); void rx_fx_run(void *ip, BYTE *d, DWORD n);                /* dsfx.c */
HRESULT rx_fx_open(const GUID *cls, WAVEFORMATEX *w, void **mo, void **ip);
/* the next frames (need of them from the present place on) go through the effects */
static void feed(DSBUF *b, DWORD fr, long need)
{
    DWORD a = b->wf.nBlockAlign, at, k; int i;
    if (!b->loop && need > (long)(fr - b->pos)) need = (long)(fr - b->pos);
    while (b->fxahead < need) {
        at = (b->pos + (DWORD)b->fxahead) % fr; k = RX_MIN((DWORD)(need - b->fxahead), fr - at);
        memcpy(b->fxd + at * a, b->mem->d + at * a, k * a);
        for (i = 0; i < b->nfx; i++) rx_fx_run(b->fx[i].ip, b->fxd + at * a, k * a);
        b->fxahead += (long)k;
    }
}
static void mix(DSBUF *b,''')
s=s.replace('''        if (k < 1) k = 1;
        if (!mute''','''        if (k < 1) k = 1;
        if (b->nfx) feed(b, fr, (long)(((double)b->frac + (double)k * step) / 65536.0) + 2);
        if (!mute''')
s=s.replace('''mix16s : mix16m)
                (b->mem->d, b->pos''','''mix16s : mix16m)
                (b->nfx ? b->fxd : b->mem->d, b->pos''')
s=s.replace('''{   double e = (double)b->pos * 65536.0 + b->frac + (double)k * step; b->pos = (DWORD)(e / 65536.0); b->frac = (DWORD)(e - b->pos * 65536.0); }''','''{   double e = (double)b->pos * 65536.0 + b->frac + (double)k * step; DWORD was = b->pos; b->pos = (DWORD)(e / 65536.0); b->frac = (DWORD)(e - b->pos * 65536.0); b->fxahead -= (long)(b->pos - was); if (b->fxahead < 0) b->fxahead = 0; }''')
s=s.replace('''else { b->play = 0; b->pos = 0; b->frac = 0; b->endq''','''else { b->play = 0; b->pos = 0; b->frac = 0; b->fxahead = 0; b->endq''')
s=s.replace('''static void buf_free(DSBUF *b)
{
    DSBUF **p;
''','''static void fx_drop(DSFXE *e, int n, BYTE *d) { int i; for (i = 0; i < n; i++) rx_fx_close(e[i].mo, e[i].ip); rx_free(e); rx_free(d); }
static void buf_free(DSBUF *b)
{
    DSBUF **p;
''')
s=s.replace('''    if (!rexl_add(&b->mem->ref, -1)) rx_free(b->mem);
''','''    if (b->nfx) fx_drop(b->fx, b->nfx, b->fxd);
    if (!rexl_add(&b->mem->ref, -1)) rx_free(b->mem);
''')
s=s.replace('''    if (n2) *n2 = k < n && p2 ? n - k : 0;
    return DS_OK;''','''    if (n2) *n2 = k < n && p2 ? n - k : 0;
    b->locked++;
    return DS_OK;''')
s=s.replace('''{ (void)T; (void)p1; (void)n1; (void)p2; (void)n2; return DS_OK; }''','''{ B(T); (void)p1; (void)n1; (void)p2; (void)n2; if (b->locked) b->locked--; return DS_OK; }''')
s=s.replace('''b->pos = b->heard = frame; b->frac = 0;''','''b->pos = b->heard = frame; b->frac = 0; b->fxahead = 0;''')
i=s.index('static DSAPI b_SetFX('); j=s.index('static const IDirectSoundBuffer8Vtbl g_bvt = {')
s=s[:i]+'''/* the effects in their order (what is answered when: Wine's tests on Windows) */
static DSAPI b_SetFX(IDirectSoundBuffer8 *T, DWORD n, LPDSEFFECTDESC e, LPDWORD r)
{
    B(T); DSFXE *f = NULL, *of; BYTE *d = NULL, *od; DWORD i, k; HRESULT h = DS_OK; int on;
    if (n ? !e : e || r) return DSERR_INVALIDPARAM;
    if (!(b->flags & DSBCAPS_CTRLFX)) return DSERR_CONTROLUNAVAIL;
    if (b->play || b->locked) return DSERR_INVALIDCALL;
    for (i = 0; i < n; i++) if (e[i].dwSize != sizeof *e) return DSERR_INVALIDPARAM;
    if (r) for (i = 0; i < n; i++) r[i] = DSFXR_UNKNOWN;
    if (n && ((f = (DSFXE *)rx_alloc(n * sizeof *f)) == NULL || (d = (BYTE *)rx_alloc(b->size)) == NULL)) { rx_free(f); return DSERR_OUTOFMEMORY; }
    for (i = 0; i < n; i++) {
        f[i].cls = e[i].guidDSFXClass;
        h = (e[i].dwFlags & (DSFX_LOCHARDWARE | DSFX_LOCSOFTWARE)) == DSFX_LOCHARDWARE ? DSERR_FXUNAVAILABLE : rx_fx_open(&f[i].cls, &b->wf, &f[i].mo, &f[i].ip);
        if (h != DS_OK) break;
        if (r) r[i] = DSFXR_PRESENT;
    }
    if (h != DS_OK) { rx_log("sound: effect %08lX: %08lX", e[i].guidDSFXClass.Data1, h); fx_drop(f, (int)i, d); f = NULL; d = NULL; n = 0; }
    else if (r) for (k = 0; k < n; k++) r[k] = DSFXR_LOCSOFTWARE;
    enter(); of = b->fx; od = b->fxd; on = b->nfx; b->fx = f; b->fxd = d; b->nfx = (int)n; b->fxahead = 0; leave();
    if (on) fx_drop(of, on, od);
    return h;
}
static DSAPI b_AcquireResources(IDirectSoundBuffer8 *T, DWORD f, DWORD n, LPDWORD r) { B(T); DWORD i; (void)f; if (n && (!r || n != (DWORD)b->nfx)) return DSERR_INVALIDPARAM; for (i = 0; i < n; i++) r[i] = DSFXR_LOCSOFTWARE; return DS_OK; }
static DSAPI b_GetObjectInPath(IDirectSoundBuffer8 *T, REFGUID a, DWORD i, REFGUID r, LPVOID *o)
{
    static const GUID all = { 0xAA114DE5, 0xC262, 0x4169, { 0xA1, 0xC8, 0x23, 0xD6, 0x98, 0xCC, 0x73, 0xB5 } };
    B(T); int k;
    if (!o) return DSERR_INVALIDPARAM;
    for (k = 0; k < b->nfx; k++) if ((is(a, &all) || is(a, &b->fx[k].cls)) && !i--) return rx_fx_ask(b->fx[k].mo, r, o);
    return DSERR_OBJECTNOTFOUND;
}
'''+s[j:]
s=s.replace('''    if (e->dwFlags & DSBCAPS_CTRLFX) { rx_once("DirectSound: effects"); return DSERR_CONTROLUNAVAIL; }
''','')
s=s.replace('''        if (e->lpwfxFormat || e->dwBufferBytes) return DSERR_INVALIDPARAM;
''','''        if (e->lpwfxFormat || e->dwBufferBytes || (e->dwFlags & DSBCAPS_CTRLFX)) return DSERR_INVALIDPARAM;
''')
open(p,'w').write(s)
p='dxcom.c'; s=open(p).read()
s=s.replace('''HRESULT rx_i3dl2_com(const GUID *id, void **o);                     /* dsfx.c */
''','''HRESULT rx_fx_com(const GUID *cls, const GUID *id, void **o);       /* dsfx.c: DirectSound's effects */
''')
s=s.replace(''' } }, rx_dmusic_com },       /* CLSID_DirectMusic */
    { f_vt, { 0xEF985E71, 0xD5C7, 0x42D4, { 0xBA, 0x4D, 0x2D, 0x07, 0x3E, 0x2E, 0x96, 0xF4 } }, rx_i3dl2_com } };      /* CLSID_DirectSoundI3DL2ReverbDMO */''',''' } }, rx_dmusic_com },       /* CLSID_DirectMusic */
#define FXC(a, b, c, d, e, f, g, h, i, j, k) { f_vt, { a, b, c, { d, e, f, g, h, i, j, k } }, NULL }        /* GUID_DSFX_STANDARD_... */
    FXC(0xDAFD8210, 0x5711, 0x4B91, 0x9F, 0xE3, 0xF7, 0x5B, 0x7A, 0xE2, 0x79, 0xBF), FXC(0xEFE6629C, 0x81F7, 0x4281, 0xBD, 0x91, 0xC9, 0xD6, 0x04, 0xA9, 0x5A, 0xF6),      /* GARGLE, CHORUS */
    FXC(0xEFCA3D92, 0xDFD8, 0x4672, 0xA6, 0x03, 0x74, 0x20, 0x89, 0x4B, 0xAD, 0x98), FXC(0xEF3E932C, 0xD40B, 0x4F51, 0x8C, 0xCF, 0x3F, 0x98, 0xF1, 0xB2, 0x9D, 0x5D),      /* FLANGER, ECHO */
    FXC(0xEF114C90, 0xCD1D, 0x484E, 0x96, 0xE5, 0x09, 0xCF, 0xAF, 0x91, 0x2A, 0x21), FXC(0xEF011F79, 0x4000, 0x406D, 0x87, 0xAF, 0xBF, 0xFB, 0x3F, 0xC3, 0x9D, 0x57),      /* DISTORTION, COMPRESSOR */
    FXC(0x120CED89, 0x3BF4, 0x4173, 0xA1, 0x32, 0x3C, 0xB4, 0x06, 0xCF, 0x32, 0x31), FXC(0xEF985E71, 0xD5C7, 0x42D4, 0xBA, 0x4D, 0x2D, 0x07, 0x3E, 0x2E, 0x96, 0xF4),      /* PARAMEQ, I3DL2REVERB */
    FXC(0x87FC0268, 0x9A55, 0x4360, 0x95, 0xAA, 0x00, 0x4A, 0x1D, 0x9D, 0xE2, 0x6C) };                                                                                    /* WAVES_REVERB */''')
s=s.replace('''return outer ? CLASS_E_NOAGGREGATION : me->make(id, o);''','''return outer ? CLASS_E_NOAGGREGATION : me->make ? me->make(id, o) : rx_fx_com(&me->id, id, o);''')
open(p,'w').write(s)
