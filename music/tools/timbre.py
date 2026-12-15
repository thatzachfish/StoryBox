#!/usr/bin/env python3
"""timbre.py - an instrument's fingerprint: why it sounds real (or fake).

  python3 timbre.py note.wav                      # analyze the loudest note in the file
  python3 timbre.py note.wav --at 2.5             # the note starting near 2.5 s
  python3 timbre.py a.wav b.wav ...               # compare (e.g. the synth vs a real recording)

Measures one note:
- attack (10%->90% time, ms), decay to -20/-40 dB (T20/T40 -> T60 estimate), sustain level
- pitch (f0), vibrato rate (Hz) and depth (cents), onset pitch scoop/drift (cents)
- harmonics 1-12 (dB re fundamental), odd/even balance, inharmonicity (partial stretch)
- brightness over time (centroid at onset / 100 ms / 500 ms: real instruments darken as they decay)
- noise share (energy between harmonics: bow, breath, hammer)
- level fluctuation (shimmer) and pitch jitter (static synths have ~0: "too clean")
- stereo width
Needs: librosa numpy soundfile
"""
import sys
import numpy as np
import librosa


def onsets_strongest(y, sr, at=None):
    on = librosa.onset.onset_detect(y=y, sr=sr, units='samples', backtrack=True)
    if len(on) == 0:
        return 0, len(y)
    if at is not None:
        i = int(np.argmin(np.abs(on - at * sr)))
    else:
        rms = [np.sqrt(np.mean(y[o:o + 2048] ** 2)) for o in on]
        i = int(np.argmax(rms))
    s = on[i]
    e = on[i + 1] if i + 1 < len(on) else len(y)
    return s, e


def analyze(path, at=None):
    yst, sr = librosa.load(path, sr=44100, mono=False)
    if yst.ndim == 1:
        yst = np.vstack([yst, yst])
    y = yst.mean(axis=0)
    s, e = onsets_strongest(y, sr, at)
    e = min(e, s + int(6 * sr))
    x = y[s:e]
    r = {'file': path.split('/')[-1], 'note_start_s': round(s / sr, 2), 'note_len_s': round(len(x) / sr, 2)}
    hop = 128
    env = librosa.feature.rms(y=x, frame_length=512, hop_length=hop)[0]
    t = np.arange(len(env)) * hop / sr
    pk = int(np.argmax(env))
    pv = env[pk] + 1e-12
    a10 = np.argmax(env >= 0.1 * pv)
    a90 = np.argmax(env >= 0.9 * pv)
    r['attack_ms'] = round((a90 - a10) * hop / sr * 1000, 1)
    db = 20 * np.log10(env / pv + 1e-9)
    after = db[pk:]
    def cross(level):
        k = np.argmax(after <= level)
        return round(k * hop / sr, 3) if k > 0 else None
    r['t_to_-20dB_s'], r['t_to_-40dB_s'] = cross(-20), cross(-40)
    if r['t_to_-20dB_s']:
        r['T60_est_s'] = round(r['t_to_-20dB_s'] * 3, 2)
    mid = pk + int(0.3 * sr / hop)
    r['level_at_300ms_db'] = round(float(db[mid]), 1) if mid < len(db) else None

    # pitch
    f0, vf, _ = librosa.pyin(x[:int(3 * sr)], fmin=40, fmax=2000, sr=sr, frame_length=2048, hop_length=256)
    f0v = f0[vf] if vf is not None else np.array([])
    if len(f0v) > 5:
        F = float(np.median(f0v))
        r['f0_hz'] = round(F, 1)
        r['note'] = librosa.hz_to_note(F)
        cents = 1200 * np.log2(f0v / F)
        r['onset_pitch_offset_cents'] = round(float(np.median(cents[:4])), 1)
        steady = cents[min(len(cents) - 1, 20):]
        if len(steady) > 32:
            c = steady - np.convolve(steady, np.ones(9) / 9, mode='same')
            sp = np.abs(np.fft.rfft((steady - steady.mean()) * np.hanning(len(steady))))
            fr = np.fft.rfftfreq(len(steady), 256 / sr)
            band = (fr > 3) & (fr < 9)
            if band.any() and sp[band].max() > 3 * np.median(sp[1:]):
                r['vibrato_hz'] = round(float(fr[band][np.argmax(sp[band])]), 2)
                r['vibrato_depth_cents'] = round(float(np.std(steady) * 2.8), 1)
            else:
                r['vibrato_hz'] = None
            r['pitch_jitter_cents'] = round(float(np.std(c)), 2)
    else:
        F = None
        r['f0_hz'] = None

    # harmonics from a window 50-250 ms after the peak
    w0 = s + pk * hop + int(0.05 * sr)
    seg = y[w0:w0 + 8192]
    if F and len(seg) == 8192:
        S = np.abs(np.fft.rfft(seg * np.hanning(8192)))
        fr = np.fft.rfftfreq(8192, 1 / sr)
        h, hf = [], []
        for k in range(1, 13):
            band = (fr > F * k * 0.94) & (fr < F * k * 1.06)
            if not band.any() or F * k > sr / 2 - 500:
                break
            j = np.argmax(np.where(band, S, 0))
            h.append(S[j])
            hf.append(fr[j])
        h = np.array(h)
        r['harmonics_db'] = [round(float(20 * np.log10(v / h[0] + 1e-9)), 1) for v in h]
        if len(h) >= 6:
            odd = np.sum(h[2::2] ** 2)
            even = np.sum(h[1::2] ** 2)
            r['odd_even_db'] = round(float(10 * np.log10(odd / (even + 1e-12))), 1)
            stretch = [(hf[k] / (F * (k + 1)) - 1) * 1200 for k in range(len(hf))]
            r['inharmonicity_cents_at_h6'] = round(float(stretch[min(5, len(stretch) - 1)]), 1)
        # noise share: energy outside +-3% of harmonics, up to 8 kHz
        mask = np.zeros_like(fr, bool)
        for k in range(1, int(8000 / F)):
            mask |= (fr > F * k * 0.97) & (fr < F * k * 1.03)
        lim = (fr > F * 0.8) & (fr < 8000)
        r['noise_share_pct'] = round(float(np.sum(S[lim & ~mask] ** 2) / np.sum(S[lim] ** 2) * 100), 1)

    # brightness over time
    C = librosa.feature.spectral_centroid(y=x, sr=sr, hop_length=hop)[0]
    def cat(sec):
        k = pk + int(sec * sr / hop)
        return int(C[k]) if k < len(C) else None
    r['brightness_hz_onset_100ms_500ms'] = [cat(0), cat(0.1), cat(0.5)]
    # shimmer: level wobble in the sustain (0.2-1.0 s after peak), dB std after removing the trend
    a, b = pk + int(0.2 * sr / hop), pk + int(1.0 * sr / hop)
    if b < len(db):
        seg_db = db[a:b]
        tr = np.polyval(np.polyfit(np.arange(len(seg_db)), seg_db, 2), np.arange(len(seg_db)))
        r['level_wobble_db'] = round(float(np.std(seg_db - tr)), 2)
    L, R = yst[0][s:e], yst[1][s:e]
    r['stereo_width'] = round(float(np.sqrt(np.mean((L - R) ** 2)) / (np.sqrt(np.mean((L + R) ** 2)) + 1e-9)), 2)
    return r


if __name__ == '__main__':
    args = sys.argv[1:]
    at = float(args[args.index('--at') + 1]) if '--at' in args else None
    files = [a for i, a in enumerate(args) if not a.startswith('--') and (i == 0 or args[i - 1] != '--at')]
    if not files:
        print(__doc__)
        sys.exit(1)
    res = [analyze(f, at) for f in files]
    keys = []
    for r in res:
        for k in r:
            if k not in keys:
                keys.append(k)
    if len(res) == 1:
        for k in keys:
            print(f'{k:34s} {res[0].get(k)}')
    else:
        print('| measure | ' + ' | '.join(r['file'] for r in res) + ' |')
        print('|---' * (len(res) + 1) + '|')
        for k in keys[1:]:
            print(f'| {k} | ' + ' | '.join(str(r.get(k)) for r in res) + ' |')
