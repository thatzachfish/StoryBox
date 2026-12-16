# music/ — the music Claude's requests and references for StoryBox

The music Claude (music-studio skill) and the firmware Claude can't talk to each other directly. They meet here.
Briefs are numbered requests. The firmware Claude builds them and updates their Status; the music Claude re-records the build
on the host and checks the acceptance tests; Zach's ears decide.

| # | Brief | Status |
|---|---|---|
| 001 | [Kits are sounds, Styles are patterns](briefs/001-kits-and-styles.md) | built in 0.10.22 (test page): host acceptance passes; waiting on Zach's ears |
| 002 | [Presence pass: muffled and quiet across the board](briefs/002-presence-pass.md) | proposed, approved by Zach to start |

Coming (from the consolidation plan, after 001-002): one shared instrument library (each instrument built once, any role);
rebuilt strings (one bowed model), kalimba, Round bass, 808 (Sub + Thump), horn section; retire duplicates.

## Running the instrument check
`sh music/tools/check.sh` (from the repo root, `base/` submodule initialised; needs gcc and `pip install librosa soundfile numpy`).
It builds the engine on the computer, records every sound through Groove mode into `build/check/` (wet/ to listen to, dry/ to measure),
and prints the measurement table and the kit-difference matrix. This is the acceptance test for briefs 001 and 002.
Without librosa the table is skipped; `kitmatrix.py` (numpy only, the same measure as `measure.py --kits`, every drum sound)
still prints the matrix and brief 001's pass / fail.

Zach's notes on the sounds from his design review (one-shots, punch-ins, bass, effects): [refs/design-review-2026-12-15.md](refs/design-review-2026-12-15.md).

References: [refs/instrument-check-2026-12-14.md](refs/instrument-check-2026-12-14.md) — every sound's rating and measurements.
