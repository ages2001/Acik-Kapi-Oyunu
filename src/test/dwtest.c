/*
 * dwtest.c - RetroExtender probe: is there a working DirectWrite?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DWTEST [output-file] [text] [family] [dll] [font-folder]
 *        text: plain ASCII, or "u:4E2D,6587,1F600" - code points in hexadecimal
 *
 * Loads dwrite.dll the way programs do (LoadLibrary by name, then
 * DWriteCreateFactory; "dll" names another file, e.g. REXDW.DLL in an
 * installed package's folder, for a look at RetroExtender's DirectWrite
 * without a program around it; "font-folder" adds what a program does for
 * fonts it brings along: a custom font collection from the *.ttf files of
 * that folder, through a collection loader and file enumerator of its own), lists the system font collection, creates a font
 * face of the family (default Arial), maps the text (default "Rex 3.1") to
 * glyphs and has DirectWrite rasterise it; the coverage bitmap is written as
 * character art, so the result can be read in the output file.  Every line
 * says what was asked and what came back - nothing is assumed.
 *
 * The interfaces are called through their vtable slots (dwrite.h order), so
 * the probe builds with any compiler, including ones without dwrite.h.
 */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static FILE *g_out;
static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
    if (g_out) { va_start(ap, fmt); vfprintf(g_out, fmt, ap); va_end(ap); fflush(g_out); }
}

#define VT(o) (*(void ***)(o))
#define RELEASE(o) ((ULONG (WINAPI *)(void *))VT(o)[2])(o)

static const GUID IID_Factory = { 0xb859ee5a, 0xd838, 0x4b5b, { 0xa2, 0xe8, 0x1a, 0xdc, 0x7d, 0x93, 0xdb, 0x48 } };

typedef struct { void *face; float em; UINT32 count; const UINT16 *idx; const float *adv; const void *off; BOOL sideways; UINT32 bidi; } GLYPH_RUN;
typedef struct { UINT16 upem, ascent, descent; INT16 linegap; UINT16 cap, xheight; INT16 ulpos; UINT16 ulthick; INT16 sopos; UINT16 sothick; } FONT_METRICS;
typedef struct { INT32 lsb; UINT32 adv; INT32 rsb, tsb; UINT32 advh; INT32 bsb, vorg; } GLYPH_METRICS;

static void narrow(const WCHAR *w, char *a, int cap)
{
    int i;
    for (i = 0; w[i] && i < cap - 1; i++) a[i] = w[i] < 128 ? (char)w[i] : '?';
    a[i] = 0;
}

/* ---- a custom font collection: loader + enumerator over the *.ttf of one folder ---- */
static const GUID IID_IUnknown_ = { 0x00000000, 0x0000, 0x0000, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_Loader = { 0xcca920e4, 0x52f0, 0x492b, { 0xbf, 0xa8, 0x29, 0xc7, 0x2e, 0xe0, 0xa4, 0x68 } };
static const GUID IID_Enum   = { 0x72755049, 0x5ff7, 0x435d, { 0x83, 0x48, 0x4b, 0xe9, 0x7c, 0xfa, 0x6c, 0x7c } };
static char g_dir[MAX_PATH]; static void *g_fac; static HANDLE g_find = INVALID_HANDLE_VALUE;
static WIN32_FIND_DATAA g_fd; static int g_started, g_files;
struct obj { void **vt; };
static HRESULT WINAPI en_qi(struct obj *o, const GUID *iid, void **out)
{ if (!memcmp(iid, &IID_IUnknown_, 16) || !memcmp(iid, &IID_Enum, 16)) { *out = o; return 0; } *out = NULL; return (HRESULT)0x80004002L; }
static HRESULT WINAPI ld_qi(struct obj *o, const GUID *iid, void **out)
{ if (!memcmp(iid, &IID_IUnknown_, 16) || !memcmp(iid, &IID_Loader, 16)) { *out = o; return 0; } *out = NULL; return (HRESULT)0x80004002L; }
static ULONG WINAPI any_ref(struct obj *o) { (void)o; return 1; }
static HRESULT WINAPI en_next(struct obj *o, BOOL *has)
{
    char pat[MAX_PATH];
    (void)o;
    if (!g_started) {
        g_started = 1;
        lstrcpyA(pat, g_dir); lstrcatA(pat, "\\*.ttf");
        g_find = FindFirstFileA(pat, &g_fd);
        *has = g_find != INVALID_HANDLE_VALUE;
    } else *has = g_find != INVALID_HANDLE_VALUE && FindNextFileA(g_find, &g_fd);
    if (*has) g_files++;
    return 0;
}
static HRESULT WINAPI en_file(struct obj *o, void **file)
{
    char path[MAX_PATH]; WCHAR w[MAX_PATH]; HRESULT hr;
    (void)o;
    lstrcpyA(path, g_dir); lstrcatA(path, "\\"); lstrcatA(path, g_fd.cFileName);
    MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH);
    hr = ((HRESULT (WINAPI *)(void *, const WCHAR *, const FILETIME *, void **))VT(g_fac)[7])(g_fac, w, NULL, file);
    say("  file %s: CreateFontFileReference hr=0x%08lx\n", g_fd.cFileName, (unsigned long)hr);
    return hr;
}
static void *en_vt[] = { (void *)en_qi, (void *)any_ref, (void *)any_ref, (void *)en_next, (void *)en_file };
static struct obj g_enum = { en_vt };
static HRESULT WINAPI ld_create(struct obj *o, void *fac, const void *key, UINT32 keysize, void **out)
{ (void)o; (void)fac; (void)key; (void)keysize; *out = &g_enum; return 0; }
static void *ld_vt[] = { (void *)ld_qi, (void *)any_ref, (void *)any_ref, (void *)ld_create };
static struct obj g_loader = { ld_vt };

static void custom_collection(void *fac, const char *dir)
{
    void *coll = NULL; HRESULT hr; UINT32 n, i; int key = 1;
    { int k; for (k = 0; dir[k] && k < MAX_PATH - 17; k++) g_dir[k] = dir[k]; g_dir[k] = 0; }   /* (NT 3.1 has no lstrcpyn) */
    g_fac = fac;
    hr = ((HRESULT (WINAPI *)(void *, void *))VT(fac)[5])(fac, &g_loader);
    say("RegisterFontCollectionLoader: hr=0x%08lx\n", (unsigned long)hr);
    if (hr < 0) return;
    hr = ((HRESULT (WINAPI *)(void *, void *, const void *, UINT32, void **))VT(fac)[4])(fac, &g_loader, &key, sizeof key, &coll);
    say("CreateCustomFontCollection(%s\\*.ttf): hr=0x%08lx, %d file(s) offered\n", dir, (unsigned long)hr, g_files);
    ((HRESULT (WINAPI *)(void *, void *))VT(fac)[6])(fac, &g_loader);
    if (g_find != INVALID_HANDLE_VALUE) FindClose(g_find);
    if (hr < 0 || !coll) return;
    n = ((UINT32 (WINAPI *)(void *))VT(coll)[3])(coll);
    say("custom collection families: %lu\n", (unsigned long)n);
    for (i = 0; i < n; i++) {
        void *f = NULL, *names = NULL; WCHAR w[128]; char a[128]; UINT32 idx = 0; BOOL ex = FALSE;
        if (((HRESULT (WINAPI *)(void *, UINT32, void **))VT(coll)[4])(coll, i, &f) < 0 || !f) continue;
        if (((HRESULT (WINAPI *)(void *, void **))VT(f)[6])(f, &names) >= 0 && names) {
            static const WCHAR en[] = { 'e', 'n', '-', 'u', 's', 0 };
            HRESULT h2 = ((HRESULT (WINAPI *)(void *, const WCHAR *, UINT32 *, BOOL *))VT(names)[4])(names, en, &idx, &ex);
            w[0] = 0;
            ((HRESULT (WINAPI *)(void *, UINT32, WCHAR *, UINT32))VT(names)[8])(names, ex ? idx : 0, w, 128);
            narrow(w, a, sizeof a);
            say("  %-32s %lu font(s)   (FindLocaleName en-us: hr=0x%08lx exists=%d)\n", a,
                (unsigned long)((UINT32 (WINAPI *)(void *))VT(f)[4])(f), (unsigned long)h2, (int)ex);
            RELEASE(names);
        }
        RELEASE(f);
    }
    RELEASE(coll);
}

int main(int argc, char **argv)
{
    typedef HRESULT (WINAPI *CREATE)(int, const GUID *, void **);
    HMODULE dw; CREATE create; void *fac = NULL, *coll = NULL, *fam = NULL, *font = NULL, *face = NULL, *an = NULL;
    HRESULT hr; UINT32 nfam, i, idx = 0; BOOL exists = FALSE; char mod[MAX_PATH];
    const char *text = argc > 2 ? argv[2] : "Rex 3.1", *family = argc > 3 ? argv[3] : "Arial";
    const char *dll = argc > 4 ? argv[4] : "dwrite.dll";
    WCHAR wfam[64]; UINT32 cps[64]; UINT16 gl[64]; float adv[64]; GLYPH_METRICS gm[64]; FONT_METRICS fm;
    UINT32 n; GLYPH_RUN run; RECT rc; float em = 28.0f;
    DWORD v = GetVersion();

    if (argc > 1 && argv[1][0] && strcmp(argv[1], "-")) g_out = fopen(argv[1], "w");
    say("DWTEST  host GetVersion=0x%08lx\n", (unsigned long)v);

    dw = LoadLibraryA(dll);
    if (!dw) { say("LoadLibrary(%s): FAILED, error %lu\n", dll, (unsigned long)GetLastError()); return 1; }
    mod[0] = 0; GetModuleFileNameA(dw, mod, sizeof mod);
    say("LoadLibrary(%s): ok, module %s\n", dll, mod);
    create = (CREATE)GetProcAddress(dw, "DWriteCreateFactory");
    if (!create) { say("GetProcAddress(DWriteCreateFactory): FAILED\n"); return 1; }
    hr = create(0 /* shared */, &IID_Factory, &fac);
    say("DWriteCreateFactory: hr=0x%08lx factory=%s\n", (unsigned long)hr, fac ? "yes" : "no");
    if (hr < 0 || !fac) return 1;

    if (argc > 5) custom_collection(fac, argv[5]);

    hr = ((HRESULT (WINAPI *)(void *, void **, BOOL))VT(fac)[3])(fac, &coll, FALSE);
    say("GetSystemFontCollection: hr=0x%08lx\n", (unsigned long)hr);
    if (hr < 0 || !coll) return 1;
    nfam = ((UINT32 (WINAPI *)(void *))VT(coll)[3])(coll);
    say("families: %lu\n", (unsigned long)nfam);
    for (i = 0; i < nfam; i++) {
        void *f = NULL, *names = NULL; WCHAR w[128]; char a[128];
        if (((HRESULT (WINAPI *)(void *, UINT32, void **))VT(coll)[4])(coll, i, &f) < 0 || !f) { say("  family %lu: FAILED\n", (unsigned long)i); continue; }
        if (((HRESULT (WINAPI *)(void *, void **))VT(f)[6])(f, &names) >= 0 && names) {
            UINT32 nf = ((UINT32 (WINAPI *)(void *))VT(f)[4])(f);
            w[0] = 0;
            ((HRESULT (WINAPI *)(void *, UINT32, WCHAR *, UINT32))VT(names)[8])(names, 0, w, 128);
            narrow(w, a, sizeof a);
            say("  %-32s %lu font(s)\n", a, (unsigned long)nf);
            RELEASE(names);
        }
        RELEASE(f);
    }

    for (i = 0; family[i] && i < 63; i++) wfam[i] = (WCHAR)(unsigned char)family[i];
    wfam[i] = 0;
    hr = ((HRESULT (WINAPI *)(void *, const WCHAR *, UINT32 *, BOOL *))VT(coll)[5])(coll, wfam, &idx, &exists);
    say("FindFamilyName(%s): hr=0x%08lx exists=%d index=%lu\n", family, (unsigned long)hr, (int)exists, (unsigned long)idx);
    if (hr < 0 || !exists) {
        if (!nfam) { say("no font family at all - nothing to rasterise\n"); return 1; }
        idx = 0; say("using family 0 instead\n");
    }
    hr = ((HRESULT (WINAPI *)(void *, UINT32, void **))VT(coll)[4])(coll, idx, &fam);
    if (hr < 0 || !fam) { say("GetFontFamily: FAILED hr=0x%08lx\n", (unsigned long)hr); return 1; }
    hr = ((HRESULT (WINAPI *)(void *, int, int, int, void **))VT(fam)[7])(fam, 400, 5, 0, &font);
    say("GetFirstMatchingFont(400, normal, upright): hr=0x%08lx\n", (unsigned long)hr);
    if (hr < 0 || !font) return 1;
    hr = ((HRESULT (WINAPI *)(void *, void **))VT(font)[13])(font, &face);
    say("CreateFontFace: hr=0x%08lx\n", (unsigned long)hr);
    if (hr < 0 || !face) return 1;

    memset(&fm, 0, sizeof fm);
    ((void (WINAPI *)(void *, FONT_METRICS *))VT(face)[8])(face, &fm);
    say("metrics: unitsPerEm=%u ascent=%u descent=%u capHeight=%u glyphs=%u\n", fm.upem, fm.ascent, fm.descent, fm.cap,
        (unsigned)((UINT16 (WINAPI *)(void *))VT(face)[9])(face));
    if (!fm.upem) { say("unitsPerEm is 0 - the face has no usable metrics\n"); return 1; }

    if (text[0] == 'u' && text[1] == ':') {                 /* u:4E2D,6587,... */
        const char *q = text + 2;
        for (n = 0; *q && n < 64; n++) {
            UINT32 v = 0;
            for (; *q && *q != ','; q++) v = v * 16 + (UINT32)(*q <= '9' ? *q - '0' : (*q | 32) - 'a' + 10);
            if (*q == ',') q++;
            cps[n] = v;
        }
    } else
    for (n = 0; text[n] && n < 64; n++) cps[n] = (unsigned char)text[n];
    hr = ((HRESULT (WINAPI *)(void *, const UINT32 *, UINT32, UINT16 *))VT(face)[11])(face, cps, n, gl);
    say("GetGlyphIndices(\"%s\"): hr=0x%08lx  ", text, (unsigned long)hr);
    for (i = 0; i < n; i++) say("%u ", gl[i]);
    say("\n");
    if (hr < 0) return 1;
    hr = ((HRESULT (WINAPI *)(void *, const UINT16 *, UINT32, GLYPH_METRICS *, BOOL))VT(face)[10])(face, gl, n, gm, FALSE);
    say("GetDesignGlyphMetrics: hr=0x%08lx  advances ", (unsigned long)hr);
    for (i = 0; i < n; i++) { adv[i] = hr < 0 ? em / 2 : (float)gm[i].adv * em / (float)fm.upem; say("%u ", (unsigned)gm[i].adv); }
    say("\n");

    {   /* what a browser's text measuring asks: IDWriteFontFace1 advances, design units and GDI-compatible */
        static const GUID IID_Face1 = { 0xa71efdb4, 0x9fdb, 0x4838, { 0xad, 0x90, 0xcf, 0xc3, 0xbe, 0x8c, 0x3d, 0xaf } };
        void *f1 = NULL; INT32 av[64]; static const float sizes[] = { 12.0f, 16.0f, 40.0f }; int s;
        hr = ((HRESULT (WINAPI *)(void *, const GUID *, void **))VT(face)[0])(face, &IID_Face1, &f1);
        say("QueryInterface(IDWriteFontFace1): hr=0x%08lx\n", (unsigned long)hr);
        if (hr >= 0 && f1) {
            hr = ((HRESULT (WINAPI *)(void *, UINT32, const UINT16 *, INT32 *, BOOL))VT(f1)[23])(f1, n, gl, av, FALSE);
            say("GetDesignGlyphAdvances: hr=0x%08lx  ", (unsigned long)hr);
            for (i = 0; i < n; i++) say("%ld ", (long)av[i]);
            say("\n");
            for (s = 0; s < 3; s++) {
                hr = ((HRESULT (WINAPI *)(void *, float, float, const void *, BOOL, BOOL, UINT32, const UINT16 *, INT32 *))VT(f1)[24])
                        (f1, sizes[s], 1.0f, NULL, FALSE, FALSE, n, gl, av);
                say("GetGdiCompatibleGlyphAdvances(%d px): hr=0x%08lx  ", (int)sizes[s], (unsigned long)hr);
                for (i = 0; i < n; i++) say("%ld ", (long)av[i]);
                say("\n");
            }
            RELEASE(f1);
        }
        hr = ((HRESULT (WINAPI *)(void *, float, float, const void *, BOOL, const UINT16 *, UINT32, GLYPH_METRICS *, BOOL))VT(face)[17])
                (face, 16.0f, 1.0f, NULL, FALSE, gl, n, gm, FALSE);
        say("GetGdiCompatibleGlyphMetrics(16 px): hr=0x%08lx  advances ", (unsigned long)hr);
        for (i = 0; i < n; i++) say("%u ", (unsigned)gm[i].adv);
        say("\n");
        {   /* a font table, the way a shaper reads one */
            const void *data = NULL; UINT32 size = 0; void *ctx = NULL; BOOL ex = FALSE; unsigned long sum = 0; UINT32 k;
            hr = ((HRESULT (WINAPI *)(void *, UINT32, const void **, UINT32 *, void **, BOOL *))VT(face)[12])
                    (face, 0x78746D68UL /* 'hmtx' */, &data, &size, &ctx, &ex);
            if (hr >= 0 && ex && data) for (k = 0; k < size; k++) sum += ((const BYTE *)data)[k];
            say("TryGetFontTable(hmtx): hr=0x%08lx exists=%d size=%lu byte sum=%lu\n", (unsigned long)hr, (int)ex, (unsigned long)size, sum);
            if (ctx || data) ((void (WINAPI *)(void *, void *))VT(face)[13])(face, ctx);
            hr = ((HRESULT (WINAPI *)(void *, UINT32, const void **, UINT32 *, void **, BOOL *))VT(face)[12])
                    (face, 0x66796C67UL /* 'glyf' */, &data, &size, &ctx, &ex);
            sum = 0;
            if (hr >= 0 && ex && data) for (k = 0; k < size; k += 997) sum += ((const BYTE *)data)[k];
            say("TryGetFontTable(glyf): hr=0x%08lx exists=%d size=%lu sampled sum=%lu\n", (unsigned long)hr, (int)ex, (unsigned long)size, sum);
            if (ctx || data) ((void (WINAPI *)(void *, void *))VT(face)[13])(face, ctx);
        }
    }

    memset(&run, 0, sizeof run);
    run.face = face; run.em = em; run.count = n; run.idx = gl; run.adv = adv;
    hr = ((HRESULT (WINAPI *)(void *, const GLYPH_RUN *, float, const void *, int, int, float, float, void **))VT(fac)[23])
            (fac, &run, 1.0f, NULL, 1 /* ALIASED */, 0 /* natural */, 0.0f, 0.0f, &an);
    say("CreateGlyphRunAnalysis(aliased, %d px): hr=0x%08lx\n", (int)em, (unsigned long)hr);
    if (hr < 0 || !an) return 1;
    memset(&rc, 0, sizeof rc);
    hr = ((HRESULT (WINAPI *)(void *, int, RECT *))VT(an)[3])(an, 0 /* ALIASED_1x1 */, &rc);
    say("GetAlphaTextureBounds: hr=0x%08lx  (%ld,%ld)-(%ld,%ld)\n", (unsigned long)hr, (long)rc.left, (long)rc.top, (long)rc.right, (long)rc.bottom);
    if (hr >= 0 && rc.right > rc.left && rc.bottom > rc.top) {
        int w = rc.right - rc.left, h = rc.bottom - rc.top, x, y; unsigned long set = 0;
        BYTE *bits = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)w * h);
        hr = ((HRESULT (WINAPI *)(void *, int, const RECT *, BYTE *, UINT32))VT(an)[4])(an, 0, &rc, bits, (UINT32)(w * h));
        say("CreateAlphaTexture(%dx%d): hr=0x%08lx\n", w, h, (unsigned long)hr);
        if (hr >= 0) {
            for (y = 0; y < h; y++) {
                char line[200];
                for (x = 0; x < w && x < 198; x++) { line[x] = bits[y * w + x] ? '#' : '.'; if (bits[y * w + x]) set++; }
                line[x] = 0;
                say("%s\n", line);
            }
            say("pixels set: %lu of %lu\n", set, (unsigned long)w * h);
            say(set ? "RESULT: DirectWrite rasterised the text\n" : "RESULT: the texture is EMPTY\n");
        }
    } else say("RESULT: no texture bounds\n");

    RELEASE(an); RELEASE(face); RELEASE(font); RELEASE(fam); RELEASE(coll); RELEASE(fac);
    if (g_out) fclose(g_out);
    return 0;
}
