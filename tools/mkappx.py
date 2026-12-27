#!/usr/bin/env python3
"""mkappx.py - a package (.appx) from a folder, or a bundle (.appxbundle) from packages
by the Retro Driver Consortium (initial development: ages2001)

  python3 -I tools/mkappx.py FOLDER OUT.appx          (FOLDER has AppxManifest.xml)
  python3 -I tools/mkappx.py --bundle OUT.appxbundle A.appx B.appx ...

For tests of REXLDR: the files, [Content_Types].xml and AppxBlockMap.xml
(SHA-256 of every 64 KB, as Microsoft's MakeAppx writes it).  Not signed.
"""
import sys, os, zipfile, hashlib, base64, re, struct
TYPES = {'png': 'image/png', 'xml': 'application/xml', 'exe': 'application/x-msdownload', 'dll': 'application/x-msdownload', 'appx': 'application/vnd.ms-appx', 'txt': 'text/plain', 'wav': 'audio/wav', 'jpg': 'image/jpeg', 'pri': 'application/octet-stream'}


def esc(n): return ''.join(c if c.isalnum() or c in "/._-()'!~" else ''.join('%%%02X' % b for b in c.encode()) for c in n)


def write(out, files, manifest, store=()):                   # files: (name in the package, bytes)
    kinds = {}
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        bm = ['<?xml version="1.0" encoding="UTF-8" standalone="no"?>\r\n<BlockMap xmlns="http://schemas.microsoft.com/appx/2010/blockmap" HashMethod="http://www.w3.org/2001/04/xmlenc#sha256">']
        for n, d in files:
            zi = zipfile.ZipInfo(esc(n), (2026, 12, 23, 0, 0, 0)); zi.compress_type = zipfile.ZIP_STORED if n.rsplit('.', 1)[-1].lower() in ('png', 'jpg', 'appx') else zipfile.ZIP_DEFLATED
            z.writestr(zi, d); e = n.rsplit('.', 1)[-1].lower(); kinds[e] = TYPES.get(e, 'application/octet-stream')
            bm.append('<File Name="%s" Size="%d" LfhSize="%d">' % (n.replace('/', '\\'), len(d), 30 + len(esc(n)))); bm += ['<Block Hash="%s"/>' % base64.b64encode(hashlib.sha256(d[k:k + 65536]).digest()).decode() for k in range(0, len(d), 65536)]; bm.append('</File>')
        bm.append('</BlockMap>'); z.writestr('AppxBlockMap.xml', ''.join(bm))
        z.writestr('[Content_Types].xml', '<?xml version="1.0" encoding="UTF-8"?>\r\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">' + ''.join('<Default Extension="%s" ContentType="%s"/>' % (k, v) for k, v in sorted(kinds.items()) if k != 'xml')
                   + '<Default Extension="xml" ContentType="application/vnd.ms-appx.%smanifest+xml"/><Override PartName="/AppxBlockMap.xml" ContentType="application/vnd.ms-appx.blockmap+xml"/></Types>' % ('bundle' if manifest.startswith('AppxMetadata') else ''))


def main():
    a = sys.argv[1:]
    if len(a) < 2: sys.exit(__doc__)
    if a[0] == '--bundle':
        pk = []; files = []
        for f in a[2:]:
            d = open(f, 'rb').read(); m = zipfile.ZipFile(f).read('AppxManifest.xml').decode('utf-8-sig'); i = re.search(r'<Identity [^>]*>', m).group(0); g = lambda k: (re.search(k + r'="([^"]*)"', i) or [None, ''])[1]
            files.append((os.path.basename(f), d)); pk.append((g('Name'), g('Publisher'), g('Version'), g('ProcessorArchitecture'), g('ResourceId'), os.path.basename(f), len(d)))
        x = '<?xml version="1.0" encoding="UTF-8"?>\r\n<Bundle xmlns="http://schemas.microsoft.com/appx/2013/bundle" SchemaVersion="3.0"><Identity Name="%s" Publisher="%s" Version="%s"/><Packages>' % pk[0][:3]
        x += ''.join('<Package Type="%s" Version="%s" %s FileName="%s" Offset="0" Size="%d"/>' % ('resource' if p[4] else 'application', p[2], 'ResourceId="%s"' % p[4] if p[4] else 'Architecture="%s"' % p[3], p[5], p[6]) for p in pk) + '</Packages></Bundle>'
        write(a[1], files + [('AppxMetadata/AppxBundleManifest.xml', x.encode())], 'AppxMetadata/AppxBundleManifest.xml')
    else:
        files = []
        for r, ds, fs in os.walk(a[0]):
            ds.sort()
            for f in sorted(fs): p = os.path.join(r, f); files.append((os.path.relpath(p, a[0]).replace(os.sep, '/'), open(p, 'rb').read()))
        files.sort(key=lambda x: x[0] == 'AppxManifest.xml')
        assert any(n == 'AppxManifest.xml' for n, _ in files), 'no AppxManifest.xml'
        write(a[1], files, 'AppxManifest.xml')
    print(a[1] if a[0] == '--bundle' else a[1], os.path.getsize(a[1]), 'bytes')


if __name__ == '__main__': main()
