# Instrument check, 2026-12-14 (StoryBox 0.10.21)

Every sound recorded on the host build through Groove mode (music-studio `storybox_check.c`): a phrase in D at 90 BPM, then a held C4
(C2 for basses; kits: a beat, then each drum alone). Rated by Zach by ear, 1-5 (blank = not scored). Measured with `timbre.py`.

Brightness = spectral centroid of the held note at onset / 100 ms / 500 ms. Loudness = RMS of the whole clip at equal engine gain.

| # | Sound | Zach | Tags / note | Loudness dB | Mono loss dB | Brightness Hz | Measurement notes |
|---|---|---|---|---|---|---|---|
| 01 | lead Kalimba | 3 | Boring “totally fine but totally average” | -44.1 | -0.1 | 1212/426/764 | 8 dB quieter than the other lead sounds; Nearly a pure tone: none of a real kalimba's tine buzz or wooden-box thump |
| 02 | lead Bell | 3 | Muffled, Hollow/phasey | -40.1 | -0.7 | 1533/871/612 | 4 dB quieter than the other lead sounds |
| 03 | lead Flute | 3 | Digital/fake | -39.5 | -0.5 | 1109/1118/None | 3 dB quieter than the other lead sounds |
| 04 | lead Guitar | 4 | Digital/fake, Too bright | -36.7 | -0.2 | 6115/1764/1117 | Overtones much louder than the fundamental: bright but can read thin |
| 05 | lead Rhodes | 4 | Too quiet, Muffled | -34.6 | -6.7 | 481/None/None | Left and right partly cancel: loses 7 dB on a mono speaker, can sound hollow or phasey |
| 06 | lead Violin | 2 | Digital/fake, Muffled, Boring “doesn't sound at all like a violin” | -33.5 | -3.4 | 1047/1537/None | Left and right partly cancel: loses 3 dB on a mono speaker, can sound hollow or phasey; Its wooden body is three resonances (a real one has dozens): a likely cause of the 'digital sax' sound |
| 07 | lead Cello | 2 | Too quiet, Muffled, Thin | -35.7 | -6.8 | 662/772/None | Left and right partly cancel: loses 7 dB on a mono speaker, can sound hollow or phasey; Its wooden body is three resonances (a real one has dozens): a likely cause of the 'digital sax' sound |
| 08 | lead Slide | 4 | Too bright | -35.0 | -0.1 | 6237/1858/1023 | Overtones much louder than the fundamental: bright but can read thin |
| 09 | melody Bells | 3 | Hollow/phasey, Muffled | -38.8 | -0.6 | 516/475/463 |  |
| 10 | melody Kalimba | 3 | Digital/fake, Boring | -40.7 | -0.5 | 522/377/480 |  |
| 11 | melody Marimba | 2 | Boring, Too quiet, Muffled | -42.5 | -0.5 | 451/375/None | 3 dB quieter than the other melody sounds |
| 12 | melody Vibes | 3 | Too quiet, Muffled | -39.6 | -0.2 | 640/None/None |  |
| 13 | melody Guitar | 2 | Too quiet, Hollow/phasey, Digital/fake | -39.4 | -0.6 | 2069/434/416 |  |
| 14 | melody Glass | 2 | Too quiet, Muffled | -38.2 | -0.2 | 363/363/388 |  |
| 15 | melody Felt piano | 4 | Muffled, Too quiet | -36.3 | -0.9 | 398/400/388 | Its held C measures about 49 cents sharp: check by ear whether it sounds out of tune |
| 16 | melody Koto | 4 | Out of tune | -33.6 | -0.4 | 3136/872/462 | 5 dB louder than the other melody sounds |
| 17 | pad Rhodes | 4 |  | -30.9 | -0.5 | 472/474/470 | Completely static: no change in brightness or pitch as it rings, a classic 'synth' tell; Very dark and pure for a Rhodes: no tine 'bark' and no brightening when played harder |
| 18 | pad Voices | 3 | Muffled | -33.6 | -0.5 | 477/476/479 | Completely static: no change in brightness or pitch as it rings, a classic 'synth' tell |
| 19 | pad Strings | 3 | Too quiet, Muffled | -28.4 | -0.5 | 519/455/652 |  |
| 20 | pad Organ | 3 | Boring | -30.3 | -0.5 | 491/493/490 | Completely static: no change in brightness or pitch as it rings, a classic 'synth' tell |
| 21 | pad Horns |  | Too quiet, Muffled, Boring “indistinct” | -31.0 | -0.5 | 471/475/470 | Completely static: no change in brightness or pitch as it rings, a classic 'synth' tell; Measures identical to the Rhodes pad: in Groove's Chords lane, Horns seems to play the Rhodes |
| 22 | bass Round | 1 | Too quiet, Muffled | -35.7 | -0.1 | 121/121/127 |  |
| 23 | bass Upright | 3 | Too quiet, Muffled | -36.2 | -0.1 | 166/151/178 |  |
| 24 | bass Synth |  | Too quiet, Digital/fake | -37.3 | -0.1 | 178/185/221 |  |
| 25 | bass Sub |  | Too quiet, Digital/fake | -35.5 | -0.1 | 147/144/155 |  |
| 26 | bass Acid | 2 | Boring, Digital/fake, Too quiet | -37.3 | -0.1 | 182/184/190 |  |
| 27 | bass Thump | 2 | Too quiet, Muffled, Replace it | -43.4 | -0.9 | 179/280/None | 7 dB quieter than the other bass sounds; Short and quiet next to the other basses: may disappear in a mix |
| 28 | kit Soft | 4 | Thin | -40.2 | -0.6 |  | Very little above 6 kHz (1.5% of its energy), where hats and snare get their crispness: may sound muffled. Compare with a beat you love |
| 29 | kit Backbeat | 4 |  | -40.2 | -0.2 |  | Very little above 6 kHz (0.5% of its energy), where hats and snare get their crispness: may sound muffled. Compare with a beat you love; Toms, ride and bells are the same in every kit: only kick, snare and hats change |
| 30 | kit Brushes | 3 |  | -41.9 | -0.5 |  | Very little above 6 kHz (0.2% of its energy), where hats and snare get their crispness: may sound muffled. Compare with a beat you love; Toms, ride and bells are the same in every kit: only kick, snare and hats change |
| 31 | kit Lounge | 4 |  | -39.7 | -0.6 |  | Very little above 6 kHz (1.4% of its energy), where hats and snare get their crispness: may sound muffled. Compare with a beat you love; Toms, ride and bells are the same in every kit: only kick, snare and hats change |
| 32 | kit Bright | 4 |  | -39.1 | -0.4 |  | Very little above 6 kHz (1.0% of its energy), where hats and snare get their crispness: may sound muffled. Compare with a beat you love; Toms, ride and bells are the same in every kit: only kick, snare and hats change |
| 33 | kit Highlife |  |  “sounds the same as bright kit” | -40.5 | -0.7 |  | Very little above 6 kHz (1.5% of its energy), where hats and snare get their crispness: may sound muffled. Compare with a beat you love; Toms, ride and bells are the same in every kit: only kick, snare and hats change |
| 34 | kit Boom bap | 4 |  | -36.1 | -0.1 |  | Very little above 6 kHz (0.5% of its energy), where hats and snare get their crispness: may sound muffled. Compare with a beat you love; Toms, ride and bells are the same in every kit: only kick, snare and hats change |
| 35 | synth Square | 2 | Digital/fake, Too loud, Fix it | -35.0 | -0.2 | 3186/1893/955 |  |
| 36 | synth PWM | 2 | Digital/fake, Hollow/phasey, Replace it | -35.7 | -0.3 | 1616/1456/1242 |  |
| 37 | synth Whine | 4 |  | -36.8 | -0.3 | 888/896/None |  |
| 38 | synth Clav | 3 | Digital/fake, Thin, Hollow/phasey | -35.5 | -0.2 | 3158/1188/812 |  |
| 39 | synth DX EP | 2 | Too loud, Too bright, Hollow/phasey, Replace it | -32.6 | -0.2 | 9267/4960/1205 | Very bright attack (about 9 kHz at the strike): sparkly or harsh, depending on taste |
| 40 | synth Wurli | 3 | Digital/fake | -34.0 | -0.2 | 1267/1159/929 |  |
| 41 | synth Brass | 2 | Digital/fake, Hollow/phasey | -34.0 | -0.1 | 996/940/1284 |  |
| 42 | synth Reese | 4 | Hollow/phasey | -35.1 | -0.3 | 2387/None/None |  |
| 43 | synth Choir |  | Replace it | -32.2 | -0.1 | 1320/1294/None |  |

## Patterns
- 25 of 43 tagged Muffled and/or Too quiet: a palette-wide darkness (see brief 002).
- Kits barely differ in Groove mode (see brief 001).
- Top rated (4): lead Guitar, Rhodes, Slide; Felt piano; Koto; pad Rhodes; kits Soft, Backbeat, Lounge, Bright, Boom bap; Whine; Reese.
- Lowest / replace: Round bass (1); Horns pad, Synth bass, Sub bass, Choir (marked replace or unrated with complaints); PWM, DX EP, Thump (replace).
