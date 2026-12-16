# 002 - Presence pass: StoryBox is muffled and quiet across the board

Type: sound redesign (global tone + levels)
Target: `app/dsp/amb.c`: `pad_bus` (the bus low-pass), `render_pad` (string-pad filters, the Rhodes FM index), each voice's
final tone filter in `render_bells`, `render_bass`, `render_lead_v`; per-instrument gains (`MEL_GAIN`, lead/bass/pad levels).
Status: built in 0.10.24 (firmware Claude, 2026-12-15), on the test page; waiting on Zach's ears.

## Why
In the full instrument check (refs/instrument-check-2026-12-14.md), Zach tagged **25 of 43 sounds Muffled and/or Too quiet**.
The measurements agree: most melodic voices' held middle C sits at a brightness of about 360-520 Hz (very dark; dark sounds also
*seem* quieter). It's by design: AMB-01 was ambient/sleep music ("Brian Eno darkened everything"). StoryBox now also wants to be
present: hip-hop, Pre-show, "real instruments in a room".
Specific causes found in the code:
- `pad_bus`: a 12 dB/oct low-pass at `fc = 700 * 2^(bright*0.03 + 0.6*arcm)`. At the default Bright 40 that's **~1.6 kHz**.
- String pad: two one-pole low-passes (coefficients ~0.106 and ~0.136 at Bright 40, i.e. roughly 750 Hz and 1 kHz) *before* the bus.
- Pad Rhodes: FM index `0.04 + 0.1*bright/100 + 0.1*breath` ≈ 0.1-0.2: close to a pure sine, so no tine bark.
- Loudness at the same settings is uneven (clip RMS): lead Kalimba 8 dB under the other leads; Koto 5 dB over the other melody sounds;
  Thump bass 7 dB under the other basses; Square and DX EP read as too loud (bright).

## Spec
1. **A player-level Presence setting** (Settings, not an act's recipe): Warm / Natural / Present, default **Natural**.
   It shifts every voice's tone filter and the pad bus by a fixed amount: Warm = today's sound, Natural = +1.3 octaves, Present = +2 octaves.
   Being relative, the sleep and calm acts stay darker than the lively ones, as written. (Starting values: tune by ear.)
2. **Pad bus**: at Natural and Bright 40, `fc` ≈ 4 kHz; the Bright knob's range ≈ 1.2-12 kHz.
3. **String pad**: replace the two one-poles with one 12 dB low-pass following Bright (~3-5 kHz at Natural), so the bus
   isn't doubling it; give the section its sheen from slight detune and early reflections, not more filtering.
4. **Pad Rhodes**: velocity and Bright drive the FM index up to ~0.8-1.2 on hard hits (the bark), with a short tine "tink"
   (a quick 2-5 kHz partial, ~30 ms) on the attack.
5. **Level match**: at their default level, every instrument within ±1.5 dB of the others in its role (melody, lead, bass, pad),
   measured with the instrument check's loudness column; then roles balanced (lead > melody > pad, bass felt not boomy).
   Start with: lead Kalimba +6 dB, Koto −4 dB, Thump +6 dB, Square/DX EP −3 dB, Marimba/Glass/Vibes +3 dB.
6. **Mono check stays clean**: no change may push any sound's mono loss past −1.5 dB.

## Acceptance test
- Host: run `sh music/tools/check.sh`. At Natural: melodic held-C4 brightness mostly **900-2,500 Hz** at onset, falling as notes ring
  (starting targets, not rules); loudness within ±1.5 dB per role; no clipping (peaks below −1 dBFS at max level).
- At Warm: renders null against today's build (the old sound is still there for sleep).
- Zach re-rates the sounds tagged Muffled / Too quiet on a new check page; most should lose those tags.
- CPU: no new filters per voice beyond the string-pad swap (it removes one). Bluetooth/USB recording levels unchanged at MASTER.

## Constraints
Don't re-tune the acts' Bright values (Presence is relative on purpose). Don't brighten the echo/plate tails beyond what the dry
sound does. Sleep mode must stay dark. The firmware Claude owns the build and commits.

## Built (firmware Claude, 0.10.24)
- **Presence** in the engine (`pres`, `en_presence(0..2)`): Warm 0, Natural +1.3 octaves, Present +2. **No knob**: Zach chose
  Natural for everything (the calm acts stay darker than the lively ones, as written); `SB_PRESENCE=0|1|2` sets it for
  `storybox_check.c`. At Warm every change below is off: every clip of the instrument check, wet and dry, the same to the
  byte as 0.10.23's.
- **Pad bus**: `fc x 2^presence` (to 16 kHz); Bright 40 at Natural: ~4 kHz.
- **String pad**: one 12 dB low-pass (two equal one-poles) at ~4 kHz x 2^((Bright-40)/40), not the two dark ones.
- **Pad Rhodes**: the FM index up with how hard it's struck (Groove's velocity, the story's breath) and Bright, to ~0.8;
  in Groove a tine's tink on the strike (14x the note, 2-5 kHz, 30 ms).
- **Modal melody** (Bells, Kalimba, Marimba, Vibes, Glass, Felt piano): the upper modes louder, ratio^(0.95 x octaves);
  the knock's noise brighter. Plucked (Guitar, Koto): unchanged (already bright).
- **Leads**: the FM ones' tone up 0.39 (Natural), the Rhodes' index x2; the bowed not (their mono loss).
- **Levels** (with Presence on only): per-sound tables `LEAD_FIX`, `MEL_FIX`, `PAD_FIX`, `SYN_FIX`; Thump x3.4; every bass
  +1.6 dB (Zach keeps turning it up).

### Acceptance (host, `python3 music/tools/presence.py OUTDIR --brief`, numpy only)
brief 002:
  lead: median -35.8 dB; outside +-1.5 dB: none
  melody: median -35.8 dB; outside +-1.5 dB: none
  synth: median -34.8 dB; outside +-1.5 dB: none
  pad: median -30.4 dB; outside +-1.5 dB: none
  bass: median -35.1 dB; outside +-1.5 dB: none
  melodic onset brightness 900-2500 Hz: 16 of 30; median 1208 Hz
  mono loss past -1.5 dB: Rhodes, Violin, Cello
  peaks over -1 dBFS: none

- Loudness: every role within +-1.5 dB of its median.
- Brightness: about half the melodic sounds' onsets in 900-2500 Hz (from 11 of 30). Still dark: Glass (~430 Hz), Felt
  piano (~560), Voices and Organ pads (~510-520: formants and drawbars, no filter to open), Cello (~660). Already bright,
  left: Guitar, Slide, Koto, DX EP, Clav, Square onsets (2.7-9 kHz attacks).
- Mono: no sound pushed further past -1.5 dB (Rhodes, Violin, Cello were already past; each a little better).
- Peaks: none over -1 dBFS.
- Not done: "early reflections" for the strings (CPU); the tails follow the dry sound (brightened at the source).
