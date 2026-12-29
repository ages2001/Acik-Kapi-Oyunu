/* ILT: levels of integrity.  The first process makes things of its own level and one labelled low, then a child of low integrity tries to write to both */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <sddl.h>
#include <aclapi.h>
#include <stdio.h>
#include <stdlib.h>
static char dir[8] = "D:"; static const char *F(const char *n) { static char b[4][80]; static int i; char *p = b[i++ & 3]; sprintf(p, "%s\\ILT%s%s", dir, *n ? "\\" : "", n); return p; }
static int bad; static void t(const char *n, int ok) { DWORD e = GetLastError(); printf("%s: %s", n, ok ? "right" : "WRONG"); if (!ok) { printf(" (error %lu)", e); bad++; } printf("\n"); fflush(stdout); }
static DWORD level(HANDLE tk) { BYTE b[100]; DWORD n = 0; TOKEN_MANDATORY_LABEL *l = (void*)b; if (!GetTokenInformation(tk, TokenIntegrityLevel, b, sizeof b, &n)) return ~0u; return *GetSidSubAuthority(l->Label.Sid, 0); }
static BOOL setlevel(HANDLE tk, const char *s) { TOKEN_MANDATORY_LABEL l; BOOL r; ConvertStringSidToSidA(s, &l.Label.Sid); l.Label.Attributes = SE_GROUP_INTEGRITY; r = SetTokenInformation(tk, TokenIntegrityLevel, &l, sizeof l + 12); return r; }
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_USER + 7) { *(LONG*)GetWindowLongPtrA(h, GWLP_USERDATA) += 1; return 77; } if (m == WM_USER + 8) return 78; return DefWindowProcA(h, m, w, l); }
static int denied(HANDLE h) { DWORD e = GetLastError(); if (h && h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 0; } SetLastError(e); return e == ERROR_ACCESS_DENIED; }
static int child(DWORD ppid, HWND w)
{
    if (GetFileAttributesA(F("MEDIUM.TXT")) == ~0u) strcpy(dir, "C:");
    HANDLE h, tk; HKEY k; DWORD x = 1, n; LONG r; char b[20];
    OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &tk); t("child: it is low", level(tk) == 0x1000); t("child: it cannot go up", !setlevel(tk, "S-1-16-8192"));
    h = CreateFileA(F("MEDIUM.TXT"), GENERIC_READ, 1, 0, 3, 0, 0); t("child: reads a file of medium level", h != INVALID_HANDLE_VALUE); CloseHandle(h); t("child: may not write to it", denied(CreateFileA(F("MEDIUM.TXT"), GENERIC_WRITE, 0, 0, 3, 0, 0))); t("child: nor delete it", !DeleteFileA(F("MEDIUM.TXT")) && GetLastError() == 5); t("child: nor make one beside it", denied(CreateFileA(F("NEW.TXT"), GENERIC_WRITE, 0, 0, 2, 0, 0)));
    r = RegOpenKeyExA(HKEY_CURRENT_USER, "Software", 0, KEY_READ, &k); t("child: reads the registry", !r); t("child: may not write there", RegSetValueExA(k, "ILT", 0, REG_DWORD, (BYTE*)&x, 4) == 5 && RegSetValueExA(HKEY_CURRENT_USER, "ILT", 0, REG_DWORD, (BYTE*)&x, 4) == 5); RegCloseKey(k); t("child: nor open it for that", RegOpenKeyExA(HKEY_CURRENT_USER, "Software", 0, KEY_WRITE, &k) == 5);
    t("child: an event of medium level", denied(OpenEventA(EVENT_MODIFY_STATE, 0, "ILT medium"))); h = OpenEventA(EVENT_MODIFY_STATE, 0, "ILT low"); t("child: one that is labelled low", h != 0 && SetEvent(h)); h = OpenEventA(SYNCHRONIZE, 0, "ILT medium"); t("child: waiting for the other is allowed", h != 0);
    h = CreateEventA(0, 1, 0, "ILT mine"); t("child: its own", h != 0); t("child: opens its own again", OpenEventA(EVENT_MODIFY_STATE, 0, "ILT mine") != 0);
    t("child: the parent's process", denied(OpenProcess(PROCESS_VM_WRITE | PROCESS_VM_OPERATION, 0, ppid))); t("child: may ask about it", (h = OpenProcess(PROCESS_QUERY_INFORMATION, 0, ppid)) != 0); CloseHandle(h);
    SetLastError(0); t("child: a message to its window", !SendMessageA(w, WM_USER + 7, 0, 0) && GetLastError() == 5); t("child: one that only asks", GetWindowTextA(w, b, 20) > 0 && SendMessageA(w, WM_GETTEXT, 20, (LPARAM)b) > 0); t("child: one it has let in", SendMessageA(w, WM_USER + 8, 0, 0) == 78);
    t("child: no hook into all programs", !SetWindowsHookExA(WH_GETMESSAGE, (HOOKPROC)wp, GetModuleHandleA(0), 0)); printf("child: %d wrong\n", bad); return bad;
}
int main(int c, char **v)
{
    HANDLE tk, lo, e1, e2, f; char me[MAX_PATH], cmd[400]; STARTUPINFOA s; PROCESS_INFORMATION pi; DWORD x = 99, n; PSECURITY_DESCRIPTOR sd; SECURITY_ATTRIBUTES sa = { sizeof sa, 0, 0 }; HWND w; WNDCLASSA wc; LONG hits = 0; MSG m; ACL *sl = 0; WCHAR wme[MAX_PATH], wcmd[400]; STARTUPINFOW sw; BYTE db[2000]; TOKEN_DEFAULT_DACL *dd = (void*)db;
    if (c > 2) return child(atoi(v[1]), (HWND)(ULONG_PTR)strtoul(v[2], 0, 16));
    OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &tk); t("this process is medium", level(tk) == 0x2000); if (!CreateDirectoryA(F(""), 0) && GetLastError() != ERROR_ALREADY_EXISTS) { strcpy(dir, "C:"); CreateDirectoryA(F(""), 0); } printf("in %s\n", F("")); f = CreateFileA(F("MEDIUM.TXT"), GENERIC_WRITE, 0, 0, 2, 0, 0); CloseHandle(f);
    t("DuplicateTokenEx", DuplicateTokenEx(tk, TOKEN_ALL_ACCESS, 0, SecurityImpersonation, TokenPrimary, &lo)); t("a token becomes low", setlevel(lo, "S-1-16-4096") && level(lo) == 0x1000); t("the process does not", level(tk) == 0x2000);
    { HANDLE d2; DuplicateHandle(GetCurrentProcess(), lo, GetCurrentProcess(), &d2, 0, 0, 2); t("another handle of it says the same", level(d2) == 0x1000); t("and one made of it", DuplicateToken(lo, SecurityImpersonation, &d2) && level(d2) == 0x1000); }
    e1 = CreateEventA(0, 1, 0, "ILT medium"); t("from text with a label", ConvertStringSecurityDescriptorToSecurityDescriptorA("D:(A;;GA;;;WD)S:(ML;;NW;;;LW)", 1, &sd, 0)); sa.lpSecurityDescriptor = sd; e2 = CreateEventA(&sa, 1, 0, "ILT low"); t("an event with it", e2 != 0);
    { PSECURITY_DESCRIPTOR g; SYSTEM_MANDATORY_LABEL_ACE *a; t("its label is asked", !GetSecurityInfo(e2, SE_KERNEL_OBJECT, LABEL_SECURITY_INFORMATION, 0, 0, 0, &sl, &g) && GetAce(sl, 0, (void**)&a) && a->Header.AceType == 0x11 && *GetSidSubAuthority(&a->SidStart, 0) == 0x1000); }
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.lpszClassName = "ILTW"; RegisterClassA(&wc); w = CreateWindowA("ILTW", "ILT window", WS_OVERLAPPED, 0, 0, 100, 100, 0, 0, 0, 0); SetWindowLongPtrA(w, GWLP_USERDATA, (LONG_PTR)&hits); { BOOL (WINAPI *cf)(HWND, UINT, DWORD, void*) = (void*)GetProcAddress(GetModuleHandleA("USER32.DLL"), "ChangeWindowMessageFilterEx"); t("one message is let in", cf && cf(w, WM_USER + 8, 1, 0)); } t("own message", SendMessageA(w, WM_USER + 7, 0, 0) == 77);
    GetModuleFileNameW(0, wme, MAX_PATH); wsprintfW(wcmd, L"\"%s\" %d %x", wme, GetCurrentProcessId(), (DWORD)(ULONG_PTR)w); memset(&sw, 0, sizeof sw); sw.cb = sizeof sw; t("the low child", CreateProcessAsUserW(lo, 0, wcmd, 0, 0, 0, 0, 0, 0, &sw, &pi));
    while (MsgWaitForMultipleObjects(1, &pi.hProcess, 0, 90000, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&m); GetExitCodeProcess(pi.hProcess, &x); t("the child found all right", x == 0); t("no message came through", hits == 1);
    t("the event it was allowed", WaitForSingleObject(e2, 0) == 0); t("the file is there", GetFileAttributesA(F("MEDIUM.TXT")) != ~0u && GetFileAttributesA(F("NEW.TXT")) == ~0u); printf("%d wrong\n", bad); return bad;
}
