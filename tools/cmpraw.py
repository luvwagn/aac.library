#!/usr/bin/env python3
"""cmpraw.py OURS.raw REF.wav [tolerance [min SNR dB [offset]]]: our 16-bit samples
(the host's order, stereo) against a WAV's (faad -d makes stereo), ours
starting at the WAV's frame offset (ADTS: the faad program gives the first
frame, which FAAD2 in aac.c never did: 1024); prints the largest difference
and the signal-to-noise ratio; exit 1 if past tolerance, or if ours is not
the WAV's length less the offset."""
import sys, struct, wave, math
a = open(sys.argv[1], 'rb').read()
w = wave.open(sys.argv[2], 'rb')
off = int(sys.argv[5]) if len(sys.argv) > 5 else 0
b = w.readframes(w.getnframes())[4 * off:]
tol = int(sys.argv[3]) if len(sys.argv) > 3 else 0
min_snr = float(sys.argv[4]) if len(sys.argv) > 4 else 0.0
n = min(len(a), len(b)) // 2
x = struct.unpack('<%dh' % n, a[:2 * n])
y = struct.unpack('<%dh' % n, b[:2 * n])
d = max(abs(p - q) for p, q in zip(x, y)) if n else 0
sig = sum(q * q for q in y) or 1
err = sum((p - q) ** 2 for p, q in zip(x, y))
snr = 10 * math.log10(sig / err) if err else float('inf')
same_len = len(a) == len(b)
print("max diff %d, SNR %.1f dB%s" % (d, snr, "" if same_len else " (lengths %d / %d)" % (len(a), len(b))))
sys.exit(0 if d <= tol and snr >= min_snr and same_len else 1)
