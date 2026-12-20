/* SPDX-License-Identifier: MPL-2.0 */
/* (0.10.26) Synth mode: one sound across all 27 keys, for soloing live over the EP-133. Part of ui.c (included before
 * draw_main): its panel, its screens, its saves. The sound is Groove's engine with no loops (amb.h, en_synth): the Lead
 * lane alone.
 *
 *   ALGORITHM  Cutoff        SELECT or PRESETS  the sound (14, in three families)   OCT- / OCT+  the octave
 *   HOME       Tone (held: the controls card; + a key: load that slot)
 *   ENV        Envelope    LFO  Wobble    ARP  Arp    FX  Effects    GLO  Setup (twice: the modes)
 *   SEL        the sounds' list        REC  Hold        PLAY  tape stop        EDIT  Surprise me (held: undo)
 *   SEQ        Punch-in (0.10.27): a tap opens its page (knob 1 the effect, 2-4 its own), there a tap: on / off;
 *              held anywhere: on while held                                         SAVE + a key: save there
 *
 * The keys always play their own notes; Scale only lights them. */

enum { SY_TONE, SY_ENV, SY_LFO, SY_ARP, SY_FX, SY_SETUP, SY_PUNCH, SY_NSEC };   /* (0.10.27: SEQ's Punch-in) */
/* the knobs: the first nine each sound's own (kept per sound while the FM-1 is on), the rest shared */
enum { SY_CUT, SY_SHAPE, SY_RES, SY_FENV, SY_GLIDE, SY_ATT, SY_DEC, SY_SUS, SY_REL, SY_NOWN = SY_REL + 1,
       SY_LSPD = SY_NOWN, SY_LDEP, SY_LTGT, SY_LWAV, SY_APAT, SY_ARATE, SY_AOCT, SY_AGATE,
       SY_DRIVE, SY_ECHO, SY_ETIME, SY_REVERB, SY_SCALE, SY_KEY, SY_CH, SY_TEMPO, SY_NP };
static const uint8_t SY_SEC_K[SY_NSEC][4] = {
    {SY_SHAPE, SY_RES, SY_FENV, SY_GLIDE}, {SY_ATT, SY_DEC, SY_SUS, SY_REL}, {SY_LSPD, SY_LDEP, SY_LTGT, SY_LWAV},
    {SY_APAT, SY_ARATE, SY_AOCT, SY_AGATE}, {SY_DRIVE, SY_ECHO, SY_ETIME, SY_REVERB}, {SY_SCALE, SY_KEY, SY_CH, SY_TEMPO},
    {0, 0, 0, 0}};                               /* (Punch-in: its own, sy_pk) */
static const char *const SY_SEC_NAME[SY_NSEC] = {"TONE", "ENVELOPE", "WOBBLE", "ARP", "EFFECTS", "SETUP",
                                                       "PUNCH-IN"};
static const char *const SY_K_NAME[SY_NP] = {"Cutoff", "Shape", "Res", "Filter env", "Glide", "Attack", "Decay",
                                             "Sustain", "Release", "Speed", "Depth", "Target", "Wave", "Pattern",
                                             "Speed", "Octaves", "Length", "Drive", "Echo", "Echo time", "Reverb",
                                             "Scale", "Key", "MIDI ch", "Tempo"};
static const uint8_t SY_LO[SY_NP] = {[SY_AOCT] = 1, [SY_AGATE] = 5, [SY_TEMPO] = 30};
static const uint8_t SY_HI[SY_NP] = {100, 100, 100, 100, 100, 100, 100, 100, 100, 9, 100, 3, 2, EN_S_NARP - 1,
                                     EN_S_NRATE - 1, 4, 100, 100, 100, 5, 100, 9, 11, 16, 160};
/* the sounds: three families, each its colour. w: Groove's synth (0: a lead instrument, ld); mono: one note, gliding */
#define SY_NSND 14
enum { SYF_LEAD, SYF_KEYS, SYF_SWELL };
static const struct {
    const char *name;
    uint8_t fam, w, ld;
    uint8_t own[SY_NOWN];                        /* its knobs at first: Cutoff, Shape, Res, Filter env, Glide, A D S R */
} SY_SND[SY_NSND] = {
    {"Whine", SYF_LEAD, 3, 0, {60, 50, 15, 7, 25, 5, 60, 100, 28}},
    {"Saw", SYF_LEAD, 10, 0, {55, 45, 25, 33, 20, 5, 50, 80, 30}},
    {"Square", SYF_LEAD, 1, 0, {55, 0, 15, 40, 15, 3, 45, 70, 30}},
    {"Reese", SYF_LEAD, 8, 0, {50, 36, 20, 13, 30, 15, 60, 100, 25}},
    {"Slide", SYF_LEAD, 0, LEAD_SLIDE, {60, 50, 0, 0, 30, 0, 50, 100, 30}},
    {"Flute", SYF_LEAD, 0, LEAD_FLUTE, {60, 50, 0, 0, 25, 0, 50, 100, 30}},
    {"DX EP", SYF_KEYS, 5, 0, {60, 50, 10, 0, 0, 0, 70, 4, 45}},
    {"Wurli", SYF_KEYS, 6, 0, {60, 50, 15, 17, 0, 8, 62, 30, 35}},
    {"Clav", SYF_KEYS, 4, 0, {55, 67, 35, 63, 0, 0, 38, 12, 15}},
    {"Rhodes", SYF_KEYS, 0, LEAD_RHODES, {55, 50, 0, 0, 0, 0, 50, 100, 30}},
    {"Brass", SYF_SWELL, 7, 0, {50, 33, 20, 37, 0, 45, 47, 75, 32}},
    {"Choir", SYF_SWELL, 9, 0, {50, 36, 0, 0, 0, 65, 60, 100, 55}},
    {"PWM", SYF_SWELL, 2, 0, {55, 85, 15, 25, 0, 40, 60, 90, 50}},
    {"Strings", SYF_SWELL, 11, 0, {60, 50, 10, 10, 0, 70, 65, 90, 60}},
};
static const char *const SY_FAM_NAME[3] = {"Leads", "Keys", "Swells"};
static const char *const SY_FAM_PLAYS[3] = {"one note", "chords, struck", "chords, held"};
static const char *const SY_SCALE_NAME[10] = {"Off", "Major", "Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian",
                                              "Pent major", "Pent minor", "Mel minor"};
static const uint8_t SY_SCALE_MODE[10] = {0, MODE_IONIAN, MODE_AEOLIAN, MODE_DORIAN, MODE_PHRYGIAN, MODE_LYDIAN,
                                          MODE_MIXOLYDIAN, MODE_PENT_MAJ, MODE_PENT_MIN, MODE_MEL_MIN};
/* the punch-in on SEQ: Throw, Cloud (ARP's two), Filter, Glitch, Shuffle */
#define SY_NPI 5
static const char *const SY_PI_NAME[SY_NPI] = {"Throw", "Cloud", "Filter", "Glitch", "Shuffle"};
static const uint8_t SY_PI_FX[SY_NPI] = {FX_FILTER, FX_FILTER, FX_REVERSE, FX_SCATTER, FX_STUTTER};
/* (0.10.27) each one's three knobs on the Punch-in page (knob 1 picks the effect), as StoryBox's own pages have them */
static const uint8_t SY_PI_P[SY_NPI][3] = {{P_FLRES, P_FLCUT, P_FLSWEEP}, {P_FLRES, P_FLCUT, P_FLSWEEP},
                                           {P_RVMIX, P_HVSHIM, P_HVWIDTH}, {P_SCMIX, P_SCPITCH, P_SCSPREAD},
                                           {P_STMIX, P_STLEN, P_STRATE}};
static const char *const SY_PI_K[SY_NPI][3] = {{"Amount", "Tone", "Time"}, {"Amount", "Tone", "Time"},
                                              {"Depth", "Res", "Time"}, {"Amount", "Size", "Vary"},
                                              {"Amount", "Size", "Vary"}};
static const char *const SY_PI_SAYS[SY_NPI] = {"a low-pass sweep, thrown down", "a high-pass, lifting into air",
                                               "a resonant sweep", "the sound chopped and scattered",
                                               "the beat's slices shuffled"};
/* the twelve kept between visits (the rest of Synth's settings start fresh each time) */
static const uint8_t SY_PI_KEEP[12] = {P_FLRES, P_FLCUT, P_FLSWEEP, P_RVMIX, P_HVSHIM, P_HVWIDTH, P_SCMIX, P_SCPITCH,
                                       P_SCSPREAD, P_STMIX, P_STLEN, P_STRATE};
#define SY_NSLOT 8
#define SY_SLOT_B (3 + SY_NP)                    /* a slot: used, sound, octave + 8, every knob */
#define SY_UNDO 2

static struct {
    uint8_t snd, sec, list, card, hold, smode, confirm, keyused, saved, slot, pi, pi_latch, pi_on;
    int8_t oct;
    uint8_t own[SY_NSND][SY_NOWN];               /* each sound's own knobs */
    uint8_t v[SY_NP];                            /* the knobs now (the sound's own copied in) */
    uint8_t key[NKEYS];                          /* the note each key sent (+1), for its release */
    uint8_t latched[NKEYS];                      /* Hold: the keys let go whose notes still sound (+1) */
    uint8_t undo[SY_UNDO][SY_NOWN], nundo;       /* Surprise me's: the sound before each */
    uint8_t midi_on[16];                         /* (MIDI in: its notes sounding, a bit each) */
    uint8_t was_fltype, inited;
    uint32_t home_t, edit_t, seq_t, glo_t, tap_t[4];
    uint8_t ntap, pi_kept;
    int16_t pi_keep[12];                         /* (the Punch-in's knobs, between visits) */
    uint32_t sig_card;
} sy;

static int sy_card_up(void) { return sy.card; }
static void sy_card(void);
static uint16_t sy_sec_col(int s)
{
    return s == SY_TONE ? K_BELL : s == SY_ENV ? K_PULSE : s == SY_LFO ? K_PAD : s == SY_ARP ? K_BASS :
           s == SY_FX ? K_ALERT : s == SY_PUNCH ? K_PAD : K_ACC;
}
static uint16_t sy_col(void) { return sy_sec_col(sy.sec); }
static uint16_t sy_fam_col(int f) { return f == SYF_LEAD ? K_BELL : f == SYF_KEYS ? K_BASS : K_PULSE; }
static int sy_is_lead(void) { return SY_SND[sy.snd].w == 0; }   /* a lead instrument: its own shape and envelope */
static int sy_own_k(int p)                       /* (a lead instrument: only Cutoff, its tone, and Glide are its) */
{
    return !sy_is_lead() || p == SY_CUT || p == SY_GLIDE || p >= SY_NOWN;
}

/* ------------------------------------------------------------------ the sound --- */
static void sy_send(int p)                       /* a knob's value to the engine */
{
    const int v = sy.v[p];
    static const uint8_t TGT[4] = {2, 0, 1, 3}, WAV[3] = {0, 3, 4};   /* Pitch, Filter, Volume, Pan; Smooth, Square,
                                                  * Random: as Groove's LFO calls them */
    switch (p) {
    case SY_CUT:
        if (sy_is_lead()) {
            proj.par[P_LTONE] = (int16_t)v;
            en_set(P_LTONE, v);
        } else
            en_gset(EN_GL_LEAD, 1, v);
        break;
    case SY_SHAPE: en_sset(EN_S_SHAPE, v); break;
    case SY_RES: en_sset(EN_S_RES, v); break;
    case SY_FENV: en_sset(EN_S_FENV, v); break;
    case SY_GLIDE:
        en_sset(EN_S_GLIDE, v);
        proj.par[P_LGLIDE] = (int16_t)v;
        en_set(P_LGLIDE, v);
        break;
    case SY_ATT: en_sset(EN_S_ATT, v); break;
    case SY_DEC: en_sset(EN_S_DEC, v); break;
    case SY_SUS: en_sset(EN_S_SUS, v); break;
    case SY_REL: en_sset(EN_S_REL, v); break;
    case SY_LSPD: en_gset(EN_GL_LEAD, 2, v); break;
    case SY_LDEP: en_gset(EN_GL_LEAD, 3, v); break;
    case SY_LTGT: en_gset(EN_GL_LEAD, 5, TGT[v & 3]); break;
    case SY_LWAV: en_gset(EN_GL_LEAD, 4, WAV[v < 3 ? v : 0]); break;
    case SY_APAT: en_sset(EN_S_APAT, v); break;
    case SY_ARATE: en_sset(EN_S_ARATE, v); break;
    case SY_AOCT: en_sset(EN_S_AOCT, v); break;
    case SY_AGATE: en_sset(EN_S_AGATE, v); break;
    case SY_DRIVE: en_gset(EN_GL_LEAD, 10, v); break;
    case SY_ECHO: proj.par[P_ECHO] = (int16_t)v, en_set(P_ECHO, v); break;
    case SY_ETIME: proj.par[P_ETIME] = (int16_t)v, en_set(P_ETIME, v); break;
    case SY_REVERB: proj.par[P_REVERB] = (int16_t)v, en_set(P_REVERB, v); break;
    case SY_TEMPO: proj.par[P_TEMPO] = (int16_t)v, en_set(P_TEMPO, v); break;
    default: break;                              /* (Scale, Key, MIDI ch: the panel's own) */
    }
}
static void sy_send_all(void)
{
    int p;
    for (p = 0; p < SY_NP; p++)
        sy_send(p);
}
static void sy_keys_off(void)                    /* every note let go: the keys, Hold's, MIDI's */
{
    int i;
    for (i = 0; i < NKEYS; i++) {
        if (sy.key[i])
            en_gnote(EN_GL_LEAD, sy.key[i] - 1, 0, 0);
        if (sy.latched[i] && sy.latched[i] != sy.key[i])
            en_gnote(EN_GL_LEAD, sy.latched[i] - 1, 0, 0);
        sy.key[i] = sy.latched[i] = 0;
    }
    for (i = 0; i < 128; i++)
        if (sy.midi_on[i >> 3] >> (i & 7) & 1u)
            en_gnote(EN_GL_LEAD, i, 0, 0);
    for (i = 0; i < 16; i++)
        sy.midi_on[i] = 0;
}
static void sy_engine(void)                      /* the sound's engine: a synth, or a lead instrument; one note or chords */
{
    const int s = sy.snd;
    if (SY_SND[s].ld) {
        proj.par[P_LSOUND] = SY_SND[s].ld;
        en_set(P_LSOUND, SY_SND[s].ld);
    }
    en_gset(EN_GL_LEAD, 0, SY_SND[s].w);
    en_sset(EN_S_MONO, SY_SND[s].fam == SYF_LEAD);
}
static void sy_sound(int s)                      /* a sound picked: its own knobs back, its engine */
{
    int p;
    s = s < 0 ? 0 : s >= SY_NSND ? SY_NSND - 1 : s;
    sy_keys_off();
    for (p = 0; p < SY_NOWN; p++)                /* (the last sound's kept) */
        sy.own[sy.snd][p] = sy.v[p];
    sy.snd = (uint8_t)s;
    for (p = 0; p < SY_NOWN; p++)
        sy.v[p] = sy.own[s][p];
    sy_engine();
    for (p = 0; p < SY_NOWN; p++)
        sy_send(p);
    sy.nundo = 0;
}

/* ------------------------------------------------------------------ the knobs --- */
static int sy_kp(int i) { return SY_SEC_K[sy.sec < SY_NSEC ? sy.sec : 0][i & 3]; }
static int sy_pk(int i) { return SY_PI_P[sy.pi < SY_NPI ? sy.pi : 0][(i - 1) % 3]; }   /* Punch-in's knobs 2-4 */
static int sy_kget(int i)
{
    const int p = sy_kp(i);
    if (sy.sec == SY_PUNCH)
        return i == 0 ? sy.pi : knob_get(sy_pk(i));
    if (p == SY_TEMPO && en_s_bpm)
        return en_s_bpm;
    return sy.v[p];
}
static void sy_krange(int i, int *lo, int *hi)
{
    const int p = sy_kp(i);
    if (sy.sec == SY_PUNCH) {
        if (i == 0)
            *lo = 0, *hi = SY_NPI - 1;
        else
            knob_range(sy_pk(i), lo, hi);
        return;
    }
    *lo = SY_LO[p];
    *hi = SY_HI[p];
}
static void sy_pi(int on);
static void sy_knobs(void);
static void sy_kset(int i, int v)
{
    const int p = sy_kp(i);
    if (sy.sec == SY_PUNCH) {
        if (i) {
            knob_set(sy_pk(i), v);
            return;
        }
        v = v < 0 ? 0 : v >= SY_NPI ? SY_NPI - 1 : v;
        if (v != sy.pi) {                        /* another effect: if one is on, the new one takes its place */
            const int on = sy.pi_on;
            if (on)
                sy_pi(0);
            sy.pi = (uint8_t)v;
            if (on)
                sy_pi(1);
            sy_knobs();
        }
        return;
    }
    v = v < SY_LO[p] ? SY_LO[p] : v > SY_HI[p] ? SY_HI[p] : v;
    if (p == SY_TEMPO && en_s_bpm)
        return;                                  /* (following the clock: its tempo) */
    if (sy.v[p] == v)
        return;
    sy.v[p] = (uint8_t)v;
    sy_send(p);
}
static void sy_ktext(int i, char *b)
{
    static const char *const LSPD[10] = {"Free", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/8T", "1/16",
                                         "1/16T"};
    static const char *const TGT[4] = {"Pitch", "Filter", "Volume", "Pan"}, *const WAV[3] = {"Smooth", "Square", "Random"};
    static const char *const PAT[EN_S_NARP] = {"Off", "Up", "Down", "Up-down", "Random"};
    static const char *const RATE[EN_S_NRATE] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
    const int p = sy_kp(i), v = sy_kget(i);
    const char *s = 0;
    if (sy.sec == SY_PUNCH) {
        if (i == 0)
            cpy(b, SY_PI_NAME[v < SY_NPI ? v : 0]);
        else
            knob_text(sy_pk(i), b);
        return;
    }
    if (!sy_own_k(p))
        s = "-";
    else if (p == SY_LSPD)
        s = LSPD[v < 10 ? v : 0];
    else if (p == SY_LTGT)
        s = TGT[v & 3];
    else if (p == SY_LWAV)
        s = WAV[v < 3 ? v : 0];
    else if (p == SY_APAT)
        s = PAT[v < EN_S_NARP ? v : 0];
    else if (p == SY_ARATE)
        s = RATE[v < EN_S_NRATE ? v : 0];
    else if (p == SY_ETIME) {
        en_param_text(P_ETIME, v, b);
        return;
    } else if (p == SY_SCALE)
        s = SY_SCALE_NAME[v < 10 ? v : 0];
    else if (p == SY_KEY)
        s = EN_NOTE_NAME[v % 12];
    else if (p == SY_CH && !v)
        s = "All";
    if (s) {
        cpy(b, s);
        return;
    }
    itoa_u((uint32_t)v, b);
}
static void sy_knobs(void)                       /* the knobs' names: the section's */
{
    int i;
    for (i = 0; i < 4; i++)
        KNOB_LABEL[V_SYNTH][i] = sy.sec == SY_PUNCH ? (i ? SY_PI_K[sy.pi < SY_NPI ? sy.pi : 0][i - 1] : "Effect")
                                                    : SY_K_NAME[sy_kp(i)];
}
static void sy_section(int s)
{
    sy.sec = (uint8_t)s;
    sy.list = 0;
    sy_knobs();
    say(SY_SEC_NAME[s], s == SY_SETUP ? "EDIT: TAP THE TEMPO" : s == SY_PUNCH ? "TAP SEQ: ON / OFF" : 0);
}

/* ------------------------------------------------------------------ the saves --- */
/* eight slots, on the white keys F3 .. F4 (as Groove's): SAVE + a key saves the sound there (a second press replaces
 * another), HOME + a key loads it. All eight in one store object */
static int sy_slots_load(uint8_t *b)            /* all eight from the store (not kept in RAM: the FM-1 has
                                                  * little to spare); 0: none saved yet */
{
    const int n = plat_store_load(OBJ_SY, b, 4 + SY_NSLOT * SY_SLOT_B);
    return n >= 4 + SY_NSLOT * SY_SLOT_B && b[0] == 'S' && b[1] == 'Y' && b[2] == 'N' && b[3] == (uint8_t)SY_NP;
}
static void sy_slots_read(void)                  /* which are saved */
{
    uint8_t b[4 + SY_NSLOT * SY_SLOT_B];
    int k;
    sy.saved = 0;
    if (!sy_slots_load(b))
        return;
    for (k = 0; k < SY_NSLOT; k++)
        if (b[4 + k * SY_SLOT_B] == 1)
            sy.saved |= (uint8_t)(1u << k);
}
static void sy_slot_key(int slot)
{
    static const char *const NUM[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
    const int saved = sy.saved >> slot & 1u;
    uint8_t b[4 + SY_NSLOT * SY_SLOT_B], *const sl = b + 4 + slot * SY_SLOT_B;
    int p;
    sy.keyused = 1;
    if (sy.smode == 1) {                         /* SAVE held */
        if (saved && sy.slot != slot + 1 && sy.confirm != slot + 1) {
            sy.confirm = (uint8_t)(slot + 1);
            say(NUM[slot], "HAS A SOUND: PRESS AGAIN TO REPLACE");
            return;
        }
        sy.confirm = 0;
        if (!sy_slots_load(b)) {                 /* (the first save: the rest empty) */
            for (p = 0; p < (int)sizeof b; p++)
                b[p] = 0;
            b[0] = 'S', b[1] = 'Y', b[2] = 'N', b[3] = (uint8_t)SY_NP;
        }
        sl[0] = 1, sl[1] = sy.snd, sl[2] = (uint8_t)(sy.oct + 8);
        for (p = 0; p < SY_NP; p++)
            sl[3 + p] = sy.v[p];
        if (plat_store_save(OBJ_SY, b, sizeof b) == 0) {
            sy.saved |= (uint8_t)(1u << slot);
            sy.slot = (uint8_t)(slot + 1);
            say(NUM[slot], "SAVED");
        } else {
            say(NUM[slot], "COULDN'T SAVE");
        }
    } else {                                     /* HOME held */
        if (!saved || !sy_slots_load(b)) {
            say(NUM[slot], "EMPTY");
            return;
        }
        sy.confirm = 0;
        sy_sound(sl[1] < SY_NSND ? sl[1] : 0);
        sy.oct = (int8_t)(sl[2] - 8);
        sy.oct = sy.oct < -3 ? -3 : sy.oct > 3 ? 3 : sy.oct;
        for (p = 0; p < SY_NP; p++) {
            int v = sl[3 + p];
            v = v < SY_LO[p] ? SY_LO[p] : v > SY_HI[p] ? SY_HI[p] : v;
            sy.v[p] = (uint8_t)v;
        }
        sy_send_all();
        sy.slot = (uint8_t)(slot + 1);
        say(NUM[slot], SY_SND[sy.snd].name);
    }
}

/* ------------------------------------------------------------- in and out --- */
static void sy_enter(void)
{
    int i, p;
    if (!sy.inited) {                            /* the first time: every sound as it begins; Whine; the rest's */
        static const uint8_t SH[SY_NP - SY_NOWN] = {7, 0, 0, 0, 0, 3, 1, 60, 0, 25, 3, 30, 0, 0, 0, 100};
        sy.inited = 1;
        for (i = 0; i < SY_NSND; i++)
            for (p = 0; p < SY_NOWN; p++)
                sy.own[i][p] = SY_SND[i].own[p];
        for (p = 0; p < SY_NOWN; p++)
            sy.v[p] = sy.own[0][p];
        for (p = SY_NOWN; p < SY_NP; p++)
            sy.v[p] = SH[p - SY_NOWN];
        sy.snd = 0;
    }
    if (ui.lead)
        for (i = 0; i < NKEYS; i++)
            if (ui.keys >> i & 1u)
                en_lead_off(53 + i);
    ui.fx_held = ui.fx_latch = 0;
    ui.fx_back = 0;
    en_fx(0);
    sy.pi_on = sy.pi_latch = 0;
    ui.g_was = en_playing;
    for (p = 0; p < P_NPARAMS; p++)              /* its own settings, as Groove's: the story's put aside (in Groove's
                                                  * place for it: the two are never on at once) */
        g_story[p] = proj.par[p];
    {                                            /* the rest at their starts; Synth's own knobs then sent over them */
        int16_t own[P_NPARAMS];
        static const int16_t OWN[][2] = {
            {P_ROOT, 0}, {P_MODE, 0}, {P_TENSION, 0}, {P_MOTION, 0}, {P_SURF, 0}, {P_ENERGY, 50},
            {P_PAD, 0}, {P_BELLS, 0}, {P_BASS, 0}, {P_PULSE, 0}, {P_SHIMMER, 0}, {P_MECHO, 0}, {P_DRIVE, 0},
            {P_CRUSH, 0}, {P_SIZE, 55}, {P_SWELL, 30}, {P_LLEVEL, 70}, {P_LOCT, 0}, {P_SWING, 0}};
        for (p = 0; p < P_NPARAMS; p++)
            own[p] = en_param_info(p)->def;
        for (p = 0; p < (int)(sizeof OWN / sizeof OWN[0]); p++)
            own[OWN[p][0]] = OWN[p][1];
        if (sy.pi_kept)                          /* (0.10.27) the Punch-in's knobs as last left */
            for (p = 0; p < 12; p++)
                own[SY_PI_KEEP[p]] = sy.pi_keep[p];
        g_apply(own);
    }
    sy.was_fltype = (uint8_t)proj.par[P_FLTYPE];
    ui.synth = 1;
    sy_slots_read();
    en_groove(1);
    en_synth(1);
    en_gset(EN_GL_LEAD, 8, 50);                  /* (the lane's own sends as they are: the Effects knobs are the whole
                                                  * sound's) */
    en_gset(EN_GL_LEAD, 9, 50);
    sy_engine();
    sy_send_all();
    ui.key_held |= ui.keys;
    sy.list = sy.card = 0;
    sy_knobs();
    set_view(V_SYNTH);
    say("SYNTH", SY_SND[sy.snd].name);
}
static void sy_leave(void)
{
    int p, l = EN_GL_LEAD;
    sy_keys_off();
    sy.hold = 0;
    for (p = 0; p < SY_NOWN; p++)
        sy.own[sy.snd][p] = sy.v[p];
    ui.synth = 0;
    sy.card = 0;
    ui.fx_held = ui.fx_latch = 0;
    ui.fx_back = 0;
    en_fx(0);
    en_synth(0);
    en_groove(0);
    for (p = 0; p < 12; p++)
        sy.pi_keep[p] = proj.par[SY_PI_KEEP[p]];
    sy.pi_kept = 1;
    g_apply(g_story);
    proj.par[P_FLTYPE] = sy.was_fltype;
    en_set(P_FLTYPE, sy.was_fltype);
    /* Groove's Lead lane as Groove left it */
    en_gset(l, 0, ui.gsyn[l]), en_gset(l, 1, ui.gcut[l]);
    en_gset(l, 2, ui.glr[l]), en_gset(l, 3, ui.gla[l]), en_gset(l, 4, ui.gls[l]), en_gset(l, 5, ui.glt[l]);
    for (p = 0; p < 4; p++)
        en_gset(l, 8 + p, ui.gfx[l][p]);
    if (!ui.g_was)
        en_play(0);
    set_view(V_STORY);
}

/* --------------------------------------------------------------- the panel --- */
static void sy_note(int note, int on)
{
    en_gnote(EN_GL_LEAD, note, on ? 100 : 0, on);
}
static void sy_hold_off(void)                    /* Hold let go: what it held, released */
{
    int i;
    for (i = 0; i < NKEYS; i++)
        if (sy.latched[i]) {
            if (!sy.key[i])
                sy_note(sy.latched[i] - 1, 0);
            sy.latched[i] = 0;
        }
}
static uint32_t sy_rng = 0x2545F491u;
static void sy_surprise(void)                    /* EDIT: the sound's own knobs nudged to a neighbour */
{
    int p, k;
    if (sy.nundo == SY_UNDO) {
        for (k = 1; k < SY_UNDO; k++)
            for (p = 0; p < SY_NOWN; p++)
                sy.undo[k - 1][p] = sy.undo[k][p];
        sy.nundo--;
    }
    for (p = 0; p < SY_NOWN; p++)
        sy.undo[sy.nundo][p] = sy.v[p];
    sy.nundo++;
    for (p = 0; p < SY_NOWN; p++) {
        int v;
        if (p == SY_GLIDE && SY_SND[sy.snd].fam != SYF_LEAD)
            continue;
        if (!sy_own_k(p))
            continue;
        sy_rng = sy_rng * 1664525u + 1013904223u + plat_ms();
        v = (int)sy.v[p] + (int)((sy_rng >> 16) % 37u) - 18;
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        sy.v[p] = (uint8_t)v;
        sy_send(p);
    }
    say("SURPRISE", "HOLD EDIT: UNDO");
}
static void sy_undo(void)
{
    int p;
    if (!sy.nundo) {
        say("UNDO", "NOTHING TO UNDO");
        return;
    }
    sy.nundo--;
    for (p = 0; p < SY_NOWN; p++) {
        sy.v[p] = sy.undo[sy.nundo][p];
        sy_send(p);
    }
    say("UNDO", "THE SOUND BEFORE");
}
static void sy_tap(uint32_t now)                 /* EDIT on Setup: the tempo, tapped */
{
    int i;
    if (sy.ntap && now - sy.tap_t[sy.ntap - 1] > 2000u)
        sy.ntap = 0;
    if (sy.ntap == 4) {
        for (i = 1; i < 4; i++)
            sy.tap_t[i - 1] = sy.tap_t[i];
        sy.ntap = 3;
    }
    sy.tap_t[sy.ntap++] = now;
    if (en_s_bpm) {
        say("TEMPO", "FOLLOWING THE CLOCK");
        return;
    }
    if (sy.ntap >= 2) {
        const uint32_t d = (sy.tap_t[sy.ntap - 1] - sy.tap_t[0]) / (uint32_t)(sy.ntap - 1);
        char t[8];
        int b = d ? (int)((60000u + d / 2u) / d) : 0;
        b = b < 30 ? 30 : b > 160 ? 160 : b;
        sy.v[SY_TEMPO] = (uint8_t)b;
        sy_send(SY_TEMPO);
        itoa_u((uint32_t)b, t);
        say("TEMPO", t);
    } else
        say("TAP", "AGAIN");
}
static void sy_pi(int on)                        /* the punch-in on or off */
{
    const int k = sy.pi < SY_NPI ? sy.pi : 0;
    if (on && SY_PI_FX[k] == FX_FILTER) {
        const int t = k == 1;
        if (proj.par[P_FLTYPE] != t) {
            proj.par[P_FLTYPE] = (int16_t)t;
            en_set(P_FLTYPE, t);
        }
    }
    sy.pi_on = (uint8_t)on;
    en_fx(on ? 1u << SY_PI_FX[k] : 0u);
}
static void sy_input(uint32_t btn, uint32_t keys)
{
    const uint32_t ch = btn ^ ui.btn, kc = keys ^ ui.keys, now = plat_ms();
    uint32_t i;
    int32_t e;
    const uint32_t keys_before = ui.keys;
    ui.btn = btn;
    ui.keys = keys;
    for (i = 0; i < NB; i++) {
        const uint32_t m = 1u << i;
        const int down = (btn & m) != 0;
        if (!(ch & m))
            continue;
        if (ui.btn_used & m) {
            if (!down)
                ui.btn_used &= ~m;
            continue;
        }
        switch (i) {
        case B_HOME:                             /* tap: Tone; held: the card; + a key: load */
            if (down) {
                sy.home_t = now;
                sy.smode = 2;
                sy.keyused = 0;
                sy.confirm = 0;
            } else {
                sy.smode = 0;
                if (sy.card) {
                    int b;
                    sy.card = 0;
                    for (b = 0; b < 4; b++)
                        ui.sig[b] ^= 0x5A5A5A5Au;
                } else if (!sy.keyused)
                    sy_section(SY_TONE);
            }
            break;
        case B_SAVE:
            if (down) {
                sy.smode = 1;
                sy.confirm = 0;
                say("SAVE", "PRESS A KEY: F3 .. F4");
            } else if (sy.smode == 1)
                sy.smode = 0;
            break;
        case B_ENV: if (down) sy_section(SY_ENV); break;
        case B_LFO: if (down) sy_section(SY_LFO); break;
        case B_ARP: if (down) sy_section(SY_ARP); break;
        case B_FX: if (down) sy_section(SY_FX); break;
        case B_GLO:                              /* once: Setup; twice: the modes */
            if (down) {
                if (now - sy.glo_t < 450u) {
                    sy.glo_t = 0;
                    sy_keys_off();
                    pick_open(3);
                    return;
                }
                sy.glo_t = now;
                sy_section(SY_SETUP);
            }
            break;
        case B_SEL:
            if (down) {
                sy.list = (uint8_t)!sy.list;
                say(sy.list ? "SOUNDS" : SY_SEC_NAME[sy.sec], sy.list ? "TURN SELECT TO PICK ONE" : 0);
            }
            break;
        case B_EDIT:                             /* tap: Surprise me; held: undo (Setup: tap the tempo) */
            if (down) {
                sy.edit_t = now;
                if (sy.sec == SY_SETUP)
                    sy_tap(now);
            } else if (sy.sec != SY_SETUP) {
                if (now - sy.edit_t >= 600u)
                    sy_undo();
                else
                    sy_surprise();
            }
            break;
        case B_REC:                              /* Hold */
            if (down) {
                sy.hold = (uint8_t)!sy.hold;
                if (!sy.hold)
                    sy_hold_off();
                say("HOLD", sy.hold ? "ON: NOTES KEEP SOUNDING" : "OFF");
            }
            break;
        case B_PLAY:
            if (down) {
                const int go = !en_playing || en_winding_down;
                en_play_tape(go);
                say(go ? "PLAY" : "TAPE STOP", go ? 0 : "A KEY PLAYS AGAIN");
            }
            break;
        case B_SEQ:                              /* (0.10.27) the Punch-in: held, on while held (any page); a tap opens
                                                  * its page, and there turns it on (latched) or off */
            if (down) {
                sy.seq_t = now;
                if (sy.pi_latch) {               /* latched: off */
                    sy.pi_latch = 0;
                    sy_pi(0);
                    sy.seq_t = 0;
                    if (sy.sec != SY_PUNCH)
                        sy_section(SY_PUNCH);
                    say(SY_PI_NAME[sy.pi], "OFF");
                    break;
                }
                sy_pi(1);
            } else if (sy.seq_t) {
                const int tap = now - sy.seq_t < 300u;
                sy.seq_t = 0;
                if (tap && sy.sec == SY_PUNCH) {  /* on its page: a tap latches it */
                    sy.pi_latch = 1;
                    say(SY_PI_NAME[sy.pi], "ON: TAP SEQ FOR OFF");
                } else {
                    sy_pi(0);
                    if (tap)
                        sy_section(SY_PUNCH);
                }
            }
            break;
        case B_OCTDN: case B_OCTUP:
            if (down) {
                char t[4];
                int o = sy.oct + (i == B_OCTUP ? 1 : -1);
                o = o < -3 ? -3 : o > 3 ? 3 : o;
                for (e = 0; e < NKEYS; e++)      /* (the keys down: let go, so none hangs) */
                    if (sy.key[e] && !sy.hold) {
                        sy_note(sy.key[e] - 1, 0);
                        sy.key[e] = 0;
                    }
                sy.oct = (int8_t)o;
                t[0] = o < 0 ? '-' : '+';
                t[1] = (char)('0' + (o < 0 ? -o : o));
                t[2] = 0;
                say("OCTAVE", t);
            }
            break;
        default:
            break;
        }
    }
    if ((btn >> B_HOME & 1u) && !sy.keyused && !sy.card && now - sy.home_t >= 450u)
        sy.card = 1, sy.sig_card = 0;
    for (i = 0; i < NKEYS; i++) {
        const uint32_t m = 1u << i;
        if (!(kc & m))
            continue;
        if (ui.key_held & m) {
            if (!(keys & m))
                ui.key_held &= ~m;
            continue;
        }
        if (!(keys & m)) {                       /* let go */
            if (sy.key[i]) {
                if (sy.hold)
                    sy.latched[i] = sy.key[i];
                else
                    sy_note(sy.key[i] - 1, 0);
                sy.key[i] = 0;
            }
            continue;
        }
        if (sy.smode) {                          /* SAVE or HOME held: the slots */
            const int sl = g_slot_of((int)i);
            if (sl >= 0)
                sy_slot_key(sl);
            continue;
        }
        {
            int n = 53 + (int)i + 12 * sy.oct, k;
            n = n < 12 ? 12 : n > 120 ? 120 : n;
            if (sy.hold && !(keys_before & ~ui.key_held)) {   /* Hold: a new chord lets the held one go */
                for (k = 0; k < NKEYS; k++)
                    if (sy.latched[k]) {
                        sy_note(sy.latched[k] - 1, 0);
                        sy.latched[k] = 0;
                    }
            }
            if (sy.latched[i]) {                 /* (this key's note, still held: again) */
                sy_note(sy.latched[i] - 1, 0);
                sy.latched[i] = 0;
            }
            sy.key[i] = (uint8_t)(n + 1);
            sy_note(n, 1);
        }
    }
    for (i = 0; i < 4; i++)
        if ((e = enc_in(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, K_SY0 + (int)i, e);
            ui.touched = (int8_t)i;
            ui.touch_until = now + 1200u;
        }
    if ((e = enc_in(EN_SELECT)) == 0)            /* (0.10.27) SELECT, or PRESETS: the sound */
        e = enc_in(EN_PRESET);
    else
        (void)enc_in(EN_PRESET);
    if (e != 0) {
        int s = sy.snd + (e > 0 ? 1 : -1);
        s = s < 0 ? 0 : s >= SY_NSND ? SY_NSND - 1 : s;
        if (s != sy.snd) {
            sy_sound(s);
            sy.slot = 0;
        }
        say(SY_SND[sy.snd].name, SY_FAM_PLAYS[SY_SND[sy.snd].fam]);
    }
    if ((e = enc_in(EN_ALGO)) != 0) {            /* ALGORITHM: Cutoff */
        int v = sy.v[SY_CUT] + (int)accel(EN_ALGO, e, 100);
        char t[8];
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        sy.v[SY_CUT] = (uint8_t)v;
        sy_send(SY_CUT);
        itoa_u((uint32_t)v, t);
        say("CUTOFF", t);
    }
    if (btn || keys || ch || kc)
        ui.act_t = now;
}
static void sy_midi(uint32_t st, uint32_t n, uint32_t v)   /* MIDI in: notes on its channel (MIDI ch; 0 all) play it */
{
    const uint32_t c = st & 15u, t = st & 0xF0u;
    if (t != 0x90u && t != 0x80u)
        return;
    if (sy.v[SY_CH] && c + 1u != sy.v[SY_CH])
        return;
    n &= 127u;
    if (t == 0x90u && v) {
        if (sy.midi_on[n >> 3] >> (n & 7) & 1u)
            en_gnote(EN_GL_LEAD, (int)n, 0, 0);
        sy.midi_on[n >> 3] |= (uint8_t)(1u << (n & 7));
        en_gnote(EN_GL_LEAD, (int)n, (int)v, 1);
    } else if (sy.midi_on[n >> 3] >> (n & 7) & 1u) {
        sy.midi_on[n >> 3] &= (uint8_t)~(1u << (n & 7));
        en_gnote(EN_GL_LEAD, (int)n, 0, 0);
    }
}

/* ------------------------------------------------------------------ the lights --- */
static void sy_leds(void)
{
    static const uint8_t SEC_B[SY_NSEC] = {B_HOME, B_ENV, B_LFO, B_ARP, B_FX, B_GLO, B_SEQ};
    uint32_t b = 1u << SEC_B[sy.sec], k = 0, km = 0, kd, i, db;
    const uint32_t play = 1u << B_PLAY;
    if (en_playing && !en_winding_down)
        b |= play;
    if (sy.hold)
        b |= 1u << B_REC;
    if (sy.pi_on)
        b |= 1u << B_SEQ;
    if (sy.list)
        b |= 1u << B_SEL;
    b |= ui.btn & ~play;
    kd = (1u << NKEYS) - 1u;
    if (sy.smode) {                              /* SAVE or HOME held: the slots, saved bright, empty dim, this one
                                                  * blinking */
        const int blink = (int)(plat_ms() / 250u & 1u);
        kd = 0;
        for (i = 0; i < SY_NSLOT; i++) {
            const uint32_t m = 1u << G_SLOT_KEY[i];
            if (sy.slot == i + 1)
                k |= blink ? m : 0u, kd |= blink ? 0u : m;
            else if (sy.saved >> i & 1u)
                k |= m;
            else
                kd |= m;
        }
    } else {
        if (sy.v[SY_SCALE]) {                    /* Scale: its notes brighter, the root brightest */
            const uint32_t pool = EN_MODE_POOL[SY_SCALE_MODE[sy.v[SY_SCALE] < 10 ? sy.v[SY_SCALE] : 1]];
            const int root = sy.v[SY_KEY] % 12;
            for (i = 0; i < NKEYS; i++) {
                const int pc = (int)((5u + i) % 12u), rel = (pc - root + 12) % 12;
                if (rel == 0)
                    k |= 1u << i;
                else if (pool >> rel & 1u)
                    km |= 1u << i;
            }
        }
        for (i = 0; i < NKEYS; i++)
            if (sy.key[i] || sy.latched[i])
                k |= 1u << i;
        km &= ~k;
        kd &= ~(k | km);
    }
    if (!proj.leds)
        b = k = km = kd = 0;
    db = proj.leds ? ((1u << NB) - 1u) & ~b : 0u;
    b = (b & ~play) | (b & play ? LED_PLAY_GREEN : 0u);
    db = (db & ~play) | (db & play ? LED_PLAY_GREEN : 0u);
    plat_lights(b, k, db, kd, proj.leds ? 1 : 0);
    plat_lights_mid(0, km);
}

/* ----------------------------------------------------------------- the screen --- */
static int sy_tempo_now(void) { return en_s_bpm ? en_s_bpm : sy.v[SY_TEMPO]; }
static void sy_head(void)                        /* the section's name in its colour; EXT and the tempo; the battery */
{
    char t[16];
    uint32_t h;
    int32_t x;
    const uint32_t gt = en_g_tick, bt = gt % EN_GPPQ;
    const int blink = en_playing && !en_winding_down ? (bt < EN_GPPQ / 5u ? 1 : 0) + 1 : 0;
    if (sy.card)
        return;
    h = hash(hash(hash(2166136261u, (uint32_t)sy.sec | (uint32_t)sy.list << 4 | 7u << 8), (uint32_t)(batt() + 1)),
             (uint32_t)sy_tempo_now() | (uint32_t)(en_s_bpm != 0) << 8 | (uint32_t)blink << 9 | (uint32_t)sy_col() << 12);
    if (h == ui.sig[3])
        return;
    ui.sig[3] = h;
    cv_begin(240, HDR_H, K_BG);
    cv_text(8, 1, &FONT_XS, sy.list ? "SOUNDS" : SY_SEC_NAME[sy.sec], sy.list ? K_TEXT : sy_col());
    x = 240 - 8 - BATT_W - 8;
    itoa_u((uint32_t)sy_tempo_now(), t);
    x -= text_w(&FONT_XS, t);
    cv_text(x, 1, &FONT_XS, t, en_s_bpm ? K_TEXT : K_DIM);
    if (en_s_bpm) {
        x -= text_w(&FONT_XS, "EXT") + 5;
        cv_text(x, 1, &FONT_XS, "EXT", K_PAD);
    } else {
        x -= text_w(&FONT_XS, "BPM") + 5;
        cv_text(x, 1, &FONT_XS, "BPM", K_LINE);
    }
    if (blink)
        cv_round(x - 14, 3, 9, 9, 5, blink == 2 ? K_TEXT : K_LINE);
    if (batt() >= 0)
        draw_batt(240 - 8 - BATT_W, batt());
    cv_blit(0, HDR_Y);
}
static void sy_bar(void)                         /* the sound's name, its family, the scale; SYNTH */
{
    const int msg = plat_ms() < ui.msg_until;
    uint32_t h;
    if (sy.card)
        return;
    h = hash(hash(2166136261u, (uint32_t)msg | (uint32_t)sy.snd << 1 | (uint32_t)sy.v[SY_SCALE] << 8 |
                                   (uint32_t)sy.v[SY_KEY] << 12 | (uint32_t)sy.hold << 16 | (uint32_t)sy.pi_latch << 17 | 3u << 20),
             msg ? ((uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]) ^ ui.msg_until : 0u);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, BAR_H, K_BG);
    cv_rect(0, 0, 240, 1, K_LINE);
    {
        const char *box = "SYNTH";
        const int32_t bw = text_w(&FONT_XS, box) + 12;
        cv_round(236 - bw, 3, bw, 16, 4, K_BELL);
        cv_round(237 - bw, 4, bw - 2, 14, 3, K_BG);
        text_c(236 - bw / 2, 4, &FONT_XS, box, K_BELL);
    }
    if (msg) {
        int32_t x = cv_text(8, 4, &FONT_XS, ui.msg[0], K_TEXT);
        cv_text(x + 6, 4, &FONT_XS, ui.msg[1], ui.msg_alert ? K_ALERT : K_ACC);
    } else {
        int32_t x = cv_text(8, 4, &FONT_XS, SY_SND[sy.snd].name, sy_fam_col(SY_SND[sy.snd].fam));
        x = cv_text(x + 6, 4, &FONT_XS, SY_FAM_PLAYS[SY_SND[sy.snd].fam], K_DIM);
        if (sy.hold)
            x = cv_text(x + 6, 4, &FONT_XS, "HOLD", K_ACC);
        if (sy.v[SY_SCALE] && x < 150) {
            char t[24];
            cpy(t, EN_NOTE_NAME[sy.v[SY_KEY] % 12]);
            cv_text(x + 6, 4, &FONT_XS, t, K_ACC);
        }
    }
    cv_blit(0, BAR_Y);
}

/* the pictures: Tone the filter's curve over the wave, its cutoff marked; Envelope its shape; Wobble the LFO's wave,
 * moving; Arp its steps, lit in time; Effects the echo's taps fading; Setup the tempo, the scale; SEL the sounds */
static void sy_wave(int32_t y0, int32_t h, uint16_t c)   /* the sound's wave, faint, behind */
{
    const int w = SY_SND[sy.snd].w;
    int32_t x, py = -1;
    for (x = 0; x < 240; x += 2) {
        const float ph = (float)(x % 48) / 48.0f, sh = (float)sy.v[SY_SHAPE] * 0.01f;
        float v;
        if (w == 1 || w == 2 || w == 4)            /* (Square, PWM, Clav) */
            v = ph < 0.5f - 0.42f * (w == 2 ? 0.0f : sh) ? 1.0f : -1.0f;
        else if (w == 0 || w == 5 || w == 6)      /* (a lead instrument, DX EP, Wurli) */
            v = fm_sinf(FM_TWO_PI * ph);
        else
            v = 2.0f * ph - 1.0f;
        {
            const int32_t y = y0 + h / 2 - (int32_t)(v * (float)(h / 2 - 4));
            if (py >= 0)
                cv_line(x - 2, py, x, y, c);
            py = y;
        }
    }
}
static void sy_pic_tone(void)
{
    const uint16_t c = K_BELL;
    const float cut = (float)sy.v[SY_CUT] * 0.01f, res = sy_own_k(SY_RES) ? (float)sy.v[SY_RES] * 0.01f : 0.0f;
    const int32_t xc = 12 + (int32_t)(cut * 210.0f), base = 40;
    int32_t x, py = -1;
    sy_wave(56, 76, mix(K_BG, c, 4));
    for (x = 0; x < 240; x++) {                  /* a low-pass: flat, its peak at the cutoff, then falling */
        const float d = (float)(x - xc) / 30.0f;
        float g = d < 0.0f ? 0.0f : -d * 26.0f;
        g += res * 30.0f * fm_expf(-d * d * 3.0f);
        {
            int32_t y = base - (int32_t)g;
            y = y < 4 ? 4 : y > 138 ? 138 : y;
            if (py >= 0) {
                cv_line(x - 1, py, x, y, c);
                cv_line(x - 1, py + 1, x, y + 1, c);
            }
            py = y;
        }
    }
    cv_rect(xc, 4, 1, 136, K_ACC);
    cv_text(xc + 4 > 160 ? xc - 74 : xc + 4, 4, &FONT_XS, "ALGO: cutoff", K_ACC);
}
static void sy_pic_env(void)
{
    const uint16_t c = K_PULSE;
    const float a = (float)sy.v[SY_ATT] * 0.01f, d = (float)sy.v[SY_DEC] * 0.01f, s = (float)sy.v[SY_SUS] * 0.01f,
                r = (float)sy.v[SY_REL] * 0.01f;
    const int32_t y0 = 130, top = 16, x0 = 10, xa = x0 + 4 + (int32_t)(a * 60.0f), xd = xa + 4 + (int32_t)(d * 60.0f),
                  xs = xd + 40, xr = xs + 4 + (int32_t)(r * 66.0f), ys = y0 - (int32_t)(s * (float)(y0 - top));
    if (!sy_own_k(SY_ATT)) {
        text_c(120, 60, &FONT_XS, "this sound shapes itself", K_DIM);
        return;
    }
    cv_rect(0, y0 + 1, 240, 1, K_LINE);
    cv_line(x0, y0, xa, top, c), cv_line(x0, y0 - 1, xa, top - 1, c);
    cv_line(xa, top, xd, ys, c), cv_line(xa, top - 1, xd, ys - 1, c);
    cv_line(xd, ys, xs, ys, c), cv_line(xd, ys - 1, xs, ys - 1, c);
    cv_line(xs, ys, xr, y0, c), cv_line(xs, ys - 1, xr, y0 - 1, c);
    cv_text(x0, y0 - 14, &FONT_XS, "A", K_DIM);
    cv_text(xa + 2, y0 - 14, &FONT_XS, "D", K_DIM);
    cv_text(xd + 14, y0 - 14, &FONT_XS, "S", K_DIM);
    cv_text(xs + 6, y0 - 14, &FONT_XS, "R", K_DIM);
}
static void sy_pic_lfo(void)
{
    static const uint16_t TK[10] = {0, 1536, 768, 384, 192, 96, 48, 32, 24, 16};
    const uint16_t c = K_PAD;
    const int wav = sy.v[SY_LWAV], spd = sy.v[SY_LSPD];
    const float dep = (float)sy.v[SY_LDEP] * 0.01f;
    const float P = spd ? (float)TK[spd] : 600.0f, ph0 = spd ? (float)(en_g_tick % TK[spd]) / P : (float)(plat_ms() % 7000u) / 7000.0f;
    int32_t x, py = -1;
    static const char *const TGT[4] = {"moves the pitch", "moves the filter", "moves the volume", "moves the pan"};
    for (x = 0; x < 240; x += 2) {
        float ph = (float)x / 120.0f, v;
        ph -= (float)(int)ph;
        v = wav == 1 ? (ph < 0.5f ? 1.0f : -1.0f) : wav == 2 ? fm_sinf((float)((int)((float)x / 120.0f * 4.0f) * 7 + 3)) :
            fm_sinf(FM_TWO_PI * ph);
        {
            const int32_t y = 66 - (int32_t)(v * (8.0f + 48.0f * dep));
            if (py >= 0)
                cv_line(x - 2, py, x, y, dep > 0.0f ? c : K_LINE);
            py = y;
        }
    }
    {
        const int32_t dx = (int32_t)(ph0 * 120.0f) + 60;
        cv_rect(dx, 10, 2, 112, K_ACC);
    }
    text_c(120, 126, &FONT_XS, dep > 0.0f ? TGT[sy.v[SY_LTGT] & 3] : "Depth 0: off", K_DIM);
}
static void sy_pic_arp(void)
{
    const uint16_t c = K_BASS;
    int i;
    if (!sy.v[SY_APAT]) {
        text_c(120, 50, &FONT_B, "Arp off", K_DIM);
        text_c(120, 76, &FONT_XS, "Knob 1: pick a pattern", K_DIM);
        return;
    }
    for (i = 0; i < 16; i++) {                   /* sixteen steps, the one now lit */
        const int32_t x = 8 + i * 14;
        const int now = (int)(en_s_arp_step % 16u) == i && en_s_arp_note >= 0;
        cv_round(x, 40, 12, 52, 3, now ? c : mix(K_BG, c, 4));
    }
    text_c(120, 104, &FONT_XS, en_s_arp_note >= 0 ? EN_NOTE_NAME[en_s_arp_note % 12] : "hold some keys", K_TEXT);
}
static void sy_pic_fx(void)
{
    const uint16_t c = K_ALERT;
    const float e = (float)sy.v[SY_ECHO] * 0.01f, rv = (float)sy.v[SY_REVERB] * 0.01f;
    const int32_t gap = 12 + sy.v[SY_ETIME] * 8;
    int i;
    float a = 1.0f;
    cv_rect(0, 121, 240, 1, K_LINE);
    for (i = 0; i < 12; i++, a *= 0.3f + 0.6f * e) {   /* the taps: each fainter */
        const int32_t x = 14 + i * gap, hh = (int32_t)(100.0f * a);
        if (x > 230 || hh < 2)
            break;
        cv_round(x, 120 - hh, 6, hh, 2, i ? mix(K_BG, c, 4 + (int)(10.0f * a)) : K_TEXT);
    }
    if (rv > 0.0f)                               /* the room: a haze along the floor */
        cv_rect(0, 122 - (int32_t)(rv * 14.0f), 240, (int32_t)(rv * 14.0f), mix(K_BG, c, 3));
    if (sy.v[SY_DRIVE])
        cv_text(160, 6, &FONT_XS, "driven", c);
}
static void sy_pic_setup(void)
{
    char t[24];
    itoa_u((uint32_t)sy_tempo_now(), t);
    text_c(120, 8, &FONT_L, t, en_s_bpm ? K_PAD : K_TEXT);
    text_c(120, 48, &FONT_XS, en_s_bpm ? "EXT: following MIDI clock" : "BPM: knob 4, or tap EDIT", K_DIM);
    if (sy.v[SY_SCALE]) {
        cpy(t, EN_NOTE_NAME[sy.v[SY_KEY] % 12]);
        text_c(120, 76, &FONT_B, t, K_ACC);
        text_c(120, 98, &FONT_XS, SY_SCALE_NAME[sy.v[SY_SCALE]], K_ACC);
    } else
        text_c(120, 84, &FONT_XS, "Scale off: every key lit the same", K_DIM);
    text_c(120, 122, &FONT_XS, sy.v[SY_CH] ? "MIDI in: one channel" : "MIDI in: every channel", K_DIM);
}
static void sy_pic_punch(void)                   /* (0.10.27) SEQ: the five, the one picked, and whether it's on */
{
    const int k = sy.pi < SY_NPI ? sy.pi : 0;
    int i;
    for (i = 0; i < SY_NPI; i++) {
        const int32_t y = 4 + i * 19;
        const int here = i == k;
        if (here)
            cv_round(6, y, 112, 17, 4, sy.pi_on ? K_PAD : K_PANEL);
        cv_text(14, y + 2, &FONT_XS, SY_PI_NAME[i], here ? (sy.pi_on ? K_BG : K_PAD) : K_DIM);
    }
    text_c(180, 10, &FONT_B, sy.pi_latch ? "ON" : sy.pi_on ? "HELD" : "OFF",
           sy.pi_on ? K_PAD : K_DIM);
    text_c(180, 34, &FONT_XS, sy.pi_latch ? "tap SEQ: off" : "tap SEQ: on", K_DIM);
    text_c(180, 50, &FONT_XS, "hold SEQ: while held", K_DIM);
    text_c(120, 104, &FONT_XS, SY_PI_SAYS[k], K_TEXT);
    text_c(120, 122, &FONT_XS, "Knob 1 picks the effect", K_DIM);
}
static void sy_pic_list(void)                    /* SEL: the sounds, three families */
{
    int f, i, r;
    for (f = 0; f < 3; f++) {
        const int32_t x = 4 + f * 80;
        cv_text(x + 4, 2, &FONT_XS, SY_FAM_NAME[f], sy_fam_col(f));
        for (i = 0, r = 0; i < SY_NSND; i++) {
            if (SY_SND[i].fam != f)
                continue;
            {
                const int32_t y = 20 + r * 20;
                const int here = i == sy.snd;
                if (here)
                    cv_round(x, y, 76, 18, 4, sy_fam_col(f));
                cv_text(x + 5, y + 2, &FONT_XS, SY_SND[i].name, here ? K_BG : K_TEXT);
            }
            r++;
        }
    }
}
static void sy_main(void)
{
    uint32_t h;
    static uint32_t fr;
    if (sy.card) {
        sy_card();
        return;
    }
    if (fr++ % 3u)
        return;
    h = hash(hash(2166136261u, (uint32_t)sy.sec | (uint32_t)sy.list << 4 | (uint32_t)sy.snd << 8 | 11u << 16),
             (uint32_t)sy_col());
    {
        int p;
        for (p = 0; p < SY_NP; p++)
            h = hash(h, sy.v[p]);
    }
    if (sy.sec == SY_LFO || sy.sec == SY_ARP)    /* (moving) */
        h = hash(h, (uint32_t)en_g_tick / 4u ^ (uint32_t)en_s_arp_step << 20 ^ (uint32_t)(en_s_arp_note + 1) << 26 ^ plat_ms() / 100u);
    h = hash(h, (uint32_t)en_s_bpm);
    h = hash(h, (uint32_t)sy.pi | (uint32_t)sy.pi_on << 4 | (uint32_t)sy.pi_latch << 5);
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    for (ui_pass = 0; ui_pass < MAIN_H / CV_ROWS; ui_pass++) {   /* (0.10.28: in two halves) */
    cv_part(ui_pass * CV_ROWS, CV_ROWS, K_BG);
    if (sy.list)
        sy_pic_list();
    else
        switch (sy.sec) {
        case SY_TONE: sy_pic_tone(); break;
        case SY_ENV: sy_pic_env(); break;
        case SY_LFO: sy_pic_lfo(); break;
        case SY_ARP: sy_pic_arp(); break;
        case SY_FX: sy_pic_fx(); break;
        case SY_PUNCH: sy_pic_punch(); break;
        default: sy_pic_setup(); break;
        }
    if (!sy.list && sy.sec == SY_TONE) {         /* the sound's name and family, over the picture */
        cv_text(8, 124, &FONT_XS, SY_SND[sy.snd].name, sy_fam_col(SY_SND[sy.snd].fam));
        cv_text(232 - text_w(&FONT_XS, SY_FAM_PLAYS[SY_SND[sy.snd].fam]), 124, &FONT_XS,
                SY_FAM_PLAYS[SY_SND[sy.snd].fam], K_DIM);
    }
    cv_blit(0, MAIN_Y + ui_pass * CV_ROWS);
    }
    ui_pass = 0;
}
/* HOME held: the controls card, the whole screen: the twelve buttons where they sit on the panel, with their Synth jobs,
 * coloured by kind (a section's colour, or yellow: one job), then the knobs' and the keys' */
static void sy_card(void)
{
    static const struct { const char *b, *job; int8_t sec; } SY_CB[12] = {
        {"FX", "Effects", SY_FX}, {"SEL", "Sounds", -1}, {"ENV", "Envelope", SY_ENV}, {"LFO", "Wobble", SY_LFO},
        {"EDIT", "Surprise", -1}, {"GLO", "Setup", SY_SETUP}, {"HOME", "Tone", SY_TONE}, {"SAVE", "Save slot", -1},
        {"ARP", "Arp", SY_ARP}, {"SEQ", "Punch-in", SY_PUNCH}, {"PLAY", "Tape stop", -1}, {"REC", "Hold", -1}};
    int half, i;
    if (sy.sig_card == 1u)
        return;
    sy.sig_card = 1u;
    for (half = 0; half < 2; half++) {
        int sub;
        for (sub = 0; sub < 2; sub++) {           /* (0.10.28: each half in two parts, the canvas 72 rows) */
        cv_part(sub * CV_ROWS, sub ? 120 - CV_ROWS : CV_ROWS, K_BG);
        if (half == 0) {
            cv_text(8, 1, &FONT_XS, "SYNTH . CONTROLS", K_ACC);
            for (i = 0; i < 12; i++) {           /* (the panel's two rows of six, read left to right, in rows of four) */
                const int32_t x = 2 + (i % 4) * 59, y = 17 + (i / 4) * 34;
                const uint16_t c = SY_CB[i].sec >= 0 ? (SY_CB[i].sec == SY_SETUP ? K_ACC : sy_sec_col(SY_CB[i].sec)) : K_ACC;
                cv_round(x, y, 57, 32, 4, K_PANEL);
                cv_rect(x + 3, y + 29, 51, 2, c);
                text_c(x + 28, y + 1, &FONT_XS, SY_CB[i].b, c);
                text_c(x + 28, y + 14, &FONT_XS, SY_CB[i].job, K_TEXT);
            }
        } else {
            int32_t x;
            x = cv_text(8, 0, &FONT_XS, "ALGORITHM", K_BELL);
            cv_text(x + 5, 0, &FONT_XS, "cutoff", K_TEXT);
            x = cv_text(128, 0, &FONT_XS, "PRESETS", K_BELL);
            cv_text(x + 5, 0, &FONT_XS, "sound", K_TEXT);
            x = cv_text(8, 18, &FONT_XS, "OCT - / +", K_ACC);
            cv_text(x + 5, 18, &FONT_XS, "octave", K_TEXT);
            x = cv_text(128, 18, &FONT_XS, "HOME + key", K_ACC);
            cv_text(x + 5, 18, &FONT_XS, "load", K_TEXT);
            x = cv_text(8, 36, &FONT_XS, "GLO twice", K_ACC);
            cv_text(x + 5, 36, &FONT_XS, "modes", K_TEXT);
            x = cv_text(128, 36, &FONT_XS, "Setup EDIT", K_ACC);
            cv_text(x + 5, 36, &FONT_XS, "tap BPM", K_TEXT);
            cv_rect(0, 55, 240, 1, K_LINE);
            cv_text(8, 60, &FONT_XS, "Coloured buttons pick what the 4 knobs do.", K_DIM);
            cv_text(8, 78, &FONT_XS, "Yellow buttons do one thing.", K_DIM);
            cv_rect(0, 99, 240, 1, K_LINE);
            cv_text(8, 102, &FONT_XS, "let go of HOME to close", K_TEXT);
            {
                const int32_t bw = text_w(&FONT_XS, "SYNTH") + 12;
                cv_round(236 - bw, 101, bw, 16, 4, K_BELL);
                cv_round(237 - bw, 102, bw - 2, 14, 3, K_BG);
                text_c(236 - bw / 2, 102, &FONT_XS, "SYNTH", K_BELL);
            }
        }
        cv_blit(0, (uint32_t)(half * 120 + sub * CV_ROWS));
        }
    }
}
