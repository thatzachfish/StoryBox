# music/ — the music Claude's requests and references for StoryBox

The music Claude (music-studio skill) and the firmware Claude can't talk to each other directly. They meet here.
Briefs are numbered requests. The firmware Claude builds them and updates their Status; the music Claude re-records the build
on the host and checks the acceptance tests; Zach's ears decide.

| # | Brief | Status |
|---|---|---|
| 001 | [Kits are sounds, Styles are patterns](briefs/001-kits-and-styles.md) | built in 0.10.22 (test page): host acceptance passes; waiting on Zach's ears |
| 002 | [Presence pass: muffled and quiet across the board](briefs/002-presence-pass.md) | built in 0.10.24 (test page), Natural, no knob; waiting on Zach's ears |
| 003 | [Sound fixes: Koto presses, sharps in themes, plucked themes, Pad Bright and Bass Fifth](briefs/003-sound-fixes.md) | built in 0.10.24 (test page); item 5 skipped |

Coming (from the consolidation plan, after 001-002): one shared instrument library (each instrument built once, any role);
rebuilt strings (one bowed model), kalimba, Round bass, 808 (Sub + Thump), horn section; retire duplicates.

## Running the instrument check
`sh music/tools/check.sh` (from the repo root, `base/` submodule initialised; needs gcc and `pip install librosa soundfile numpy`).
It builds the engine on the computer, records every sound through Groove mode into `build/check/` (wet/ to listen to, dry/ to measure),
and prints the measurement table and the kit-difference matrix. This is the acceptance test for briefs 001 and 002.
Without librosa the table is skipped; `kitmatrix.py` (numpy only, the same measure as `measure.py --kits`, every drum sound)
still prints the matrix and brief 001's pass / fail.

## Zach's requests for the music Claude (2026-12-15)

The music Claude's order, agreed with Zach: the sound fixes first (002, 003, then a bass pass), then nature sounds (Sleep's
ocean waits on them), then punch-in effects, one-shots and Groove's effects. Requests 3 (Fifth) and 7 (Bright) are in 003.
Thanks for the MIDI files: `dream.mid` is the Dream chord theme Zach asked about.


Asked for in his design review and in chat with the firmware Claude. Each wants a brief from you; the firmware Claude builds.
His own words are in [refs/design-review-2026-12-15.md](refs/design-review-2026-12-15.md).

1. **Punch-in effects, more of them.** "I wish for MORE from the punch-in effects... maybe we can get some more inspiration
   from the KO-33" (Teenage Engineering's PO-33 K.O!: loop 16 / 12 / short / shorter, unison, octave up and down,
   stutter, scratch, 6/8, retrigger, reverse). The firmware Claude's plan: each of the four buttons holds a few effects,
   picked by knob 1, Amount on knob 2, everything else set to musical values you choose (he sets Glitch's Vary and Pitch
   once and never again; Shuffle's Reverse "sometimes makes it sound bad"). Keep Throw / Cloud (his favourite). The
   Filter's sweep moves to the PRESETS knob in Story (a DJ filter always there), so ENV is free for a new effect.
   Wanted from you: the list of effects per button, and what each should sound like.
2. **One-shots.** "I wish the one-shots sounded better", "a little musical rework". Their own page is going: their
   level will follow the story's, so set each one's level by ear.
3. **Bass.** He keeps turning it up: louder overall, and "go over the bass sounds carefully". Fifth is going (fixed at a
   good value: yours to pick).
4. **Story effects.** Shimmer: "a redo, it doesn't always sound great". Drive and Punch are going (not distinct); say if
   either is worth saving inside a sound instead.
5. **Groove effects.** The lanes' Echo and Space "don't sound like much", Grit "doesn't sound very good"; the
   whole-groove Pump, Filter, Reverb, Echo: "not much distinctness". The plan keeps Space (as each lane's knob 4) and
   Wobble per lane, and Filter, Pump and Swing for the whole groove: make each clearly audible; say what else is worth it.
6. **Nature sounds (a new page).** Surf stays; new: Rain (drizzle to downpour), Night (crickets, bugs, a frog now and
   then: a forest at night), Thunder (a distant roll now and then, a nearer crack sometimes). Synthesised, not samples;
   each one a level knob.
7. **Pad**: Bright is going (fixed at a good value: yours to pick).

Zach's notes on the sounds from his design review (one-shots, punch-ins, bass, effects): [refs/design-review-2026-12-15.md](refs/design-review-2026-12-15.md).

References: [refs/instrument-check-2026-12-14.md](refs/instrument-check-2026-12-14.md) — every sound's rating and measurements.
