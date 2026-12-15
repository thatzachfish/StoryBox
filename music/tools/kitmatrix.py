#!/usr/bin/env python3
"""kitmatrix.py - how different the kits are, with numpy alone (no librosa): the same measure as measure.py --kits.

  python3 music/tools/kitmatrix.py OUTDIR          # every drum sound: each pair of kits, mean dB difference
  python3 music/tools/kitmatrix.py OUTDIR --brief  # and brief 001's acceptance: pass / fail

Each kit clip (storybox_check.c) ends with its 11 drum sounds, one every 0.55 s from the hold time. Each hit: 0.4 s,
a 40-band mel power spectrogram (n_fft 2048, hop 512, Hann, centred), in dB (floor 1e-10, top 80 dB below the peak,
as librosa's power_to_db), the frames' and bands' values flattened; two kits' difference is the mean of |a - b|.
0 identical, about 4 or more clearly different.
"""
import sys, os, wave
import numpy as np

SR = 44100
PARTS = ['kick', 'snare', 'closed hat', 'open hat', 'shaker', 'ride', 'tom low', 'tom mid', 'tom high', 'perc 1', 'perc 2']


def mel_fb(sr=SR, n_fft=2048, n_mels=40):
    """Slaney-style mel filters with Slaney area normalisation (librosa's defaults)."""
    def hz2mel(f):
        f = np.asarray(f, float)
        m = f / (200.0 / 3)
        lin = f >= 1000.0
        return np.where(lin, 15.0 + np.log(np.maximum(f, 1e-9) / 1000.0) / (np.log(6.4) / 27.0), m)

    def mel2hz(m):
        m = np.asarray(m, float)
        f = m * (200.0 / 3)
        lin = m >= 15.0
        return np.where(lin, 1000.0 * np.exp((np.log(6.4) / 27.0) * (m - 15.0)), f)
    freqs = np.linspace(0, sr / 2, 1 + n_fft // 2)
    pts = mel2hz(np.linspace(hz2mel(0.0), hz2mel(sr / 2), n_mels + 2))
    fd = np.diff(pts)
    ramps = pts[:, None] - freqs[None, :]
    w = np.zeros((n_mels, len(freqs)))
    for i in range(n_mels):
        lo = -ramps[i] / fd[i]
        hi = ramps[i + 2] / fd[i + 1]
        w[i] = np.maximum(0, np.minimum(lo, hi))
    w *= (2.0 / (pts[2:n_mels + 2] - pts[:n_mels]))[:, None]
    return w


FB = mel_fb()


def mel_db(seg, n_fft=2048, hop=512):
    y = np.pad(seg, n_fft // 2, mode='reflect')
    win = np.hanning(n_fft + 1)[:-1]
    nf = 1 + (len(y) - n_fft) // hop
    fr = np.stack([y[i * hop:i * hop + n_fft] * win for i in range(nf)], 1)
    p = np.abs(np.fft.rfft(fr, axis=0)) ** 2
    m = FB @ p + 1e-10
    d = 10.0 * np.log10(np.maximum(m, 1e-10))
    return np.maximum(d, d.max() - 80.0).flatten()


def read(path):
    with wave.open(path) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float) / 32768.0
    return x.reshape(-1, 2).mean(1)


def main():
    out = sys.argv[1]
    man = [l.rstrip('\n').split('\t') for l in open(os.path.join(out, 'manifest.tsv'))]
    feat = {}
    for path, fam, name, hold in man:
        if fam != 'kit':
            continue
        y, hold = read(path), float(hold)
        feat[name] = [mel_db(y[int((hold + i * 0.55) * SR):int((hold + i * 0.55) * SR) + int(0.4 * SR)]) for i in range(len(PARTS))]
    names = list(feat)
    D = {}
    for i, part in enumerate(PARTS):
        print(f'\n{part} (mean dB difference; 0 identical, 4+ clearly different)')
        print(' ' * 10 + ''.join(f'{n[:8]:>9}' for n in names))
        for a in names:
            row = []
            for b in names:
                d = float(np.mean(np.abs(feat[a][i] - feat[b][i])))
                D[part, a, b] = d
                row.append(f'{d:9.1f}')
            print(f'{a[:9]:10}' + ''.join(row))
    if '--brief' in sys.argv:
        ok = True
        print('\nbrief 001: every pair differs by 4 dB+ on at least two of kick / snare / closed hat; toms and perc differ')
        for x in range(len(names)):
            for y in range(x + 1, len(names)):
                a, b = names[x], names[y]
                main3 = [D[p, a, b] for p in ('kick', 'snare', 'closed hat')]
                n4 = sum(v >= 4.0 for v in main3)
                toms = min(D[p, a, b] for p in ('tom low', 'tom mid', 'tom high'))
                perc = max(D['perc 1', a, b], D['perc 2', a, b])
                good = n4 >= 2 and toms > 1.0 and perc > 1.0
                ok &= good
                print(f"  {'ok  ' if good else 'FAIL'} {a} / {b}: kick {main3[0]:.1f}, snare {main3[1]:.1f}, hat {main3[2]:.1f}"
                      f" ({n4} of 3 at 4+); toms {toms:.1f}; perc {perc:.1f}")
        print('brief 001:', 'PASS' if ok else 'FAIL')
        sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
