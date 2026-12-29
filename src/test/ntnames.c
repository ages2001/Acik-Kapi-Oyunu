/*
 * ntnames.c - names of NTDLL of Windows XP to 7, imported by name as programs do: do they answer as documented?
 * by the Retro Driver Consortium (initial development: ages2001)
 * NTNAMES OUT.TXT
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o; static int bad; static HMODULE n;
static void is(const char *w, int ok, long v) { if (!ok) bad++; fprintf(o, "  %-46s %08lx  %s\n", w, v, ok ? "right" : "WRONG"); fflush(o); }
static FARPROC have(const char *a) { FARPROC f = GetProcAddress(n, a); if (!f) { bad++; fprintf(o, "  %s: MISSING\n", a); } return f; }
#define F(t, name, args) typedef t (WINAPI *T_##name) args; T_##name name = (T_##name)have(#name);
static HANDLE g_e; static DWORD WINAPI waiter(void *p) { (void)p; return WaitForSingleObject(g_e, 5000); }
int main(int c, char **v)
{
    HANDLE t; DWORD x, i; char u8[32]; WCHAR w[32]; ULONG got; long s;
    if (c < 2 || !(o = fopen(v[1], "w"))) return 2; n = GetModuleHandleA("ntdll.dll");
    { F(LONG, NtSetEventBoostPriority, (HANDLE)) if (NtSetEventBoostPriority) {
        g_e = CreateEventA(NULL, FALSE, FALSE, NULL); t = CreateThread(NULL, 0, waiter, NULL, 0, &x); Sleep(200); s = NtSetEventBoostPriority(g_e); WaitForSingleObject(t, 6000); GetExitCodeThread(t, &x);
        is("NtSetEventBoostPriority, a thread waits", s == 0 && x == WAIT_OBJECT_0, s); s = NtSetEventBoostPriority((HANDLE)0x7770); is("... a handle that is none", s == (long)0xC0000008L, s); } }
    { F(LONG, RtlUnicodeToUTF8N, (char *, ULONG, ULONG *, const WCHAR *, ULONG)) static const WCHAR a[] = { 'A', 0x131, 0x20AC, 0xD83D, 0xDE00, 0xD800 }; if (RtlUnicodeToUTF8N) {
        s = RtlUnicodeToUTF8N(u8, 32, &got, a, 10); is("RtlUnicodeToUTF8N", s == 0 && got == 10 && !memcmp(u8, "A\xC4\xB1\xE2\x82\xAC\xF0\x9F\x98\x80", 10), s); s = RtlUnicodeToUTF8N(NULL, 0, &got, a, 12); is("... length alone, half a pair at the end", s == 0x107 && got == 13, s);
        s = RtlUnicodeToUTF8N(u8, 5, &got, a, 10); is("... too small", s == (long)0xC0000023L && got == 3, s); } }
    { F(LONG, RtlUTF8ToUnicodeN, (WCHAR *, ULONG, ULONG *, const char *, ULONG)) if (RtlUTF8ToUnicodeN) {
        s = RtlUTF8ToUnicodeN(w, 64, &got, "A\xC4\xB1\xE2\x82\xAC\xF0\x9F\x98\x80", 10); is("RtlUTF8ToUnicodeN", s == 0 && got == 10 && w[1] == 0x131 && w[3] == 0xD83D && w[4] == 0xDE00, s);
        s = RtlUTF8ToUnicodeN(w, 64, &got, "a\xFFz", 3); is("... a byte that is none", s == 0x107 && got == 6 && w[1] == 0xFFFD && w[2] == 'z', s); } }
    { F(PVOID, RtlEncodePointer, (PVOID)) F(PVOID, RtlDecodePointer, (PVOID)) if (RtlEncodePointer && RtlDecodePointer) is("RtlEncodePointer, ...Decode...", RtlDecodePointer(RtlEncodePointer(&c)) == &c && RtlEncodePointer(&c) != (PVOID)&c, 0); }
    { F(LONG, RtlFlsAlloc, (PVOID, ULONG *)) F(LONG, RtlFlsSetValue, (ULONG, PVOID)) F(LONG, RtlFlsGetValue, (ULONG, PVOID *)) F(LONG, RtlFlsFree, (ULONG)) PVOID p = NULL; if (RtlFlsAlloc && RtlFlsSetValue && RtlFlsGetValue && RtlFlsFree) {
        s = RtlFlsAlloc(NULL, &i); is("RtlFlsAlloc", s == 0, s); s = RtlFlsSetValue(i, &c); s |= RtlFlsGetValue(i, &p); is("RtlFlsSetValue, ...Get...", s == 0 && p == (PVOID)&c, s); s = RtlFlsFree(i); is("RtlFlsFree", s == 0, s); } }
    { F(LONG, NtIsProcessInJob, (HANDLE, HANDLE)) if (NtIsProcessInJob) { s = NtIsProcessInJob(GetCurrentProcess(), NULL); is("NtIsProcessInJob", s == 0x123 || s == 0x124, s); } }
    { F(LONGLONG, RtlGetSystemTimePrecise, (void)) FILETIME f; LONGLONG q; if (RtlGetSystemTimePrecise) { q = RtlGetSystemTimePrecise(); { SYSTEMTIME st; GetSystemTime(&st); SystemTimeToFileTime(&st, &f); } q -= *(LONGLONG *)&f; is("RtlGetSystemTimePrecise (100 ns off)", q > -5000000 && q < 5000000, (long)q); } }
    { F(LONG, RtlQueryEnvironmentVariable, (const WCHAR *, const WCHAR *, SIZE_T, WCHAR *, SIZE_T, SIZE_T *)) SIZE_T g = 0; SetEnvironmentVariableA("REXNT", "seven"); if (RtlQueryEnvironmentVariable) {
        s = RtlQueryEnvironmentVariable(NULL, L"REXNT", 5, w, 32, &g); is("RtlQueryEnvironmentVariable", s == 0 && g == 5 && !memcmp(w, L"seven", 10), s); s = RtlQueryEnvironmentVariable(NULL, L"NOSUCH_", 7, w, 32, &g); is("... that is not there", s == (long)0xC0000100L, s); } }
    { F(void, NtFlushProcessWriteBuffers, (void)) F(DWORD, NtGetCurrentProcessorNumber, (void)) if (NtFlushProcessWriteBuffers) NtFlushProcessWriteBuffers(); if (NtGetCurrentProcessorNumber) { x = NtGetCurrentProcessorNumber(); is("NtGetCurrentProcessorNumber", x < 64, (long)x); } }
    fprintf(o, "%d wrong\n", bad); fclose(o); return bad != 0;
}
