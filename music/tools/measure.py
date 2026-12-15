#!/usr/bin/env python3
"""measure.py - measure an instrument-check recording (from storybox_check.c).

  python3 music/tools/measure.py OUTDIR            # per-sound table: loudness, mono loss, attack, decay, brightness...
  python3 music/tools/measure.py OUTDIR --kits     # how different the kits are (kick, snare, hats), mean dB
Needs: pip install librosa soundfile numpy
"""
import sys, os, json, warnings
warnings.filterwarnings('ignore')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np, soundfile as sf, librosa
from timbre import analyze

out = sys.argv[1]
man = [l.rstrip('\n').split('\t') for l in open(os.path.join(out, 'manifest.tsv'))]

if '--kits' in sys.argv:
    feat = {}
    for path, fam, name, hold in man:
        if fam != 'kit':
            continue
        y, sr = sf.read(path); y = y.mean(1); hold = float(hold); fs = []
        for i in range(4):
            s = int((hold + i * 0.55) * sr); seg = y[s:s + int(0.4 * sr)]
            m = librosa.feature.melspectrogram(y=seg, sr=sr, n_mels=40, n_fft=2048, hop_length=512)
            fs.append(librosa.power_to_db(m + 1e-10).flatten())
        feat[name] = fs
    names = list(feat)
    for i, part in enumerate(['kick', 'snare', 'closed hat', 'open hat']):
        print(f'\n{part} (mean dB difference; 0 identical, 4+ clearly different)')
        print(' ' * 10 + ''.join(f'{n[:8]:>9}' for n in names))
        for a in names:
            print(f'{a[:9]:10}' + ''.join(f'{np.mean(np.abs(feat[a][i] - feat[b][i])):9.1f}' for b in names))
    sys.exit(0)

rows = []
for path, fam, name, hold in man:
    x, sr = sf.read(path); L, R = x[:, 0], x[:, 1]
    st = np.sqrt((np.mean(L ** 2) + np.mean(R ** 2)) / 2); mono = np.sqrt(np.mean(((L + R) / 2) ** 2))
    r = {'sound': f'{fam} {name}', 'loud_db': round(float(20 * np.log10(st + 1e-9)), 1),
         'mono_loss_db': round(float(20 * np.log10(mono / st)), 1)}
    if fam != 'kit':
        t = analyze(path, at=float(hold) + 0.02)
        for k in ['attack_ms', 'T60_est_s', 'brightness_hz_onset_100ms_500ms', 'pitch_jitter_cents', 'noise_share_pct']:
            r[k] = t.get(k)
    rows.append(r)
json.dump(rows, open(os.path.join(out, 'measurements.json'), 'w'), indent=1)
print('| sound | loud dB | mono loss dB | attack ms | T60 s | brightness Hz (0/100/500 ms) | jitter c | noise % |')
print('|---|---|---|---|---|---|---|---|')
for r in rows:
    b = r.get('brightness_hz_onset_100ms_500ms') or ''
    print(f"| {r['sound']} | {r['loud_db']} | {r['mono_loss_db']} | {r.get('attack_ms', '')} | {r.get('T60_est_s', '')} | "
          f"{'/'.join(str(v) for v in b) if b else ''} | {r.get('pitch_jitter_cents', '')} | {r.get('noise_share_pct', '')} |")
