/*
 * wrtcore.h - RetroExtender's Windows Runtime: a view and its window (wrtcore.c, wrtdisp.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef WRTCORE_H
#define WRTCORE_H
typedef struct CVIEW {
    struct CVIEW *next; DWORD tid; HWND h, hq; WO *win, *disp, *view, *splash, *av, *di; int ismain;      /* hq: where tasks are announced; av: ApplicationView, di: DisplayInformation */
    void *tasks; int quit, stop, closed, shown, visible, max, full, drawn, inside, nocur; HCURSOR cur; COLORREF back; int minw, minh; float w, hh;
    struct CVIEW *prime; int px, py; WPARAM keys; LONG style; RECT was; int over; RECT wasov;        /* over: a small window that stays on top (CompactOverlay), wasov: where it was before */
    /* for XAML (wrtxaml.c): */
    int  (*input)(struct CVIEW *v, const char *ev, WO *args); int (*hook)(struct CVIEW *v, UINT m, WPARAM w, LPARAM l, LRESULT *r); void (*sized)(struct CVIEW *v); void (*paint)(struct CVIEW *v, HDC dc, const RECT *r); void (*suspending)(struct CVIEW *v, WO *args); void *xw; WO *xwin;
} CVIEW;
CVIEW *wc_view(void); CVIEW *wc_main(void);                  /* of this thread; the first one */
CVIEW *wc_isle(HWND parent);                                 /* a child window of a window of the program's */
CVIEW *wc_make(int is_main); CVIEW *wc_worker(void);          /* worker: only a dispatcher, no window (CoreIndependentInputSource) */
void wc_show(CVIEW *v); void wc_visible(CVIEW *v, int on); void wc_drawn(CVIEW *v); void wc_loop(CVIEW *v);
int  wc_post(CVIEW *v, int prio, void *handler);
WO  *wc_launch(void);
WO  *wc_point(int x, int y, WPARAM keys, int wheel, int horz, int kind);
HRESULT wc_run(void (*body)(void *), void *ctx, IUnknown *src);
/* wrtdisp.c */
int  wd_launch(FSIZE *s, int *full);                         /* the size a program wants for its first window */
void wd_full(CVIEW *v, int on); void wd_changed(CVIEW *v); int wd_colour(const char *s, COLORREF *c); HICON wd_icon(void);
void wd_splash(CVIEW *v, HDC dc); void wd_splashrect(CVIEW *v, FRECT *r);
#endif
