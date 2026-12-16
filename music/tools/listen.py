#!/usr/bin/env python3
"""listen.py - Claude's "ears". Measures what a producer hears in an audio file.

Usage:
  python3 listen.py song.mp3              # human-readable report
  python3 listen.py song.mp3 --json       # machine-readable
  python3 listen.py a.mp3 b.wav c.flac    # several files, plus a comparison table

Reports: tempo + steadiness, swing, key + mode, chord timeline, sections,
loudness/dynamics, spectral balance (sub/bass/mids/highs), stereo width,
drum vs. tonal energy, brightness, rhythmic density.
These are measurements, not ears: chords and key are estimates (usually right
for pop/hip-hop/EDM, shakier for dense jazz or heavily detuned material).
Needs: pip install --break-system-packages librosa soundfile numpy
"""
import sys, json
import numpy as np
import librosa

NOTES = ['C', 'C#', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B']
# Krumhansl-Kessler key profiles
MAJ = np.array([6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88])
MIN = np.array([6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17])


def chord_templates():
    names, temps = [], []
    shapes = {'': [0, 4, 7], 'm': [0, 3, 7], '7': [0, 4, 7, 10], 'maj7': [0, 4, 7, 11],
              'm7': [0, 3, 7, 10], 'sus4': [0, 5, 7], 'dim': [0, 3, 6]}
    for r in range(12):
        for q, iv in shapes.items():
            t = np.zeros(12)
            for i in iv:
                t[(r + i) % 12] = 1
            t[r] += 0.5  # root weight
            names.append(NOTES[r] + q)
            temps.append(t / np.linalg.norm(t))
    return names, np.array(temps)


def fmt_time(s):
    return f"{int(s // 60)}:{int(s % 60):02d}"


def analyze(path):
    y_st, sr = librosa.load(path, sr=22050, mono=False)
    if y_st.ndim == 1:
        y_st = np.vstack([y_st, y_st])
    y = y_st.mean(axis=0)
    dur = len(y) / sr
    out = {'file': path, 'duration': round(dur, 1)}

    # --- rhythm
    y_h, y_p = librosa.effects.hpss(y)
    onset = librosa.onset.onset_strength(y=y, sr=sr)
    tempo, beats = librosa.beat.beat_track(onset_envelope=onset, sr=sr, start_bpm=95)
    tempo = float(np.atleast_1d(tempo)[0])
    # fold into the 65-150 BPM "felt" range most producers count in (keeps every other beat)
    while tempo > 150 and len(beats) > 8:
        tempo /= 2
        beats = beats[::2]
    bt = librosa.frames_to_time(beats, sr=sr)
    ibi = np.diff(bt)
    steadiness = float(1 - np.std(ibi) / np.mean(ibi)) if len(ibi) > 4 else None
    out['tempo_bpm'] = round(tempo, 1)
    out['tempo_alternatives'] = [round(tempo / 2, 1), round(tempo * 2, 1)]
    out['tempo_steadiness'] = round(steadiness, 3) if steadiness else None  # ~0.98+ = grid/drum machine

    # swing: where do onsets between beats land? 0.5 = straight 8ths, ~0.62-0.67 = swung
    on_t = librosa.onset.onset_detect(onset_envelope=onset, sr=sr, units='time')
    pos = []
    for t in on_t:
        i = np.searchsorted(bt, t) - 1
        if 0 <= i < len(bt) - 1:
            ph = (t - bt[i]) / (bt[i + 1] - bt[i])
            if 0.35 < ph < 0.8:
                pos.append(ph)
    out['offbeat_position'] = round(float(np.median(pos)), 3) if len(pos) > 8 else None   # 8th-note swing (0.50 straight)
    # 16th-note swing (MPC / StoryBox style): where the off-sixteenth after each beat lands; 0.25 straight, ~0.31 = 62%
    yp_on = librosa.onset.onset_detect(onset_envelope=librosa.onset.onset_strength(y=y_p, sr=sr), sr=sr, units='time')
    p16 = []
    for t in yp_on:
        i = np.searchsorted(bt, t) - 1
        if 0 <= i < len(bt) - 1:
            ph = (t - bt[i]) / (bt[i + 1] - bt[i])
            if 0.15 < ph < 0.45:
                p16.append(ph)
    out['sixteenth_position'] = round(float(np.median(p16)), 3) if len(p16) > 8 else None
    out['sixteenth_swing_pct'] = round(200 * out['sixteenth_position'], 1) if out['sixteenth_position'] else None
    out['onsets_per_second'] = round(len(on_t) / dur, 2)

    # --- tonality
    chroma = librosa.feature.chroma_cqt(y=y_h, sr=sr, tuning=librosa.estimate_tuning(y=y_h, sr=sr), bins_per_octave=36)
    cm = chroma.mean(axis=1)
    scores = []
    for r in range(12):
        scores.append((np.corrcoef(cm, np.roll(MAJ, r))[0, 1], NOTES[r] + ' major'))
        scores.append((np.corrcoef(cm, np.roll(MIN, r))[0, 1], NOTES[r] + ' minor'))
    scores.sort(reverse=True)
    out['key'] = scores[0][1]
    out['key_confidence'] = round(float(scores[0][0]), 2)
    out['key_runner_up'] = scores[1][1]
    out['pitch_class_weights'] = {NOTES[i]: round(float(v / cm.max()), 2) for i, v in enumerate(cm)}

    # chords, one per beat, merged
    names, T = chord_templates()
    cs = librosa.util.sync(chroma, beats, aggregate=np.median) if len(beats) > 2 else chroma
    seq = []
    for j in range(cs.shape[1]):
        v = cs[:, j]
        if v.max() < 1e-3:
            seq.append('N')
            continue
        v = v / (np.linalg.norm(v) + 1e-9)
        seq.append(names[int(np.argmax(T @ v))])
    bts = np.concatenate([[0], bt])
    chords = []
    for j, c in enumerate(seq):
        t = float(bts[j]) if j < len(bts) else dur
        if chords and chords[-1]['chord'] == c:
            chords[-1]['beats'] += 1
        else:
            chords.append({'time': round(t, 1), 'chord': c, 'beats': 1})
    chords = [c for c in chords if c['beats'] >= 2] or chords
    out['chord_timeline'] = chords[:120]
    # most common loop: most frequent 4-chord window
    simple = [c['chord'] for c in chords]
    grams = {}
    for i in range(len(simple) - 3):
        g = ' - '.join(simple[i:i + 4])
        grams[g] = grams.get(g, 0) + 1
    out['common_progressions'] = sorted(grams.items(), key=lambda x: -x[1])[:3]

    # --- structure
    mfcc = librosa.feature.mfcc(y=y, sr=sr, n_mfcc=13)
    feat = np.vstack([librosa.util.normalize(chroma, axis=1), librosa.util.normalize(mfcc, axis=1)])
    if len(beats) > 16:
        feat = librosa.util.sync(feat, beats)
    k = int(np.clip(dur // 25, 3, 10))
    try:
        bounds = librosa.segment.agglomerative(feat, k)
        bt_full = np.concatenate([[0], bt]) if len(beats) > 16 else librosa.frames_to_time(np.arange(feat.shape[1]), sr=sr)
        btimes = [float(bt_full[min(b, len(bt_full) - 1)]) for b in bounds]
        rms_all = librosa.feature.rms(y=y)[0]
        rt = librosa.frames_to_time(np.arange(len(rms_all)), sr=sr)
        # label sections by similarity (A, B, C...)
        segs, labels, centroids = [], [], []
        for i, s in enumerate(btimes):
            e = btimes[i + 1] if i + 1 < len(btimes) else dur
            a, b = bounds[i], (bounds[i + 1] if i + 1 < len(bounds) else feat.shape[1])
            c = feat[:, a:max(b, a + 1)].mean(axis=1)
            lab = None
            for li, cc in enumerate(centroids):
                if np.corrcoef(c, cc)[0, 1] > 0.9:
                    lab = chr(65 + li)
                    break
            if lab is None:
                centroids.append(c)
                lab = chr(64 + len(centroids))
            m = (rt >= s) & (rt < e)
            en = float(20 * np.log10(rms_all[m].mean() + 1e-9)) if m.any() else None
            segs.append({'start': fmt_time(s), 'end': fmt_time(e), 'label': lab,
                         'energy_db': round(en, 1) if en else None})
        out['sections'] = segs
    except Exception as ex:
        out['sections'] = f'failed: {ex}'

    # --- sound / mix
    rms = librosa.feature.rms(y=y)[0]
    db = 20 * np.log10(rms + 1e-9)
    out['loudness_rms_db'] = round(float(20 * np.log10(np.sqrt(np.mean(y ** 2)) + 1e-9)), 1)
    out['peak_db'] = round(float(20 * np.log10(np.max(np.abs(y)) + 1e-9)), 1)
    out['dynamic_range_db'] = round(float(np.percentile(db, 95) - np.percentile(db, 10)), 1)
    S = np.abs(librosa.stft(y, n_fft=4096)) ** 2
    f = librosa.fft_frequencies(sr=sr, n_fft=4096)
    bands = {'sub <60': (0, 60), 'bass 60-250': (60, 250), 'low-mid 250-800': (250, 800),
             'mid 800-3k': (800, 3000), 'presence 3-6k': (3000, 6000), 'air >6k': (6000, sr / 2)}
    tot = S.sum()
    out['spectral_balance_pct'] = {k: round(float(S[(f >= a) & (f < b)].sum() / tot * 100), 1) for k, (a, b) in bands.items()}
    out['brightness_hz'] = round(float(librosa.feature.spectral_centroid(y=y, sr=sr).mean()))
    out['percussive_share'] = round(float(np.sum(y_p ** 2) / (np.sum(y_h ** 2) + np.sum(y_p ** 2))), 2)
    L, R = y_st[0], y_st[1]
    side, mid = (L - R) / 2, (L + R) / 2
    out['stereo_width'] = round(float(np.sqrt(np.mean(side ** 2)) / (np.sqrt(np.mean(mid ** 2)) + 1e-9)), 2)
    return out


def report(a):
    L = [f"## {a['file']}  ({fmt_time(a['duration'])})",
         f"Tempo: {a['tempo_bpm']} BPM (or {a['tempo_alternatives'][0]}/{a['tempo_alternatives'][1]}), steadiness {a['tempo_steadiness']} "
         f"(≥0.98 grid-tight, <0.95 live/loose)",
         f"Swing: 8ths {a['offbeat_position']} (0.50 straight) | 16ths {a['sixteenth_position']} (0.25 straight) = {a['sixteenth_swing_pct']}% | {a['onsets_per_second']} hits/sec",
         f"Key: {a['key']} (conf {a['key_confidence']}; runner-up {a['key_runner_up']})",
         f"Common loops: " + '; '.join(f"{g} (x{n})" for g, n in a['common_progressions']),
         "Chords (first 24): " + ' | '.join(f"{c['time']}s {c['chord']}" for c in a['chord_timeline'][:24]),
         f"Loudness {a['loudness_rms_db']} dB RMS, peak {a['peak_db']} dB, dynamic range {a['dynamic_range_db']} dB",
         f"Balance %: {a['spectral_balance_pct']}",
         f"Brightness {a['brightness_hz']} Hz | percussive share {a['percussive_share']} | stereo width {a['stereo_width']}"]
    if isinstance(a['sections'], list):
        L.append("Sections: " + ' '.join(f"[{s['start']} {s['label']} {s['energy_db']}dB]" for s in a['sections']))
    return '\n'.join(L)


if __name__ == '__main__':
    files = [x for x in sys.argv[1:] if not x.startswith('--')]
    if not files:
        print(__doc__)
        sys.exit(1)
    res = [analyze(p) for p in files]
    if '--json' in sys.argv:
        print(json.dumps(res if len(res) > 1 else res[0], indent=1))
    else:
        for r in res:
            print(report(r) + '\n')
        if len(res) > 1:
            print('| file | bpm | key | swing | loud dB | dyn dB | bass% | bright Hz | perc |')
            print('|---|---|---|---|---|---|---|---|---|')
            for r in res:
                b = r['spectral_balance_pct']
                print(f"| {r['file'].split('/')[-1]} | {r['tempo_bpm']} | {r['key']} | {r['offbeat_position']} | {r['loudness_rms_db']} | "
                      f"{r['dynamic_range_db']} | {round(b['sub <60'] + b['bass 60-250'], 1)} | {r['brightness_hz']} | {r['percussive_share']} |")
