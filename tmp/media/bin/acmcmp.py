#!/usr/bin/env python3
"""acmcmp.py OUT.WAV SOURCE : the ACM's PCM against the host's ffmpeg: best shift, largest difference, signal to noise"""
import subprocess, sys, wave, numpy as np
w = wave.open(sys.argv[1]); ch, r, b = w.getnchannels(), w.getframerate(), w.getsampwidth()
a = np.frombuffer(w.readframes(10**9), {1: np.uint8, 2: np.int16}[b]).astype(float); a = (a - 128) * 256 if b == 1 else a
p = subprocess.run(['ffmpeg', '-v', 'error', '-i', sys.argv[2], '-f', 's16le', '-ac', str(ch), '-ar', str(r), '-'], capture_output=True).stdout
c = np.frombuffer(p, np.int16).astype(float); a = a.reshape(-1, ch)[:, 0]; c = c.reshape(-1, ch)[:, 0]
s = len(c) // 3; seg = c[s:s + 4000]; lo = max(0, s - 6000); win = a[lo:s + 10000]
k = lo + int(np.argmax(np.correlate(win, seg, 'valid'))) - s
x = a[max(k, 0):]; y = c[max(-k, 0):]; n = min(len(x), len(y)); d = x[:n] - y[:n]
print("%-14s %d Hz %d ch %2d bit: %d samples (host %d), shift %d, max diff %d, SNR %.1f dB" % (sys.argv[2].split('/')[-1], r, ch, b * 8, len(a), len(c), k, np.abs(d[2000:-2000]).max(), 10 * np.log10((y[:n] ** 2).sum() / max((d ** 2).sum(), 1e-9))))
