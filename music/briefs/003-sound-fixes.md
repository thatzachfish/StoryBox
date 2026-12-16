# 003 - Sound fixes found while composing (Koto presses, sharp notes in themes, plucked themes, two fixed values)

Type: engine fixes + two of Zach's requests (Pad Bright and Bass Fifth fixed)
Target: `app/dsp/amb.c`: `pk_pluck` (the Koto's press), `act_part` / `theme_fire` / `en_sting_name` (the '#' between acts),
`ks[]`, `render_lead_v`, `theme_note`, `theme_render`, `theme_fire` (plucked themes); the Pad and Bass pages in `app/ui.c`.
Status: built in 0.10.24 (firmware Claude, 2026-12-15), on the test page.

Everything here was found by recording the 0.10.22 engine on the host and measuring it, while composing a new story
(Campfire, a draft for Market Day's slot: music Claude's branch, not yet in a brief). Each item stands alone.

## 1. The Koto presses three notes in ten up from a semitone below
`pk_pluck`: `v->ks_bend = koto && (pk_seed >> 24) < 77u ? 0.944f : 1.0f`: three in ten of the Koto's notes start a
semitone flat and are pressed up into pitch after 80 ms (a koto player's oshide). Over Western chords that start is a
wrong note. Zach heard it at once: "the lead instrument is sometimes sounding de-tuned", "this lead instrument de-tune is
really messing with your vibe"; in the instrument check he tagged the Koto "Out of tune" (it's otherwise one of his
favourites, 4/5).
Measured (Campfire, the Koto alone, host): notes sliding up into pitch 10 of 33 and 11 of 30; with the press off, 3 of 34
and 2 of 30 (those are its vibrato). Settled notes are within 3-5 cents either way.

**Spec:** press only where it is a scale step: when the note a semitone below is in the act's scale (E to F, B to C in C
major), and at most one note in ten. Otherwise no press. (If that's more than the smallest change, turn the press off.)
**Acceptance:** Campfire's Koto alone (`music/tools`, a solo render): notes sliding 60+ cents into pitch, 1 in 10 or fewer;
none starting on a note outside the scale.

## 2. A sharp in a theme breaks the act-by-act themes
A one-shot written as one theme per act ("act1#act2#act3#act4", as Fast and Slow's third) is split at every '#',
including the sharp in a note: "F#4" ends the act's part. Fast and Slow's themes happen to have no sharps, so it
never showed. Campfire's had F# and C#: the first act's theme played (its note reader takes "F#" as a sharp), but the split between acts
counts every sharp as a separator, so the other three acts got the wrong text and stayed silent (`en_theme_busy` stayed 0).
Workaround used in the drafts: flats (Gb4 for F#4), which sound the same.

**Spec:** a '#' is a sharp when it follows a note letter (A to G); otherwise it's the separator between acts. The same rule
in `act_part`, `theme_fire` and wherever else a sting or its name is split per act.
**Acceptance:** a theme "@3;F#4:1 A4:1#@3;B4:1 C#5:1#..." plays in every act (host: `en_theme_busy` reaches 2 in each),
with F#4 and C#5 heard; Fast and Slow's stings send the same MIDI as before (notes, velocities, sample times).

## 3. Themes on a plucked string
`theme_fire` refuses a plucked lead (Guitar, Slide) and plays the flute instead, because the strings keep their loop in
`ks[]` per player voice and a theme's voice has none (it would share lead voice 0's). Zach wants Campfire's tune on the
Guitar lead (the koto-like one he likes) rather than the flute, which is Fast and Slow's own sound: "i am not sold on the
new lead sound over the koto sound"; take 4, with the tune on the Guitar, is the one he likes.

**Spec:** ready as `music/patches/003-plucked-themes.diff` (applies cleanly to 1bf8ef7, builds on the host):
`ks` gets two more rows (the themes' two parts: +4 KB in the pool, 2 x 1024 x int16: check it fits the 464 KB budget); `ks_base` picks the row a voice array
starts at (0 the lead, NLEAD + p a theme part); a theme note on a string plucks its own string (no legato for strings); the
flute fallback stays for an out-of-range sound only. Tested on the host in Campfire: every act's tune plays its notes on
the Guitar, the player's Lead unaffected.
**Acceptance:** a theme "@3;..." plays on the Guitar (host: the notes heard as written); the Lead playing at the same time
keeps its own string (no clicks, no stolen notes); CPU: one more string voice at most two at a time, measured on the
device's load meter in Campfire's Chase.

## 4. Pad Bright and Bass Fifth: the values to fix them at (Zach's requests 7 and 3)
Zach "seldom uses Bright" and "almost never Fifth". Both are in every act's recipe, and the acts' values differ for good
reasons (Sleep's Stillness Bright 15, Palm Wine's Dance 66; Fifth from 25 to 60). So:
- **Remove the knobs; keep each act's recipe value.** A story keeps its colours, and nothing needs re-tuning.
- **Groove** (no recipe): Bright **55**, Fifth **40**.
- The player's brightness control becomes brief 002's Presence (Warm / Natural / Present), one setting for everything,
  which is how he actually wants to use it.

## 5. (Small, optional) the one-shots' Tone per act
Campfire's Chase wants its tune's pluck darker (one-shots Tone 30) than the calm acts (50); the one-shots' Tone is one
setting for all. If it's cheap, let an act's recipe carry it (like Surf); otherwise skip.

## Not a bug, for the record
The music Claude's earlier notes said Swing "barely shows" in Rooftop, Intermission and Campfire. Wrong: that measure
looked at the 8th notes, and StoryBox swings the off-16ths. Measured on the 16ths it swings as set (Rooftop Cypher 0.323 of
the beat for an expected 0.325; Intermission Lights Up 0.31 for 0.30; Campfire 0.29 for 0.287). `listen.py` now reports both.

## Constraints
The firmware Claude owns the build and commits. Smallest change for each. No change to the stories' recipes here (Campfire
comes as its own brief once Zach approves it).

## Built (firmware Claude, 0.10.24)
1. **Koto**: pressed only when the semitone below is in the act's scale, one note in ten (`pk_pluck`).
2. **Sharps**: `act_sep()`: a '#' after A-G is a sharp; `act_part` and `en_sting_name` use it. Checked on the host:
   "@3;F#4:1 A4:1#@3;B4:1 C#5:1#..." splits into its four acts, each whole. Fast and Slow (no sharps) unchanged.
3. **Plucked themes**: the patch applied as written. Its +4 KB in the pool paid for by the echo's tape (3.3 s to 3.1 s).
   Checked on the host: a theme on the Guitar (sound 3) plays every note; the device load still to see on Campfire's Chase.
4. **Bright and Fifth**: their knobs went in 0.10.23; the acts keep their recipes' values; Groove's first values Bright 55,
   Fifth 40.
5. **One-shots' Tone per act**: skipped (the one-shots' settings are the story's, not the act's: not the smallest change).
