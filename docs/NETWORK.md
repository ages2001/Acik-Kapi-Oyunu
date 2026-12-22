# Internet, TLS and certificates on Windows versions that have none (REXNET.DLL)

Windows NT 3.x and Windows 95 have Winsock 1.1 and nothing above it: no
WinINet, WinHTTP, URLMON, SChannel, CRYPT32, WINTRUST, BCRYPT, no CryptoAPI.
Later systems have some of these DLLs without what today's servers ask for.

**REXNET.DLL** (`tools/mknet.sh`, sources in `src/net/`) is these DLLs in one
file: Wine 11.0's modules with every system-specific part replaced, TLS and
cryptography by mbed TLS 3.6 (used under the GPL), and Mozilla's list of root
certificates (`tools/mkroots.py`) as the content of the "Root" store.

What is built in (which parts have been seen working, and where, is listed
under "Tests" below - the rest is Wine's code that nobody has tried here yet):

| Windows DLL | what is there |
|---|---|
| WININET | HTTP(S), FTP, cookies, cache, proxy (registry settings, `INTERNET_OPEN_TYPE_PROXY`), Basic authentication |
| WINHTTP | HTTP(S), proxies, Basic authentication, WebSocket, `WinHttpRequest` |
| URLMON | `URLDownloadToFile`, `URLOpenBlockingStream`, monikers, zones, URI functions |
| SECUR32 / SCHANNEL / SECURITY / SSPICLI | the SSPI interface with the "Microsoft Unified Security Protocol Provider": TLS 1.2, TLS 1.3 when the program asks for it, server and client side |
| CRYPT32, CRYPTNET, CRYPTUI | certificates, stores, chains and policies, messages (PKCS #7), PFX, `CryptProtectData` (REXSHIM's own) |
| WINTRUST | Authenticode checks (`WinVerifyTrust`) |
| BCRYPT | CNG: AES, 3DES, RC4, hashes, HMAC, RSA, ECDSA / ECDH (P-256, P-384, P-521), DH |
| ADVAPI32's CryptoAPI | RSA / AES providers (rsaenh) |

How it gets into a program: REXSHIM exports the functions as doors
(`src/shim/shimapi180.c`, written by `tools/mknetshim.py`).  The first call
loads REXNET.DLL - from the program's folder, else from RetroExtender's own,
where REXCORE binds it to the running system on first use - and asks it for
the function.  A DLL that the system has stays the system's, whole: handles
of the two would not mix.  Only ADVAPI32, which every system has, is
completed function by function.

Certificates are checked the way Windows does it: the chain up to a root of
the "Root" store (Mozilla's list plus what the user or the machine added),
validity, server name, usage.  Errors come out with Windows' numbers: WinINet
12037 (expired), 12038 (other name), 12045 (unknown issuer), WinHTTP 12175
with the details in the status callback, SChannel `SEC_E_CERT_EXPIRED`,
`SEC_E_WRONG_PRINCIPAL`, `SEC_E_UNTRUSTED_ROOT`.  Roots that Mozilla trusts
only for certificates issued before a date are treated so.

## Not there

* SSL 3.0, TLS 1.0 and 1.1 (a program that asks for these alone gets 1.2),
  DTLS, DSA keys, renegotiation in TLS 1.2 for a client certificate.
* NTLM and Kerberos: servers and proxies that accept nothing else refuse.
* Proxy auto-configuration scripts (PAC).
* Certificate revocation is checked only when the program asks for it.
* The x64 build has not been made yet.

## Winsock 2 on Winsock 1.1

A program that imports WS2_32 on Windows NT 3.x or Windows 95 gets WSOCK32
and, for everything Winsock 1.1 lacks or does differently, REXSHIM's layer
(`src/shim/shimapi183.c`): `WSAEventSelect` / `WSAEnumNetworkEvents`,
overlapped `WSARecv` / `WSASend` / `WSARecvFrom` / `WSASendTo` with events and
completion ports, `ConnectEx` / `AcceptEx` (through `WSAIoctl`), `WSAPoll`,
receive and send time-outs, `MSG_WAITALL`, `SO_PROTOCOL_INFO`, cancelling.
A thread with a hidden window takes Winsock 1.1's window messages
(`WSAAsyncSelect`) and moves the waiting operations on.  Not there: IPv6,
completion routines on NT 3.1 (it has no way to queue one), sockets shared
between processes, keep-alive times per socket, `TransmitFile`,
`WSASendMsg` / `WSARecvMsg`, quality of service.

`WS2TEST.EXE` (`src/test/ws2test.c`) checks 62 things over 127.0.0.1; all are
right on Windows NT 3.1.

## Tests

Seen on Windows NT 3.1 (QEMU, through an HTTP proxy with CONNECT):

* WinINet and WinHTTP: pages over TLS 1.2 (badssl.com) and TLS 1.3
  (www.python.org); expired, wrong host name and self-signed certificates
  refused with the numbers above.
* SChannel through SSPI the way programs use it (`NCTEST -s`): the same
  servers with SChannel's own certificate check, a page, the connection's
  protocol and ciphers.
* URLMON: `URLDownloadToFile`, `URLOpenBlockingStream`; a bad certificate
  is `INET_E_INVALID_CERTIFICATE` (`NCTEST -u`).
* `NCTEST -l`: the root store, PFX files (current and old encryption) with
  their private keys, signatures, signed messages, chains, AES through the
  CryptoAPI, SHA-256 / AES-GCM / ECDSA through CNG, `CryptProtectData`.

Seen under Wine only: a proxy that asks for a password (WinINet and
WinHTTP), POST with `HttpSendRequestEx`.

`HSTEST.EXE` (`src/test/hstest.c`) fetches pages through WinINet and WinHTTP
and prints the error number a program gets:

    HSTEST OUT.TXT -p 10.0.2.100:3128 https://badssl.com/ https://expired.badssl.com/

`REGSET.EXE` writes registry values from a batch file; the proxy for WinINet
and URLMON is `ProxyEnable` (a number) and `ProxyServer` in
`HKCU\Software\Microsoft\Windows\CurrentVersion\Internet Settings`, as on
every Windows.

With `REX_TRACE=<file>` a REXNET.DLL built with `RN_TRACE=1` writes Wine's
warnings (and with `REX_NETTRACE=1` everything) into REX's trace.
