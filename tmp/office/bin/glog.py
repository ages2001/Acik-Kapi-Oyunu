#!/usr/bin/env python3
"""glog.py GUESTPATH [LINES] : a text file of the guest, shown through a filter that masks the user's product key in every form
(the unfiltered text is never written to the host).  Used for every log Setup or Windows Installer writes."""
import subprocess, sys, re
def secret():
    t = open('/tmp/office/o12/Product Key.txt', 'rb').read(); t = t.decode('utf-16') if t[:2] in (b'\xff\xfe', b'\xfe\xff') else t.decode('latin1')
    m = re.search(r'([A-Za-z0-9]{5})-([A-Za-z0-9]{5})-([A-Za-z0-9]{5})-([A-Za-z0-9]{5})-([A-Za-z0-9]{5})', t); return m.groups()
def mask(s):
    g = secret(); s = re.sub(r'[-\s]*'.join(g), '<KEY MASKED>', s, flags=re.I)
    return re.sub(r'(PIDKEY|ProductKey|PIDTemplate)(\s*[=:]\s*)\S+', r'\1\2<MASKED>', s, flags=re.I)
if __name__ == '__main__':
    r = subprocess.run(['python3', '/tmp/office/bin/vm.py', 'get', sys.argv[1]], capture_output=True)
    b = r.stdout; t = b.decode('utf-16', 'replace') if b[:2] in (b'\xff\xfe', b'\xfe\xff') else (b.decode('utf-16le', 'replace') if b[1:2] == b'\0' else b.decode('latin1'))
    L = mask(t.replace('\0', '').replace('\r', '')).split('\n'); n = int(sys.argv[2]) if len(sys.argv) > 2 else 60
    print('\n'.join(l[:300] for l in (L[-n:] if n > 0 else L)))
