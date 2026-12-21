# AMB-1

AMB-1 turns your M-VAVE FM-1 into a generative ambient machine, inspired by Brian Eno's
*Music for Airports*. Switch it on and it starts playing by itself. You'll hear breathing voices,
soft bells on tape loops of different lengths, a gliding bass and quiet Euclidean percussion, all
through a short echo, a long tape loop and a plate reverb. You don't perform it so much as tend
it: pick a piece and a scale, take notes out, put them back, and let it grow.

![A drawing of the FM-1 running AMB-1, each control labeled with what it does. The Controls section below says the same in words](img/fm1-panel.svg "The FM-1 (a drawing), running AMB-1, each control labeled")

---

## Contents

1. Install
2. Getting started
3. Controls
4. The screen
5. The garden
6. The pieces
7. The pages
8. MIDI
9. Saving
10. Troubleshooting
11. Parameters
12. Credits

---

## 1. Install

To try AMB-1 first, open the [AMB-1 emulator](https://charlesvestal.github.io/fm1-amb/emu/). It runs
the same code in your browser, with sound, and you can play it with a mouse, a touch screen or the
keyboard.

To install it, open the [web installer](https://charlesvestal.github.io/fm1-amb/install/) in Chrome
or Edge. Connect the FM-1 with a USB data cable and press Install. Don't unplug it while it's
writing. When it's done, the FM-1 restarts into AMB-1.

To go back to M-VAVE's firmware, use "Back to the stock firmware" at the bottom of the same page.
Download the FM-1 V15 file from the link there, choose it and press the button. M-VAVE's own
updater, M-UPGRADE, works too.

> Installing other firmware is at your own risk. If the FM-1 ever won't start, see
> [Recovering an FM-1 that won't start](#recovering-an-fm-1-that-won-t-start).

<details><summary>Install from the command line</summary>

Download the firmware file (for example `amb-1.0.fwsc`) from the
[releases page](https://github.com/charlesvestal/fm1-amb/releases), get the AMB-1 source from GitHub
(`git clone --recursive https://github.com/charlesvestal/fm1-amb`), install Python 3 with
`pip3 install mido python-rtmidi`, and run:

```
python3 base/tools/fm1_install.py amb-1.0.fwsc
```

</details>

---

## 2. Getting started

AMB-1 starts playing as soon as you switch it on. Try this:

1. **Listen.** The first piece, Garden, is playing in D Dorian, with the pad, bells, bass and a
   soft pulse. Turn MASTER to set the volume.
2. **Try another piece.** Turn PRESETS. Each of the eight pieces has its own key, tempo, sounds
   and amount of movement.
3. **Change the scale.** Press a key whose note is lit to take that note out of the scale, so
   nothing plays it. Press it again to bring it back. Press a key that isn't lit to add its note.
4. **Move on.** Press EDIT, and the pad moves to the next chord at the start of the next bar.
5. **Freeze.** Press REC to hold the chord and let the reverb ring on forever, while the bells and
   pulse go on above it. Press REC again to let it go.
6. **Shape a layer.** Each layer has its own button: ENV for the pad, ARP for the bells, LFO for
   the bass and SEQ for the pulse. FX opens the space, HOME the garden as a whole, and GLO the
   setup. Turn KNOB 1–4 to set the four values at the bottom of the screen. KNOB 1 is always the
   layer's level. Turn SELECT to step through the pages.
7. **Rest.** Press PLAY, and the garden stops growing while its sounds slowly fade out. Press PLAY
   again and it grows back.

Each piece keeps what you change. AMB-1 saves by itself while it rests, or you can press SAVE.

To find out what a button does, hold it for a second to see a card. Let go and nothing happens.

---

## 3. Controls

The drawing at the top shows every control. Here they are in more detail.

| Control | What it does |
|---|---|
| Keys | The keys are the scale, and they light up for the notes in it. Press a key to add its note or take it out. Every octave of a note is the same key. The root always stays, and the scale keeps at least three notes. |
| PLAY | Grows or rests the garden. AMB-1 starts growing by itself when you switch it on. When it rests, the sounds slowly fade out and the reverb rings away. PLAY is lit green while it grows. |
| REC | Freezes the chord. The reverb rings on forever, while the bells and pulse go on dry above it. Press REC again to thaw. It's lit while frozen. |
| REC + EDIT, held | (0.10.11) Every lane cleared: a new groove |
| SAVE held + a key F3 .. F4 | (0.10.12) Saves the groove in that slot (1 .. 8): its notes, lengths, sounds, knobs, LFOs, octaves and tempo. While SAVE is held the slot keys light: saved bright, empty dim, this groove's blinking. Saving over another groove asks for a second press. The sound stops for a moment while it writes |
| HOME held + a key F3 .. F4 | (0.10.12) Loads that slot (stopped: PLAY starts it). Over a groove with notes it asks for a second press. A tap of HOME, as before: the lanes or the Drums' key map |
| EDIT | Moves to the next chord at the start of the next bar, or right away while resting. |
| HOME | Opens the Garden page, for the whole garden. |
| ENV · ARP · LFO · SEQ | Open the layers' pages: Pad, Bells, Bass and Pulse. |
| FX | Opens the Space page. The lit button shows which page you're on. |
| GLO | (0.10) Twice: the modes: F StoryBox, G Groove, A Controller (below). Once does nothing. |
| SELECT | Turns to the previous or next page. To change the tempo from any page, hold HOME and turn SELECT. |
| ALGORITHM | Picks the mode: Ionian, Dorian, Phrygian, Lydian, Mixolydian, Aeolian, or pentatonic major or minor. It loads the mode's scale. Once you change the scale with the keys, it's Custom. |
| PRESETS | The next or previous act of the story, on the next phrase (StoryBox 0.6.1). |
| KNOB 1–4 | Set the four values on the screen. A few clicks always move one step at a time, and a quick turn speeds up, so half a turn sweeps the whole range. |
| OCT− / OCT+ | (StoryBox 0.8) Answer, from any page, a step at a time: Off, Short answer, Long answer, Sparse improv, Full improv. Both together: Off. |
| MASTER | Sets the volume. |
| SAVE | Saves all eight pieces. Hold it for 1.5 s to put the piece back to its recipe. |

To find out what a button does, hold it for a second (any button but PLAY), and a card explains it.
A key, a knob or another button puts the card away, and letting go does nothing else.

![SAVE's card over the Pad page: SAVES ALL EIGHT PIECES. KEEP HOLDING: THE PIECE BACK TO ITS RECIPE](img/screen-help.png "SAVE's card")

---

### StoryBox 0.8: the controls at a glance

| Control | What it does |
|---|---|
| PRESETS | The act (on the next phrase). |
| REC | Freeze. (0.8.3) Twice: the keys switch between LEAD and ACTS, the page staying. |
| An act key (F3 G3 A3 B3) | A tap: on the next phrase. Twice (0.8.2), or held: now, over Fade. |
| ALGORITHM | Energy. It starts at 50 at power-on. |
| SELECT | The pages. HOME held + SELECT: Fade, a step a click: 1, 2, 3, 4, 5 s ... 2 min (5 s at first; 0.8.14). |
| SEL | (0.8.7) The Acts page. Effects: by SELECT. |
| OCT− / OCT+ | Answer in five steps; both together: off. |
| A one-shot key (C#5, D#5, F#5) | (0.8.1) A tap plays it from the start of the loop (the act's chords from the top); a double tap starts it now, from where the loop is, so you can play just its second half; (0.8.2) a double tap while it plays stops it. A hold opens the One-shots page. |

The four knobs, page by page:

| Page | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| Story | Tempo | Structure | Tension | Wander |
| Acts | Evolve | Freedom | Drift | Motion |
| Pad | Level | Swell | Sound | Bright |
| Melody | Level | Density | Sound | Octave |
| Bass | Level | Fifth | Sound | Glide |
| Drums | Level | Density | Style | Swing |
| Lead | Level | Glide | Sound | Octave |
| Setup | Root | Tempo | Sleep | Fade |
| System | Tune | Lights | MIDI out | (free) |
| One-shots | Level | Space | Echo | Tone |
| Filter (ENV) | Depth | Res | Time | (free) |
| Shuffle (LFO) | Amount | Size | Vary | Reverse |
| Throw / Cloud (ARP) | Type | Amount | Tone | Time |
| Glitch (SEQ) | Amount | Size | Vary | Pitch |

The punch-ins (0.8.14; hold the button, or double-tap to latch):

- **Filter** (0.10.14, Harmony's place): a DJ's. Held, the whole sound sweeps down through a low-pass over Time
  (0.12 .. 3.8 s; half a second at first), as deep as Depth (to 60 Hz), whistling more by Res as it closes; let go, it
  opens back up in a quarter second (0.10.15: deeper, quicker, more ring).
- **Shuffle** (0.10.14, its own button, Tape Stop's place): see Glitch. (0.10.15) Its own settings: Amount, Size, Vary,
  and Reverse: how often a slice plays backwards or at half speed.
- **Tape Stop** (0.10.14) is PLAY's now, in StoryBox and Groove: stopping, the whole sound slows to a stop like a tape;
  starting, it winds back up. PLAY again while it's winding down: back up.
- **Throw**: the sound thrown into the reverb and echo, rising over Time (a beat to four bars); let go, it comes back
  in a beat. **Cloud**: the moment just gone held as slow, overlapping grains (Time: their length). Tone, for both:
  left of the middle darker (a low-pass), right of it thinner (a high-pass). Amount: how much.
- **Glitch**: from the next sixteenth, slices (Size: 1/32, 1/16, 1/8) cut now and then: rolled, backwards, gated,
  crushed, or skipping like a CD. **Shuffle** (LFO): slices swapped for one of the last few, now and then at half speed or
  backwards. Amount: how many; Vary: another pattern (each repeats every two bars, so it grooves). (0.10.15) Glitch's
  Pitch: how often a slice jumps an octave up, a fifth up, a fourth down or an octave down.

The Acts page (0.8.1, the Feel page's place, just after Story; One-shots just after it) shows the chord now, the
act's loop of chords a bar to a cell with the bar now lit, and the four act keys (F G A B) big, the one playing lit and
the one coming outlined.

Wander as a story starts (0.8.3): Fast and Slow, Inside and Fly at Perform (the acts wait for you); Pre-show roaming at its
longest (about 45 s an act, any act next; 0.8.6); Intermission in order, as long as it goes (about four minutes an act); Post Show about three minutes an act, in order.

On the instrument pages knob 3 is always the sound, shown as a row of boxes; the others are dials. The One-shots
page's knobs set all of the story's one-shots together, and the story keeps them.

- **Evolve**: how restless the band is: low, everyone plays steadily; high, parts take turns resting.
- **Freedom**: how closely it keeps to the act's chords: 0 exactly as written, 100 its own from the scale.
- **Drift**: how long a chord lasts when it picks its own.
- **Motion**: how much the sound itself moves: swells, notes swinging side to side, a slight wobble, the echo wandering.
- **Energy**: the overall dial: 50 the act as written; lower calmer, sparser, darker; higher fuller, busier, brighter.

## 4. The screen

![The screen on the Garden page: Garden, D Dorian, tempo 72; the ring with the chord Dm7 in the middle, the four level bars on the left, the pulse rings on the right; TEMPO 72, EVOLVE 35, MOTION 50, DRIFT 39s](img/screen-garden.png "The Garden page (HOME)")
![The screen on the Pad page of the piece Voices: F Aeolian, tempo 56, the chord Fm7; LEVEL 85, SWELL 70, BRIGHT 67, COLOUR Voices](img/screen-voices.png "Voices, a piece with only the sung pad and a bass")

- The top line shows the piece, its root and its mode. On the right are a slow beat light (a play
  triangle while resting), the tempo (EXT when it follows MIDI clock), a dot when there are unsaved
  changes, and the battery. Messages such as "ADDED F#" and "NEXT CHORD" show here for a moment.
- The battery shows three bars when it's full, and fewer as it runs down. At one bar or none it
  turns red, and it's time to charge. When it's plugged into a computer, it shows a lightning bolt
  instead. While it charges from a wall charger, the bars read high.
- At the top right of the garden, a thin bar fills up on the way to the next chord. While frozen,
  it says "held".
- The ring shows the twelve notes, with C at the top. Notes in the scale are green, the chord's
  notes a deeper green, and the root has an ink ring around it. The chord's name is in the middle.
- Around the ring are the four bell loops, 13, 17, 23 and 29 beats long, from the inside out. Each
  dot is a beat, and the blue ones hold a note. A playhead goes round each loop and glows when it
  rings a bell.
- On the left are the four layers' levels as they sound: pad (green), bells (blue), bass (olive)
  and pulse (dark).
- On the right are the three pulse rings: the thump (16 steps), the closed hat (12) and the open
  hat (7). The hits fade while the pulse sits a few bars out.
- At the bottom are the page's name and seven dots, one for each page, then its four values, one
  for each knob. Each value has a dial (or, for a switch, its positions). The one you're turning
  lights up.

![The Space page with ECHO TIME lit as it turns, set to 2 bars; ECHO 45, REVERB 65, SIZE 80](img/screen-turning.png "Turning Echo time on the Space page")

---

## 5. The garden

AMB-1 grows four layers from one scale and one chord.

- The **pad** is four breathing voices. Each one swells in, hangs and fades on its own cycle. The
  cycles have different lengths, around 11 to 19 seconds at first, like the tape loops of "2/1".
  Each voice takes its note of the chord as it starts, so the chord forms and dissolves instead of
  sitting still. The pad can be a filtered Rhodes that blooms brighter as it swells, or sung voices.
  Every so often (set by **Drift**), the chord moves to another one in the scale. Voices on notes
  the new chord shares hold to the end of their breath. The others fade out and breathe in again on
  their new notes.
- The **bells** are FM bells, struck softly like a piano slowed to half speed. Four tape loops play
  them, 13, 17, 23 and 29 beats long. Each loop holds a few notes, so the loops slide against each
  other and the melody never quite repeats. Each loop has its own shade of bell, and now and then a
  note rings with its octave.
- The **bass** plays the chord's root, low, soft and gliding, and sometimes leans on the fifth.
- The **pulse** is a soft thump tuned to the chord's root, a closed hi-hat and an open one. Each
  plays its own Euclidean pattern, over 16, 12 and 7 sixteenths, so they make polyrhythms. The
  patterns slowly turn, and gain or lose a hit.

Then comes the space, after Eno's chain for *Discreet Music*: a short tape echo, a long tape loop
and a plate reverb. The tape loop is up to 5.6 seconds long and has two heads, and each repeat
comes back darker and thinner. The space is most of what you hear. The echo is stereo, and it
changes as it goes. With **Motion** up, its two heads wander across the stereo field and the
repeats fall in changing patterns. Now and then the second head slides to another part of the
loop, bending the repeats a little as it goes.

Two things move over it all:

- A slow tide takes a few minutes to swing between sparse and full. Sparse means fewer bells, a
  darker pad, a quieter pulse and more reverb. **Motion** sets how far it swings, and how far the
  smaller things wander: pitch, pan, the vowel and the echo's heads.
- With **Evolve** up, the layers take rests. The pulse sits out two to four bars, the bass skips
  a chord, or a bell loop goes quiet for one time round.

---

## 6. The pieces

Turn PRESETS to choose one of eight pieces. Each piece is a recipe for the whole garden: the
layers, the sounds, the tempo, key and mode, how busy it is and how far it moves. Each one
remembers how you left it. To put the piece you're on back to its recipe, hold SAVE for 1.5 s.
Tune, MIDI out and Lights are shared by all the pieces.

| Piece | What it is |
|---|---|
| **Garden** | D Dorian, 72: everything, gently. Rhodes. |
| **Departures** | C# Ionian, 60: soft, slowed-piano bells an octave down over a quiet Rhodes, as "1/1". |
| **Voices** | F Aeolian, 56: only the sung voices on unequal loops and a low bass, as "2/1". |
| **Afternoon** | G Lydian, 84: a bright Rhodes, busier bells, a light pulse. |
| **Night Bus** | A Aeolian, 96: the pulse forward, metallic bells, short echoes. |
| **Shoreline** | E pentatonic major, 64: dark, round bells lost in long echoes, as "2/2". |
| **Glass** | Eb pentatonic minor, 76: clangy bells an octave up, dense. |
| **Tides** | Bb Mixolydian, 70: sung voices, the most changeable (Evolve and Motion high). |

---

## 7. The pages

Each layer has its own page and its own button, with four values on KNOB 1–4. KNOB 1 is always
the layer's level. Turn SELECT to step through the pages in this order.

### HOME: Garden

![The Garden page: TEMPO 72, EVOLVE 35, MOTION 50, DRIFT 39s](img/screen-garden.png "The Garden page")

- **Tempo** goes from 30 to 120. You can also hold HOME and turn SELECT from any page.
- **Evolve** sets how restless the garden is. At 0, the loops repeat exactly. Turn it up, and now
  and then a bell note changes or moves as its loop comes round, the pulse patterns turn and gain
  or lose a hit, and the layers take rests.
- **Motion** sets how far the tide swings, and how much the pitch, pan, vowel and echo wander. At
  0, the echo stays put, with one head left and one right.
- **Drift** sets how long a chord lasts before the pad moves on, from 20 seconds to 5 minutes,
  each time a little more or less. Press EDIT to move on now.

### ENV: Pad

![The Pad page: LEVEL 60, SWELL 60, BRIGHT 40, COLOUR Rhodes](img/screen-pad.png "The Pad page")

- **Level** sets the pad's volume.
- **Swell** sets how long the voices breathe, from a few seconds to about half a minute.
- **Bright** opens the pad's filter and brightens the Rhodes. With Voices, it also moves the vowel
  from "oo" to "eh".
- **Colour** picks Rhodes or Voices. Each piece keeps its own.

### ARP: Bells

![The Bells page: LEVEL 65, DENSITY 40, TONE 50, OCTAVE 0](img/screen-bells.png "The Bells page")

- **Level** sets the bells' volume.
- **Density** sets how many notes each loop holds, from none at 0 to five at the top. You'll hear
  the change as each loop comes round.
- **Tone** goes from round and softly struck to a long metallic clang.
- **Octave** moves the bells up to two octaves down or up. OCT− and OCT+ do the same.

### LFO: Bass

![The Bass page: LEVEL 45, OCTAVE 0, GLIDE 20, FIFTH 35](img/screen-bass.png "The Bass page")

- **Level** sets the bass's volume.
- **Octave** puts the bass one octave down, at home, or one octave up.
- **Glide** sets how slowly the bass slides to its next note, from a quick step to over a second.
- **Fifth** sets how often the bass leans on the fifth, halfway through a chord.

### SEQ: Pulse

![The Pulse page: LEVEL 40, HITS 35, SWING 50%, HATS 50](img/screen-pulse.png "The Pulse page")

- **Level** sets the pulse's volume.
- **Hits** sets how many beats the three rings play. At 0, there's no pulse.
- **Swing** pushes the off sixteenths later, from straight (50%) to a heavy lilt (75%).
- **Hats** goes from dark and long to bright and crisp.

### FX: Space

![The Space page: ECHO 45, ECHO TIME 1 bar, REVERB 65, SIZE 80](img/screen-space.png "The Space page")

- **Echo** sets how much goes to the echoes.
- **Echo time** sets the tape loop's length: a dotted quarter, a half, a dotted half, or 1, 2 or 4
  bars. At slow tempos, it's shortened to fit the loop's 5.6 seconds. The second head repeats at
  three quarters of that. With Motion up, it moves between two thirds, five eighths, a half and
  three eighths.
- **Reverb** sets how much goes to the plate.
- **Size** sets how long the plate rings, from a room to a long hall, and how many times the echo
  comes back.

### GLO: Setup

![The Setup page: ROOT D, TUNE 0, MIDI OUT On, LIGHTS On](img/screen-setup.png "The Setup page")

- **Root** sets the key's root note, and the scale moves with it.
- **Tune** fine-tunes AMB-1 by up to 50 cents either way.
- **MIDI out** turns MIDI out on or off.
- **Lights** has three settings. With On, the keys light the scale, and the unlit buttons glow
  dimly so you can find them on the black FM-1. With Keys, only the keys light. Off turns the
  lights off.

The top right of this page shows how much of the FM-1's time the sound takes (CPU).

---

### Bluetooth (StoryBox 0.6)

The page after System (turn SELECT past System). StoryBox sends its sound to Bluetooth headphones and speakers.

- **Speaker** picks one from the list: the speakers it knows (the last one first), then the ones it finds around while
  the page is up. Put a new speaker in pairing mode first.
- **SAVE** on this page connects the speaker picked, or lets it go. **Hold SAVE** to forget it.
- **Sound to** sends the sound to the speaker or back to the FM-1's own output, keeping the connection.
- **Bluetooth** turns the radio on or off (kept when you save).

While it plays on a speaker, the FM-1's own output is quiet, and
the sound arrives 150-300 ms late (the speaker's own buffer): fine for listening, not for playing in time with it.

### Answer (StoryBox 0.6)

On the System page, **Answer** turns on call and response. Play a phrase on the lead (EDIT), stop for a beat, and
StoryBox answers it on the next beat: your rhythm, its notes moved along the scale, ending on a note of the chord.
Low settings stay close to what you played; higher ones move further (the shape turned over, moved up or down, an
octave). Play again while it answers and it stops to listen. Its notes show in blue on the Lead page.

## 8. MIDI

MIDI comes in over USB and the TRS jack, and goes out over USB.

- A note on channel 1 adds its note to the scale or takes it out, like a key.
- When MIDI clock comes in, AMB-1 follows its beat, and start and stop start and stop the garden.
  The screen shows EXT for the tempo.
- MIDI out is on by default. The pad plays on channel 1, the bells on 2, the bass on 3 and the
  pulse on 10. When AMB-1 runs on its own tempo, it also sends clock, start and stop. Turning MIDI
  out off sends all notes off.

### Controller mode (0.9): play Loopy Pro (or anything) from the FM-1

Tap **GLO twice**, then **A** (0.10: GLO twice opens the modes), to enter it; GLO twice again to leave (F: StoryBox). While it is on, StoryBox rests and makes no
sound at all (speaker, headphones, USB and Bluetooth audio silent), and everything on the panel
sends MIDI, over USB and over Bluetooth MIDI at once, to whatever listens:

| Control | Sends |
| --- | --- |
| The 27 keys | Notes, F3 .. G5 (velocity 100) |
| OCT- / OCT+ | The keys an octave down / up (-4 .. +3) |
| SELECT | The channel, 1 .. 16 (kept) |
| KNOB 1-4 | CC 20, 21, 22, 23 (0 .. 127) |
| PRESETS | CC 24 |
| ALGORITHM | CC 25 |
| The other buttons | CC 102 + the button, 127 held, 0 let go: FX 102, SEL 103, ENV 104, LFO 105, EDIT 106, HOME 108, SAVE 109, ARP 110, SEQ 111, PLAY 112, REC 113 |
| GLO twice | Back to StoryBox, playing again if it was |

The screen shows the channel and octave, USB and BT MIDI lit green while something listens there,
PRESETS' and ALGORITHM's values, the keys held, and the last message sent.

- In Loopy Pro: use MIDI learn on any control and turn a knob or press a button.
- Bluetooth MIDI: connect the FM-1 in Loopy Pro (Settings, MIDI, Bluetooth MIDI devices). BT MIDI
  ON on the screen means Loopy is listening; BT LINKED means connected but not yet listening.
- StoryBox's clock stops while it rests: in Controller mode, Loopy keeps its own tempo.

### Groove mode (0.10): live loops

GLO twice opens the modes; **G** is Groove. It stands on its own (0.10.5): its own tempo (90 at first, or set by
your first loop), its own sounds and space, nothing from the story, and it starts from silence. Nothing in it moves
by itself. Groove keeps its sounds and tempo for the next visit while the FM-1 is on; going back to StoryBox brings
the story back exactly as it was. Five lanes, each its own loop and length, all on one clock: Pad, Keys, Bass,
Drums, and Lead (0.10.11: the story's lead instruments (0.10.14: Flute, Guitar, Rhodes, Violin, Slide) or a synth, over the groove: played live, or recorded with REC like the rest).

| Control | In Groove |
| --- | --- |
| SELECT | (0.10.14) Picks the lane; the keys play it |
| The keys (Pad, Keys, Bass) | Notes, F3 up, in the lane's octave (0.10.3). Pad (0.10.5): exactly the notes you play, up to four at once (a fifth takes the oldest), held as long as you hold them: play your own chords, or build them up over overdubs; Rhodes, Voices, Strings or Organ. Sound (0.10.15: each lane its own list, nothing twice: Pad Rhodes, Voices, Strings, Organ, Choir, Brass, PWM; Keys Bells, Kalimba, Marimba, Vibes, Glass, Felt piano, Koto, Clav, DX EP, Wurli; Bass Round, Upright, Synth, Sub, Thump, Reese, Square; Lead Flute, Guitar, Violin, Slide, Whine, and (0.10.19) Clav, DX EP, Wurli, Brass), the synths (0.10.11): Square, PWM (a square whose width breathes), Whine (West Coast's high sliding lead: one note at a time, gliding to each next note while the last still sounds, its vibrato swelling in), Clav (funky, plucked), DX EP (the 80s FM electric piano), Wurli (reedy, barking when played, its tremolo), Brass (two saws, the filter barking open, a scoop into the note; 0.10.19: one saw in a chord of more than three, lighter on the processor), Reese (two saws beating slowly: one voice, sliding), Choir (an "ah": Cutoff moves the vowel from "oo" to "ah"); the fourth knob is then Cutoff. |
| OCT- / OCT+ | The picked lane an octave down or up (0.10.3; at first Keys up one, Bass down one) |
| The keys (Drums) | White keys: kick, snare, hat, open hat, shaker, ride, three toms, two bells, then kick, snare, hat, open hat, ride again; each black key: the white one to its left, softer |
| REC | Arms the lane (0.10.1): recording starts with the first note you play, from its nearest beat. Again: the loop closes on the nearest beat (or by itself at a Length set; REC while armed: disarmed). On a playing loop: an overdub; again: stop. Held (0.8 s): clears the lane |
| EDIT | Undoes the last pass; held: redo |
| PLAY | Starts or stops everything (the loops from their tops) |
| FX | (0.10.6) Flips the four knobs: the lane's sound, (0.10.15) its effects, (0.10.14) the whole groove's: (0.10.17) Pump (everything but the drums, their echo and reverb too, ducking under the kick and breathing back), Filter (0.10.18: a DJ's on the whole groove: left a low-pass, right a high-pass, the middle off), Reverb, Echo |
| KNOB 1-4, effects | (0.10.15) The lane's own: Echo and Space (how much it goes into the echo and the reverb: the middle as at first, 0 dry, up from the middle the lane itself sent on top, even the dry bass; 0.10.19: the lane's Echo is heard whatever the Groove page's Echo), Grit (driven, then at the top crunchier), Wobble (its own movement on the beat: Pad its filter over a bar, Keys a chop in eighths, Bass its filter in quarters, Drums their filter in half notes, Lead a tremolo in sixteenths) |
| PRESETS | (0.10.18) Quantize: Off, Light, Tight (0.10.19: the picked lane's own; saved with the groove) |
| ALGORITHM | (0.10.17) Tempo (again) |
| (the header) | (0.10.6) A small number at the top right: how hard the FM-1 is working (red past 85%) |
| KNOB 1-4 | The picked lane's (0.10.3): Level, Length (Auto, or 1 .. 64 beats: longer repeats the loop, shorter plays its start), Sound, and a fourth: Pad Bright, Keys Tone, Bass Glide, Drums Swing (Drums' Sound is its Kit: Soft, Live, Jazz, Dance, Dusty, 0.10.22) |
| FX's third page | (0.10.14) Tempo, Quantize (Off, Light: halfway to the sixteenth, at first; Tight; with a Length set, a step tighter), Reverb, Echo: the whole groove's |
| SEL held | The keys are StoryBox's mutes: F#4 Pad, G#4 Keys, A#4 Bass, C#5 Drums, D#5 Lead (0.10.11). Out and in land on the next bar. The mute keys light: a lane heard bright, out dim, waiting for the bar blinking (the keys otherwise lit softly in Groove) |
| HOME | (0.10.17: the lanes, every one drawn alike; no key map). Notes are drawn high or low by pitch, long by how long they're held |
| ENV LFO ARP SEQ | The punch-ins, as ever, over the groove |
| GLO twice | The modes (F: back to StoryBox) |

**The first loop sets the tempo (0.10.2).** With nothing else looping, REC arms, and the first loop is played in
your own time: no click to follow (the circle goes dark). Tap REC on the one, where the loop comes round again. It
is taken to be 4, 8, 16 or 32 beats (or the Length set), whichever makes a tempo nearest the story's; the tempo is
set from it (the bar says, say, LOOP 8 BEATS, 92 BPM), your notes go on its grid, and everything after locks to it.
(Tempo now goes up to 160.)

A small circle at the top right, beside the battery, blinks on each beat (yellow on the bar's first): the metronome
(0.10.1). REC acts the moment it is pressed (0.10.1); held 0.8 s it clears.

The loops stay while the FM-1 is on, through trips to StoryBox and back; saving them comes in a later build.

### Synth mode (0.10.26): play it live

GLO twice opens the modes; **B** is Synth. The FM-1 becomes one playable synth: no story, no loops, just the keys.
Fourteen sounds in three families: **Leads** (one note, gliding: Whine, Saw, Square, Reese, Slide, Flute), **Keys**
(chords, struck: DX EP, Wurli, Clav, Rhodes) and **Swells** (chords, held: Brass, Choir, PWM, Strings).

| Control | In Synth |
| --- | --- |
| The keys | Play the sound, F3 up. With a Scale set (Setup), the scale's keys light |
| HOME (tap) | Tone: Cutoff, Shape, Res, Filter env |
| ENV | Envelope: Attack, Decay, Sustain, Release (drawn as its shape) |
| LFO | Wobble: Speed (Free, or 4 bars to 1/16T, on the tempo), Depth, Target (Pitch, Filter, Volume, Pan), Wave |
| ARP | Arp: Pattern (Off, Up, Down, Up-down, Random), Speed (1/4 to 1/32), Octaves, Length. Held notes play in turn |
| FX | Effects: Drive, Echo, Echo time (on the tempo), Reverb |
| GLO | Setup: Scale, Key, MIDI ch (All or 1-16), **Tempo** (30-160) |
| EDIT | Surprise: a new take on the sound (again: undo). On Setup: **tap the tempo** |
| SEL, SELECT, PRESETS | SEL shows the sound list; turning SELECT (or PRESETS) picks the sound, from any page |
| ALGORITHM | Cutoff, from any page |
| OCT- / OCT+ | Octave down or up |
| SEQ | (0.10.27) Punch-in. A tap opens its page: knob 1 picks the effect (Throw, Cloud, Filter, Glitch, Shuffle), knobs 2-4 shape it. On that page, a tap of SEQ turns it on and leaves it on; another tap turns it off. Held, from any page: on while you hold it |
| REC | Hold: notes keep sounding after you let go (again: off) |
| PLAY | Tape stop (again: back) |
| HOME held | The card: what every button does. HOME held + a key F3-F4 (white keys): load slot 1-8 |
| SAVE + a key | Save everything to slot 1-8 (F3-F4, white keys) (kept when the FM-1 is off) |
| GLO twice | The modes (F: back to StoryBox, exactly as it was) |

**Tempo and the EP-133.** The arp, the Wobble and the echo follow the tempo. Set it on Setup (knob 4), or tap it with
EDIT there. When MIDI clock comes in (the EP-133's MIDI OUT to the FM-1's MIDI IN), the header shows **EXT** and the
tempo follows the clock; a start from the EP puts the arp back on the one. A stop from the EP is let be: the keys go
on sounding. When the clock goes away, the Tempo knob's own tempo comes back.

Notes on the chosen MIDI channel play the synth too. The FM-1's keys have no velocity, so every note is the same
strength. Tone and Envelope are remembered per sound while the FM-1 is on; Wobble, Arp, Effects and Setup are shared.
Slide, Flute and Rhodes are the story's own instruments: Shape, Res, Filter env and the Envelope don't change them
(their knobs show "-").

### Argo 3 (0.9.2): hip-hop sounds, and three stories rebuilt round them

Three new sounds, each a new choice on a knob you have:
- **Thump** (Bass page, Sound): an 808's bass. Each kick strikes it, knocking in from above the note, then it booms
  an octave down and fades until the next.
- **Boom bap** (Drums page, Kit 6): a big hard kick, a fat cracking snare with a clap under it, dusty hats, the boom-bap
  pattern laid well back, through a grittier sampler (22 kHz, 12 bits) with a soft record crackle.
- **Horns** (Pad page, Sound): a small horn section (two trumpets and a sax on the chord, a trombone on its root)
  playing two-bar riffs instead of a held pad: pushes on the swung off-beats, short ghosts, notes held across the beat,
  some falling away at the end. A new riff every two bars, busier with Energy; Swell sets how long the notes ring.
  The pad goes on under them, softer, in the colour it had; the horns ease in (a sparse riff first).

The stories (your saved changes to these three are set back to their new recipes):
- **Rooftop**: Boom bap and Thump all through; Dusk and Rain the Rhodes, Cypher and Late Night the horns over it.
- **Intermission**: Lights Up and Lobby a Rhodes on the Backbeat (Lobby with Thump); Snack Bar and Last Call the horns
  on Boom bap (Last Call's held longer).
- **Palm Wine**: Gathering and Dance a highlife band's horns in the organ's place.

### Screen reader

AMB-1 can tell a screen reader what its screen shows. Connect the FM-1 by USB, open
[FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/) in Chrome or Edge, and click
Connect. It reads out the page you're on and its knobs, a knob's value as you turn it, the piece
and its key, the notes you add or take out, help cards, every message, and the chord each time
the garden moves on. It says them in words, such as "E flat pentatonic minor" rather than
"Eb Pent min".

The page can speak with its own voice, or pass everything to your own screen reader (VoiceOver,
NVDA, JAWS or TalkBack). Press W to hear the whole screen again: the page, the piece, the battery,
the chord and the scale. The FM-1 stays quiet until the page connects, so a DAW on the same cable
never sees it.

---

## 9. Saving

AMB-1 keeps all eight pieces in the FM-1's memory, each as you left it: the knobs, the scale,
the tempo, the pad's sound and the bells' octave, plus Tune, MIDI out and Lights.

- AMB-1 saves by itself a few seconds after a change, but only while it rests. Writing to the
  memory interrupts the sound for a moment, so it never saves while the garden grows. A dot at the
  top of the screen means there are unsaved changes.
- Press SAVE to save now, whether it's playing or not.
- Hold SAVE for 1.5 s to put the piece back to its recipe. That isn't saved until the next save,
  so if you switch off before then, your version comes back.

---

## 10. Troubleshooting

To put the FM-1 in update mode, hold REC while you switch it on. If you installed m-bootloader
with the web installer, the installer can reach the FM-1 from there, and holding PLAY instead
opens m-bootloader's recovery menu. Without m-bootloader, REC starts the chip's own update mode,
which only the rescue below can reach.

(0.10.21) StoryBox uses the FM-1's second core: the Lead (yours, the stories' themes, and Groove's Lead lane) is
rendered there while the first core does the rest. The System page says "2 cores" after the version when it's on. A few
FM-1s have a second core that misreads now and then; if it does, StoryBox quietly goes back to one core until you switch
off (no restart, no lost sound), and the System page shows the version alone.

If a button or knob does the wrong thing, calibrate the panel. Hold OCT− and OCT+ while you switch
the FM-1 on, and the screen asks you to press each button and turn each knob in turn.

If AMB-1 crashes, it shows a red CRASH screen and restarts by itself a few seconds later. The next
start shows RESTARTED AFTER A CRASH and an address (PC ...) for a moment. If you report the
problem, include that address and what you were doing.

If AMB-1 crashes twice in a row while starting, it starts in SAFE MODE instead. There's no sound,
but USB works, so the web installer can reach it. Reinstall AMB-1, or put the stock firmware back
from the same page. Press PLAY to try starting AMB-1 normally again. If even safe mode fails twice,
the FM-1 drops into the chip's own update mode, and only the rescue below can reach it.

### Recovering an FM-1 that won't start

An FM-1 in the chip's own update mode shows a blank screen, and neither the web installer nor
M-VAVE's updater can see it. A script can put M-VAVE's firmware back, on a Mac, with the USB cable
you already have.

Open Terminal, paste this line and press Return:

```
bash -c "$(curl -fsSL https://raw.githubusercontent.com/hugelton/felucca-bsp/main/tools/fm1_rescue.sh)"
```

1. If a window asks to install the command line developer tools, click Install. When it has
   finished, paste the line again.
2. If it asks for a password, type your Mac password (nothing shows as you type) and press Return.
3. When it says it's waiting, plug the FM-1 in and switch it on. If it starts normally instead,
   switch it off, then hold REC while you switch it back on. The script catches it, checks the chip,
   saves a backup of the FM-1's memory in the `fm1-rescue` folder in your home folder, and asks
   before it writes anything.
4. Type **yes** and press Return. Don't unplug anything until it says it's restarting the FM-1.
   The FM-1 then starts into its original firmware, and you can install AMB-1 again from there.

The script downloads M-VAVE's FM-1 firmware (V16 and V15) and JieLi's flash loader, and checks them
against known fingerprints. It writes only the firmware area of the memory, never the bootloader or
the FM-1's own settings, and checks everything it writes. Running it again is always safe. If it
fails, copy everything in the Terminal window and
[open an issue](https://github.com/charlesvestal/fm1-amb/issues). If the FM-1 never shows up at all,
Felucca's [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter) (a small RP2040 board
wired to the USB lines) can still reach it.

---

## 11. Parameters

The defaults are Garden's; each piece has its own.

| Page | Value | Range | Garden |
|---|---|---|---|
| Garden | Tempo | 30–120 | 72 |
| Garden | Evolve | 0–100 | 35 |
| Garden | Motion | 0–100 | 50 |
| Garden | Drift | 20 s – 5:00 | 25 (about 40 s) |
| Pad | Level | 0–100 | 60 |
| Pad | Swell | 0–100 | 60 |
| Pad | Bright | 0–100 | 40 |
| Pad | Colour | Rhodes, Voices | Rhodes |
| Bells | Level | 0–100 | 65 |
| Bells | Density | 0–100 (0 to 5 notes a loop) | 40 |
| Bells | Tone | 0–100 | 50 |
| Bells | Octave | −2 – +2 | 0 |
| Bass | Level | 0–100 | 45 |
| Bass | Octave | −1 – +1 | 0 |
| Bass | Glide | 0–100 (20 ms – 1.2 s) | 20 |
| Bass | Fifth | 0–100 | 35 |
| Pulse | Level | 0–100 | 40 |
| Pulse | Hits | 0–100 | 35 |
| Pulse | Swing | 50%–75% | 50% |
| Pulse | Hats | 0–100 | 50 |
| Space | Echo | 0–100 | 45 |
| Space | Echo time | 1/4., 1/2, 1/2., 1 bar, 2 bars, 4 bars | 1 bar |
| Space | Reverb | 0–100 | 65 |
| Space | Size | 0–100 | 80 |
| Setup | Root | C – B | D |
| Setup | Tune | −50 – +50 cents | 0 |
| Setup | MIDI out | Off, On | On |
| Setup | Lights | Off, On, Keys | On |
| ALGORITHM | Mode | 8 modes, or Custom | Dorian |

---

## 12. Credits

AMB-1 is free software under the Mozilla Public License 2.0. If you share a changed version,
share the source of the files you changed too.

- The idea comes from Brian Eno's generative music: *Music for Airports*' tape loops of unequal
  length, and the echo and tape-delay chain of *Discreet Music*.
- The reverb is Jon Dattorro's plate ("Effect Design, Part 1", JAES 1997), by way of
  [FoMni-1](https://charlesvestal.github.io/fm1-fomni/).
- The Euclidean rhythms are Godfried Toussaint's reading of Bjorklund's algorithm.
- The platform (hardware layer, USB, update loader, installer and storage) is
  [fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp),
  from **Felucca** by Leo Kuroshita, Hügelton Instruments.
- The idea of running FM-1 firmware in the browser comes from [Groove OS](https://www.groove-os.com/).
- The fonts are Barlow Semi Condensed and Terminus (SIL Open Font License).

M-VAVE and FM-1 are trademarks of their owners. AMB-1 is not affiliated with M-VAVE, Brian Eno or
Hügelton Instruments.

### Wander, by time (0.8.7)

Wander sets how long an act lasts, whatever the tempo: in order, 5 minutes (just above Perform) to 2 minutes; then
roaming, 90 seconds down to 10. Pre-show starts roaming at 90 s, Intermission in order at 5 min, Post Show in order at
3 min. The lead starts at level 40.

(0.8.8) The pages once called Colours and Effects are now Effects and Effects 2; SEL opens Acts. Pausing quiets the
sea and wind too. Fly's Approach and Devour swapped their music, their names staying.

### The black keys (0.8.13)

F#3 G#3 A#3: the story's one-shots. C#4: the drum solo (from the next bar the drums alone and busier, a fill every
other bar; again: a fill, and everyone back on the one). D#4: the breakdown. F#4 G#4 A#4 C#5: mute (tap) or solo (hold)
the pad, melody, bass, drums. (0.8.14: on the Story and Acts pages the one-shots and acts are at the bottom again.)

### The middle bank (0.8.14)

F4 **Warehouse** (Lighthouse's place): acid house in A minor at 120, four on the floor, the new **Acid** bass (a
303-style line: sixteenths, accents and slides over the chord's root, its filter squelching up and down over a few
minutes and with Energy). Doors, Squelch, Strobe, Sunrise. A4 **Rooftop** (Riebeck's place): lo-fi hip hop in F minor
at 80, swung, a Rhodes, a sub bass, vibes and a kalimba. Dusk, Cypher, Rain, Late Night. The Bass page's Sound has
Acid for any story.

### Smoother playing, part two (0.10.34)

Snack Bar and Last Call still skipped. The screen is drawn in one go again, and the sound is mixed in 6 ms blocks
again, as in 0.10.27 (the last build that played everything cleanly), giving back 0.10.29's memory savings.

### Smoother playing again (0.10.33)

0.10.28's memory savings made the reverb and the instruments' tones much more work for the FM-1, and the busy acts
(Rooftop, Dance) skipped. The reverb and the tone table are back to how they were (the memory is there now), and the
short Echoplex echo is back at full quality: at half rate the bells' highest overtones came back as off-key tones.

### Parts leave and come back in time (0.10.32)

The bass and the drums no longer fade out in a blink. Leaving, a part plays only its quarter notes for a bar (the
drums keep just kick and snare for that bar's second half), then stops, and its last notes ring out. Coming back it
does the same in reverse: a bar of quarters, then everything. This happens when you mute them, when an act leaves
them out, when the breakdown starts, and when Evolve gives the drums a rest. The end of a breakdown (the drop) and
PLAY still bring everything back at once.

Music now moves in four-bar phrases. An act you tap starts changing on the last bar of a phrase, so the new act's
chords begin on the next phrase's first bar (it can take a few seconds longer to arrive than before). The breakdown's
drop waits for a phrase's first bar too, with its fill on the bar before. Evolve's drum rests start on a phrase and
come back whole on a later one.

### Rain, Night and Thunder (0.10.31)

The Nature page has all four now, each its own level: **Surf** (the act's, as before), and new, the same in every
act and kept when the FM-1 is off: **Rain** (low: a drizzle, single drops; high: a downpour, its roar and its body),
**Night** (crickets, two or three, a katydid's faint trill, and a frog now and then; more of them turned up), and
**Thunder** (a distant roll now and then, sometimes a nearer one with a crack; more often turned up). All made by the
synth, not recordings. Like Surf they rest with the music, fading in and out over a few seconds, and Groove and
Synth leave them out.

### The loop's place, explained (0.10.31)

On the Acts page, Deviate at 100 sets the chords free: there is no loop then, so its bar isn't drawn. The page now
says so, in the bar's place.

### Two memory tests to hear (0.10.30)

Two ways to free more memory change the sound a little, so they are a switch to compare by ear: **Mem test**, the
Pad page's knob 4 (0.10.31; off again at every power-on). Reverb: the reverb at half rate (it would free 34 KB and half
the reverb's work; its tail loses some of its top sparkle). Tape: the long echo kept as 8-bit (it would free 34 KB,
or double the loop to 6 s; a little hiss on the repeats). Both: the two together. Nothing is freed yet: tell us which
you'd keep.

### More room, part two (0.10.29)

About 42 KB more of the working memory free: the screen is drawn a half at a time (it looks the same), and the sound
is mixed in blocks half as long (3 ms). If the Load on the Settings page reads much higher than in 0.10.28, say so.

### More room (0.10.28)

Nothing new to play: StoryBox uses about 80 KB less of the FM-1's working memory, room for what comes next. The
reverb and the sine table are kept as 16-bit numbers, the Echoplex (the short echo) runs at half rate, the pad and
the drums share a mixing buffer, and the Bluetooth bug-hunt records are off. It should sound the same; tell us if the
reverb's tails or the short echo sound any different.

### Synth mode fixes (0.10.27)

SELECT now picks the sound (as PRESETS does), from any page or the sound list. SEQ has its own Punch-in page: pick
the effect with knob 1, shape it with knobs 2-4, tap SEQ there to turn it on or off, or hold SEQ anywhere for a
moment of it. The Punch-in's knobs are kept between visits to Synth.

### Synth mode (0.10.26)

A fourth mode, **Synth** (GLO twice, then B): fourteen sounds to play live, an arp, a Wobble, effects, Hold, eight
save slots, and its own tempo with tap tempo, following the EP-133's clock when it comes in (see "Synth mode" in
section 8).

### The lead while stopped, and a Piano (0.10.25)

In Lead (EDIT), the keys play the lead even after PLAY has stopped the story: the first note lets go of the stopped
tape, so it is heard at once. There is a new lead sound, **Piano**: the Rhodes' voice made acoustic (struck brighter,
a hammer's knock, no tine and no tremolo). It is the Lead page's last sound in Story, and Groove's Lead lane now has
**Rhodes** and **Piano** after Guitar.

### Brighter, and level (0.10.24)

Everything is brighter and clearer (the music Claude's Presence pass): the pad opens up (a Rhodes with its bark, strings
without the blanket), the melody instruments ring with their upper overtones, the leads a little brighter. Calm and
sleep acts stay darker than the lively ones, as written. The instruments in each role are as loud as each other now
(the quiet Kalimba lead, Marimba and Thump bass up; the Koto down), and the bass a little louder overall. Also: the
Koto presses a note up into pitch only where the scale has that step, one note in ten; a story's tune can play on the
Guitar lead; a sharp (F#, C#) in a tune no longer silences the next acts; the echo's longest is 3.1 s.

### The design review (0.10.23): fewer pages, clearer names

From Zach's review of every screen. 13 pages now, SELECT's order: **Story** (Tempo, Motion, Tension, Wander),
**Acts** (Steady, Restless, Deviate, Chord length: Steady, once Structure on the Story page, is the one that calms the
other three), Mixer, **Effects** (Reverb, Echo, Echo time, Shimmer; FX opens it), **Nature** (Surf; Rain, Night and
Thunder to come), Pad (Bright gone), Melody, Bass (Fifth gone), Drums, Lead, **Settings** (Root, Sleep, Fade, Lights,
and the version: Setup and System in one), **Connect** (Speaker: Off or a speaker found, SAVE connects it; Sound to:
the FM-1, the Bluetooth speaker, or USB only; MIDI out; Tune), Visualizer. Drive, Punch and the One-shots page are
gone (the one-shots' level now the story's own; a held one-shot key does nothing).

- **PRESETS** in Story is a DJ filter on the whole story: left darker (a low-pass), right thinner (a high-pass), the
  middle off. The act keys pick the acts.
- **The mute row** on the Story page is named: Pad, Melody, Bass, Drums (muted: dim and struck through; soloed:
  yellow), then Drum solo and Break. Hold a mute key (F#4, G#4, A#4, C#5) and a banner fills: keep holding to solo.
  While something is soloed the bottom line says how to turn it off; otherwise it says, by turns, what the act keys
  and the mute keys do.
- **Groove**: each lane's knobs are Level, Length, Sound (Drums: Kit) and Space; FX flips to Wobble (the lane's), and
  the whole groove's Filter, Pump and Swing (every lane's off-sixteenths, with Quantize on). Length is Auto, 1/2 bar, 1,
  2, 4 or 8 bars (an older groove's length taken to the nearest). A lane you play on the keys glows, even with nothing
  recorded. The bottom line says SEL held is the mutes.

### Kits and Styles (0.10.22)

The Drums page's third knob is now **Style**: how the drums play (the patterns, the feel, which percussion they call):
Soft, Backbeat, Brushes, Lounge, 4 on floor (once Bright), Highlife, Boom bap. Each Style brings its **Kit**, the drums'
sounds, and the five kits now really sound different:

| Kit | Sounds | The Styles that use it |
|---|---|---|
| Soft | a felted kick, a soft snare, dark quiet hats, low soft toms, a wood block; clean | Soft |
| Live | a played kit in a room: a tight beater, a bright snare, ringing toms, a rim and a tambourine; a little dust | Backbeat, Highlife |
| Jazz | a small kick, brushes (Lounge's cross-stick), the ride leading, high toms, the ride's bell | Brushes, Lounge |
| Dance | a 909's long kick, a clap over the snare, bright crisp hats, synthetic toms, a clap and a cowbell; punchy | 4 on floor |
| Dusty | an SP-1200's boom bap: a big driven kick, a fat crack with a clap, crunched hats, a snap and a rimshot | Boom bap |

Every act keeps its patterns and feel exactly as they were. In Groove, the Drums lane's third knob is **Kit**, Groove's
own (a story's Style doesn't reach it), and its last two keys play the kit's two percussion sounds. A groove saved
before keeps the kit it had (Boom bap's is Dusty).

### The drums (0.8.18)

Two worlds. Soft, Brushes and Lounge are a real kit in a small room; Backbeat sounds sampled off an old record (an
SP-1200's 12 bits, darker, saturated) and Bright is a cleaner, punchier version of it. New: Lounge keeps time on a
ride cymbal; Backbeat and Bright have a shaker (the eighths, and with Energy the sixteenths); half the fills on
Backbeat, Brushes and Lounge go round the toms, tuned to the chord.

### The melody's instruments (0.8.19)

Bells (in tune: a handbell's; Bell tone adds a glockenspiel's clang), Kalimba, Marimba, Vibes, Guitar (nylon,
fingerpicked), Glass, Felt piano, Koto (some notes pressed up into pitch, as a koto player does).

### Palm Wine (0.8.20, F4, Warehouse's place)

Afro-folk after West Africa's palm-wine music and highlife: G Mixolydian at 116, the kalimba, a round bass, and the
new Highlife kit (Kit 5): the kick on one and three, the hats on the off-beats, a shaker, and an iron bell playing the
West African timeline. Sunrise, Gathering, Dance, Embers.

### The FM-1's speaker off, for USB audio (0.8.21)

On the Bluetooth page, knob 1 (FM-1 out) turns the FM-1's own speaker and headphone jack off, so the sound goes only
over USB-C (to a computer or an iPad) and to a Bluetooth speaker, at the level MASTER sets. It is always back on at
power-on.

### Bluetooth and the FM-1's own speaker (0.8.24)

While a Bluetooth speaker plays, the FM-1's own speaker stays silent (it used to crackle when the stream hiccuped).
FM-1 out Off no longer silences the Bluetooth speaker. When the render runs late (Bluetooth's encoding shares its
time), StoryBox sheds work for a few seconds: the melody's faintest overtones and the drums' room.

### The Visualizer (0.8.25, the last page)

Tide: five layers of water under a sky, moving with the music (the deepest wave with the kick, the top crest with the
melody, the middle with the pad). K1 Gravity: which way is down, 5 degrees a click, round and round; turned, the water
sloshes and settles. K2 Tide: low under a wide sky .. high, flooding the screen. K3 Sky: Dawn, Dusk, Night, Deep sea,
Ember. K4 Glow: the crests lit by the music, a bright band and a halo above each, flaring with the kick and the melody
(0.8.26: more dramatic). About 12 frames a second; once a second while a Bluetooth speaker plays (the radio's work
comes first).

(0.8.26) The Sky colours the whole interface too, and is kept. Dawn is the original look (yellow highlight, green
pad); each other sky takes its hues for the background, panels, highlight and the four parts, at the same brightness
as the original, so every sky stays as clear. Text and alerts (fuchsia) stay the same in all of them.
