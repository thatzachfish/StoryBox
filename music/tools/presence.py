#!/usr/bin/env python3
"""presence.py - brief 002's measures, with numpy alone (no librosa): loudness by role, brightness of the held note.

  python3 music/tools/presence.py OUTDIR [--brief]

For every clip of storybox_check.c (but the kits): loudness (RMS of the whole clip, stereo, dB), mono loss, the peak
(dBFS), and the brightness of its held note (the C at the hold time): the spectral centroid (n_fft 2048, hop 128, Hann,
magnitudes, as librosa's) at the note's loudest moment, 100 ms and 500 ms after. --brief: each role's spread of
loudness (brief 002: within +-1.5 dB of the role's median), and the melodic sounds' onset brightness (900-2500 Hz,
"mostly": a starting target).
"""
import sys, os, wave
import numpy as np

SR = 44100
ROLE = {'lead': 'lead', 'melody': 'melody', 'synth': 'synth', 'pad': 'pad', 'bass': 'bass'}


def read(path):
    with wave.open(path) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float) / 32768.0
    return x.reshape(-1, 2)


def centroid(x, hop=128, n_fft=2048):
    y = np.pad(x, n_fft // 2, mode='reflect')
    win = np.hanning(n_fft + 1)[:-1]
    nf = 1 + (len(y) - n_fft) // hop
    f = np.fft.rfftfreq(n_fft, 1.0 / SR)
    out = np.zeros(nf)
    for i in range(nf):
        m = np.abs(np.fft.rfft(y[i * hop:i * hop + n_fft] * win))
        s = m.sum()
        out[i] = (m * f).sum() / s if s > 1e-9 else 0.0
    return out


def measure(path, hold):
    x = read(path)
    L, R = x[:, 0], x[:, 1]
    st = np.sqrt((np.mean(L ** 2) + np.mean(R ** 2)) / 2)
    mono = np.sqrt(np.mean(((L + R) / 2) ** 2))
    y = x.mean(1)
    s = int(hold * SR)
    seg = y[s:s + int(3.0 * SR)]
    hop = 128
    env = np.array([np.sqrt(np.mean(seg[i:i + 512] ** 2)) for i in range(0, max(len(seg) - 512, 1), hop)])
    pk = int(np.argmax(env[:int(0.4 * SR / hop)])) if len(env) else 0
    C = centroid(seg[:int(1.2 * SR)])
    def at(sec):
        k = pk + int(sec * SR / hop)
        return int(C[k]) if k < len(C) and env[min(k, len(env) - 1)] > env[pk] * 0.03 else None
    return {'loud': 20 * np.log10(st + 1e-9), 'mono': 20 * np.log10(mono / (st + 1e-12) + 1e-12),
            'peak': 20 * np.log10(np.abs(x).max() + 1e-9), 'bright': [at(0), at(0.1), at(0.5)]}


def main():
    out = sys.argv[1]
    man = [l.rstrip('\n').split('\t') for l in open(os.path.join(out, 'manifest.tsv'))]
    rows = []
    for path, fam, name, hold in man:
        if fam == 'kit':
            continue
        r = measure(path, float(hold))
        r['fam'], r['name'] = fam, name
        rows.append(r)
    print('| sound | loud dB | vs role | mono loss dB | peak dBFS | brightness Hz (0/100/500 ms) |')
    print('|---|---|---|---|---|---|')
    med = {}
    for role in set(ROLE.values()):
        v = [r['loud'] for r in rows if ROLE.get(r['fam']) == role]
        med[role] = float(np.median(v)) if v else 0.0
    for r in rows:
        d = r['loud'] - med[ROLE.get(r['fam'], 'melody')]
        b = '/'.join(str(v) if v is not None else '-' for v in r['bright'])
        print(f"| {r['fam']} {r['name']} | {r['loud']:.1f} | {d:+.1f} | {r['mono']:.1f} | {r['peak']:.1f} | {b} |")
    if '--brief' in sys.argv:
        print('\nbrief 002:')
        for role in ['lead', 'melody', 'synth', 'pad', 'bass']:
            v = [(r['loud'] - med[role], r['name']) for r in rows if ROLE.get(r['fam']) == role]
            off = [f'{n} {d:+.1f}' for d, n in v if abs(d) > 1.5]
            print(f"  {role}: median {med[role]:.1f} dB; outside +-1.5 dB: {', '.join(off) if off else 'none'}")
        mel = [r for r in rows if ROLE.get(r['fam']) in ('lead', 'melody', 'synth', 'pad') and r['bright'][0]]
        inb = [r for r in mel if 900 <= r['bright'][0] <= 2500]
        print(f"  melodic onset brightness 900-2500 Hz: {len(inb)} of {len(mel)}; "
              f"median {int(np.median([r['bright'][0] for r in mel]))} Hz")
        print(f"  mono loss past -1.5 dB: {', '.join(r['name'] for r in rows if r['mono'] < -1.5) or 'none'}")
        print(f"  peaks over -1 dBFS: {', '.join(r['name'] for r in rows if r['peak'] > -1.0) or 'none'}")


if __name__ == '__main__':
    main()
