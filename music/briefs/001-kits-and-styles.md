# 001 - Kits are sounds, Styles are patterns

Type: engine/feature change (drums)
Target: `app/dsp/amb.c` drums: `drum_fire`, `render_snare`, `shaker_fire`, `ride_fire`, `tom_fire`, `agogo_fire`, `gdrum`,
`FEEL_MS`, the `par[P_KIT]` pattern branches (~lines 1578-1610, 1960-2020), the dusty/SP-1200 bus (~4357-4405); the UI's kit picker in `app/ui.c`.
Status: proposed (music Claude, 2026-12-14), approved by Zach to start.

## Why
Zach: "a lot of the drums sound very similar to each other when I try out the different kits in Groove mode."
Today a kit is mostly a *playing style* (its patterns, its feel offsets, its extra percussion); the sounds barely change.
Groove mode drops the style (Zach plays the pattern), so the kits collapse into near-copies. Measured on the host build
(mean mel-spectrum difference between kits' single hits, dB; 0 = identical, about 4 or more = clearly different):
- Highlife vs Soft: kick 0.7, snare 1.0, closed hat 0.7, open hat 1.6. Highlife's sounds *are* Soft's.
- Kick: every kit but Boom bap within 0.7-3.9 of the others: one drum, slightly retuned.
- Closed hat: Soft, Backbeat, Bright, Highlife, Boom bap within 0.5-3.2 of each other.
- Toms, ride, shaker, bells: identical in all seven kits.
Ratings (refs/instrument-check-2026-12-14.md): Soft, Backbeat, Lounge, Bright, Boom bap 4/5; Brushes 3; Highlife "sounds the same as Bright".

## Spec
1. **Split `P_KIT` into two parameters**: `P_KIT` = the drum sounds, `P_STYLE` = patterns + feel (`FEEL_MS`) + which
   percussion a pattern calls. Every branch that reads `par[P_KIT]` to choose *notes or timing* reads `P_STYLE`;
   every branch that chooses *sound* reads `P_KIT`.
2. **Kits become data**: one `const` table row per kit, holding every voice's settings, so a kit is a table, not code:
   kick (start-pitch ratio, T60, click, drive, tuning offset in semitones), snare (body Hz, head T60, wire T60, head/wire mix,
   clap bursts, rim), closed hat (high-pass Hz, decay, noise vs metallic mix), open hat (decay), shaker, ride (decay, bell amount),
   toms (tuning ratio set, decay, skin noise), two percussion slots (which perc voice + its tuning), and the bus (dust/bitcrush on/off, rate, bits, drive).
3. **Five kits, each clearly its own** (these are starting points: tune by ear with Zach):

   | Kit | Character | Kick | Snare | Hats | Toms | Perc 1 / 2 | Bus |
   |---|---|---|---|---|---|---|---|
   | Soft | calm acts, sleep | felted, round, short click, T60 ~0.35 s | rim-ish, soft wires | dark, quiet | low, soft mallets | shaker / wood block | clean |
   | Live (from Backbeat) | played kit in a room | tight beater click, T60 ~0.45 s | 185 Hz body, bright wires | real-ish, medium | tuned to the chord, ringing | rim / tambourine | light dust |
   | Jazz (Brushes + Lounge) | brushes and ride | small, low, soft | brush sweep + cross-stick | ride-led, hats pedal-soft | high jazz toms | cross-stick / ride bell | clean |
   | Dance (from Bright) | four on the floor | 909-ish: long sweep, hard click, T60 ~0.55 s | clap (3 bursts) + body | bright, crisp, ~8-10 kHz | synthetic, pitched | clap / cowbell | clean, punchy |
   | Dusty (from Boom bap) | SP-1200 boom bap | big, driven, T60 ~0.7 s | fat crack + clap layer, late | dark-crisp, sampler-crunched | low, chunky | vinyl snap / rimshot | 26 kHz 12-bit, saturated, crackle |

   Highlife becomes a **Style** (its bell timeline, easy feel) played on any kit (Live by default).
4. **Styles**: Soft, Backbeat, Brushes, Lounge, Four on the floor, Highlife, Boom bap (plus the existing waltz handling).
5. **Migration, so no act changes character**: the old `P_KIT` value in each act's recipe maps to (Kit, Style):
   0 Soft → (Soft, Soft); 1 Backbeat → (Live, Backbeat); 2 Brushes → (Jazz, Brushes); 3 Lounge → (Jazz, Lounge);
   4 Bright → (Dance, Four on the floor); 5 Highlife → (Live, Highlife); 6 Boom bap → (Dusty, Boom bap).
   Saved Groove sessions keep working (map their kit the same way).
6. **Groove Drums lane**: plays the chosen Kit's sounds. Its 11 keys stay (kick, snare, hat, open hat, shaker, ride, toms L/M/H,
   perc 1, perc 2), but perc 1/2 now come from the kit. Kit is chosen in Groove itself, independent of the story (Zach's rule:
   Groove takes nothing from the stories). Optional later: a Groove "Feel" choice borrowing a Style's `FEEL_MS`.

## Acceptance test
- Host: run `sh music/tools/check.sh` (the instrument check and the kit-difference matrix). Every pair of kits differs by
  4 dB or more on at least two of kick / snare / closed hat; toms and perc differ between kits.
- Host: render the drum-heavy acts before/after (Pre-show, Intermission, Post Show, any Boom bap act): the same patterns and feel.
- Zach, on the FM-1 in Groove mode: can tell all five kits apart by ear without looking.
- CPU: no more drum voices than now (parameter tables only). RAM: the tables are a few hundred bytes.

## Constraints
Smallest change that gets the sound. Tables, not new code paths per kit. Don't change Structure, Energy or fills behaviour.
GM MIDI drum notes unchanged (Loopy Pro mappings). The firmware Claude owns the build and commits.
