# rec.py OUT.WAV [SECONDS_FROM_END] : the recording of the running guest with a right header
import sys, wave
d = open('/tmp/media/snd.wav', 'rb').read()[44:]
n = len(d) // 4 * 4; a = 0
if len(sys.argv) > 2: a = max(0, n - int(float(sys.argv[2]) * 44100) * 4)
w = wave.open(sys.argv[1], 'wb'); w.setparams((2, 2, 44100, 0, 'NONE', '')); w.writeframes(d[a:n]); w.close()
print('%.1f s' % ((n - a) / 176400.0))
