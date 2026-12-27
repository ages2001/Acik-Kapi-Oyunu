/*
 * rpcrt4_late.c - functions RPCRT4.DLL (Wine) needs seldom, found at the first call
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Sockets (WS2_32), RPC over HTTP (WININET), authentication (SECUR32), the
 * network cards' addresses for a UUID (IPHLPAPI) and what goes through COM
 * (OLE32, OLEAUT32: they import RPCRT4 themselves): Wine's build delays them,
 * and a program that talks to one on the same machine brings none of the first
 * four in.
 */
#define COBJMACROS
#define SECURITY_WIN32
#define _WS2_32_
#include <stdarg.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windef.h>
#include <winbase.h>
#include <winternl.h>
#include <winnls.h>
#include <wininet.h>
#include <security.h>
#include <iphlpapi.h>
#include <objbase.h>
#include <oleauto.h>

static FARPROC late(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
#define L(ret, conv, dll, name, fail, par, arg) \
    ret conv name par { static ret (conv *f) par; if (!f) f = (void *)late(dll, #name); return f ? f arg : (fail); }

/* ---- WS2_32 ---- */
#define S(ret, name, fail, par, arg) L(ret, WINAPI, "WS2_32.DLL", name, fail, par, arg)
S(int, WSAGetLastError, WSASYSNOTREADY, (void), ())
S(int, WSAStartup, WSASYSNOTREADY, (WORD v, LPWSADATA d), (v, d))
S(int, WSAEventSelect, SOCKET_ERROR, (SOCKET s, WSAEVENT e, LONG n), (s, e, n))
S(SOCKET, accept, INVALID_SOCKET, (SOCKET s, struct sockaddr *a, int *n), (s, a, n))
S(int, bind, SOCKET_ERROR, (SOCKET s, const struct sockaddr *a, int n), (s, a, n))
S(int, closesocket, SOCKET_ERROR, (SOCKET s), (s))
S(int, connect, SOCKET_ERROR, (SOCKET s, const struct sockaddr *a, int n), (s, a, n))
S(int, getsockname, SOCKET_ERROR, (SOCKET s, struct sockaddr *a, int *n), (s, a, n))
S(int, ioctlsocket, SOCKET_ERROR, (SOCKET s, LONG c, u_long *a), (s, c, a))
S(int, listen, SOCKET_ERROR, (SOCKET s, int n), (s, n))
S(int, recv, SOCKET_ERROR, (SOCKET s, char *b, int n, int f_), (s, b, n, f_))
S(int, send, SOCKET_ERROR, (SOCKET s, const char *b, int n, int f_), (s, b, n, f_))
S(int, setsockopt, SOCKET_ERROR, (SOCKET s, int l, int o, const char *v, int n), (s, l, o, v, n))
S(int, shutdown, SOCKET_ERROR, (SOCKET s, int h), (s, h))
S(SOCKET, socket, INVALID_SOCKET, (int a, int t, int p), (a, t, p))
S(int, getaddrinfo, EAI_FAIL, (const char *n, const char *s, const struct addrinfo *h, struct addrinfo **r), (n, s, h, r))
S(int, getnameinfo, EAI_FAIL, (const struct sockaddr *a, socklen_t l, PCHAR h, DWORD hl, PCHAR s, DWORD sl, INT f_), (a, l, h, hl, s, sl, f_))
S(PCSTR, inet_ntop, NULL, (INT a, PVOID s, PSTR b, SIZE_T n), (a, s, b, n))
void WINAPI freeaddrinfo(struct addrinfo *a) { void (WINAPI *f)(struct addrinfo *) = (void *)late("WS2_32.DLL", "freeaddrinfo"); if (f) f(a); }
u_short WINAPI ntohs(u_short v) { return (u_short)(v << 8 | v >> 8); }

/* ---- WININET ---- */
#define H(ret, name, fail, par, arg) L(ret, WINAPI, "WININET.DLL", name, fail, par, arg)
H(BOOL, HttpAddRequestHeadersW, FALSE, (HINTERNET h, LPCWSTR s, DWORD n, DWORD m), (h, s, n, m))
H(HINTERNET, HttpOpenRequestW, NULL, (HINTERNET h, LPCWSTR v, LPCWSTR o, LPCWSTR p, LPCWSTR r, LPCWSTR *t, DWORD fl, DWORD_PTR c), (h, v, o, p, r, t, fl, c))
H(BOOL, HttpQueryInfoW, FALSE, (HINTERNET h, DWORD l, LPVOID b, LPDWORD n, LPDWORD i), (h, l, b, n, i))
H(BOOL, HttpSendRequestExW, FALSE, (HINTERNET h, LPINTERNET_BUFFERSW a, LPINTERNET_BUFFERSW b, DWORD fl, DWORD_PTR c), (h, a, b, fl, c))
H(BOOL, HttpSendRequestW, FALSE, (HINTERNET h, LPCWSTR s, DWORD n, LPVOID o, DWORD on), (h, s, n, o, on))
H(BOOL, InternetCloseHandle, FALSE, (HINTERNET h), (h))
H(HINTERNET, InternetConnectW, NULL, (HINTERNET h, LPCWSTR s, INTERNET_PORT p, LPCWSTR u, LPCWSTR pw, DWORD sv, DWORD fl, DWORD_PTR c), (h, s, p, u, pw, sv, fl, c))
H(BOOL, InternetCreateUrlW, FALSE, (LPURL_COMPONENTSW u, DWORD fl, LPWSTR s, LPDWORD n), (u, fl, s, n))
H(HINTERNET, InternetOpenW, NULL, (LPCWSTR a, DWORD t, LPCWSTR p, LPCWSTR b, DWORD fl), (a, t, p, b, fl))
H(BOOL, InternetQueryDataAvailable, FALSE, (HINTERNET h, LPDWORD n, DWORD fl, DWORD_PTR c), (h, n, fl, c))
H(BOOL, InternetReadFileExW, FALSE, (HINTERNET h, LPINTERNET_BUFFERSW b, DWORD fl, DWORD_PTR c), (h, b, fl, c))
H(BOOL, InternetSetCookieW, FALSE, (LPCWSTR u, LPCWSTR n, LPCWSTR d), (u, n, d))
H(INTERNET_STATUS_CALLBACK, InternetSetStatusCallbackW, NULL, (HINTERNET h, INTERNET_STATUS_CALLBACK c), (h, c))
H(BOOL, InternetWriteFile, FALSE, (HINTERNET h, LPCVOID b, DWORD n, LPDWORD w), (h, b, n, w))

/* ---- SECUR32 ---- */
#define C(name, par, arg) L(SECURITY_STATUS, WINAPI, "SECUR32.DLL", name, SEC_E_UNSUPPORTED_FUNCTION, par, arg)
C(AcceptSecurityContext, (PCredHandle a, PCtxtHandle b, PSecBufferDesc i, ULONG r, ULONG t, PCtxtHandle n, PSecBufferDesc o, ULONG *at, PTimeStamp e), (a, b, i, r, t, n, o, at, e))
C(AcquireCredentialsHandleA, (SEC_CHAR *p, SEC_CHAR *k, ULONG u, PLUID l, PVOID d, SEC_GET_KEY_FN g, PVOID ga, PCredHandle c, PTimeStamp e), (p, k, u, l, d, g, ga, c, e))
C(AcquireCredentialsHandleW, (SEC_WCHAR *p, SEC_WCHAR *k, ULONG u, PLUID l, PVOID d, SEC_GET_KEY_FN g, PVOID ga, PCredHandle c, PTimeStamp e), (p, k, u, l, d, g, ga, c, e))
C(CompleteAuthToken, (PCtxtHandle c, PSecBufferDesc t), (c, t))
C(DecryptMessage, (PCtxtHandle c, PSecBufferDesc m, ULONG n, PULONG q), (c, m, n, q))
C(DeleteSecurityContext, (PCtxtHandle c), (c))
C(EncryptMessage, (PCtxtHandle c, ULONG q, PSecBufferDesc m, ULONG n), (c, q, m, n))
C(EnumerateSecurityPackagesA, (PULONG n, PSecPkgInfoA *p), (n, p))
C(EnumerateSecurityPackagesW, (PULONG n, PSecPkgInfoW *p), (n, p))
C(FreeContextBuffer, (PVOID p), (p))
C(FreeCredentialsHandle, (PCredHandle c), (c))
C(ImpersonateSecurityContext, (PCtxtHandle c), (c))
C(InitializeSecurityContextW, (PCredHandle a, PCtxtHandle b, SEC_WCHAR *t, ULONG r, ULONG r1, ULONG d, PSecBufferDesc i, ULONG r2, PCtxtHandle n, PSecBufferDesc o, ULONG *at, PTimeStamp e), (a, b, t, r, r1, d, i, r2, n, o, at, e))
C(MakeSignature, (PCtxtHandle c, ULONG q, PSecBufferDesc m, ULONG n), (c, q, m, n))
C(QueryContextAttributesA, (PCtxtHandle c, ULONG a, void *b), (c, a, b))
C(QuerySecurityPackageInfoW, (SEC_WCHAR *n, PSecPkgInfoW *i), (n, i))
C(RevertSecurityContext, (PCtxtHandle c), (c))
C(VerifySignature, (PCtxtHandle c, PSecBufferDesc m, ULONG n, PULONG q), (c, m, n, q))
L(BOOLEAN, WINAPI, "SECUR32.DLL", GetUserNameExW, FALSE, (EXTENDED_NAME_FORMAT t, LPWSTR b, PULONG n), (t, b, n))

/* ---- IPHLPAPI ---- */
L(DWORD, WINAPI, "IPHLPAPI.DLL", GetAdaptersInfo, ERROR_NOT_SUPPORTED, (PIP_ADAPTER_INFO a, PULONG n), (a, n))

/* ---- OLE32, OLEAUT32 ---- */
#define O(ret, name, fail, par, arg) L(ret, WINAPI, "OLE32.DLL", name, fail, par, arg)
O(HRESULT, CoGetClassObject, CO_E_DLLNOTFOUND, (REFCLSID c, DWORD x, COSERVERINFO *s, REFIID i, void **p), (c, x, s, i, p))
O(HRESULT, CoGetMarshalSizeMax, CO_E_DLLNOTFOUND, (ULONG *n, REFIID i, IUnknown *u, DWORD c, void *v, DWORD fl), (n, i, u, c, v, fl))
O(HRESULT, CoGetPSClsid, CO_E_DLLNOTFOUND, (REFIID i, CLSID *c), (i, c))
O(HRESULT, CoMarshalInterface, CO_E_DLLNOTFOUND, (IStream *s, REFIID i, IUnknown *u, DWORD c, void *v, DWORD fl), (s, i, u, c, v, fl))
O(HRESULT, CoUnmarshalInterface, CO_E_DLLNOTFOUND, (IStream *s, REFIID i, void **p), (s, i, p))
O(void *, CoTaskMemAlloc, NULL, (SIZE_T n), (n))
void WINAPI CoTaskMemFree(void *p) { static void (WINAPI *f)(void *); if (!f) f = (void *)late("OLE32.DLL", "CoTaskMemFree"); if (f) f(p); }
#define A(T, t) \
    L(ULONG, WINAPI, "OLEAUT32.DLL", T##_UserSize, 0, (ULONG *fl, ULONG n, t *p), (fl, n, p)) \
    L(unsigned char *, WINAPI, "OLEAUT32.DLL", T##_UserMarshal, NULL, (ULONG *fl, unsigned char *b, t *p), (fl, b, p)) \
    L(unsigned char *, WINAPI, "OLEAUT32.DLL", T##_UserUnmarshal, NULL, (ULONG *fl, unsigned char *b, t *p), (fl, b, p)) \
    void WINAPI T##_UserFree(ULONG *fl, t *p) { void (WINAPI *f)(ULONG *, t *) = (void *)late("OLEAUT32.DLL", #T "_UserFree"); if (f) f(fl, p); }
A(BSTR, BSTR)
A(VARIANT, VARIANT)
A(LPSAFEARRAY, LPSAFEARRAY)
