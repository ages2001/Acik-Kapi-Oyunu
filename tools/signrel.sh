#!/usr/bin/env bash
# signrel.sh - Authenticode signatures for RetroExtender's own programs (a release)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   REX_SIGN_PFX=<key.pfx> REX_SIGN_PASS=<file with its password> tools/signrel.sh FOLDER...
#
# Signs every .EXE, .DLL, .SYS and .COM below the folders whose version
# information names the Retro Driver Consortium; what others made (Wine,
# ReactOS, Microsoft's redistributables) is left as it is.  SHA-1, as the
# systems RetroExtender is for know no other.  The key and its password never
# belong into this repository or a package.  Without REX_SIGN_PFX nothing is
# done.  Needs osslsigncode.
set -eu
[ -n "${REX_SIGN_PFX:-}" ] || { echo "signrel: no key given, nothing signed"; exit 0; }
n=0
while IFS= read -r f; do
    osslsigncode sign -pkcs12 "$REX_SIGN_PFX" -readpass "$REX_SIGN_PASS" -h sha1 -n "RetroExtender" -in "$f" -out "$f.sgn" >/dev/null
    mv -f "$f.sgn" "$f"; n=$((n+1))
done < <(python3 -I - "$@" <<'P'
import os, sys
for top in sys.argv[1:]:
    for r, d, fs in os.walk(top):
        for f in sorted(fs):
            p = os.path.join(r, f)
            if f.lower().rsplit('.', 1)[-1] not in ('exe', 'dll', 'sys', 'com'): continue
            b = open(p, 'rb').read()
            if b[:2] != b'MZ' or 'Retro Driver Consortium'.encode('utf-16-le') not in b: continue
            o = int.from_bytes(b[60:64], 'little')
            if b[o:o + 4] == b'PE\0\0': print(p)
P
)
echo "signrel: $n files signed"
