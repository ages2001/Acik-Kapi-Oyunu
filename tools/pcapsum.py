#!/usr/bin/env python3
"""pcapsum.py - what happened to each TCP connection of a guest

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/pcapsum.py CAPTURE.pcap [-a] [GUEST_IP]

CAPTURE.pcap is a capture of the guest's network card (QEMU:
-object filter-dump,id=d0,netdev=<id>,file=CAPTURE.pcap).  For every TCP
connection the guest opened: number of SYNs and SYN-ACKs, time to the
SYN-ACK and to the guest's first data, bytes each way, retransmitted
segments, FIN/RST from each side, life time.  Without -a only connections
with something unusual are listed (SYN repeated, no SYN-ACK, guest sent
nothing, retransmissions).  GUEST_IP defaults to 10.0.2.15.
"""
import struct, sys
args = [x for x in sys.argv[1:] if x != '-a']
if not args:
    print(__doc__); sys.exit(2)
gip = bytes(int(x) for x in (args[1] if len(args) > 1 else '10.0.2.15').split('.'))
f = open(args[0], 'rb'); gh = f.read(24)
magic = struct.unpack('<I', gh[:4])[0]
assert magic in (0xa1b2c3d4, 0xa1b23c4d), hex(magic)
conns = {}; t0 = None
while True:
    h = f.read(16)
    if len(h) < 16: break
    ts, us, n, on = struct.unpack('<IIII', h); d = f.read(n)
    t = ts + us / 1e6
    if t0 is None: t0 = t
    if len(d) < 34 or d[12:14] != b'\x08\x00' or d[23] != 6: continue
    ihl = (d[14] & 15) * 4; ip = d[14:]
    src = ip[12:16]; dst = ip[16:20]
    tcp = ip[ihl:]
    sp, dp, seq, ack, off, fl = struct.unpack('>HHIIBB', tcp[:14])
    plen = struct.unpack('>H', ip[2:4])[0] - ihl - (off >> 4) * 4
    guest = src == gip
    key = (sp, dst, dp) if guest else (dp, src, sp)
    c = conns.setdefault(key, dict(t=t - t0, syn=0, synack=0, gdata=0, hdata=0, gfin=0, hfin=0, grst=0, hrst=0, last=0, gseq=set(), grex=0, hseq=set(), hrex=0, tsa=None, tfirst=None))
    c['last'] = t - t0
    if guest:
        if fl & 2: c['syn'] += 1
        if plen:
            if seq in c['gseq']: c['grex'] += 1
            c['gseq'].add(seq); c['gdata'] += plen
            if c['tfirst'] is None: c['tfirst'] = t - t0
        if fl & 1: c['gfin'] += 1
        if fl & 4: c['grst'] += 1
    else:
        if fl & 2:
            c['synack'] += 1
            if c['tsa'] is None: c['tsa'] = t - t0
        if plen:
            if seq in c['hseq']: c['hrex'] += 1
            c['hseq'].add(seq); c['hdata'] += plen
        if fl & 1: c['hfin'] += 1
        if fl & 4: c['hrst'] += 1
odd = 0
for k, c in sorted(conns.items(), key=lambda kv: kv[1]['t']):
    flag = ''
    if c['syn'] > 1: flag += ' SYN-RETRY'
    if c['synack'] == 0: flag += ' NO-SYNACK'
    if c['gdata'] == 0: flag += ' GUEST-SILENT'
    if c['grex'] or c['hrex']: flag += ' REXMIT'
    if flag: odd += 1
    if flag or '-a' in sys.argv:
        print('%8.2f port %5d  syn %d synack %d (%s)  guest %6d B (first %s, rexmit %d)  host %7d B (rexmit %d)  fin g%d h%d rst g%d h%d  lived %.1f%s' % (
            c['t'], k[0], c['syn'], c['synack'], '-' if c['tsa'] is None else '+%.2f' % (c['tsa'] - c['t']), c['gdata'],
            '-' if c['tfirst'] is None else '+%.2f' % (c['tfirst'] - c['t']), c['grex'], c['hdata'], c['hrex'], c['gfin'], c['hfin'], c['grst'], c['hrst'], c['last'] - c['t'], flag))
print('%d connections, %d with something odd' % (len(conns), odd))
