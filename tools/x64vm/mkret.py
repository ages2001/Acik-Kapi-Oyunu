#!/usr/bin/env python3
"""mkret.py - REX64: src/rex64/api/ret.txt, how a function says that something went wrong when 0 would mean that all went well
by the Retro Driver Consortium (initial development: ages2001), GPL-2.0

    mkret.py            the types of the results come from the mingw-w64 headers (the list of headers is chkptr.py's)

H HRESULT  N NTSTATUS  M MMRESULT  C CONFIGRET  S SECURITY_STATUS  E error number of Windows  I -1 (INVALID_HANDLE_VALUE, SOCKET_ERROR)
"""
import re, subprocess, glob, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'); A = R + '/src/rex64/api/'
hdr = open(R + '/tools/x64vm/chkptr.py').read().split("HDR = '''")[1].split("'''")[0]
t = subprocess.run(['x86_64-w64-mingw32-gcc', '-E', '-P', '-w', '-x', 'c', '-'], input=hdr, capture_output=True, text=True).stdout
t = re.sub(r'__attribute__\s*\(\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)\)', ' ', t); T = {}
for m in re.finditer(r'(?:^|[;{}])\s*(?:extern\s+)?((?:const\s+|struct\s+|unsigned\s+)?\w+(?:\s*\*+)?)\s+(\w+)\s*\(', t): T.setdefault(m[2], m[1].strip())
K = {'HRESULT': 'H', 'NTSTATUS': 'N', 'MMRESULT': 'M', 'CONFIGRET': 'C', 'SECURITY_STATUS': 'S', 'RPC_STATUS': 'E', 'NET_API_STATUS': 'E', 'LSTATUS': 'E', 'DNS_STATUS': 'E', 'MCIERROR': 'E', 'SOCKET': 'I'}
# DWORD, ULONG, LONG say nothing by themselves: these are error numbers
NUM = {'ADVAPI32': r'(?!GetSecurityDescriptorLength|GetLengthSid|LsaNtStatus|GetTrustee|GetSidLengthRequired|EtwLog|Event(?!Register|Write|Unregister|Set)|GetTraceEnable)', 'IPHLPAPI': r'(?!Icmp|if_|IPAddr)', 'CREDUI': '', 'MPR': '', 'NETAPI32': '', 'DNSAPI': '', 'DHCPCSVC': '', 'TDH': '', 'WTSAPI32': '(?!.)', 'KERNEL32': r'(Reg[A-Z](?!isterA|isterW)|GetPackage|GetCurrentPackage|GetApplicationUserModelId|SetFirmware(?!.)|PowerS)'}
HAND = {'CopyFile2': 'H', 'CreateFileTransactedA': 'I', 'CreateFileTransactedW': 'I', 'GetWriteWatch': 'E', 'ResetWriteWatch': 'E', 'SHFileOperationA': 'E', 'SHFileOperationW': 'E', 'SHFileOperation': 'E', 'SHMapPIDLToSystemImageListIndex': 'I', 'CryptCATOpen': 'I', 'DdeInitializeA': 'E', 'DdeInitializeW': 'E', 'WTSRegisterSessionNotification': '0',
        'GetMouseMovePointsEx': 'I', 'PowerCreateRequest': 'I', 'NtQuerySystemInformation': 'N', 'CreatePseudoConsole': 'H', 'SHQueryRecycleBinA': 'H', 'DriverCallback': '0', 'FindFirstPrinterChangeNotification': 'I', 'CoInternetSetFeatureEnabled': 'H'}
o = {}
for f in sorted(glob.glob(A + '*.lst')):
    d = os.path.basename(f)[:-4]
    for l in open(f):
        l = l.split(';')[0].split()
        if not l or l[-1] == '?': continue
        n = l[-2]; r = T.get(n, ''); k = K.get(r, '')
        if not k and r in ('DWORD', 'ULONG', 'LONG', 'int', 'INT') and d == 'WS2_32': k = 'I' if r in ('int', 'INT') and n not in ('WSAGetLastError', 'WSAStartup', '__WSAFDIsSet') else ''
        elif not k and r in ('DWORD', 'ULONG', 'LONG') and d in NUM and re.match(NUM[d] + r'\w' if d != 'KERNEL32' else NUM[d], n): k = 'E'
        elif not k and n.startswith('GetRawInput') or n == 'GetRegisteredRawInputDevices': k = 'I'
        k = HAND.get(n, k).replace('0', '')
        if d == 'GDIPLUS': k = 'G'
        if k: o.setdefault(d, {})[n] = k
with open(A + 'ret.txt', 'w') as f:
    f.write('; made by tools/x64vm/mkret.py: how a function says that something went wrong where 0 means success (letters: see there)\n')
    for d in o: f.write('[%s]\n' % d + ''.join('%s %s\n' % x for x in sorted(o[d].items())) if d != 'GDIPLUS' else '')
# results that are a number, a handle of a window, a file ...: 32 bits that are no address (r64thk.c must not take them for one: a colour, the time)
W = set("""BOOL WINBOOL BOOLEAN BYTE UCHAR CHAR WORD USHORT SHORT ATOM DWORD ULONG LONG UINT INT int long short unsigned COLORREF HRESULT NTSTATUS MMRESULT CONFIGRET SECURITY_STATUS RPC_STATUS NET_API_STATUS
 LSTATUS DNS_STATUS MCIERROR MMVERSION LCID LANGID GEOID HFILE EXECUTION_STATE REGSAM DEVNODE_STATUS u_short u_long LOGICAL WCHAR HWND HDC HMENU HICON HCURSOR HBITMAP HBRUSH HPEN HFONT HRGN HPALETTE HGDIOBJ HENHMETAFILE HMETAFILE HKL HHOOK
 HACCEL HDWP HWINSTA HDESK HMONITOR HKEY SC_HANDLE SOCKET HCOLORSPACE HWINEVENTHOOK SERVICE_STATUS_HANDLE DPI_AWARENESS DPI_HOSTING_BEHAVIOR UINT32 INT32 ULONG32""".split()) | {'unsigned int', 'unsigned long'}
num = {}
for f in sorted(glob.glob(A + '*.lst')):
    d = os.path.basename(f)[:-4]
    for l in open(f):
        l = l.split(';')[0].split()
        if l and l[-1] != '?' and T.get(l[-2]) in W: num.setdefault(d, []).append(l[-2])
with open(A + 'num.txt', 'w') as f:
    f.write('; made by tools/x64vm/mkret.py: functions whose result is a number or a handle, never an address\n')
    for d in num: f.write('[%s]\n' % d + ''.join(n + '\n' for n in sorted(num[d])))
print({d: len(x) for d, x in o.items()}, {d: len(x) for d, x in num.items()})
