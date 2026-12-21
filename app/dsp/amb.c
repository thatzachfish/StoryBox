/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* The instrument (amb.h). One compilation unit, -O2. */
#include "amb.h"
#include "fastmath.h"

#if defined EN_HOST || defined PLAT_HOST
#define EN_POOL
#else
#define EN_POOL __attribute__((section(".pool")))
#endif
/* (0.10.9) Groove's code kept out of the story's: never folded into the render's hot functions (the FM-1 runs them
 * from flash through a small cache; folded in, the story's render grew and Bluetooth crackled) */
#define G_APART __attribute__((noinline))
#define BARRIER() __asm__ volatile("" ::: "memory")

const char *const EN_NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
const char *const EN_MODE_NAME[EN_NMODES] = {"Ionian", "Dorian", "Phrygian", "Lydian", "Mixolyd.", "Aeolian",
                                             "Pent maj", "Pent min", "Mel. min"};
#define B(a, b, c, d, e, f, g) (1u << (a) | 1u << (b) | 1u << (c) | 1u << (d) | 1u << (e) | 1u << (f) | 1u << (g))
const uint16_t EN_MODE_POOL[EN_NMODES] = {
    B(0, 2, 4, 5, 7, 9, 11), B(0, 2, 3, 5, 7, 9, 10), B(0, 1, 3, 5, 7, 8, 10), B(0, 2, 4, 6, 7, 9, 11),
    B(0, 2, 4, 5, 7, 9, 10), B(0, 2, 3, 5, 7, 8, 10), B(0, 2, 4, 7, 9, 9, 9),  B(0, 3, 5, 7, 10, 10, 10),
    B(0, 2, 3, 5, 7, 9, 11)};
#undef B
/* the bells' loops, in beats: StoryBox's Structure chooses them (loops_for): drifting primes (13 17 23 29), loops that
 * agree every few bars, or loops a bar, two or four long on the downbeat */
volatile uint8_t en_loop_len[EN_NLOOP] = {13, 17, 23, 29};
const uint8_t EN_DRUM_N[EN_NDRUM] = {16, 12, 7};
volatile uint8_t en_drum_n[EN_NDRUM] = {16, 12, 7};
volatile uint8_t en_bar_len = 16;
volatile uint32_t en_barno;

static const en_param_t PARAMS[P_NPARAMS] = {
    {"Pad", 0, 100, 60},      {"Bells", 0, 100, 65},    {"Bass", 0, 100, 45},     {"Pulse", 0, 100, 40},
    {"Density", 0, 100, 40},  {"Restless", 0, 100, 35},   {"Chord len", 0, 100, 25},    {"Density", 0, 100, 35},
    {"Echo", 0, 100, 45},     {"Echo time", 0, 5, 3},   {"Reverb", 0, 100, 65},   {"Size", 0, 100, 80},
    {"Bright", 0, 100, 40},   {"Swell", 0, 100, 60},    {"Bell tone", 0, 100, 50}, {"Motion", 0, 100, 50},
    {"Tune", -50, 50, 0},     {"MIDI out", 0, 1, 1},    {"Tempo", 30, 160, 72},   {"Root", 0, 11, 2},
    {"Mode", 0, EN_NMODES - 1, 1}, {"Bell oct", -2, 2, 0}, {"Pad tone", 0, 4, 0},
    {"Bass sound", 0, 5, 0},   {"Glide", 0, 100, 20},    {"Fifth", 0, 100, 35},
    {"Swing", 0, 100, 0},     {"Hats", 0, 100, 50},     {"Deviate", 0, 100, 100},
    {"Tension", 0, 100, 0},   {"Meter", 0, 1, 0},       {"Energy", 0, 100, 50},
    {"Lead", 0, EN_NLEAD - 1, 0}, {"Lead level", 0, 100, 40}, {"Lead tone", 0, 100, 50}, {"Glide", 0, 100, 20},
    {"Lead oct", -2, 2, 0},   {"Steady", 0, 100, 0}, {"Style", 0, 6, 0},
    {"(free)", 0, 4, 1},      {"Depth", 0, 100, 85},   {"Vary", 0, 100, 0},      {"Amount", 0, 100, 50},
    {"Tone", 0, 100, 50},     {"Amount", 0, 100, 80},  {"Pitch", 0, 100, 30},    {"Amount", 0, 100, 50},
    {"Surf", 0, 100, 0},      {"Melody", 0, EN_NMEL - 1, 0},
    {"Shimmer", 0, 100, 0},   {"Echo", 0, 100, 50},     {"Drive", 0, 100, 0},     {"Punch", 0, 100, 0},
    {"Res", 0, 100, 60},      {"Time", 0, 100, 35},     {"Size", 0, 2, 1},         {"Reverse", 0, 100, 30},
    {"Time", 0, 100, 50},     {"Type", 0, 1, 0},        {"Size", 0, 2, 1},        {"Vary", 0, 100, 0},
    {"Level", 0, 100, 70},    {"Space", 0, 100, 40},    {"Echo", 0, 100, 20},     {"Tone", 0, 100, 50},
};
const en_param_t *en_param_info(int i) { return (i >= 0 && i < P_NPARAMS) ? &PARAMS[i] : &PARAMS[0]; }

/* StoryBox: the stories. Each is four acts, and each act a recipe for every parameter (Tune, MIDI out and Root
 * are the player's, not the act's). A piece, below, is one act of one story: piece = story * EN_NACT + act.
 *                     Pad Bel Bas Pul  Den Evo Dri Hit  Ech ET Rev Siz  Bri Swe Ton Mot  Tun MI Tem Rt Md Oc  PT  BO Gli Fif  Swi Hat
 * (Md: 0 Ionian 1 Dorian 2 Phrygian 3 Lydian 4 Mixolydian 5 Aeolian 6 pent. major 7 pent. minor; PT: the pad's colour,
 * 0 Rhodes, 1 Voices, 2 Strings, 3 Organ; Oc: the bells' octave; BO: the bass's octave) */
/* Each act may have a progression of up to PROG_MAX chords, each "CHORD:bars" (bars 1 if left out), 0 or "" none
 * (free). A CHORD is either a degree of the act's scale (1 its first chord: "1:2 4:2 7:2 3:2"), or a name in the
 * story's key (key: G for Inside), moved with the player's Root: a root (C D E F G A B, # or b), a quality
 * (none major, m, 7, m7, maj7, dim, aug, sus2, sus4, add9, 6, m6, magic: root, fifth, sixth and major seventh) and
 * a bass (/F#): "G:2 Bm/F#:2 Em:2 D:2". Named chords need not be in the scale: the bells bend to them.
 * Freedom blends it: 0 as written, more and more varied (a chord a third away, a chord held, a bar longer or
 * shorter) toward 100, where it is ignored.
 * Stings: notes with octaves ("G6", "G3 G3 D4 E4 F#4 G4"), in the story's key, moved with Root. */
#define PROG_MAX 12
#define STING_MAX 6
static const struct {
    const char *name;
    const char *act[EN_NACT];
    int8_t v[EN_NACT][P_NPARAMS];
    const char *prog[EN_NACT];
    int8_t key;
    const char *sting[EN_NSTING];
    const char *sting_name[EN_NSTING];
} STORIES[EN_NSTORY] = {
    /* Pre-show (0.7: its drums the Lounge kit, a ride's swing and a cross-stick on four; Lights Down brushed) */
    {"Pre-show", {"Doors", "Warm Up", "Lounge", "Lights Down"}, {
        {50, 40, 50, 45, 30, 50, 30, 45, 40, 2, 50, 65, 45, 45, 55, 40, 0, 1, 86, 2, 1, 0, 0, 0, 15, 30, 70, 55, 50, 0, 0, 50, 0, 40, 45, 15, 0, 70, 3},
        {55, 55, 60, 62, 45, 60, 25, 62, 40, 2, 45, 60, 55, 40, 60, 50, 0, 1, 88, 2, 1, 0, 0, 0, 10, 40, 70, 65, 35, 0, 0, 50, 0, 40, 45, 15, 0, 70, 3},
        {55, 70, 55, 58, 55, 70, 25, 58, 50, 1, 50, 65, 60, 45, 70, 55, 0, 1, 88, 2, 4, 0, 0, 0, 15, 40, 65, 70, 60, 0, 0, 50, 0, 40, 45, 15, 0, 70, 3},
        {50, 35, 40, 40, 25, 50, 35, 40, 50, 3, 60, 75, 35, 55, 45, 40, 0, 1, 80, 2, 1, 0, 0, 0, 20, 30, 70, 45, 100, 0, 0, 50, 0, 40, 45, 15, 0, 70, 2}},
        {"1:2 4:2", "1:2 4:2 7:2 3:2", "1:2 7:2 4:2 1:2", 0}, 2,
        {"D4", "F#5 D5 E5 A4", "D5 F#5 A5 D6"}, {"Bell", "Chime", "Sparkle"}},   /* (0.8.6: a bell; the lobby's chime,
                                                  * Westminster's four; a rising sparkle) */
    {"Sleep", {"Dusk", "Drifting", "Deep", "Stillness"}, {
        {50, 45, 30, 0, 30, 30, 55, 0, 40, 4, 55, 85, 35, 70, 30, 45, 0, 1, 56, 2, 6, 0, 0, 0, 40, 25, 0, 40, 100, 0, 0, 50, 2, 40, 30, 40, 0, 0, 0},
        {50, 35, 25, 0, 25, 25, 65, 0, 35, 5, 58, 86, 28, 75, 20, 50, 0, 1, 52, 2, 6, -1, 1, -1, 45, 20, 0, 40, 100, 0, 0, 50, 2, 40, 30, 40, 0, 0, 0},
        {50, 20, 20, 0, 18, 20, 75, 0, 25, 5, 60, 88, 20, 80, 10, 45, 0, 1, 50, 2, 6, -1, 1, -1, 50, 15, 0, 40, 100, 0, 0, 50, 2, 40, 30, 40, 0, 0, 0},
        {45, 10, 10, 0, 12, 15, 85, 0, 20, 5, 60, 88, 15, 85, 5, 35, 0, 1, 48, 2, 6, -1, 1, -1, 50, 10, 0, 40, 100, 0, 0, 50, 2, 40, 30, 40, 0, 0, 0}}, {0}, 2, {0}, {0}},
    /* (0.8.20) Palm Wine: Afro-folk, after West Africa's palm-wine music and highlife, in G (Mixolydian), 116: the
     * kalimba's bright lines, the Round bass, the Highlife kit: its bell's timeline, the
     * shaker, the kick on one and three. Sunrise, Gathering, Dance (busier, a turnaround), Embers (easing down).
     * (0.9) Gathering and Dance: a highlife band's horns, riffing, in the organ's place */
    {"Palm Wine", {"Sunrise", "Gathering", "Dance", "Embers"}, {
        {35, 62, 58, 60, 50, 45, 25, 68, 30, 1, 35, 50, 60, 30, 60, 55, 0, 1, 116, 7, 4, 0, 3, 0, 5, 30, 10, 70, 10, 0, 0, 50, 1, 40, 50, 10, 0, 80, 5},
        {38, 65, 62, 68, 55, 45, 25, 72, 30, 1, 35, 50, 62, 40, 60, 55, 0, 1, 116, 7, 4, 0, 4, 0, 5, 30, 10, 72, 10, 0, 0, 55, 1, 40, 50, 10, 0, 80, 5},
        {40, 68, 66, 76, 62, 55, 20, 80, 30, 1, 35, 50, 66, 35, 64, 62, 0, 1, 116, 7, 4, 0, 4, 0, 5, 35, 10, 80, 10, 0, 0, 66, 1, 40, 50, 10, 0, 80, 5},
        {45, 60, 55, 52, 45, 40, 30, 60, 35, 1, 45, 60, 56, 40, 55, 50, 0, 1, 112, 7, 4, 0, 3, 0, 5, 30, 10, 62, 10, 0, 0, 45, 1, 40, 50, 10, 0, 80, 5}},
        {"G:2 C:2 D:2 C:2", "G:2 Em:2 C:2 D:2", "C:1 D:1 G:2 C:1 D:1 G:2", "Em:2 C:2 G:2 D:2"},
        7, {"G5 B5 D6", "D5 E5 G5 A5 B5"}, {"Call", "Run"}},
    {"Market Day", {"Morning", "Crowds", "Siesta", "Lanterns"}, {
        {50, 58, 38, 35, 45, 40, 30, 40, 35, 2, 50, 65, 70, 45, 65, 50, 0, 1, 100, 2, 0, 1, 0, 0, 15, 35, 25, 65, 100, 0, 0, 50, 0, 40, 60, 10, 0, 15, 0},
        {45, 72, 55, 62, 70, 60, 20, 80, 40, 1, 45, 60, 78, 35, 75, 65, 0, 1, 104, 2, 4, 1, 0, 0, 10, 45, 30, 80, 100, 0, 0, 50, 0, 40, 60, 10, 0, 10, 0},
        {55, 45, 32, 22, 30, 25, 45, 25, 50, 3, 60, 75, 52, 65, 45, 40, 0, 1, 90, 2, 6, 0, 1, 0, 30, 25, 25, 45, 100, 0, 0, 50, 0, 40, 60, 10, 0, 15, 0},
        {55, 62, 50, 48, 50, 45, 30, 55, 55, 2, 60, 75, 62, 50, 60, 55, 0, 1, 96, 2, 4, 1, 0, 0, 20, 40, 30, 60, 100, 0, 0, 50, 0, 40, 60, 10, 0, 15, 0}}, {0}, 2, {0}, {0}},
    /* Fast and Slow (Zach's, 0.7): two brothers who try to walk across the world, lose each other and find each
     * other again; happy and sad. A waltz in G, slower, the kit's oom-pah-pah (Structure up). Together (G Em Cmaj7 G,
     * Em Cmaj7 Cmaj7 G: where it ends too), Dream (D6, Cmaj7), Flower (Fmaj7, Cmaj7: brighter, G with its F), The
     * Dark (Em, Cmaj7). Its one-shots are the brothers' themes as Zach played them (0.7: from his MIDI): Fast (a flute,
     * leaping) and Slow (a cello, stepping down; 0.7.3: an octave up, to stand out), sixteen bars each; the third is the act's own ('#' between the
     * acts): Together (both), Dream and Flower (Zach's melodies over those chords), Searching (Slow, Fast four bars
     * behind). */
    {"Fast and Slow", {"Together", "Dream", "Flower", "The Dark"}, {
        {55, 45, 52, 48, 35, 30, 30, 45, 40, 2, 60, 78, 55, 45, 45, 40, 0, 1, 95, 7, 0, 0, 2, 0, 10, 30, 0, 35, 10, 0, 1, 50, 2, 40, 50, 25, 0, 80, 2},
        {62, 40, 40, 25, 30, 35, 40, 25, 48, 3, 70, 88, 66, 62, 56, 45, 0, 1, 95, 7, 0, 0, 1, 0, 15, 25, 0, 25, 10, 0, 1, 45, 2, 40, 50, 25, 0, 75, 2},
        {55, 60, 50, 50, 45, 40, 25, 50, 40, 2, 60, 78, 72, 40, 60, 50, 0, 1, 95, 7, 4, 0, 2, 0, 10, 30, 0, 40, 10, 0, 1, 58, 2, 40, 55, 25, 0, 80, 2},
        {60, 30, 58, 35, 25, 30, 45, 30, 45, 3, 68, 86, 35, 55, 35, 50, 0, 1, 95, 7, 0, 0, 2, 0, 20, 20, 0, 25, 10, 15, 1, 45, 2, 40, 45, 25, 0, 75, 2}},
        {"G:2 Em:2 Cmaj7:2 G:2 Em:2 Cmaj7:2 Cmaj7:2 G:2", "D6:4 Cmaj7:4", "Fmaj7:4 Cmaj7:4", "Em:4 Cmaj7:4"},
        7, {"@2;G4:1 B4:1 D5:1 G5:1 G5:1 G5:1 G5:1.5 E5:.5 D5:1 D5:2 D5:1 E5:1 E5:1 E5:1 E5:1 D5:1 B4:1 E5:1 D5:.5 B4:1.5 B4:2 A4:1 G4:1.5 B4:.5 D5:1 G5:1 E5:1 D5:1 G5:1 E5:1 D5:1 E5:1 D5:.5 B4:1.5 D5:1 C5:1 B4:1 D5:.5 C5:.5 B4:2 D5:1 C5:1 G4:4", "@6;B5:3 A5:2 G5:1 E5:1 G5:1 A5:1 B5:3 E5:1 G5:1 A5:1 B5:1.5 A5:.5 G5:1 B5:6 B5:1 A5:1 G5:1 B5:2 B5:1 B5:1.5 A5:.5 G5:1 G5:3 E5:1 G5:1 A5:1 B5:1 A5:1 G5:1 G5:6",
            "@2;G4:1 B4:1 D5:1 G5:1 G5:1 G5:1 G5:1.5 E5:.5 D5:1 D5:2 D5:1 E5:1 E5:1 E5:1 E5:1 D5:1 B4:1 E5:1 D5:.5 B4:1.5 B4:2 A4:1 G4:1.5 B4:.5 D5:1 G5:1 E5:1 D5:1 G5:1 E5:1 D5:1 E5:1 D5:.5 B4:1.5 D5:1 C5:1 B4:1 D5:.5 C5:.5 B4:2 D5:1 C5:1 G4:4|@6;B5:3 A5:2 G5:1 E5:1 G5:1 A5:1 B5:3 E5:1 G5:1 A5:1 B5:1.5 A5:.5 G5:1 B5:6 B5:1 A5:1 G5:1 B5:2 B5:1 B5:1.5 A5:.5 G5:1 G5:3 E5:1 G5:1 A5:1 B5:1 A5:1 G5:1 G5:6#@6;r:2 D5:.5 D5:.5 D5:1 B4:1 A4:1 A4:3 r:1 D5:1 B4:1 B4:3 B4:1 G4:1 E4:1 r:1 B4:1 B4:1 B4:1.5 A4:.5 G4:1#@2;r:.5 E5:2 F5:.5 E5:.5 F5:.5 E5:.5 C5:.5 A4:1 A4:3 r:3 r:1 B4:2 C5:.5 B4:.5 C5:.5 B4:.5 G4:.5 E4:.5 E4:3 r:3 F4:1 A4:1 C5:1 E5:1 F5:1 E5:.5 F5:.5 E5:.5 C5:.5 A4:2 r:3 G4:1 B4:2 C5:.5 B4:2 C5:.5 B4:.5 G4:.5 E4:1 E4:1 E4:3#@6;B5:3 A5:2 G5:1 E5:1 G5:1 A5:1 B5:3 E5:1 G5:1 A5:1 B5:1.5 A5:.5 G5:1 B5:6 B5:1 A5:1 G5:1 B5:2 B5:1 B5:1.5 A5:.5 G5:1 G5:3 E5:1 G5:1 A5:1 B5:1 A5:1 G5:1 G5:6|@2;r:12 G4:1 B4:1 D5:1 G5:1 G5:1 G5:1 G5:1.5 E5:.5 D5:1 D5:2 D5:1 E5:1 E5:1 E5:1 E5:1 D5:1 B4:1 E5:1 D5:.5 B4:1.5 B4:2 A4:1 G4:1.5 B4:.5 D5:1 G5:1 E5:1 D5:1 G5:1 E5:1 D5:1 E5:1 D5:.5 B4:1.5 D5:1 C5:1 B4:1 D5:.5 C5:.5 B4:2 D5:1 C5:1 G4:4"},
        {"Fast", "Slow", "Together#Dream#Flower#Searching"}},
    /* Inside (The Story of the Inside): a waltz in G. A magician who makes the inside, his apprentice, her years
     * outside (G with a B flat everywhere: melodic minor; a slide down by half steps, Tension for the storm), her
     * return, and the magic chord (G, D, E, F#: no third) */
    {"Inside", {"Magician", "Apprentice", "Outside", "Return"}, {
        {50, 60, 45, 35, 45, 30, 40, 40, 35, 2, 55, 70, 55, 40, 35, 45, 0, 1, 96, 7, 0, 0, 0, 0, 10, 30, 0, 40, 10, 0, 1, 50, 1, 40, 55, 10, 1, 60, 0},
        {55, 45, 40, 25, 35, 30, 40, 30, 45, 3, 65, 80, 40, 55, 30, 45, 0, 1, 92, 7, 0, 0, 1, 0, 15, 25, 0, 35, 15, 0, 1, 50, 1, 40, 55, 10, 1, 60, 0},
        {50, 45, 55, 40, 30, 25, 30, 45, 55, 2, 62, 85, 35, 40, 70, 40, 0, 1, 96, 7, 8, 0, 1, -1, 20, 20, 0, 70, 5, 15, 1, 50, 1, 40, 55, 10, 1, 72, 0},
        {55, 65, 45, 35, 50, 35, 40, 40, 40, 2, 60, 75, 60, 45, 40, 50, 0, 1, 96, 7, 0, 0, 0, 0, 10, 30, 0, 40, 10, 0, 1, 50, 1, 40, 55, 10, 1, 60, 0}},
        {"G:2 Bm/F#:2 Em:2 D:2", "G:2 Em:2 D:2 Em:2", "Gm:2 F#:2 F:2 Em:2 F:2 F#:2",
         "G:2 Bm/F#:2 Em:2 D:2 G:2 Em:2 D:2 Gmagic:4"},
        7, {"G6", "G2 G3 D4 E4 F#4 G4"}, {"High G", "Magic"}},
    /* Fly: a fly who helps the spider undo him. A slow, spooky waltz in A minor (with E minor, and an E7 bending the
     * scale), plucked bells, a slide guitar's lead. Entry: classy and spare. Approach: fuller, the voices in.
     * Devour: heavier, the backbeat, Tension. Good-bye: no drums, the bass and the pad heavy, an ocean rushing in */
    {"Fly", {"Entry", "Approach", "Devour", "Good-bye"}, {
        {50, 50, 48, 40, 25, 20, 30, 35, 45, 2, 62, 82, 45, 45, 35, 30, 0, 1, 80, 9, 5, 0, 0, 0, 10, 25, 0, 30, 10, 0, 1, 50, 7, 60, 45, 55, 0, 90, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {60, 55, 65, 60, 50, 50, 25, 60, 45, 2, 60, 80, 50, 35, 55, 70, 0, 1, 88, 9, 5, 0, 2, -1, 15, 40, 0, 60, 15, 32, 1, 50, 7, 70, 60, 50, 0, 80, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {50, 55, 50, 45, 45, 40, 30, 40, 50, 2, 65, 85, 45, 45, 40, 50, 0, 1, 84, 9, 5, 0, 2, 0, 20, 30, 0, 40, 15, 12, 1, 50, 7, 65, 50, 60, 0, 85, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {75, 20, 70, 0, 15, 20, 70, 0, 35, 4, 72, 92, 20, 85, 20, 40, 0, 1, 60, 9, 5, -1, 1, -1, 40, 20, 0, 0, 30, 40, 1, 50, 7, 50, 35, 70, 0, 40, 0, 0, 0, 0, 0, 0, 0, 0, 0, 70}},
        {"Am:2 C:2 Am:2 Em:2", "Am:2 F:2 Dm:2 E7:2", "Am:2 Em:2 F:2 E7:2", "Am:4 Em:4 Fmaj7:4 Em:4"},
        9, {"~A3", "A3 E4 A4 C5 B4 A4"}, {"Buzz", "The web"}},
    /* Intermission: a head-nodding boom-bap groove in C minor (Dorian), 90 bpm, swung; Structure up (the beat locked
     * in), the kick on the off-beats, ghost snares and fills; vibes, a bass leaning on the fifth. Lights Up, Lobby,
     * Snack Bar (busier), Last Call (calling everyone back). (0.9) Lights Up and Lobby: a Rhodes on the dusty Backbeat
     * (Lobby the Thump bass); Snack Bar and Last Call: the horns and the Boom bap kit (Last Call's horns held longer) */
    {"Intermission", {"Lights Up", "Lobby", "Snack Bar", "Last Call"}, {
        {45, 30, 55, 55, 30, 45, 30, 55, 35, 1, 40, 55, 45, 40, 50, 35, 0, 1, 90, 0, 1, 0, 0, 0, 10, 45, 40, 60, 30, 0, 0, 50, 4, 40, 45, 15, 0, 85, 1},
        {50, 50, 60, 62, 45, 55, 25, 65, 40, 1, 40, 55, 55, 40, 60, 45, 0, 1, 90, 0, 1, 0, 0, 0, 10, 50, 40, 65, 30, 0, 0, 50, 4, 40, 45, 15, 0, 85, 1},
        {50, 55, 65, 68, 55, 65, 20, 75, 45, 1, 40, 55, 60, 40, 65, 55, 0, 1, 92, 0, 1, 0, 4, 0, 10, 55, 45, 70, 35, 10, 0, 50, 4, 40, 50, 15, 0, 75, 6},
        {55, 45, 45, 40, 30, 50, 35, 40, 50, 2, 50, 65, 45, 55, 50, 40, 0, 1, 88, 0, 1, 0, 4, 0, 15, 40, 35, 50, 30, 0, 0, 50, 4, 40, 45, 15, 0, 85, 6}},
        {"Cm7:2 Fm7:2", "Cm7:2 Fm7:2 Abmaj7:2 G7:2", "Fm7:2 Bb7:2 Ebmaj7:2 Abmaj7:1 G7:1", "Abmaj7:2 G7:2"},
        0, {"C6 G5", "C3 C3 Eb4 G4 Bb4", "C4"}, {"Chime", "Curtain", "Bell"}},   /* (0.8.6: and a bell) */
    /* Post Show: Intermission's family, jazzy and bright (0.5: major sevenths, nothing scary): F major, swung; a Rhodes,
     * an organ, strings. Each act its own drums: Bows, Encore and Stage Door Bright (0.7: four on the floor, the claps,
     * the hats between: not Intermission's boom-bap), Walk Home soft. (0.7: Bows plain and glad, F Bb F C, no
     * sevenths; its brushes were too tense) */
    {"Post Show", {"Bows", "Encore", "Stage Door", "Walk Home"}, {
        {50, 45, 55, 55, 40, 50, 25, 45, 35, 1, 40, 55, 60, 35, 60, 40, 0, 1, 90, 5, 0, 0, 0, 0, 10, 45, 30, 50, 30, 0, 0, 55, 4, 40, 50, 15, 0, 85, 4},
        {55, 55, 65, 66, 50, 60, 20, 65, 40, 1, 40, 55, 65, 35, 65, 50, 0, 1, 92, 5, 0, 0, 2, 0, 10, 55, 40, 60, 30, 0, 0, 60, 4, 40, 50, 15, 0, 85, 4},
        {55, 55, 68, 70, 55, 65, 20, 82, 45, 1, 40, 55, 65, 30, 70, 55, 0, 1, 96, 5, 0, 0, 3, 0, 10, 60, 25, 80, 35, 0, 0, 65, 4, 40, 55, 15, 0, 60, 4},
        {55, 45, 50, 40, 35, 50, 30, 35, 50, 2, 50, 65, 50, 45, 55, 40, 0, 1, 88, 5, 0, 0, 0, 0, 15, 40, 45, 40, 30, 0, 0, 50, 4, 40, 45, 15, 0, 90, 0}},
        {"F:2 Bb:2 F:2 C:2", "Fmaj7:2 Am7:2 Bbmaj7:2 C7:2", "Bbmaj7:2 Ebmaj7:2 Fmaj7:2 Dbmaj7:1 C7:1",
         "Fmaj7:2 Bbmaj7:2 Gm7:2 C7:2"},
        5, {"F5 A5 C6", "F3 C4 F4 A4 C5", "F4"}, {"Fanfare", "Bow", "Bell"}},   /* (0.8.6: and a bell) */
    /* (0.8.14) Rooftop: lo-fi hip hop in F minor (Dorian), 80 bpm, lazy and swung; vibes and a kalimba. (0.9, rebuilt
     * round Argo 3's sounds) Dusk: a Rhodes over the Boom bap kit and the Thump bass; Cypher (busier) and Late Night:
     * the horns' riffs over the Rhodes; Rain (softer, more room): the Rhodes alone again, a breather. The kit and the bass
     * the same all through (Zach: the changes felt "not integrated"): only the horns come and go */
    {"Rooftop", {"Dusk", "Cypher", "Rain", "Late Night"}, {
        {55, 40, 55, 58, 30, 35, 30, 50, 40, 2, 50, 65, 35, 45, 45, 40, 0, 1, 80, 5, 1, 0, 0, 0, 15, 35, 60, 55, 15, 0, 0, 50, 1, 40, 45, 15, 0, 85, 6},
        {55, 50, 60, 66, 45, 45, 25, 68, 40, 2, 45, 60, 40, 45, 55, 50, 0, 1, 84, 5, 1, 0, 4, 0, 10, 40, 60, 60, 15, 0, 0, 55, 1, 40, 45, 15, 0, 85, 6},
        {60, 45, 55, 50, 35, 40, 35, 45, 50, 3, 60, 75, 30, 55, 40, 40, 0, 1, 78, 5, 1, 0, 0, 0, 15, 30, 55, 45, 15, 10, 0, 45, 1, 40, 45, 15, 0, 80, 6},
        {55, 55, 58, 60, 40, 45, 30, 58, 45, 2, 55, 70, 38, 50, 50, 45, 0, 1, 82, 5, 1, 0, 4, 0, 15, 35, 60, 55, 15, 5, 0, 50, 1, 40, 45, 15, 0, 85, 6}},
        {"Fm7:2 Bbm7:2", "Fm7:2 Bbm7:2 Ebmaj7:2 Dbmaj7:2", "Dbmaj7:2 C7:2 Fm7:4", "Bbm7:2 Eb7:2 Abmaj7:2 Dbmaj7:1 C7:1"},
        5, {"F5 Ab5 C6 Eb6", "C4 Eb4 F4 Ab4 C5"}, {"Keys", "Climb"}},
};

/* the progressions and stings, parsed once. A step: a degree (prog_deg >= 0), or a named chord: its root and bass
 * as semitones above the story's key (bass -1: the root), its tones as intervals */
static int8_t prog_deg[EN_NPIECES][PROG_MAX], prog_off[EN_NPIECES][PROG_MAX], prog_bass[EN_NPIECES][PROG_MAX];
static uint8_t prog_q[EN_NPIECES][PROG_MAX], prog_bars[EN_NPIECES][PROG_MAX], prog_n[EN_NPIECES], prog_parsed;
static uint8_t sting_note[EN_NSTORY][EN_NSTING][STING_MAX], sting_n[EN_NSTORY][EN_NSTING];
static uint8_t sting_buzz[EN_NSTORY][EN_NSTING];
static uint8_t sting_theme[EN_NSTORY][EN_NSTING];   /* (0.7) "@..." a theme: a melody in time (theme_fire) */
static void buzz_start(int note);
/* the qualities: a suffix and up to four intervals (0xFF: none) */
#define NQUAL 13
static const char *const QUAL_NAME[NQUAL] = {"magic", "maj7", "sus2", "sus4", "add9", "dim", "aug", "m7", "m6", "m", "7",
                                             "6", ""};
static const uint8_t QUAL_IV[NQUAL][4] = {{0, 7, 9, 11}, {0, 4, 7, 11}, {0, 2, 7, 0xFF}, {0, 5, 7, 0xFF}, {0, 4, 7, 2},
                                          {0, 3, 6, 0xFF}, {0, 4, 8, 0xFF}, {0, 3, 7, 10}, {0, 3, 7, 9}, {0, 3, 7, 0xFF},
                                          {0, 4, 7, 10}, {0, 4, 7, 9}, {0, 4, 7, 0xFF}};

static int note_pc(const char **tp)             /* "F#", "Bb", "C": its pitch class, -1 none */
{
    static const int8_t L[7] = {9, 11, 0, 2, 4, 5, 7};   /* A .. G */
    const char *t = *tp;
    int pc;
    if (*t < 'A' || *t > 'G')
        return -1;
    pc = L[*t++ - 'A'];
    if (*t == '#')
        pc++, t++;
    else if (*t == 'b')
        pc += 11, t++;
    *tp = t;
    return pc % 12;
}

static int starts(const char *t, const char *w)
{
    while (*w)
        if (*t++ != *w++)
            return 0;
    return 1;
}

static void prog_parse(void)
{
    int i, s, k;
    for (i = 0; i < EN_NPIECES; i++) {
        const char *t = STORIES[i / EN_NACT].prog[i % EN_NACT];
        int key = STORIES[i / EN_NACT].key, n = 0;
        while (t && *t && n < PROG_MAX) {
            int b = 0, q;
            while (*t == ' ')
                t++;
            if (!*t)
                break;
            prog_bass[i][n] = -1;
            if (*t >= '0' && *t <= '9') {        /* a degree */
                int d = 0;
                while (*t >= '0' && *t <= '9')
                    d = d * 10 + (*t++ - '0');
                prog_deg[i][n] = (int8_t)(d < 1 ? 0 : d - 1);
            } else {                             /* a name */
                int pc = note_pc(&t);
                if (pc < 0)
                    break;
                prog_deg[i][n] = -1;
                prog_off[i][n] = (int8_t)((pc - key + 12) % 12);
                for (q = 0; q < NQUAL - 1 && !starts(t, QUAL_NAME[q]); q++)
                    ;
                prog_q[i][n] = (uint8_t)q;
                while (*t && *t != '/' && *t != ':' && *t != ' ')   /* past the suffix */
                    t++;
                if (*t == '/') {
                    int bp;
                    t++;
                    bp = note_pc(&t);
                    if (bp >= 0)
                        prog_bass[i][n] = (int8_t)((bp - key + 12) % 12);
                }
            }
            while (*t && *t != ':' && *t != ' ')
                t++;
            if (*t == ':')
                for (t++; *t >= '0' && *t <= '9';)
                    b = b * 10 + (*t++ - '0');
            prog_bars[i][n] = (uint8_t)(b < 1 ? 1 : b > 16 ? 16 : b);
            n++;
            while (*t && *t != ' ')
                t++;
        }
        prog_n[i] = (uint8_t)n;
    }
    for (s = 0; s < EN_NSTORY; s++)
        for (k = 0; k < EN_NSTING; k++) {
            const char *t = STORIES[s].sting[k];
            int n = 0;
            sting_theme[s][k] = t && *t == '@';
            if (sting_theme[s][k]) {             /* (a theme: read when it is played) */
                sting_n[s][k] = 1;
                continue;
            }
            sting_buzz[s][k] = t && *t == '~';   /* StoryBox: "~E4" a fly's buzz, about that note */
            if (sting_buzz[s][k])
                t++;
            while (t && *t && n < STING_MAX) {
                int pc, o = 0;
                while (*t == ' ')
                    t++;
                if ((pc = note_pc(&t)) < 0)
                    break;
                while (*t >= '0' && *t <= '9')
                    o = o * 10 + (*t++ - '0');
                sting_note[s][k][n++] = (uint8_t)(12 * (o + 1) + pc);
                while (*t && *t != ' ')
                    t++;
            }
            sting_n[s][k] = (uint8_t)n;
        }
    prog_parsed = 1;
}
int en_prog_len(int piece)
{
    if (!prog_parsed)
        prog_parse();
    return (unsigned)piece < EN_NPIECES ? prog_n[piece] : 0;
}
int en_story_key(int s) { return STORIES[(unsigned)s < EN_NSTORY ? s : 0].key; }
int en_sting_len(int piece, int k)
{
    if (!prog_parsed)
        prog_parse();
    return (unsigned)piece < EN_NPIECES && (unsigned)k < EN_NSTING ? sting_n[piece / EN_NACT][k] : 0;
}
static const char *act_part(const char *t, int a);
static int act_sep(const char *t0, const char *u);
const char *en_sting_name(int piece, int k)     /* ("a#b#c#d": one per act) */
{
    static char nm[2][16];
    static int w;
    const char *n = (unsigned)piece < EN_NPIECES && (unsigned)k < EN_NSTING ? STORIES[piece / EN_NACT].sting_name[k] : 0;
    int i = 0;
    if (!n)
        return "Sting";
    n = act_part(n, piece % EN_NACT);
    w ^= 1;
    while (n[i] && !act_sep(n, n + i) && i < 15) {
        nm[w][i] = n[i];
        i++;
    }
    nm[w][i] = 0;
    return nm[w];
}

const char *en_story_name(int s) { return STORIES[(unsigned)s < EN_NSTORY ? s : 0].name; }
const char *en_prog_text(int i)                 /* (0.8.1, the Perform page) an act's progression as written; its key */
{
    i = (unsigned)i < EN_NPIECES ? i : 0;
    return STORIES[i / EN_NACT].prog[i % EN_NACT];
}
const char *en_act_name(int i)
{
    i = (unsigned)i < EN_NPIECES ? i : 0;
    return STORIES[i / EN_NACT].act[i % EN_NACT];
}
const char *en_piece_name(int i) { return en_story_name(((unsigned)i < EN_NPIECES ? i : 0) / EN_NACT); }
void en_piece(int i, int16_t *par, uint16_t *pool)
{
    int p;
    i = (unsigned)i < EN_NPIECES ? i : 0;
    /* StoryBox: each story's melody instrument (P_MSOUND), for every act */
    static const uint8_t STORY_MEL[EN_NSTORY][EN_NACT] = {
        {MEL_VIBES, MEL_VIBES, MEL_VIBES, MEL_VIBES},          {MEL_MUSICBOX, MEL_MUSICBOX, MEL_MUSICBOX, MEL_MUSICBOX},
        {MEL_KALIMBA, MEL_KALIMBA, MEL_KALIMBA, MEL_KALIMBA},  {MEL_MARIMBA, MEL_MARIMBA, MEL_MARIMBA, MEL_MARIMBA},
        {MEL_MUSICBOX, MEL_GLASS, MEL_VIBES, MEL_GLASS},       {MEL_BELLS, MEL_BELLS, MEL_BELLS, MEL_BELLS},
        {MEL_SLIDE, MEL_SLIDE, MEL_SLIDE, MEL_GLASS},          /* Fly: the slide running through Entry (0.8.7),
                                                                * Approach, Devour */
        {MEL_VIBES, MEL_VIBES, MEL_VIBES, MEL_VIBES},          {MEL_BELLS, MEL_BELLS, MEL_KALIMBA, MEL_BELLS},
        {MEL_VIBES, MEL_KALIMBA, MEL_VIBES, MEL_KALIMBA},      /* (0.8.14) Rooftop */
    };
    for (p = 0; p < P_NPARAMS; p++)
        par[p] = STORIES[i / EN_NACT].v[i % EN_NACT][p];
    for (p = P_HVSHIM; p < P_NPARAMS; p++)       /* (0.8's: not in the recipes, their defaults) */
        par[p] = PARAMS[p].def;
    par[P_MSOUND] = STORY_MEL[i / EN_NACT][i % EN_NACT];
    {   /* each act's bass sound (0.5: the bass octave's place): Round, Upright, Synth, Sub, Acid, Thump (0.9: an act's
         * own, not only the story's) */
        static const uint8_t SBASS[EN_NSTORY][EN_NACT] = {
            {1, 1, 1, 1}, {3, 3, 3, 3}, {0, 0, 0, 0}, {1, 1, 1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}, {1, 1, 1, 1},
            {1, 5, 5, 1},                        /* (0.9) Intermission: the upright, Thump in Lobby and Snack Bar */
            {1, 1, 1, 1},
            {5, 5, 5, 5},                        /* (0.9) Rooftop: Thump throughout */
        };
        par[P_BSOUND] = SBASS[i / EN_NACT][i % EN_NACT];
    }
    {   /* each story's instrument effects: Shimmer, the melody's Echo, Drive, Punch (0.7, Crush's place) */
        static const int8_t SFX[EN_NSTORY][4] = {
            {0, 50, 0, 25}, {35, 55, 0, 0}, {10, 45, 20, 35}, {0, 50, 0, 0},
            {20, 50, 0, 20}, {20, 50, 0, 0}, {20, 50, 10, 0}, {0, 45, 15, 40}, {10, 45, 15, 35}, {0, 45, 15, 30},
        };
        par[P_SHIMMER] = SFX[i / EN_NACT][0];
        par[P_MECHO] = SFX[i / EN_NACT][1];
        par[P_DRIVE] = SFX[i / EN_NACT][2];
        par[P_CRUSH] = SFX[i / EN_NACT][3];
    }
    *pool = EN_MODE_POOL[par[P_MODE]];
}

static const char *const ETIME_NAME[6] = {"1/4.", "1/2", "1/2.", "1 bar", "2 bars", "4 bars"};
static const float ETIME_BEATS[6] = {1.5f, 2.0f, 3.0f, 4.0f, 8.0f, 16.0f};

static char *itoa_s(int v, char *b)
{
    char t[8];
    int n = 0, neg = v < 0;
    if (neg)
        v = -v;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 6);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}

static float drift_secs(int v) { return 20.0f * fm_exp2f((float)v * 0.039069f); }   /* 20 s .. 5 min */

void en_param_text(int i, int v, char *b)
{
    static const char *const ONOFF[2] = {"Off", "On"};
    const char *s = 0;
    if (i == P_ETIME)
        s = ETIME_NAME[(unsigned)v < 6u ? v : 0];
    else if (i == P_MIDI)
        s = ONOFF[v ? 1 : 0];
    else if (i == P_METER)
        s = v ? "3/4" : "4/4";
    else if (i == P_RVLEN)                       /* (0.7: Harmony's Interval; 0.8.14: thirds, all) */
        s = v >= 4 ? "All" : v == 3 ? "5th + 8ve" : v == 2 ? "Octave" : v ? "Fifth" : "Shimmer";
    else if (i == P_FLTYPE)                      /* (0.8.14: ARP's Type) */
        s = v ? "Cloud" : "Throw";
    else if (i == P_SCPITCH || i == P_STLEN)     /* (0.8.14: Glitch's slices; 0.10.15: Shuffle's) */
        s = v >= 2 ? "1/8" : v ? "1/16" : "1/32";
    else if (i == P_KIT)
        s = v == 6 ? "Boom bap" : v == 5 ? "Highlife" : v == 4 ? "4 on floor" : v == 3 ? "Lounge" : v == 2 ? "Brushes" : v ? "Backbeat" : "Soft";
    else if (i == P_LSOUND)
        s = EN_LEAD_NAME[(unsigned)v < EN_NLEAD ? v : 0];
    else if (i == P_PADTONE)
        s = v == 4 ? "Horns" : v == 3 ? "Organ" : v == 2 ? "Strings" : v ? "Voices" : "Rhodes";
    else if (i == P_MSOUND)
        s = EN_MEL_NAME[(unsigned)v < EN_NMEL ? v : 0];
    else if (i == P_MODE)
        s = EN_MODE_NAME[(unsigned)v < EN_NMODES ? v : 0];
    else if (i == P_ROOT)
        s = EN_NOTE_NAME[(unsigned)v < 12u ? v : 0];
    if (s) {
        int k = 0;
        while (s[k] && k < 9) {
            b[k] = s[k];
            k++;
        }
        b[k] = 0;
        return;
    }
    if (i == P_DRIFT) {
        int sec = (int)(drift_secs(v) + 0.5f);
        if (sec < 60) {
            b = itoa_s(sec, b);
            *b++ = 's';
            *b = 0;
        } else {
            b = itoa_s(sec / 60, b);
            *b++ = ':';
            *b++ = (char)('0' + sec % 60 / 10);
            *b++ = (char)('0' + sec % 10);
            *b = 0;
        }
        return;
    }
    if (i == P_SWING) {                          /* as a swing percentage: 50% (straight) .. 75% */
        b = itoa_s(50 + v / 4, b);
        *b++ = '%';
        *b = 0;
        return;
    }
    if (i == P_BSOUND) {
        static const char *const BS[6] = {"Round", "Upright", "Synth", "Sub", "Acid", "Thump"};
        const char *q = BS[(unsigned)v < 6 ? v : 0];
        while ((*b++ = *q++))
            ;
        return;
    }
    if ((i == P_TUNE || i == P_BOCT) && v > 0)
        *b++ = '+';
    itoa_s(v, b);
}

/* ------------------------------------------------------- the pure parts --- */
uint32_t en_euclid(int k, int n, int rot)
{
    /* Bjorklund's algorithm (as Toussaint's "The Euclidean Algorithm Generates Traditional Musical
     * Rhythms"): k groups "x" and n - k groups ".", the remainders folded onto the heads until at most
     * one remains. Groups are bit strings, LSB first: (bits, length). */
    uint32_t gb[32], m = 0;
    uint8_t gl[32];
    int ng, heads, tails, i, pos = 0;
    if (n <= 0 || n > 32 || k <= 0)
        return 0;
    if (k > n)
        k = n;
    for (i = 0; i < n; i++) {
        gb[i] = i < k ? 1u : 0u;
        gl[i] = 1;
    }
    ng = n;
    heads = k;
    tails = n - k;
    while (tails > 1 && heads > 0) {
        int pairs = heads < tails ? heads : tails;
        for (i = 0; i < pairs; i++) {           /* a tail onto each head */
            gb[i] |= gb[ng - pairs + i] << gl[i];
            gl[i] = (uint8_t)(gl[i] + gl[ng - pairs + i]);
        }
        if (heads > tails) {                    /* the unpaired heads become the new tails */
            tails = heads - pairs;
            heads = pairs;
        } else {
            tails -= pairs;
            heads = pairs;
        }
        ng = heads + tails;
    }
    for (i = 0; i < ng; i++) {
        uint32_t j;
        for (j = 0; j < gl[i]; j++)
            if (gb[i] >> j & 1u)
                m |= 1u << (((pos + (int)j + rot) % n + n) % n);
        pos += gl[i];
    }
    return m;
}

int en_scale(uint32_t pool, int *steps)
{
    int i, m = 0;
    pool |= 1u;
    for (i = 0; i < 12; i++)
        if (pool >> i & 1u)
            steps[m++] = i;
    return m;
}

int en_chord_tones(uint32_t pool, int root, int deg, int *pcs)
{
    static const uint8_t OFF[7] = {0, 2, 4, 6, 1, 3, 5};   /* stacked thirds, then what's left */
    int st[12], m = en_scale(pool, st), want, n = 0, i, j;
    want = m >= 6 ? 4 : 3;
    deg = ((deg % m) + m) % m;
    for (i = 0; i < 7 && n < want; i++) {
        int pc = (root + st[(deg + OFF[i]) % m]) % 12, dup = 0;
        for (j = 0; j < n; j++)
            dup |= pcs[j] == pc;
        if (!dup)
            pcs[n++] = pc;
    }
    return n;
}

static int nearest(int from, int pc, int lo, int hi)    /* the note of class pc nearest from, in lo..hi */
{
    int n = from + ((pc - from) % 12 + 12) % 12;          /* at or above */
    if (n - from > 6)
        n -= 12;
    while (n < lo)
        n += 12;
    while (n > hi)
        n -= 12;
    return n;
}

void en_voice_lead(const int *from, const int *pcs, int nt, int *to, int lo, int hi)
{
    static const uint8_t PERM[24][4] = {
        {0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 2, 3, 1}, {0, 3, 1, 2}, {0, 3, 2, 1},
        {1, 0, 2, 3}, {1, 0, 3, 2}, {1, 2, 0, 3}, {1, 2, 3, 0}, {1, 3, 0, 2}, {1, 3, 2, 0},
        {2, 0, 1, 3}, {2, 0, 3, 1}, {2, 1, 0, 3}, {2, 1, 3, 0}, {2, 3, 0, 1}, {2, 3, 1, 0},
        {3, 0, 1, 2}, {3, 0, 2, 1}, {3, 1, 0, 2}, {3, 1, 2, 0}, {3, 2, 0, 1}, {3, 2, 1, 0}};
    int t[4], p, v, best = 1 << 30;
    for (v = 0; v < 4; v++)
        t[v] = pcs[v < nt ? v : 0];                        /* three tones: the root doubled */
    for (p = 0; p < 24; p++) {
        int c = 0, n[4], a, b;
        for (v = 0; v < 4; v++) {
            n[v] = nearest(from[v], t[PERM[p][v]], lo, hi);
            c += n[v] > from[v] ? n[v] - from[v] : from[v] - n[v];
        }
        for (a = 0; a < 4; a++)                            /* no two voices on one note */
            for (b = a + 1; b < 4; b++)
                if (n[a] == n[b])
                    c += 40;
        if (c < best) {
            best = c;
            for (v = 0; v < 4; v++)
                to[v] = n[v];
        }
    }
}

const char *en_chord_name(const int *pcs, int n, char *buf)
{
    uint32_t iv = 0;
    int i, k = 0, third, fifth;
    const char *q = "", *r = EN_NOTE_NAME[pcs[0] % 12];
    for (i = 1; i < n; i++)
        iv |= 1u << ((pcs[i] - pcs[0] + 12) % 12);
    third = iv >> 4 & 1u ? 4 : iv >> 3 & 1u ? 3 : 0;
    fifth = iv >> 7 & 1u ? 7 : iv >> 6 & 1u ? 6 : iv >> 8 & 1u ? 8 : 0;
    if (third == 4) {
        q = fifth == 8 ? "aug" : iv >> 11 & 1u ? "M7" : iv >> 10 & 1u ? "7" : iv >> 9 & 1u ? "6"
            : iv >> 2 & 1u ? "add9" : "";
    } else if (third == 3) {
        if (fifth == 6)
            q = iv >> 10 & 1u ? "m7b5" : iv >> 9 & 1u ? "dim7" : "dim";
        else
            q = iv >> 10 & 1u ? "m7" : iv >> 11 & 1u ? "mM7" : iv >> 9 & 1u ? "m6" : iv >> 2 & 1u ? "madd9" : "m";
    } else {
        q = iv >> 5 & 1u ? (iv >> 10 & 1u ? "7sus4" : "sus4") : iv >> 2 & 1u ? "sus2" : "5";
    }
    while (*r)
        buf[k++] = *r++;
    while (*q)
        buf[k++] = *q++;
    buf[k] = 0;
    return buf;
}

/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_POOL, C_PLAY, C_NEXT, C_FREEZE, C_SEED, C_PANIC, C_CLOCK, C_REGROW, C_PROG, C_STING, C_MUTE, C_BREAK, C_DSOLO,
       C_LON, C_LOFF, C_FX, C_ANS, C_GROOVE, C_GNOTE, C_GREC, C_GLEN, C_GMUTE, C_GQ, C_GSET, C_SYNTH, C_SSET, C_LAB };
#define QN 256u                                   /* (0.5: from 64: a story's change posts some 50 values at once) */
static uint32_t q[QN];
static volatile uint32_t q_w, q_r;
static void post(uint32_t c, int a, int b)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return;                                   /* full: dropped (never, at the UI's rate) */
    q[w % QN] = c << 24 | ((uint32_t)a & 0xFFu) << 16 | ((uint32_t)b & 0xFFFFu);
    BARRIER();
    q_w = w + 1;
}
void en_set(int p, int v) { post(C_SET, p, v); }
void en_pool(uint32_t pool) { post(C_POOL, 0, (int)(pool & 0xFFFu)); }
void en_pool_next(uint32_t pool) { post(C_POOL, 1, (int)(pool & 0xFFFu)); }   /* (0.10.32) on the next bar */
void en_play(int on) { post(C_PLAY, on, 0); }
void en_play_tape(int on) { post(C_PLAY, on, 1); }   /* (0.10.14) PLAY's: stopping winds down like a tape, starting winds up */
void en_next(void) { post(C_NEXT, 0, 0); }
void en_freeze(int on) { post(C_FREEZE, on, 0); }
void en_seed(uint32_t s) { post(C_SEED, 0, (int)(s & 0xFFFFu)); }
void en_panic(void) { post(C_PANIC, 0, 0); }
void en_clock(int msg) { post(C_CLOCK, msg, 0); }
void en_regrow(void) { post(C_REGROW, 0, 0); }
void en_mute(uint32_t mask) { post(C_MUTE, 0, (int)(mask & 15u)); }
void en_fx(uint32_t mask) { post(C_FX, 0, (int)(mask & 15u)); }
void en_lead_on(int note, int vel) { post(C_LON, note & 127, vel & 127); }
void en_lead_off(int note) { post(C_LOFF, note & 127, 0); }
void en_answer(int amount) { post(C_ANS, 0, amount < 0 ? 0 : amount > 100 ? 100 : amount); }
void en_groove(int on) { post(C_GROOVE, on ? 1 : 0, 0); }
void en_gnote(int lane, int note, int vel, int on) { post(C_GNOTE, (lane & 7) | (on ? 8 : 0), (note & 127) | (vel & 127) << 7); }
void en_grec(int lane, int cmd) { post(C_GREC, lane & 7, cmd); }
void en_glen(int lane, int beats) { post(C_GLEN, lane & 7, beats < 0 ? 0 : beats > 64 ? 64 : beats); }
void en_gmute(int lane) { post(C_GMUTE, lane & 7, 0); }
void en_gquant(int q) { post(C_GQ, 0, q); }
void en_gquant_lane(int lane, int q) { post(C_GQ, (lane & 7) + 1, q); }
void en_gset(int lane, int what, int v) { post(C_GSET, (lane & 7) | (what & 15) << 3, v); }
void en_synth(int on) { post(C_SYNTH, on ? 1 : 0, 0); }
void en_lab(int rv_half, int tape8) { post(C_LAB, (rv_half ? 1 : 0) | (tape8 ? 2 : 0), 0); }
void en_sset(int what, int v) { post(C_SSET, what, v); }
const char *const EN_MEL_NAME[EN_NMEL] = {"Bells", "Kalimba", "Marimba", "Vibes", "Guitar", "Glass", "Felt piano", "Koto"};   /* (0.8.19: Slide,
                                                  * Music box, Banjo became Guitar, Felt piano, Koto) */
const char *const EN_LEAD_NAME[EN_NLEAD] = {"Kalimba", "Bell", "Flute", "Guitar", "Rhodes", "Violin", "Cello", "Slide", "Piano"};
void en_breakdown(int on) { post(C_BREAK, on ? 1 : 0, 0); }
void en_drum_solo(int on) { post(C_DSOLO, on ? 1 : 0, 0); }
void en_sting(int piece, int k)
{
    if (!prog_parsed)
        prog_parse();
    post(C_STING, (unsigned)(k & 7) < EN_NSTING ? k : 0, piece);   /* (k + 16: stop it, 0.8.2) */   /* (k + 8: join the loop now, 0.8.1) */
}
void en_prog(int piece)
{
    if (!prog_parsed)
        prog_parse();
    post(C_PROG, 0, piece);
}

/* -------------------------------------------------------------- state --- */
volatile uint8_t en_playing, en_frozen, en_ext;
volatile uint8_t en_chord[EN_NPAD], en_chord_root, en_chord_n;
volatile float en_drift, en_pad_level, en_bass_level;
volatile uint8_t en_loop_pos[EN_NLOOP];
volatile int8_t en_loop_note[EN_NLOOP][EN_LOOP_MAX];
volatile float en_loop_glow[EN_NLOOP];
volatile uint8_t en_drum_pos[EN_NDRUM];
volatile uint32_t en_drum_pat[EN_NDRUM];
volatile float en_drum_glow[EN_NDRUM];
volatile uint32_t en_bars;
volatile float en_arc;
volatile uint8_t en_pulse_rest;
volatile uint8_t en_pad_note[EN_NPAD];
volatile float en_pad_amp[EN_NPAD];

static int16_t par[P_NPARAMS];
static float g_semi[EN_GL];                          /* (0.10.6) Groove: each lane's LFO on pitch, now (semitones) */
static uint8_t gsyn_w[EN_GL];
/* (0.10.26) Synth mode's state: its settings (EN_S_*), the clock it follows measured, the arp */
volatile uint8_t en_s_on, en_s_bpm, en_s_arp_step;
volatile int8_t en_s_arp_note = -1;
static uint8_t s_v[EN_S_N] = {0, 45, 70, 30, 20, 40, 50, 0, 1, 0, 3, 1, 60};
static uint8_t s_held[16], s_hvel[16], s_nh;       /* the arp's notes, as pressed */
static int32_t s_aoff = -1;                       /* (the tick its note lets go) */
static uint32_t s_acnt, s_tk_n, s_tk_s0;
static float s_bpmf;
static float g_pump_env;                         /* (0.10.15) Pump's envelope: 1 at a kick, falling */
static float g_pump0, g_pump1;                   /* its duck at the chunk's start and end */
/* (0.10.24, music brief 002) Presence: every voice's tone shifted up by a fixed amount, so the calm acts stay darker
 * than the lively ones, as written. 0 Warm (the sound before: every change below off, the render the same to the bit),
 * 1 Natural (+1.3 octaves: StoryBox's own, no knob), 2 Present (+2) */
static int pres = 1;
static float pres_oct = 1.3f, pres_m = 2.4623f;   /* (octaves, and 2 to that) */
void en_presence(int p)
{
    static const float O[3] = {0.0f, 1.3f, 2.0f};
    pres = p < 0 ? 0 : p > 2 ? 2 : p;
    pres_oct = O[pres];
    pres_m = fm_exp2f(pres_oct);
}
/* (brief 002) the level match, with Presence on: each sound as loud as the others in its role (the instrument check's
 * loudness, within 1.5 dB); with Presence off, all 1 (the sound before) */
static const float LEAD_FIX[EN_NLEAD] = {2.5f, 1.35f, 1.35f, 1.0f, 1.0f, 0.78f, 0.95f, 1.0f, 1.0f};   /* Kalimba Bell Flute Guitar Rhodes Violin Cello Slide
                                                  * Piano */
static const float MEL_FIX[8] = {1.1f, 1.5f, 1.95f, 1.4f, 1.45f, 1.3f, 1.0f, 0.78f};    /* Bells Kalimba Marimba Vibes Guitar Glass Felt Koto */
static const float PAD_FIX[4] = {1.0f, 1.4f, 0.68f, 1.0f};                               /* Rhodes Voices Strings Organ */
static const float SYN_FIX[12] = {1.0f, 0.85f, 1.0f, 1.25f, 1.0f, 0.8f, 0.92f, 0.92f, 1.0f, 0.75f, 1.0f, 1.0f};   /* (-, Square ..
                                                  * Choir) */
static int8_t g_dj;                              /* (0.10.15) PRESETS's DJ filter: -50 low-pass .. 0 off .. 50 high-pass */
static volatile int8_t s_dj;                     /* (0.10.23) the story's (its PRESETS), the same */
void en_story_dj(int v) { s_dj = (int8_t)(v < -50 ? -50 : v > 50 ? 50 : v); }
static uint8_t g_pump;                           /* ALGORITHM's Pump, 0 .. 100 */
static uint8_t g_lfx[EN_GL][4] = {{50, 50, 0, 0}, {50, 50, 0, 0}, {50, 50, 0, 0}, {50, 50, 0, 0}, {50, 50, 0, 0}};   /* (0.10.15)
                                                  * each lane's Echo, Space, Grit, Wobble */                        /* and each lane's synth: 0 its own instrument, 1 Saw, 2 Square, 3 PWM */
static void syn_on(int l, int note, float vel);
static void syn_off(int l, int note);
static void syn_all_off(void);
static void g_setting(int l, int what, int v);
static uint32_t pool = 0xAADu;                  /* Ionian until told */
static int nsteps, steps[12];                   /* the scale */
static float energy;                            /* Energy, -1 (calm) .. 0 (as the act has it) .. +1 (full) */
static float lead_vol, lead_tone = 0.5f, lead_glide_t;   /* the lead's level, tone, glide (s; 0 none) */
static float lv_rs = 0.3f, lv_es = 0.33f;     /* (0.8) a lead voice's reverb and echo sends: the player's lead's;
                                                 * the one-shots', their Space and Echo while they render */
static void lead_note_on(int key, int vel);
static void lead_note_off(int key);
static void call_on(int key, int vel);
static void theme_fire(const char *t, int mv);
static int theme_busy(void);
static uint8_t th_join;                          /* (0.8.1) a theme: 0 waits for the loop's start (the next bar
                                                  * without a progression); 1 joins now, where the loop is */
static void theme_stop(void);
static void theme_bar(void);
static void call_off(int key);
static void ans_stop(void);
static void ans_beat(void);
static float ans_amt;                            /* the answer: 0 off .. 1 free (StoryBox 0.6) */
#define NLEAD 3
#define KS_N 1024
#define TH_PARTS_KS 2                            /* (= TH_PARTS: a theme's parts, each its own string) */                               /* the guitar's string: up to 1024 samples (down to 43 Hz) */
typedef struct {
    float cph, cph2, mph, mph2, inc, inc_t, amp, amp2, att, idx, idx2, rel;   /* 2: the twin, or the piano's tine */
    float blp, bhp, chiff, vt;                  /* the flute's breath filter, its chiff, the time since the note began (s) */
    float ksl, kslp;                            /* the guitar: its string's length (samples), the loop's low-pass state */
    int ksw;                                    /* and where it writes */
    uint8_t on, held, key, note;                /* key: the note asked for (its note off), note: the one played */
} lead_t;
static lead_t lead[NLEAD];
/* StoryBox performance: the layers' mutes, each layer's gain gliding to 0 or 1 (mg: pad, bells, bass, pulse); the
 * breakdown (bd_req: asked for, from the next bar; bd_ret: 1 asked to come back, 2 this bar is the fill) */
static uint32_t mute_mask, fx_mask;
static int rb_held, ts, fz;   /* (0.8.16) ts: Tape Stop 1 slowing, 2 stopped (the ring held: Scratch moves the
                               * record), 3 starting again; fz: Cloud holding the ring */
static float fz_at;   /* the punch-ins' ring held */
static float mg[4] = {1.0f, 1.0f, 1.0f, 1.0f};
static uint8_t bd, bd_req, bd_ret;
static uint8_t ds, ds_req, ds_ret;               /* (0.8.13) the drum solo: on (from the next bar), asked, coming back
                                                  * (1 asked, 2 this bar the fill) */
volatile uint8_t en_ds;                          /* (UI) 0 off, 1 soloing, 2 starting or ending */
volatile uint8_t en_bd;
/* (0.10.32) the bass and the drums leave and come back by density, not by volume (an idea from DUBPLATE's arranger,
 * written afresh): leaving, a part plays only its quarter notes for a bar (the drums' hats only its first half: the
 * half bar before it goes, kick and snare), then nothing; coming back the same way, quarters then all. Notes keep their
 * tails. A drop (the breakdown's end, the drum solo's) or PLAY brings them back at once. dn: 2 all, 1 quarters, 0 out
 * ([0] the bass, [1] the drums); dn_late: thinned too near the bar's end, so a bar more of quarters; lv_out: its level
 * turned to 0 while playing, held until it has gone */
static uint8_t dn[2] = {2, 2}, dn_late[2], lv_out[2];
#define DN_Q (bar_pos % 4 == 0)
#define DR_ON (dn[1] == 2 || (dn[1] == 1 && DN_Q))
#define DR_HAT (dn[1] == 2 || (dn[1] == 1 && DN_Q && bar_pos < en_bar_len / 2))
#define BS_ON (dn[0] == 2 || (dn[0] == 1 && DN_Q))
static uint8_t bs_q;                             /* the bass thinned: sounding, a quarter note's first sixteenth */
static uint32_t pool_next;                       /* (0.10.32) a new act's scale, on the next bar (0 none) */
/* StoryBox: a named chord in play (chord_x): its tones and its bass (-1: the root), absolute pitch classes */
static int chord_x, x_pcs[4], x_n, x_bass = -1;
static float tension;                           /* Tension, 0..1 */
static int deg;                                 /* the chord's scale degree */
static int chord_pcs[4], chord_nt;
static float tunefac = 1.0f;
static uint32_t rng = 0x9E3779B9u;

static uint32_t rnd(void)                       /* Marsaglia's xorshift (Xorshift RNGs, 2003): shifts 13, 17, 5 */
{
    uint32_t x = rng;
    x = x ^ (x << 13);
    x = x ^ (x >> 17);
    rng = x ^ (x << 5);
    return rng;
}
static float frand(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }
static int irand(int n) { return n > 0 ? (int)((rnd() >> 8) % (uint32_t)n) : 0; }

static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (par[P_MIDI])
        en_midi_out(st, d1, d2);
}

static float mtof(float n) { return 440.0f * tunefac * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }

/* a sine table: 1024 points a turn, plus one */
#define SN 1024
static int16_t sint[SN + 1];                    /* (0.10.28: 16-bit, half the RAM; its steps ~96 dB down) */
static inline float sine(float ph)              /* ph in turns, any value >= 0 */
{
    float x = (ph - (float)(int)ph) * (float)SN;
    int i = (int)x;
    float f = x - (float)i, a = (float)sint[i];
    return (a + ((float)sint[i + 1] - a) * f) * (1.0f / 32767.0f);
}

/* ------------------------------------------------- slow random motion --- */
#define NMOD 9                                  /* 0..5 the pads', 6..8 the echo's */
#define NMOD_PAD 6
static struct {
    float v, tgt, rate;
    uint32_t left;                              /* samples until a new target */
} mod[NMOD];

static void mods_step(uint32_t n)
{
    int i;
    for (i = 0; i < NMOD; i++) {
        if (mod[i].left <= n) {
            float secs = 7.0f + 33.0f * frand();
            mod[i].tgt = frand() * 2.0f - 1.0f;
            mod[i].left = (uint32_t)(secs * EN_SR);
            mod[i].rate = (float)n / (secs * EN_SR * 0.5f);
        } else {
            mod[i].left -= n;
        }
        mod[i].v += (mod[i].tgt - mod[i].v) * fm_minf(mod[i].rate, 1.0f);
    }
}
static float motion;                            /* 0..1: Motion */

/* ---------------------------------------------------------------- pad --- */
/* Breathing voices, as the sung tape loops of Music for Airports' "2/1": each voice swells in, hangs
 * and fades on its own cycle (unequal lengths, set by Swell), taking its note of the chord as it
 * starts, so the chord forms and dissolves rather than sitting there. The timbre: two saws a few
 * cents apart through two formant band-passes, a vowel that Bright moves from "oo" through "ah" to
 * "eh", with a little of the first formant's low-pass for body. */
typedef struct {
    float ph[2], inc[2];
    float note, target;                         /* MIDI: the note of this breath, the next one's */
    float t, rate, peak, amp;                   /* t 0..1 through the breath, per 32 samples */
    float ic[4];                                /* the two filters' states */
    float c1[4], c2[4];                         /* their coefficients: a1, a2, a3, k */
    float vib, pan;
    float hf;                                   /* a handoff's fade: 1 normal */
    uint8_t midi_note, hand;                    /* hand: 1 fading out of the old key, 2 into the new */
    uint8_t voices;                             /* this breath's colour: 0 Rhodes, 1 Voices */
    uint8_t gn;                                 /* (0.10.5) Groove's Pad lane: the note this voice holds (+1), 0 free */
    float gg;                                   /* and its gate: hf follows it */
    float tk, tph;                              /* (0.10.24, Presence) the Rhodes' tink: its level, its phase */
    uint32_t gage;                              /* when it was struck (the oldest is taken when all four are held) */
} pad_t;
static pad_t pad[EN_NPAD];
static float pad_gate, pad_gain, pad_vol, bright, swell;
static const float PAD_PAN[EN_NPAD] = {-0.55f, -0.18f, 0.18f, 0.55f};
static const float BREATH[EN_NPAD] = {1.0f, 1.21f, 1.43f, 1.67f};    /* unequal cycles, as 2/1's 12..20 s loops */
static const float START_T[EN_NPAD] = {0.0f, 0.9f, 0.82f, 0.95f};    /* the first breaths overlap */
static const float VOWEL[4][2] = {{320.0f, 800.0f}, {480.0f, 900.0f}, {730.0f, 1090.0f}, {530.0f, 1840.0f}};
static float arcm;                              /* the slow arc, -1 sparse .. +1 full, times Motion */

static float breath(float t)                    /* rise, hang, fall, a short rest */
{
    if (t < 0.4f)
        return 0.5f - 0.5f * fm_cosf(FM_PI * t * 2.5f);
    if (t < 0.55f)
        return 1.0f;
    if (t < 0.9f)
        return 0.5f + 0.5f * fm_cosf(FM_PI * (t - 0.55f) * (1.0f / 0.35f));
    return 0.0f;
}

static void svf_coefs(float *c, float f, float k)
{
    float g = fm_tanf(FM_PI * fm_clampf(f, 40.0f, 16000.0f) * (1.0f / EN_SR));
    c[0] = 1.0f / (1.0f + g * (g + k));
    c[1] = g * c[0];
    c[2] = g * c[1];
    c[3] = k;
}

static void midi(uint32_t st, uint32_t d1, uint32_t d2);
static uint8_t pad_bed = 0;                     /* (0.9) under the horns, the pad goes on breathing, softer, in the colour it
                                                  * had before them (Rhodes at first) */
static int pad_tone(void) { return par[P_PADTONE] == 4 ? pad_bed : par[P_PADTONE]; }
static void pad_breathe(pad_t *v, int i)        /* a new breath: its length, its strength, its note */
{
    float secs = (4.0f + 0.12f * swell) * BREATH[i] * (0.85f + 0.3f * frand());
    v->rate = 32.0f / (secs * EN_SR);
    v->peak = 0.6f + 0.4f * frand();
    if (en_playing && v->midi_note)
        midi(0x80, v->midi_note, 0);
    v->note = v->target;
    v->voices = (uint8_t)pad_tone();
    v->midi_note = (uint8_t)v->target;
    if (en_playing)
        midi(0x90, v->midi_note, (uint32_t)(50.0f + 40.0f * v->peak));
}

/* a new key (piece, root, scale): the voices still singing the old one fade out in about a second and
 * breathe again on the new chord; a voice at rest just takes its new note. Chord drift doesn't do
 * this: there the old notes are meant to hang over */
#define HAND_STEP (32.0f / (1.0f * EN_SR))
static void pad_handoff(void)
{
    int i;
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        if (v->amp > 0.002f && ((float)v->midi_note != v->target || v->voices != pad_tone()))
            v->hand = 1;
        else if (!v->hand)
            v->note = v->target;
    }
}

/* a chord change: a voice singing a note the new chord doesn't have fades out in about a second and
 * breathes in on its new note; a voice on a shared note holds it to the end of its breath */
static void pad_leave(void)
{
    int i, k;
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        int pc = v->midi_note % 12, shared = 0;
        for (k = 0; k < chord_nt; k++)
            shared |= chord_pcs[k] == pc;
        if (v->amp > 0.002f && !shared && !v->hand)
            v->hand = 1;
        else if (v->amp <= 0.002f && !v->hand)
            v->note = v->target;
    }
}

static void pad_coefs(pad_t *v, int i)          /* every 32 samples: the breath, pitch, the vowel */
{
    float f, vw, f1, f2;
    int a;
    if (en_g_on) {                              /* (0.10.5) Groove: held as played, no breaths, no handoffs */
        v->hand = 0;
        v->hf += (v->gg - v->hf) * (v->gg > v->hf ? 0.3f : 0.004f);
    } else if (v->hand == 1) {                  /* out of the old key */
        v->hf -= HAND_STEP;
        if (v->hf <= 0.0f) {
            v->hf = 0.0f;
            v->hand = 2;
            v->t = 0.15f;                       /* a breath already rising, on the new chord */
            pad_breathe(v, i);
        }
    } else if (v->hand == 2) {                  /* into the new */
        v->hf += HAND_STEP * 0.6f;
        if (v->hf >= 1.0f) {
            v->hf = 1.0f;
            v->hand = 0;
        }
    }
    if (!en_g_on) {
        v->t += v->rate;
        if (v->t >= 1.0f) {
            v->t -= 1.0f;
            pad_breathe(v, i);
        }
    }
    v->vib += (4.6f + 0.4f * (float)i) * 32.0f / EN_SR;
    if (v->vib >= 1.0f)
        v->vib -= 1.0f;
    f = mtof(v->note + 0.08f * motion * mod[i].v + (en_g_on ? g_semi[0] : 0.0f));                          /* a slow drift, as tape */
    v->inc[0] = f * 0.99856f * (1.0f / EN_SR);  /* -2.5 and +2.5 cents */
    v->inc[1] = f * 1.00144f * (1.0f / EN_SR);
    vw = fm_clampf((float)bright * 0.01f + 0.25f * arcm + 0.2f * motion * mod[(i + 2) % NMOD_PAD].v, 0.0f, 1.0f) * 2.999f;
    a = (int)vw;
    vw -= (float)a;
    f1 = VOWEL[a][0] + (VOWEL[a + 1][0] - VOWEL[a][0]) * vw;
    f2 = VOWEL[a][1] + (VOWEL[a + 1][1] - VOWEL[a][1]) * vw;
    svf_coefs(v->c1, f1 * (1.0f + 0.03f * (float)i), 0.45f);
    svf_coefs(v->c2, f2 * (1.0f - 0.02f * (float)i), 0.3f);
}

static inline float blep_saw(float t, float dt)
{
    float y = 2.0f * t - 1.0f;
    if (t < dt) {
        float x = t / dt;
        y -= x + x - x * x - 1.0f;
    } else if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        y -= x * x + x + x + 1.0f;
    }
    return y;
}

/* ------------------------------------------------------------------ bass --- */
static struct {
    float ph, inc, note, target, amp;
    float pluck, lp;                             /* StoryBox: the upright's pluck (1, fading), the synth's filter */
    float thump, tk;                             /* (0.9, Argo 3) Thump: its note's swell (struck by the kick, fading),
                                                  * its knock (the pitch's drop) */
    uint8_t midi_note, rest;                    /* rest: sitting this chord out */
} bass;
static float bass_vol, glide_k = 1.0f / (0.25f * EN_SR);      /* glide_k: 1 / the glide's time in samples */
static void acid_gen(void);
static void acid_step(void);

/* ----------------------------------------------------------------- bells --- */
#define NBELL 6
typedef struct {
    float cph, mph, cinc, minc, amp, adec, idx, idec, att, gl, gr;
    float sl, sv;                                /* StoryBox: the slide's glide (x pitch, toward 1) and time */
    int32_t wait;
    uint8_t on, note, loop, sting;               /* sting: StoryBox's, at its own level (not the bells'), ringing long */
    uint8_t mel;                                 /* StoryBox: its instrument (MEL) */
    float f0, mc[8], mr2[8], my1[8], my2[8], ma[8], mt60[8], nz, nzd, nzs;   /* (0.8.17) its modes, its knock */
    float ks_L, ks_G, ks_br, ks_s, ks_b[4], ks_bend;   /* (0.8.19) a plucked string's: its loop, its loss, its body */
    int ks_w;
} bell_t;
static bell_t bell[NBELL];
/* (0.8.24) the render past 90 % of its time (fm1-base's APP_OVERLOAD: Bluetooth's encoding shares the audio's
 * interrupt; an act's change, both acts ringing): for 3 s the melody's voices keep their four strongest modes, the
 * drums skip the room */
static int32_t lite_left;
void en_overload(void) { lite_left = (int32_t)(3.0f * EN_SR); }
/* StoryBox: the melody's instruments (0.8.17: the bells' Bell tone, each instrument's ring (x the bells'), a soft
 * attack (0: the bells'), an octave up, a tremolo; ratio, idx, idx_t: the old FM's, unused now, the modes in INST) */
static const struct {
    float ratio, idx, idx_t, dec, atk;
    int8_t oct;
    uint8_t trem;
} MEL[EN_NMEL] = {
    {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0},        /* bells */
    {5.4f, 1.4f, 0.07f, 0.55f, 0.0f, 0, 0},      /* kalimba: a tick, a round body */
    {4.0f, 1.1f, 0.025f, 0.28f, 0.0f, 0, 0},     /* marimba: short and woody */
    {4.0f, 0.22f, 0.05f, 1.7f, 0.0f, 0, 1},      /* vibes: pure and long, a mallet's tick, the motor's shimmer */
    {1.0f, 1.5f, 0.45f, 1.0f, 0.0f, 0, 0},       /* (0.8.19) guitar: nylon strings, fingerpicked (a plucked string) */
    {1.0f, 0.25f, 0.6f, 1.4f, 0.0003f, 0, 0},    /* glass: pure, swelling in */
    {3.5f, 2.2f, 0.6f, 1.5f, 0.004f, 0, 0},      /* (0.8.19) felt piano: soft hammers, long strings */
    {1.0f, 2.8f, 0.11f, 1.3f, 0.0f, 0, 0},       /* (0.8.19) koto: silk strings, plucked bright, some notes pressed up */
};
static const float MEL_GAIN[EN_NMEL] = {1.3f, 1.3f, 1.1f, 1.2f, 0.95f, 1.05f, 1.15f, 4.0f};   /* (the banjo softer; 0.8.17:
                                                  * the modal instruments as loud as the FM ones were) */
static float mel_trem, mel_vib;
static int bell_sting_now;                       /* (sting_fire: its notes are always bells) */
static float bell_vol, btone;
static int8_t loop_note[EN_NLOOP][EN_LOOP_MAX];
static uint8_t loop_vel[EN_NLOOP][EN_LOOP_MAX], loop_pos[EN_NLOOP];
static const uint8_t LOOP_BASE[EN_NLOOP] = {72, 67, 79, 62};     /* each loop's register */
static const float LOOP_PAN[EN_NLOOP] = {-0.6f, 0.35f, 0.7f, -0.25f};
static const float RATIO[5] = {1.0f, 2.0f, 3.0f, 3.5f, 4.77f};

/* ----------------------------------------------------------------- pulse --- */
typedef struct {
    float ph, inc, inc_end, amp, adec, idx, x1, x2, att, mph[6], pend;
    int32_t wait;                               /* swing: samples until a hit that waits (pend: its velocity) */
    uint8_t on, note;
} drum_t;
static drum_t drum[EN_NDRUM];
static uint8_t drum_pos[EN_NDRUM];
static uint32_t drum_pat[EN_NDRUM];
static uint8_t drum_n[EN_NDRUM] = {16, 12, 7};  /* StoryBox: each pulse's cycle (the thump's is the bar) */
static void snare_fire(float vel);             /* the backbeat kit's snare (below) */
static void ride_fire(float vel);              /* (0.8.18) the ride, the shaker, the toms (below) */
static void shaker_fire(float vel);
static void tom_fire(float vel, float f);
static int32_t ride_wait, shk_wait, tom_wait, agb_wait;
static float agb_pend;
static int agb_tone;
static void agogo_fire(int hi, float vel);   /* (0.8.20) Highlife's bell (below) */
static void perc_fire(int pc, float vel);     /* (0.10.22) a percussion sound (PERC) */

/* (0.10.22, music brief 001) Kits are sounds, Styles are patterns. par[P_KIT] is the act's Style (its patterns, its feel,
 * which percussion they call: the values as ever, so every act keeps its own); a Kit is the drums' sounds, one row of
 * DKIT, data, not code. A story's Style brings its kit (STYLE_KIT); Groove picks its own (g_dkit). */
enum { KIT_SOFT, KIT_LIVE, KIT_JAZZ, KIT_DANCE, KIT_DUSTY };
const char *const EN_KIT_NAME[EN_NKIT] = {"Soft", "Live", "Jazz", "Dance", "Dusty"};
enum { SN_HEAD, SN_BRUSH, SN_CLAP };            /* the snare: head and wires; a brush's swish; a clap and the body */
typedef struct {
    float k_start, k_t60, k_click, k_drive, k_out, k_tune, k_m2, k_clp, k_ct;   /* kick: the beater's pitch (x the
                                                  * skin's), T60 s, the click, drive, out, tuning (semitones), its second
                                                  * mode, the click's brightness and T60 */
    uint8_t s_type;
    float s_f1, s_wt, s_ht, s_head, s_wire, s_crack, s_wlp, s_bdep;   /* snare: body Hz, wires' T60, head's T60, head and
                                                  * wires and crack, the wires' band, the clap bursts' depth */
    int16_t s_bgap, s_blen;                      /* the bursts' gap and length (samples; 0 none) */
    uint8_t h_brush;
    float h_closed, h_open, h_f, h_metal, h_rate, h_lvl;   /* hats: a brush; closed and open T60 (open 0: the Hats
                                                  * knob's), the high-pass (x Hats), metal vs noise, the metal's pitch,
                                                  * level */
    float r_wash, r_bell, r_rate;                 /* ride: the wash's T60, the bell, the metal's pitch */
    float sh_dec, sh_lp;                          /* shaker: T60, the beads' band */
    float t_scale, t_dec, t_skin, t_drop, t_drive;   /* toms: tuning (x), T60, the skin's noise, the pitch's fall, drive */
    uint8_t perc[2];                              /* the two percussion sounds (PERC) */
    uint8_t dusty, crackle;                       /* bus: a sampler's (held, fewer bits, darker, saturated); a record's */
    float b_rate, b_bits, b_lp, b_drive, b_out, room, gain;   /* (b_rate 0: not held; b_bits 0: all of them) */
} dkit_t;
enum { PC_AGOGO_LO, PC_AGOGO_HI, PC_WOOD, PC_CROSS, PC_RIM, PC_TAMB, PC_CLAP, PC_COWBELL, PC_RIDEBELL, PC_SNAP, EN_NPC };
static const dkit_t DKIT[EN_NKIT] = {
    /* Soft: calm acts, sleep. A felted kick, round and short-clicked; a soft snare; dark, quiet hats; low soft toms;
     * a wood block; clean */
    {1.6f, 0.3f, 0.03f, 1.0f, 0.95f, -2.0f, 0.2f, 0.12f, 0.002f,
     SN_HEAD, 185.0f, 0.15f, 0.1f, 0.7f, 0.7f, 0.25f, 0.4f, 0.0f, 0, 0,
     0, 0.14f, 0.0f, 0.42f, 0.25f, 1.5f, 0.55f, 1.6f, 0.22f, 2.3f, 0.07f, 0.55f,
     0.8f, 0.3f, 0.12f, 1.25f, 1.1f, {PC_WOOD, PC_CROSS}, 0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.5f, 1.6f},
    /* Live (from Backbeat): a played kit in a room. A tight beater's click, a bright snare, real hats, ringing toms
     * tuned to the chord; a rim and a tambourine; a little dust */
    {2.6f, 0.38f, 0.4f, 2.2f, 0.6f, 0.0f, 0.35f, 0.6f, 0.006f,
     SN_HEAD, 185.0f, 0.24f, 0.1f, 0.6f, 1.1f, 0.6f, 0.62f, 0.0f, 0, 0,
     0, 0.065f, 0.0f, 1.08f, 0.7f, 1.7f, 1.0f, 1.9f, 0.22f, 2.3f, 0.055f, 0.7f,
     1.0f, 0.55f, 0.3f, 1.5f, 1.3f, {PC_RIM, PC_TAMB}, 1, 0, 32000.0f, 4096.0f, 0.78f, 1.3f, 0.74f, 0.32f, 1.44f},
    /* Jazz (Brushes and Lounge): brushes and the ride. A small kick, a brush's swish (Lounge's Style its cross-
     * stick), the ride leading; high jazz toms; a cross-stick and the ride's bell; clean */
    {1.4f, 0.18f, 0.06f, 1.2f, 0.85f, 12.0f, 0.5f, 0.3f, 0.003f,
     SN_BRUSH, 185.0f, 0.22f, 0.06f, 0.35f, 1.0f, 0.1f, 0.2f, 0.0f, 0, 0,
     1, 0.25f, 0.38f, 1.0f, 0.55f, 1.7f, 1.0f, 2.4f, 0.3f, 2.3f, 0.09f, 0.5f,
     1.6f, 0.45f, 0.2f, 1.2f, 1.0f, {PC_CROSS, PC_RIDEBELL}, 0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.5f, 1.55f},
    /* Dance (from Bright): four on the floor. A 909's long sweep and hard click, a clap over the body, bright crisp
     * hats, synthetic toms; a clap and a cowbell; clean, punchy */
    {5.0f, 0.85f, 0.5f, 3.2f, 0.45f, -4.0f, 0.15f, 0.9f, 0.014f,
     SN_CLAP, 200.0f, 0.16f, 0.08f, 0.3f, 1.0f, 0.5f, 0.75f, 1.1f, 370, 1100,
     0, 0.022f, 0.0f, 1.6f, 0.4f, 2.0f, 1.2f, 1.0f, 0.15f, 2.8f, 0.04f, 0.85f,
     1.25f, 0.28f, 0.0f, 2.2f, 1.6f, {PC_CLAP, PC_COWBELL}, 0, 0, 0.0f, 0.0f, 1.0f, 1.25f, 0.8f, 0.2f, 1.2f},
    /* Dusty (from Boom bap): an SP-1200's boom bap. A big driven kick, a fat crack and a clap layered in, the hats
     * dark and crunched; low chunky toms; a snap and a rimshot; 22 kHz, 12 bits, saturated, a record's crackle */
    {2.9f, 0.7f, 0.45f, 2.6f, 0.62f, 0.0f, 0.35f, 0.3f, 0.008f,
     SN_HEAD, 172.0f, 0.34f, 0.16f, 0.85f, 1.25f, 0.8f, 0.55f, 0.8f, 450, 900,
     0, 0.09f, 0.0f, 0.75f, 0.7f, 1.4f, 1.1f, 1.2f, 0.22f, 2.3f, 0.05f, 0.6f,
     0.7f, 0.25f, 0.35f, 1.3f, 1.8f, {PC_SNAP, PC_RIM}, 1, 1, 22050.0f, 2048.0f, 0.5f, 2.1f, 0.58f, 0.22f, 1.3f},
};
/* the styles' kits: 0 Soft, 1 Backbeat, 2 Brushes, 3 Lounge, 4 Four on the floor (Bright), 5 Highlife, 6 Boom bap */
static const uint8_t STYLE_KIT[7] = {KIT_SOFT, KIT_LIVE, KIT_JAZZ, KIT_JAZZ, KIT_DANCE, KIT_LIVE, KIT_DUSTY};
static int8_t g_dkit = -1;                       /* Groove's own kit (-1: its Style's) */
int en_style_kit(int style) { return STYLE_KIT[style >= 0 && style <= 6 ? style : 0]; }
static const dkit_t *dk_now(void)
{
    const int st = par[P_KIT] >= 0 && par[P_KIT] <= 6 ? par[P_KIT] : 0;
    return &DKIT[en_g_on && g_dkit >= 0 ? g_dkit : STYLE_KIT[st]];
}
static float ride_pend, shk_pend, tom_pend, tom_pf;
static uint8_t fill_tom;                         /* (0.8.18) this bar's fill on the toms */
static float pulse_vol, swing, hat_f = 0.9f, hat_open = 0.42f;
static float step_len, pulse_left;               /* a sixteenth, in samples; to the next MIDI clock pulse */
static uint32_t noise = 22222u;
static const uint8_t DRUM_KMAX[EN_NDRUM] = {5, 7, 3};
static const uint8_t DRUM_GM[EN_NDRUM] = {36, 42, 46};          /* kick, closed hat, open hat */

/* ------------------------------------------------------------------ space --- */
static float echo_send, rev_send, echo_len, echo_len_t, echo_fb = 0.55f;
static float rev_in_gain = 1.0f;                /* falls to 0 while frozen */

/* -------------------------------------------------------------- harmony --- */
static void scale_set(void)
{
    nsteps = en_scale(pool, steps);
}

static int bell_note(int l, int off)            /* a loop slot's note, from the chord's degree */
{
    int d = deg + off, oct = d / nsteps, s = steps[d % nsteps], base, root = par[P_ROOT], n;
    base = LOOP_BASE[l] - ((LOOP_BASE[l] - root) % 12 + 12) % 12;   /* the root at or below the register */
    n = base + s + 12 * oct + 12 * par[P_BOCT];
    while (n > 103)
        n -= 12;
    while (n < 36)
        n += 12;
    if (chord_x) {                              /* a named chord: a scale note a semitone from one of its tones bends to it */
        int pc = n % 12, i, in = 0;
        for (i = 0; i < chord_nt; i++)
            in |= chord_pcs[i] == pc;
        for (i = 0; i < chord_nt && !in; i++)
            if ((chord_pcs[i] - pc + 12) % 12 == 1 || (pc - chord_pcs[i] + 12) % 12 == 1) {
                n += (chord_pcs[i] - pc + 12) % 12 == 1 ? 1 : -1;
                in = 1;
            }
    }
    if (tension > 0.0f && frand() < tension * 0.45f)   /* Tension: a semitone off */
        n += frand() < 0.5f ? 1 : -1;
    return n;
}

static void pad_retarget(void)                  /* the chord's tones to the four voices */
{
    int from[4], to[4], i;
    if (chord_x) {
        for (i = 0; i < x_n; i++)
            chord_pcs[i] = x_pcs[i];
        chord_nt = x_n;
    } else {
        chord_nt = en_chord_tones(pool, par[P_ROOT], deg, chord_pcs);
    }
    if (tension > 0.45f) {                      /* Tension: a flat ninth in the chord, then a tritone too */
        int b9 = (chord_pcs[0] + 1) % 12, tt = (chord_pcs[0] + 6) % 12;
        if (chord_nt < 4)
            chord_pcs[chord_nt++] = b9;
        else
            chord_pcs[3] = b9;
        if (tension > 0.75f)
            chord_pcs[2] = tt;
    }
    for (i = 0; i < EN_NPAD; i++)
        from[i] = (int)(pad[i].target + 0.5f);
    en_voice_lead(from, chord_pcs, chord_nt, to, 48, 77);
    for (i = 0; i < EN_NPAD; i++) {             /* each voice takes its note at its next breath */
        pad[i].target = (float)to[i];
        en_chord[i] = (uint8_t)to[i];
    }
    en_chord_root = (uint8_t)chord_pcs[0];
    en_chord_n = (uint8_t)chord_nt;
}

static int bass_pc(void)                        /* the chord's bass: a slash chord's, else its root; Tension leans on the b2 */
{
    int pc = chord_x && x_bass >= 0 ? x_bass : chord_pcs[0];
    if (tension > 0.6f && frand() < (tension - 0.6f) * 1.5f)
        pc = (pc + 1) % 12;
    return pc;
}

static void bass_to(int pc)
{
    int n = 36 + pc % 12;                        /* C2..B2 (the Sub an octave down, in render_bass) */
    if (n != bass.midi_note) {
        bass.pluck = 1.0f;                       /* (the upright: plucked anew) */
        bass.thump = fm_maxf(bass.thump, 0.85f); /* (Thump: struck anew) */
        bass.tk = 1.0f;
    }
    bass.target = (float)n;
    if (en_playing && bass.midi_note != n) {
        midi(0x82, bass.midi_note, 0);
        midi(0x92, (uint32_t)n, 80);
    }
    bass.midi_note = (uint8_t)n;
}

static float drift_left, drift_total, evolve;   /* evolve: Evolve, 0..1 */
static uint8_t change_pending, fifth_done;

static void drift_reset(void)
{
    drift_total = drift_secs(par[P_DRIFT]) * (0.7f + 0.6f * frand()) * EN_SR;
    drift_left = drift_total;
    fifth_done = 0;
}

/* StoryBox: the progression the act follows (prog_cur, -1 none), its step, and the bars left on it */
static int prog_cur = -1, prog_i, prog_left, prog_total = 1;   /* (prog_total: the step's bars, for its progress) */
static float freedom = 1.0f;                    /* Freedom, 0..1 */
volatile int8_t en_prog_step = -1;
static void chord_to(int i);
static int prog_on(void) { return prog_cur >= 0 && prog_n[prog_cur] && freedom < 0.995f; }
/* (0.8.6, the Acts page) the playing progression's steps: how many; step i's bars and its chord's name, as written
 * (moved with Root; a degree's chord built on the scale now, in thirds) */
int en_prog_steps(void) { return prog_cur >= 0 ? prog_n[prog_cur] : 0; }
int en_prog_label(int i, char *buf)
{
    int pcs[5], n = 0, k;
    buf[0] = 0;
    if (prog_cur < 0 || i < 0 || i >= prog_n[prog_cur])
        return 0;
    if (prog_deg[prog_cur][i] < 0) {
        int q = prog_q[prog_cur][i], r = (par[P_ROOT] + prog_off[prog_cur][i]) % 12;
        pcs[n++] = r;
        for (k = 0; k < 4 && QUAL_IV[q][k] != 0xFF; k++)
            pcs[n++] = (r + QUAL_IV[q][k]) % 12;
        en_chord_name(pcs, n, buf);
        if (prog_bass[prog_cur][i] >= 0) {       /* (its bass: "/F#") */
            static const char *const NM[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
            const char *b = NM[(par[P_ROOT] + prog_bass[prog_cur][i]) % 12];
            char *e = buf;
            while (*e)
                e++;
            *e++ = '/';
            while (*b)
                *e++ = *b++;
            *e = 0;
        }
    } else if (nsteps >= 5) {
        int d = prog_deg[prog_cur][i] % nsteps, nt = nsteps == 7 ? 4 : 3;
        pcs[n++] = (par[P_ROOT] + steps[d]) % 12;
        for (k = 0; k < nt; k++)
            pcs[n++] = (par[P_ROOT] + steps[(d + 2 * k) % nsteps]) % 12;
        en_chord_name(pcs, n, buf);
    }
    return prog_bars[prog_cur][i];
}
static float freedom_eff(void) { return freedom * (1.0f - 0.008f * (float)par[P_GROOVE]); }   /* Structure: as written */

static void chord_named(int off, int q, int bass)   /* a named chord, off semitones above the key (Root) */
{
    int i, r = (par[P_ROOT] + off) % 12, best = 0, bd = 99;
    x_n = 0;
    for (i = 0; i < 4 && QUAL_IV[q][i] != 0xFF; i++)
        x_pcs[x_n++] = (r + QUAL_IV[q][i]) % 12;
    x_bass = bass >= 0 ? (par[P_ROOT] + bass) % 12 : -1;
    for (i = 0; i < nsteps; i++) {              /* the bells' degree: the scale's note nearest the root */
        int d = ((par[P_ROOT] + steps[i]) % 12 - r + 12) % 12;
        d = d > 6 ? 12 - d : d;
        if (d < bd)
            bd = d, best = i;
    }
    chord_x = 1;
    chord_to(best);
}

/* (0.8) a refrain on the bells over a chord of the progression: Fast and Slow's Dream, over D6, D D D B A as Zach
 * played it (a beat and a half in, twice in the chord's four bars), soft and far */
static void bell_voice(int l, int n, float vel, int32_t wait);
/* (0.8.1) where the progression's loop is: sixteenths since its first chord (-1: no progression), and its length in
 * bars; the Perform page shows it, a one-shot joins it */
static int32_t loop16 = -1;
volatile int16_t en_loop_bar = -1, en_loop_bars, en_loop_beat = -1;
static int16_t rf_t = -1;                        /* sixteenths since it began (-1: none) */
static const struct { uint8_t piece, step, n; int8_t ev[12][2]; } REFRAIN = {
    4 * EN_NACT + 1, 0, 10,
    {{74, 8}, {74, 10}, {74, 12}, {71, 16}, {69, 20}, {74, 32}, {74, 34}, {74, 36}, {71, 40}, {69, 44}},
};
static void refrain_tick(void)                   /* each sixteenth (tick) */
{
    int i;
    if (rf_t < 0)
        return;
    for (i = 0; i < REFRAIN.n; i++)
        if (REFRAIN.ev[i][1] == rf_t)
            bell_voice(0, REFRAIN.ev[i][0] + 12 * par[P_BOCT], i % 5 == 4 ? 0.62f : 0.5f, 0);
    if (++rf_t > 60)
        rf_t = -1;
}

static void prog_advance(void)                  /* the next step, on a bar: as written, or (with Freedom) a variation */
{
    int d, b;
    prog_i = prog_i + 1 >= prog_n[prog_cur] || prog_i < 0 ? 0 : prog_i + 1;
    if (prog_cur == REFRAIN.piece && prog_i == REFRAIN.step && !bd)
        rf_t = 0;                                /* (0.8: the refrain, from this bar) */
    if (prog_i == 0)
        loop16 = 0;                              /* (0.8.1: the loop from its start) */
    d = prog_deg[prog_cur][prog_i];
    b = prog_bars[prog_cur][prog_i];
    en_prog_step = (int8_t)prog_i;
    if (d < 0) {                                /* a named chord: as written, or (with Freedom) the last one held */
        prog_left = b + (!theme_busy() && frand() < freedom_eff() * 0.25f ? (b > 1 && frand() < 0.5f ? -1 : 1) : 0);
        prog_total = prog_left;
        if (!(frand() < freedom_eff() * 0.3f))
            chord_named(prog_off[prog_cur][prog_i], prog_q[prog_cur][prog_i], prog_bass[prog_cur][prog_i]);
        return;
    }
    if (frand() < freedom_eff() * 0.55f) {            /* a variation: a chord a third away, or the last one held */
        float r = frand();
        if (r < 0.45f)
            d += nsteps == 7 ? 5 : nsteps - 2;  /* a third below: the relative */
        else if (r < 0.8f)
            d += 2;                             /* a third above */
        else
            d = deg;                            /* held */
    }
    if (frand() < freedom_eff() * 0.25f)              /* and now and then a bar longer or shorter */
        b += b > 1 && frand() < 0.5f ? -1 : 1;
    prog_left = b;
    prog_total = b;
    d = ((d % nsteps) + nsteps) % nsteps;
    if (d != deg || chord_x) {
        chord_x = 0;
        chord_to(d);
    }
}

static void chord_change(void)                  /* to another degree: the near, strong moves first */
{
    static const float W7[7] = {4.0f, 2.0f, 1.0f, 3.0f, 3.0f, 3.0f, 0.4f};
    float w[12], sum = 0.0f, r;
    int i;
    if (prog_on()) {                            /* following a progression: its next step */
        prog_advance();
        return;
    }
    for (i = 0; i < nsteps; i++) {
        w[i] = i == deg ? 0.0f : nsteps == 7 ? W7[i] : i == 0 ? 3.0f : 1.5f;
        sum += w[i];
    }
    r = frand() * sum;
    for (i = 0; i < nsteps; i++) {
        r -= w[i];
        if (r <= 0.0f && w[i] > 0.0f)
            break;
    }
    if (i >= nsteps)
        i = deg == 0 ? (nsteps > 1 ? 1 : 0) : 0;
    chord_x = 0;
    chord_to(i);
}

static void chord_to(int i)
{
    deg = i;
    pad_retarget();
    pad_leave();
    bass_to(bass_pc());
    /* Evolve: the bass sometimes sits a chord out, more often when the arc is sparse */
    bass.rest = frand() < evolve * 0.3f + 0.25f * fm_maxf(-arcm, 0.0f);
    drift_reset();
}

/* ------------------------------------------------------------- the loops --- */
static int rand_offset(void)                    /* scale steps above the chord's degree */
{
    if (frand() < 0.72f) {                      /* a chord tone, sometimes an octave up */
        int o = 2 * irand(chord_nt);
        return o + (frand() < 0.3f ? nsteps : 0);
    }
    return 1 + 2 * irand(3);                    /* a passing note: the 2nd, 4th or 6th */
}

static int loop_count(int l)
{
    int i, c = 0;
    for (i = 0; i < en_loop_len[l]; i++)
        c += loop_note[l][i] >= 0;
    return c;
}

static int loop_target(void)                    /* 0..5 notes: Density, swelled and thinned by the arc */
{
    float d = (float)par[P_DENSITY] * 0.05f * (1.0f + 0.8f * arcm) * (1.0f + 0.7f * energy);
    return (int)(fm_clampf(d, 0.0f, 5.0f) + frand());
}
static uint8_t loop_rest[EN_NLOOP];             /* this pass: silent (Evolve) */

static void loop_add(int l)
{
    int len = en_loop_len[l], i, s;
    for (i = 0; i < 8; i++) {
        s = irand(len);
        if (loop_note[l][s] < 0) {
            loop_note[l][s] = (int8_t)rand_offset();
            loop_vel[l][s] = (uint8_t)(50 + irand(50));
            return;
        }
    }
}

static int loop_pick(int l)                     /* a random sounding slot, -1 none */
{
    int len = en_loop_len[l], i, s = irand(len);
    for (i = 0; i < len; i++, s = (s + 1) % len)
        if (loop_note[l][s] >= 0)
            return s;
    return -1;
}

static void loop_publish(int l)
{
    int i;
    for (i = 0; i < EN_LOOP_MAX; i++)
        en_loop_note[l][i] = i < en_loop_len[l] ? loop_note[l][i] : -1;
}

static void loop_regrow(int l)
{
    int i, n = loop_target();
    for (i = 0; i < EN_LOOP_MAX; i++)
        loop_note[l][i] = -1;
    for (i = 0; i < n; i++)
        loop_add(l);
    loop_publish(l);
}

static void loop_pass(int l)                    /* the end of a pass: grow, prune, evolve */
{
    int c = loop_count(l), t = loop_target(), s;
    for (; c < t; c++)                          /* Density: to its count by the end of a pass */
        loop_add(l);
    for (; c > t && (s = loop_pick(l)) >= 0; c--)
        loop_note[l][s] = -1;
    loop_rest[l] = frand() < (evolve * 0.15f + 0.15f * fm_maxf(-arcm, 0.0f)) * (1.0f - 0.008f * (float)par[P_GROOVE]);
    if (frand() < evolve * 0.7f * (1.0f - 0.007f * (float)par[P_GROOVE]) && (s = loop_pick(l)) >= 0) {   /* Structure: steadier */
        if (frand() < 0.5f) {
            loop_note[l][s] = (int8_t)rand_offset();             /* another note */
        } else {
            int d = irand(en_loop_len[l]);                       /* the same note, elsewhere */
            if (loop_note[l][d] < 0) {
                loop_note[l][d] = loop_note[l][s];
                loop_vel[l][d] = loop_vel[l][s];
                loop_note[l][s] = -1;
            }
        }
    }
    loop_publish(l);
}

/* each loop its own bell: index, decay and ratio a little apart, so the four can be told apart */
static const float LOOP_IDX[EN_NLOOP] = {1.0f, 0.55f, 1.5f, 0.8f}, LOOP_DEC[EN_NLOOP] = {1.0f, 1.35f, 0.75f, 1.6f};
static const int8_t LOOP_RAT[EN_NLOOP] = {0, 0, 1, -1};

/* (0.8.17, Argo 1) the melody's instruments, rebuilt as real ones ring: each a few modes (the bar's, the tine's,
 * the string's own overtones, at their measured ratios, each its own loudness and ring), struck: harder, the higher
 * modes louder; a knock of the mallet or the pick (a few ms of filtered noise); a body (the box, the head, the
 * guitar's wood: a mode at a fixed pitch); a near twin of the fundamental, so it beats as real bars and bells do.
 * Each mode a two-pole resonator (y = c y1 - r2 y2), the even ones to the right, the odd to the left: a room's width.
 * ratio 0 ends the list; a negative ratio is a body mode, at that many Hz */
#define NMODE 8
typedef struct {
    float ratio, amp, t60;                       /* t60: x the note's own ring */
} mode_t;
static const struct {
    mode_t m[NMODE];
    float hard;                                  /* how much harder a strike brightens the high modes */
    float nz, nz_t, nz_lp;                       /* the knock: its level, length (s), colour (one-pole, 0..1: bright) */
    float stretch;                               /* (strings) the overtones a little sharp, as a real string's */
} INST[EN_NMEL] = {
    /* bells (0.8.19, in tune): a handbell's, its fundamental, its twin beating, the twelfth (x3) and the octave above
     * it, a little of x5; Bell tone adds a glockenspiel's inharmonic clang (2.76, 5.40, 8.93) */
    {{{1.0f, 1.0f, 1.0f}, {1.0016f, 0.32f, 0.9f}, {3.0f, 0.38f, 0.5f}, {2.0f, 0.2f, 0.6f}, {5.04f, 0.1f, 0.25f},
      {2.756f, 0.0f, 0.42f}, {5.404f, 0.0f, 0.22f}, {8.933f, 0.0f, 0.12f}}, 0.8f, 0.04f, 0.0015f, 0.8f, 0.0f},
    /* kalimba: a steel tine (1 : 6.27 : 17.5), the wooden box under it */
    {{{1.0f, 1.0f, 1.0f}, {1.0009f, 0.18f, 0.8f}, {6.27f, 0.22f, 0.12f}, {17.5f, 0.05f, 0.04f}, {-260.0f, 0.16f, 0.07f}},
     0.8f, 0.07f, 0.003f, 0.45f, 0.0f},
    /* marimba: a rosewood bar tuned 1 : 4 : 10, its tube under it carrying the fundamental on, a soft yarn mallet */
    {{{1.0f, 0.75f, 1.0f}, {1.0f, 0.45f, 1.6f}, {3.99f, 0.32f, 0.2f}, {9.9f, 0.09f, 0.07f}, {1.0025f, 0.12f, 1.2f}},
     1.6f, 0.11f, 0.005f, 0.22f, 0.0f},
    /* vibes: an aluminium bar, 1 : 4 : 10, long and pure, its twin beating slowly (and the motor's tremolo) */
    {{{1.0f, 1.0f, 1.0f}, {1.0006f, 0.28f, 1.0f}, {4.0f, 0.22f, 0.28f}, {10.0f, 0.06f, 0.1f}}, 1.0f, 0.035f, 0.002f,
     0.35f, 0.0f},
    /* guitar (0.8.19): a plucked string (ks_pluck below), no modes */
    {{{0.0f, 0.0f, 0.0f}}, 1.0f, 0.0f, 0.001f, 0.5f, 0.0f},
    /* glass: a wine glass, nearly pure, its twin beating very slowly; swells in */
    {{{1.0f, 1.0f, 1.0f}, {1.0004f, 0.55f, 1.0f}, {2.32f, 0.12f, 0.6f}, {4.25f, 0.04f, 0.4f}}, 0.3f, 0.0f, 0.001f, 0.5f,
     0.0f},
    /* felt piano (0.8.19): a string's harmonics, a little sharp as a piano's, the high ones soft (the felt), its unison
     * twin ringing on longer (the piano's aftersound), the hammer's soft thump */
    {{{1.0f, 1.0f, 1.0f}, {1.0011f, 0.55f, 1.6f}, {2.0f, 0.42f, 0.55f}, {3.0f, 0.2f, 0.4f}, {4.0f, 0.09f, 0.3f},
      {5.0f, 0.045f, 0.22f}, {6.0f, 0.025f, 0.18f}, {-95.0f, 0.12f, 0.05f}}, 1.2f, 0.05f, 0.009f, 0.1f, 0.00035f},
    /* koto (0.8.19): a plucked string (ks_pluck below), no modes */
    {{{0.0f, 0.0f, 0.0f}}, 1.0f, 0.0f, 0.001f, 0.5f, 0.0f},
};

static void modes_tune(bell_t *v, float f0, int init)   /* the modes' coefficients at f0 (Hz); init: struck */
{
    int k;
    const float hz = 1.0f / EN_SR;
    for (k = 0; k < NMODE; k++) {
        const mode_t *m = &INST[v->mel].m[k];
        float f, w, r;
        if (m->ratio == 0.0f) {
            v->mc[k] = v->mr2[k] = 0.0f;
            if (init)
                v->my1[k] = v->my2[k] = 0.0f;
            continue;
        }
        f = m->ratio < 0.0f ? -m->ratio : f0 * m->ratio * (1.0f + INST[v->mel].stretch * m->ratio * m->ratio);
        if (f > 16000.0f || (init ? v->ma[k] <= 0.0f : v->mc[k] == 0.0f)) {
            v->mc[k] = v->mr2[k] = 0.0f;
            if (init)
                v->my1[k] = v->my2[k] = 0.0f;
            continue;
        }
        w = FM_TWO_PI * f * hz;
        r = v->mt60[k] > 0.0f ? fm_expf(-6.9f / (v->mt60[k] * EN_SR)) : 0.0f;
        v->mc[k] = 2.0f * r * fm_cosf(w);
        v->mr2[k] = r * r;
        if (init) {                              /* struck: a sine from zero, its loudness ma */
            v->my2[k] = 0.0f;
            v->my1[k] = v->ma[k] * fm_sinf(w);
        }
    }
}

static void modes_strike(bell_t *v, float f0, float vel, float t60, int l)
{
    int k;
    const float tone = v->mel == MEL_BELLS && !v->sting ? btone : 0.0f;
    for (k = 0; k < NMODE; k++) {
        const mode_t *m = &INST[v->mel].m[k];
        float a = m->amp, hi;
        if (m->ratio == 0.0f) {
            v->ma[k] = 0.0f;
            v->mt60[k] = 0.0f;
            continue;
        }
        if (v->mel == MEL_BELLS) {               /* Bell tone: 0 round (the upper modes quiet), 100 a church bell's clang */
            if (k >= 5)
                a = (k == 5 ? 0.9f : k == 6 ? 0.75f : 0.6f) * tone * tone * LOOP_IDX[l];
            else if (k >= 2)
                a *= 0.15f + 1.3f * tone;        /* (0.8.19: in tune; round at 0) */
        }
        hi = m->ratio > 1.5f ? fm_powf(fm_clampf(vel, 0.05f, 1.0f), INST[v->mel].hard) : 1.0f;   /* soft: the high
                                                  * modes quieter */
        v->ma[k] = a * hi * vel * (v->mel == MEL_BELLS ? 1.0f / (1.0f + 0.3f * tone * tone) : 1.0f);   /* (the clang
                                                  * no louder) */
        if (pres && m->ratio > 1.0f)             /* (Presence) the upper modes louder: a tilt, ratio^(0.95 x octaves) */
            v->ma[k] *= fm_powf(m->ratio, 0.95f * pres_oct);
        v->mt60[k] = t60 * m->t60;
    }
    v->nz = INST[v->mel].nz * vel * (v->mel == MEL_BELLS ? 0.3f + 0.7f * tone : 1.0f);
    v->nzd = fm_expf(-6.9f / (fm_maxf(INST[v->mel].nz_t, 0.0003f) * EN_SR));
    v->nzs = 0.0f;
    modes_tune(v, f0, 1);
}

static int pk_plucked(const bell_t *v);
static void pk_pluck(bell_t *v, float f, float vel, float t60);
static void bell_voice(int l, int n, float vel, int32_t wait)
{
    int i, best = 0, ri;
    float lo = 9.0f, t60, p;
    bell_t *v;
    for (i = 0; i < NBELL; i++) {               /* a free voice, or the quietest */
        float a = bell[i].on ? bell[i].amp : -1.0f;
        if (a < lo) {
            lo = a;
            best = i;
        }
    }
    v = &bell[best];
    if (v->on)
        midi(0x81, v->note, 0);
    v->on = 1;
    v->note = (uint8_t)n;
    v->loop = (uint8_t)l;
    v->cph = v->mph = 0.0f;
    v->mel = (uint8_t)(bell_sting_now ? 0 : par[P_MSOUND]);
    if (MEL[v->mel].oct && n + MEL[v->mel].oct <= 108)
        n += MEL[v->mel].oct;
    v->cinc = mtof((float)n) * (1.0f / EN_SR);
    v->sl = 1.0f;
    v->sv = 0.0f;
    ri = par[P_BTONE] * 5 / 101 + LOOP_RAT[l];
    v->minc = v->cinc * (MEL[v->mel].ratio > 0.0f ? MEL[v->mel].ratio : RATIO[ri < 0 ? 0 : ri > 4 ? 4 : ri]);
    v->amp = vel;
    t60 = 4.2f - (float)(n - 60) * 0.06f;       /* the low bells ring longer */
    t60 = fm_clampf(t60, 1.6f, 5.0f) * LOOP_DEC[l];
    v->adec = fm_expf(-6.9f / (t60 * EN_SR));
    /* Bell tone: 0 a round, nearly pure tone; 100 a long metallic clang (index in radians, as turns) */
    v->idx = (0.15f + 6.5f * btone * btone) * LOOP_IDX[l] * (0.6f + 0.4f * vel) * (1.0f / FM_TWO_PI);
    v->idec = fm_expf(-6.9f / ((0.35f + 2.6f * btone) * EN_SR));
    if (v->mel) {                                /* StoryBox: another instrument */
        v->idx = MEL[v->mel].idx * (0.6f + 0.4f * vel) * (1.0f / FM_TWO_PI);
        v->idec = fm_expf(-6.9f / (MEL[v->mel].idx_t * EN_SR));
        v->adec = fm_expf(-6.9f / (t60 * MEL[v->mel].dec * EN_SR));
    }
    v->f0 = mtof((float)n);
    modes_strike(v, v->f0 * v->sl, vel, t60 * (v->mel ? MEL[v->mel].dec : 1.0f), l);
    {                                            /* (its slowest mode: when it has rung out) */
        float mx = 0.0f;
        int k;
        for (k = 0; k < NMODE; k++)
            if (v->ma[k] > 0.0f && INST[v->mel].m[k].ratio > 0.0f)
                mx = fm_maxf(mx, INST[v->mel].m[k].t60);
        v->adec = fm_expf(-6.9f / (t60 * (v->mel ? MEL[v->mel].dec : 1.0f) * fm_maxf(mx, 0.2f) * EN_SR));
    }
    if (pk_plucked(v)) {
        pk_pluck(v, v->f0, vel, t60 * MEL[v->mel].dec);
        v->adec = fm_expf(-6.9f / (t60 * MEL[v->mel].dec * EN_SR));
    }
    v->att = 0.0f;
    v->sting = 0;
    p = (LOOP_PAN[l] + 1.0f) * (FM_PI / 4.0f);
    v->gl = fm_cosf(p);
    v->gr = fm_sinf(p);
    v->wait = wait;
    en_loop_glow[l] = 1.0f;
    midi(0x91, (uint32_t)n, (uint32_t)(vel * 110.0f));
}

static void bell_ring(int l, int slot)
{
    int n = bell_note(l, loop_note[l][slot]);
    float vel = (float)loop_vel[l][slot] * 0.01f;
    int32_t wait = irand(2600);                 /* a human hand: up to 60 ms late */
    bell_voice(l, n, vel, wait);
    if (n + 12 <= 103 && frand() < 0.08f + 0.12f * fm_maxf(arcm, 0.0f))
        bell_voice(l, n + 12, vel * 0.4f, wait + 300 + irand(2000));   /* now and then, its octave */
}

/* ---------------------------------------------------------------- pulse --- */
static const uint8_t DRUM_ROT[EN_NDRUM] = {0, 2, 3};
static int drum_k[EN_NDRUM], drum_kb[EN_NDRUM], drum_rot[EN_NDRUM], pulse_rest;   /* rest: bars left */

static void drum_publish(int d)
{
    drum_pat[d] = en_euclid(drum_k[d], drum_n[d], drum_rot[d]);
    if ((par[P_KIT] == 1 || par[P_KIT] == 6) && en_bar_len == 16 && d == 0)   /* backbeat: boom-bap (one, the and of two, three's and), more with Hits */
        drum_pat[0] = drum_k[0] >= 3 ? 0x0485u : 0x0481u;
    else if (par[P_KIT] == 3 && en_bar_len == 16 && d == 0)   /* 0.7, Lounge: the kick soft on one and three's and */
        drum_pat[0] = drum_k[0] >= 3 ? 0x0601u : 0x0401u;
    else if (par[P_KIT] == 3 && en_bar_len == 16 && d == 1)   /* the ride's swing: ding, ding-a ding, ding-a */
        drum_pat[1] = drum_k[1] >= 6 ? 0x5555u : 0x5151u;
    else if (par[P_KIT] == 3 && en_bar_len == 16 && d == 2)   /* (no open hat: the ride is enough) */
        drum_pat[2] = drum_k[2] >= 4 ? 0x4000u : 0u;
    else if (par[P_KIT] == 4 && en_bar_len == 16 && d == 0)   /* 0.7, Bright: four on the floor */
        drum_pat[0] = drum_k[0] >= 5 ? 0x1111u | 1u << 14 : 0x1111u;
    else if (par[P_KIT] == 4 && en_bar_len == 16 && d == 1)   /* the hats on the off-beats, sixteenths when busier */
        drum_pat[1] = drum_k[1] >= 7 ? 0xEEEEu : 0x4444u;
    else if (par[P_KIT] == 4 && en_bar_len == 16 && d == 2)   /* an open hat lifting into each half */
        drum_pat[2] = drum_k[2] >= 2 ? 0x4040u : 0x4000u;
    else if (par[P_KIT] == 5 && en_bar_len == 16 && d == 0)   /* (0.8.20) Highlife: the kick on one and three, with
                                                  * Hits a push into three */
        drum_pat[0] = drum_k[0] >= 3 ? 0x0501u : 0x0101u;
    else if (par[P_KIT] == 5 && en_bar_len == 16 && d == 1)   /* the hats on the off-beats, sixteenths when busier */
        drum_pat[1] = drum_k[1] >= 7 ? 0xEEEEu : 0x4444u;
    else if (par[P_KIT] == 5 && en_bar_len == 16 && d == 2)   /* (no open hat: the bell is the top) */
        drum_pat[2] = 0u;
    else if (par[P_KIT] && en_bar_len == 16 && d == 2)   /* and the open hat steps back for the snare */
        drum_pat[2] &= ~0x1010u;
    if (en_bar_len == 12 && d == 0)              /* 3/4: the thump always on the one */
        drum_pat[0] = par[P_KIT] && par[P_GROOVE] >= 60 ? 1u | (drum_k[0] >= 4 ? 1u << 10 : 0u)   /* a kit's waltz: oom */
                                                         : en_euclid(drum_k[0] < 1 ? 1 : drum_k[0], 12, 0) | 1u;
    else if (en_bar_len == 12 && d == 1)         /* and the closed hat on two and three (oom-pah-pah), more with Hits */
        drum_pat[1] = par[P_KIT] && par[P_GROOVE] >= 60 ? 0x110u   /* (a kit's, Structure up: just pah, pah) */
                                                         : (en_euclid(drum_k[1], 12, drum_rot[1]) | 0x110u) & ~1u;
    en_drum_pat[d] = drum_pat[d];
}

static int energy_hits(void)                    /* Hits, through Energy */
{
    int h = par[P_HITS] + (int)(35.0f * energy) + (ds ? 40 : 0);   /* (0.8.13: the solo, busier) */
    return par[P_HITS] == 0 && !ds ? 0 : h < 0 ? 0 : h > 100 ? 100 : h;   /* a story with no pulse keeps none */   /* a story with no pulse keeps none */
}

static void drums_pattern(void)                 /* Hits: the patterns' home */
{
    int d;
    for (d = 0; d < EN_NDRUM; d++) {
        drum_kb[d] = drum_k[d] = (energy_hits() * DRUM_KMAX[d] + 50) / 100;
        drum_rot[d] = DRUM_ROT[d];
        drum_publish(d);
    }
}

static void drums_evolve(void)                  /* a bar: a pattern turns, or gains or loses a hit */
{
    int d = irand(EN_NDRUM), n = drum_n[d];
    if (!drum_kb[d])
        return;
    if (frand() < 0.5f) {
        drum_rot[d] = (drum_rot[d] + (frand() < 0.5f ? 1 : n - 1)) % n;
    } else {
        int k = drum_k[d] + (frand() < 0.5f ? 1 : -1);
        if (k >= drum_kb[d] - 1 && k <= drum_kb[d] + 1 && k >= 1 && k <= n)
            drum_k[d] = k;
    }
    drum_publish(d);
}

static void drum_fire(int d, float vel)
{
    drum_t *v = &drum[d];
    v->on = 1;
    v->amp = vel;
    v->att = 0.0f;
    switch (d) {
    case 0: {                                   /* the kick: the chord's root, low (E1 .. Eb2), the beater's pitch falling to
                                                  * the skin's; (0.8.18) each kit its own drum */
        const dkit_t *K = dk_now();             /* (0.10.22: the kit's) */
        float f = mtof((float)(28 + (chord_pcs[0] + 8) % 12) + K->k_tune);
        v->note = DRUM_GM[0];
        v->inc = f * K->k_start * (1.0f / EN_SR);
        v->inc_end = f * (1.0f / EN_SR);
        v->adec = fm_expf(-6.9f / (K->k_t60 * EN_SR));
        v->idx = 0.0f;
        v->x1 = K->k_click * vel;
        v->ph = 0.0f;
        if (par[P_BSOUND] == 5 && !bass.rest) {  /* (0.9) Thump: the bass struck with the kick, an 808's way */
            bass.thump = fm_maxf(bass.thump, 0.55f + 0.45f * vel);
            bass.tk = 1.0f;
        }
        break;
    }
    case 1:                                     /* closed hat: short; it chokes the open one */
        v->note = DRUM_GM[1];
        v->adec = fm_expf(-6.9f / (dk_now()->h_closed * EN_SR));   /* (0.10.22: the kit's) */
        drum[2].adec = fm_expf(-6.9f / (0.02f * EN_SR));
        break;
    default:                                    /* open hat: a long, soft "tss" */
        v->note = DRUM_GM[2];
        v->adec = fm_expf(-6.9f / ((dk_now()->h_open > 0.0f ? dk_now()->h_open : hat_open) * EN_SR));   /* (Jazz: a sweep) */
        break;
    }
    en_drum_glow[d] = 1.0f;
    midi(0x99, v->note, (uint32_t)(vel * 100.0f));
    midi(0x89, v->note, 0);
}

/* (0.8.5) the feel: each kit's hits a little off the grid, as players are. Hip-hop and lo-fi lay the snare back
 * behind the beat and let the hats drag (J Dilla's "drunk" time); jazz brushes and the ride breathe; the dance kit stays
 * tight. And every hit a few milliseconds loose (Magenta's GrooVAE, learned from drummers, shows the timing and the
 * loudness of each hit are much of a groove), less so with Structure (Groove). In ms: kick, hat, open hat, snare (late);
 * then the looseness either way */
static const int8_t FEEL_MS[7][5] = {
    {0, 2, 2, 0, 4},                             /* 0, the thump: barely */
    {0, 7, 5, 22, 6},                            /* 1, backbeat (boom-bap, lo-fi): the snare well back, the hats dragging */
    {0, 6, 8, 12, 8},                            /* 2, brushes: loose */
    {0, 4, 4, 14, 5},                            /* 3, Lounge: the ride a hair late, the cross-stick back */
    {0, 0, 0, 3, 2},                             /* 4, Bright: four on the floor, tight */
    {0, 3, 3, 8, 4},                             /* 5, Highlife (0.8.20): easy, the snare a touch back */
    {0, 9, 6, 26, 7},                            /* 6, Boom bap (0.9): lazier still, the snare way back */
};
static int32_t feel_wait(int d)                  /* d 0..2 the drums, 3 the snare: samples late */
{
    const int k = par[P_KIT] >= 0 && par[P_KIT] <= 6 ? par[P_KIT] : 0;
    float ms = (float)FEEL_MS[k][d] + (frand() - 0.5f) * 2.0f * (float)FEEL_MS[k][4] * (1.0f - (float)par[P_GROOVE] / 150.0f);
    return ms > 0.0f ? (int32_t)(ms * (EN_SR / 1000.0f)) : 0;
}
static int32_t sn_wait;                          /* (0.8.5) the snare's own wait, and its velocity */
static float sn_pend;
static void snare_fire(float vel);
static void snare_hit(float vel)                 /* the snare, with its feel */
{
    int32_t w = feel_wait(3);
    if (w > 0) {
        sn_wait = w;
        sn_pend = vel;
    } else
        snare_fire(vel);
}

static void drum_hit(int d, float vel, int off)  /* off: an off sixteenth, which Swing delays */
{
    int32_t w = (off ? (int32_t)(swing * step_len) : 0) + (d ? feel_wait(d) : 0);   /* (0.8.5: and the feel; the kick
                                                  * stays on the grid, the anchor) */
    if (d == 1 && par[P_KIT] == 3) {             /* (0.8.18) Lounge: its time on the ride */
        if (w > 0)
            ride_wait = w, ride_pend = vel;
        else
            ride_fire(vel);
        return;
    }
    if (w > 0) {
        drum[d].wait = w;
        drum[d].pend = vel;
    } else {
        drum_fire(d, vel);
    }
}

static void bell_hit(int hi, float vel, int off)   /* (0.8.20) the bell, felt as the hats */
{
    int32_t w = (off ? (int32_t)(swing * step_len) : 0) + feel_wait(1);
    if (w > 0)
        agb_wait = w, agb_pend = vel, agb_tone = hi;
    else
        agogo_fire(hi, vel);
}

static void perc_hit(int which, float vel, int off, float f)   /* (0.8.18) 0 shaker, 1 tom (f Hz): swung, felt */
{
    int32_t w = (off ? (int32_t)(swing * step_len) : 0) + feel_wait(1);
    if (which == 0) {
        if (w > 0)
            shk_wait = w, shk_pend = vel;
        else
            shaker_fire(vel);
    } else {
        if (w > 0)
            tom_wait = w, tom_pend = vel, tom_pf = f;
        else
            tom_fire(vel, f);
    }
}

static int32_t drums_wait(void)                 /* samples to the next hit that waits; 0: none */
{
    int32_t m = 0;
    int d;
    if (ride_wait > 0 && (!m || ride_wait < m))
        m = ride_wait;
    if (agb_wait > 0 && (!m || agb_wait < m))
        m = agb_wait;
    if (shk_wait > 0 && (!m || shk_wait < m))
        m = shk_wait;
    if (tom_wait > 0 && (!m || tom_wait < m))
        m = tom_wait;
    for (d = 0; d < EN_NDRUM; d++)
        if (drum[d].wait > 0 && (!m || drum[d].wait < m))
            m = drum[d].wait;
    if (sn_wait > 0 && (!m || sn_wait < m))
        m = sn_wait;
    return m;
}

static void drums_wait_step(int32_t k)          /* k samples went by: hits whose wait is over */
{
    int d;
    for (d = 0; d < EN_NDRUM; d++)
        if (drum[d].wait > 0 && (drum[d].wait -= k) <= 0) {
            drum[d].wait = 0;
            drum_fire(d, drum[d].pend);
        }
    if (sn_wait > 0 && (sn_wait -= k) <= 0) {
        sn_wait = 0;
        snare_fire(sn_pend);
    }
    if (ride_wait > 0 && (ride_wait -= k) <= 0) {
        ride_wait = 0;
        ride_fire(ride_pend);
    }
    if (agb_wait > 0 && (agb_wait -= k) <= 0) {
        agb_wait = 0;
        agogo_fire(agb_tone, agb_pend);
    }
    if (shk_wait > 0 && (shk_wait -= k) <= 0) {
        shk_wait = 0;
        shaker_fire(shk_pend);
    }
    if (tom_wait > 0 && (tom_wait -= k) <= 0) {
        tom_wait = 0;
        tom_fire(tom_pend, tom_pf);
    }
}

/* the grid: one call a sixteenth (MIDI clock: 6 ticks) */
static uint32_t sixteenth;
static uint8_t bar_pos, meter_next;             /* StoryBox: the sixteenth in the bar; 3/4 asked for (from the next bar) */
static uint8_t fill_bar;                        /* StoryBox: this bar ends its phrase with a fill */
static void loops_for(uint8_t *len)             /* the loops' lengths for Structure and the meter */
{
    static const uint8_t L[3][2][EN_NLOOP] = {
        {{13, 17, 23, 29}, {13, 17, 23, 29}},   /* loose: primes, drifting, never agreeing */
        {{12, 16, 20, 24}, {12, 15, 18, 24}},   /* in between: agreeing every few bars (4/4, 3/4) */
        {{4, 8, 8, 16}, {3, 6, 6, 12}},         /* steady: a bar, two and four, on the downbeat */
    };
    int s = par[P_GROOVE] < 34 ? 0 : par[P_GROOVE] < 67 ? 1 : 2, l;
    for (l = 0; l < EN_NLOOP; l++)
        len[l] = L[s][en_bar_len == 12][l];
}

static void meter_bar(void)                      /* a bar starts: the meter and the Groove asked for take over */
{
    uint8_t len = meter_next ? 12 : 16, steady = par[P_GROOVE] >= 50;
    uint8_t n1 = steady ? len : 12, n2 = steady ? (uint8_t)(len * 2) : 7;   /* steady: the hats a bar and two bars long */
    if (len != en_bar_len || n1 != drum_n[1] || n2 != drum_n[2]) {
        int d;
        en_bar_len = len;
        en_drum_n[0] = drum_n[0] = len;         /* the thump's cycle is the bar */
        en_drum_n[1] = drum_n[1] = n1;
        en_drum_n[2] = drum_n[2] = n2;
        for (d = 0; d < EN_NDRUM; d++)
            drum_pos[d] = 0;
        drums_pattern();
    }
    {                                           /* the bells' loops: new lengths start together, on the one */
        uint8_t want[EN_NLOOP];
        int l, i, chg = 0;
        loops_for(want);
        for (l = 0; l < EN_NLOOP; l++)
            chg |= want[l] != en_loop_len[l];
        if (chg) {
            for (l = 0; l < EN_NLOOP; l++) {
                en_loop_len[l] = want[l];
                for (i = want[l]; i < EN_LOOP_MAX; i++)   /* the notes past the new end: gone */
                    loop_note[l][i] = -1;
                loop_pos[l] = 0;
                if (!loop_count(l))
                    loop_regrow(l);
                loop_publish(l);
            }
        } else if (par[P_GROOVE] >= 67) {       /* steady: the loops kept on the downbeat */
            for (l = 0; l < EN_NLOOP; l++)
                if (loop_pos[l] % (en_bar_len / 4) != 0)
                    loop_pos[l] = 0;
        }
    }
}
static void sting_mark(void)                    /* the voice just struck (the loudest, newest) is a sting's */
{
    int i, b = -1;
    for (i = 0; i < NBELL; i++)
        if (bell[i].on && bell[i].att == 0.0f && bell[i].amp >= 0.94f)
            b = i;
    if (b >= 0) {
        bell[b].sting = 1;
        bell[b].adec = fm_expf(fm_logf(bell[b].adec) * 0.55f);   /* rings nearly twice as long */
    }
}
static int sting_pend = -1;                     /* a sting waiting for the beat: story * EN_NSTING + which */
static int sting_act;                           /* (0.7: its act, for a theme with one per act) */
/* (0.10.24, music brief 003) '#' between acts, or a sharp: a sharp when it follows a note's letter (F#4, C#5) */
static int act_sep(const char *t0, const char *u)
{
    return *u == '#' && !(u > t0 && u[-1] >= 'A' && u[-1] <= 'G');
}
static const char *act_part(const char *t, int a)   /* "x#y#z": the act's part (the first when it has none) */
{
    const char *u = t;
    for (; a > 0 && u && *u; u++)
        if (act_sep(t, u) && --a == 0)
            return u + 1;
    return t;
}
static void sting_fire(void)                     /* its notes as bells, moved with Root, struck together (a hand's spread) */
{
    int st = sting_pend / EN_NSTING, k = sting_pend % EN_NSTING, i, mv = (par[P_ROOT] - STORIES[st].key + 12) % 12;
    if (mv > 6)
        mv -= 12;
    if (sting_theme[st][k]) {                   /* a theme: from the next bar, in time */
        theme_fire(act_part(STORIES[st].sting[k], sting_act), mv);
        sting_pend = -1;
        return;
    }
    if (sting_buzz[st][k] && sting_n[st][k]) {  /* a fly, flying past (0.8.7: on the minor third above the chord's
                                                  * root, near where it was written) */
        int n0 = sting_note[st][k][0] + mv, want = (chord_pcs[0] + 3) % 12, d = ((want - n0 % 12) + 12) % 12;
        buzz_start(n0 + (d > 6 ? d - 12 : d));
        sting_pend = -1;
        return;
    }
    for (i = 0; i < sting_n[st][k]; i++) {
        int n = sting_note[st][k][i] + mv;
        while (n > 103)
            n -= 12;
        while (n < 36)
            n += 12;
        bell_sting_now = 1;
        bell_voice(i % 2 ? 1 : 2, n, 0.95f, (int32_t)i * 300);
        bell_sting_now = 0;
        sting_mark();
    }
    sting_pend = -1;
}
static void horn_step(void);
static void apply(int p, int v);
static void pool_set(uint32_t p);
static int dn_want(int i)                        /* (0.10.32) 2: the part should be playing, 0: not */
{
    if (en_g_on)
        return 2;
    if (i == 0)
        return mute_mask >> 2 & 1u || bd || ds || lv_out[0] || par[P_BASS] <= 0 ? 0 : 2;
    return mute_mask >> 3 & 1u || bd || pulse_rest || lv_out[1] || par[P_PULSE] <= 0 ? 0 : 2;
}
static void dn_snap(void)                        /* a drop, PLAY: all at once */
{
    dn[0] = (uint8_t)dn_want(0), dn[1] = (uint8_t)dn_want(1);
    dn_late[0] = dn_late[1] = 0;
}
static void dn_step(int bar)                     /* each sixteenth, after the bar's news */
{
    int i;
    for (i = 0; i < 2; i++) {
        const int w = dn_want(i);
        if (bar) {
            if (dn[i] == 1) {
                if (dn_late[i])
                    dn_late[i] = 0;              /* (thinned in the bar's last beat: a whole bar of quarters yet) */
                else
                    dn[i] = (uint8_t)w;
            } else if (dn[i] != w) {
                dn[i] = 1;
                dn_late[i] = 0;
            }
        } else if (dn[i] != 1 && dn[i] != w) {   /* asked mid-bar: quarters from now */
            dn[i] = 1;
            dn_late[i] = (uint8_t)(bar_pos >= en_bar_len - 4);
        }
        if (dn[i] == 0 && lv_out[i]) {           /* gone: its level to 0 at last */
            lv_out[i] = 0;
            apply(i ? P_PULSE : P_BASS, 0);
        }
    }
}
static void tick(void)
{
    int d, l;
    const float pa = fm_clampf(1.0f + 1.3f * arcm, 0.3f, 1.15f);   /* the arc: the pulse fades (never out) */
    const int bar = bar_pos == 0;
    if (bar) {
        meter_bar();
        en_barno++;
        if (bd_req) {                            /* the breakdown, on the bar */
            bd_req = 0;
            bd = 1;
            bd_ret = 0;
        } else if (bd_ret == 1 && (en_barno & 3u) == 0u) {   /* coming back: the phrase's last bar is the fill
                                                  * (0.10.32: the drop lands on the phrase's first bar) */
            bd_ret = 2;
        } else if (bd_ret == 2) {                /* and back */
            bd = 0;
            bd_ret = 0;
            dn_snap();
            drum_hit(0, 1.0f, 0);                /* landing on the one */
        }
        en_bd = (uint8_t)(bd ? (bd_ret ? 2 : 1) : 0);
        if (ds_req && !ds) {                     /* (0.8.13) the drum solo, on the bar: the rest drop out, the drums busier */
            ds = 1;
            ds_ret = 0;
            pulse_rest = 0;
            drums_pattern();
        } else if (!ds_req && ds && !ds_ret) {   /* coming back: this bar a fill */
            ds_ret = 2;
        } else if (ds_ret == 2) {                /* and back, on the one */
            ds = 0;
            ds_ret = 0;
            dn_snap();
            drums_pattern();
            drum_hit(0, 1.0f, 0);
        }
        en_ds = (uint8_t)(ds ? (ds_ret ? 2 : 1) : ds_req ? 2 : 0);
    }
    if (bd_ret == 2 && bar_pos >= en_bar_len - 4) /* the fill: the last beat's sixteenths, rising */
        drum_hit(1, 0.45f + 0.15f * (float)(bar_pos - (en_bar_len - 4)), (int)(sixteenth & 1u));
    if (bar) {                                  /* a bar: Evolve's rests and turns */
        if (pulse_rest > 0)
            pulse_rest--;
        else if (!ds && (en_barno & 3u) == 1u && frand() < evolve * 0.06f * (1.0f - 0.01f * (float)par[P_GROOVE]))
            pulse_rest = frand() < 0.7f ? 3 : 7; /* a breath (less with Groove); (0.10.32) from a phrase's first bar: a
                                                  * bar of quarters, out, a bar of quarters, and back whole on the next
                                                  * phrase (or the one after) */
        en_pulse_rest = (uint8_t)(pulse_rest > 0);
        if (frand() < evolve * 0.25f * (1.0f - 0.01f * (float)par[P_GROOVE]))
            drums_evolve();                      /* (Groove steadies them: at 100 they stay put) */
    }
    if (bar && pool_next) {                      /* (0.10.32) a new act's scale, on its first bar */
        pool_set(pool_next);
        pool_next = 0;
    }
    dn_step(bar);
    bs_q = (uint8_t)(dn[0] == 1 && DN_Q);
    if (bs_q) {                                  /* (0.10.32) the bass on the quarters: struck anew each */
        bass.pluck = 1.0f;
        bass.thump = fm_maxf(bass.thump, 0.8f);
        bass.tk = 1.0f;
    }
    if (bar)                                    /* StoryBox: a phrase's last bar (of four) may end in a fill: more
                                                 * surely with Structure, more often with Energy */
        fill_bar = ds ? ((en_barno & 1u) == 0u && frand() < 0.7f) || ds_ret == 2   /* (0.8.13: the solo, every other bar) */
                      : (en_barno & 3u) == 0u && dn[1] == 2 && drum_kb[0] > 0 &&
                            frand() < (0.2f + 0.45f * (float)par[P_GROOVE] * 0.01f) * (0.7f + 0.3f * energy);
    if (bar)
        fill_tom = ((par[P_KIT] >= 1 && par[P_KIT] <= 3) || par[P_KIT] == 6) && frand() < 0.55f;   /* (0.8.18) half the fills on the toms */
    if (par[P_KIT] == 3 && en_bar_len == 16 && DR_ON && par[P_PULSE] > 0) {   /* Lounge: the cross-stick */
        int b = bar_pos;
        if (b == 12)
            snare_hit((0.55f + 0.15f * frand()) * pa);
        else if ((b == 6 || b == 14) && frand() < 0.08f + 0.15f * (energy + 1.0f) * 0.5f)
            snare_hit(0.2f * pa);
    } else if (par[P_KIT] && en_bar_len == 16 && DR_ON && par[P_PULSE] > 0) {   /* the backbeat kit (and
                                                                                     * Bright's: a clap on two, four) */
        int b = bar_pos;
        if (b == 4 || b == 12)
            snare_hit((0.75f + 0.2f * frand()) * pa);
        else if ((b == 7 || b == 15) && frand() < 0.15f + 0.3f * (energy + 1.0f) * 0.5f)
            snare_hit((0.13f + 0.08f * frand()) * pa);   /* a ghost (0.8.5: each its own weight) */
        else if ((par[P_KIT] == 1 || par[P_KIT] == 6) && (b == 3 || b == 10) && frand() < 0.06f + 0.2f * (energy + 1.0f) * 0.5f)
            snare_hit((0.1f + 0.06f * frand()) * pa);    /* (0.8.5) hip-hop's ghosts: the "a" before the backbeat, the
                                                          * "and" of three */
    } else if (par[P_KIT] && en_bar_len == 12 && DR_ON && par[P_PULSE] > 0) {   /* a waltz's: pah, pah */
        int b = bar_pos;
        if (b == 4 || b == 8)
            snare_hit((0.38f + 0.12f * frand() + (b == 8 ? 0.08f : 0.0f)) * pa);
        else if (b == 11 && frand() < 0.1f + 0.2f * (energy + 1.0f) * 0.5f)
            snare_hit(0.15f * pa);
    }
    if (dn[1] == 2 && drum_kb[0] > 0 && !fill_bar && bar_pos == en_bar_len - 2 &&
        !(drum_pat[0] >> drum_pos[0] & 1u) && frand() < 0.08f + 0.1f * (energy + 1.0f))
        drum_hit(0, (0.5f + 0.15f * frand()) * pa, 0);   /* now and then a kick leading into the bar */
    if (fill_bar && fill_tom && bar_pos >= en_bar_len - 4 && bd_ret != 2) {   /* (0.8.18) a fill round the toms: high,
                                                  * high, middle, low, tuned to the chord */
        static const float TR[4] = {1.68f, 1.68f, 1.335f, 1.0f};
        const int f = bar_pos - (en_bar_len - 4);
        perc_hit(1, (0.55f + 0.1f * (float)f + 0.1f * frand()) * pa, (int)(sixteenth & 1u),
                 mtof((float)(40 + (chord_pcs[0] + 8) % 12)) * TR[f & 3]);
        if (f == 3 && frand() < 0.5f)
            drum_hit(0, 0.55f * pa, 0);
    } else if (fill_bar && bar_pos >= en_bar_len - 4 && bd_ret != 2) {   /* the fill: the last beat's sixteenths, rising */
        int f = bar_pos - (en_bar_len - 4);
        drum_hit(1, (0.4f + 0.15f * (float)f) * pa, (int)(sixteenth & 1u));
        if (par[P_KIT] && f >= 2)
            snare_fire((0.4f + 0.2f * (float)(f - 2)) * pa);
        else if (!par[P_KIT] && f == 2)
            drum_hit(0, 0.6f * pa, 0);
    }
    if (par[P_KIT] == 5 && DR_HAT && par[P_PULSE] > 0 && en_bar_len == 16 &&
        (0x5AB5u >> (bar_pos & 15) & 1u)) {     /* (0.8.20) Highlife's bell: the West African timeline (x.x.x.xx.x.x.x.x
                                                  * reversed into bits), the low tone on its last two strokes of a half */
        const int p = bar_pos & 15;
        bell_hit(p == 5 || p == 12 ? 0 : 1, (p == 0 ? 0.75f : 0.55f) + 0.1f * frand(), (int)(sixteenth & 1u));
    }
    if ((par[P_KIT] == 1 || par[P_KIT] == 4 || par[P_KIT] == 5) && DR_HAT && par[P_PULSE] > 0 && drum_kb[1] > 0) {   /* (0.8.18)
                                                  * the shaker: the eighths, and with Energy the sixteenths between */
        const float e = (energy + 1.0f) * 0.5f;
        if (!(sixteenth & 1u))
            perc_hit(0, ((bar_pos & 3) == 2 ? 0.55f : 0.38f) + 0.1f * frand(), 0, 0.0f);
        else if (frand() < 0.15f + 0.6f * e)
            perc_hit(0, 0.22f + 0.08f * frand(), 1, 0.0f);
    }
    for (d = 0; d < EN_NDRUM; d++) {
        int p = drum_pos[d];
        if (drum_pat[d] >> p & 1u && (d ? DR_HAT : DR_ON) && !(fill_bar && d == 1 && bar_pos >= en_bar_len - 4))
            drum_hit(d, ((p == 0 ? 0.95f : (p & 3) == 0 ? 0.75f : 0.55f) + 0.25f * frand()) * pa,   /* accents */
                     (int)(sixteenth & 1u));
        en_drum_pos[d] = drum_pos[d];
        if (++drum_pos[d] >= drum_n[d])
            drum_pos[d] = 0;
    }
    if ((sixteenth & 3u) == 0u) {               /* the loops step in quarter notes */
        for (l = 0; l < EN_NLOOP; l++) {
            int s = loop_pos[l];
            if (loop_note[l][s] >= 0 && !loop_rest[l])
                bell_ring(l, s);
            en_loop_pos[l] = (uint8_t)s;
            if (++loop_pos[l] >= en_loop_len[l]) {
                loop_pos[l] = 0;
                loop_pass(l);
            }
        }
    }
    if (bar && change_pending && !en_frozen) {  /* chords move on the bar */
        change_pending = 0;
        chord_change();
    } else if (bar && prog_on() && !en_frozen && --prog_left <= 0) {
        prog_advance();                          /* a progression: its chords on their bars */
    }
    refrain_tick();                              /* (0.8: Dream's refrain on the bells) */
    if (!prog_on()) {
        loop16 = -1;
        en_loop_bar = -1;                        /* (0.8.9: none to show) */
        en_loop_beat = -1;
    }
    else if (loop16 >= 0) {                      /* (0.8.1) the loop's place, for the screen */
        int b, tot = 0;
        for (b = 0; b < prog_n[prog_cur]; b++)
            tot += prog_bars[prog_cur][b];
        en_loop_bars = (int16_t)tot;
        en_loop_bar = (int16_t)(loop16 / en_bar_len);
        en_loop_beat = (int16_t)(loop16 / 4);    /* (0.8.10: a beat a cell) */
    }
    theme_bar();                                 /* (0.7: a theme's sixteenth; 0.8.1: after the loop's step) */
    if (par[P_BSOUND] == 4)
        acid_step();                             /* (0.8.14) Warehouse's acid line */
    if (par[P_PADTONE] == 4)
        horn_step();                             /* (0.9) the horns' stabs */
    if (loop16 >= 0)
        loop16++;
    if (sting_pend >= 0 && (bar_pos & 3u) == 0u)
        sting_fire();                            /* a sting: on the beat */
    if ((bar_pos & 3u) == 0u)
        ans_beat();                              /* an answer waiting: it starts on the beat */
    if (++bar_pos >= en_bar_len)
        bar_pos = 0;
    sixteenth++;
    en_bars = sixteenth;
}

/* ------------------------------------------------- reverb: Dattorro's plate --- */
/* J. Dattorro, "Effect Design, Part 1", JAES 1997 (as in FoMni): a predelay, four input diffusers,
 * then a figure-eight tank of two halves, each a modulated allpass, a delay, a damping lowpass, an
 * allpass and a delay, feeding the other half. Stereo out from seven taps a side. The paper's lengths
 * are for 29761 Hz; DS() scales them to 44.1 kHz. */
#define DS(n) (((n) * 14818 + 5000) / 10000)          /* 44100 / 29761 */
#define PRE_N 1323                                   /* 30 ms */
#define EXC DS(16)
enum { L_PRE, L_IN1, L_IN2, L_IN3, L_IN4, L_APL, L_D1L, L_AP2L, L_D2L, L_APR, L_D1R, L_AP2R, L_D2R, L_N };
static const int DL_LEN[L_N] = {PRE_N, DS(142), DS(107), DS(379), DS(277), DS(672) + EXC + 2, DS(4453), DS(1800),
                                DS(3720), DS(908) + EXC + 2, DS(4217), DS(2656), DS(3163)};
#define DL_TOTAL (PRE_N + DS(142) + DS(107) + DS(379) + DS(277) + DS(672) + DS(4453) + DS(1800) + DS(3720) + DS(908) + \
                  DS(4217) + DS(2656) + DS(3163) + 2 * (EXC + 2))
/* (0.10.28) kept as 16-bit, as the tape is (half the RAM): a unit is PL_Q, so the tank has 2x (6 dB) of room over
 * full scale before it saturates (the loudest seen in the tests: 0.75); the rounding ~95 dB under full scale */
#define PL_Q 16384.0f
static int16_t pl_buf[DL_TOTAL] EN_POOL __attribute__((aligned(8)));
typedef struct {
    int16_t *b;
    int n, i;
} dl_t;
static dl_t dl[L_N];
static float pl_dk = 0.45f;                       /* (the tank's damping: less while frozen) */
static float pl_bw, pl_damp_l, pl_damp_r, pl_decay = 0.5f, pl_decay_t = 0.5f, pl_dd2 = 0.5f, lfo_s, lfo_c = 1.0f;

static inline float tap(const dl_t *d, int k)
{
    int j = d->i - k;
    return (float)d->b[j < 0 ? j + d->n : j] * (1.0f / PL_Q);
}
static inline void push(dl_t *d, float x)
{
    float q = x * PL_Q;
    q = q > 32767.0f ? 32767.0f : q < -32767.0f ? -32767.0f : q;
    d->b[d->i] = (int16_t)(q + (q >= 0.0f ? 0.5f : -0.5f));
    if (++d->i >= d->n)
        d->i = 0;
}
static inline float allpass(dl_t *d, int len, float x, float g)
{
    float z = tap(d, len), v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}
static inline float allpass_mod(dl_t *d, float len, float x, float g)
{
    int k = (int)len;
    float f = len - (float)k, z = tap(d, k) + (tap(d, k + 1) - tap(d, k)) * f, v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}

/* (0.10.28, a test: Rev test on the Nature page) the reverb at half rate: every line half as long (pl_h 1), the
 * tank run every other sample on the two averaged, its output eased between; half the RAM if kept, and half the work */
static uint8_t pl_h, pl_ph;
static float pl_lfo = 0.0001f, pl_acc, pl_l0, pl_l1, pl_r0, pl_r1, pl_sm[5];   /* (pl_sm: in and out, ~8 kHz) */
#define DSH(n) (DS(n) >> pl_h)
static inline void reverb_core(float in, float *ol, float *or_)
{
    float x, a, b, fb_l = tap(&dl[L_D2R], DSH(3163)), fb_r = tap(&dl[L_D2L], DSH(3720));
    push(&dl[L_PRE], in);
    x = tap(&dl[L_PRE], PRE_N >> pl_h);
    pl_bw += 0.6f * (x - pl_bw);
    x = allpass(&dl[L_IN1], DSH(142), pl_bw, 0.75f);
    x = allpass(&dl[L_IN2], DSH(107), x, 0.75f);
    x = allpass(&dl[L_IN3], DSH(379), x, 0.625f);
    x = allpass(&dl[L_IN4], DSH(277), x, 0.625f);
    {
        float s = lfo_s + pl_lfo * lfo_c, c = lfo_c - pl_lfo * s;
        lfo_s = s;
        lfo_c = c;
    }
    a = allpass_mod(&dl[L_APL], (float)DSH(672) + (float)(EXC >> pl_h) * lfo_s, x + pl_decay * fb_l, -0.7f);
    push(&dl[L_D1L], a);
    b = tap(&dl[L_D1L], DSH(4453));
    pl_damp_l += pl_dk * (b - pl_damp_l);
    b = allpass(&dl[L_AP2L], DSH(1800), pl_damp_l * pl_decay, pl_dd2);
    push(&dl[L_D2L], b);
    a = allpass_mod(&dl[L_APR], (float)DSH(908) + (float)(EXC >> pl_h) * lfo_c, x + pl_decay * fb_r, -0.7f);
    push(&dl[L_D1R], a);
    b = tap(&dl[L_D1R], DSH(4217));
    pl_damp_r += pl_dk * (b - pl_damp_r);
    b = allpass(&dl[L_AP2R], DSH(2656), pl_damp_r * pl_decay, pl_dd2);
    push(&dl[L_D2R], b);
    *ol = 0.6f * (tap(&dl[L_D1R], DSH(266)) + tap(&dl[L_D1R], DSH(2974)) - tap(&dl[L_AP2R], DSH(1913)) +
                  tap(&dl[L_D2R], DSH(1996)) - tap(&dl[L_D1L], DSH(1990)) - tap(&dl[L_AP2L], DSH(187)) -
                  tap(&dl[L_D2L], DSH(1066)));
    *or_ = 0.6f * (tap(&dl[L_D1L], DSH(353)) + tap(&dl[L_D1L], DSH(3627)) - tap(&dl[L_AP2L], DSH(1228)) +
                   tap(&dl[L_D2L], DSH(2673)) - tap(&dl[L_D1R], DSH(2111)) - tap(&dl[L_AP2R], DSH(335)) -
                   tap(&dl[L_D2R], DSH(121)));
}

static inline void reverb(float in, float *ol, float *or_)
{
    if (!pl_h) {
        reverb_core(in, ol, or_);
        return;
    }
    float l, r;
    pl_sm[0] += 0.68f * (in - pl_sm[0]);         /* (what can't pass at half rate, kept out: its images too) */
    in = pl_sm[0];
    if (pl_ph) {
        pl_l0 = pl_l1, pl_r0 = pl_r1;
        reverb_core(0.5f * (pl_acc + in), &pl_l1, &pl_r1);
        l = 0.5f * (pl_l0 + pl_l1), r = 0.5f * (pl_r0 + pl_r1);
    } else {
        pl_acc = in;
        l = pl_l1, r = pl_r1;
    }
    pl_ph ^= 1;
    pl_sm[1] += 0.68f * (l - pl_sm[1]), pl_sm[2] += 0.68f * (pl_sm[1] - pl_sm[2]);
    pl_sm[3] += 0.68f * (r - pl_sm[3]), pl_sm[4] += 0.68f * (pl_sm[3] - pl_sm[4]);
    *ol = pl_sm[2], *or_ = pl_sm[4];
}

static void plate_init(void)
{
    int16_t *p = pl_buf;
    int k, i;
    for (k = 0; k < L_N; k++) {
        dl[k].b = p;
        dl[k].n = (DL_LEN[k] >> pl_h) + (pl_h ? 2 : 0);
        dl[k].i = 0;
        p += DL_LEN[k];
    }
    for (i = 0; i < DL_TOTAL; i++)
        pl_buf[i] = 0;
    pl_bw = pl_damp_l = pl_damp_r = 0.0f;
    lfo_s = 0.0f;
    lfo_c = 1.0f;
    pl_lfo = pl_h ? 0.0002f : 0.0001f;
    pl_ph = 0;
    pl_acc = pl_l0 = pl_l1 = pl_r0 = pl_r1 = 0.0f;
    pl_sm[0] = pl_sm[1] = pl_sm[2] = pl_sm[3] = pl_sm[4] = 0.0f;
}

/* (0.10.28) power-on only, before the sound starts: the reverb's memory lent as scratch (the project's loader), then
 * cleared again for the reverb */
void *en_boot_scratch(uint32_t bytes) { return bytes <= sizeof pl_buf ? (void *)pl_buf : (void *)0; }
void en_boot_done(void) { plate_init(); }

/* ------------------------------------------------- echo: tape and Echoplex --- */
/* After Discreet Music's chain: an Echoplex (a short, smearing echo, ~160 ms, fed back) and a tape loop
 * (long: up to ~5.6 s, synced to the tempo), each repeat a little darker and thinner, with a little
 * wow. The tape runs at a quarter rate (11 kHz, 16-bit, mono): it loses its highs anyway. Two heads:
 * the first plays the loop's length, the second a part of it (3/4 at first). With Motion the echo
 * evolves: each head wanders across the field, the feedback leans now on one head, now on the other
 * (the repeats fall in changing patterns, left and right), and now and then the second head slides to
 * another part of the loop, as a head moved by hand (the repeats bend a little in pitch on the way).
 * The Echoplex has a second tap, for the right. */
#define TAPE_N 34700                             /* 3.1 s at 11.025 kHz (StoryBox: from 5.6 s, room for the punch-ins;
                                                  * 0.10: from 4 s, room for Groove's loops; 0.10.21: from 3.6 s, room
                                                  * for the second core; 0.10.24: from 3.3 s, the themes' strings) */
#define TAPE_SR 11025.0f
static int16_t tape[TAPE_N] EN_POOL;
static int tape_w, tape_ph;
static float tape_acc, tape_lp, tape_hp, tape_p1, tape_p2, tape_c1, tape_c2;
static const float HEAD2[5] = {0.75f, 0.6667f, 0.625f, 0.5f, 0.375f};   /* the second head's parts */
static float head2 = 0.75f, head2_t = 0.75f, head2_v;   /* its place (of the loop), target, speed */
static float fb_lean;                            /* 0..1: how much of the feedback is the second head's */
static float hg[4] = {1.0f, 0.0f, 0.0f, 1.0f};   /* the heads' pan gains: 1 left, 1 right, 2 left, 2 right */
static uint32_t head_left;                       /* samples until the second head may move */
#define PLEX_N 3550                              /* 160 ms at 22.05 kHz (0.10.28: half rate, half the RAM; it darkens
                                                  * every repeat anyway) */
#define PLEX_TAP 1350                            /* the right's tap: ~100 ms */
static int16_t plex[PLEX_N];
static int plex_w, plex_ph;
static float plex_lp, plex_lp2, plex_acc, plex_y0, plex_y1, plex_t0, plex_t1;

static inline float tape_read(float d)           /* d quarter-rate samples ago */
{
    int k = (int)d, i0, i1;
    float f = d - (float)k, a, c;
    i0 = tape_w - k;
    i1 = i0 - 1;
    if (i0 < 0)
        i0 += TAPE_N;
    if (i1 < 0)
        i1 += TAPE_N;
    a = (float)tape[i0];
    c = (float)tape[i1];
    return (a + (c - a) * f) * (1.0f / 12000.0f);
}
/* (0.10.28, a test: Tape test on the Nature page) the tape as it would sound kept as 8-bit mu-law (G.711): each
 * sample through the code and back; kept, that is half the tape's RAM, or twice the loop */
static uint8_t lab_tape;
static int16_t mulaw_rt(int16_t x)
{
    int s = x < 0, v = s ? -(int)x : (int)x, seg = 0, q, y;
    if (v > 32635)
        v = 32635;
    v += 0x84;
    for (q = v >> 7; q > 1 && seg < 7; q >>= 1)
        seg++;
    q = (v >> (seg + 3)) & 0x0F;                 /* (the code: s, seg, q; then back) */
    y = (((q << 3) + 0x84) << seg) - 0x84;
    return (int16_t)(s ? -y : y);
}
static inline int16_t s16(float x)
{
    x *= 12000.0f;
    return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x);
}

static void echo_time(void)
{
    int i = par[P_ETIME];
    float beat, t;
    if (par[P_TEMPO] <= 0)
        return;                                  /* not yet (en_init applies in order) */
    beat = 60.0f / (float)par[P_TEMPO];
    t = ETIME_BEATS[i] * beat;
    while (t * TAPE_SR > (float)(TAPE_N - 8) && i > 0)
        t = ETIME_BEATS[--i] * beat;             /* too long for the tape: the next shorter */
    if (t * TAPE_SR > (float)(TAPE_N - 8))
        t = (float)(TAPE_N - 8) / TAPE_SR;
    echo_len_t = t * TAPE_SR;
    if (echo_len <= 0.0f)
        echo_len = echo_len_t;
}

/* once a chunk: where the heads sit in the field, how the feedback leans, the second head's slide */
static void heads_step(uint32_t n)
{
    float p, want, vmax;
    int i;
    for (i = 0; i < 2; i++) {
        p = fm_clampf((i ? 0.7f : -0.7f) + 0.9f * motion * mod[6 + i].v, -1.0f, 1.0f);
        p = (p + 1.0f) * (FM_PI / 4.0f);
        hg[2 * i] = fm_cosf(p);
        hg[2 * i + 1] = fm_sinf(p);
    }
    fb_lean = 0.25f * motion * (1.0f + mod[8].v);
    if (head_left <= n) {
        head_left = (uint32_t)((20.0f + 40.0f * frand()) * EN_SR);
        if (en_playing && !en_frozen && !en_g_on && frand() < motion)
            head2_t = HEAD2[(int)(frand() * 4.999f)];
    } else {
        head_left -= n;
    }
    /* its speed (a part of the loop per tape sample): at most a bend of ~14 cents, easing in and out */
    vmax = 0.008f / fm_maxf(echo_len, 100.0f);
    want = fm_clampf((head2_t - head2) * (1.0f / (2.0f * TAPE_SR)), -vmax, vmax);
    head2_v += (want - head2_v) * fm_minf((float)n * (1.0f / EN_SR), 1.0f);
}

/* one sample of both: the input (a mono send) to the tape's heads (el, er) and the Echoplex (xl, xr) */
static inline void echoes(float in, float *el, float *er, float *xl, float *xr)
{
    float y, yt;                                 /* the Echoplex: 160 ms, fed back, darker; every other sample, the
                                                  * two in between averaged in and the reads eased between */
    if (plex_ph) {
        int t = plex_w - PLEX_TAP;
        plex_y0 = plex_y1, plex_t0 = plex_t1;
        plex_y1 = (float)plex[plex_w] * (1.0f / 12000.0f);
        plex_t1 = (float)plex[t < 0 ? t + PLEX_N : t] * (1.0f / 12000.0f);
        plex[plex_w] = s16(0.5f * (plex_acc + in) + 0.55f * plex_lp);
        if (++plex_w >= PLEX_N)
            plex_w = 0;
        y = plex_y0 + 0.5f * (plex_y1 - plex_y0), yt = plex_t0 + 0.5f * (plex_t1 - plex_t0);
    } else {
        plex_acc = in;
        y = plex_y1, yt = plex_t1;
    }
    plex_ph ^= 1;
    plex_lp += 0.35f * (y - plex_lp);
    plex_lp2 += 0.35f * (yt - plex_lp2);
    *xl = plex_lp;
    *xr = plex_lp2;
    tape_acc += in + 0.3f * plex_lp;
    if (++tape_ph >= 4) {                        /* the tape, a quarter of the time */
        float d, h1, h2, fb;
        tape_ph = 0;
        echo_len += (echo_len_t - echo_len) * 0.001f;
        head2 += head2_v;
        d = echo_len * (1.0f + 0.003f * motion * mod[5].v);   /* wow */
        if (d > (float)(TAPE_N - 4))
            d = (float)(TAPE_N - 4);
        h1 = tape_read(d);
        h2 = tape_read(d * head2);
        tape_lp += 0.55f * (h1 + fb_lean * (h2 - h1) - tape_lp);   /* each time round: darker, thinner */
        tape_hp += 0.03f * (tape_lp - tape_hp);
        fb = tape_lp - tape_hp;
        if (++tape_w >= TAPE_N)
            tape_w = 0;
        tape[tape_w] = s16(tape_acc * 0.25f + echo_fb * fb);
        if (lab_tape)
            tape[tape_w] = mulaw_rt(tape[tape_w]);
        tape_acc = 0.0f;
        tape_p1 = tape_c1;
        tape_p2 = tape_c2;
        tape_c1 = h1;
        tape_c2 = h2;
    }
    {   /* between the tape's samples: a line from the last to the next; then to the field */
        float f = (float)tape_ph * 0.25f;
        float h1 = tape_p1 + (tape_c1 - tape_p1) * f, h2 = tape_p2 + (tape_c2 - tape_p2) * f;
        *el = hg[0] * h1 + hg[2] * h2;
        *er = hg[1] * h1 + hg[3] * h2;
    }
}

/* ------------------------------------------------------------ parameters --- */
static int pulse;
static uint32_t ext_age;

int en_g_tempo(void) { return par[P_TEMPO]; }   /* (0.10.5, for the host's tests) */
static void tempo_set(void) { step_len = EN_SR * 60.0f / ((float)par[P_TEMPO] * 4.0f); }

static void apply(int p, int v)
{
    const en_param_t *pi = &PARAMS[p];
    if (v < pi->lo)
        v = pi->lo;
    if (v > pi->hi)
        v = pi->hi;
    if ((p == P_BASS || p == P_PULSE) && !en_g_on) {   /* (0.10.32) a playing part turned to 0: it leaves by density,
                                                  * its level held till it has gone */
        const int i = p == P_PULSE;
        if (v == 0 && par[p] > 0 && en_playing && dn[i]) {
            lv_out[i] = 1;
            return;
        }
        lv_out[i] = 0;
    }
    par[p] = (int16_t)v;
    switch (p) {
    case P_PAD: pad_vol = (float)(v * v) * 0.0001f; break;
    case P_BELLS: bell_vol = (float)(v * v) * 0.0001f * (1.0f + 0.3f * energy); break;
    case P_BASS: bass_vol = (float)(v * v) * 0.0001f; break;
    case P_PULSE: pulse_vol = (float)(v * v) * 0.0001f * (1.0f + 0.45f * energy); break;
    case P_ENERGY:                               /* Energy: the levels, the hits and the brightness again, through it */
        energy = (float)(v - 50) * 0.02f;
        apply(P_BELLS, par[P_BELLS]);
        apply(P_PULSE, lv_out[1] ? 0 : par[P_PULSE]);
        apply(P_BRIGHT, par[P_BRIGHT]);
        drums_pattern();
        break;
    case P_HITS: drums_pattern(); break;
    case P_BSOUND: break;
    case P_GLIDE: glide_k = 1.0f / ((0.02f + 0.012f * (float)v) * EN_SR); break;   /* 20 ms .. 1.2 s */
    case P_SWING: swing = (float)v * 0.005f; break;      /* the off sixteenths up to half a step late */
    case P_FREEDOM: freedom = (float)v * 0.01f; break;
    case P_LLEVEL: lead_vol = (float)(v * v) * 0.0001f; break;
    case P_LTONE: lead_tone = (float)v * 0.01f; break;
    case P_LGLIDE: lead_glide_t = v ? 0.01f + 0.004f * (float)v : 0.0f; break;   /* to 0.41 s */
    case P_TENSION: tension = (float)v * 0.01f; break;
    case P_METER: meter_next = (uint8_t)(v != 0); break;
    case P_KIT: drums_pattern(); break;
    case P_HATS:
        hat_f = 0.55f + 0.0070f * (float)v;               /* the high-pass: ~4 kHz dark .. ~10 kHz bright */
        hat_open = 0.6f - 0.0035f * (float)v;             /* the open hat: long and soft .. short and crisp */
        break;
    case P_DRIFT:
        if (drift_total > 0.0f) {                /* keep the progress, at the new pace */
            float frac = drift_left / drift_total;
            drift_total = drift_secs(v) * EN_SR;
            drift_left = frac * drift_total;
        }
        break;
    case P_ECHO: echo_send = (float)(v * v) * 0.0001f; break;
    case P_ETIME: echo_time(); break;
    case P_REVERB: rev_send = (float)(v * v) * 0.0001f; break;
    case P_SIZE:
        pl_decay_t = 0.6f + 0.375f * (float)v * 0.01f;     /* to 0.975: a long hall */
        echo_fb = 0.5f + 0.32f * (float)v * 0.01f;
        break;
    case P_BRIGHT: bright = fm_clampf((float)v + 25.0f * energy, 0.0f, 100.0f); break;
    case P_SWELL: swell = (float)v; break;
    case P_EVOLVE: evolve = (float)v * 0.01f; break;
    case P_BTONE: btone = (float)v * 0.01f; break;
    case P_PADTONE: pad_handoff(); break;        /* the voices cross over as they did for a new key */
    case P_MOTION: motion = (float)v * 0.01f; break;
    case P_BOCT:                                 /* let it be heard now: a bell from the first loop */
        if (en_playing && nsteps) {
            int l, k;
            for (l = 0; l < EN_NLOOP; l++)
                for (k = 0; k < en_loop_len[l]; k++)
                    if (loop_note[l][k] >= 0) {
                        bell_ring(l, k);
                        return;
                    }
        }
        break;
    case P_TUNE: tunefac = fm_exp2f((float)v * (1.0f / 1200.0f)); break;
    case P_TEMPO:
        tempo_set();
        echo_time();
        break;
    case P_ROOT:
        if (nsteps) {
            pad_retarget();
            pad_handoff();
            bass_to(chord_pcs[0]);
        }
        break;
    case P_MIDI:
        if (!v)
            en_midi_out(0xB0, 123, 0);
        break;
    default: break;
    }
}

static void pool_set(uint32_t p)
{
    pool = (p | 1u) & 0xFFFu;
    scale_set();
    if (deg >= nsteps)
        deg = 0;
    pad_retarget();
    pad_handoff();
    bass_to(chord_pcs[0]);
}

static void regrow(void)                        /* a new piece: fresh loops, home chord, patterns home */
{
    int l;
    for (l = 0; l < EN_NLOOP; l++) {
        loop_regrow(l);
        loop_rest[l] = 0;
    }
    deg = 0;
    chord_x = 0;
    pad_retarget();
    pad_handoff();
    bass_to(chord_pcs[0]);
    bass.rest = 0;
    pulse_rest = 0;
    en_pulse_rest = 0;
    drums_pattern();
    acid_gen();
    drift_reset();
    change_pending = 0;
}

static void notes_off(void)
{
    int i;
    for (i = 0; i < 5; i++)
        en_midi_out(0xB0 | (uint32_t)i, 123, 0);
    en_midi_out(0xB9, 123, 0);
}

static void quiet(void)
{
    int i;
    for (i = 0; i < NBELL; i++)
        bell[i].on = 0;
    for (i = 0; i < NLEAD; i++)
        lead[i].on = 0;
    for (i = 0; i < EN_NDRUM; i++)
        drum[i].on = 0, drum[i].wait = 0;
    for (i = 0; i < EN_NPAD; i++)
        pad[i].amp = 0.0f;
    bass.amp = 0.0f;
    notes_off();
}

void en_init(void)
{
    int i;
    for (i = 0; i <= SN; i++)
        sint[i] = (int16_t)(32767.0f * fm_sinf((float)i * (FM_TWO_PI / (float)SN)) + (i < SN / 2 ? 0.5f : -0.5f));
    plate_init();
    for (i = 0; i < TAPE_N; i++)
        tape[i] = 0;
    for (i = 0; i < PLEX_N; i++)
        plex[i] = 0;
    tape_w = plex_w = tape_ph = plex_ph = 0;
    plex_acc = plex_y0 = plex_y1 = plex_t0 = plex_t1 = 0.0f;
    head2 = head2_t = 0.75f;
    head2_v = 0.0f;
    echo_len = 0.0f;
    q_r = q_w = 0;
    for (i = 0; i < NMOD; i++) {
        mod[i].v = mod[i].tgt = 0.0f;
        mod[i].left = 0;
    }
    for (i = 0; i < EN_NPAD; i++) {
        pad[i].note = pad[i].target = (float)(50 + 7 * i);
        pad[i].pan = PAD_PAN[i];
        pad[i].amp = 0.0f;
        pad[i].ph[0] = 0.0f;
        pad[i].ph[1] = 0.37f;
        pad[i].vib = 0.3f * (float)i;
        pad[i].midi_note = 0;
        pad[i].hf = 1.0f;
        pad[i].hand = 0;
    }
    arcm = 0.0f;
    pad_gain = 0.0f;
    for (i = 0; i < P_NPARAMS; i++)
        apply(i, PARAMS[i].def);
    pool_set(EN_MODE_POOL[par[P_MODE]]);
    for (i = 0; i < EN_NPAD; i++)
        pad[i].note = pad[i].target;
    bass.note = bass.target;
    for (i = 0; i < EN_NLOOP; i++) {
        loop_pos[i] = 0;
        loop_regrow(i);
    }
    drums_pattern();
    acid_gen();
    drift_reset();
    pl_decay = pl_decay_t;
}


static void play_start(int from_top);
/* ------------------------------------------------------------- Groove --- */
/* (0.10) Groove mode. Four lanes of notes, played back over the clock, each its own length; the story's own parts
 * rest. A lane records as it is played (the second REC closes it on the nearest beat, or a Length set closes it
 * itself), overdubs pass by pass (each pass undoable), and changes length while it plays: longer repeats it,
 * shorter plays its start, nothing lost. Time: 96 ticks a beat; a tick's events fire as the tick starts (the render
 * cut at each tick), off-sixteenths swung by Swing. Out and in land on the bar; a lane out keeps its place. The
 * notes live in the pool (the tape echo gave up 0.4 s for them): 1024, shared out between the lanes */
#define GEV_N 1024
static en_gev_t gev[GEV_N] EN_POOL;
static const uint16_t GOFF[EN_GL] = {0, 160, 384, 544, 896}, GCAP[EN_GL] = {160, 224, 160, 352, 128};   /* (0.10.11: Lead's
                                                  * from the others') */
typedef struct {
    uint16_t n, base, len, want;                 /* notes; the recorded loop (ticks, 0: none), as it plays; Length set
                                                  * (beats, 0 Auto) */
    uint8_t state, pass, mute, pend, free;       /* (0.10.2) free: the groove's first loop, played in your own time */
    int32_t origin;                              /* the tick its loop starts on */
    uint32_t s0;                                 /* (free) the sample its first note fell on */
} glane_t;
static glane_t gl[EN_GL];
static volatile uint8_t g_hold;                  /* (0.10.12) the lanes being saved or loaded: the clock waits */
volatile uint8_t en_g_on, en_g_state[EN_GL], en_g_mute[EN_GL], en_g_pend[EN_GL];
volatile uint16_t en_g_len[EN_GL], en_g_base[EN_GL], en_g_pos[EN_GL], en_g_n[EN_GL];
volatile uint32_t en_g_tick;
volatile float en_g_glow[EN_GL];
volatile uint8_t en_g_free, en_g_bpm, en_g_beats;   /* (0.10.2) a first loop in its own time; the tempo and beats it set */
volatile uint16_t en_g_bpmn;                     /* (counts the tempos set, for the screen) */
static uint32_t g_samp;                          /* samples since Groove began */
static int32_t g_ti;                             /* ticks since PLAY: whole, and the tick's part gone (no doubles on
                                                  * the FM-1) */
static float g_fr;
static uint32_t g_pul;                           /* the clock's pulses since PLAY (4 ticks each) */
static int32_t g_done = -1;                      /* the last tick fired */
static uint8_t g_q[EN_GL] = {1, 1, 1, 1, 1};     /* (0.10.19: each lane its own Quantize) */
static struct { int8_t lane, note; uint8_t vel; int32_t wait; } gq[16];   /* swung notes waiting (lane + 1; 0 free) */
static struct { int8_t lane, note; int32_t due; } goffq[24];   /* (0.10.3) releases due (lane + 1; 0 free), at a tick */
#define GDUR_HELD 0xFFFFu                        /* (a note still held as it was recorded) */

const en_gev_t *en_gevents(int lane, int *n)
{
    lane = lane < 0 || lane >= EN_GL ? 0 : lane;
    *n = gl[lane].n;
    return &gev[GOFF[lane]];
}
static void g_pub(int l)
{
    en_g_state[l] = gl[l].state;
    en_g_mute[l] = gl[l].mute;
    en_g_pend[l] = gl[l].pend;
    en_g_len[l] = gl[l].len;
    en_g_base[l] = gl[l].base;
    en_g_n[l] = gl[l].n;
}
static void gdrum(int id, float v)               /* a Drums-lane sound */
{
    const float r = mtof((float)(40 + (chord_pcs[0] + 8) % 12));   /* (the toms round the chord's root) */
    if (id == 0)
        g_pump_env = 1.0f;                       /* (0.10.15) Pump: the kick ducks the rest */
    switch (id) {
    case 0: drum_fire(0, v); break;
    case 1: snare_fire(v); break;
    case 2: drum_fire(1, v); break;
    case 3: drum_fire(2, v); break;
    case 4: shaker_fire(v); break;
    case 5: ride_fire(v); break;
    case 6: tom_fire(v, r * 1.0f); break;
    case 7: tom_fire(v, r * 1.335f); break;
    case 8: tom_fire(v, r * 1.78f); break;
    case 9: perc_fire(dk_now()->perc[0], v); break;   /* (0.10.22: the kit's two) */
    default: perc_fire(dk_now()->perc[1], v); break;
    }
}
static void horn_hit(float vel, float len, int off, int fall);
/* (0.10.5) the Pad lane: the notes you play, as you play them, up to four at once (the pad's four voices; a fifth
 * takes the oldest), held while held. Nothing from the story: no scale, no chords made for you */
static uint32_t g_pad_clock;
static void g_pad_on(int note, float vel)
{
    int i, k = -1;
    for (i = 0; i < EN_NPAD; i++)                /* the same note again: that voice */
        if (pad[i].gn == note + 1)
            k = i;
    for (i = 0; i < EN_NPAD && k < 0; i++)       /* a free voice, quietest first */
        if (!pad[i].gn && (k < 0 || pad[i].hf < pad[k].hf))
            k = i;
    if (k < 0)
        for (i = 0, k = 0; i < EN_NPAD; i++)     /* all held: the oldest */
            if (pad[i].gage < pad[k].gage)
                k = i;
    {
        pad_t *v = &pad[k];
        v->target = v->note = (float)note;
        v->voices = (uint8_t)pad_tone();
        v->gn = (uint8_t)(note + 1);
        v->gg = 0.55f + 0.45f * vel;
        v->gage = ++g_pad_clock;
        v->tk = pres && !v->voices ? 0.06f * pres_oct * vel : 0.0f;   /* (0.10.24) the tink, struck */
        v->tph = 0.0f;
        if (v->hf < 0.02f)
            v->amp = 0.0f;
        en_chord[k] = (uint8_t)note;
    }
}
static void g_pad_off(int note)
{
    int i;
    for (i = 0; i < EN_NPAD; i++)
        if (pad[i].gn == note + 1) {
            pad[i].gn = 0;
            pad[i].gg = 0.0f;
        }
}
static void g_pad_reset(int story)               /* all let go; back to the story: its voices whole again */
{
    int i;
    for (i = 0; i < EN_NPAD; i++) {
        pad[i].gn = 0;
        pad[i].gg = 0.0f;
        if (story)
            pad[i].hf = 1.0f;
    }
}
static void g_bass_on(int note, float vel)       /* (0.10.3) the Bass lane: the bass on this note, struck */
{
    bass.target = (float)note;
    if (bass.amp < 1e-3f)
        bass.note = (float)note;
    bass.pluck = 1.0f;
    bass.thump = fm_maxf(bass.thump, 0.55f + 0.45f * vel);
    bass.tk = 1.0f;
    bass.rest = 0;
    if (bass.midi_note)
        midi(0x82, bass.midi_note, 0);
    bass.midi_note = (uint8_t)note;
    midi(0x92, (uint32_t)note, (uint32_t)(40.0f + 80.0f * vel));
}
static void g_sound(int lane, int note, int vel)  /* a lane's note, heard */
{
    const float v = (float)vel * (1.0f / 127.0f);
    if (lane == EN_GL_DRUMS)
        gdrum(note, v);
    else if (gsyn_w[lane])                       /* (0.10.6) a synth sound */
        syn_on(lane, note, v);
    else if (lane == EN_GL_KEYS)
        bell_voice(1, note, 0.25f + 0.65f * v, 0);
    else if (lane == EN_GL_BASS)
        g_bass_on(note, v);
    else if (lane == EN_GL_LEAD)                 /* (0.10.11) the Lead: the story's lead instruments */
        lead_note_on(note, vel);
    else
        g_pad_on(note, v);
    en_g_glow[lane] = 1.0f;
}
static void g_sound_off(int lane, int note)      /* (0.10.3) its release (the bass, the chords; the rest ring out) */
{
    if (lane != EN_GL_DRUMS)
        syn_off(lane, note);                     /* (0.10.6: whichever sound it was struck in) */
    if (lane == EN_GL_BASS && bass.midi_note == note) {
        bass.rest = 1;
        midi(0x82, (uint32_t)note, 0);
        bass.midi_note = 0;
    } else if (lane == EN_GL_CHORDS)
        g_pad_off(note);
    else if (lane == EN_GL_LEAD)
        lead_note_off(note);
}
/* (0.10.26) Synth's arp: the notes held, in the order pressed, played one at a time on its speed's grid (Groove's ticks,
 * 96 a beat), up, down, up and down or at random, over 1 .. 4 octaves; each held for Length's share of its step */
static const uint8_t S_ARATE[EN_S_NRATE] = {96, 48, 32, 24, 16, 12};   /* 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 */
static void s_arp_release(void)
{
    if (en_s_arp_note >= 0)
        g_sound_off(EN_GL_LEAD, en_s_arp_note);
    en_s_arp_note = -1;
    s_aoff = -1;
}
static void s_arp_hold(int note, int vel, int on)  /* a key, while the arp is on */
{
    int i, k = -1;
    for (i = 0; i < s_nh; i++)
        if (s_held[i] == note)
            k = i;
    if (on && k < 0 && s_nh < 16) {
        if (!s_nh)
            s_acnt = 0;                          /* (a new chord: from its start) */
        s_held[s_nh] = (uint8_t)note, s_hvel[s_nh] = (uint8_t)vel, s_nh++;
    } else if (!on && k >= 0) {
        for (i = k; i + 1 < s_nh; i++)
            s_held[i] = s_held[i + 1], s_hvel[i] = s_hvel[i + 1];
        s_nh--;
    }
}
static void s_arp_tick(int32_t T)               /* each tick, while it plays */
{
    const int R = S_ARATE[s_v[EN_S_ARATE] < EN_S_NRATE ? s_v[EN_S_ARATE] : 3];
    int srt[16], n = s_nh, i, j, tot, k, pat = s_v[EN_S_APAT], o = s_v[EN_S_AOCT] < 1 ? 1 : s_v[EN_S_AOCT];
    if (en_s_arp_note >= 0 && s_aoff >= 0 && T >= s_aoff)
        s_arp_release();
    if (!pat || !n || T % R)
        return;
    for (i = 0; i < n; i++)                      /* the notes, low to high */
        srt[i] = s_held[i];
    for (i = 1; i < n; i++)
        for (j = i; j > 0 && srt[j - 1] > srt[j]; j--)
            k = srt[j], srt[j] = srt[j - 1], srt[j - 1] = k;
    tot = n * (o > 4 ? 4 : o);
    if (pat == 1)
        k = (int)(s_acnt % (uint32_t)tot);
    else if (pat == 2)
        k = tot - 1 - (int)(s_acnt % (uint32_t)tot);
    else if (pat == 3 && tot > 1) {
        k = (int)(s_acnt % (uint32_t)(2 * tot - 2));
        if (k >= tot)
            k = 2 * tot - 2 - k;
    } else if (pat == 4)
        k = (int)(frand() * (float)tot) % tot;
    else
        k = 0;
    s_acnt++;
    s_arp_release();
    j = srt[k % n] + 12 * (k / n);
    j = j > 120 ? 120 : j;
    g_sound(EN_GL_LEAD, j, s_hvel[0] ? s_hvel[0] : 100);
    en_s_arp_note = (int8_t)j;
    en_s_arp_step = (uint8_t)(en_s_arp_step + 1);
    s_aoff = T + (int32_t)fm_maxf(1.0f, (float)R * (float)(s_v[EN_S_AGATE] < 5 ? 5 : s_v[EN_S_AGATE]) * 0.01f);
    if (s_v[EN_S_AGATE] >= 100)
        s_aoff = T + R;                          /* (all of it: let go as the next begins) */
}
static int g_find(const en_gev_t *e, int n, int t)   /* the first note at or after tick t */
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int m = (lo + hi) >> 1;
        if ((int)e[m].t < t)
            lo = m + 1;
        else
            hi = m;
    }
    return lo;
}
static int32_t g_now(void) { return g_ti; }
static void g_drop_undone(int l)                 /* a new pass: what was undone is gone for good */
{
    en_gev_t *e = &gev[GOFF[l]];
    int i, k = 0;
    for (i = 0; i < gl[l].n; i++)
        if (e[i].hid != 1)
            e[k++] = e[i];
    gl[l].n = (uint16_t)k;
}
static void g_close(int l, int ticks)            /* the first pass ends: the loop is this long */
{
    glane_t *L = &gl[l];
    en_gev_t *e = &gev[GOFF[l]];
    int i, k = 0;
    if (ticks < EN_GPPQ)
        ticks = EN_GPPQ;
    if (ticks > 64 * EN_GPPQ)
        ticks = 64 * EN_GPPQ;
    for (i = 0; i < L->n; i++)                   /* (a note past the end: it was meant for the top) */
        if (e[i].t >= ticks) {
            e[i].t = (uint16_t)(e[i].t % ticks);
        }
    for (i = 1; i < L->n; i++) {                 /* sorted again */
        en_gev_t x = e[i];
        int j = i - 1;
        while (j >= 0 && e[j].t > x.t) {
            e[j + 1] = e[j];
            j--;
        }
        e[j + 1] = x;
    }
    (void)k;
    L->base = L->len = (uint16_t)ticks;
    L->state = EN_GS_PLAY;
    g_pub(l);
}
/* (0.10.2) the groove's first loop, played in your own time, closed by REC on the next downbeat: taken to be 4, 8, 16
 * or 32 beats (a Length set: that), whichever makes a tempo nearest the story's; the tempo set from it, the notes put
 * on its grid (a step tighter than the quantize, as with a Length set), and the clock started from its top */
static void g_free_close(int l)
{
    glane_t *L = &gl[l];
    en_gev_t *e = &gev[GOFF[l]];
    const float d = (float)(g_samp - L->s0) * (1000.0f / EN_SR), cur = (float)par[P_TEMPO];
    static const uint8_t NB[4] = {4, 8, 16, 32};
    float best = 1e9f, bpm = cur;
    int beats = 4, i, k, qs = g_q[l] + 1;
    for (k = 0; k < 4; k++) {
        const int n = L->want ? L->want : NB[k];
        const float b = (float)n * 60000.0f / fm_maxf(d, 200.0f), r = b > cur ? b / cur : cur / b,
                    out = b < 30.0f ? 30.0f / b : b > 160.0f ? b / 160.0f : 1.0f;   /* (out of range: last resort) */
        if (r * out * out < best) {
            best = r * out * out;
            beats = n;
            bpm = fm_clampf(b, 30.0f, 160.0f);
        }
        if (L->want)
            break;
    }
    par[P_TEMPO] = (int16_t)(bpm + 0.5f);
    tempo_set();
    en_g_bpm = (uint8_t)par[P_TEMPO];
    en_g_beats = (uint8_t)beats;
    en_g_bpmn++;
    {
        const int32_t len = beats * EN_GPPQ;
        for (i = 0; i < L->n; i++) {             /* milliseconds to ticks, on the grid */
            int32_t t = (int32_t)((float)e[i].t * (float)len / fm_maxf(d, 1.0f) + 0.5f), q;
            q = (t + EN_GPPQ / 8) / (EN_GPPQ / 4) * (EN_GPPQ / 4);
            if (qs >= 2)
                t = q;
            else if (qs == 1)
                t += (q - t) / 2;
            t %= len;
            e[i].t = (uint16_t)t;
            if (e[i].dur && e[i].dur != GDUR_HELD)   /* (0.10.3) its length too */
                e[i].dur = (uint16_t)fm_maxf((float)e[i].dur * (float)len / fm_maxf(d, 1.0f), 6.0f);
        }
    }
    L->free = 0;
    en_g_free = 0;
    g_close(l, beats * EN_GPPQ);                 /* (sorted there) */
    play_start(1);                               /* the clock from the loop's top: now */
    en_playing = 1;
}
static void g_record(int l, int note, int vel)   /* a note played while the lane records: where it was heard */
{
    glane_t *L = &gl[l];
    en_gev_t *e = &gev[GOFF[l]];
    int32_t t = g_now() - L->origin, q, i, raw;
    if (L->free) {                               /* (0.10.2) in your own time: kept in milliseconds, till the tempo's known */
        const uint32_t ms = (g_samp - L->s0) / (uint32_t)(EN_SR / 1000.0f);
        if (L->n >= GCAP[l])
            return;
        e[L->n].t = (uint16_t)(ms > 65000u ? 65000u : ms);
        e[L->n].dur = l == EN_GL_DRUMS ? 0 : GDUR_HELD;
        e[L->n].note = (uint8_t)note;
        e[L->n].vel = (uint8_t)vel;
        e[L->n].pass = L->pass;
        e[L->n].hid = 0;
        L->n++;
        en_g_n[l] = L->n;
        return;
    }
    if (L->state == EN_GS_DUB) {
        t %= (int32_t)L->len;
        if (t < 0)
            t += L->len;
    } else if (t < 0)
        t = 0;
    raw = t;
    q = (t + EN_GPPQ / 8) / (EN_GPPQ / 4) * (EN_GPPQ / 4);   /* the nearest sixteenth */
    {
        const int qs = g_q[l] + (L->want ? 1 : 0);  /* (0.10.1, Zach) a Length set: a step tighter (Off: Light, Light: Tight) */
        if (qs >= 2)
            t = q;
        else if (qs == 1)
            t += (q - t) / 2;
    }
    if (L->state == EN_GS_DUB && t >= (int32_t)L->len)
        t -= L->len;
    if (L->n >= GCAP[l])
        return;                                  /* full */
    i = g_find(e, L->n, (int)t + 1);
    {
        int j;
        for (j = L->n; j > i; j--)
            e[j] = e[j - 1];
    }
    e[i].t = (uint16_t)t;
    e[i].dur = l == EN_GL_DRUMS ? 0 : GDUR_HELD;
    e[i].note = (uint8_t)note;
    e[i].vel = (uint8_t)vel;
    e[i].pass = L->pass;
    e[i].hid = (uint8_t)(L->state == EN_GS_DUB && t > raw && t - raw < EN_GPPQ / 2 ? 2 : 0);   /* (moved a little ahead,
                                                  * heard as played: not again as the loop passes it just now) */
    L->n++;
    en_g_n[l] = L->n;
}
static void g_release(int l, int note)          /* (0.10.3) a recorded note let go: how long it was held */
{
    glane_t *L = &gl[l];
    en_gev_t *e = &gev[GOFF[l]];
    int i;
    for (i = L->n - 1; i >= 0; i--)
        if (e[i].note == note && e[i].dur == GDUR_HELD && e[i].pass == L->pass) {
            int32_t d;
            if (L->free)
                d = (int32_t)((g_samp - L->s0) / (uint32_t)(EN_SR / 1000.0f)) - (int32_t)e[i].t;   /* (ms, for now) */
            else {
                const int32_t len = L->len ? L->len : 64 * EN_GPPQ;
                d = ((g_now() - L->origin) % len + len) % len - (int32_t)e[i].t;
                if (d < 0)
                    d += len;
            }
            e[i].dur = (uint16_t)(d < 6 ? 6 : d > 60000 ? 60000 : d);
            return;
        }
}
static void play_start(int from_top);
static void tape_play(int start);
static void g_note(int l, int note, int vel, int on)
{
    if (en_s_on && l == EN_GL_LEAD) {            /* (0.10.26) Synth: heard at once, whatever the tape (stopped: it lets
                                                  * go); the arp's when it plays; nothing recorded */
        if (on && (!en_playing || ts)) {
            tape_play(-1);
            if (!en_playing)
                play_start(1);
        }
        if (s_v[EN_S_APAT]) {
            s_arp_hold(note, vel, on);
            if (!s_nh)
                s_arp_release();
        } else if (on) {
            g_sound(l, note, vel);
            if (gsyn_w[l])
                midi(0x94, (uint32_t)note, (uint32_t)vel);
        } else {
            g_sound_off(l, note);
            if (gsyn_w[l])
                midi(0x84, (uint32_t)note, 0);
        }
        return;
    }
    if (!on) {                                   /* (0.10.3) a release: heard; recorded, if its note was */
        if (l != EN_GL_DRUMS) {
            g_sound_off(l, note);
            if (gl[l].state == EN_GS_REC || gl[l].state == EN_GS_DUB || gl[l].state == EN_GS_PLAY)
                g_release(l, note);
        }
        return;
    }
    g_sound(l, note, vel);
    if (gl[l].state == EN_GS_ARM) {              /* (0.10.1, Zach) armed: the first note starts it, from its nearest beat */
        int k, any = 0;
        for (k = 0; k < EN_GL; k++)
            if (k != l && gl[k].base)
                any = 1;
        gl[l].free = (uint8_t)!any;              /* (0.10.2) nothing else looping: in your own time, the tempo from it */
        gl[l].s0 = g_samp;
        en_g_free = gl[l].free;
        gl[l].origin = gl[l].free ? g_now() : (g_now() + EN_GPPQ / 2) / EN_GPPQ * EN_GPPQ;
        gl[l].state = EN_GS_REC;
        g_pub(l);
    }
    if (gl[l].state == EN_GS_REC || gl[l].state == EN_GS_DUB)
        g_record(l, note, vel);
}
static void g_rec(int l, int cmd)
{
    glane_t *L = &gl[l];
    en_gev_t *e = &gev[GOFF[l]];
    int i, p;
    switch (cmd) {
    case EN_GREC:
        if (L->state == EN_GS_EMPTY) {           /* the first pass: armed, waiting for the first note (0.10.1) */
            if (!en_playing)
                play_start(1), en_playing = 1;
            L->n = 0;
            L->pass = 1;
            L->state = EN_GS_ARM;
        } else if (L->state == EN_GS_ARM) {      /* armed, no note yet: not after all */
            L->state = EN_GS_EMPTY;
            L->free = 0;
        } else if (L->state == EN_GS_REC && L->free) {   /* (0.10.2) the first loop: the tempo from it */
            g_free_close(l);
        } else if (L->state == EN_GS_REC) {      /* closed, on the nearest beat */
            int32_t d = g_now() - L->origin;
            g_close(l, (int)((d + EN_GPPQ / 2) / EN_GPPQ * EN_GPPQ));
        } else if (L->state == EN_GS_PLAY) {     /* an overdub: a longer loop's repeats made real first */
            g_drop_undone(l);
            if (L->len > L->base && L->base) {
                int n0 = L->n, r, reps = L->len / L->base;
                for (r = 1; r < reps; r++)
                    for (i = 0; i < n0 && L->n < GCAP[l]; i++) {
                        e[L->n] = e[i];
                        e[L->n].t = (uint16_t)(e[i].t + r * L->base);
                        L->n++;
                    }
                L->base = L->len;
            }
            L->pass++;
            L->state = EN_GS_DUB;
        } else {
            L->state = EN_GS_PLAY;
        }
        break;
    case EN_GCLEAR:
        L->free = 0;
        en_g_free = 0;
        L->n = L->base = L->len = 0;
        L->pass = 0;
        L->state = EN_GS_EMPTY;
        break;
    case EN_GUNDO:                               /* the last pass that shows: hidden */
        for (p = 0, i = 0; i < L->n; i++)
            if (e[i].hid != 1 && e[i].pass > p)
                p = e[i].pass;
        for (i = 0; i < L->n; i++)
            if (e[i].pass == p)
                e[i].hid = 1;
        if (L->state == EN_GS_DUB)
            L->state = EN_GS_PLAY;
        break;
    default:                                     /* redo: the first pass hidden, back */
        for (p = 255, i = 0; i < L->n; i++)
            if (e[i].hid == 1 && e[i].pass < p)
                p = e[i].pass;
        for (i = 0; i < L->n; i++)
            if (e[i].pass == p && e[i].hid == 1)
                e[i].hid = 0;
        break;
    }
    g_pub(l);
}
static void g_len(int l, int beats)
{
    glane_t *L = &gl[l];
    L->want = (uint16_t)beats;
    if (L->base && L->state != EN_GS_REC)
        L->len = (uint16_t)(beats ? beats * EN_GPPQ : L->base);
    g_pub(l);
}
static int32_t g_wait(void)                      /* samples to the next swung note; 0 none */
{
    int i;
    int32_t w = 0;
    for (i = 0; i < 16; i++)
        if (gq[i].lane > 0 && gq[i].wait > 0 && (w == 0 || gq[i].wait < w))
            w = gq[i].wait;
    return w;
}
G_APART static void g_wait_step(int32_t k)
{
    int i;
    for (i = 0; i < 16; i++)
        if (gq[i].lane > 0) {
            gq[i].wait -= k;
            if (gq[i].wait <= 0) {
                g_sound(gq[i].lane - 1, gq[i].note, gq[i].vel);
                gq[i].lane = 0;
            }
        }
}
static void g_off_at(int l, int note, int32_t due)
{
    int i;
    for (i = 0; i < 24; i++)
        if (goffq[i].lane == 0) {
            goffq[i].lane = (int8_t)(l + 1);
            goffq[i].note = (int8_t)note;
            goffq[i].due = due;
            return;
        }
}
static void g_fire(int l, const en_gev_t *ev, int32_t at)
{
    if (l != EN_GL_DRUMS && ev->dur && ev->dur != GDUR_HELD)   /* (0.10.3) its release, when it was let go */
        g_off_at(l, ev->note, at + ev->dur);
    const int32_t off = at % (EN_GPPQ / 2);      /* an off-sixteenth (on it, or within a little): swung */
    if (swing > 0.001f && off >= EN_GPPQ / 4 - 3 && off <= EN_GPPQ / 4 + 3) {
        int i;
        for (i = 0; i < 16; i++)
            if (gq[i].lane == 0) {
                gq[i].lane = (int8_t)(l + 1);
                gq[i].note = (int8_t)ev->note;
                gq[i].vel = ev->vel;
                gq[i].wait = (int32_t)(swing * step_len);
                return;
            }
    }
    g_sound(l, ev->note, ev->vel);
}
G_APART static void g_run(void)                        /* each chunk: the ticks just begun, their notes */
{
    int32_t T;
    int l;
    if (!en_g_on || !en_playing || g_hold)
        return;
    for (T = g_done + 1; T <= g_now(); T++) {
        {
            int i;
            for (i = 0; i < 24; i++)             /* (0.10.3) releases due */
                if (goffq[i].lane && goffq[i].due <= T) {
                    g_sound_off(goffq[i].lane - 1, goffq[i].note);
                    goffq[i].lane = 0;
                }
        }
        if (en_s_on) {                           /* (0.10.26) Synth: no loops, its arp */
            s_arp_tick(T);
            g_done = T;
            continue;
        }
        if (T % (en_bar_len * (EN_GPPQ / 4)) == 0)   /* the bar: outs and ins land */
            for (l = 0; l < EN_GL; l++)
                if (gl[l].pend) {
                    gl[l].mute ^= 1u;
                    gl[l].pend = 0;
                    g_pub(l);
                }
        for (l = 0; l < EN_GL; l++) {
            glane_t *L = &gl[l];
            en_gev_t *e = &gev[GOFF[l]];
            int32_t loc, b;
            int i;
            if (L->state == EN_GS_REC && L->free) {   /* (in your own time: REC closes it; a minute at most) */
                if (g_samp - L->s0 > (uint32_t)(60.0f * EN_SR)) {
                    g_free_close(l);
                    return;                      /* (the clock started again) */
                }
                continue;
            }
            if (L->state == EN_GS_REC) {         /* a Length set (or 64 beats): it closes itself */
                int32_t d = T - L->origin, w = L->want ? L->want * EN_GPPQ : 64 * EN_GPPQ;
                if (d >= w)
                    g_close(l, (int)w);
                else
                    continue;
            }
            if (!L->len || !L->base || (L->state != EN_GS_PLAY && L->state != EN_GS_DUB))
                continue;
            loc = (T - L->origin) % (int32_t)L->len;
            if (loc < 0)
                loc += L->len;
            en_g_pos[l] = (uint16_t)loc;
            b = loc % (int32_t)L->base;
            for (i = g_find(e, L->n, (int)b); i < L->n && (int32_t)e[i].t == b; i++) {
                if (e[i].hid == 1)
                    continue;
                if (e[i].hid == 2) {             /* (just played by hand: next time round) */
                    e[i].hid = 0;
                    continue;
                }
                if (!L->mute)
                    g_fire(l, &e[i], T);
            }
        }
        g_done = T;
    }
    en_g_tick = (uint32_t)g_now();
    for (l = 0; l < EN_GL; l++)
        if (gl[l].state == EN_GS_REC)
            en_g_pos[l] = (uint16_t)fm_clampf((float)(g_now() - gl[l].origin), 0.0f, 64.0f * EN_GPPQ);
}
G_APART static void g_step16(void)                     /* the clock's sixteenth, while the story rests */
{
    if (bar_pos == 0) {
        meter_bar();
        en_barno++;
    }
    if (++bar_pos >= en_bar_len)
        bar_pos = 0;
    sixteenth++;
    en_bars = sixteenth;
}
static void g_set(int on)
{
    int i;
    if (on == en_g_on)
        return;
    notes_off();
    for (i = 0; i < 16; i++)
        gq[i].lane = 0;
    for (i = 0; i < 24; i++)
        goffq[i].lane = 0;
    en_g_on = (uint8_t)on;
    g_pad_reset(!on);
    syn_all_off();
    if (on) {
        play_start(1);
        en_playing = 1;
    } else if (en_playing) {                     /* (0.10.3) back to the story: its pad and bass again */
        pad_gate = 1.0f;
        bass.rest = 0;
    }
}

/* ------------------------------------------------------------ transport --- */
static void clock_pulse(void)
{
    if (pulse == 0) {
        if (en_g_on)
            g_step16();                          /* (0.10) Groove: the clock alone */
        else
            tick();
    }
    if (en_g_on && ++g_pul && en_ext)
        g_ti = (int32_t)(g_pul * 4u), g_fr = 0.0f;   /* (following a clock: its pulses are the time) */
    if (!en_ext)
        midi(0xF8, 0, 0);
    if (++pulse >= 6)
        pulse = 0;
}

static void play_start(int from_top)
{
    int i;
    if (from_top) {
        pulse = 0;
        sixteenth = 0;
        bar_pos = 0;
        g_ti = 0;                                /* (0.10) Groove: the loops from their tops */
        g_fr = 0.0f;
        g_pul = 0;
        g_done = -1;
        for (i = 0; i < EN_GL; i++)
            if (gl[i].state != EN_GS_REC)
                gl[i].origin = 0;
        for (i = 0; i < EN_NDRUM; i++)
            drum_pos[i] = 0;
        for (i = 0; i < EN_NLOOP; i++)
            loop_pos[i] = 0;
    }
    pulse_left = 0.0f;
    for (i = 0; i < 2; i++)                      /* (0.10.32) PLAY: every part as it should be, at once */
        if (lv_out[i]) {
            lv_out[i] = 0;
            apply(i ? P_PULSE : P_BASS, 0);
        }
    en_playing = 1;
    pad_gate = 1.0f;
    dn_snap();
    if (pool_next) {
        pool_set(pool_next);
        pool_next = 0;
    }
    for (i = 0; i < EN_NPAD; i++)               /* from silence: the breaths start over, overlapping */
        if (pad[i].amp < 1e-4f) {
            pad[i].t = START_T[i];
            pad[i].midi_note = 0;
            pad_breathe(&pad[i], i);
        }
    if (bass.amp < 1e-4f)
        bass.note = bass.target;
    if (en_g_on) {                               /* (0.10.3) Groove: the pad and the bass wait for their lanes (0.10.5: the
                                                  * pad's voices each gated by its own note) */
        g_pad_reset(0);
        syn_all_off();
        bass.rest = 1;
        for (i = 0; i < 24; i++)
            goffq[i].lane = 0;
    } else
        midi(0x92, bass.midi_note, 80);
    if (!en_ext)
        midi(from_top ? 0xFA : 0xFB, 0, 0);
}

static void tape_play(int start);
static void play_stop(void)
{
    int d;
    for (d = 0; d < EN_NDRUM; d++)
        drum[d].wait = 0;                        /* a swung hit still waiting stays unplayed */
    en_playing = 0;
    pad_gate = 0.0f;
    if (!en_ext)
        midi(0xFC, 0, 0);
    notes_off();
}

static void drain(void)
{
    while (q_r != q_w) {
        uint32_t c = q[q_r % QN];
        int a = (int)(c >> 16 & 0xFFu), b = (int)(int16_t)(c & 0xFFFFu);
        BARRIER();
        q_r++;
        switch (c >> 24) {
        case C_SET:
            if (a < P_NPARAMS)
                apply(a, b);
            break;
        case C_POOL:
            if (a && en_playing && !en_g_on)     /* (0.10.32) on the next bar, with the act's progression */
                pool_next = ((uint32_t)b & 0xFFFu) | 1u;
            else
                pool_set((uint32_t)b & 0xFFFu), pool_next = 0;
            break;
        case C_PLAY:
            if (b) {                             /* (0.10.14) PLAY's, by tape */
                tape_play(a);
                break;
            }
            tape_play(-1);                       /* (at once: any tape's wind let go) */
            if (a && !en_playing)
                play_start(1);
            else if (!a && en_playing)
                play_stop();
            break;
        case C_NEXT:
            if (en_playing)
                change_pending = 1;
            else
                chord_change();
            break;
        case C_FREEZE: en_frozen = (uint8_t)(a != 0); break;
        case C_MUTE: mute_mask = (uint32_t)b & 15u; break;
        case C_FX: fx_mask = (uint32_t)b & 15u; break;
        case C_LON: call_on(a, b ? b : 100); break;
        case C_LOFF: call_off(a); break;
        case C_GROOVE: g_set(a); break;
        case C_GNOTE: if ((a & 7) < EN_GL) g_note(a & 7, b & 127, b >> 7 & 127, a >> 3 & 1); break;
        case C_GREC: if (a < EN_GL) g_rec(a, b); break;
        case C_GLEN: if (a < EN_GL) g_len(a, b); break;
        case C_GMUTE:
            if (a < EN_GL) {
                gl[a].pend ^= 1u;
                g_pub(a);
            }
            break;
        case C_GQ: {                             /* (0.10.19) a lane's (a >> 0: the lane + 1; 0: all) */
            const uint8_t v = (uint8_t)(b < 0 ? 0 : b > 2 ? 2 : b);
            int k;
            for (k = 0; k < EN_GL; k++)
                if (!a || a == k + 1)
                    g_q[k] = v;
            break;
        }
        case C_GSET: if ((a & 7) < EN_GL) g_setting(a & 7, a >> 3, b); break;
        case C_LAB:                              /* (0.10.30) the memory tests, to compare by ear */
            if ((a & 1) != pl_h) {
                pl_h = (uint8_t)(a & 1);
                plate_init();
            }
            lab_tape = (uint8_t)(a >> 1 & 1);
            break;
        case C_SYNTH:                            /* (0.10.26) Synth mode */
            s_arp_release();
            s_nh = 0;
            s_tk_n = 0;
            en_s_bpm = 0;
            en_s_on = (uint8_t)(a != 0);
            break;
        case C_SSET:
            if (a < EN_S_N) {
                const int was = s_v[a];
                s_v[a] = (uint8_t)(b < 0 ? 0 : b > 100 ? 100 : b);
                if (a == EN_S_APAT && !s_v[a] && was)
                    s_arp_release(), s_nh = 0;
                if (a == EN_S_MONO && s_v[a] != was)
                    syn_all_off();
            }
            break;
        case C_ANS:
            ans_amt = (float)b * 0.01f;
            if (!b)
                ans_stop();
            break;
        case C_DSOLO:                            /* (0.8.13) the drum solo: from the next bar; off: back, with a fill */
            ds_req = (uint8_t)(a != 0);
            break;
        case C_BREAK:
            if (a && !bd)
                bd_req = 1;
            else if (!a && bd_req)
                bd_req = 0;
            else if (!a && bd && !bd_ret)
                bd_ret = 1;
            break;
        case C_STING:                            /* on the next beat (now while resting); (0.8.1) a theme: a + 8,
                                                  * joining the loop now, else from the loop's start */
            {
                int join = (a & 8) != 0;
                if (a & 16) {                    /* (0.8.2) k + 16: the theme stops, now */
                    theme_stop();
                    sting_pend = -1;
                    break;
                }
                a &= 7;
                if ((unsigned)b < EN_NPIECES && (unsigned)a < EN_NSTING && sting_n[b / EN_NACT][a]) {
                    sting_pend = b / EN_NACT * EN_NSTING + a;
                    sting_act = b % EN_NACT;
                    if (sting_theme[b / EN_NACT][a]) {
                        sting_fire();            /* (read now: it waits for the loop, or joins it) */
                        th_join = (uint8_t)(join || !en_playing);
                    } else if (!en_playing)
                        sting_fire();
                }
            }
            break;
        case C_PROG:                             /* from the progression's start, on the next bar */
            prog_cur = (unsigned)b < EN_NPIECES && prog_n[b] ? b : -1;
            prog_i = -1;
            prog_left = 1;
            en_prog_step = -1;
            break;
        case C_SEED:
            rng ^= (uint32_t)(b & 0xFFFF) * 2654435761u;
            if (!rng)
                rng = 1u;
            break;
        case C_CLOCK:
            if (!en_ext)
                s_tk_n = 0;
            en_ext = 1;
            ext_age = 0;
            if (en_s_on) {                       /* (0.10.26) Synth: its tempo measured, a beat at a time; a start: back
                                                  * to the one; a stop: left alone (the keys go on sounding) */
                if (a == EN_CLK_TICK) {
                    if (!s_tk_n)
                        s_tk_s0 = g_samp;
                    if (++s_tk_n > 24u) {
                        const uint32_t dt = g_samp - s_tk_s0;
                        if (dt > 0u) {
                            const float bpm = 60.0f * EN_SR / (float)dt;
                            int bi;
                            s_bpmf = en_s_bpm ? s_bpmf + (bpm - s_bpmf) * 0.5f : bpm;
                            bi = (int)(s_bpmf + 0.5f);
                            bi = bi < 30 ? 30 : bi > 160 ? 160 : bi;
                            if (bi != par[P_TEMPO] && (bi - par[P_TEMPO] > 0 ? bi - par[P_TEMPO] : par[P_TEMPO] - bi) >= 1)
                                apply(P_TEMPO, bi);
                            en_s_bpm = (uint8_t)bi;
                        }
                        s_tk_n = 1;
                        s_tk_s0 = g_samp;
                    }
                    if (en_playing)
                        clock_pulse();
                } else if (a == EN_CLK_START) {
                    pulse = 0, g_ti = 0, g_fr = 0.0f, g_pul = 0, g_done = -1, s_acnt = 0;
                    if (!en_playing)
                        play_start(1);
                }
                break;
            }
            if (a == EN_CLK_TICK) {
                if (en_playing)
                    clock_pulse();
            } else if (a == EN_CLK_START) {
                play_start(1);
            } else if (a == EN_CLK_CONTINUE) {
                if (!en_playing)
                    play_start(0);
            } else if (en_playing) {
                play_stop();
            }
            break;
        case C_PANIC:
            quiet();
            theme_stop();
            break;
        case C_REGROW: regrow(); break;
        }
    }
}

/* --------------------------------------------------------------- render --- */
#define BLK 128                                  /* (0.10.28: from 256, half the mix buffers; chunks were already any size) */
static float mixl[BLK], mixr[BLK], rsend[BLK], esend[BLK];
/* (0.10.21) the second core's: the Lead (and its lane's synth and effects in Groove) rendered there, beside the rest,
 * then added in. cr: which set a renderer writes (0 the mix, 1 these) */
static float c2l[BLK], c2r[BLK], c2rs[BLK], c2es[BLK];
static uint32_t lnoise = 33333u;                 /* (the Lead's own dice: the cores never share one) */
static uint8_t c2_moff[8], c2_mn;               /* (its note-offs, sent by the first core after: MIDI is the first's) */

/* the pad's bus: a 12 dB low-pass, darker than it sounds on paper (Brian Eno darkened everything: the
 * Synthi's filter below half, then tape). No chorus: a modulated delay against pure tones beats (on
 * the FM-1's speaker above all), and that read as pulsing. The width comes from the voices' places,
 * the echo's two heads and the plate. */
static float padl[BLK], padr[BLK];
static float plp[4];

static void pad_bus(uint32_t n)
{
    const float fc = pres ? fm_clampf(700.0f * fm_exp2f(bright * 0.03f + 0.6f * arcm) * pres_m, 300.0f, 16000.0f)   /* (Presence) */
                          : fm_clampf(700.0f * fm_exp2f(bright * 0.03f + 0.6f * arcm), 300.0f, 9000.0f);
    const float c = 1.0f - fm_expf(-FM_TWO_PI * fc * (1.0f / EN_SR));
    uint32_t j;
    for (j = 0; j < n; j++) {
        float l, r;
        plp[0] += c * (padl[j] - plp[0]);
        plp[1] += c * (plp[0] - plp[1]);
        plp[2] += c * (padr[j] - plp[2]);
        plp[3] += c * (plp[2] - plp[3]);
        l = plp[1];
        r = plp[3];
        mixl[j] += l * 0.8f;
        mixr[j] += r * 0.8f;
        rsend[j] += (l + r) * 0.6f;
        esend[j] += (l + r) * 0.2f;
    }
    for (j = 0; j < 4; j++)
        plp[j] = fm_flush(plp[j]);
}

/* (0.9, Argo 3) Horns: the pad's fifth sound, for hip hop. A small section (two trumpets and a sax on the chord, close,
 * a trombone on its root below) hits short stabs on the beat's pushes instead of breathing: each player two saws a
 * few cents apart through two low-passes that open with how hard it blows (brass's bark: louder, brighter), scooping
 * up into pitch, a breath of air; a stab swells in ~8 ms, punches, settles and is cut off (longer with Swell), each
 * player a hair off the others. The rhythm (0.9: funkier, Zach: "not too stabby"): two-bar riffs as a horn section
 * plays them, pushes on the off-sixteenths (swung, as the drums), short ghosts, notes held over the beat, now and then
 * one falling away at its end; one of eight riffs every two bars (busier with Energy), and sometimes a phrase out */
#define NHORN 5
static struct {
    float ph[2], inc, scoop, amp, env, lp[2], pan, det, fall;
    int32_t t, len, wait;
    uint8_t on, midi_note;
} horn[NHORN];
static int8_t horn_fig = -1;                     /* the riff these two bars (-1: resting) */
static uint8_t horn_riffs;                       /* riffs since the horns came in: they ease in, the first sparse */
static uint32_t horn_last;                       /* the sixteenth horn_step last ran (a gap: they have just come in) */
static float pad_bed_g = 1.0f;
static uint32_t horn_seed = 0x2545F491u;
static float horn_level;
static float hnoise(void)
{
    horn_seed = horn_seed * 1664525u + 1013904223u;
    return (float)(int32_t)horn_seed * (1.0f / 2147483648.0f);
}
static float hrand(void) { return hnoise() * 0.5f + 0.5f; }   /* (the horns' own dice: the music's untouched) */
static void horn_hit(float vel, float len, int off, int fall)   /* len: sixteenths */
{
    static const float PAN[NHORN] = {-0.45f, 0.4f, -0.1f, 0.2f, 0.0f};
    int k, nn = chord_nt < 4 ? chord_nt : 4;
    const float secs = fm_maxf(len * step_len * (0.55f + 0.006f * (float)par[P_SWELL]) * (1.0f / EN_SR), 0.07f);   /* (Swell:
                                                  * clipped short .. held full) */
    const int32_t sw = off ? (int32_t)(swing * step_len) : 0;
    for (k = 0; k < NHORN; k++) {
        int n;
        if (k < 4 && k >= nn)
            continue;
        n = k < 4 ? 58 + ((chord_pcs[k] - 58) % 12 + 12) % 12      /* the section: Bb3 .. A4, close */
                  : 46 + ((chord_pcs[0] - 46) % 12 + 12) % 12;     /* the trombone: the root, Bb2 .. A3 */
        if (horn[k].on && horn[k].midi_note)
            midi(0x80, horn[k].midi_note, 0);
        horn[k].inc = mtof((float)n) * (1.0f / EN_SR);
        horn[k].det = 1.0f + (0.0018f + 0.0007f * (float)k) * (k & 1 ? 1.0f : -1.0f);
        horn[k].scoop = 1.0f;
        horn[k].amp = vel * (0.85f + 0.15f * hrand()) * (k == 4 ? 0.9f : 1.0f);
        horn[k].env = 0.0f;
        horn[k].t = 0;
        horn[k].len = (int32_t)(secs * (0.92f + 0.16f * hrand()) * EN_SR);
        horn[k].wait = sw + (int32_t)(hrand() * 0.008f * EN_SR);   /* (swung; a hair off each other) */
        horn[k].fall = fall ? 1.0f : 0.0f;
        horn[k].pan = PAN[k];
        horn[k].on = 1;
        horn[k].midi_note = (uint8_t)n;
        midi(0x90, (uint32_t)n, (uint32_t)(40.0f + 80.0f * vel));
    }
}
typedef struct { uint8_t step, len, vel, fall; } hnote_t;   /* step 0..31 of two bars; len in sixteenths; vel %; fall */
#define HF(st, l, v, f) {st, l, v, f}
static const hnote_t HRIFF[8][8] = {
    {HF(0, 2, 90, 0), HF(3, 1, 55, 0), HF(6, 3, 80, 0), HF(16, 2, 90, 0), HF(22, 1, 55, 0), HF(23, 4, 80, 1)},   /* pushes */
    {HF(0, 3, 85, 0), HF(20, 2, 70, 0)},                                                     /* sparse */
    {HF(2, 1, 70, 0), HF(3, 1, 60, 0), HF(8, 4, 85, 0), HF(18, 1, 70, 0), HF(19, 1, 60, 0), HF(24, 3, 80, 1)},   /* dah-dat DAAH */
    {HF(0, 6, 80, 0), HF(14, 1, 55, 0), HF(15, 1, 70, 0), HF(16, 2, 90, 0), HF(22, 6, 80, 1)},   /* long, a pickup */
    {HF(6, 1, 70, 0), HF(7, 2, 80, 0), HF(12, 1, 55, 0), HF(22, 1, 70, 0), HF(23, 2, 85, 0), HF(28, 1, 55, 0), HF(30, 1, 65, 0)},   /* offbeat */
    {HF(0, 1, 90, 0), HF(2, 1, 50, 0), HF(7, 3, 80, 0), HF(16, 1, 90, 0), HF(18, 1, 50, 0), HF(23, 3, 80, 0)},   /* a call, twice */
    {HF(3, 2, 75, 0), HF(10, 1, 60, 0), HF(11, 4, 85, 0), HF(26, 1, 60, 0), HF(27, 5, 85, 1)},   /* late, laid back */
    {HF(0, 1, 85, 0), HF(3, 1, 60, 0), HF(6, 1, 70, 0), HF(10, 2, 80, 0), HF(16, 1, 85, 0), HF(19, 1, 60, 0), HF(22, 1, 70, 0), HF(26, 4, 80, 1)},   /* busy */
};
static void horn_step(void)                     /* each sixteenth, while Horns is the pad's sound */
{
    int p, k;
    if (sixteenth != horn_last + 1u) {           /* just come in: wait for the next two bars, then ease in */
        horn_riffs = 0;
        horn_fig = -1;
    }
    horn_last = sixteenth;
    if (bar_pos == 0 && (en_barno & 1u) == 0u) {  /* a new riff each two bars; quiet ones rest a phrase now and then */
        const float e = (energy + 1.0f) * 0.5f;
        const int range = horn_riffs < 1 ? 0 : horn_riffs < 2 ? 4 : 4 + (int)(e * 4.0f);   /* (first the sparse one, then
                                                  * the easier four, then all with Energy) */
        horn_fig = range == 0 ? 1 : hrand() < 0.18f * (1.0f - e) ? -1 : (int8_t)(int)(hrand() * (float)range);
        if (horn_riffs < 255)
            horn_riffs++;
    }
    if (horn_fig < 0 || !en_playing || bd || par[P_PAD] <= 0 || en_bar_len != 16)
        return;
    p = bar_pos + ((en_barno & 1u) ? 16 : 0);
    for (k = 0; k < 8; k++) {
        const hnote_t *h = &HRIFF[horn_fig][k];
        if (!h->len)
            break;
        if (h->step == p)
            horn_hit((float)h->vel * 0.01f * (0.9f + 0.15f * hrand()), (float)h->len, p & 1, h->fall && hrand() < 0.6f);
    }
}
static void render_horns(uint32_t n)
{
    const float g = pad_vol * 0.6f * mg[0], att = 1.0f / (0.008f * EN_SR), sc = fm_expf(-6.9f * 16.0f / (0.05f * EN_SR)),
                set = fm_expf(-6.9f / (0.12f * EN_SR)), rel = fm_expf(-6.9f / (0.07f * EN_SR));
    float lvl = 0.0f;
    int k;
    uint32_t j;
    const int one = lite_left > 0;               /* (0.10.16) shedding: one saw a voice, not two */
    for (k = 0; k < NHORN; k++) {
        float p0 = horn[k].ph[0], p1 = horn[k].ph[1], env = horn[k].env, a = 0.0f, l0 = horn[k].lp[0], l1 = horn[k].lp[1];
        float i0 = 0.0f, i1 = 0.0f;
        const float gl = fm_cosf((horn[k].pan + 1.0f) * (FM_PI / 4.0f)) * g * horn[k].amp,
                    gr = fm_sinf((horn[k].pan + 1.0f) * (FM_PI / 4.0f)) * g * horn[k].amp;
        if (!horn[k].on)
            continue;
        for (j = 0; j < n; j++) {
            float x, u;
            if (horn[k].wait > 0) {
                horn[k].wait--;
                continue;
            }
            if (!(j & 15u) || i0 == 0.0f) {      /* the bark: the filter opening with the breath; (0.10.16) the pitch
                                                  * (its scoop, its fall) every 16 samples too, not every one */
                const float fc = 380.0f + 4200.0f * env * env * horn[k].amp;
                float fl = 1.0f - 0.03f * horn[k].scoop;   /* (scooping up from ~half a semitone) */
                a = fm_minf(FM_TWO_PI * fc * (1.0f / EN_SR), 0.9f);
                if (horn[k].fall > 0.0f && horn[k].t > horn[k].len * 2 / 3) {   /* a fall: the last third dropping */
                    const float q = (float)(horn[k].t - horn[k].len * 2 / 3) / (float)(horn[k].len / 3 + 1);
                    fl *= 1.0f - 0.2f * fm_minf(q * q, 1.5f);
                }
                i0 = horn[k].inc * fl * horn[k].det;
                i1 = horn[k].inc * fl / horn[k].det;
                horn[k].scoop *= sc;
            }
            if (horn[k].t < horn[k].len)
                env = horn[k].t < (int32_t)(0.008f * EN_SR) ? fm_minf(env + att * 1.15f, 1.15f) : 0.7f + (env - 0.7f) * set;
            else
                env *= rel;
            horn[k].t++;
            x = (one ? 2.0f * blep_saw(p0, i0) : blep_saw(p0, i0) + blep_saw(p1, i1)) + hnoise() * 0.12f * env;
            p0 += i0;
            if (p0 >= 1.0f)
                p0 -= 1.0f;
            p1 += i1;
            if (p1 >= 1.0f)
                p1 -= 1.0f;
            l0 += (x - l0) * a;
            l1 += (l0 - l1) * a;
            u = fm_clampf(l1 * env * 1.3f, -3.0f, 3.0f);   /* (0.10.16) its saturation: tanh's shape, at a fraction of
                                                  * its cost (no exponential: one divide) */
            x = u * (27.0f + u * u) / (27.0f + 9.0f * u * u);
            mixl[j] += x * gl;
            mixr[j] += x * gr;
            rsend[j] += x * (gl + gr) * 0.18f;
            esend[j] += x * (gl + gr) * 0.08f;
        }
        horn[k].ph[0] = p0;
        horn[k].ph[1] = p1;
        horn[k].lp[0] = fm_flush(l0);
        horn[k].lp[1] = fm_flush(l1);
        horn[k].env = fm_flush(env);
        horn[k].scoop = fm_flush(horn[k].scoop);  /* (0.10.10: flushed: see the pad's) */
        if (horn[k].t > horn[k].len && env < 1e-4f) {
            horn[k].on = 0;
            midi(0x80, horn[k].midi_note, 0);
            horn[k].midi_note = 0;
        }
        lvl = fm_maxf(lvl, env * horn[k].amp);
    }
    horn_level = lvl;
}

static void render_pad(uint32_t n)
{
    int i;
    float lvl = 0.0f;
    uint32_t j0;
    for (j0 = 0; j0 < n; j0++)
        padl[j0] = padr[j0] = 0.0f;
    render_horns(n);                             /* (0.9) Horns: the riffs (ringing out a moment when the sound changes) */
    if (par[P_PADTONE] != 4)
        pad_bed = (uint8_t)par[P_PADTONE];
    {   /* (0.9) with the horns, the pad a bed under them: gliding down to a little over half over a few seconds, and back */
        static float bed = 1.0f;
        bed += ((par[P_PADTONE] == 4 && !en_g_on ? 0.55f : 1.0f) - bed) * fm_minf((float)n / (3.0f * EN_SR), 1.0f);
        pad_bed_g = bed;
    }
    const float g = pad_vol * 0.5f * mg[0] * pad_bed_g;
    /* (Presence) the strings: one 12 dB low-pass following Bright (~4 kHz at Natural, Bright 40), not two darker ones */
    const float sfc = fm_clampf(4000.0f * fm_exp2f((bright - 40.0f) * 0.025f) * pres_m * (1.0f / 2.4623f), 800.0f, 15000.0f),
                scs = 1.0f - fm_expf(-FM_TWO_PI * sfc * (1.0f / EN_SR)), pk = pres_oct * (1.0f / 1.3f),
                tkd = fm_expf(-6.9f / (0.03f * EN_SR));
    pad_gain += (pad_gate - pad_gain) * fm_minf((float)n / ((en_g_on ? (pad_gate > 0.0f ? 0.04f : 0.35f) : pad_gate > 0.0f ? 2.0f : 5.0f) * EN_SR), 1.0f);
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        float p0 = v->ph[0], p1 = v->ph[1], amp = v->amp, s0 = v->ic[0], s1 = v->ic[1], s2 = v->ic[2], s3 = v->ic[3],
              gl, gr, pn, tgt = 0.0f, idx = 0.0f;
        uint32_t j;
        if (amp < 1e-5f && (en_g_on ? v->gg <= 0.0f && v->hf < 1e-3f : pad_gain < 1e-4f)) {   /* (0.10.6: Groove's
                                                  * voices each: one let go and gone costs nothing) */
            v->amp = 0.0f;
            continue;
        }
        pn = fm_clampf(v->pan + 0.35f * motion * mod[(i + 3) % NMOD_PAD].v, -1.0f, 1.0f);
        gl = fm_cosf((pn + 1.0f) * (FM_PI / 4.0f)) * g * (pres ? PAD_FIX[v->voices & 3] : 1.0f);   /* (brief 002) */
        gr = fm_sinf((pn + 1.0f) * (FM_PI / 4.0f)) * g * (pres ? PAD_FIX[v->voices & 3] : 1.0f);
        for (j = 0; j < n; j++) {
            float x, v1, v2, v3, b1, l1, b2;
            if (!(j & 31u)) {
                float br;
                pad_coefs(v, i);
                br = en_g_on ? 0.85f : breath(v->t);   /* (0.10.3) Groove: held, not breathing */
                tgt = br * (en_g_on ? 1.0f : v->peak) * pad_gain * v->hf;
                /* the Rhodes blooms: more overtones as the breath swells (index in turns) */
                idx = (0.04f + 0.1f * bright * 0.01f + 0.1f * br) * (1.0f + 0.4f * arcm);
                if (pres)                        /* (Presence) the bark: harder struck and brighter, up to ~0.8 */
                    idx += pk * 1.15f * (0.25f + 0.75f * (en_g_on ? v->gg : v->peak)) * (0.3f + 0.7f * bright * 0.01f);
            }
            if (!v->voices) {                    /* FM, the modulator at the carrier's pitch: a Rhodes */
                float m = sine(p0) * idx;
                x = (sine(p0 + m + 1.0f) + 0.12f * sine(2.0f * p0)) * 1.2f;   /* one carrier: no beating */
                if (v->tk > 1e-4f) {             /* (Presence, Groove: the tine's tink, ~30 ms) */
                    x += sine(v->tph) * v->tk;
                    v->tph += fm_clampf(v->inc[0] * 14.0f, 2000.0f / EN_SR, 5000.0f / EN_SR);
                    if (v->tph >= 1.0f)
                        v->tph -= 1.0f;
                    v->tk *= tkd;
                }
                p0 += v->inc[0];
                if (p0 >= 1.0f)
                    p0 -= 1.0f;
                amp += (tgt - amp) * 0.01f;
                x *= amp;
                padl[j] += x * gl;
                padr[j] += x * gr;
                continue;
            }
            if (v->voices >= 2) {                /* StoryBox: a string section (two saws a little apart, softened by
                                                  * Bright: the pad bus's chorus makes the section) or an organ */
                if (v->voices == 2) {
                    x = blep_saw(p0, v->inc[0]) + blep_saw(p1, v->inc[0] * 1.0045f);
                    s0 += (x - s0) * (pres ? scs : 0.05f + 0.0014f * bright);
                    s1 += (s0 - s1) * (pres ? scs : 0.08f + 0.0014f * bright);
                    x = s1 * 1.5f;
                    p1 += v->inc[0] * 1.0045f;
                    if (p1 >= 1.0f)
                        p1 -= 1.0f;
                } else {                         /* drawbars: 8', 4', 2 2/3', 2' */
                    x = (sine(p0) + 0.55f * sine(2.0f * p0) + 0.3f * sine(3.0f * p0) + 0.16f * sine(4.0f * p0)) * 0.95f;
                }
                p0 += v->inc[0];
                if (p0 >= 1.0f)
                    p0 -= 1.0f;
                amp += (tgt - amp) * 0.01f;
                x *= amp;
                padl[j] += x * gl;
                padr[j] += x * gr;
                continue;
            }
            /* as Discreet Music's Synthi: a mellow triangle (a sine's neighbour), a little saw in it */
            x = (p0 < 0.5f ? 4.0f * p0 - 1.0f : 3.0f - 4.0f * p0) * 1.4f + 0.45f * blep_saw(p0, v->inc[0]) + 0.6f * sine(p0);
            p0 += v->inc[0];
            if (p0 >= 1.0f)
                p0 -= 1.0f;
            v3 = x - s1;                         /* the first formant: TPT SVF (Zavalishin), bp and lp */
            v1 = v->c1[0] * s0 + v->c1[1] * v3;
            v2 = s1 + v->c1[1] * s0 + v->c1[2] * v3;
            s0 = 2.0f * v1 - s0;
            s1 = 2.0f * v2 - s1;
            b1 = v1 * v->c1[3];
            l1 = v2;
            v3 = x - s3;                         /* the second */
            v1 = v->c2[0] * s2 + v->c2[1] * v3;
            v2 = s3 + v->c2[1] * s2 + v->c2[2] * v3;
            s2 = 2.0f * v1 - s2;
            s3 = 2.0f * v2 - s3;
            b2 = v1 * v->c2[3];
            amp += (tgt - amp) * 0.01f;
            x = (b1 + 0.5f * b2 + 0.45f * l1) * amp;
            padl[j] += x * gl;                   /* to the pad's bus: smoothed and chorused below */
            padr[j] += x * gr;
        }
        v->ic[0] = fm_flush(s0);
        v->ic[1] = fm_flush(s1);
        v->ic[2] = fm_flush(s2);
        v->ic[3] = fm_flush(s3);
        v->amp = fm_flush(amp);                  /* (0.10.10: a voice faded to nothing: 0, not stuck on the smallest number
                                                  * there is, every multiply by it the processor's slowest) */
        v->ph[0] = p0;
        v->ph[1] = p1;
        en_pad_note[i] = (uint8_t)v->note;
        en_pad_amp[i] = amp;
        lvl = fm_maxf(lvl, amp);
    }
    en_pad_level = fm_maxf(lvl, horn_level);
    pad_bus(n);
}

/* (0.8.14) Acid: a 303-style line, Warehouse's. A sixteenth-note pattern (16 steps: a note or a rest, some an
 * octave up, on the fifth or the flat seventh, some accented, some sliding into the next) over the chord's root,
 * made for each act and changed a step now and then (Evolve); a sawtooth through a resonant low-pass, each note's
 * envelope opening it (an accent more, and louder), the cutoff itself rising and falling over a few minutes and
 * with Energy: the squelch */
static struct {
    int8_t iv[16];
    uint8_t on[16], acc[16], sl[16];
    int step, note, prev_on, prev_sl, midi_note;
    float ph, f, ftgt, env, fenv, acc_e, gate, lp_s[2], sweep, inc_g;
} ac;
static void acid_gen_step(int i)
{
    static const int8_t IV[8] = {0, 0, 0, 12, 0, 7, 10, 3};
    ac.on[i] = frand() < (i % 4 == 0 ? 0.92f : 0.62f);
    ac.iv[i] = IV[(int)(frand() * 8.0f) & 7];
    if (frand() < 0.22f)
        ac.iv[i] = (int8_t)(ac.iv[i] + 12 > 19 ? ac.iv[i] : ac.iv[i] + 12);
    ac.acc[i] = frand() < 0.28f;
    ac.sl[i] = frand() < 0.2f;
}
static void acid_gen(void)
{
    int i;
    for (i = 0; i < 16; i++)
        acid_gen_step(i);
}
static void acid_step(void)                      /* each sixteenth (tick) */
{
    const int i = ac.step & 15, root = 36 + (int)(bass.target + 0.5f) % 12;
    if ((ac.step & 15) == 0 && frand() < evolve * 0.5f)   /* Evolve: a step changed now and then, on the bar */
        acid_gen_step((int)(frand() * 16.0f) & 15);
    if (ac.on[i] && BS_ON) {                     /* (0.10.32: thinned, only the quarters') */
        int n = root + ac.iv[i];
        while (n < 33)
            n += 12;
        ac.ftgt = mtof((float)n);
        if (!(ac.prev_on && ac.prev_sl)) {       /* a new note (a slide: the same note gliding on) */
            ac.f = ac.ftgt;
            ac.env = 1.0f;
            ac.fenv = 1.0f;
        }
        ac.acc_e = ac.acc[i] ? 1.0f : 0.0f;
        if (ac.acc[i])
            ac.fenv = 1.0f;
        ac.gate = ac.sl[i] ? 1.25f * step_len : 0.55f * step_len;
        if (en_playing && n != ac.midi_note) {
            if (ac.midi_note)
                midi(0x82, (uint32_t)ac.midi_note, 0);
            midi(0x92, (uint32_t)n, ac.acc[i] ? 110u : 80u);
            ac.midi_note = n;
        }
    } else if (ac.midi_note && !(ac.prev_on && ac.prev_sl)) {
        midi(0x82, (uint32_t)ac.midi_note, 0);
        ac.midi_note = 0;
    }
    ac.prev_on = ac.on[i];
    ac.prev_sl = ac.sl[i];
    ac.step++;
}
static void render_acid(uint32_t n)
{
    uint32_t j;
    const float g = bass_vol * 0.36f * mg[2] * (en_playing ? 1.0f : 0.0f), res = 0.18f,
                sweep = fm_clampf(0.35f + 0.3f * fm_sinf(FM_TWO_PI * ac.sweep) + 0.25f * energy + 0.15f * arcm,
                                  0.0f, 1.0f),
                base = 140.0f * fm_exp2f(3.2f * sweep);
    ac.sweep += (float)n / (EN_SR * 150.0f);     /* the squelch: up and down in five minutes or so */
    if (ac.sweep >= 1.0f)
        ac.sweep -= 1.0f;
    for (j = 0; j < n; j++) {
        float dt, s, fc, t, gg, h, hp, bp, lp, amp;
        ac.f += (ac.ftgt - ac.f) * 0.0035f;      /* (a slide: ~ 6 ms a step toward it, as the 303's) */
        dt = ac.f * (1.0f / EN_SR);
        s = blep_saw(ac.ph, dt);
        ac.ph += dt;
        if (ac.ph >= 1.0f)
            ac.ph -= 1.0f;
        if (ac.gate > 0.0f)
            ac.gate -= 1.0f;
        ac.env *= ac.gate > 0.0f ? 0.99997f : 0.9985f;
        ac.fenv *= ac.acc_e > 0.5f ? 0.99965f : 0.99985f;
        if (!(j & 7)) {                          /* (the filter's coefficients every 8 samples) */
            fc = fm_minf(base * (1.0f + (3.0f + 4.0f * ac.acc_e) * ac.fenv), 9000.0f);
            t = FM_PI * fc / EN_SR;
            ac.lp_s[0] = fm_flush(ac.lp_s[0]);
            ac.lp_s[1] = fm_flush(ac.lp_s[1]);
            ac.inc_g = t * (1.0f + t * t * 0.3333f);
        }
        gg = ac.inc_g;
        h = 1.0f / (1.0f + gg * (gg + res));
        hp = (s - (res + gg) * ac.lp_s[0] - ac.lp_s[1]) * h;
        bp = gg * hp + ac.lp_s[0];
        ac.lp_s[0] = gg * hp + bp;
        lp = gg * bp + ac.lp_s[1];
        ac.lp_s[1] = gg * bp + lp;
        amp = ac.env * (1.0f + 0.5f * ac.acc_e);
        lp = fm_tanhf(lp * 1.6f) * amp * g;
        mixl[j] += lp;
        mixr[j] += lp;
        rsend[j] += lp * 0.06f;
        esend[j] += lp * 0.12f;
    }
    en_bass_level = ac.env;
}

static void render_bass(uint32_t n)
{
    uint32_t j;
    if (par[P_BSOUND] == 4 && !en_g_on) {        /* (0.8.14) Acid (Groove: the Synth) */
        render_acid(n);
        return;
    }
    const float g = bass_vol * 0.42f * mg[2] * (pres ? (par[P_BSOUND] == 5 ? 3.4f : 1.2f) : 1.0f),   /* (brief 002: Thump
                                                  * up to the rest; the bass +1.5 dB) */
                tgt = en_playing && !bass.rest && (en_g_on || dn[0] == 2 || (dn[0] == 1 && bs_q)) ? 1.0f : 0.0f,
                rate = en_g_on ? (tgt > 0.0f ? 1.0f / (0.004f * EN_SR) : 1.0f / (0.06f * EN_SR))   /* (0.10.3) Groove: played */
                       : dn[0] == 1 ? (tgt > 0.0f ? 1.0f / (0.006f * EN_SR) : 1.0f / (0.09f * EN_SR))   /* (0.10.32) quarters */
                               : tgt > 0.0f ? 1.0f / (2.5f * EN_SR) : 1.0f / (4.0f * EN_SR);
    float ph = bass.ph, amp = bass.amp, inc;
    if (amp < 1e-5f && !en_playing) {
        bass.amp = 0.0f;
        en_bass_level = 0.0f;
        return;
    }
    bass.note += (bass.target - bass.note) * fm_minf((float)n * glide_k, 1.0f);   /* Glide */
    inc = mtof(bass.note + (en_g_on ? g_semi[2] : 0.0f)) * (1.0f / EN_SR);
    {   /* StoryBox 0.5: its sound. Round: the fundamental, its sub-octave, a touch of the octave; Upright: plucked
         * (each new note), woody, settling to a quarter; Synth: a soft saw (FM), filtered; Sub: an octave
         * below, warmed so it is heard */
        const int bs = par[P_BSOUND] == 4 ? 2 : par[P_BSOUND];   /* (Acid, in Groove: the Synth) */
        const float pdec = fm_expf(-(float)n / (0.7f * EN_SR)), thk_d = fm_expf(-6.9f / (0.03f * EN_SR)),
                    thm_d = fm_expf(-6.9f / (0.8f * EN_SR));   /* (Thump's ring) */
        float pl = bass.pluck;
        bass.pluck *= pdec;
        for (j = 0; j < n; j++) {
            float x;
            switch (bs) {
            case 1:
                x = (sine(ph) * 0.8f + sine(ph * 2.0f) * 0.3f * pl + sine(ph * 3.0f) * 0.08f * pl) * (0.35f + 1.1f * pl);
                break;
            case 2: {
                float m = sine(ph) * 0.3f;       /* (an index of ~1.9 rad: near a saw) */
                x = sine(ph + m + 4.0f) * 0.7f + sine(ph * 0.5f + 0.25f) * 0.35f;
                bass.lp += (x - bass.lp) * 0.3f;
                x = bass.lp * 1.15f;
                break;
            }
            case 5: {                            /* (0.9, Argo 3) Thump: an 808's: struck with each kick (and each new
                                                  * note), a sine an octave down knocked in from a few semitones above
                                                  * and settling, driven round into its overtones so it carries, the note
                                                  * itself over it; then fading away until the next */
                float u = (sine(ph * 0.5f + 0.25f) * 1.0f + sine(ph) * 0.3f) * (2.2f + 2.6f * bass.thump);
                x = u / (1.0f + (u < 0.0f ? -u : u)) * 1.05f * bass.thump;
                ph += inc * 0.9f * bass.tk;      /* (the knock: the pitch from ~1.9x falling in ~30 ms) */
                bass.tk *= thk_d;
                bass.thump *= thm_d;
                break;
            }
            case 3: {                            /* (0.7: the sine an octave down, rounded over into its overtones so
                                                  * small speakers and headphones carry it, and the note itself) */
                float u = sine(ph * 0.5f + 0.25f) * 5.0f;
                x = u / (1.0f + (u < 0.0f ? -u : u)) * 0.75f + sine(ph) * 0.45f + sine(ph * 2.0f) * 0.08f;
                break;
            }
            default:
                x = sine(ph) * 0.75f + sine(ph * 0.5f + 0.25f) * 0.45f + sine(ph * 2.0f) * 0.12f;
                break;
            }
            ph += inc;
        if (ph >= 2.0f)                          /* two turns: the sub-octave's period */
            ph -= 2.0f;
        amp += (tgt - amp) * rate;
            x *= amp * g;
            mixl[j] += x;
            mixr[j] += x;
            rsend[j] += x * 0.08f;
        }
    }
    bass.ph = ph;
    bass.amp = fm_flush(amp);                    /* (0.10.10: the fades flushed to 0: see the pad's) */
    bass.tk = fm_flush(bass.tk);
    bass.thump = fm_flush(bass.thump);
    bass.pluck = fm_flush(bass.pluck);
    en_bass_level = amp;
}

/* (0.8.19) the plucked strings, Guitar and Koto: a string as a loop (Karplus-Strong): a burst of noise the length of
 * one trip along it (softer plucked, darker; the pick's place along the string cutting the overtones a node there
 * would), round and round, each trip a little quieter (its ring) and darker (the loss filter: the guitar's nylon
 * warm, the koto's silk bright); the body's two resonances under it (the guitar's wood, the koto's long box); the
 * koto, some notes pressed up into pitch after the pluck, then a slow vibrato, as a player's left hand does */
#define PK_N 512
static int16_t pk_line[NBELL][PK_N];
static uint32_t pk_seed = 0x1234567u;            /* (its own dice: the music's untouched) */
static int pk_plucked(const bell_t *v) { return v->mel == MEL_SLIDE || v->mel == MEL_BANJO; }
static void pk_pluck(bell_t *v, float f, float vel, float t60)
{
    int16_t *ln = pk_line[v - bell];
    const int koto = v->mel == MEL_BANJO;
    float L = EN_SR / f, lp = 0.0f, e[PK_N], mean = 0.0f;
    int i, n, P;
    v->ks_br = koto ? 0.62f + 0.25f * vel : 0.35f + 0.25f * vel;
    while (L > (float)(PK_N - 8))
        L *= 0.5f;                               /* (too low for the loop: an octave up) */
    v->ks_L = L - (1.0f - v->ks_br) / v->ks_br;  /* (less the loss filter's own delay: in tune) */
    v->ks_G = fm_expf(-6.9f * L / (t60 * EN_SR));
    n = (int)L;
    P = (int)(L * (koto ? 0.1f : 0.22f));
    if (P < 1)
        P = 1;
    for (i = 0; i < n; i++) {
        pk_seed = pk_seed * 1664525u + 1013904223u;
        lp += ((float)(int32_t)pk_seed * (1.0f / 2147483648.0f) - lp) * (koto ? 0.55f + 0.4f * vel : 0.2f + 0.45f * vel);
        e[i] = lp;
    }
    for (i = n - 1; i >= P; i--)
        e[i] -= e[i - P];                        /* the pick's place */
    for (i = 0; i < n; i++)
        mean += e[i];
    mean /= (float)(n > 0 ? n : 1);
    for (i = 0; i < PK_N; i++)
        ln[i] = 0;
    for (i = 0; i < n; i++)
        ln[i] = (int16_t)fm_clampf((e[i] - mean) * vel * 14000.0f, -32000.0f, 32000.0f);
    v->ks_w = n;
    v->ks_s = 0.0f;
    v->ks_b[0] = v->ks_b[1] = v->ks_b[2] = v->ks_b[3] = 0.0f;
    pk_seed = pk_seed * 1664525u + 1013904223u;
    {   /* (0.10.24, music brief 003) a koto's note pressed up a semitone, as a player's oshide: only where the semitone
         * below is a step of the scale (E to F, B to C in C major), and one note in ten (three in ten, from anywhere,
         * was heard as out of tune) */
        const int below = ((int)v->note - 1 - par[P_ROOT]) % 12;
        v->ks_bend = koto && (pool >> ((below + 12) % 12) & 1u) && (pk_seed >> 24) < 26u ? 0.944f : 1.0f;
    }
    v->sv = 0.0f;
}
static void pk_render(bell_t *v, uint32_t j0, uint32_t n, float g, float att0, float *att_io, float ar, float mecho)
{
    int16_t *ln = pk_line[v - bell];
    const int koto = v->mel == MEL_BANJO;
    float s = v->ks_s, att = att0, L, b0 = v->ks_b[0], b1 = v->ks_b[1], b2 = v->ks_b[2], b3 = v->ks_b[3];
    const float br = v->ks_br, G = v->ks_G, f1 = koto ? 250.0f : 102.0f, f2 = koto ? 520.0f : 205.0f, r = 0.995f,
                c1 = 2.0f * r * fm_cosf(FM_TWO_PI * f1 / EN_SR), c2 = 2.0f * r * fm_cosf(FM_TWO_PI * f2 / EN_SR);
    uint32_t j;
    int w = v->ks_w;
    if (koto) {                                  /* the press, then the vibrato */
        v->sv += (float)n * (1.0f / EN_SR);
        if (v->sv > 0.08f)
            v->ks_bend += (1.0f - v->ks_bend) * fm_minf((float)n * (1.0f / (0.12f * EN_SR)), 1.0f);
        L = v->ks_L / (v->ks_bend * (1.0f + 0.004f * fm_clampf((v->sv - 0.5f) * 1.5f, 0.0f, 1.0f) * sine(mel_vib)));
    } else {
        L = v->ks_L;
    }
    if (L > (float)(PK_N - 4))
        L = (float)(PK_N - 4);
    for (j = j0; j < n; j++) {
        float rp = (float)w - L, fr, y, x, body, b;
        int i0;
        if (rp < 0.0f)
            rp += (float)PK_N;
        i0 = (int)rp;
        fr = rp - (float)i0;
        y = ((float)ln[i0 & (PK_N - 1)] * (1.0f - fr) + (float)ln[(i0 + 1) & (PK_N - 1)] * fr) * (1.0f / 16384.0f);
        s += br * (y - s);
        y = s * G;
        ln[w] = (int16_t)fm_clampf(y * 16384.0f, -32767.0f, 32767.0f);
        w = (w + 1) & (PK_N - 1);
        b = c1 * b0 - r * r * b1 + y * 0.01f;    /* the body */
        b1 = b0;
        b0 = b;
        b = c2 * b2 - r * r * b3 + y * 0.01f;
        b3 = b2;
        b2 = b;
        body = (b0 + 0.6f * b2) * (koto ? 0.5f : 1.0f);
        x = (y + body) * att * g;
        mixl[j] += x * v->gl * 1.2f;
        mixr[j] += x * v->gr * 1.2f;
        rsend[j] += x * 0.7f;
        esend[j] += x * mecho;
        v->amp *= v->adec;
        att += (1.0f - att) * ar;
    }
    v->ks_w = w;
    v->ks_s = fm_flush(s);
    v->ks_b[0] = fm_flush(b0);
    v->ks_b[1] = fm_flush(b1);
    v->ks_b[2] = fm_flush(b2);
    v->ks_b[3] = fm_flush(b3);
    *att_io = att;
}

static void render_bells(uint32_t n)
{
    int i;
    /* (StoryBox 0.3: the melody a quarter quieter) */
    const float gb = bell_vol * 0.34f * mg[1], gs = 0.15f, arate = 0.0004f + 0.0056f * fm_minf(btone * 2.0f, 1.0f);
    float trem;
    mel_trem += (float)n * (4.2f / EN_SR);       /* the vibes' motor */
    mel_vib += (float)n * (5.0f / EN_SR);        /* the slide's vibrato */
    if (mel_vib >= 1.0f)
        mel_vib -= 1.0f;
    if (mel_trem >= 1.0f)
        mel_trem -= 1.0f;
    trem = 0.5f + 0.5f * sine(mel_trem);
    for (i = 0; i < NBELL; i++) {
        bell_t *v = &bell[i];
        float amp = v->amp, att = v->att;
        uint32_t j = 0;
        float g = v->sting ? gs * 1.3f : gb, ar = MEL[v->mel].atk > 0.0f ? MEL[v->mel].atk : arate,
              mecho = v->sting ? 0.85f : (float)par[P_MECHO] * 0.017f;   /* (Echo 50: as before) */
        if (MEL[v->mel].trem)
            g *= 1.0f - 0.5f * trem;
        if (!v->sting)
            g *= MEL_GAIN[v->mel] * (pres ? MEL_FIX[v->mel & 7] : 1.0f);
        if (!v->on)
            continue;
        if (v->wait > 0) {
            if ((uint32_t)v->wait >= n) {
                v->wait -= (int32_t)n;
                continue;
            }
            j = (uint32_t)v->wait;
            v->wait = 0;
        }
        if (pk_plucked(v)) {                     /* (0.8.19) a plucked string */
            pk_render(v, j, n, g, att, &att, ar, mecho);
            amp = v->amp;
        } else {                                 /* (0.8.17) the modes, the knock */
            float y1[NMODE], y2[NMODE], c[NMODE], r2[NMODE], nz = v->nz, nzs = v->nzs;
            const float nzd = v->nzd, nlp = pres ? fm_minf(INST[v->mel].nz_lp * pres_m, 0.95f) : INST[v->mel].nz_lp;   /* (Presence) */
            int k, nk = 0;
            for (k = 0; k < NMODE; k++) {
                if (v->mc[k] != 0.0f && fm_fabsf(v->my1[k]) + fm_fabsf(v->my2[k]) < 1e-5f) {   /* (0.8.24) rung out
                                                  * (-100 dB): let go, its work saved */
                    v->mc[k] = v->mr2[k] = v->my1[k] = v->my2[k] = 0.0f;
                }
                if (v->mc[k] == 0.0f && v->my1[k] == 0.0f)
                    continue;
                if (lite_left > 0 && nk >= 4)    /* (0.8.24) shedding: the four strongest (listed first) only */
                    continue;
                y1[nk] = v->my1[k];
                y2[nk] = v->my2[k];
                c[nk] = v->mc[k];
                r2[nk] = v->mr2[k];
                nk++;
            }
            for (; j < n; j++) {
                float l2 = 0.0f, r = 0.0f, x, xl, xr;
                for (k = 0; k < nk; k++) {
                    const float y = c[k] * y1[k] - r2[k] * y2[k];
                    y2[k] = y1[k];
                    y1[k] = y;
                    if (k & 1)
                        r += y;
                    else
                        l2 += y;
                }
                if (nz > 0.00002f) {             /* the knock */
                    noise = noise * 1664525u + 1013904223u;
                    nzs += ((float)(int32_t)noise * (1.0f / 2147483648.0f) - nzs) * nlp;
                    l2 += nzs * nz;
                    r += nzs * nz;
                    nz *= nzd;
                }
                x = (l2 + r) * 0.5f;
                xl = (l2 * 0.75f + r * 0.25f) * att * g;   /* (the odd modes a little left, the even right) */
                xr = (r * 0.75f + l2 * 0.25f) * att * g;
                mixl[j] += xl * v->gl * 1.41f;
                mixr[j] += xr * v->gr * 1.41f;
                x *= att * g;
                rsend[j] += x * 0.7f;
                esend[j] += x * mecho;
                amp *= v->adec;
                att += (1.0f - att) * ar;        /* the strike: ~4 ms, or soft as a slowed piano (~50 ms) */
            }
            nk = 0;
            for (k = 0; k < NMODE; k++) {
                if (v->mc[k] == 0.0f && v->my1[k] == 0.0f)
                    continue;
                if (lite_left > 0 && nk >= 4)
                    continue;
                v->my1[k] = fm_flush(y1[nk]);
                v->my2[k] = fm_flush(y2[nk]);
                nk++;
            }
            v->nz = nz;
            v->nzs = fm_flush(nzs);
        }
        v->amp = amp;
        v->att = att;
        if (amp < 0.0008f) {
            v->on = 0;
            midi(0x81, v->note, 0);
        }
    }
}

/* (0.8.18, Argo 2) the drums, rebuilt. Each kit one of two worlds: a real kit in a room (Soft, Brushes, Lounge),
 * or drums sampled off old records (Backbeat; Bright, cleaner): the kit plays into its own bus, then the room's early
 * reflections, or the sampler's dust (12 bits at 26 kHz, as an SP-1200, darker, a tape's saturation).
 *   kick     a skin: a sine falling from the beater's pitch to the drum's (tuned to the chord's root, low), its second
 *            mode (1.6, short), the beater's click, a little saturation
 *   snare    two head modes (185 Hz, x 1.59), the wires (noise band-passed, rattling on a moment), the stick's crack;
 *            Bright a clap's three bursts; Lounge a cross-stick's woody knock; Brushes a brush's swish over a tap
 *   hats     six square waves at the 808's inharmonic ratios and noise, high-passed, the stick's tick
 *   ride     (new) its bell's ping (three inharmonic modes) over a long wash: Brushes' and Lounge's time
 *   shaker   (new) beads: noise band-passed high, a quick swell and fall
 *   toms     (new) in the fills: high, middle, low, tuned to the chord */
/* the drums' bus: (0.10.28) the pad's bus's memory, each filled and mixed down inside its own render (render_pad,
 * render_drums), neither inside the other, both on the first core */
#define dbl padl
#define dbr padr
static int16_t room_buf[2048];                   /* the room: 46 ms, mono */
static int room_w;
static float room_lp[2], dust_h[2], dust_ph, dust_lp[2], crk_lp;
static const float HAT6[6] = {205.3f / EN_SR, 304.4f / EN_SR, 369.6f / EN_SR, 522.7f / EN_SR, 540.0f / EN_SR, 800.0f / EN_SR};

static inline float dnoise(void)
{
    noise = noise * 1664525u + 1013904223u;
    return (float)(int32_t)noise * (1.0f / 2147483648.0f);
}

static void render_kick(uint32_t n, float g)
{
    drum_t *v = &drum[0];
    uint32_t j;
    float ph = v->ph, inc = v->inc, amp = v->amp, att = v->att, ph2 = v->idx, ck = v->x1, lp = v->x2;
    const dkit_t *K = dk_now();
    const float a2 = fm_expf(-6.9f / (0.05f * EN_SR)), cd = fm_expf(-6.9f / (K->k_ct * EN_SR)),
                kdrive = K->k_drive, kout = K->k_out;   /* (0.10.22: the kit's; Dusty driven hard) */
    static float amp2;
    if (!v->on)
        return;
    if (att == 0.0f)
        amp2 = amp * K->k_m2;
    for (j = 0; j < n; j++) {
        float x;
        lp += (dnoise() - lp) * K->k_clp;
        x = sine(ph) * amp * att + sine(ph2) * amp2 + lp * ck;
        x = fm_tanhf(x * kdrive) * kout * g;
        dbl[j] += x;
        dbr[j] += x;
        ph += inc;
        if (ph >= 1.0f)
            ph -= 1.0f;
        ph2 += inc * 1.6f;
        if (ph2 >= 1.0f)
            ph2 -= 1.0f;
        inc += (v->inc_end - inc) * 0.0016f;     /* (~15 ms: the skin settling) */
        amp *= v->adec;
        amp2 *= a2;
        ck *= cd;
        att += (1.0f - att) * 0.25f;
    }
    v->ph = ph;
    v->inc = inc;
    v->amp = amp;
    v->att = att;
    v->idx = ph2;
    v->x1 = fm_flush(ck);                        /* (0.10.10: flushed: see the pad's) */
    v->x2 = fm_flush(lp);
    amp2 = fm_flush(amp2);
    v->on = amp > 0.0005f;
}

/* a hat: the metal and noise, high-passed (Chamberlin SVF, ~4 to 10 kHz by Hats), the stick's tick; Brushes' a swish */
static void render_hat(drum_t *v, uint32_t n, float g, float pl, float pr)
{
    uint32_t j;
    int k;
    float x1, x2, amp, att;
    if (!v->on)
        return;
    x1 = v->x1, x2 = v->x2, amp = v->amp, att = v->att;
    const dkit_t *K = dk_now();
    const float hf = fm_minf(hat_f * K->h_f, 1.3f), mr = K->h_rate, mt = K->h_metal;
    if (K->h_brush) {                            /* Jazz: the brush on the snare, noise only, lower, swishing in */
        const float f = hat_f * 0.5f;
        for (j = 0; j < n; j++) {
            float hp, x;
            hp = dnoise() * 0.8f - x2 - 0.9f * x1;
            x1 += f * hp;
            x2 += f * x1;
            x = x1 * 0.7f * amp * att * g;
            dbl[j] += x * pl;
            dbr[j] += x * pr;
            amp *= v->adec;
            att += (1.0f - att) * 0.012f;
        }
        v->x1 = fm_flush(x1);
        v->x2 = fm_flush(x2);
        v->amp = amp;
        v->att = att;
        v->on = amp > 0.0005f;
        return;
    }
    for (j = 0; j < n; j++) {
        float in = 0.0f, hp, x;
        for (k = 0; k < 6; k++) {
            v->mph[k] += HAT6[k] * mr;
            if (v->mph[k] >= 1.0f)
                v->mph[k] -= 1.0f;
            in += v->mph[k] < 0.5f ? 0.17f : -0.17f;
        }
        in = mt * in + 0.5f * dnoise();
        hp = in - x2 - 0.7f * x1;
        x1 += hf * hp;
        x2 += hf * x1;
        x = (hp + (att < 0.6f ? dnoise() * 0.6f : 0.0f)) * amp * att * g;   /* (the tick, as it opens) */
        dbl[j] += x * pl;
        dbr[j] += x * pr;
        amp *= v->adec;
        att += (1.0f - att) * 0.3f;
    }
    v->x1 = fm_flush(x1);
    v->x2 = fm_flush(x2);
    v->amp = amp;
    v->att = att;
    v->on = amp > 0.0005f;
}

/* the snare */
static struct {
    float amp, ph, ph2, bamp, lp, hp, bp, ck;
    int32_t t;
    uint8_t on;
} sn;
static void snare_fire(float vel)
{
    sn.amp = vel;
    sn.bamp = vel;
    sn.ck = vel;
    sn.ph = sn.ph2 = 0.0f;
    sn.t = 0;
    sn.on = 1;
    midi(0x99, par[P_KIT] == 3 && !en_g_on ? 37 : 38, (uint32_t)(vel * 127.0f));
    midi(0x89, par[P_KIT] == 3 && !en_g_on ? 37 : 38, 0);
}
static void render_snare(uint32_t n, float g)
{
    uint32_t j;
    /* (0.10.22) the kit's: the body, the wires, a clap's bursts (Dance's three, Dusty's under the crack), a brush's
     * swish (Jazz); Lounge's Style its cross-stick, a woody knock, whatever the kit */
    const dkit_t *K = dk_now();
    const int rim = par[P_KIT] == 3 && !en_g_on, brush = !rim && K->s_type == SN_BRUSH;
    const float wt = rim ? 0.012f : K->s_wt, tau = 1.0f / (K->s_bgap > 400 ? 70.0f : 60.0f),
                dec = fm_expf(-6.9f / (wt * EN_SR)), bdec = fm_expf(-6.9f / ((rim ? 0.045f : K->s_ht) * EN_SR)),
                f1 = (rim ? 820.0f : K->s_f1) / EN_SR, f2 = f1 * (rim ? 2.03f : 1.59f), cd = fm_expf(-6.9f / (0.002f * EN_SR)),
                head = rim ? 0.9f : K->s_head, wire = rim ? 0.15f : K->s_wire, crack = rim ? 0.5f : K->s_crack,
                wlp = rim ? 0.55f : K->s_wlp, bdep = rim ? 0.0f : K->s_bdep;
    const int32_t bgap = rim ? 0 : K->s_bgap, blen = rim ? 0 : K->s_blen;
    if (!sn.on)
        return;
    for (j = 0; j < n; j++) {
        float nz = dnoise(), x, burst = 1.0f, w;
        int32_t t = sn.t++;
        sn.lp += (nz - sn.lp) * wlp;            /* the wires: band-passed, ~2 .. 7 kHz (the brush darker) */
        sn.hp += (sn.lp - sn.hp) * 0.1f;
        w = sn.lp - sn.hp;
        if (bgap && t < blen)                    /* the clap: quick re-attacks */
            burst = 1.0f + bdep * fm_expf(-(float)(t % bgap) * tau);
        else if (brush)                          /* the brush: swishing in */
            burst = fm_minf((float)t * (1.0f / 220.0f), 1.0f);
        else if (t < 44)                         /* the wires a moment after the stick */
            burst = (float)t * (1.0f / 44.0f);
        x = w * 1.5f * wire * sn.amp * burst + (sine(sn.ph) + 0.5f * sine(sn.ph2)) * head * sn.bamp + nz * sn.ck * crack;
        x *= g;
        dbl[j] += x * 0.92f;
        dbr[j] += x;
        sn.ph += f1;
        if (sn.ph >= 1.0f)
            sn.ph -= 1.0f;
        sn.ph2 += f2;
        if (sn.ph2 >= 1.0f)
            sn.ph2 -= 1.0f;
        sn.amp *= dec;
        sn.bamp *= bdec;
        sn.ck *= cd;
    }
    sn.ck = fm_flush(sn.ck);
    sn.on = sn.amp > 0.0005f || sn.bamp > 0.0005f;
}

/* (0.8.18) the new ones: the ride, the shaker, the toms */
static struct {
    float amp, wamp, ph[3], mph[6], x1, x2, pend;
    int32_t wait;
    uint8_t on;
} ride;
static struct {
    float amp, att, lp, hp, pend;
    int32_t wait, t;
    uint8_t on;
} shk;
static struct {
    float ph, inc, inc_end, amp, ck, pend, pend_f;
    int32_t wait;
    uint8_t on;
} tom;
static void ride_fire(float vel)
{
    ride.amp = vel;
    ride.wamp = vel;
    ride.on = 1;
    midi(0x99, 51, (uint32_t)(vel * 110.0f));
    midi(0x89, 51, 0);
}
static void shaker_fire(float vel)
{
    shk.amp = vel;
    shk.att = 0.0f;
    shk.t = 0;
    shk.on = 1;
    midi(0x99, 70, (uint32_t)(vel * 110.0f));
    midi(0x89, 70, 0);
}
static void tom_fire(float vel, float f)
{
    const dkit_t *K = dk_now();
    const uint32_t nt = f > 160.0f ? 50u : f > 110.0f ? 47u : 43u;   /* (the high, middle or low tom: before the kit's tuning) */
    f *= K->t_scale;                             /* (0.10.22: the kit's tuning, pitch fall) */
    tom.inc = f * K->t_drop / EN_SR;
    tom.inc_end = f / EN_SR;
    tom.amp = vel;
    tom.ck = vel;
    tom.on = 1;
    midi(0x99, nt, (uint32_t)(vel * 110.0f));
    midi(0x89, nt, 0);
}
static void render_ride(uint32_t n, float g)
{
    static const float R[3] = {590.0f / EN_SR, 1422.0f / EN_SR, 2201.0f / EN_SR};
    const dkit_t *K = dk_now();
    const float pd = fm_expf(-6.9f / (0.7f * EN_SR)), wd = fm_expf(-6.9f / (K->r_wash * EN_SR)), rr = K->r_rate, rb = K->r_bell;
    uint32_t j;
    int k;
    if (!ride.on)
        return;
    for (j = 0; j < n; j++) {
        float in = 0.0f, hp, x, p;
        for (k = 0; k < 6; k++) {
            ride.mph[k] += HAT6[k] * rr;
            if (ride.mph[k] >= 1.0f)
                ride.mph[k] -= 1.0f;
            in += ride.mph[k] < 0.5f ? 0.17f : -0.17f;
        }
        in = 0.6f * in + 0.4f * dnoise();
        hp = in - ride.x2 - 0.5f * ride.x1;
        ride.x1 += 0.75f * hp;
        ride.x2 += 0.75f * ride.x1;
        p = 0.0f;
        for (k = 0; k < 3; k++) {
            ride.ph[k] += R[k];
            if (ride.ph[k] >= 1.0f)
                ride.ph[k] -= 1.0f;
            p += sine(ride.ph[k]) * (k ? 0.5f : 1.0f);
        }
        x = (p * rb * ride.amp + hp * 0.5f * ride.wamp) * g;
        dbl[j] += x * 0.7f;
        dbr[j] += x;
        ride.amp *= pd;
        ride.wamp *= wd;
    }
    ride.x1 = fm_flush(ride.x1);
    ride.x2 = fm_flush(ride.x2);
    ride.on = ride.wamp > 0.0015f;               /* (0.10.19: let go at -56 dB, not -66: it rang on, unheard) */
}
static void render_shaker(uint32_t n, float g)
{
    const dkit_t *K = dk_now();
    const float dd = fm_expf(-6.9f / (K->sh_dec * EN_SR)), sl = K->sh_lp;
    uint32_t j;
    if (!shk.on)
        return;
    for (j = 0; j < n; j++) {
        float x;
        shk.lp += (dnoise() - shk.lp) * sl;      /* the beads: high, ~5 .. 12 kHz */
        shk.hp += (shk.lp - shk.hp) * 0.35f;
        x = (shk.lp - shk.hp) * shk.amp * shk.att * g;
        dbl[j] += x;
        dbr[j] += x * 0.6f;
        shk.att += (1.0f - shk.att) * 0.004f;    /* (a quick swell: the beads thrown) */
        if (shk.t++ > 300)
            shk.amp *= dd;
    }
    shk.lp = fm_flush(shk.lp);
    shk.hp = fm_flush(shk.hp);
    shk.on = shk.amp > 0.0005f;
}
static void render_tom(uint32_t n, float g)
{
    const dkit_t *K = dk_now();
    const float d = fm_expf(-6.9f / (K->t_dec * EN_SR)), cd = fm_expf(-6.9f / (0.003f * EN_SR)), sk = K->t_skin,
                dr = K->t_drive, dro = 1.04f / dr;
    uint32_t j;
    if (!tom.on)
        return;
    for (j = 0; j < n; j++) {
        float x = (sine(tom.ph) + 0.3f * sine(tom.ph * 1.5f)) * tom.amp + dnoise() * tom.ck * sk;
        x = fm_tanhf(x * dr) * dro * g;
        dbl[j] += x * 0.8f;
        dbr[j] += x;
        tom.ph += tom.inc;
        if (tom.ph >= 1.0f)
            tom.ph -= 1.0f;
        tom.inc += (tom.inc_end - tom.inc) * 0.001f;
        tom.amp *= d;
        tom.ck *= cd;
    }
    tom.ck = fm_flush(tom.ck);
    tom.on = tom.amp > 0.0005f;
}

/* (0.8.20) the bell (an agogo, a gankogui): two iron bells, high and low, a ring of three inharmonic modes and the
 * stick's click. (0.10.22) One voice for every percussion sound now, each a row of PERC: three modes (Hz, ratios,
 * levels, T60), and noise (its band, its T60, a clap's bursts). Highlife's Style rings the bells; Groove's Drums lane
 * plays its kit's two */
typedef struct {
    float f, r1, r2, g1, g2, dec, nz, nzt, nlp, nhp;
    int16_t bgap, blen;
    uint8_t note;
} perc_t;
static const perc_t PERC[EN_NPC] = {
    {700.0f, 2.42f, 4.07f, 0.45f, 0.2f, 0.22f, 0.4f, 0.002f, 1.0f, 0.0f, 0, 0, 68},     /* agogo, low */
    {930.0f, 2.42f, 4.07f, 0.45f, 0.2f, 0.22f, 0.4f, 0.002f, 1.0f, 0.0f, 0, 0, 67},     /* agogo, high */
    {760.0f, 2.21f, 3.9f, 0.3f, 0.1f, 0.07f, 0.5f, 0.003f, 0.8f, 0.1f, 0, 0, 76},       /* wood block */
    {820.0f, 2.03f, 3.4f, 0.5f, 0.15f, 0.045f, 0.9f, 0.004f, 0.6f, 0.1f, 0, 0, 37},     /* cross-stick */
    {1650.0f, 1.47f, 2.61f, 0.6f, 0.3f, 0.06f, 1.4f, 0.012f, 0.9f, 0.25f, 0, 0, 37},    /* rimshot */
    {5200.0f, 1.37f, 1.81f, 0.6f, 0.5f, 0.12f, 1.6f, 0.16f, 0.95f, 0.5f, 0, 0, 54},     /* tambourine */
    {1100.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.01f, 2.2f, 0.14f, 0.6f, 0.12f, 330, 1000, 39},  /* clap */
    {562.0f, 1.48f, 2.9f, 0.8f, 0.15f, 0.28f, 0.2f, 0.002f, 1.0f, 0.0f, 0, 0, 56},      /* cowbell */
    {590.0f, 2.41f, 3.73f, 0.5f, 0.35f, 0.8f, 0.3f, 0.002f, 1.0f, 0.0f, 0, 0, 53},      /* the ride's bell */
    {2100.0f, 1.6f, 2.9f, 0.25f, 0.1f, 0.03f, 2.0f, 0.05f, 0.85f, 0.35f, 230, 460, 39}, /* a snap off a record */
};
static struct {
    float ph[3], inc[3], g[3], amp, ck, d, cd, lp, hp, nlp, nhp, nz;
    int32_t t, bgap, blen;
    uint8_t on;
} agb;
static void perc_fire(int pc, float vel)
{
    const perc_t *P = &PERC[(unsigned)pc < EN_NPC ? pc : 0];
    const float R[3] = {1.0f, P->r1, P->r2};
    int k;
    for (k = 0; k < 3; k++) {
        agb.inc[k] = P->f * R[k] / EN_SR;
        agb.ph[k] = 0.0f;
    }
    agb.g[0] = P->g1 > 0.0f || P->g2 > 0.0f ? 1.0f : 0.0f, agb.g[1] = P->g1, agb.g[2] = P->g2;
    agb.d = fm_expf(-6.9f / (P->dec * EN_SR));
    agb.cd = fm_expf(-6.9f / (P->nzt * EN_SR));
    agb.nlp = P->nlp, agb.nhp = P->nhp, agb.nz = P->nz;
    agb.bgap = P->bgap, agb.blen = P->blen;
    agb.amp = vel;
    agb.ck = vel;
    agb.t = 0;
    agb.on = 1;
    midi(0x99, P->note, (uint32_t)(vel * 110.0f));
    midi(0x89, P->note, 0);
}
static void agogo_fire(int hi, float vel)
{
    perc_fire(hi ? PC_AGOGO_HI : PC_AGOGO_LO, vel);
}
static void render_agogo(uint32_t n, float g)
{
    uint32_t j;
    int k;
    if (!agb.on)
        return;
    for (j = 0; j < n; j++) {
        float x = 0.0f, nz = dnoise(), b = 1.0f;
        for (k = 0; k < 3; k++) {
            agb.ph[k] += agb.inc[k];
            if (agb.ph[k] >= 1.0f)
                agb.ph[k] -= 1.0f;
            x += sine(agb.ph[k]) * agb.g[k];
        }
        agb.lp += (nz - agb.lp) * agb.nlp;      /* the noise's band */
        agb.hp += (agb.lp - agb.hp) * agb.nhp;
        if (agb.bgap && agb.t < agb.blen)        /* a clap's bursts */
            b = 0.35f + 1.4f * fm_expf(-(float)(agb.t % agb.bgap) * (1.0f / 50.0f));
        agb.t++;
        x = (x * agb.amp + (agb.lp - agb.hp) * agb.ck * agb.nz * b) * g;
        dbl[j] += x * 1.0f;
        dbr[j] += x * 0.65f;
        agb.amp *= agb.d;
        agb.ck *= agb.cd;
    }
    agb.ck = fm_flush(agb.ck);
    agb.amp = fm_flush(agb.amp);
    agb.lp = fm_flush(agb.lp);
    agb.hp = fm_flush(agb.hp);
    agb.on = agb.amp > 0.0005f || agb.ck > 0.0005f;
}

static void render_drums(uint32_t n)
{
    uint32_t j;
    const float g = pulse_vol * 1.45f * mg[3];   /* (StoryBox 0.3: louder) */
    const dkit_t *K = dk_now();                  /* (0.10.22: the kit's bus) */
    const int dusty = K->dusty, bb = K->crackle;
    const float bl = K->b_lp, bd = K->b_drive, bo = K->b_out, bq = K->b_bits, bqi = bq > 0.0f ? 1.0f / bq : 0.0f,
                brt = K->b_rate / EN_SR, room = K->room, kg = K->gain;
    for (j = 0; j < n; j++)
        dbl[j] = dbr[j] = 0.0f;
    render_kick(n, g);
    render_hat(&drum[1], n, g * 0.2f * K->h_lvl, 0.6f, 1.0f);    /* closed: a little right */
    render_hat(&drum[2], n, g * 0.14f * K->h_lvl, 1.0f, 0.7f);   /* open: a little left */
    render_snare(n, g * 0.5f);
    render_ride(n, g * 0.16f);
    render_shaker(n, g * 0.13f);
    render_tom(n, g * 0.55f);
    render_agogo(n, g * 0.16f);
    for (j = 0; j < n; j++) {
        float l = dbl[j], r = dbr[j], m = 0.5f * (l + r), e = 0.0f;
        int t;
        if (lite_left <= 0) {                    /* the room: its early reflections, left and right in turn (0.8.24:
                                                  * not while shedding) */
            static const int16_t TAP[6] = {269, 428, 613, 851, 1147, 1473};   /* 6 .. 33 ms */
            static const float TG[6] = {0.5f, 0.45f, 0.38f, 0.32f, 0.25f, 0.2f};
            float el = 0.0f, er = 0.0f;
            room_buf[room_w] = (int16_t)(fm_clampf(m, -1.0f, 1.0f) * 32767.0f);
            for (t = 0; t < 6; t++) {
                const float s = (float)room_buf[(room_w - TAP[t]) & 2047] * (1.0f / 32767.0f) * TG[t];
                if (t & 1)
                    er += s;
                else
                    el += s;
            }
            room_w = (room_w + 1) & 2047;
            room_lp[0] += (el - room_lp[0]) * 0.4f;   /* (the walls soften it) */
            room_lp[1] += (er - room_lp[1]) * 0.4f;
            e = room;
            l += room_lp[0] * e;
            r += room_lp[1] * e;
        }
        if (dusty) {                             /* the sampler: held (Dusty 22 kHz, Live 32), fewer bits (12, 13),
                                                  * darker, saturated; Dusty off a record (its crackle) */
            dust_ph += brt;
            if (dust_ph >= 1.0f || brt <= 0.0f) {
                dust_ph -= dust_ph >= 1.0f ? 1.0f : 0.0f;
                dust_h[0] = bq > 0.0f ? (float)(int)(l * bq) * bqi : l;
                dust_h[1] = bq > 0.0f ? (float)(int)(r * bq) * bqi : r;
            }
            dust_lp[0] += (dust_h[0] - dust_lp[0]) * bl;
            dust_lp[1] += (dust_h[1] - dust_lp[1]) * bl;
            l = fm_tanhf(dust_lp[0] * bd) * bo;
            r = fm_tanhf(dust_lp[1] * bd) * bo;
        } else if (bd > 1.0f) {                  /* (Dance: punchy, clean: saturated, not held or darkened) */
            l = fm_tanhf(l * bd) * bo;
            r = fm_tanhf(r * bd) * bo;
            if (bb && en_playing && mg[3] > 0.01f       /* the record: a soft hiss, a crackle now and then; (0.10.8) in
                                                  * Groove only under a drum loop playing (not in the silence) */
                && (!en_g_on || ((en_g_state[EN_GL_DRUMS] == EN_GS_PLAY || en_g_state[EN_GL_DRUMS] == EN_GS_DUB) && !en_g_mute[EN_GL_DRUMS]))) {
                const float hs = dnoise() * 0.0035f;
                float c = 0.0f;
                if ((noise >> 19) == 0u)          /* (~5 pops a second) */
                    c = dnoise() * (0.02f + 0.04f * (float)((noise >> 12) & 7u) * (1.0f / 7.0f));
                crk_lp += (hs + c - crk_lp) * 0.5f;
                l += crk_lp * pulse_vol * mg[3];
                r += crk_lp * pulse_vol * mg[3];
            }
        }
        l *= kg;
        r *= kg;
        mixl[j] += l;
        mixr[j] += r;
        rsend[j] += (l + r) * 0.08f;
        esend[j] += (l + r) * 0.02f;
    }
    room_lp[0] = fm_flush(room_lp[0]);
    room_lp[1] = fm_flush(room_lp[1]);
    dust_lp[0] = fm_flush(dust_lp[0]);
    dust_lp[1] = fm_flush(dust_lp[1]);
}

/* ------------------------------------------------------------------ lead --- */
/* StoryBox's lead, three voices. Five ways to make a sound (StoryBox 0.3: Rhodes for the piano, a bowed solo voice
 * through a body's resonances for Violin and Cello, a slide guitar):
 *   FM      two operators: a bright strike (the index fading) over a body that rings (kalimba, bell)
 *   FLUTE   a warm tone (a little self-modulation and an octave), a breath band-passed from noise, a chiff as the note
 *           starts, vibrato easing in after a moment
 *   STRING  a plucked string (Karplus-Strong): a burst of filtered noise in a delay line the length of the note, fed
 *           back through a gentle low-pass; a guitar
 *           (Slide: one voice, the string's length gliding from note to note: a bottleneck's slide, sliding up into
 *           a fresh note)
 *   PIANO   a Rhodes: two pairs, a body (FM 1:1, its index fading to a floor, ringing long) and a tine (14:1, a
 *           short bright clang); the body's twin a little sharp; a slow stereo tremolo
 *   BOWED   a bowed string: a near-saw, brighter as the bow presses (the swell), a slow vibrato easing in, the bow's
 *           hiss, through the body's resonances (a violin's: its air, its wood and the bridge's hill; a cello's,
 *           an octave and more lower)
 * ring: how long a struck note rings (s; 0 held: it lasts while the key is down, then fades over rel) */
enum { LK_FM, LK_FLUTE, LK_STRING, LK_PIANO, LK_BOWED };
static float lead_vib, lead_trem, lead_last;   /* (lead_last: the last note's pitch, for Glide) */
static float body_s[2][3][2];                    /* the bowed body's three resonators a side: band, low */
static int16_t ks[NLEAD + TH_PARTS_KS][KS_N] EN_POOL;   /* the strings: the player's lead voices, then the themes' two parts */
static int ks_base;                              /* the row of ks[] a voice array starts at: 0 the lead, NLEAD + p a theme part */          /* the strings, as 16-bit samples (x 16384) */
static const struct {
    uint8_t kind, legato, body;                  /* legato: one voice, gliding (with Glide); body: 1 violin, 2 cello */
    int8_t oct;
    float ratio, idx, idx_t, ring, atk, rel, vib, breath, detune, gain;
} LEADS[EN_NLEAD] = {
    {LK_FM, 0, 0, 0, 5.4f, 1.4f, 0.07f, 2.4f, 0.002f, 0.4f, 0.0f, 0.0f, 0.0f, 1.0f},        /* kalimba: a tick, a round body */
    {LK_FM, 0, 0, 0, 3.5f, 2.2f, 0.9f, 3.5f, 0.003f, 0.6f, 0.0f, 0.0f, 0.0f, 1.0f},         /* bell: a music box's */
    {LK_FLUTE, 1, 0, 0, 1.0f, 0.0f, 0.0f, 0.0f, 0.09f, 0.8f, 0.0045f, 0.06f, 0.0f, 1.0f},   /* flute (0.4: a slower release) */
    {LK_STRING, 0, 0, 0, 1.0f, 0.0f, 0.0f, 4.0f, 0.001f, 0.15f, 0.0f, 0.0f, 0.0f, 0.9f},    /* guitar (0.4: quieter) */
    {LK_PIANO, 0, 0, 0, 1.0f, 0.9f, 1.1f, 4.5f, 0.002f, 0.9f, 0.0f, 0.0f, 0.0008f, 1.05f},  /* Rhodes: warm, a bell-like tine;
                                                                                              * sustained while held */
    {LK_BOWED, 0, 1, 0, 1.0f, 1.9f, 60.0f, 0.0f, 0.16f, 1.2f, 0.0065f, 0.03f, 0.0018f, 1.25f},  /* violin (a slower release) */
    {LK_BOWED, 0, 2, -1, 1.0f, 1.8f, 60.0f, 0.0f, 0.24f, 1.2f, 0.0055f, 0.025f, 0.0015f, 1.35f}, /* cello */
    {LK_STRING, 1, 0, 0, 1.0f, 0.0f, 0.0f, 10.0f, 0.001f, 0.25f, 0.0075f, 0.0f, 0.0f, 1.0f},  /* slide guitar: long (quieter) */
    {LK_PIANO, 0, 1, 0, 1.0f, 2.0f, 2.5f, 3.2f, 0.001f, 0.35f, 0.0f, 0.0012f, 0.0016f, 1.0f},  /* (0.10.25) Piano: the Rhodes'
                                                  * voice made acoustic (body 1): brighter struck, its brightness
                                                  * falling away fast, a hammer's knock, two strings a hair apart; no
                                                  * tine clang, no tremolo; a quicker damper */
};
/* the bodies' resonances: Hz, Q, gain; and how much of the string goes straight through */
static const float BODY[2][3][3] = {
    {{290.0f, 3.0f, 0.9f}, {470.0f, 4.0f, 1.1f}, {2900.0f, 1.4f, 0.8f}},     /* violin: its air, its wood, the bridge */
    {{110.0f, 3.0f, 1.0f}, {210.0f, 3.5f, 1.1f}, {1400.0f, 1.4f, 0.7f}},     /* cello */
};

int en_lead_snap(int n)                          /* down to the scale (the root kept) */
{
    int i, r = par[P_ROOT];
    for (i = 0; i < 12; i++, n--)
        if (pool >> (((n - r) % 12 + 12) % 12) & 1u)
            return n;
    return n + 12;
}

static void ks_pluck(lead_t *v, int i, float f, float vel)   /* the string's first shape: a pick's burst of noise */
{
    float lp = 0.0f, k = 0.07f + 0.3f * lead_tone * (0.5f + 0.5f * vel), len = EN_SR / f - 0.5f;
    int j, n, pick;
    if (len > (float)(KS_N - 4))
        len = (float)(KS_N - 4);
    n = (int)len + 2;
    for (j = 0; j < n; j++) {                    /* noise, low-passed: a softer pick is darker */
        noise = noise * 1664525u + 1013904223u;
        lp += ((float)(int32_t)noise * (1.0f / 2147483648.0f) - lp) * k;
        ks[i][j] = (int16_t)(fm_clampf(lp * 3.0f, -1.99f, 1.99f) * 16384.0f);
    }
    pick = (int)(len * 0.13f);                   /* plucked near the bridge: the comb that leaves out some overtones */
    for (j = n - 1; j >= pick && pick > 0; j--)
        ks[i][j] = (int16_t)((float)ks[i][j] - 0.6f * (float)ks[i][j - pick]);
    for (j = n; j < KS_N; j++)
        ks[i][j] = 0;
    v->ksl = len;
    v->ksw = n;
    v->kslp = 0.0f;
}

static void lead_note_on(int key, int vel)
{
    int sd = par[P_LSOUND], n = key + 12 * (par[P_LOCT] + LEADS[sd].oct), i, best = 0, kind = LEADS[sd].kind;   /* (0.5:
                                                                                     * every key its own note) */
    float lo = 9.0f, fv = (float)vel / 127.0f, from = 0.0f;
    lead_t *v;
    while (n > 100)
        n -= 12;
    while (n < 28)
        n += 12;
    if (LEADS[sd].legato && lead_glide_t > 0.0f) {   /* one voice, gliding legato (the flute, the slide) */
        v = &lead[0];
        for (i = 1; i < NLEAD; i++)
            lead[i].on = 0;
        if (v->on && v->held) {
            v->inc_t = mtof((float)n) * (1.0f / EN_SR);
            lead_last = v->inc_t;
            midi(0x84, v->note, 0);
            v->key = (uint8_t)key;
            v->note = (uint8_t)n;
            midi(0x94, (uint32_t)n, (uint32_t)vel);
            return;
        }
        if (v->on && kind == LK_STRING)          /* the string still ringing: picked again, sliding from its note */
            from = v->inc;
        best = 0;
    } else {
        for (i = 0; i < NLEAD; i++) {            /* a free voice, or the quietest */
            float a = lead[i].on ? lead[i].amp * lead[i].rel : -1.0f;
            if (a < lo)
                lo = a, best = i;
        }
    }
    v = &lead[best];
    if (v->on)
        midi(0x84, v->note, 0);
    v->on = 1;
    v->held = 1;
    v->key = (uint8_t)key;
    v->note = (uint8_t)n;
    v->cph = v->mph = v->mph2 = 0.0f;
    v->cph2 = 0.37f;
    v->blp = v->bhp = 0.0f;
    v->chiff = 1.0f;
    v->vt = 0.0f;
    v->inc = v->inc_t = mtof((float)n) * (1.0f / EN_SR);
    if (LEADS[sd].legato && kind == LK_STRING)   /* the slide: from the last note, or up into this one */
        v->inc = from > 0.0f ? from : v->inc_t * 0.9439f;
    else if (lead_glide_t > 0.0f && lead_last > 0.0f)   /* Glide (0.5: every sound): from the note before */
        v->inc = lead_last;
    lead_last = v->inc_t;
    v->amp = 0.35f + 0.65f * fv;
    v->amp2 = 0.5f * fv + 0.15f;
    v->att = 0.0f;
    {
        const float lt = pres && kind != LK_BOWED ? fm_minf(lead_tone + 0.3f * pres_oct, 1.0f) : lead_tone;   /* (Presence) */
        v->idx = LEADS[sd].idx * (0.3f + 1.4f * lt) * (0.6f + 0.6f * fv) * (1.0f / FM_TWO_PI) *
                 (pres && kind == LK_PIANO ? 1.0f + 0.8f * pres_oct : 1.0f);
        v->idx2 = (0.4f + 1.2f * lt) * fv * (1.0f / FM_TWO_PI);
    }
    v->rel = 1.0f;
    if (kind == LK_STRING)
        ks_pluck(v, best, v->inc * EN_SR, fv);
    midi(0x94, (uint32_t)n, (uint32_t)vel);
}

static void lead_note_off(int key)
{
    int i;
    for (i = 0; i < NLEAD; i++)
        if (lead[i].on && lead[i].held && lead[i].key == key) {
            lead[i].held = 0;
            midi(0x84, lead[i].note, 0);
        }
}

/* StoryBox 0.6, the answer (call and response, as NACHFAHRT's): a phrase played on the lead, then a beat's rest, and
 * StoryBox plays it back, changed: its rhythm kept (now and then a note left out), its notes moved along the scale,
 * more the higher Answer (a step here and there, the shape turned over, the whole moved up or down, an octave), and
 * its last note on a note of the chord. Kept as events, not sound. A key played while it answers stops it: it
 * listens again. */
#define ANS_N 32
static struct {
    uint8_t key, vel, state, firm;               /* (resp: 0 waiting, 1 sounding, 2 done; firm (0.8.3): on a beat or
                                                  * long, so a note of the chord when it sounds) */
    uint32_t on, off;
} call[ANS_N], resp[ANS_N];
static int call_n, call_held, resp_n, ans_state;   /* ans_state: 0 listening, 1 waiting for the beat, 2 answering */
static int imp_rest;                             /* (0.7, improvising) beats to its next phrase */
static uint32_t smp, call_last, ans_t0;
volatile uint8_t en_ans_ring[16];                /* the answer's notes, for the screen: the key, | 0x80 let go */
volatile uint8_t en_ans_w;

static void ans_note(int key, int on, int vel)  /* (0.8.15: each note its own velocity; was the first's) */
{
    if (on)
        lead_note_on(key, vel);
    else
        lead_note_off(key);
    en_ans_ring[en_ans_w & 15u] = (uint8_t)((key & 0x7F) | (on ? 0 : 0x80));
    BARRIER();
    en_ans_w++;
}

static void ans_stop(void)
{
    int i;
    for (i = 0; i < resp_n; i++)
        if (resp[i].state == 1) {
            ans_note(resp[i].key, 0, 0);
            resp[i].state = 2;
        }
    ans_state = 0;
    resp_n = 0;
}

static void call_on(int key, int vel)
{
    int i;
    if (ans_state)
        ans_stop();                              /* the player again: the answer gives way */
    imp_rest = 4;                                /* (and the improvising waits) */
    if (ts == 2 && !en_playing)                  /* (0.10.25) stopped by PLAY's tape, the ring held silent: let it go, so
                                                  * the lead is heard while the story rests (back in 30 ms) */
        tape_play(-1);
    if (ans_amt > 0.0f) {
        if (call_n && !call_held && smp - call_last > (uint32_t)(EN_SR * 4.0f))
            call_n = 0;                          /* a long rest: a new phrase */
        if (call_n == ANS_N) {                   /* (the last sixteen kept) */
            for (i = 1; i < ANS_N; i++)
                call[i - 1] = call[i];
            call_n--;
        }
        call[call_n].key = (uint8_t)key;
        call[call_n].vel = (uint8_t)vel;
        call[call_n].on = smp;
        call[call_n].off = 0;
        call_n++;
        call_held++;
    }
    lead_note_on(key, vel);
}

static void call_off(int key)
{
    int i;
    for (i = call_n - 1; i >= 0; i--)
        if (call[i].key == key && !call[i].off) {
            call[i].off = smp ? smp : 1u;
            if (call_held > 0)
                call_held--;
            call_last = smp;
            break;
        }
    lead_note_off(key);
}

static int scale_note(int d, const int *sc, int m)   /* degree d of the scale (from the root's C below 28) */
{
    int r = par[P_ROOT] % 12, o = d >= 0 ? d / m : -((-d + m - 1) / m);
    return r + 12 * o + sc[d - o * m];
}
static int scale_deg(int key, const int *sc, int m)  /* the degree at or just below key */
{
    int r = par[P_ROOT] % 12, o = (key - r) >= 0 ? (key - r) / 12 : -((r - key + 11) / 12), i, rel = key - r - 12 * o;
    for (i = m - 1; i > 0 && sc[i] > rel; i--)
        ;
    return o * m + i;
}

static void ans_build(void)                      /* the call, changed, into resp */
{
    int sc[12], m = en_scale(pool, sc), i, j, d0, inv, shift, oct, n = 0;
    const float a = fm_minf(ans_amt * 2.0f, 1.0f);   /* (0.7: the knob's first half; past it, all the way) */
    const int i0 = ans_amt <= 0.3f && call_n > 4 ? call_n - 4 : 0;   /* (0.8: a short answer, to the call's last four) */
    uint32_t t0 = call[i0].on;
    if (m < 3)
        return;
    d0 = scale_deg(call[i0].key, sc, m);
    inv = frand() < a * 0.5f;
    shift = frand() < 0.2f + 0.5f * a ? (frand() < 0.5f ? -1 : 1) * (1 + (frand() < a)) : 0;
    oct = frand() < a * 0.2f ? (call[0].key < 72 ? 12 : -12) : 0;
    for (i = i0; i < call_n; i++) {
        int d = scale_deg(call[i].key, sc, m) - d0, k;
        if (i > i0 && i < call_n - 1 && call_n - i0 > 3 && frand() < a * 0.25f) {   /* a note left out: the one before held on */
            if (n)
                resp[n - 1].off = (call[i].off ? call[i].off : call[i].on + (uint32_t)(step_len * 2.0f)) - t0;
            continue;
        }
        if (inv)
            d = -d;
        d += d0 + shift;
        if (i > i0 && frand() < a * 0.5f)
            d += frand() < 0.5f ? -1 : 1;
        k = scale_note(d, sc, m) + oct;
        if (i == call_n - 1) {                   /* the last: onto the chord */
            for (j = 0; j < 3; j++) {
                int c, pc[2] = {scale_note(d - j, sc, m) + oct, scale_note(d + j, sc, m) + oct}, h, f = 0;
                for (h = 0; h < 2 && !f; h++) {
                    int p = ((pc[h] % 12) + 12) % 12;
                    if (p == en_chord_root % 12)
                        f = 1;
                    for (c = 0; c < EN_NPAD && !f; c++)
                        if (en_chord[c] % 12 == p)
                            f = 1;
                    if (f)
                        k = pc[h];
                }
                if (f)
                    break;
            }
        }
        while (k < 36)
            k += 12;
        while (k > 96)
            k -= 12;
        resp[n].key = (uint8_t)k;
        resp[n].vel = (uint8_t)(call[i].vel * 0.85f);
        resp[n].on = call[i].on - t0;
        resp[n].off = (call[i].off > call[i].on ? call[i].off : call[i].on + (uint32_t)(step_len * 2.0f)) - t0;
        resp[n].state = 0;
        resp[n].firm = 0;
        n++;
    }
    resp_n = n;
}

static void ans_go(void)
{
    ans_build();
    call_n = 0;
    ans_t0 = smp;
    ans_state = resp_n ? 2 : 0;
}

/* (0.7) Improvise: Answer past its middle, StoryBox plays leads of its own between the player's phrases (and still
 * answers them). A phrase of one or two bars on the scale, a walk mostly by steps from a note of the chord, now
 * and then a leap, ending on the chord; how many notes, and how short the rests between phrases, with Energy
 * (and the knob). A key played: it gives way at once, and waits a little after */
static int chord_has(int pc)
{
    int c;
    pc = ((pc % 12) + 12) % 12;
    if (pc == en_chord_root % 12)
        return 1;
    for (c = 0; c < EN_NPAD; c++)
        if (en_chord[c] % 12 == pc)
            return 1;
    return 0;
}
/* (0.8.3) the improviser, after the way jazz players and the programs that learn from them build a line (Bob Keller's
 * Impro-Visor sorts a solo's notes as chord tones, colour, approach and scale tones; Al Biles's GenJam keeps and varies
 * its own phrases): on the beats and the long notes, a note of the chord; between, steps through the scale, passing; a
 * leap lands on the chord and steps back the other way; now and then the last phrase's rhythm again, new notes on it;
 * and at the end, onto the chord, held. When a note sounds (ans_tick), one that should be the chord's and isn't (the
 * chord moved on since) slides to the nearest that is */
static uint8_t imp_rh[ANS_N], imp_rd[ANS_N], imp_rn;   /* the last phrase's rhythm: its notes' sixteenths and lengths */
static int8_t imp_dd[ANS_N];                     /* (0.8.13) and its notes, as steps from its first (a sequence's) */
static int chord_near(int d, const int *sc, int m, int dir)   /* the scale degree nearest d that is the chord's (dir
                                                  * first: 1 up, -1 down, 0 either) */
{
    int j;
    for (j = 0; j <= 3; j++) {
        int a = dir < 0 ? d - j : d + j, b = dir < 0 ? d + j : d - j;
        if (chord_has(scale_note(a, sc, m)))
            return a;
        if (chord_has(scale_note(b, sc, m)))
            return b;
    }
    return d;
}
/* (0.8.15) the improviser's rhythm, as a player's: built a beat at a time from cells (a quarter; two eighths; a dotted
 * eighth and a sixteenth; an eighth and two sixteenths; four sixteenths; the off eighth alone; a sixteenth and a
 * dotted eighth; a long note over the next beat; a beat's rest), more of the busy ones with Energy, fewer of the
 * sixteenths when it swings; the first bar a motif, the second the same motif to its middle then an ending, landing
 * on a strong beat and held; sometimes a pickup of an eighth or two into the one. Times in sixteenths from the beat
 * before the phrase's first bar (the pickup's beat) */
static const uint8_t CELL_ON[9][4] = {{0}, {0, 2}, {0, 3}, {0, 2, 3}, {0, 1, 2, 3}, {2}, {0, 1}, {0}, {0}};
static const uint8_t CELL_DUR[9][4] = {{4}, {2, 2}, {3, 1}, {2, 1, 1}, {1, 1, 1, 1}, {2}, {1, 3}, {8}, {0}};
static const uint8_t CELL_N[9] = {1, 2, 2, 3, 4, 1, 2, 1, 0};
static int imp_cell(float e, float wild, int last_beat)
{
    float w[9], t = 0.0f, r;
    int c;
    const float sw = swing > 0.06f ? 0.3f : 1.0f;   /* (swung: the sixteenths' cells rarer) */
    w[0] = 1.4f - 0.6f * e;                      /* quarter */
    w[1] = (1.4f + 0.4f * e) * (sw < 1.0f ? 0.7f : 1.0f);   /* two eighths (swung: fewer, more space) */
    w[2] = (0.5f + 0.5f * e) * sw;               /* dotted eighth, sixteenth */
    w[3] = (0.3f + 0.8f * e + 0.3f * wild) * sw; /* eighth, two sixteenths */
    w[4] = (0.05f + 0.6f * e * e + 0.3f * wild) * sw;   /* four sixteenths: a run */
    w[5] = sw < 1.0f ? 1.0f : 0.7f;              /* the off eighth: syncopation (swung: more) */
    w[6] = (0.2f + 0.3f * e) * sw;               /* a snap */
    w[7] = last_beat ? 0.0f : 0.6f - 0.3f * e;   /* a long note over two beats */
    w[8] = 0.9f - 0.6f * e - 0.3f * wild;        /* a rest */
    for (c = 0; c < 9; c++)
        t += w[c] > 0.0f ? w[c] : 0.0f;
    r = frand() * t;
    for (c = 0; c < 8; c++) {
        r -= w[c] > 0.0f ? w[c] : 0.0f;
        if (r < 0.0f)
            break;
    }
    return c;
}
static int imp_rhythm(uint8_t *rh, uint8_t *rd, int bars, float e, float wild)
{
    const int beats = (int)en_bar_len / 4;
    int motif[8], b, j, rn = 0, bar, pick = frand() < 0.45f;
    for (b = 0; b < beats && b < 8; b++) {
        motif[b] = imp_cell(e, wild, b == beats - 1);
        if (b == 0 && (motif[b] == 8 || motif[b] == 5) && !pick)
            motif[b] = 1;                        /* (the one heard, unless a pickup leads into it) */
        if (motif[b] == 7 && b + 1 < beats && b + 1 < 8)
            motif[++b] = 8;                      /* (the long note's second beat) */
    }
    if (pick) {                                  /* a pickup: an eighth, or two eighths, or two sixteenths, into the one */
        static const uint8_t PON[3][2] = {{2, 0}, {0, 2}, {2, 3}}, PD[3][2] = {{2, 0}, {2, 2}, {1, 1}};
        const int q = irand(3), qn = q ? 2 : 1;
        for (j = 0; j < qn; j++) {
            rh[rn] = PON[q][j];
            rd[rn++] = PD[q][j];
        }
    }
    for (bar = 0; bar < bars; bar++) {
        const int last = bar == bars - 1, land = beats == 3 ? 2 : beats / 2;   /* (the ending lands on beat 3; in 3/4
                                                  * on beat 3 too, the bar's last) */
        for (b = 0; b < beats; b++) {
            int c = motif[b], at = 4 + (bar * beats + b) * 4;
            if (last && bars > 1 && b > 0 && b >= land - 1 && b < land) {
                c = frand() < 0.5f ? 1 : 0;      /* (the approach to the landing: plain) */
            }
            if (last && b == land && (bars > 1 || frand() < 0.5f)) {   /* the landing: held to the bar's end */
                rh[rn] = (uint8_t)at;
                rd[rn++] = (uint8_t)((beats - b) * 4);
                break;
            }
            if (bar && !last && frand() < 0.3f)
                c = imp_cell(e, wild, b == beats - 1);   /* (a little varied) */
            if (c == 7 && b == beats - 1)
                c = 0;
            for (j = 0; j < CELL_N[c] && rn < ANS_N; j++) {
                rh[rn] = (uint8_t)(at + CELL_ON[c][j]);
                rd[rn++] = CELL_DUR[c][j];
            }
            if (c == 7)
                b++;
        }
    }
    return rn;
}

static void imp_build(void)                      /* a phrase of its own, into resp */
{
    int sc[12], m = en_scale(pool, sc), n = 0, d, k, bars, len16, last = 0, back = 0, again;
    const float e = fm_clampf((energy + 1.0f) * 0.5f, 0.0f, 1.0f), wild = fm_clampf((ans_amt - 0.5f) * 2.0f, 0.0f, 1.0f);
    uint8_t rh[ANS_N], rd[ANS_N];
    int rn = 0;
    if (m < 3) {
        resp_n = 0;
        return;
    }
    bars = 1 + (frand() < 0.4f + 0.3f * e);
    len16 = 4 + bars * (int)en_bar_len;          /* (0.8.15: a beat of pickup first) */
    again = imp_rn >= 3 && frand() < 0.5f;       /* the last rhythm again (a motif), new notes on it, or (0.8.13) its
                                                  * notes too, a step or two away (a sequence: what a player does) */
    if (again) {
        for (k = 0; k < imp_rn && imp_rh[k] < len16; k++) {
            rh[rn] = imp_rh[k];
            rd[rn] = (uint8_t)(imp_rh[k] + imp_rd[k] > len16 ? len16 - imp_rh[k] : imp_rd[k]);
            rn++;
        }
    } else {                                     /* (0.8.15) a rhythm a player would play: see imp_rhythm */
        rn = imp_rhythm(rh, rd, bars, e, wild);
    }
    d = chord_near(scale_deg(64 + irand(8), sc, m), sc, m, 0);   /* from about E4, a note of the chord */
    {
        const int seq = again && frand() < 0.5f;
        int d0 = d;
        if (seq)
            d0 = d = chord_near(d + (frand() < 0.5f ? -1 : 1) * (1 + irand(2)), sc, m, 0);
    for (k = 0; k < rn && n < ANS_N; k++) {
        int note, firm = (rh[k] % 4) == 0 || rd[k] >= 4;   /* a beat, or a long note: the chord's */
        if (seq && k < imp_rn) {                 /* (the sequence: the last phrase's shape, moved) */
            d = d0 + imp_dd[k];
            if (firm && !chord_has(scale_note(d, sc, m)))
                d = chord_near(d, sc, m, 0);
        } else if (k) {
            if (back) {                          /* after a leap: a step back */
                d -= back;
                back = 0;
            } else if (frand() < 0.05f + 0.07f * wild) {   /* a leap, a third to a fifth, onto the chord (0.8.13:
                                                  * rarer: lines move by step) */
                int dir = frand() < 0.5f ? -1 : 1;
                d = chord_near(d + dir * (2 + irand(3)), sc, m, dir);
                back = dir;
                firm = 1;
            } else
                d += frand() < 0.55f ? -1 : 1;   /* a step (a little more often down: lines fall) */
        }
        if (firm)
            d = chord_near(d, sc, m, 0);
        note = scale_note(d, sc, m);
        while (note < 58)                        /* (0.8.13: a singer's range, not a keyboard's) */
            note += 12, d += m;
        while (note > 81)
            note -= 12, d -= m;
        if (n < ANS_N)
            imp_dd[n] = (int8_t)(d - d0);
        resp[n].key = (uint8_t)note;
        {                                        /* (0.8.15) loud as its place in the bar: the one strongest, then the
                                                  * beats, the off eighths, the sixteenths softest (ghosts); and swung
                                                  * as the drums are (the off sixteenths late) */
            const int p = (rh[k] + (int)en_bar_len - 4) % (int)en_bar_len;
            const int base = p == 0 ? 100 : (p % 4) == 0 ? (p * 2 == (int)en_bar_len ? 92 : 86) : (p % 2) == 0 ? 74 : 62;
            const float sw = swing * step_len;
            resp[n].vel = (uint8_t)(base + irand(10));
            resp[n].on = (uint32_t)((float)rh[k] * step_len + ((rh[k] & 1u) ? sw : 0.0f));
            resp[n].off = (uint32_t)((float)(rh[k] + rd[k]) * step_len + (((rh[k] + rd[k]) & 1u) ? sw : 0.0f) - step_len * 0.25f);
        }
        resp[n].state = 0;
        resp[n].firm = (uint8_t)firm;
        last = n++;
    }
    }
    if (n) {                                     /* its last note: onto the chord, a little longer */
        resp[last].key = (uint8_t)scale_note(chord_near(scale_deg(resp[last].key, sc, m), sc, m, -1), sc, m);
        resp[last].firm = 1;
        resp[last].off += (uint32_t)(step_len * 2.0f);
    }
    for (k = 0; k < rn; k++)                     /* (its rhythm, for next time) */
        imp_rh[k] = rh[k], imp_rd[k] = rd[k];
    imp_rn = (uint8_t)rn;
    resp_n = n;
}

static void ans_beat(void)                       /* a beat: an answer waiting starts; improvising, a phrase of its own */
{
    if (ans_state == 1) {
        ans_go();
        imp_rest = 2 + irand(3);
        return;
    }
    if (ans_amt <= 0.5f || ans_state || call_held || (call_n && smp - call_last < (uint32_t)(step_len * 8.0f)))
        return;
    if (call_n)                                  /* (a few notes left from the player, unanswered: let go) */
        call_n = 0;
    if (imp_rest > 0)
        imp_rest--;
    if (imp_rest > 0 || bar_pos + 4u != en_bar_len)   /* (0.8.15: phrases begin the beat before a one: its pickup) */
        return;
    imp_build();
    if (resp_n) {
        ans_t0 = smp;
        ans_state = 2;
    }
    {
        const float e = fm_clampf((energy + 1.0f) * 0.5f, 0.0f, 1.0f);   /* the rest after it, in beats */
        imp_rest = (int)(en_bar_len / 4u) * (1 + (frand() < 0.5f - 0.3f * e) + (frand() < 0.25f * (1.0f - e)));   /* (0.8.15) a bar or
                                                  * two of rest (or three, calm), then the next beat before a one */
    }
}

static void ans_tick(uint32_t n)                 /* each chunk: is the call over? the answer's notes, on time */
{
    int i, left = 0;
    smp += n;
    if (ans_amt <= 0.0f) {
        call_n = 0;
        return;
    }
    if (!ans_state && call_n >= 2 && !call_held && smp - call_last > (uint32_t)(step_len * 4.0f)) {
        ans_state = 1;                           /* a beat's rest: the call is over */
        if (!en_playing)
            ans_go();
    }
    if (ans_state != 2)
        return;
    for (i = 0; i < resp_n; i++) {
        if (resp[i].state == 0 && smp - ans_t0 >= resp[i].on) {
            for (left = 0; left < i; left++)     /* (one key once: an earlier one on it let go first) */
                if (resp[left].state == 1 && resp[left].key == resp[i].key) {
                    ans_note(resp[left].key, 0, 0);
                    resp[left].state = 2;
                }
            if (!chord_has(resp[i].key)) {      /* (0.8.3) the chord moved under it: a firm note, or a long one a
                                                  * semitone from the chord's, onto the nearest of the chord's */
                int j, near = 0;
                for (j = 1; j <= 2 && !near; j++)
                    near = chord_has(resp[i].key - j) ? -j : chord_has(resp[i].key + j) ? j : 0;
                if (near && (resp[i].firm || ((near == 1 || near == -1) && resp[i].off - resp[i].on > (uint32_t)(step_len * 3.0f)))) {
                    resp[i].key = (uint8_t)(resp[i].key + near);
                }
            }
            ans_note(resp[i].key, 1, resp[i].vel);
            resp[i].state = 1;
        }
        if (resp[i].state == 1 && smp - ans_t0 >= resp[i].off) {
            ans_note(resp[i].key, 0, 0);
            resp[i].state = 2;
        }
    }
    for (i = 0, left = 0; i < resp_n; i++)
        left += resp[i].state != 2;
    if (!left)
        ans_state = 0;
}

/* (0.7) one set of voices, one sound: the player's lead (lead[], Lead's sound), or a theme's voice (its own sound,
 * never a plucked string: those keep ks[] per player voice). vol: its level; glide_t: its glide (s); bs: its bowed
 * body's resonators; the vibrato's and tremolo's phases, moved once a chunk by render_lead */
static void render_lead_v(uint32_t n, lead_t *vs, int nv, int sd, float vol, float glide_t, float (*bs)[3][2], int cr)
{
    float *const Ol = cr ? c2l : mixl, *const Or = cr ? c2r : mixr, *const Ors = cr ? c2rs : rsend, *const Oes = cr ? c2es : esend;
    int i, kind = LEADS[sd].kind;
    const float g = vol * 0.4f * LEADS[sd].gain * (pres ? LEAD_FIX[sd] : 1.0f), dt = 1.0f + LEADS[sd].detune;
    const int body = kind == LK_BOWED ? LEADS[sd].body : 0, acoustic = kind == LK_PIANO && LEADS[sd].body;   /* (0.10.25)
                                                  * the Piano */
    static float bodl[BLK], bodr[BLK];
    float trem;
    uint32_t j0;
    const float idec = LEADS[sd].idx_t > 0.0f ? fm_expf(-6.9f / (LEADS[sd].idx_t * EN_SR)) : 1.0f,
                adec = LEADS[sd].ring > 0.0f ? fm_expf(-6.9f / (LEADS[sd].ring * EN_SR)) : 1.0f,
                rdec = fm_expf(-6.9f / (LEADS[sd].rel * EN_SR)), arate = 1.0f / (LEADS[sd].atk * EN_SR * 0.25f + 1.0f),
                ratio = LEADS[sd].ratio, held_sound = LEADS[sd].ring <= 0.0f,
                hdec = kind == LK_PIANO ? fm_expf(-6.9f / (LEADS[sd].ring * 4.0f * EN_SR)) : adec;   /* (a Rhodes held:
                                                                                                    * four times as long) */
    const float tdec = fm_expf(-6.9f / (0.05f * EN_SR)), cdec = fm_expf(-6.9f / (0.045f * EN_SR)),
                a2dec = fm_expf(-6.9f / (0.7f * EN_SR));
    float vib;
    vib = LEADS[sd].vib * sine(lead_vib);
    trem = 0.2f * sine(lead_trem);
    if (body)
        for (j0 = 0; j0 < n; j0++)
            bodl[j0] = bodr[j0] = 0.0f;
    for (i = 0; i < nv; i++) {
        lead_t *v = &vs[i];
        float cph = v->cph, cph2 = v->cph2, mph = v->mph, mph2 = v->mph2, amp = v->amp, amp2 = v->amp2, att = v->att,
              idx = v->idx, idx2 = v->idx2, rel = v->rel, inc = v->inc, blp = v->blp, bhp = v->bhp, chiff = v->chiff;
        float vd, pi, fl = 0.0f, ksg = 0.0f;
        uint32_t j;
        if (!v->on)
            continue;
        inc += (v->inc_t - inc) * (glide_t > 0.0f ? fm_minf((float)n / (glide_t * EN_SR), 1.0f) : 1.0f);
        v->vt += (float)n * (1.0f / EN_SR);      /* the vibrato eases in: nothing for 0.25 s, all of it by 0.85 s */
        vd = 1.0f + vib * fm_clampf((v->vt - 0.25f) * 1.67f, 0.0f, 1.0f);
        pi = inc * vd;
        if (kind == LK_FLUTE)
            fl = 0.25f + 0.4f * lead_tone;       /* the flute's warmth: its self-modulation */
        if (kind == LK_STRING) {                 /* the string's length: the note's (gliding, wavering: the slide) */
            v->ksl = fm_clampf(1.0f / pi - 0.5f, 8.0f, (float)(KS_N - 4));
            ksg = fm_expf(-6.9f / (LEADS[sd].ring * EN_SR * (1.0f / v->ksl))) * 0.5f;   /* the loss a pass: it rings
                                                                                         * LEADS.ring s */
        }
        for (j = 0; j < n; j++) {
            float x, xr, m, l = 0.5f, r = 0.5f;
            switch (kind) {
            case LK_FLUTE: {
                float nz, br;
                x = sine(cph + 4.0f + fl * sine(cph)) + 0.12f * sine(2.0f * cph) + 0.05f * sine(3.0f * cph);
                lnoise = lnoise * 1664525u + 1013904223u;
                nz = (float)(int32_t)lnoise * (1.0f / 2147483648.0f);
                blp += (nz - blp) * 0.28f;       /* the breath: noise, band-passed (~1.5 .. 6 kHz) */
                bhp += (blp - bhp) * 0.06f;
                br = (blp - bhp) * LEADS[sd].breath * (1.0f + 6.0f * chiff);
                x = (x * (1.0f - 0.25f * chiff) + br * (0.6f + 0.4f * x)) * 0.7f;   /* the chiff, a breath riding the tone */
                chiff *= cdec;
                break;
            }
            case LK_STRING: {
                float rp = (float)v->ksw - v->ksl, fr, a, b2;
                int r0;
                if (rp < 0.0f)
                    rp += (float)KS_N;
                r0 = (int)rp;
                fr = rp - (float)r0;
                a = (float)ks[ks_base + i][r0 & (KS_N - 1)] * (1.0f / 16384.0f);
                b2 = (float)ks[ks_base + i][(r0 + 1) & (KS_N - 1)] * (1.0f / 16384.0f);
                x = a + (b2 - a) * fr;           /* the string, a period ago (between two samples) */
                v->kslp += (x - v->kslp) * fm_minf(0.6f + 0.35f * lead_tone + LEADS[sd].breath, 0.98f);   /* a gentle
                                                                                         * low-pass in the loop */
                ks[ks_base + i][v->ksw & (KS_N - 1)] = (int16_t)(fm_clampf((v->kslp + x) * ksg, -1.99f, 1.99f) * 16384.0f);
                v->ksw = (v->ksw + 1) & (KS_N - 1);
                bhp += (x - bhp) * 0.004f;       /* (its DC, out: ~28 Hz) */
                x = (x - bhp) * 3.9f;
                break;
            }
            case LK_PIANO:
                m = sine(mph) * (idx * 0.25f + idx * 0.75f * amp2);   /* the body's index falls to a quarter */
                x = sine(cph + m + 4.0f);
                xr = sine(cph2 + m + 4.0f);
                if (!acoustic)
                    l = 0.5f + trem, r = 0.5f - trem;
                {                                /* the tine: a short bright clang, an octave and a half of overtones (the
                                                  * Piano: the hammer's bright edge instead, on the 4th harmonic, softer) */
                    float t = sine(cph + sine(mph2) * idx2 + 4.0f) * amp2 * (acoustic ? 0.2f : 0.35f);
                    x += t;
                    xr += t;
                }
                mph2 += pi * (acoustic ? 4.0f : 14.0f);
                if (mph2 >= 1.0f)
                    mph2 -= (float)(int)mph2;
                idx2 *= tdec;
                amp2 *= a2dec;
                cph2 += pi * dt;
                if (cph2 >= 1.0f)
                    cph2 -= 1.0f;
                x = x * l * 3.6f;
                xr = xr * r * 3.6f;
                break;
            case LK_BOWED:
                m = sine(mph) * idx * (0.45f + 0.55f * att);   /* brighter as the bow presses in */
                x = sine(cph + m + 4.0f) * 1.24f;
                xr = sine(cph2 + m + 4.0f) * 1.24f;
                cph2 += pi * dt;
                if (cph2 >= 1.0f)
                    cph2 -= 1.0f;
                break;
            default:
                m = sine(mph) * idx;
                x = sine(cph + m + 4.0f);
                break;
            }
            if (kind != LK_PIANO && kind != LK_BOWED)
                xr = x;
            if ((kind == LK_PIANO || kind == LK_BOWED) && LEADS[sd].breath > 0.0f) {   /* the hammer's knock, the bow's hiss */
                float nz, h;
                lnoise = lnoise * 1664525u + 1013904223u;
                nz = (float)(int32_t)lnoise * (1.0f / 2147483648.0f);
                blp += (nz - blp) * (kind == LK_PIANO ? 0.12f : 0.3f);
                bhp += (blp - bhp) * 0.04f;
                h = (blp - bhp) * LEADS[sd].breath * (kind == LK_PIANO ? 9.0f * chiff : 1.0f + 2.5f * chiff);
                x += h;
                xr += h;
                chiff *= cdec;
            }
            {
                float k = amp * att * rel * g;
                float ol = x * k, orr = xr * k;
                if (body) {                      /* bowed: into the body first (below) */
                    bodl[j] += ol;
                    bodr[j] += orr;
                } else {
                    Ol[j] += ol;
                    Or[j] += orr;
                    Ors[j] += (ol + orr) * lv_rs;
                    Oes[j] += (ol + orr) * lv_es;
                }
            }
            cph += pi;
            mph += pi * ratio;
            if (cph >= 1.0f)
                cph -= 1.0f;
            if (mph >= 1.0f)
                mph -= 1.0f;
            if (kind != LK_STRING)
                amp *= v->held ? hdec : adec;
            idx *= idec;
            att += (1.0f - att) * arate;
            if (!v->held && (held_sound || kind == LK_PIANO))   /* struck sounds ring on; held ones (and a Rhodes,
                                                                 * its damper) fade once let go */
                rel *= rdec;
        }
        /* (0.10.20) the fades flushed: a held flute's chiff, decaying forever, went denormal, and each sample after
         * cost the processor many times over (the Lead's load) */
        v->cph = cph, v->cph2 = cph2, v->mph = mph, v->mph2 = mph2, v->amp = fm_flush(amp), v->amp2 = fm_flush(amp2);
        v->att = att, v->idx = fm_flush(idx), v->idx2 = fm_flush(idx2), v->rel = rel, v->inc = inc;
        v->blp = fm_flush(blp), v->bhp = fm_flush(bhp), v->chiff = fm_flush(chiff), v->kslp = fm_flush(v->kslp);
        if (kind == LK_STRING) {                 /* the string: done once it has died away */
            int e = ks[ks_base + i][(v->ksw - 1) & (KS_N - 1)], e2 = ks[ks_base + i][(v->ksw - 7) & (KS_N - 1)];
            if (v->vt > 0.2f && (e < 0 ? -e : e) + (e2 < 0 ? -e2 : e2) < 7)
                amp = 0.0f;
        }
        if (amp * rel < 0.0005f) {
            v->on = 0;
            if (v->held) {
                if (!cr)
                    midi(0x84, v->note, 0);
                else if (c2_mn < sizeof c2_moff)
                    c2_moff[c2_mn++] = v->note;
            }
        }
    }
    if (body) {                                  /* the body: three resonators a side, and a little of the string */
        const float (*bp)[3] = BODY[body - 1];
        int c, k;
        for (c = 0; c < 2; c++) {
            float *b = c ? bodr : bodl, *o = c ? Or : Ol;
            for (k = 0; k < 3; k++) {
                const float f = FM_TWO_PI * bp[k][0] * (1.0f / EN_SR), q = 1.0f / bp[k][1], gk = bp[k][2] * q * 2.2f;
                float band = bs[c][k][0], low = bs[c][k][1];
                for (j0 = 0; j0 < n; j0++) {     /* Chamberlin's state variable filter: its band */
                    float hi = b[j0] - low - q * band;
                    band += f * hi;
                    low += f * band;
                    o[j0] += band * gk;
                    Ors[j0] += band * gk * lv_rs;
                    Oes[j0] += band * gk * lv_es;
                }
                bs[c][k][0] = band;
                bs[c][k][1] = low;
            }
            for (j0 = 0; j0 < n; j0++) {
                o[j0] += b[j0] * 0.3f;
                Ors[j0] += b[j0] * 0.3f * lv_rs;
            }
        }
    }
}


/* (0.7) Themes: a story's melodies as one-shots (Fast and Slow's brothers): "@S;B4:1 A4:.5 r:1 ..." a part, its
 * lead sound S (not a plucked string), each note and how many beats it lasts ("r" a rest); parts joined by '|'
 * play together. Fired: from the next bar, each part its own voice (a lead voice of its own sound, beside the
 * player's), legato within a part (a note into the next, a short glide), moved with Root as stings are. */
#define TH_PARTS 2
#define TH_EV 64
static struct { uint8_t note; uint8_t len; uint16_t at; } th_ev[TH_PARTS][TH_EV];   /* (sixteenths) */
static uint8_t th_n[TH_PARTS], th_i[TH_PARTS], th_snd[TH_PARTS], th_on[TH_PARTS], th_wait, th_play;
static uint16_t th_pos, th_off[TH_PARTS], th_end;
static lead_t thv[TH_PARTS];
static float th_body[TH_PARTS][2][3][2];

static void theme_note(int p, int note, int vel)   /* a part's voice: a new note (legato after the last), or off */
{
    lead_t *v = &thv[p];
    int sd = th_snd[p];
    float fv = (float)vel / 127.0f;
    if (note < 0) {
        if (v->on && v->held) {
            v->held = 0;
            midi(0x86 + (uint32_t)p, v->note, 0);
        }
        return;
    }
    note += 12 * LEADS[sd].oct;
    while (note > 100)
        note -= 12;
    while (note < 28)
        note += 12;
    if (v->on && v->held && LEADS[sd].kind != LK_STRING) {   /* legato: the bow (the breath) carries on to the next note */
        midi(0x86 + (uint32_t)p, v->note, 0);
        v->inc_t = mtof((float)note) * (1.0f / EN_SR);
        v->note = (uint8_t)note;
        midi(0x96 + (uint32_t)p, (uint32_t)note, (uint32_t)vel);
        return;
    }
    v->on = 1;
    v->held = 1;
    v->key = (uint8_t)note;
    v->note = (uint8_t)note;
    v->cph = v->mph = v->mph2 = 0.0f;
    v->cph2 = 0.37f;
    v->blp = v->bhp = 0.0f;
    v->chiff = 1.0f;
    v->vt = 0.0f;
    v->inc = v->inc_t = mtof((float)note) * (1.0f / EN_SR);
    v->amp = 0.35f + 0.65f * fv;
    v->amp2 = 0.5f * fv + 0.15f;
    v->att = 0.0f;
    {                                            /* (0.8) the one-shots' Tone, not the lead's */
        const float tn = (float)par[P_OSTONE] * 0.01f;
        v->idx = LEADS[sd].idx * (0.3f + 1.4f * tn) * (0.6f + 0.6f * fv) * (1.0f / FM_TWO_PI);
        v->idx2 = (0.4f + 1.2f * tn) * fv * (1.0f / FM_TWO_PI);
    }
    v->rel = 1.0f;
    if (LEADS[sd].kind == LK_STRING)
        ks_pluck(v, NLEAD + p, v->inc * EN_SR, fv);   /* a theme on a plucked string: its own string, plucked each note */
    midi(0x96 + (uint32_t)p, (uint32_t)note, (uint32_t)vel);
}

static void theme_stop(void)
{
    int p;
    for (p = 0; p < TH_PARTS; p++)
        theme_note(p, -1, 0);
    th_play = th_wait = 0;
}

static void theme_fire(const char *t, int mv)    /* read the theme; it starts on the next bar */
{
    int p = 0;
    theme_stop();
    for (p = 0; p < TH_PARTS; p++)
        th_n[p] = 0;
    p = 0;
    th_end = 0;
    while (t && *t && *t != '#' && p < TH_PARTS) {   /* ('#': the next act's) */
        uint16_t at = 0;
        int n = 0, sd = 2;
        if (*t == '@')
            t++;
        if (*t >= '0' && *t <= '9')
            sd = *t++ - '0';
        if (sd >= EN_NLEAD)
            sd = 2;                              /* (a plucked string too: its own string, ks[NLEAD + p]) */
        th_snd[p] = (uint8_t)sd;
        if (*t == ';')
            t++;
        while (*t && *t != '|' && *t != '#') {
            int pc = -1, o = 0, rest = 0;
            float b = 0.0f, frac = 0.0f, dv = 1.0f;
            while (*t == ' ')
                t++;
            if (!*t || *t == '|' || *t == '#')
                break;
            if (*t == 'r') {
                rest = 1;
                t++;
            } else {
                if ((pc = note_pc(&t)) < 0)
                    break;
                while (*t >= '0' && *t <= '9')
                    o = o * 10 + (*t++ - '0');
            }
            if (*t == ':') {                     /* its beats: 1, 2.5, .5 */
                t++;
                while (*t >= '0' && *t <= '9')
                    b = b * 10.0f + (float)(*t++ - '0');
                if (*t == '.') {
                    t++;
                    while (*t >= '0' && *t <= '9') {
                        dv *= 0.1f;
                        frac += (float)(*t++ - '0') * dv;
                    }
                }
                b += frac;
            } else
                b = 1.0f;
            {
                int len = (int)(b * 4.0f + 0.5f);   /* (in sixteenths) */
                if (len < 1)
                    len = 1;
                if (!rest && n < TH_EV) {
                    int note = 12 * (o + 1) + pc + mv;
                    th_ev[p][n].note = (uint8_t)(note < 24 ? 24 : note > 108 ? 108 : note);
                    th_ev[p][n].len = (uint8_t)(len > 255 ? 255 : len);
                    th_ev[p][n].at = at;
                    n++;
                }
                at = (uint16_t)(at + len);
            }
            while (*t && *t != ' ' && *t != '|' && *t != '#')
                t++;
        }
        th_n[p] = (uint8_t)n;
        if (at > th_end)
            th_end = at;
        if (*t == '|')
            t++;
        p++;
    }
    for (p = 0; p < TH_PARTS; p++)
        th_i[p] = th_on[p] = 0;
    th_wait = th_end > 0;                        /* (0.8.1: the loop no longer restarted for it: it waits, or joins) */
}
static int theme_busy(void) { return th_wait || th_play; }
int en_theme_busy(void) { return th_play ? 2 : th_wait ? 1 : 0; }   /* (0.8.1: 1 waiting, 2 playing) */   /* (0.8: the One-shots page lights the one playing) */

static void theme_bar(void)                      /* every sixteenth: the theme's notes on time */
{
    int p;
    if (th_wait && (th_join || (loop16 >= 0 ? loop16 == 0 : bar_pos == 0))) {
        th_wait = 0;                             /* (the loop's start; or now, where the loop is: its notes from there) */
        th_play = 1;
        th_pos = 0;
        if (th_join && loop16 > 0 && th_end) {
            th_pos = (uint16_t)(loop16 % th_end);
            for (p = 0; p < TH_PARTS; p++)
                while (th_i[p] < th_n[p] && th_ev[p][th_i[p]].at < th_pos)
                    th_i[p]++;
        }
        th_join = 0;
    }
    if (!th_play)
        return;
    for (p = 0; p < TH_PARTS; p++) {
        if (th_on[p] && th_pos >= th_off[p]) {   /* a note's end: off, unless the next starts now (legato) */
            th_on[p] = 0;
            if (!(th_i[p] < th_n[p] && th_ev[p][th_i[p]].at == th_pos))
                theme_note(p, -1, 0);
        }
        if (th_i[p] < th_n[p] && th_ev[p][th_i[p]].at == th_pos) {
            theme_note(p, th_ev[p][th_i[p]].note, 100);
            th_off[p] = (uint16_t)(th_pos + th_ev[p][th_i[p]].len);
            th_on[p] = 1;
            th_i[p]++;
        }
    }
    if (++th_pos > th_end)
        theme_stop();
}

static void theme_render(uint32_t n, int cr)
{
    int p;
    const float tone = lead_tone;
    lead_tone = (float)par[P_OSTONE] * 0.01f;    /* (0.8) the one-shots' own: Level, Space (reverb), Echo, Tone */
    lv_rs = (float)par[P_OSSPACE] * 0.0075f;
    lv_es = (float)par[P_OSECHO] * 0.01f;
    for (p = 0; p < TH_PARTS; p++)
        if (thv[p].on && (ks_base = NLEAD + p, 1))
            render_lead_v(n, &thv[p], 1, th_snd[p], (float)par[P_OSLEVEL] * 0.0119f, 0.035f, th_body[p], cr);
    ks_base = 0;
    lead_tone = tone;
    lv_rs = 0.3f;
    lv_es = 0.33f;
}

static void render_lead(uint32_t n, int cr)
{
    lead_vib += (float)n * (5.2f / EN_SR);       /* one slow vibrato for the chunk */
    if (lead_vib >= 1.0f)
        lead_vib -= 1.0f;
    lead_trem += (float)n * (4.6f / EN_SR);      /* the Rhodes' tremolo, side to side */
    if (lead_trem >= 1.0f)
        lead_trem -= 1.0f;
    render_lead_v(n, lead, NLEAD, par[P_LSOUND], lead_vol, lead_glide_t, body_s, cr);
    theme_render(n, cr);
}

/* ------------------------------------------------------------- punch-in --- */
/* The whole sound, before MASTER. A ring of the last moment (mono, 22 kHz, 0.74 s) for Reverse and Stutter: it stops
 * recording while either plays, so what they play stays put. Filter: a resonant low-pass (Zavalishin's TPT SVF) swept
 * from wide open down to its cutoff. Phaser: four all-passes a side, swept by a slow LFO */
#define RB_N 16384
static int16_t rb[RB_N] EN_POOL;
static int rb_w;
static float rb_acc, ts_pos, ts_r, ts_at, ts_k0, fxw[EN_NFX];   /* (0.8.16) Tape Stop: the playhead in the ring, its
                                                  * speed (1: as recorded), where it stopped, Scratch's knob then */
volatile uint8_t en_fx_on;
volatile float en_fade = 1.0f;
volatile uint8_t en_scratch_on;

/* (0.10.12) Groove saved and loaded: the punch-ins' ring lent out as scratch (32 KB; while it's out the ring stops
 * recording, and given back silent). The lanes as bytes: each lane's notes, length, Length set, and in or out; then
 * every note (its tick, length, pitch, velocity: 6 bytes; undone passes left behind) */
uint8_t *en_scratch(uint32_t *n)
{
    en_scratch_on = 1;
    *n = sizeof rb;
    return (uint8_t *)rb;
}
void en_scratch_done(void)
{
    uint32_t i;
    for (i = 0; i < RB_N; i++)
        rb[i] = 0;
    en_scratch_on = 0;
}
static void pk16(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v, b[1] = (uint8_t)(v >> 8); }
static uint32_t up16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }
int en_g_export(uint8_t *b, int max)
{
    int l, k = EN_GL * 10, i;
    g_hold = 1;
    for (l = 0; l < EN_GL; l++) {
        const glane_t *L = &gl[l];
        const en_gev_t *e = &gev[GOFF[l]];
        int n = 0;
        const int keep = L->state == EN_GS_PLAY || L->state == EN_GS_DUB;   /* (a lane recording or armed: not yet) */
        for (i = 0; keep && i < L->n; i++) {
            if (e[i].hid == 1 || k + 6 > max)
                continue;
            pk16(b + k, e[i].t);
            pk16(b + k + 2, e[i].dur == GDUR_HELD ? 24u : e[i].dur);
            b[k + 4] = e[i].note, b[k + 5] = e[i].vel;
            k += 6, n++;
        }
        pk16(b + l * 10, (uint32_t)n);
        pk16(b + l * 10 + 2, keep ? L->base : 0u);
        pk16(b + l * 10 + 4, keep ? L->len : 0u);
        pk16(b + l * 10 + 6, L->want);
        b[l * 10 + 8] = (uint8_t)(n ? EN_GS_PLAY : EN_GS_EMPTY);
        b[l * 10 + 9] = (uint8_t)(L->mute ^ L->pend);   /* (out on the bar, or going out: saved out) */
    }
    g_hold = 0;
    return k;
}
int en_g_import(const uint8_t *b, int len)       /* (stopped first: it plays from the top) */
{
    int l, k = EN_GL * 10, i;
    if (len < k)
        return -1;
    g_hold = 1;
    for (l = 0; l < EN_GL; l++) {
        glane_t *L = &gl[l];
        en_gev_t *e = &gev[GOFF[l]];
        int n = (int)up16(b + l * 10);
        if (n > GCAP[l] || k + 6 * n > len)
            n = 0;
        for (i = 0; i < n; i++, k += 6) {
            e[i].t = (uint16_t)up16(b + k);
            e[i].dur = (uint16_t)up16(b + k + 2);
            e[i].note = b[k + 4], e[i].vel = b[k + 5];
            e[i].pass = 1, e[i].hid = 0;
        }
        L->n = (uint16_t)n;
        L->base = (uint16_t)up16(b + l * 10 + 2);
        L->len = (uint16_t)up16(b + l * 10 + 4);
        L->want = (uint16_t)up16(b + l * 10 + 6);
        L->state = (uint8_t)(n && L->base && L->len ? EN_GS_PLAY : EN_GS_EMPTY);
        if (L->state == EN_GS_EMPTY)
            L->n = L->base = L->len = 0;
        L->mute = L->pend = (uint8_t)(b[l * 10 + 9] & 1u);
        L->pass = 1;
        L->free = 0;
        L->origin = 0;
        L->s0 = 0;
        g_pub(l);
    }
    g_hold = 0;
    return 0;
}

static float rb_read(float p)                    /* the ring at p (22 kHz samples, any value), between two samples */
{
    int i;
    float f;
    while (p < 0.0f)
        p += (float)RB_N;
    i = (int)p;
    f = p - (float)i;
    i %= RB_N;
    return ((float)rb[i] + ((float)rb[(i + 1) % RB_N] - (float)rb[i]) * f) * (1.0f / 32768.0f);
}

/* (0.8.14) the grid for the punch-ins: a sixteenth just begun (the clock's, playing; their own at the tempo, stopped) */
static uint32_t gr_last;
static float gr_ph;
static int fx_grid(uint32_t n)
{
    int b = 0;
    if (en_playing && !en_ext) {
        b = sixteenth != gr_last;
        gr_last = sixteenth;
        if (b)
            gr_ph = 0.0f;
    } else if (gr_ph >= step_len) {
        gr_ph -= step_len;
        b = 1;
    }
    gr_ph += (float)n;
    return b;
}

static inline float fx_mod(float a, float m) { return a - m * fm_floorf(a / m); }

static uint32_t fx_hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

/* (0.8.14) the one-knob tone of Throw and Cloud: below the middle a low-pass closing, above it a high-pass opening */
static float tn_g, tn_k, tn_h;
static int tn_ty;                                /* 0 open, 1 low-pass, 2 high-pass */
static void tone_set(void)
{
    const float v = (float)par[P_FLCUT] - 50.0f;
    float fc, t;
    if (v > -3.0f && v < 3.0f) {
        tn_ty = 0;
        return;
    }
    tn_ty = v < 0.0f ? 1 : 2;
    fc = v < 0.0f ? 18000.0f * fm_exp2f(v * 0.14f) : 25.0f * fm_exp2f(v * 0.17f);
    t = FM_PI * fc / EN_SR;
    tn_g = t * (1.0f + t * t * 0.3333f + t * t * t * t * 0.1333f);
    tn_k = 1.2f;                                 /* a little resonance at the corner */
    tn_h = 1.0f / (1.0f + tn_g * (tn_g + tn_k));
}
static float tone_run(float *s, float in)
{
    float hp, bp, lp;
    if (!tn_ty)
        return in;
    hp = (in - (tn_k + tn_g) * s[0] - s[1]) * tn_h;
    bp = tn_g * hp + s[0];
    s[0] = fm_flush(tn_g * hp + bp);
    lp = tn_g * bp + s[1];
    s[1] = fm_flush(tn_g * bp + lp);
    return tn_ty == 1 ? lp : hp;
}

static float thr_t, thr;                         /* Throw: its progress (0..1), the share thrown now */
static int gl_arm, gl_on, gl_shuf;               /* Glitch / Shuffle: waiting for the sixteenth; cutting; (0.10.14) Shuffle */
static float ts_w, dj_t, dj_g = 3.0f, dj_k = 2.0f, dj_s[4];   /* (0.10.14) the tape's weight; the DJ filter's sweep, its
                                                  * coefficients, its state */
static uint8_t ts_play;                          /* (0.10.14) PLAY's tape: 1 winding down to stop, 2 winding up */
volatile uint8_t en_winding_down;                /* (for the screen: PLAY again starts it back up) */
static void tape_play(int start)
{
    if (start < 0) {                             /* (at once: let go) */
        ts = 0, ts_play = 0, ts_r = 1.0f;
        return;
    }
    if (start) {
        if (!en_playing)
            play_start(1);
        if (ts) {                                /* from stopped (or still slowing): spin up, from the music as it is now */
            if (ts == 2)
                ts_pos = (float)rb_w - 2.0f, ts_r = 0.0f;
            ts = 3;
            ts_play = 2;
        }
    } else if (en_playing && ts_play != 1) {
        if (!ts) {
            ts_pos = (float)rb_w;
            ts_r = 1.0f;
        }
        ts = 1;
        ts_play = 1;
    }
}
static void gl_seg(int resync);

static void fx_chunk(uint32_t n)                 /* once a chunk: the fades, the grid, the holds, Throw's rise */
{
    int i, b = fx_grid(n);
    const float k = fm_minf((float)n / (0.03f * EN_SR), 1.0f), beat = 4.0f * step_len;
    uint32_t want = fx_mask;
    uint8_t on = 0;
    /* (0.10.14) Tape Stop: PLAY's now, not a punch-in. Stopping, the whole sound slows to a stop, pitch falling (0.7 s),
     * then the music stops (held silent: the ring held); starting, it plays from the top as the tape spins up (0.35 s) */
    if (ts == 1) {
        ts_r -= (float)n / (0.7f * EN_SR);
        if (ts_r <= 0.0f) {
            ts_r = 0.0f;
            ts = 2;
            ts_at = ts_pos;
            ts_k0 = 50.0f;                       /* (0.10.15: no Scratch: Tape Stop is PLAY's) */
            if (ts_play == 1 && en_playing)
                play_stop();
        }
    } else if (ts == 3) {
        ts_r += (float)n / (0.35f * EN_SR);
        if (ts_r >= 1.0f) {
            ts_r = 1.0f;
            ts = 0;
            ts_play = 0;
        }
    }
    ts_w += ((ts ? 1.0f : 0.0f) - ts_w) * k;
    en_winding_down = (uint8_t)(ts_play == 1 && en_playing);
    /* (0.10.14) Filter (ENV), a DJ's: held, the whole sound swept down through a low-pass over Time (a quarter second
     * .. 4 s), as deep as Depth, ringing by Res; let go, back open in a third of a second */
    if (want & 1u)
        dj_t = fm_minf(dj_t + (float)n / ((0.12f * fm_exp2f((float)par[P_HVWIDTH] * 0.05f)) * EN_SR), 1.0f);
    else
        dj_t = fm_maxf(dj_t - (float)n / (0.25f * EN_SR), 0.0f);
    {   /* (0.10.15: deeper, quicker, ringing: Time 0.12 .. 3.8 s (35: half a second), down as far as 60 Hz, Res to a
         * whistle as it closes) */
        const float s2 = dj_t * dj_t * (3.0f - 2.0f * dj_t), oct = 1.5f + 7.0f * (float)par[P_RVMIX] * 0.01f;
        const float fc = fm_clampf(17000.0f * fm_exp2f(-oct * s2), 60.0f, 17000.0f), x = FM_PI * fc / EN_SR;
        dj_g = fm_sinf(x) / fm_cosf(x);
        dj_k = 2.0f * fm_exp2f(-3.6f * (float)par[P_HVSHIM] * 0.01f * (0.25f + 0.75f * s2));
    }
    if (dj_t > 0.0f)
        want |= 1u;
    else
        want &= ~1u;
    for (i = 0; i < 4; i++)
        dj_s[i] = fm_flush(dj_s[i]);
    /* Throw (ARP, Type 0): the sound into the reverb and echo, rising over Time on an S curve; let go, back in a beat.
     * Cloud (Type 1): its own fade, and the ring held */
    {
        const int cl = par[P_FLTYPE] != 0;
        const float rise = beat * 4.0f * 0.25f * fm_exp2f((float)par[P_FLSWEEP] * 0.04f);   /* a beat .. 4 bars */
        if ((want & 4u) && !cl)
            thr_t = fm_minf(thr_t + (float)n / rise, 1.0f);
        else
            thr_t = fm_maxf(thr_t - (float)n / beat, 0.0f);
        thr = thr_t * thr_t * (3.0f - 2.0f * thr_t) * (float)par[P_FLRES] * 0.01f;
        if (!cl)
            want &= ~4u;
        if ((fx_mask & 4u) && cl && !fz) {
            fz = 1;
            fz_at = (float)rb_w;
        } else if (!((fx_mask & 4u) && cl) && fxw[FX_FILTER] < 0.01f) {
            fz = 0;
        }
    }
    /* Glitch (SEQ) and Shuffle (LFO, 0.10.14: its own): from the next sixteenth (the one engine: Glitch wins both held) */
    gl_shuf = (want & 2u) && !(want & 8u);
    if (want & 10u) {
        if (!gl_arm && !gl_on)
            gl_arm = 1;
        if (gl_arm && (b || !en_playing)) {
            gl_arm = 0;
            gl_on = 1;
            gl_seg(1);
        } else if (gl_on && b) {
            gl_seg(1);
        }
    } else {
        gl_arm = 0;
        if (fxw[FX_SCATTER] < 0.01f)
            gl_on = 0;
    }
    if (!gl_on)
        want &= ~10u;
    else if (want & 2u)
        want = (want & ~2u) | 8u;                /* (Shuffle: the engine's weight on bit 8) */
    for (i = 0; i < EN_NFX; i++) {
        fxw[i] += ((want >> i & 1u ? 1.0f : 0.0f) - fxw[i]) * k;
        if (fxw[i] > 0.01f)
            on |= (uint8_t)(1u << i);
    }
    if (thr > 0.01f)
        on |= 4u;
    if (gl_shuf && (on & 8u))                    /* (Shuffle on the engine's bit 8: shown as LFO's) */
        on = (uint8_t)((on & ~8u) | 2u);
    en_fx_on = on;
    tone_set();
    rb_held = ts == 2 || fz || en_scratch_on;    /* (stopped, or Cloud: the ring held; else recording; 0.10.12: lent out
                                                  * as scratch while a groove saves or loads) */
}

/* Glitch / Shuffle's slices: each one (Size: a 1/32, 1/16 or 1/8) heard as it is, or cut, by a hash of its place in two
 * bars and Vary: the same each time round, so it grooves. Amount: how many. Glitch: a roll of its start (some an
 * octave up), backwards, gated, crushed, or skipping like a CD; Shuffle: one of the last few slices instead, now and
 * then at half speed or backwards */
static int gl_act, gl_sub;
static float gl_t, gl_len, gl_at, gl_src, gl_rate, gl_roll;
static void gl_seg(int resync)
{
    const int szp = gl_shuf ? par[P_STLEN] : par[P_SCPITCH], sz = szp < 0 ? 0 : szp > 2 ? 2 : szp;   /* (0.10.15: Shuffle's
                                                  * own Size, Amount, Vary) */
    uint32_t pos, h;
    if (resync) {
        if (sz == 2 && (sixteenth & 1u) && en_playing)
            return;                              /* (an eighth: on the even sixteenths) */
        gl_sub = 0;
    } else {
        gl_sub++;
    }
    gl_len = step_len * (sz == 0 ? 0.5f : sz == 1 ? 1.0f : 2.0f);
    gl_t = 0.0f;
    gl_at = (float)rb_w;
    pos = (sz == 2 ? (sixteenth >> 1) : sixteenth * 2u + (uint32_t)gl_sub) % 64u;
    h = fx_hash(pos * 2654435761u + (uint32_t)par[gl_shuf ? P_STRATE : P_SCSPREAD] * 977u + (uint32_t)gl_shuf * 31u);
    gl_act = (float)(h & 1023u) < (float)par[gl_shuf ? P_STMIX : P_SCMIX] * 10.23f ? 1 + (int)(h >> 10) % 6 : 0;
    gl_rate = 0.5f;
    gl_src = gl_at;
    if (gl_act && gl_shuf) {                     /* Shuffle: a slice from 1..4 back (as the ring allows) */
        int back = 1 + (int)(h >> 14) % 4;
        while (back > 1 && (float)back * gl_len * 0.5f > (float)(RB_N - 600))
            back--;
        const uint32_t h2 = fx_hash(h ^ 0x5bd1e995u);
        gl_src = gl_at - (float)back * gl_len * 0.5f;
        gl_rate = 0.5f;                          /* (0.10.15) Reverse: how often a slice plays backwards or at half speed */
        if ((float)(h2 & 1023u) < (float)par[P_STPITCH] * 10.23f)
            gl_rate = (h2 >> 10 & 1u) ? -0.5f : 0.25f;
        if (gl_rate < 0.0f)
            gl_src = gl_at - 1.0f;
    } else if (gl_act) {
        const uint32_t h2 = fx_hash(h ^ 0x27d4eb2fu);
        gl_roll = gl_len * 0.5f * ((h >> 14 & 1u) ? 0.125f : 0.25f);
        if (gl_act == 6)
            gl_rate = 1.0f;                      /* an octave up */
        if ((float)(h2 & 1023u) < (float)par[P_SCSIZE] * 10.23f) {   /* (0.10.15) Pitch: how often, how far, a slice
                                                  * jumps: an octave up, a fifth up, a fourth down, an octave down */
            static const float PM[4] = {2.0f, 1.5f, 0.75f, 0.5f};
            gl_rate = 0.5f * PM[h2 >> 10 & 3u];
        }
    }
}

static float gl_sample(float *x, float *y)       /* one frame through Glitch / Shuffle: 1 if it took the frame */
{
    float e, v, p;
    if (gl_t >= gl_len)
        gl_seg(0);
    e = fm_minf(fm_minf(gl_t, gl_len - gl_t) * (1.0f / 64.0f), 1.0f);   /* (2.9 ms edges) */
    v = 0.0f;
    if (!gl_act) {
        gl_t += 1.0f;
        return 0.0f;
    }
    if (gl_shuf) {                               /* Shuffle */
        p = gl_src + gl_rate * gl_t;
        v = rb_read(p);
    } else {
        switch (gl_act) {
        case 1:
        case 6:                                  /* a roll (an octave up) */
            p = gl_at - gl_roll + fx_mod(gl_rate * gl_t, gl_roll);
            v = rb_read(p);
            e = fm_minf(e, fm_minf(fx_mod(gl_rate * gl_t, gl_roll), gl_roll - fx_mod(gl_rate * gl_t, gl_roll)) * (1.0f / 24.0f));
            break;
        case 2:                                  /* backwards (0.10.15: at its Pitch) */
            v = rb_read(gl_at - 1.0f - gl_rate * gl_t);
            break;
        case 3: {                                /* gated at a quarter of the slice */
            float q = fx_mod(gl_t, gl_len * 0.25f);
            float g = fm_minf(fm_minf(q, gl_len * 0.125f - q) * (1.0f / 32.0f), 1.0f);
            g = q < gl_len * 0.125f ? fm_maxf(g, 0.0f) : 0.0f;
            *x *= 1.0f - e + e * g;
            *y *= 1.0f - e + e * g;
            gl_t += 1.0f;
            return 0.0f;
        }
        case 4: {                                /* crushed: 6 bits, held 4 */
            static float hx, hy;
            static int hc;
            if (!(hc++ & 3)) {
                hx = (float)(int)(*x * 32.0f) * (1.0f / 32.0f);
                hy = (float)(int)(*y * 32.0f) * (1.0f / 32.0f);
            }
            *x += (hx - *x) * e;
            *y += (hy - *y) * e;
            gl_t += 1.0f;
            return 0.0f;
        }
        default: {                               /* skipping: tiny pieces from anywhere in the slice, each twice */
            float fr = step_len * 0.0625f, q = fx_mod(gl_t, fr);
            uint32_t idx = (uint32_t)(gl_t / (fr * 2.0f));
            float at = gl_at - 0.5f * gl_len + 0.5f * (float)(fx_hash(idx * 7919u + (uint32_t)gl_at) % (uint32_t)(gl_len > 2.0f ? gl_len : 2.0f)) * 0.5f;
            v = rb_read(at + 0.5f * q);
            e = fm_minf(e, fm_minf(q, fr - q) * (1.0f / 16.0f));
            break;
        }
        }
    }
    gl_t += 1.0f;
    *x += (v - *x) * e;
    *y += (v - *y) * e;
    return 1.0f;
}

/* Cloud (ARP, Type 1): the moment just gone, held, as slow grains: four at a time, overlapping, each Time long (40 ..
 * 300 ms), drifting through the last half second and back, a few an octave up, each its own place left to right */
static float cl_pos[4], cl_left[4], cl_len[4], cl_pan[4], cl_step[4], cl_scan, cl_s[2][2];
static uint32_t cl_seed = 0x2545F491u;
static float cl_rand(void)                       /* (its own: the music's dice untouched) */
{
    cl_seed = cl_seed * 1664525u + 1013904223u;
    return (float)(cl_seed >> 8) * (1.0f / 16777216.0f);
}
static void cloud(float *x, float *y)
{
    const float w = fxw[FX_FILTER] * (float)par[P_FLRES] * 0.01f, L = (0.04f + 0.0026f * (float)par[P_FLSWEEP]) * EN_SR,
                span = fm_minf(0.5f * 22050.0f, (float)(RB_N - 2048));
    float l = 0.0f, r = 0.0f;
    int g;
    cl_scan += 1.0f / (EN_SR * 6.0f);            /* across and back in 12 s */
    if (cl_scan >= 2.0f)
        cl_scan -= 2.0f;
    for (g = 0; g < 4; g++) {
        float t, e, v;
        if (cl_left[g] <= 0.0f) {
            float sc = cl_scan < 1.0f ? cl_scan : 2.0f - cl_scan;
            cl_len[g] = L * (0.8f + 0.4f * cl_rand());
            cl_left[g] = cl_len[g] + (g ? 0.0f : 0.0f);
            cl_step[g] = cl_rand() < 0.2f ? 1.0f : 0.5f;
            cl_pos[g] = fz_at - 300.0f - span * (0.05f + 0.85f * sc) + (cl_rand() - 0.5f) * span * 0.2f;
            if (cl_pos[g] + cl_len[g] * cl_step[g] > fz_at - 4.0f)
                cl_pos[g] = fz_at - 4.0f - cl_len[g] * cl_step[g];
            cl_pan[g] = 0.15f + 0.7f * cl_rand();
            if (cl_scan < 0.002f && g)           /* (staggered to start) */
                cl_left[g] = cl_len[g] * (1.0f - 0.25f * (float)g);
        }
        t = 1.0f - cl_left[g] / cl_len[g];
        e = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * fm_clampf(t, 0.0f, 1.0f));
        v = rb_read(cl_pos[g]) * e;
        l += v * (1.0f - cl_pan[g]);
        r += v * cl_pan[g];
        cl_pos[g] += cl_step[g];
        cl_left[g] -= 1.0f;
    }
    l = tone_run(cl_s[0], l * 0.6f);
    r = tone_run(cl_s[1], r * 0.6f);
    *x = *x * (1.0f - 0.85f * w) + l * w;
    *y = *y * (1.0f - 0.85f * w) + r * w;
}

static int rb_odd;
static float hv_last;                            /* (0.8) Harmony's last voices: Shimmer feeds them back into the ring */
static void fx_sample(float *l, float *r)        /* one frame of the whole sound through the punch-ins */
{
    float x = *l, y = *r;
    if (!rb_held) {                    /* the ring: mono, every other frame (a pair's average) */
        rb_acc += 0.5f * (x + y) + hv_last * ((float)par[P_HVSHIM] * 0.0065f + (par[P_RVLEN] == 0 ? 0.3f : 0.0f));   /* (0.8.16:
                                                  * Shimmer, the voices fed back, rising: glassy) */
        if (rb_odd ^= 1) {
        } else {
            float v = fm_clampf(rb_acc * 0.5f, -1.0f, 1.0f);
            rb[rb_w] = (int16_t)(v * 32767.0f);
            rb_w = rb_w + 1 >= RB_N ? 0 : rb_w + 1;
            rb_acc = 0.0f;
        }
    }
    hv_last = 0.0f;                              /* (0.10.14: Harmony gone) */
    if (fxw[FX_REVERSE] > 0.0005f) {             /* (0.10.14) the DJ filter: a resonant low-pass (state variable,
                                                  * trapezoidal: steady to the top), its corner glided across the chunk */
        const float w = fxw[FX_REVERSE];
        const float g = dj_g;                    /* (set each chunk: a chunk is short) */
        float a1, a2, a3, v1, v2, v3;
        int c;
        float in[2];
        in[0] = x, in[1] = y;
        for (c = 0; c < 2; c++) {
            float *z = &dj_s[2 * c];
            a1 = 1.0f / (1.0f + g * (g + dj_k));
            a2 = g * a1;
            a3 = g * a2;
            v3 = in[c] - z[1];
            v1 = a1 * z[0] + a2 * v3;
            v2 = z[1] + a2 * z[0] + a3 * v3;
            z[0] = 2.0f * v1 - z[0];
            z[1] = 2.0f * v2 - z[1];
            in[c] += (v2 * (0.55f + 0.225f * dj_k) - in[c]) * w;   /* (the ring's peak evened) */
        }
        x = in[0], y = in[1];
    }
    if (ts_w > 0.0005f) {                        /* (0.8.16) Tape Stop (0.10.14: PLAY's) */
        const float w = ts_w;
        float wet, amp, v;
        if (ts == 2) {                           /* stopped: Scratch, a hand on the record */
            static float sv;
            float lag0 = (float)rb_w - ts_at, off;
            if (lag0 < 0.0f)
                lag0 += (float)RB_N;
            off = fm_clampf((50.0f - ts_k0) * 400.0f, -((float)RB_N - 300.0f - lag0), lag0 - 4.0f);   /* (a
                                                  * click ~ 18 ms of sound; never past the writing, nor round to it) */
            float dd = ts_at + off - ts_pos;
            if (dd > (float)(RB_N / 2))
                dd -= (float)RB_N;
            else if (dd < -(float)(RB_N / 2))
                dd += (float)RB_N;
            v = fm_clampf(dd * 0.0015f, -1.5f, 1.5f);
            sv += (v - sv) * 0.01f;
            ts_pos += sv;
            amp = fm_minf(fm_fabsf(sv) * 3.0f, 1.0f);
        } else {
            ts_pos += 0.5f * ts_r;
            amp = fm_minf(ts_r * 4.0f, 1.0f);
        }
        if (ts_pos >= (float)RB_N)
            ts_pos -= (float)RB_N;
        else if (ts_pos < 0.0f)
            ts_pos += (float)RB_N;
        {
            float lag = (float)rb_w - ts_pos;
            if (lag < 0.0f)
                lag += (float)RB_N;
            if (lag < 2.0f || lag > (float)RB_N - 64.0f)
                ts_pos = (float)rb_w - 2.0f;     /* (never ahead of the writing, nor lapped by it) */
        }
        wet = rb_read(ts_pos) * amp * amp;
        x = x * (1.0f - w) + wet * w;
        y = y * (1.0f - w) + wet * w;
    }
    if (fxw[FX_FILTER] > 0.0005f && fz)          /* Cloud */
        cloud(&x, &y);
    if (fxw[FX_SCATTER] > 0.0005f && gl_on) {    /* Glitch / Shuffle */
        float gx = x, gy = y, w = fxw[FX_SCATTER];
        gl_sample(&gx, &gy);
        x += (gx - x) * w;
        y += (gy - y) * w;
    }
    *l = x;
    *r = y;
}

/* Surf: an ocean's rush, waves of noise (each side its own) through two low-passes that open as a wave rises; a wave
 * every 9 s or so, the right side a little behind the left */
static float surf_lp[2][2], surf_ph, surf_lvl;
/* a fly, flying past (Fly's Buzz sting): a buzzing tone (FM, near a saw) about a note, its wings fluttering it,
 * wandering, a little higher coming than going; swelling and fading over 2.6 s, from the left to the right */
static float buzz_t = -1.0f, buzz_f, buzz_ph, buzz_mph;
static void buzz_start(int note)
{
    buzz_t = 0.0f;
    buzz_f = mtof((float)note);
}
static void render_buzz(uint32_t n)
{
    const float T = 2.6f;
    uint32_t j;
    float t, env, f, pan, w;
    if (buzz_t < 0.0f)
        return;
    t = buzz_t / T;
    env = fm_sinf(FM_TWO_PI * 0.5f * fm_clampf(t, 0.0f, 1.0f));
    env *= env * 0.22f;
    w = 0.03f * fm_sinf(FM_TWO_PI * 1.3f * buzz_t) + 0.02f * fm_sinf(FM_TWO_PI * 0.7f * buzz_t + 1.0f);   /* wandering */
    pan = fm_clampf(t, 0.0f, 1.0f);
    for (j = 0; j < n; j++) {
        float fl = 1.0f + 0.035f * sine(buzz_t * 23.0f + (float)j * (23.0f / EN_SR));   /* the wings */
        float x;
        f = buzz_f * (1.0f + w + 0.05f * fm_cosf(FM_PI * t)) * fl;
        buzz_mph += f * (1.0f / EN_SR);
        if (buzz_mph >= 1.0f)
            buzz_mph -= 1.0f;
        buzz_ph += f * (1.0f / EN_SR);
        if (buzz_ph >= 1.0f)
            buzz_ph -= 1.0f;
        x = sine(buzz_ph + 4.0f + 0.45f * sine(buzz_mph)) * env;   /* (index ~2.8 rad: buzzy) */
        mixl[j] += x * (1.0f - pan);
        mixr[j] += x * pan;
        rsend[j] += x * 0.2f;
    }
    buzz_t += (float)n * (1.0f / EN_SR);
    if (buzz_t > T)
        buzz_t = -1.0f;
}

static void render_surf(uint32_t n)
{
    uint32_t j;
    int c;
    const float want = en_playing ? (float)par[P_SURF] * 0.01f : 0.0f;   /* (0.8.8: and it rests with the music) */
    surf_lvl += (want - surf_lvl) * fm_minf((float)n / ((en_playing ? 3.0f : 0.8f) * EN_SR), 1.0f);   /* (in and out over
                                                  * seconds; out quicker at a pause) */
    if (surf_lvl < 0.0005f)
        return;
    surf_ph += (float)n * (1.0f / (9.3f * EN_SR));
    if (surf_ph >= 1.0f)
        surf_ph -= 1.0f;
    for (c = 0; c < 2; c++) {
        float sp = surf_ph + (c ? 0.91f : 0.0f), w, a, k, l1 = surf_lp[c][0], l2 = surf_lp[c][1];
        if (sp >= 1.0f)                          /* (the right a little behind: sine() takes 0 .. 1) */
            sp -= 1.0f;
        w = 0.5f + 0.5f * sine(sp);
        float *o = c ? mixr : mixl;
        w = w * w;                               /* a wave: rising slowly, falling back */
        k = 0.012f + 0.09f * w;                  /* (~90 Hz .. 750 Hz) */
        a = surf_lvl * (0.15f + 0.85f * w) * 0.9f;
        for (j = 0; j < n; j++) {
            float nz;
            noise = noise * 1664525u + 1013904223u;
            nz = (float)(int32_t)noise * (1.0f / 2147483648.0f);
            l1 += (nz - l1) * k;
            l2 += (l1 - l2) * k;
            o[j] += l2 * a;
            rsend[j] += l2 * a * 0.25f;
        }
        surf_lp[c][0] = l1;
        surf_lp[c][1] = l2;
    }
}

/* (0.10.31) Nature: Rain, Night, Thunder (Surf's company, the player's, not an act's: en_nature). Synthesised, as
 * Surf is; each rests with the music, in and out over seconds. */
static volatile uint8_t nat_want[3];             /* 0..100: Rain, Night, Thunder */
static float nat_lvl[3];
static uint32_t nat_rng = 0x6C8E9CF5u;
static inline float nat_nz(void)                 /* white, -1 .. 1 */
{
    nat_rng = nat_rng * 1664525u + 1013904223u;
    return (float)(int32_t)nat_rng * (1.0f / 2147483648.0f);
}
static inline float nat_u(void) { return 0.5f + 0.5f * nat_nz(); }   /* 0 .. 1 */

/* Rain: a hiss (two noises, each band-limited: brighter and fuller as it grows) and drops, each a short ringing plink
 * somewhere in the field; drizzle mostly drops, a downpour mostly roar */
#define RN_DROPS 6
static struct { float f1, f2, y1, y2, g, dec, pan; } rn_d[RN_DROPS];
static float rn_hp[2], rn_lp[2][2], rn_lo[2];
static void render_rain(uint32_t n)
{
    const float r = nat_lvl[0], bed = r * r * 0.17f, kl = 0.18f + 0.5f * r, rate = (6.0f + 50.0f * r) / EN_SR;
    uint32_t j;
    int c, i;
    for (j = 0; j < n; j++) {
        float o[2];
        if (nat_u() < rate) {                    /* a drop */
            for (i = 0; i < RN_DROPS && rn_d[i].g > 0.0005f; i++)
                ;
            if (i < RN_DROPS) {
                const float f = 1800.0f + 4200.0f * nat_u() * nat_u(), w = FM_TWO_PI * f / EN_SR;
                rn_d[i].f1 = 2.0f * fm_cosf(w) * 0.9985f, rn_d[i].f2 = -0.9985f * 0.9985f;
                rn_d[i].y1 = rn_d[i].y2 = 0.0f;
                rn_d[i].g = (0.25f + 0.75f * nat_u()) * (0.35f + 0.4f * (1.0f - r));
                rn_d[i].dec = fm_expf(-1.0f / ((0.004f + 0.012f * nat_u()) * EN_SR));
                rn_d[i].pan = nat_u();
                rn_d[i].y1 = rn_d[i].g * 0.3f;   /* (struck) */
            }
        }
        for (c = 0; c < 2; c++) {                /* the bed: each side its own noise */
            float x = nat_nz(), h;
            rn_lp[c][0] += (x - rn_lp[c][0]) * kl;
            rn_lp[c][1] += (rn_lp[c][0] - rn_lp[c][1]) * kl;
            rn_hp[c] += (rn_lp[c][1] - rn_hp[c]) * 0.07f;   /* (~500 Hz up) */
            h = rn_lp[c][1] - rn_hp[c];
            rn_lo[c] += (x - rn_lo[c]) * 0.004f;            /* a downpour's body, low */
            o[c] = (h + rn_lo[c] * 6.0f * r) * bed;
        }
        for (i = 0; i < RN_DROPS; i++) {
            float y;
            if (rn_d[i].g <= 0.0005f)
                continue;
            y = rn_d[i].f1 * rn_d[i].y1 + rn_d[i].f2 * rn_d[i].y2;
            rn_d[i].y2 = rn_d[i].y1, rn_d[i].y1 = y * rn_d[i].dec;
            rn_d[i].g *= rn_d[i].dec;
            o[0] += y * (1.0f - rn_d[i].pan) * r;
            o[1] += y * rn_d[i].pan * r;
        }
        mixl[j] += o[0], mixr[j] += o[1];
        rsend[j] += (o[0] + o[1]) * 0.12f;
    }
}

/* Night: crickets (two or three, each its own chirp: pulses of a ~4.5 kHz tone, in threes or fours), a katydid's
 * faint trill, and now and then a frog (a croak or two: a buzzy low tone, falling a little) */
static struct { float ph, f, t, per, np, pan, on; } nt_c[3];
static float nt_kt, nt_kph, nt_klp, nt_ky1, nt_ky2, nt_frog_t = 6.0f, nt_fph, nt_fdur, nt_ff, nt_fpan;
static int nt_fn;
static void render_night(uint32_t n)
{
    const float v = nat_lvl[1], dt = 1.0f / EN_SR;
    uint32_t j;
    int i;
    if (nt_c[0].f == 0.0f)                       /* (the first time: who's singing) */
        for (i = 0; i < 3; i++) {
            nt_c[i].f = 4100.0f + 900.0f * nat_u();
            nt_c[i].per = 0.55f + 0.5f * nat_u();
            nt_c[i].np = (float)(3 + (int)(nat_u() * 1.99f));
            nt_c[i].pan = 0.15f + 0.7f * nat_u();
            nt_c[i].t = nat_u() * nt_c[i].per;
        }
    for (i = 0; i < 3; i++)                      /* the third only when it's loud */
        nt_c[i].on = i < 2 || v > 0.5f ? 1.0f : 0.0f;
    nt_frog_t -= (float)n * dt;
    if (nt_frog_t <= 0.0f && nt_fn <= 0) {       /* a frog: one croak, or two */
        nt_fn = nat_u() < 0.5f ? 1 : 2;
        nt_fdur = 0.0f;
        nt_ff = 180.0f + 160.0f * nat_u();
        nt_fpan = 0.2f + 0.6f * nat_u();
        nt_frog_t = (6.0f + 20.0f * nat_u()) * (1.4f - v);
    }
    for (j = 0; j < n; j++) {
        float l = 0.0f, r = 0.0f;
        for (i = 0; i < 3; i++) {
            float pt, e = 0.0f, x;
            nt_c[i].t += dt;
            if (nt_c[i].t >= nt_c[i].per)
                nt_c[i].t -= nt_c[i].per;
            pt = nt_c[i].t * 33.0f;              /* (a pulse every 30 ms) */
            if (pt < nt_c[i].np && nt_c[i].on > 0.0f) {
                const float q = pt - (float)(int)pt;
                e = q < 0.6f ? fm_sin_pi(q * (1.0f / 0.6f)) : 0.0f;
                e *= e;
            }
            nt_c[i].ph += nt_c[i].f * dt;
            if (nt_c[i].ph >= 1.0f)
                nt_c[i].ph -= 1.0f;
            if (e > 0.0f) {
                x = sine(nt_c[i].ph) * e * 0.3f;
                l += x * (1.0f - nt_c[i].pan), r += x * nt_c[i].pan;
            }
        }
        {                                        /* the katydid: a high band of noise, trilled, coming and going */
            float x;
            nt_kt += dt * 0.07f;
            if (nt_kt >= 1.0f)
                nt_kt -= 1.0f;
            nt_kph += 48.0f * dt;
            if (nt_kph >= 1.0f)
                nt_kph -= 1.0f;
            x = nat_nz() * 0.06f;                /* (a band at ~7 kHz: two poles, r 0.97) */
            nt_klp = 1.0525f * nt_ky1 - 0.9409f * nt_ky2 + x;   /* (2 r cos(2 pi 7000 / 44100), -r^2) */
            nt_ky2 = nt_ky1, nt_ky1 = nt_klp;
            x = nt_klp * (0.5f + 0.5f * sine(nt_kph)) * (0.5f + 0.5f * sine(nt_kt)) * 0.1f;
            l += x * 0.4f, r += x * 0.6f;
        }
        if (nt_fn > 0) {                         /* the frog's croak: 160 ms, pulsed, falling */
            const float T = 0.16f, q = nt_fdur / T;
            float x, e;
            nt_fdur += dt;
            e = fm_sin_pi(fm_clampf(q, 0.0f, 1.0f));
            nt_fph += nt_ff * (1.0f - 0.15f * q) * dt;
            if (nt_fph >= 1.0f)
                nt_fph -= 1.0f;
            x = fm_tanhf(3.0f * sine(nt_fph)) * (0.55f + 0.45f * sine(nt_fdur * 38.0f - (float)(int)(nt_fdur * 38.0f))) * e * 0.4f;
            l += x * (1.0f - nt_fpan), r += x * nt_fpan;
            if (nt_fdur >= T + (nt_fn > 1 ? 0.09f : 0.0f)) {   /* (a little gap before the second) */
                nt_fn--;
                nt_fdur = 0.0f;
            }
        }
        mixl[j] += l * v, mixr[j] += r * v;
        rsend[j] += (l + r) * v * 0.3f;
    }
}

/* Thunder: now and then a distant roll (low noise, swelling in, grumbling, dying away over seconds); sometimes a
 * nearer one, a crack first. Much of it into the reverb */
static float tn_wait = 8.0f, tn_t = -1.0f, tn_len, tn_crack, tn_pan, tn_lp[2][2], tn_gr, tn_grt, tn_ck[2];
static void render_thunder(uint32_t n)
{
    const float v = nat_lvl[2], dt = 1.0f / EN_SR;
    uint32_t j;
    int c;
    if (tn_t < 0.0f) {
        tn_wait -= (float)n * dt;
        if (tn_wait > 0.0f)
            return;
        tn_t = 0.0f;
        tn_len = 4.0f + 5.0f * nat_u();
        tn_crack = nat_u() < 0.3f ? 1.0f : 0.0f;  /* (a near one: louder, a crack first) */
        tn_pan = 0.2f + 0.6f * nat_u();
        tn_wait = (12.0f + 40.0f * nat_u()) * (1.5f - v);
    }
    for (j = 0; j < n; j++) {
        const float q = tn_t / tn_len, near = tn_crack, k = near > 0.0f ? 0.03f : 0.012f;
        float e = q < 0.12f ? q * (1.0f / 0.12f) : fm_expf(-(q - 0.12f) * 4.0f), cr = 0.0f;
        if ((j & 255u) == 0u && nat_u() < 0.06f)   /* the grumble: a new target now and then */
            tn_grt = 0.3f + 0.7f * nat_u();
        tn_gr += (tn_grt - tn_gr) * 0.0004f;
        e *= 0.4f + tn_gr;
        if (near > 0.0f && tn_t < 0.18f)         /* the crack: bright, quick */
            cr = fm_expf(-tn_t * 22.0f) * 0.55f;
        for (c = 0; c < 2; c++) {
            float x = nat_nz(), y, z;
            tn_lp[c][0] += (x - tn_lp[c][0]) * k;
            tn_lp[c][1] += (tn_lp[c][0] - tn_lp[c][1]) * k;
            y = tn_lp[c][1] * e * (near > 0.0f ? 4.2f : 2.7f);
            tn_ck[c] += (x - tn_ck[c]) * 0.35f;
            z = (y + tn_ck[c] * cr) * v;
            if (c)
                mixr[j] += z * tn_pan, rsend[j] += z * 0.5f;
            else
                mixl[j] += z * (1.0f - tn_pan), rsend[j] += z * 0.5f;
        }
        tn_t += dt;
        if (tn_t >= tn_len) {
            tn_t = -1.0f;
            break;
        }
    }
}

static void render_nature(uint32_t n)
{
    int i;
    for (i = 0; i < 3; i++) {
        const float want = en_playing && !en_g_on ? (float)nat_want[i] * 0.01f : 0.0f;
        nat_lvl[i] += (want - nat_lvl[i]) * fm_minf((float)n / ((en_playing ? 3.0f : 0.8f) * EN_SR), 1.0f);
    }
    if (en_g_on)                                 /* (Groove and Synth: their own sound, as Surf is 0 there) */
        return;
    if (nat_lvl[0] > 0.0005f)
        render_rain(n);
    if (nat_lvl[1] > 0.0005f)
        render_night(n);
    if (nat_lvl[2] > 0.0005f)
        render_thunder(n);
}
void en_nature(int which, int level)
{
    if ((unsigned)which < 3u)
        nat_want[which] = (uint8_t)(level < 0 ? 0 : level > 100 ? 100 : level);
}

/* StoryBox 0.4: each instrument's own effect. A track is rendered alone (the mix so far set aside, put back after)
 * so its effect touches only it. Shimmer: the pad an octave up (rectified: its frequency doubled), into the reverb.
 * Drive: the bass through tanh, as loud at its middle. Punch (0.7, Crush's place): the drums' hits forward */
static float aside_l[BLK], aside_r[BLK], sh_dc, sh_lp;
static void alone_begin(uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n; j++) {
        aside_l[j] = mixl[j], aside_r[j] = mixr[j];
        mixl[j] = mixr[j] = 0.0f;
    }
}
static void alone_end(uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n; j++)
        mixl[j] += aside_l[j], mixr[j] += aside_r[j];
}
static void shimmer(uint32_t n)
{
    uint32_t j;
    const float a = (float)par[P_SHIMMER] * 0.018f;
    if (a <= 0.0f)
        return;
    for (j = 0; j < n; j++) {
        float x = fm_fabsf(mixl[j] + mixr[j]);
        sh_dc += (x - sh_dc) * 0.002f;
        sh_lp += (x - sh_dc - sh_lp) * 0.3f;
        rsend[j] += sh_lp * a;
    }
}
static void drive(uint32_t n)
{
    uint32_t j;
    const float d = (float)par[P_DRIVE] * 0.01f, k = 1.0f + 7.0f * d, norm = 0.4f / fm_tanhf(0.4f * k);
    if (d <= 0.0f)
        return;
    for (j = 0; j < n; j++) {
        mixl[j] = fm_tanhf(mixl[j] * k) * norm;
        mixr[j] = fm_tanhf(mixr[j] * k) * norm;
    }
}
static float pu_fast, pu_slow;
static void crush(uint32_t n)                    /* (0.7: Punch, in Crush's place) the drums' hits pushed forward: a
                                                  * fast follower against a slow one finds each attack and lifts it,
                                                  * the tail held back a little, a soft clip rounding the peaks */
{
    uint32_t j;
    const float c = (float)par[P_CRUSH] * 0.01f, fa = 0.25f, fr = 0.0012f, sa = 0.0035f, sr = 0.00015f;
    if (c <= 0.0f)
        return;
    for (j = 0; j < n; j++) {
        float x = fm_fabsf(mixl[j]) + fm_fabsf(mixr[j]), tr, g;
        pu_fast += (x - pu_fast) * (x > pu_fast ? fa : fr);
        pu_slow += (x - pu_slow) * (x > pu_slow ? sa : sr);
        tr = fm_clampf((pu_fast - pu_slow) / (pu_slow + 0.02f), 0.0f, 3.0f) * (1.0f / 3.0f);   /* 0..1: an attack */
        g = (1.0f + 1.6f * c * tr) * (1.0f - 0.3f * c * (1.0f - tr)) * (1.0f + 0.5f * c);
        mixl[j] = fm_tanhf(mixl[j] * g * 0.9f) * 1.12f;
        mixr[j] = fm_tanhf(mixr[j] * g * 0.9f) * 1.12f;
    }
}


/* ------------------------------------------------------ (0.10.6) Groove's synths and each lane's LFO --- */
/* The synths (0.10.11, the Saw gone: groove-box classics in its place), each a recipe: an oscillator, a filter, an
 * envelope. Square; PWM (a square whose width breathes); Whine (West Coast's lead); Clav (a funky pulse, plucked through
 * a peaky filter); DX EP (the 80s FM piano: a sine bending a sine, a tine's ping as it's struck); Wurli (a reedier
 * electric piano, its bark when pushed, its tremolo); Brass (two saws, the filter barking open, a scoop up into the
 * note); Reese (two saws beating slowly: the drum and bass bass); Choir (two saws through an "ah"'s two formants,
 * Cutoff its vowel). Six voices, shared by the lanes; the Bass lane, the Whine and the Reese one voice, sliding */
#define NSYN 6
#define NSYNW 12                                 /* 0 the lane's own sound, then the nine; (0.10.26) Synth's Saw and Strings */
enum { SW_SQUARE = 1, SW_PWM, SW_WHINE, SW_CLAV, SW_DXEP, SW_WURLI, SW_BRASS, SW_REESE, SW_CHOIR, SW_SAW, SW_STRINGS };
typedef struct {
    float ph0, ph1, inc, inc_t, amp, fenv, lo, bd, vel, gh, lo2, bd2;
    uint8_t on, held, note, lane, att;
    uint32_t age;
} syn_t;
typedef struct { float att, dec, sus, rel, ft, fa, q, lvl; uint8_t mono; } spatch_t;   /* s; s; 0..1; s; s; octaves */
static const spatch_t SP[NSYNW] = {
    {0.01f, 1.0f, 1.0f, 0.2f, 0.3f, 1.0f, 1.0f, 0.3f, 0},
    {0.003f, 0.6f, 0.7f, 0.2f, 0.25f, 2.5f, 1.0f, 0.3f, 0},       /* Square */
    {0.02f, 1.0f, 0.9f, 0.4f, 0.8f, 1.5f, 1.1f, 0.24f, 0},        /* PWM */
    {0.01f, 1.0f, 1.0f, 0.14f, 0.3f, 0.4f, 1.0f, 0.3f, 1},        /* Whine */
    {0.001f, 0.35f, 0.12f, 0.04f, 0.07f, 3.8f, 0.45f, 0.42f, 0},  /* Clav */
    {0.001f, 1.8f, 0.04f, 0.35f, 0.5f, 0.0f, 1.4f, 0.27f, 0},     /* DX EP */
    {0.002f, 1.2f, 0.3f, 0.2f, 0.25f, 1.0f, 1.2f, 0.3f, 0},       /* Wurli */
    {0.035f, 0.7f, 0.75f, 0.15f, 0.22f, 2.2f, 1.1f, 0.33f, 0},    /* Brass */
    {0.008f, 1.0f, 1.0f, 0.1f, 0.4f, 0.8f, 0.8f, 0.42f, 1},       /* Reese */
    {0.22f, 1.0f, 1.0f, 0.6f, 1.0f, 0.0f, 0.2f, 0.85f, 0},        /* Choir */
    {0.004f, 0.8f, 0.8f, 0.2f, 0.35f, 2.0f, 0.9f, 0.3f, 1},       /* (0.10.26) Saw: three saws, spread (Shape) */
    {0.35f, 1.5f, 0.9f, 0.9f, 0.8f, 0.6f, 1.2f, 0.3f, 0}};        /* (0.10.26) Strings: three saws, an ensemble */
/* (0.10.26) Synth mode's Lead lane: its own envelope, resonance, filter envelope, Shape, Glide, one note or chords */
#define SYN_SY(l) (en_s_on && (l) == EN_GL_LEAD)
#define SYN_MONO(l) (SYN_SY(l) ? s_v[EN_S_MONO] : SP[gsyn_w[l]].mono)
static float s_time(int k, float lo, float hi) { return lo * fm_exp2f((float)s_v[k] * 0.01f * fm_log2f(hi / lo)); }
static syn_t syn[NSYN];
static uint32_t syn_clock;
static uint8_t gsyn_cut[EN_GL] = {55, 65, 40, 50, 60};
/* the LFOs: Speed (Free, or 4 bars down to 1/16 triplets, on the loop's clock), Amount, Shape, and what it moves */
static uint8_t glfo_rate[EN_GL] = {4, 5, 6, 7, 5}, glfo_amt[EN_GL], glfo_shape[EN_GL], glfo_tgt[EN_GL];
static float glfo_v0[EN_GL], glfo_v1[EN_GL], glfo_free[EN_GL];
static float glf[EN_GL][8];                          /* each lane's filter: dry L, R, the reverb's, the echo's (two poles) */
static float aside_rs[BLK], aside_es[BLK];
static const uint16_t GLFO_TICKS[10] = {0, 1536, 768, 384, 192, 96, 48, 32, 24, 16};

G_APART static void g_setting(int l, int what, int v)
{
    v = v < 0 ? 0 : v;
    switch (what) {
    case 0: {
        int i;
        if (l == EN_GL_DRUMS)
            break;
        gsyn_w[l] = (uint8_t)(v > NSYNW - 1 ? NSYNW - 1 : v);
        for (i = 0; i < NSYN; i++)               /* (a sound changed: its held notes let go) */
            if (syn[i].lane == l)
                syn[i].held = 0;
        break;
    }
    case 1: gsyn_cut[l] = (uint8_t)(v > 100 ? 100 : v); break;
    case 2: glfo_rate[l] = (uint8_t)(v > 9 ? 9 : v); break;
    case 3: glfo_amt[l] = (uint8_t)(v > 100 ? 100 : v); break;
    case 4: glfo_shape[l] = (uint8_t)(v > 4 ? 4 : v); break;
    case 5: glfo_tgt[l] = (uint8_t)(v > 3 ? 3 : v); break;
    case 6: g_dj = (int8_t)(v > 100 ? 50 : v - 50); break;   /* (0.10.15: sent +50) */
    case 7: g_pump = (uint8_t)(v > 100 ? 100 : v); break;
    case 12: g_dkit = (int8_t)(v >= 0 && v < EN_NKIT ? v : -1); break;   /* (0.10.22) the Drums lane's kit */
    case 8: case 9: case 10: case 11:
        g_lfx[l][what - 8] = (uint8_t)(v > 100 ? 100 : v);
        if (what == 11) {                        /* Wobble: the lane's LFO, its speed and what it moves the lane's own */
            static const uint8_t RATE[EN_GL] = {3, 6, 5, 4, 8}, TGT[EN_GL] = {0, 1, 0, 0, 1};   /* Pad: its filter, a bar;
                                                  * Keys: a chop, eighths; Bass: its filter, quarters (the wobble);
                                                  * Drums: their filter, half notes; Lead: a tremolo, sixteenths */
            glfo_rate[l] = RATE[l];
            glfo_tgt[l] = TGT[l];
            glfo_shape[l] = l == EN_GL_KEYS ? 3 : 0;
            glfo_amt[l] = (uint8_t)(v > 100 ? 100 : v);
        }
        break;
    }
}
G_APART static void syn_on(int l, int note, float vel)
{
    int i, k = -1, legato = 0;
    syn_t *v;
    for (i = 0; i < NSYN; i++)                   /* the bass: its one voice; the others: this note again */
        if (syn[i].on && syn[i].lane == l && (l == EN_GL_BASS || SYN_MONO(l) || syn[i].note == note))
            k = i;
    if (k >= 0 && l == EN_GL_BASS && !SYN_MONO(l) && syn[k].held && syn[k].amp > 0.05f)
        legato = 1;
    if (k >= 0 && SYN_MONO(l) && syn[k].amp > 0.05f)
        legato = 2;                              /* (0.10.8) the Whine (0.10.11: the Reese): one voice, sliding to each
                                                  * note while it sounds */
    for (i = 0; i < NSYN && k < 0; i++)
        if (!syn[i].on)
            k = i;
    if (k < 0)
        for (i = 0, k = 0; i < NSYN; i++)        /* all sounding: the oldest */
            if (syn[i].age < syn[k].age)
                k = i;
    v = &syn[k];
    v->inc_t = mtof((float)note) * (1.0f / EN_SR);
    if (!legato || (legato == 1 && par[P_GLIDE] < 2) || (legato == 2 && SYN_SY(l) && !s_v[EN_S_GLIDE]))
        v->inc = v->inc_t;
    if (!v->on || v->lane != l) {
        v->ph0 = 0.0f, v->ph1 = 0.37f, v->lo = v->bd = v->gh = v->lo2 = v->bd2 = 0.0f, v->amp = 0.0f;
    }
    if (gsyn_w[l] == SW_WHINE || gsyn_w[l] == SW_CHOIR)
        v->gh = 0.0f;                            /* (the Whine's vibrato: waits, then swells, each note) */
    if (!legato) {
        v->fenv = 1.0f;
        v->att = 1;
    }
    v->on = v->held = 1;
    v->note = (uint8_t)note;
    v->lane = (uint8_t)l;
    v->vel = 0.55f + 0.45f * vel;
    v->age = ++syn_clock;
}
G_APART static void syn_off(int l, int note)
{
    int i;
    for (i = 0; i < NSYN; i++)
        if (syn[i].on && syn[i].lane == l && syn[i].note == note)
            syn[i].held = 0;
}
G_APART static void syn_all_off(void)
{
    int i;
    for (i = 0; i < NSYN; i++)
        syn[i].held = 0;
}
static float blep(float t, float dt)             /* the step's corner, rounded: no aliasing's whistle */
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}
static float lfo_at(int l, float ph, int32_t cyc)  /* the shape at a point of its cycle, -1 .. 1 */
{
    switch (glfo_shape[l]) {
    case 1: return 2.0f * ph - 1.0f;             /* ramp up */
    case 2: return 1.0f - 2.0f * ph;             /* ramp down */
    case 3: return ph < 0.5f ? 1.0f : -1.0f;     /* square */
    case 4: {                                    /* random: a new value each cycle, held */
        uint32_t h = (uint32_t)cyc * 2654435761u + (uint32_t)l * 40503u;
        h ^= h >> 15;
        h *= 2246822519u;
        h ^= h >> 13;
        return (float)(h & 0xFFFFu) * (2.0f / 65535.0f) - 1.0f;
    }
    default: return fm_sinf(FM_TWO_PI * ph);     /* smooth */
    }
}
G_APART static void g_lfo_chunk(uint32_t n)              /* each lane's LFO at the chunk's start and end */
{
    int l;
    {                                            /* (0.10.15) Pump: down at the kick, back over a third of a beat */
        const float a = (float)g_pump * 0.009f;
        g_pump0 = 1.0f - a * g_pump_env;
        g_pump_env *= fm_expf(-(float)n / (0.3f * 4.0f * step_len));
        g_pump_env = fm_flush(g_pump_env);
        g_pump1 = 1.0f - a * g_pump_env;
    }
    for (l = 0; l < EN_GL; l++) {
        const int P = GLFO_TICKS[glfo_rate[l]];
        float p0, p1;
        int32_t c0, c1;
        if (!glfo_amt[l]) {
            glfo_v0[l] = glfo_v1[l] = 0.0f;
            g_semi[l] = 0.0f;
            continue;
        }
        if (!P) {                                /* Free: its own slow time (about 7 s around) */
            static int32_t fc[EN_GL];
            p0 = glfo_free[l];
            c0 = fc[l];
            if (en_playing)
                glfo_free[l] += (float)n * (0.15f / EN_SR);
            if (glfo_free[l] >= 1.0f)
                glfo_free[l] -= 1.0f, fc[l]++;
            p1 = glfo_free[l];
            c1 = fc[l];
        } else {
            const float t0 = (float)(g_ti % P) + g_fr, dt = en_playing ? (float)n * 24.0f / step_len : 0.0f;
            c0 = g_ti / P;
            p0 = t0 / (float)P;
            p1 = (t0 + dt) / (float)P;
            c1 = c0;
            if (p1 >= 1.0f)
                p1 -= 1.0f, c1++;
        }
        glfo_v0[l] = lfo_at(l, p0, c0);
        glfo_v1[l] = lfo_at(l, p1, c1);
        {
            const float a = (float)glfo_amt[l] * 0.01f;
            g_semi[l] = glfo_tgt[l] == 2 ? a * a * 12.0f * glfo_v0[l] : 0.0f;
        }
    }
}
/* (0.10.19) the synths in blocks of 32 samples: the filter, the FM's depth, the envelope's aim decided once a block;
 * each sound its own tight loop (no choosing per sample: on the FM-1's core, the choices cost more than the sound) */
#define SYN_OUT()                                                                                                    \
    do {                                                                                                             \
        const float y = o * v->amp * vl;                                                                             \
        v->amp += (et - v->amp) * ek;                                                                                \
        Ol[j] +=  y * gl;                                                                                           \
        Or[j] +=  y * gr;                                                                                           \
        Ors[j] += y * rs;                                                                                          \
        Oes[j] += y * es;                                                                                          \
    } while (0)
#define SYN_LP(X)                                                                                                    \
    do {                                                                                                             \
        const float hi_ = (X) - v->lo - q * v->bd;                                                                    \
        v->bd += f * hi_;                                                                                            \
        v->lo += f * v->bd;                                                                                          \
    } while (0)
#define SYN_PH(I)                                                                                                    \
    do {                                                                                                             \
        v->ph0 += (I);                                                                                               \
        if (v->ph0 >= 1.0f)                                                                                          \
            v->ph0 -= 1.0f;                                                                                          \
    } while (0)
G_APART static void render_syn(int l, uint32_t n, int cr)
{
    float *const Ol = cr ? c2l : mixl, *const Or = cr ? c2r : mixr, *const Ors = cr ? c2rs : rsend, *const Oes = cr ? c2es : esend;
    const int w = gsyn_w[l] < NSYNW ? gsyn_w[l] : 0, sy = SYN_SY(l);
    const spatch_t *P = &SP[w];
    /* (0.10.26) Synth: Attack 1 ms .. 4 s, Decay 30 ms .. 5 s (the filter's envelope falling with it), Sustain,
     * Release 10 ms .. 6 s; Res; the filter envelope's depth (0 .. 6 octaves); Shape, each sound's own */
    const float s_att = sy ? s_time(EN_S_ATT, 0.001f, 4.0f) : P->att, s_dec = sy ? s_time(EN_S_DEC, 0.03f, 5.0f) : P->dec;
    const float s_rel = sy ? s_time(EN_S_REL, 0.01f, 6.0f) : P->rel, s_ft = sy ? 0.7f * s_dec : P->ft;
    const float s_sus = sy ? (float)s_v[EN_S_SUS] * 0.01f : P->sus, s_fa = sy ? (float)s_v[EN_S_FENV] * 0.06f : P->fa;
    const float sh = sy ? (float)s_v[EN_S_SHAPE] * 0.01f : -1.0f;
    const float ka = 1.0f - fm_expf(-1.0f / (s_att * EN_SR)), kr = 1.0f - fm_expf(-1.0f / (s_rel * EN_SR));
    const float kd = 1.0f - fm_expf(-1.0f / (s_dec * EN_SR)), kf = fm_expf(-32.0f / (s_ft * EN_SR));
    const float lvl = (float)par[l == 0 ? P_PAD : l == 1 ? P_BELLS : l == 2 ? P_BASS : P_LLEVEL] * 0.01f * P->lvl *
                      (pres ? SYN_FIX[w < NSYNW ? w : 0] : 1.0f) *
                      (l == EN_GL_LEAD ? 2.0f : 1.0f);   /* (the Lead over the groove: up front) */
    const float la = glfo_tgt[l] == 0 ? (float)glfo_amt[l] * 0.01f : 0.0f;
    const float pm = fm_exp2f(g_semi[l] * (1.0f / 12.0f)), cut = (float)gsyn_cut[l];
    const float rz = sy ? (float)s_v[EN_S_RES] * 0.01f : 0.0f;
    const float q = sy && w != SW_CHOIR ? P->q * (1.0f - rz) * (1.0f - rz) + 0.12f * rz : P->q;
    const float qg = sy ? 1.0f / (1.0f + 1.6f * rz * rz) : 1.0f;   /* (resonance: the level kept about even) */
    const float gk = sy ? (s_v[EN_S_GLIDE] ? 1.0f - fm_expf(-1.0f / ((0.004f + 0.8f * (float)s_v[EN_S_GLIDE] * (float)s_v[EN_S_GLIDE] * 0.0001f) * EN_SR)) : 1.0f) :
                     l == EN_GL_BASS && !P->mono && par[P_GLIDE] > 1 ?
                     1.0f - fm_expf(-1.0f / ((0.005f + 0.003f * (float)par[P_GLIDE]) * EN_SR)) :
                     P->mono ? 1.0f - fm_expf(-1.0f / ((0.09f + 0.003f * (float)par[P_GLIDE]) * EN_SR)) : 1.0f;
    const float rs = l == EN_GL_BASS ? 0.05f : 0.45f, es = l == EN_GL_BASS ? 0.0f : 0.3f;
    int i, nv = 0, lite;
    for (i = 0; i < NSYN; i++)
        nv += syn[i].on && syn[i].lane == l;
    /* (shedding, or a chord of more than three: the Brass, Reese and Choir one saw, not two; 0.10.19) */
    lite = lite_left > 0 || nv > 3;
    for (i = 0; i < NSYN; i++) {
        syn_t *v = &syn[i];
        const float pan = l == EN_GL_BASS ? 0.0f : (float)(i % 3 - 1) * 0.35f;
        const float gl = 1.0f - fm_maxf(pan, 0.0f), gr = 1.0f + fm_minf(pan, 0.0f), vl = v->vel * lvl * qg;
        uint32_t j0, j;
        if (!v->on || v->lane != l)
            continue;
        for (j0 = 0; j0 < n; j0 += 32u) {
            const uint32_t j1 = j0 + 32u < n ? j0 + 32u : n;
            float f, f2 = 0.3f, idx, tine, et, ek, inc;
            {                                    /* the block's filter, FM depth, glide, envelope */
                const float lv = la > 0.0f ? glfo_v0[l] + (glfo_v1[l] - glfo_v0[l]) * (float)j0 / (float)n : 0.0f;
                if (w == SW_CHOIR) {             /* the vowel: "oo" (Cutoff 0) to "ah" (100), its two formants */
                    const float t = fm_clampf(cut * 0.01f + 0.4f * la * lv, 0.0f, 1.0f);
                    f = 2.0f * FM_PI * (330.0f + 420.0f * t) * (1.0f / EN_SR);
                    f2 = 2.0f * FM_PI * (720.0f + 520.0f * t) * (1.0f / EN_SR);
                } else {
                    float fc = 70.0f * fm_exp2f(cut * 0.066f + s_fa * v->fenv + 5.0f * la * lv);
                    fc = fm_clampf(fc, 30.0f, sy ? 12000.0f : 7000.0f);
                    f = 2.0f * FM_PI * fc * (1.0f / EN_SR);
                    f = f * (1.0f - f * f * (1.0f / 24.0f));
                }
                idx = (w == SW_DXEP ? 0.2f + 1.5f * v->fenv : 0.45f + 0.9f * v->fenv) * (0.4f + cut * 0.016f) *
                      (sh >= 0.0f && w == SW_DXEP ? 0.2f + 1.6f * sh : 1.0f);
                tine = v->fenv * v->fenv * v->fenv * v->fenv * 0.6f;
                v->fenv *= kf;
                v->inc += (v->inc_t - v->inc) * fm_minf(gk * 32.0f, 1.0f);
                inc = v->inc * pm;
                if (!v->held)
                    et = 0.0f, ek = kr;
                else if (v->att)
                    et = 1.05f, ek = ka;
                else
                    et = s_sus, ek = kd;
            }
            switch (w) {
            case SW_WHINE: {                     /* saw and triangle, a whistle with an edge; its vibrato (5.6 Hz)
                                                  * coming in after a fifth of a second, to 40 cents (once a block) */
                const float vd = fm_clampf((v->gh - 0.2f) * 2.0f, 0.0f, 1.0f) * 0.4f;
                float iw;
                v->gh += (float)(j1 - j0) / EN_SR;
                v->ph1 += 5.6f * (float)(j1 - j0) / EN_SR;
                if (v->ph1 >= 1.0f)
                    v->ph1 -= 1.0f;
                iw = inc * (1.0f + 0.0578f * vd * (4.0f * fm_fabsf(v->ph1 - 0.5f) - 1.0f));
                for (j = j0; j < j1; j++) {
                    const float x = 0.5f * (2.0f * v->ph0 - 1.0f - blep(v->ph0, iw)) + (sh >= 0.0f ? 1.1f * (1.0f - sh) : 0.55f) * (4.0f * fm_fabsf(v->ph0 - 0.5f) - 1.0f);
                    float o;
                    SYN_PH(iw);
                    SYN_LP(x);
                    o = v->lo;
                    SYN_OUT();
                }
                break;
            }
            case SW_DXEP:                        /* a sine bent by a sine, a tine at 14x as it's struck; no filter */
                for (j = j0; j < j1; j++) {
                    const float o = sine(v->ph0 + 4.0f + idx * sine(v->ph0) + tine * sine(v->ph0 * 14.0f)) * 0.9f;
                    SYN_PH(inc);
                    SYN_OUT();
                }
                break;
            case SW_WURLI: {                     /* bent harder, rounded over (the bark), its tremolo (once a block) */
                float tr;
                v->ph1 += 5.2f * (float)(j1 - j0) / EN_SR;
                if (v->ph1 >= 1.0f)
                    v->ph1 -= 1.0f;
                tr = 1.2f * (1.0f - 0.18f * (4.0f * fm_fabsf(v->ph1 - 0.5f) - 1.0f));
                for (j = j0; j < j1; j++) {
                    const float u = sine(v->ph0 + 4.0f + idx * sine(v->ph0)) * (sh >= 0.0f ? 0.8f + 1.8f * sh : 1.7f);
                    float o;
                    SYN_PH(inc);
                    SYN_LP(u / (1.0f + fm_fabsf(u)) * tr);
                    o = v->lo;
                    SYN_OUT();
                }
                break;
            }
            case SW_BRASS: case SW_REESE: case SW_CHOIR: {   /* two saws: a scoop (Brass), a slow beating (Reese),
                                                  * a choir's spread and vibrato (Choir) */
                const float d = sh >= 0.0f ? 1.0f + (w == SW_REESE ? 0.02f : w == SW_CHOIR ? 0.016f : 0.012f) * sh :
                                w == SW_REESE ? 1.0072f : w == SW_CHOIR ? 1.0058f : 1.004f;
                float i0 = inc, i1;
                if (w == SW_BRASS)
                    i0 *= 1.0f - 0.025f * v->fenv * v->fenv;
                if (w == SW_CHOIR) {
                    v->gh += 5.1f * (float)(j1 - j0) / EN_SR;
                    if (v->gh >= 1.0f)
                        v->gh -= 1.0f;
                    i0 *= 1.0f + 0.0035f * (4.0f * fm_fabsf(v->gh - 0.5f) - 1.0f);
                }
                i1 = i0 * d;
                for (j = j0; j < j1; j++) {
                    float x = 2.0f * v->ph0 - 1.0f - blep(v->ph0, i0), o;
                    if (!lite) {
                        x = 0.5f * (x + 2.0f * v->ph1 - 1.0f - blep(v->ph1, i1));
                        v->ph1 += i1;
                        if (v->ph1 >= 1.0f)
                            v->ph1 -= 1.0f;
                    }
                    SYN_PH(i0);
                    if (w == SW_CHOIR) {         /* the two formants: band-passes */
                        float hi = x - v->lo - q * v->bd;
                        v->bd += f * hi;
                        v->lo += f * v->bd;
                        hi = x - v->lo2 - q * v->bd2;
                        v->bd2 += f2 * hi;
                        v->lo2 += f2 * v->bd2;
                        o = (v->bd + 0.6f * v->bd2) * q;
                    } else {
                        SYN_LP(x);
                        o = v->lo;
                        if (w == SW_REESE) {     /* (a little grit) */
                            o *= 1.6f;
                            o = o / (1.0f + fm_fabsf(o)) * 1.1f;
                        }
                    }
                    SYN_OUT();
                }
                break;
            }
            case SW_SAW: case SW_STRINGS: {     /* (0.10.26) three saws, spread by Shape (the Saw a lead's, the
                                                  * Strings an ensemble's, its spread breathing slowly) */
                float sp = (w == SW_SAW ? 0.014f : 0.009f) * (sh >= 0.0f ? sh : 0.5f) + 0.0008f, i1, i2;
                if (w == SW_STRINGS) {
                    v->bd2 += 0.23f * (float)(j1 - j0) / EN_SR;
                    if (v->bd2 >= 1.0f)
                        v->bd2 -= 1.0f;
                    sp *= 0.75f + 0.25f * (4.0f * fm_fabsf(v->bd2 - 0.5f) - 1.0f);
                }
                i1 = inc * (1.0f + sp), i2 = inc * (1.0f - sp * 0.9f);
                for (j = j0; j < j1; j++) {
                    float x = 2.0f * v->ph0 - 1.0f - blep(v->ph0, inc), o;
                    if (!lite) {
                        x += 2.0f * v->ph1 - 1.0f - blep(v->ph1, i1) + 2.0f * v->gh - 1.0f - blep(v->gh, i2);
                        x *= 0.42f;
                        v->ph1 += i1;
                        if (v->ph1 >= 1.0f)
                            v->ph1 -= 1.0f;
                        v->gh += i2;
                        if (v->gh >= 1.0f)
                            v->gh -= 1.0f;
                    } else
                        x *= 0.7f;
                    SYN_PH(inc);
                    SYN_LP(x);
                    o = v->lo;
                    SYN_OUT();
                }
                break;
            }
            default: {                           /* Square; PWM: its width breathing (once a block); Clav: narrow */
                float pw = w == SW_CLAV ? 0.22f : 0.5f;
                if (sh >= 0.0f && w != SW_PWM)
                    pw = 0.5f - 0.42f * sh;      /* (0.10.26) Synth's Shape: the pulse's width */
                if (w == SW_PWM) {
                    v->ph1 += 0.6f * (float)(j1 - j0) / EN_SR;
                    if (v->ph1 >= 1.0f)
                        v->ph1 -= 1.0f;
                    pw = 0.5f + (sh >= 0.0f ? 0.45f * sh : 0.38f) * (4.0f * fm_fabsf(v->ph1 - 0.5f) - 1.0f);
                }
                for (j = j0; j < j1; j++) {
                    float t2 = v->ph0 + 1.0f - pw, x, o;
                    if (t2 >= 1.0f)
                        t2 -= 1.0f;
                    x = ((v->ph0 < pw ? 1.0f : -1.0f) + blep(v->ph0, inc) - blep(t2, inc)) * 0.42f;
                    SYN_PH(inc);
                    SYN_LP(x);
                    o = v->lo;
                    SYN_OUT();
                }
                break;
            }
            }
            if (v->att && v->amp >= 1.0f)
                v->att = 0;
        }
        v->lo = fm_flush(v->lo), v->bd = fm_flush(v->bd), v->fenv = fm_flush(v->fenv);
        v->lo2 = fm_flush(v->lo2), v->bd2 = fm_flush(v->bd2), v->amp = fm_flush(v->amp);
        if (!v->held && v->amp < 0.0005f)
            v->on = 0;
        if (v->lo != v->lo || v->lo2 != v->lo2)  /* (never: but a NaN would silence the lane for good) */
            v->lo = v->bd = v->lo2 = v->bd2 = 0.0f;
    }
}
/* each lane alone (Groove): the mix and its sends set aside, the lane rendered, its LFO on it, then put back */
G_APART static void lane_begin(uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n; j++) {
        aside_l[j] = mixl[j], aside_r[j] = mixr[j], aside_rs[j] = rsend[j], aside_es[j] = esend[j];
        mixl[j] = mixr[j] = rsend[j] = esend[j] = 0.0f;
    }
}
G_APART static void lane_fx(int l, uint32_t n, int cr)   /* (0.10.21: the lane's effects, on either core's buffers) */
{
    float *const mL = cr ? c2l : mixl, *const mR = cr ? c2r : mixr, *const mRS = cr ? c2rs : rsend, *const mES = cr ? c2es : esend;
    const float a = (float)glfo_amt[l] * 0.01f, v0 = glfo_v0[l], dv = (glfo_v1[l] - glfo_v0[l]) / (float)n;
    const int tg = glfo_tgt[l];
    uint32_t j;
    {   /* (0.10.15) the lane's own: Grit (driven, then at the top coarser), Echo and Space (its sends, 0 .. twice),
         * and the Pump (all but the drums ducked under the kick) */
        const float gr = (float)g_lfx[l][2] * 0.01f;
        /* (0.10.19) Echo and Space: below the middle, the lane's own sends down to none; above it, the lane itself sent
         * on top, up to plenty (even a dry lane, the bass, echoing and in the room) */
        const float es = fm_minf((float)g_lfx[l][0] * 0.02f, 1.0f), rs = fm_minf((float)g_lfx[l][1] * 0.02f, 1.0f);
        /* (the lane's own echo whatever the Groove page's Echo: the echo bus is turned down by it after, so this is
         * turned up as much; see render_groove's eg) */
        const float ea = fm_maxf((float)g_lfx[l][0] - 50.0f, 0.0f) * 0.012f / fm_maxf(echo_send, 0.0025f), ra = fm_maxf((float)g_lfx[l][1] - 50.0f, 0.0f) * 0.016f;
        const float p0 = l == EN_GL_DRUMS ? 1.0f : g_pump0, dp = l == EN_GL_DRUMS ? 0.0f : (g_pump1 - g_pump0) / (float)n;
        const float dr = 1.0f + 7.0f * gr, mk = (1.0f + 1.5f * gr) / dr;   /* (pushed in, brought back about level) */
        const float q = gr > 0.5f ? 4.0f + 60.0f * (1.0f - gr) * 2.0f : 0.0f;   /* (the levels left, at the top) */
        for (j = 0; j < n; j++) {
            const float pg = p0 + dp * (float)j;
            float x = mL[j], y = mR[j];
            if (gr > 0.0f) {
                x *= dr, y *= dr;
                x = x / (1.0f + fm_fabsf(x)) * mk;
                y = y / (1.0f + fm_fabsf(y)) * mk;
                if (q > 0.0f) {
                    x = (float)(int)(x * q) / q;
                    y = (float)(int)(y * q) / q;
                }
            }
            mL[j] = x * pg, mR[j] = y * pg;
            mES[j] = (mES[j] * es + (x + y) * ea) * pg;
            mRS[j] = (mRS[j] * rs + (x + y) * ra) * pg;
        }
    }
    if (a > 0.0f && tg == 1) {                   /* Volume: down from full, by Amount */
        for (j = 0; j < n; j++) {
            const float g = 1.0f - a * (0.5f - 0.5f * (v0 + dv * (float)j));
            mL[j] *= g, mR[j] *= g, mRS[j] *= g, mES[j] *= g;
        }
    } else if (a > 0.0f && tg == 3) {            /* Pan: side to side */
        for (j = 0; j < n; j++) {
            const float p = a * (v0 + dv * (float)j);
            mL[j] *= fm_minf(1.0f, 1.0f - p);
            mR[j] *= fm_minf(1.0f, 1.0f + p);
        }
    } else if (a > 0.0f && tg == 0 && (l == EN_GL_DRUMS || !gsyn_w[l])) {   /* Filter (the synths: their own) */
        const float f0 = fm_clampf(12000.0f * fm_exp2f(-7.0f * a * (0.5f - 0.5f * v0)), 40.0f, 15000.0f);
        const float f1 = fm_clampf(12000.0f * fm_exp2f(-7.0f * a * (0.5f - 0.5f * glfo_v1[l])), 40.0f, 15000.0f);
        const float c0 = 1.0f - fm_expf(-FM_TWO_PI * f0 * (1.0f / EN_SR));
        const float dc = (1.0f - fm_expf(-FM_TWO_PI * f1 * (1.0f / EN_SR)) - c0) / (float)n;
        float *z = glf[l];
        for (j = 0; j < n; j++) {
            const float c = c0 + dc * (float)j;
            z[0] += c * (mL[j] - z[0]), z[1] += c * (z[0] - z[1]), mL[j] = z[1];
            z[2] += c * (mR[j] - z[2]), z[3] += c * (z[2] - z[3]), mR[j] = z[3];
            z[4] += c * (mRS[j] - z[4]), z[5] += c * (z[4] - z[5]), mRS[j] = z[5];
            z[6] += c * (mES[j] - z[6]), z[7] += c * (z[6] - z[7]), mES[j] = z[7];
        }
        for (j = 0; j < 8; j++)                  /* (0.10.10: flushed: see the pad's) */
            z[j] = fm_flush(z[j]);
    }
}
G_APART static void lane_end(int l, uint32_t n)
{
    uint32_t j;
    lane_fx(l, n, 0);
    for (j = 0; j < n; j++) {
        mixl[j] += aside_l[j], mixr[j] += aside_r[j], rsend[j] += aside_rs[j], esend[j] += aside_es[j];
    }
}

/* (0.10.15) Groove's DJ knob (PRESETS), on the whole groove: left of the middle a low-pass closing (to 70 Hz), right
 * of it a high-pass opening (to 5 kHz), a little ringing; the middle: off. Glided (a fifth of a second) */
static float g_djv, g_djw, g_djg = 3.0f, g_djk = 1.2f, g_djs[4];
static int g_djhp;
static void g_dj_chunk(uint32_t n)
{
    const float k = fm_minf((float)n / (0.2f * EN_SR), 1.0f), t = (float)(en_g_on ? g_dj : s_dj) * 0.02f;
    float fc, x;
    int i;
    g_djv += (t - g_djv) * k;
    g_djw += ((fm_fabsf(g_djv) > 0.02f ? 1.0f : 0.0f) - g_djw) * k;
    g_djhp = g_djv > 0.0f;
    fc = g_djhp ? 20.0f * fm_exp2f(8.0f * g_djv) : 17000.0f * fm_exp2f(-7.9f * -g_djv);
    fc = fm_clampf(fc, 20.0f, 17000.0f);
    x = FM_PI * fc / EN_SR;
    g_djg = fm_sinf(x) / fm_cosf(x);
    g_djk = 2.0f - 1.2f * fm_fabsf(g_djv);
    for (i = 0; i < 4; i++)
        g_djs[i] = fm_flush(g_djs[i]);
}
static void g_dj_sample(float *l, float *r)
{
    const float a1 = 1.0f / (1.0f + g_djg * (g_djg + g_djk)), a2 = g_djg * a1, a3 = g_djg * a2;
    float *in[2];
    int c;
    in[0] = l, in[1] = r;
    for (c = 0; c < 2; c++) {
        float *z = &g_djs[2 * c], v1, v2, v3, o;
        v3 = *in[c] - z[1];
        v1 = a1 * z[0] + a2 * v3;
        v2 = z[1] + a2 * z[0] + a3 * v3;
        z[0] = 2.0f * v1 - z[0];
        z[1] = 2.0f * v2 - z[1];
        o = g_djhp ? *in[c] - g_djk * v1 - v2 : v2;
        *in[c] += (o - *in[c]) * g_djw;
    }
}
static int lane_plain(int l)                     /* (0.10.19) a lane with nothing of its own on: no strip needed (its
                                                  * own instrument's effect, which reads the mix as its alone, counts) */
{
    const int own = l == EN_GL_CHORDS ? par[P_SHIMMER] > 0 : l == EN_GL_BASS ? par[P_DRIVE] > 0 :
                    l == EN_GL_DRUMS ? par[P_CRUSH] > 0 : 0;
    return !own && g_lfx[l][0] == 50 && g_lfx[l][1] == 50 && !g_lfx[l][2] && !glfo_amt[l] &&
           (!g_pump || l == EN_GL_DRUMS);
}
/* (0.10.21) the second core's job: the Lead (the player's, the themes), and in Groove the Lead lane's synth and its
 * effects, into c2l..c2es. Nothing in it touches what the first core renders meanwhile: the Lead's own voices, dice,
 * scratch and note-offs (c2_moff); the settings it reads were set before the chunk */
static int (*en_c2_run)(void (*)(uint32_t), uint32_t);
static int (*en_c2_wait)(void);
void en_cpu2(int (*run)(void (*)(uint32_t), uint32_t), int (*wait)(void)) { en_c2_run = run, en_c2_wait = wait; }
G_APART static void c2_job(uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n; j++)
        c2l[j] = c2r[j] = c2rs[j] = c2es[j] = 0.0f;
    render_lead(n, 1);
    if (en_g_on) {
        render_syn(EN_GL_LEAD, n, 1);
        if (!lane_plain(EN_GL_LEAD))
            lane_fx(EN_GL_LEAD, n, 1);
    }
}
G_APART static void render_groove(uint32_t n)   /* (0.10.6) Groove: each lane alone, its synth with it, its effects on it
                                                  * (0.10.19: a lane with none, straight into the mix: no copying) */
{
    int p;
#define LANE(L, BODY)                                                                                                \
    do {                                                                                                             \
        p = lane_plain(L);                                                                                           \
        if (!p)                                                                                                      \
            lane_begin(n);                                                                                           \
        BODY;                                                                                                        \
        if (!p)                                                                                                      \
            lane_end(L, n);                                                                                          \
    } while (0)
    LANE(EN_GL_CHORDS, (render_pad(n), shimmer(n), render_syn(EN_GL_CHORDS, n, 0)));
    LANE(EN_GL_BASS, (render_bass(n), render_syn(EN_GL_BASS, n, 0), drive(n)));
    LANE(EN_GL_KEYS, (render_bells(n), render_syn(EN_GL_KEYS, n, 0)));
    LANE(EN_GL_DRUMS, (render_drums(n), crush(n)));
    /* (0.10.21) the Lead: on the second core (c2_job) */
#undef LANE
}
static void render_chunk(int32_t *out, uint32_t n, float gain)
{
    uint32_t j;
    const float rg = rev_send * rev_in_gain * (1.0f - 0.25f * arcm), eg = en_g_on ? fm_maxf(echo_send, 0.0025f) : echo_send;
    int c2;
    for (j = 0; j < n; j++)
        mixl[j] = mixr[j] = rsend[j] = esend[j] = 0.0f;
    fx_chunk(n);
    c2 = en_c2_run && en_c2_run(c2_job, n);      /* (0.10.21) the Lead to the second core, while this one does the rest */
    if (__builtin_expect(en_g_on, 0)) {          /* (0.10.6) Groove: each lane alone (0.10.9: in its own function) */
        render_groove(n);
    } else {
    render_pad(n);
    shimmer(n);                                  /* (the mix is the pad's, so far) */
    alone_begin(n);
    render_bass(n);
    drive(n);
    alone_end(n);
    render_bells(n);
    alone_begin(n);
    render_drums(n);
    crush(n);
    alone_end(n);
    }
    if (!c2 || !en_c2_wait || en_c2_wait() < 0)  /* (one core, or the second given up and the job dropped: here) */
        c2_job(n);
    for (j = 0; j < n; j++)
        mixl[j] += c2l[j], mixr[j] += c2r[j], rsend[j] += c2rs[j], esend[j] += c2es[j];
    for (j = 0; j < c2_mn; j++)
        midi(0x84, c2_moff[j], 0);
    c2_mn = 0;
    render_surf(n);
    render_nature(n);                            /* (0.10.31) Rain, Night, Thunder */
    render_buzz(n);
    const int pumping = en_g_on && g_pump;
    for (j = 0; j < n; j++) {
        float wl, wr, l, r, el, er, xl, xr, tw = 0.0f;
        if (thr > 0.0005f) {                     /* (0.8.14) Throw: the sound (Tone's colour) into the echo and the
                                                  * reverb, out of the dry, up to all of it */
            static float ts[2];
            tw = tone_run(ts, (mixl[j] + mixr[j]) * 0.5f) * thr;
            mixl[j] *= 1.0f - thr;
            mixr[j] *= 1.0f - thr;
        }
        echoes(esend[j] * eg + tw * 0.6f, &el, &er, &xl, &xr);
        reverb((rsend[j] * rg + (el + er + xl + xr) * 0.35f * fm_maxf(rev_send, 0.3f * thr) + tw * 0.6f) * 0.8f, &wl, &wr);
        if (pumping) {                           /* (0.10.15) Pump: the echoes and the reverb ducked too */
            const float pg = g_pump0 + (g_pump1 - g_pump0) * (float)j / (float)n;
            el *= pg, er *= pg, xl *= pg, xr *= pg, wl *= pg, wr *= pg;
        }
        l = (mixl[j] + 0.75f * el + 0.3f * xl + 1.3f * wl) * 0.36f;
        r = (mixr[j] + 0.75f * er + 0.3f * xr + 1.3f * wr) * 0.36f;
        fx_sample(&l, &r);                       /* the punch-ins */
        if (g_djw > 0.0005f)                     /* (0.10.15) Groove's DJ knob (PRESETS) */
            g_dj_sample(&l, &r);
        l *= gain * en_fade;
        r *= gain * en_fade;
        out[2 * j] = (int32_t)(fm_tanhf(l) * 8300000.0f);
        out[2 * j + 1] = (int32_t)(fm_tanhf(r) * 8300000.0f);
    }
}

/* the arc: a slow tide, minutes long, between sparse (-1) and full (+1); Motion sets how far it goes */
static float arc, arc_tgt;
static uint32_t arc_left;

static void control(uint32_t n)                 /* once a chunk: the slow things */
{
    int i;
    {                                            /* the mutes and the breakdown: each layer's gain, quickly (40 ms) */
        int l;
        const float k = fm_minf((float)n / (0.04f * EN_SR), 1.0f), ks = fm_minf((float)n / (0.6f * EN_SR), 1.0f);
        for (l = 0; l < 4; l++) {
            float t = mute_mask >> l & 1u ? 0.0f : 1.0f;
            if (ds && l != 3)                    /* (0.8.13) the drum solo: only the drums */
                t = 0.0f;
            if (l >= 2) {                        /* (0.10.32) the bass and the drums: their notes thin out and stop
                                                  * (dn); what still rings lets go over a bar's time, not 40 ms */
                t = dn[l - 2] || (l == 3 && bd_ret == 2) ? 1.0f : 0.0f;
                if (!en_g_on && t < mg[l]) {
                    mg[l] += (t - mg[l]) * ks;
                    continue;
                }
            }
            if (en_g_on)                         /* (0.10.4) Groove: its lanes have their own mutes; the story's are
                                                  * set aside (its bass resting in an act silenced the Bass lane) */
                t = 1.0f;

            mg[l] += (t - mg[l]) * k;
        }
    }
    if (en_g_on) {                               /* (0.10.4) Groove: the story's slow wanderings rest, settling home */
        for (i = 0; i < NMOD; i++)
            mod[i].v *= 1.0f - fm_minf((float)n / (2.0f * EN_SR), 1.0f);
    } else
        mods_step(n);
    heads_step(n);
    if (arc_left <= n) {
        float r = frand() * 2.0f - 1.0f;
        arc_tgt = r * (0.6f + 0.4f * frand()) + (r > 0.0f ? 0.25f : -0.25f);   /* away from the middle */
        arc_left = (uint32_t)((50.0f + 100.0f * frand()) * EN_SR);
    } else {
        arc_left -= n;
    }
    if (en_playing && !en_g_on)
        arc += (fm_clampf(arc_tgt, -1.0f, 1.0f) - arc) * (float)n * (1.0f / (35.0f * EN_SR));
    arcm = fm_clampf(arc * motion + 0.45f * energy, -1.0f, 1.0f);   /* Energy leans the arc toward sparse or full */
    en_arc = arcm;
    /* Freeze (StoryBox 0.5): the tail held long (not forever), darkening less; a third of what plays still reaches the
     * reverb (it was shut: the notes over it went dry, the held tail dull: muffled) */
    pl_decay += ((en_frozen ? 0.995f : pl_decay_t) - pl_decay) * 0.002f;
    pl_dd2 = fm_clampf(pl_decay + 0.15f, 0.25f, 0.5f);
    rev_in_gain += ((en_frozen ? 0.35f : 1.0f) - rev_in_gain) * 0.01f;
    pl_dk += ((en_frozen ? 0.8f : 0.45f) - pl_dk) * 0.01f;
    if (en_playing && !en_frozen && !change_pending && !prog_on()) {
        drift_left -= (float)n;
        if (!fifth_done && drift_left < 0.5f * drift_total) {
            fifth_done = 1;                      /* halfway: the bass may lean on the fifth */
            if (frand() < (float)par[P_FIFTH] * 0.01f && chord_nt >= 3)
                bass_to(chord_pcs[2]);
        }
        if (drift_left <= 0.0f)
            change_pending = 1;
    }
    en_drift = drift_total > 0.0f ? 1.0f - fm_clampf(drift_left / drift_total, 0.0f, 1.0f) : 0.0f;
    if (prog_on() && prog_total > 0)             /* a progression: how far through this step's bars */
        en_drift = fm_clampf(((float)(prog_total - prog_left) + (float)bar_pos / (float)en_bar_len) / (float)prog_total,
                             0.0f, 1.0f);
    for (i = 0; i < EN_NLOOP; i++)
        en_loop_glow[i] *= 0.985f;
    for (i = 0; i < EN_NDRUM; i++)
        en_drum_glow[i] *= 0.95f;
    for (i = 0; i < EN_GL; i++)
        en_g_glow[i] *= 0.9f;
}

void en_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    if (lite_left > 0)
        lite_left -= (int32_t)n;
    const float gain = (float)gain_q12 * (1.0f / 4096.0f) * 2.0f;
    drain();
    if (en_ext && ++ext_age > 100u)
        en_ext = 0, en_s_bpm = 0;
    while (n) {
        uint32_t k = n > BLK ? BLK : n;
        int timed = en_playing && !en_ext;
        if (timed) {
            if (pulse_left <= 0.0f) {
                clock_pulse();
                pulse_left += step_len * (1.0f / 6.0f);
            }
            if ((float)k > pulse_left)
                k = (uint32_t)pulse_left + 1u;
        }
        if (k > n)
            k = n;
        {
            int32_t w = drums_wait();            /* a swung hit lands on its sample */
            if (w > 0 && (uint32_t)w < k)
                k = (uint32_t)w;
            w = g_wait();                        /* (0.10) and Groove's */
            if (w > 0 && (uint32_t)w < k)
                k = (uint32_t)w;
        }
        if (en_g_on && timed) {                  /* (0.10) Groove: cut at the next tick, so its notes land on it */
            const float s = (1.0f - g_fr) * step_len * (1.0f / 24.0f);
            if ((float)k > s)
                k = (uint32_t)s + 1u;
        }
        if (__builtin_expect(en_g_on, 0))
            g_run();
        if (timed)
            pulse_left -= (float)k;
        control(k);
        if (__builtin_expect(en_g_on, 0))
            g_lfo_chunk(k);
        if (__builtin_expect(en_g_on || s_dj || g_djw > 0.0f, 0))   /* (0.10.23: the story's too) */
            g_dj_chunk(k);
        if (!en_g_on)
            ans_tick(k);
        render_chunk(out, k, gain);
        drums_wait_step((int32_t)k);
        if (__builtin_expect(en_g_on, 0))
            g_wait_step((int32_t)k);
        if (en_g_on)
            g_samp += k;
        if (en_g_on && timed)
        {
            g_fr += (float)k * 24.0f / step_len;
            while (g_fr >= 1.0f) {
                g_fr -= 1.0f;
                g_ti++;
            }
        }
        out += 2 * k;
        n -= k;
    }
}
