/*
 * tdtest.c - RetroExtender probe: TaskDialogIndirect
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * TDTEST output-file DLL [seconds]
 *
 * Shows a task dialog from the DLL named (COMCTL32.DLL of a system that has
 * one, or REXSHIM.DLL) with a main instruction, content with a hyperlink, an
 * information icon, two radio buttons, two custom buttons and Cancel, a
 * verification check box, expanded information, a footer, a progress bar
 * and the callback timer.  After the given seconds (default 15) the callback
 * clicks the first custom button itself (TDM_CLICK_BUTTON), so the probe
 * ends without anybody there.  Every notification, the results and the
 * HRESULT are written to the output file.
 */
#include <windows.h>
#include <stdio.h>

#include <pshpack1.h>
typedef struct { int id; LPCWSTR text; } TB;
typedef HRESULT (CALLBACK *TCB)(HWND, UINT, WPARAM, LPARAM, LONG_PTR);
typedef struct {
    UINT cbSize; HWND hwndParent; HINSTANCE hInstance; DWORD dwFlags; DWORD dwCommonButtons;
    LPCWSTR pszWindowTitle; LPCWSTR pszMainIcon; LPCWSTR pszMainInstruction; LPCWSTR pszContent;
    UINT cButtons; const TB *pButtons; int nDefaultButton;
    UINT cRadioButtons; const TB *pRadioButtons; int nDefaultRadioButton;
    LPCWSTR pszVerificationText; LPCWSTR pszExpandedInformation; LPCWSTR pszExpandedControlText;
    LPCWSTR pszCollapsedControlText; LPCWSTR pszFooterIcon; LPCWSTR pszFooter;
    TCB pfCallback; LONG_PTR lpCallbackData; UINT cxWidth;
} TDC;
#include <poppack.h>
typedef HRESULT (WINAPI *TDI)(const TDC *, int *, int *, BOOL *);

static FILE *out; static DWORD g_ms = 15000; static int g_pos;

static HRESULT CALLBACK cb(HWND h, UINT n, WPARAM w, LPARAM l, LONG_PTR ref)
{
    char a[300]; int i;
    a[0] = 0;
    if (n == 3 && l) { for (i = 0; ((const WCHAR *)l)[i] && i < 299; i++) a[i] = (char)((const WCHAR *)l)[i]; a[i] = 0; }
    if (n != 4) fprintf(out, "notification %u wparam %lu %s%s ref %ld\n", n, (unsigned long)w, n == 3 ? "href " : "", a, (long)ref);
    fflush(out);
    if (n == 0) { SendMessageA(h, WM_USER + 105, 0, MAKELPARAM(0, 100)); }
    if (n == 4) {                                       /* TDN_TIMER */
        g_pos += 5; if (g_pos > 100) g_pos = 0;
        SendMessageA(h, WM_USER + 106, (WPARAM)g_pos, 0);
        if (w >= g_ms) { fprintf(out, "timer %lu ms: clicking button 101\n", (unsigned long)w); fflush(out); PostMessageA(h, WM_USER + 102, 101, 0); g_ms = 0xFFFFFFFFUL; }
    }
    return S_OK;
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE prev, LPSTR cmd, int show)
{
    char *argv[4]; int argc = 0; char *p = cmd; HMODULE m; TDI f; TDC c; HRESULT hr;
    static const TB btn[] = { { 101, L"&Save the file" }, { 102, L"&Discard it" } };
    static const TB rad[] = { { 201, L"Keep a backup copy" }, { 202, L"Overwrite the original" } };
    int b = -1, r = -1; BOOL v = -1;
    (void)prev; (void)show;
    while (*p && argc < 4) {
        while (*p == ' ') p++;
        if (!*p) break;
        argv[argc++] = p;
        while (*p && *p != ' ') p++;
        if (*p) *p++ = 0;
    }
    if (argc < 2) { MessageBoxA(NULL, "TDTEST output-file DLL [seconds]", "TDTEST", MB_OK); return 2; }
    out = fopen(argv[0], "w");
    if (!out) return 2;
    if (argc > 2) g_ms = (DWORD)atoi(argv[2]) * 1000;
    fprintf(out, "TDTEST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    m = LoadLibraryA(argv[1]);
    if (!m) { fprintf(out, "%s: not loaded, error %lu\n", argv[1], GetLastError()); fclose(out); return 1; }
    f = (TDI)GetProcAddress(m, "TaskDialogIndirect");
    if (!f) f = (TDI)GetProcAddress(m, (LPCSTR)345);
    if (!f) { fprintf(out, "%s: no TaskDialogIndirect\n", argv[1]); fclose(out); return 1; }
    memset(&c, 0, sizeof c);
    c.cbSize = sizeof c;
    c.hInstance = hi;
    c.dwFlags = 0x0001 | 0x0008 | 0x0200 | 0x0800 | 0x0040;   /* hyperlinks, cancellation, progress, timer, expand footer */
    c.dwCommonButtons = 0x08;                                  /* Cancel */
    c.pszWindowTitle = L"RetroExtender task dialog probe";
    c.pszMainIcon = (LPCWSTR)(ULONG_PTR)(WORD)-3;              /* TD_INFORMATION_ICON */
    c.pszMainInstruction = L"Do you want to save the changes?";
    c.pszContent = L"The document \"report.txt\" was changed since it was opened. Details are on <a href=\"https://example.org/help\">the help page</a>.";
    c.cButtons = 2; c.pButtons = btn; c.nDefaultButton = 101;
    c.cRadioButtons = 2; c.pRadioButtons = rad; c.nDefaultRadioButton = 202;
    c.pszVerificationText = L"&Do not ask again";
    c.pszExpandedInformation = L"Size before: 1024 bytes\nSize now: 2048 bytes";
    c.pszFooterIcon = (LPCWSTR)(ULONG_PTR)(WORD)-1;            /* TD_WARNING_ICON */
    c.pszFooter = L"Unsaved changes are lost when the program ends.";
    c.pfCallback = cb;
    c.lpCallbackData = 1234;
    hr = f(&c, &b, &r, &v);
    fprintf(out, "TaskDialogIndirect = 0x%08lx button %d radio %d verification %d\n", (unsigned long)hr, b, r, (int)v);
    fclose(out);
    return 0;
}
