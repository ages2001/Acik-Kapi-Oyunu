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
the function.

## Whose functions a program gets

Windows 98, NT 4.0, 2000 and XP have these DLLs of their own, too old for
today's servers: no TLS 1.2, no signatures with elliptic curves, roots of
2001, and the WININET of Internet Explorer 3 refuses every newer flag with
error 87.  The two sides cannot be mixed: a handle, a certificate, a session
of one means nothing to the other.  So a process gets the group WININET,
WINHTTP, CRYPT32, CRYPTNET, CRYPTUI, WINTRUST and SChannel from one side, and
that is decided once, at the first call (`src/shim/shimapi385.c`):

| The program | gets |
|---|---|
| has `Network=rex` in its profile (.RXP) | REXNET.DLL's |
| has `Network=system` | the system's |
| runs where the web browser control is RetroExtender's (no Internet Explorer, or one before 4.0) | REXNET.DLL's |
| its file asks for a newer Windows than the running one | REXNET.DLL's |
| was linked by Visual C++ 2015 or later, or in 2016 or later | REXNET.DLL's |
| anything else: programs of the system's own time | the system's |

`Network=` is "Internet and TLS functions" on the Compatibility page; a
program's description (REXPKG.INI, `[Package]`) can have the line, and the
programs a program starts inherit it.  Windows Vista and later always keep
their own.  `REX_TRACE` says which side it was ("network functions: ...").

What goes its own way, because the system or the user owns it:

* **SSPI**: only SChannel is REXNET's.  NTLM, Kerberos and Negotiate are the
  system's; every credential and context goes back to where it came from.
* **URLMON**: `URLDownloadToFile`, `URLOpenStream` and their like are
  REXNET's.  Monikers, zones, protocols of a program's own and the user agent
  belong to the browser control: they are the system's when the control is,
  REXNET's when the control is RetroExtender's.  What the system's URLMON
  lacks (`CreateUri` ...) is REXNET's.
* **Cookies and options for all connections** are set on both sides, so that
  a control of Internet Explorer in the program's window sees them.
* **The user's proxy** (`WinHttpGetIEProxyConfigForCurrentUser`) is what the
  system says; without such a function, `DefaultConnectionSettings`, then
  `ProxyEnable` / `ProxyServer`.
* **ADVAPI32's CryptoAPI**: containers of keys stay the system's; a provider
  without one (`CRYPT_VERIFYCONTEXT`) is REXNET's in a program of the REXNET
  group.  Each handle finds its owner (`src/shim/shimapi328.c`).

A program that keeps the system's CRYPT32 gets a second opinion on
certificates (`src/shim/shimapi384.c`): when the system finds a bad signature,
an unknown root or an incomplete chain, REXNET checks the same certificates
from the start, and its answer counts, good or bad.  What the system calls
revoked, what lies in its store "Disallowed", and what a program asks with a
chain engine of its own is not asked again.

Not covered: Internet Explorer itself and the system's own COM objects
(MSXML's `ServerXMLHTTP`, `WinHttpRequest`) go on with the system's DLLs.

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

## Flags newer than the system

Programs of today pass flags that Windows 7 brought to functions XP has; XP
refuses the whole call.  REXSHIM takes them out where they only save time, or
does what they ask by other means (`src/test/win7flg.c`):

* `WSASocket` with `WSA_FLAG_NO_HANDLE_INHERIT`: the socket is made without it
  and then taken from the program's children.
* `FindFirstFileEx` with `FindExInfoBasic` and `FIND_FIRST_EX_LARGE_FETCH`.
* `SetFileCompletionNotificationModes`, looked for at run time, is missing on
  systems with completion ports of their own before Vista: it could only say
  no there, and programs take its being there for a yes.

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

Keep-alive times of one socket (`TCP_KEEPIDLE`, `TCP_KEEPINTVL`, `TCP_KEEPCNT`,
`SIO_KEEPALIVE_VALS`) are taken, but TCP/IP of these systems has one set of
times for all sockets. `SO_KEEPALIVE` is really switched; when it is on, the
times of the registry hold (`HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters`:
`KeepAliveTime`, two hours without it, `KeepAliveInterval`,
`TcpMaxDataRetransmissions`), and `getsockopt` tells those, not the ones the
program asked for. A program that wants to notice a dead peer sooner does not
get that. (Refusing them, as before, made libuv give up every connection it
wanted to keep alive: Node.js 22's `fetch`.) Where RetroExtender's own sockets
stand in for a missing TCP/IP, a peer that has gone is noticed at once.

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

Seen on Windows XP SP3 (28 December 2026, through an HTTP proxy):

* `HSTEST` with REXNET's side: pages over TLS 1.2 and 1.3 through WinINet and
  WinHTTP; expired, wrong host name and self-signed certificates refused.
  With `Network=system` the same servers refuse the connection.
* `CHAINTST` with the certificates of Steam's servers (elliptic curves and
  RSA, Let's Encrypt), as an old and as a new program: good chains good,
  another host's name 800B010F, one changed byte 80096004, natively all
  refused.
* Internet Explorer 6 through REXLDR, untouched.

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
