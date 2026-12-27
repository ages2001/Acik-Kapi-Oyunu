#!/usr/bin/env python3
"""mkwinrt.py - the tables of the Windows Runtime's classes for REXWRT.DLL
by the Retro Driver Consortium (initial development: ages2001)

  python3 -I tools/mkwinrt.py WINMD_DIR [OUT]      (default: src/winrt/wrtmeta.bin)

Reads the metadata files (*.winmd, ECMA-335) of NuGet's Microsoft.Windows.SDK.
Contracts (ref/netstandard2.0) and writes down what a program's compiler took
from them: the classes with their interfaces and factories, the interfaces
with their numbers (IID) and methods in order, and for every method the kinds
of its parameters.  Also the numbers of the generic interfaces with the types
they are used with (IVector<String> ...), which are computed (SHA-1, RFC 4122
version 5; "The Windows Runtime (WinRT) type system", Guid generation for
parameterized types).

The file (all numbers little endian, offsets from its begin):
  "WRT2", then pairs { count, offset } for: interfaces, methods, signatures,
  types, classes, lists, names, WORDs: the interfaces (not kind 3) in the order of their names.
  interface (32): IID, name (0 for kind 3: made from the definition's and the types'), first method, WORD methods, BYTE kind (0 interface,
             1 delegate, 2 generic definition, 3 generic with types), BYTE
             number of types, WORD definition (kind 3), WORD place in lists (/ 4) of its types: 4 bytes each, a code
             as in signatures; behind a simple one its Windows.Foundation.PropertyType;
             other kinds: the version of the contract it came with
             - in the order of the IIDs
  method  (8): name, signature
  signature: a byte for each parameter, 0 at the end; 80h: it is an out parameter
             b 1 byte, h 2, i 4, f float, l 8, d double, g GUID, s string,
             o object + WORD type, v struct + BYTE size + WORD type (enum: e + WORD type),
             a the array the caller passes (length, pointer) + element, A the array
             the callee fills in (length, pointer), r an array the callee makes;
             T, U: the first, second type of a generic interface
  type    (8): name, WORD kind (0 interface, 1 class, 2 enum, 3 struct, 4 delegate, 5 unknown), WORD number of it
  class  (20): name, WORD base (FFFFh none), WORD flags (1 can be made with
             ActivateInstance, 2 is static, 4 sealed; high byte: the version of the contract it came with), WORD interfaces, WORD factories, DWORD list of interfaces
             (first the default one; 8000h: overridable), DWORD list of factories (WORD interface, WORD kind: 1 constructors, 2 statics, 4 composition)
             - in the order of the names
"""
import sys, os, struct, hashlib, glob, uuid

U = struct.unpack_from


class Winmd:
    """as much of ECMA-335, partition II, as the metadata of the Windows Runtime uses"""
    def __init__(self, path):
        d = self.d = open(path, 'rb').read()
        pe = U('<I', d, 0x3C)[0]; ns = U('<H', d, pe + 6)[0]; osz = U('<H', d, pe + 20)[0]; opt = pe + 24
        dirs = opt + (96 if U('<H', d, opt)[0] == 0x10B else 112)
        self.sec = [U('<IIII', d, opt + osz + 40 * i + 8) for i in range(ns)]
        cli = self.off(U('<I', d, dirs + 14 * 8)[0]); md = self.off(U('<I', d, cli + 8)[0])
        assert d[md:md + 4] == b'BSJB'
        vl = U('<I', d, md + 12)[0]; p = md + 16 + vl; n = U('<H', d, p + 2)[0]; p += 4; st = {}
        for _ in range(n):
            o, s = U('<II', d, p); e = d.index(b'\0', p + 8); name = d[p + 8:e].decode(); st[name] = (md + o, s); p = p + 8 + ((len(name) + 4) & ~3)
        self.str, self.blob, self.guid = st['#Strings'][0], st['#Blob'][0], st.get('#GUID', (0, 0))[0]
        t = st['#~'][0]; hs = d[t + 6]; valid, _ = U('<QQ', d, t + 8); p = t + 24; self.n = {}
        for i in range(64):
            if valid >> i & 1: self.n[i] = U('<I', d, p)[0]; p += 4
        S = 4 if hs & 1 else 2; G = 4 if hs & 2 else 2; B = 4 if hs & 4 else 2
        idx = lambda *ts: 4 if max(self.n.get(x, 0) for x in ts) > 0xFFFF else 2
        cod = lambda bits, *ts: 4 if max(self.n.get(x, 0) for x in ts) >= 1 << (16 - bits) else 2
        TDOR = cod(2, 2, 1, 0x1B); HCON = cod(2, 4, 8, 0x17); HCA = cod(5, *range(0x2D)); HFM = cod(1, 4, 8); HDS = cod(2, 2, 6, 0x20); MRP = cod(3, 2, 1, 0x1A, 6, 0x1B)
        HSEM = cod(1, 0x14, 0x17); MDOR = cod(1, 6, 0x0A); MF = cod(1, 4, 6); IMPL = cod(2, 0x26, 0x23, 0x27); CAT = cod(3, 6, 0x0A); RS = cod(2, 0, 0x1A, 0x23, 1); TOM = cod(1, 2, 6)
        sch = {0: (2, S, G, G, G), 1: (RS, S, S), 2: (4, S, S, TDOR, idx(4), idx(6)), 4: (2, S, B), 6: (4, 2, 2, S, B, idx(8)), 8: (2, 2, S), 9: (idx(2), TDOR), 0x0A: (MRP, S, B),
               0x0B: (2, HCON, B), 0x0C: (HCA, CAT, B), 0x0D: (HFM, B), 0x0E: (2, HDS, B), 0x0F: (2, 4, idx(2)), 0x10: (4, idx(4)), 0x11: (B,), 0x12: (idx(2), idx(0x14)), 0x14: (2, S, TDOR),
               0x15: (idx(2), idx(0x17)), 0x17: (2, S, B), 0x18: (2, idx(6), HSEM), 0x19: (idx(2), MDOR, MDOR), 0x1A: (S,), 0x1B: (B,), 0x1C: (2, MF, S, idx(0x1A)), 0x1D: (4, idx(4)),
               0x20: (4, 2, 2, 2, 2, 4, B, S, S), 0x23: (2, 2, 2, 2, 4, B, S, S, B), 0x26: (4, S, B), 0x27: (4, 4, S, S, IMPL), 0x28: (4, 4, S, IMPL), 0x29: (idx(2), idx(2)), 0x2A: (2, 2, TOM, S), 0x2C: (idx(0x2A), TDOR)}
        self.t = {}
        for i in sorted(self.n):
            w = sch[i]; f = '<' + ''.join('H' if x == 2 else 'I' for x in w); z = sum(w)
            self.t[i] = [U(f, d, p + k * z) for k in range(self.n[i])]; p += z * self.n[i]

    def off(self, rva):
        for vs, va, rs, rp in self.sec:
            if va <= rva < va + max(vs, rs): return rva - va + rp
        raise ValueError(hex(rva))

    def s(self, o): e = self.d.index(b'\0', self.str + o); return self.d[self.str + o:e].decode()

    def b(self, o):
        p = self.blob + o; n, p = clen(self.d, p); return self.d[p:p + n]

    def tdor(self, c):                                       # TypeDefOrRef: a name, or ('gen', ...) from a TypeSpec
        k, i = c & 3, (c >> 2) - 1
        if i < 0: return None
        if k == 0: r = self.t[2][i]; return self.s(r[2]) + '.' + self.s(r[1]) if r[2] else self.s(r[1])
        if k == 1: r = self.t[1][i]; return self.s(r[2]) + '.' + self.s(r[1]) if r[2] else self.s(r[1])
        return self.sig(self.b(self.t[0x1B][i][0]), 0)[0]

    def sig(self, b, p):
        c = b[p]; p += 1
        P = {1: 'void', 2: 'bool', 3: 'char', 4: 'i1', 5: 'u1', 6: 'i2', 7: 'u2', 8: 'i4', 9: 'u4', 10: 'i8', 11: 'u8', 12: 'f4', 13: 'f8', 14: 'string', 0x1C: 'object'}
        if c in P: return P[c], p
        if c == 0x10: t, p = self.sig(b, p); return ('ref', t), p
        if c in (0x11, 0x12): v, p = clen(b, p); return self.tdor(v), p
        if c in (0x13, 0x1E): v, p = clen(b, p); return ('var', v), p
        if c == 0x1D: t, p = self.sig(b, p); return ('arr', t), p
        if c == 0x15:
            t, p = self.sig(b, p); n, p = clen(b, p); a = []
            for _ in range(n): x, p = self.sig(b, p); a.append(x)
            return ('gen', t, tuple(a)), p
        if c in (0x1F, 0x20): v, p = clen(b, p); return self.sig(b, p)          # modifiers (const)
        raise ValueError(hex(c))


def clen(b, p):
    c = b[p]
    if c < 0x80: return c, p + 1
    if c < 0xC0: return (c & 0x3F) << 8 | b[p + 1], p + 2
    return (c & 0x1F) << 24 | b[p + 1] << 16 | b[p + 2] << 8 | b[p + 3], p + 4


# left out: what a program can do without, or what needs a device or service that is not there
DROP = """Windows.AI. Windows.Phone. Windows.Perception. Windows.Management.Core. Windows.Management.Deployment. Windows.Management.Orchestration. Windows.Management.Setup. Windows.Management.Update. Windows.Management.Workplace. Windows.Embedded. Windows.Services. Windows.Graphics.Holographic. Windows.Graphics.Printing3D. Windows.Graphics.Printing.
Windows.Graphics.Capture. Windows.ApplicationModel.Calls. Windows.ApplicationModel.Email. Windows.ApplicationModel.Appointments. Windows.ApplicationModel.Contacts. Windows.ApplicationModel.Chat.
Windows.ApplicationModel.Payments. Windows.ApplicationModel.ConversationalAgent. Windows.ApplicationModel.CommunicationBlocking. Windows.ApplicationModel.Wallet. Windows.ApplicationModel.UserDataAccounts.
Windows.ApplicationModel.UserDataTasks. Windows.ApplicationModel.VoiceCommands. Windows.ApplicationModel.SocialInfo. Windows.ApplicationModel.Holographic.
Windows.ApplicationModel.Preview. Windows.Devices.AllJoyn. Windows.Devices.Adc. Windows.Devices.Bluetooth. Windows.Devices.Custom. Windows.Devices.Gpio. Windows.Devices.I2c. Windows.Devices.Lights.
Windows.Devices.Midi. Windows.Devices.Perception. Windows.Devices.PointOfService. Windows.Devices.Printers. Windows.Devices.Pwm. Windows.Devices.Scanners. Windows.Devices.SerialCommunication. Windows.Devices.SmartCards. Windows.Devices.Sms. Windows.Devices.Spi.
Windows.Devices.Usb. Windows.Devices.WiFi. Windows.Devices.WiFiDirect. Windows.Devices.Display. Windows.Devices.Radios. Windows.Devices.Background. Windows.Devices.Portable. Windows.Devices.HumanInterfaceDevice. Windows.Devices.Geolocation.Geofencing. Windows.Devices.Sensors.Custom.
Windows.Media.AppBroadcasting. Windows.Media.ContentRestrictions. Windows.Media.DialProtocol. Windows.Media.FaceAnalysis. Windows.Media.Import. Windows.Media.Miracast. Windows.Media.Ocr. Windows.Media.PlayTo.
Windows.Media.Protection. Windows.Media.Streaming. Windows.Media.Editing. Windows.Media.SpeechRecognition. Windows.Networking.NetworkOperators. Windows.Networking.Proximity. Windows.Networking.Vpn. Windows.Networking.XboxLive. Windows.Networking.ServiceDiscovery.
Windows.Security.Authentication.Identity. Windows.Security.Isolation. Windows.Storage.Provider. Windows.System.Diagnostics.DevicePortal. Windows.System.Diagnostics.TraceReporting. Windows.System.Diagnostics.Telemetry. Windows.System.Implementation. Windows.System.Preview. Windows.System.RemoteSystems. Windows.System.Update.
 Windows.UI.Input.Preview. Windows.UI.Input.Spatial. Windows.UI.WebUI. Windows.UI.Xaml.Core.Direct. Windows.UI.UIAutomation. Windows.UI.Composition.Scenes.  Windows.UI.Composition.Diagnostics.
Windows.Web.UI. Windows.Web.AtomPub. Windows.Web.Syndication. Windows.Data.Pdf. Windows.Globalization.PhoneNumberFormatting.""".split()


def load(folder):
    T = {}
    for f in sorted(glob.glob(os.path.join(folder, '*.winmd'))):
        m = Winmd(f); td = m.t[2]; ca = {}
        for par, typ, val in m.t.get(0x0C, []):
            k = par & 31; i = (par >> 5) - 1
            if k in (3, 5):                                  # TypeDef, InterfaceImpl
                mr = m.t[0x0A][(typ >> 3) - 1] if typ & 7 == 3 else None
                if mr is None: r = m.t[6][(typ >> 3) - 1]; name = '?'
                else: name = m.tdor(((mr[0] >> 3) << 2) | {0: 0, 1: 1}[mr[0] & 7])
                ca.setdefault((k, i), []).append((name.split('.')[-1], m.b(val), m.b(mr[2]) if mr else b''))
        ii = {}
        for i, (c, itf) in enumerate(m.t.get(9, [])): ii.setdefault(c - 1, []).append((m.tdor(itf), [x[0] for x in ca.get((5, i), [])]))
        cons = {}
        for ty, par, val in m.t.get(0x0B, []):
            if par & 3 == 0: cons[(par >> 2) - 1] = m.b(val)
        for i, (fl, nm, ns, ext, fld, met) in enumerate(td):
            if not ns: continue
            name = m.s(ns) + '.' + m.s(nm)
            if any(name.startswith(x) for x in DROP): continue
            nx = td[i + 1] if i + 1 < len(td) else (0, 0, 0, 0, m.n.get(4, 0) + 1, m.n.get(6, 0) + 1)
            base = m.tdor(ext); A = ca.get((3, i), []); e = {'name': name, 'if': ii.get(i, []), 'attr': A, 'flags': fl}
            if fl & 0x20: e['kind'] = 'interface'
            elif base == 'System.MulticastDelegate': e['kind'] = 'delegate'
            elif base == 'System.Enum': e['kind'] = 'enum'
            elif base == 'System.ValueType': e['kind'] = 'struct'
            elif base == 'System.Attribute': continue
            else: e['kind'] = 'class'; e['base'] = base
            for a, v, _ in A:
                if a == 'GuidAttribute': x = U('<IHH8B', v, 2); e['iid'] = struct.pack('<IHH8B', *x)
            if e['kind'] in ('enum', 'struct'):
                e['fields'] = []
                for k in range(fld - 1, nx[4] - 1):
                    f_ = m.t[4][k]; ft = m.sig(m.b(f_[2]), 1)[0]
                    if e['kind'] == 'enum':
                        if m.s(f_[1]) == 'value__': e['under'] = ft
                        else: e['fields'].append((m.s(f_[1]), U('<i', cons[k])[0]))
                    else: e['fields'].append((m.s(f_[1]), ft))
            if e['kind'] in ('interface', 'delegate'):
                e['m'] = []
                for k in range(met - 1, nx[5] - 1):
                    r = m.t[6][k]; mn = m.s(r[3])
                    if mn == '.ctor': continue
                    over = None
                    b = m.b(r[4]); p = 1
                    if b[0] & 0x10: _, p = clen(b, p)
                    n, p = clen(b, p); ret, p = m.sig(b, p); ps = []
                    for _ in range(n): x, p = m.sig(b, p); ps.append(x)
                    pn = m.t[6][k + 1][5] if k + 1 < len(m.t[6]) else m.n.get(8, 0) + 1
                    fl2 = {m.t[8][q][1]: m.t[8][q][0] for q in range(r[5] - 1, pn - 1)}
                    e['m'].append((mn, ret, [(x, fl2.get(j + 1, 1)) for j, x in enumerate(ps)]))
            T[name] = e
    return T


PRIM = {'bool': ('b', 'b1'), 'i1': ('b', 'i1'), 'u1': ('b', 'u1'), 'char': ('h', 'c2'), 'i2': ('h', 'i2'), 'u2': ('h', 'u2'), 'i4': ('i', 'i4'), 'u4': ('i', 'u4'), 'i8': ('l', 'i8'), 'u8': ('l', 'u8'),
        'f4': ('f', 'f4'), 'f8': ('d', 'f8'), 'string': ('s', 'string'), 'object': ('o', 'cinterface(IInspectable)'), 'System.Guid': ('g', 'g16')}
PT = {'u1': 1, 'i2': 2, 'u2': 3, 'i4': 4, 'u4': 5, 'i8': 6, 'u8': 7, 'f4': 8, 'f8': 9, 'char': 10, 'bool': 11, 'string': 12, 'System.Guid': 16}       # Windows.Foundation.PropertyType
SIZE = {'b': 1, 'h': 2, 'i': 4, 'f': 4, 'l': 8, 'd': 8, 's': 4, 'o': 4, 'g': 16, 'e': 4}


class Tab:
    def __init__(self, T): self.T = T; self.gen = {}; self.types = {}; self.tl = []

    def guid(self, b): return '{%s}' % str(uuid.UUID(bytes_le=b))

    def tsig(self, t):                                       # the type's signature, from which the numbers of generic types are made
        if isinstance(t, tuple):
            if t[0] == 'gen': return 'pinterface(%s;%s)' % (self.guid(self.T[t[1]]['iid']), ';'.join(self.tsig(x) for x in t[2]))
            raise ValueError(t)
        if t in PRIM: return PRIM[t][1]
        e = self.T[t]; k = e['kind']
        if k == 'enum': return 'enum(%s;%s)' % (t, PRIM[e['under']][1])
        if k == 'struct': return 'struct(%s;%s)' % (t, ';'.join(self.tsig(x[1]) for x in e['fields']))
        if k == 'interface': return self.guid(e['iid'])
        if k == 'delegate': return 'delegate(%s)' % self.guid(e['iid'])
        d = self.default(t); return 'rc(%s;%s)' % (t, self.tsig(d))

    def default(self, c):
        for i, a in self.T[c]['if']:
            if 'DefaultAttribute' in a: return i
        return None

    def piid(self, t):
        h = hashlib.sha1(uuid.UUID('11f47ad5-7b73-42c0-abae-878b1e16adee').bytes + self.tsig(t).encode()).digest()[:16]
        b = bytearray(h); b[6] = b[6] & 0x0F | 0x50; b[8] = b[8] & 0x3F | 0x80
        return uuid.UUID(bytes=bytes(b)).bytes_le

    def known(self, t): return all(self.known(x) for x in t[2]) and t[1] in self.T if isinstance(t, tuple) and t[0] == 'gen' else self.known(t[1]) if isinstance(t, tuple) and t[0] != 'var' else isinstance(t, tuple) or t in PRIM or t in self.T

    def see(self, t):                                        # collects the generic types that are used, with everything inside them
        if not isinstance(t, tuple): return
        if t[0] in ('ref', 'arr'): self.see(t[1]); return
        if t[0] != 'gen' or t in self.gen or self.open(t) or not self.known(t): return
        try: self.gen[t] = self.piid(t)
        except KeyError as x: self.gen.pop(t, None); return
        for x in t[2]: self.see(x)
        e = self.T[t[1]]
        for i, _ in e['if']: self.see(self.bind(i, t[2]))
        for _, r, ps in e['m']:
            for x in [r] + [p[0] for p in ps]: self.see(self.bind(x, t[2]))

    def open(self, t): return isinstance(t, tuple) and (t[0] == 'var' or any(self.open(x) for x in (t[2] if t[0] == 'gen' else [t[1]])))

    def bind(self, t, a):
        if not isinstance(t, tuple): return t
        if t[0] == 'var': return a[t[1]] if t[1] < len(a) else t
        if t[0] == 'gen': return ('gen', t[1], tuple(self.bind(x, a) for x in t[2]))
        return (t[0], self.bind(t[1], a))

    def size(self, t):                                       # bytes, and what it is aligned to
        if t in PRIM: z = SIZE[PRIM[t][0]]; return z, (4 if t == 'System.Guid' else z)
        e = self.T.get(t) if not isinstance(t, tuple) else None
        if e and e['kind'] == 'enum': return 4, 4
        if e and e['kind'] == 'struct':
            o = 0; al = 1
            for _, f in e['fields']: z, a = self.size(f); o = (o + a - 1) // a * a + z; al = max(al, a)
            return (o + al - 1) // al * al, al
        return 4, 4

    def nam(self, t):
        if isinstance(t, tuple): return '%s<%s>' % (t[1].split('`')[0], ', '.join(self.nam(x) for x in t[2])) if t[0] == 'gen' else 'T%d' % t[1]
        return {'string': 'String', 'object': 'Object', 'i4': 'Int32', 'u4': 'UInt32', 'bool': 'Boolean', 'f8': 'Double', 'f4': 'Single', 'u1': 'UInt8', 'i8': 'Int64', 'u8': 'UInt64', 'i2': 'Int16', 'u2': 'UInt16', 'char': 'Char16'}.get(t, t)

    def type(self, t):
        n = self.nam(t)
        if n not in self.types: self.types[n] = len(self.tl); self.tl.append((n, t))
        return self.types[n]

    def code(self, t):                                       # the kind of one parameter
        if isinstance(t, tuple):
            if t[0] == 'var': return b'TU'[t[1]:t[1] + 1]
            if t[0] == 'gen': return b'o' + struct.pack('<H', self.type(t))
            raise ValueError(t)
        if t == 'object': return b'o' + struct.pack('<H', self.type(t))
        if t in PRIM: return PRIM[t][0].encode()
        e = self.T.get(t); k = e['kind'] if e else 'interface'
        if k == 'enum': return b'e' + struct.pack('<H', self.type(t))
        if k == 'struct': return b'v' + bytes([self.size(t)[0]]) + struct.pack('<H', self.type(t))
        return b'o' + struct.pack('<H', self.type(t))

    def msig(self, ret, ps):
        s = b''
        out = lambda c: bytes([c[0] | 0x80]) + c[1:]
        for t, fl in ps:
            if isinstance(t, tuple) and t[0] == 'ref':
                t = t[1]
                if isinstance(t, tuple) and t[0] == 'arr': s += b'r' + self.code(t[1])
                else: s += out(self.code(t))
            elif isinstance(t, tuple) and t[0] == 'arr': s += (b'A' if fl & 2 else b'a') + self.code(t[1])
            else: s += self.code(t)
        if ret != 'void':
            s += b'r' + self.code(ret[1]) if isinstance(ret, tuple) and ret[0] == 'arr' else out(self.code(ret))
        return s + b'\0'


PHONE = ('Windows.Phone.PhoneContract', 'Windows.ApplicationModel.Calls.CallsPhoneContract', 'Windows.ApplicationModel.Calls.Background.CallsBackgroundContract')


def since(e):                                                # the version of the contract a type came with (Windows.Foundation.UniversalApiContract: 1 is Windows 10.0.10240), 0 not said, 255: only on telephones
    for a, v, s in e['attr']:
        if a == 'ContractVersionAttribute' and len(v) >= 8:
            if any(c.encode() in v for c in PHONE): return 255
            return min(254, U('<I', v, len(v) - 6)[0] >> 16)
    return 0


def enums(files, out):
    """the names of the values of XAML's enumerations: type, WORD number, { name, 4 bytes value } ..."""
    d = {}
    for f in files:
        w = Winmd(f); td = w.t.get(2, []); con = {r[1]: w.b(r[2]) for r in w.t.get(0x0B, [])}
        for i, r in enumerate(td):
            ns = w.s(r[2]); n = ns + '.' + w.s(r[1])
            if not (ns.startswith('Windows.UI.Xaml') or ns == 'Windows.UI.Text') or w.tdor(r[3]) != 'System.Enum': continue
            a, b = r[4], td[i + 1][4] if i + 1 < len(td) else len(w.t[4]) + 1
            d[n] = [(w.s(w.t[4][k - 1][1]), con[k << 2][:4]) for k in range(a, b) if (k << 2) in con]
    b = b'WREN' + struct.pack('<I', len(d))
    for n in sorted(d): b += n.encode() + b'\0' + struct.pack('<H', len(d[n])) + b''.join(q.encode() + b'\0' + v for q, v in d[n])
    open(out, 'wb').write(b); print('%s: %d enumerations, %d bytes' % (out, len(d), len(b)))


def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); T = load(sys.argv[1]); out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, 'src', 'winrt', 'wrtmeta.bin')
    X = Tab(T)
    for e in T.values():
        for i, _ in e['if']: X.see(i)
        for _, r, ps in e.get('m', []):
            for t in [r] + [p[0] for p in ps]: X.see(t)
        for _, f in (e.get('fields') or []) if e['kind'] == 'struct' else []: X.see(f)
    # generic types programs make themselves, whether the metadata has them or not
    C = 'Windows.Foundation.Collections.'; F = 'Windows.Foundation.'
    for el in ('string', 'object', 'i4', 'u4', 'u1', 'f8', 'f4', 'bool', F + 'Uri', F + 'Point', F + 'Size', F + 'Rect', 'System.Guid', F + 'DateTime', F + 'TimeSpan', 'i8', 'u8', 'i2', 'u2', 'char'):
        for g in (C + 'IVector`1', C + 'IVectorView`1', C + 'IIterable`1', C + 'IIterator`1', C + 'IObservableVector`1', C + 'VectorChangedEventHandler`1', F + 'IReference`1', F + 'IReferenceArray`1', F + 'IAsyncOperation`1', F + 'EventHandler`1'):
            if g in T: X.see(('gen', g, (el,)))
        for g in (C + 'IMap`2', C + 'IMapView`2', C + 'IObservableMap`2', C + 'MapChangedEventHandler`2', C + 'IKeyValuePair`2'):
            if g in T: X.see(('gen', g, ('string', el))); X.see(('gen', g, ('System.Guid', el))) if el == 'object' else 0
    for n in sorted(T):                                      # values of XAML's own types in a box: IReference<Visibility>, IReference<Thickness>
        if n.startswith('Windows.UI.') and T[n]['kind'] in ('enum', 'struct'): X.see(('gen', F + 'IReference`1', (n,)))
        if n.startswith('Windows.UI.Xaml.') and T[n]['kind'] not in ('enum', 'struct') and n.endswith('EventHandler') and '`' not in n: X.see(('gen', F + 'IReference`1', (n,)))      # UIElement.AddHandler gets its delegate in a box
    names = bytearray(b'\0'); at = {}
    def nm(s):
        if s not in at: at[s] = len(names); names.extend(s.encode() + b'\0')
        return at[s]
    sigs = bytearray(b'\0'); sat = {b'\0': 0}
    def sg(b):
        if b not in sat: sat[b] = len(sigs); sigs.extend(b)
        return sat[b]
    L = []                                                   # interfaces: (iid, name, methods, kind, args, def)
    for n, e in T.items():
        if e['kind'] in ('interface', 'delegate') and 'iid' in e: L.append((e['iid'], n, e['m'], 2 if '`' in n else 1 if e['kind'] == 'delegate' else 0, (), None))
    for t, iid in X.gen.items(): L.append((iid, X.nam(t), None, 3, t[2], t[1]))
    key = lambda b: U('<IHH8B', b)
    L.sort(key=lambda x: key(x[0])); num = {}
    for i, x in enumerate(L): num[x[1]] = i
    assert len(L) < 0xFFFF and len({x[0] for x in L}) == len(L)
    meth = bytearray(); nm_ = 0; ifs = bytearray(); lists = bytearray()
    def lst(b):
        if len(lists) & 3: lists.extend(b'\0' * (4 - (len(lists) & 3)))
        o = len(lists); lists.extend(b); return o
    for iid, n, ms, kind, args, df in L:
        first = nm_
        a = since(T[n]) * 4 if kind != 3 else 0
        if kind == 3: a = lst(b''.join((X.code(x) + bytes([PT.get(x, 0) if not isinstance(x, tuple) else 0]) if len(X.code(x)) == 1 else X.code(x)).ljust(4, b'\0') for x in args))
        for mn, r, ps in ms or []: meth += struct.pack('<II', nm(mn), sg(X.msig(r, ps))); nm_ += 1
        ifs += iid + struct.pack('<IIHBBHH', nm(n) if kind != 3 else 0, first, nm_ - first, kind, len(args), num[df] if df else 0xFFFF, a // 4) ; assert a // 4 < 0xFFFF
    cls = sorted((n for n, e in T.items() if e['kind'] == 'class'), key=lambda s: s.encode()); cn = {n: i for i, n in enumerate(cls)}; C2 = bytearray()
    def iname(t): return X.nam(t) if isinstance(t, tuple) else t
    for n in cls:
        e = T[n]; fl = 4 if e['flags'] & 0x100 else 0; il = []; fac = []
        for i, a in e['if']:
            if iname(i) not in num: continue
            k = num[iname(i)]
            if 'DefaultAttribute' in a: il.insert(0, k)
            else: il.append(k)
        ov = [num[iname(i)] for i, a in e['if'] if 'OverridableAttribute' in a and iname(i) in num]
        for a, v, sgn in e['attr']:
            if a not in ('ActivatableAttribute', 'StaticAttribute', 'ComposableAttribute'): continue
            q = None
            if sgn[1] >= 1 and len(sgn) > 3 and (sgn[3] == 0x12):          # the first parameter is a type: its name
                ln, p = clen(v, 2); q = v[p:p + ln].decode().split(',')[0]
            if a == 'ActivatableAttribute' and q is None: fl |= 1
            elif q in num: fac.append((num[q], {'ActivatableAttribute': 1, 'StaticAttribute': 2, 'ComposableAttribute': 4}[a]))
        if not il: fl |= 2
        b = cn.get(e['base'], 0xFFFF); fac = sorted(set(fac), key=lambda x: (x[1], x[0]))
        C2 += struct.pack('<IHHHHII', nm(n), b, fl | since(e) << 8, len(il), len(fac), lst(b''.join(struct.pack('<HH', i, 1 if i in ov else 0) for i in il)), lst(b''.join(struct.pack('<HH', *x) for x in fac)))
    ty = bytearray()
    for n, t in X.tl:
        e = T.get(t) if not isinstance(t, tuple) else None
        k, i = (0, num.get(n, 0xFFFF)) if e is None or e['kind'] == 'interface' else {'class': (1, cn.get(n)), 'enum': (2, 0), 'struct': (3, X.size(t)[0]), 'delegate': (4, num.get(n))}[e['kind']] if e['kind'] != 'interface' else None
        if n == 'Object': k, i = 5, 0xFFFF
        ty += struct.pack('<IHH', nm(n) if not isinstance(t, tuple) else 0, k, i)
    byn = sorted((i for i, x in enumerate(L) if x[3] != 3), key=lambda i: L[i][1].encode())
    parts = [(len(L), ifs), (nm_, meth), (len(sigs), sigs), (len(X.tl), ty), (len(cls), C2), (len(lists), lists), (len(names), names), (len(byn), struct.pack('<%dH' % len(byn), *byn))]
    head = bytearray(b'WRT2'); o = 4 + 8 * len(parts); body = bytearray()
    for n, b in parts:
        while (o + len(body)) & 3: body += b'\0'
        head += struct.pack('<II', n, o + len(body)); body += b
    open(out, 'wb').write(head + body)
    print('%s: %d interfaces (%d generic ones with types), %d methods, %d classes, %d types, %d bytes' % (out, len(L), len(X.gen), nm_, len(cls), len(X.tl), len(head) + len(body)))
    print('  ' + ' '.join('%d:%d' % (n, len(b)) for n, b in parts))
    enums(sorted(glob.glob(os.path.join(sys.argv[1], '*.winmd'))), os.path.join(os.path.dirname(out), 'wrtenum.bin'))
    return T, X, num


if __name__ == '__main__': main()
