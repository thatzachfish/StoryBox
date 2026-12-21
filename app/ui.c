/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* AMB-1 UI: the panel and the screen. Part of the unity build (after gfx.c and project.c); the host
 * simulator includes it too.
 *
 *   keys           the scale: each key adds or removes its note from the pool (the root stays)
 *   PLAY           the garden grows / rests        ARP   the next chord, now
 *   REC            FREEZE: the chord holds, the reverb rings on    OCT- / OCT+   the bells' octave
 *   ENV            the pad's colour: Rhodes / Voices (lit: Voices), kept with the piece
 *   SELECT tempo   ALGORITHM mode (loads a pool)   PRESETS the act (Root is on the Setup page)
 *   HOME SEQ FX SEL GLO   the pages: LAYERS, MOTION, SPACE, TONE, SETUP (EDIT steps through them)
 *   KNOB 1-4       the page's four values
 *   SAVE           saves (it also saves by itself a few seconds after a change, while resting);
 *                  held 1.5 s: the piece back to its recipe */
#include "fastmath.h"

/* StoryBox 0.5's pages, left to right as SELECT steps through them; then the punch-ins' (while one is held, or a
 * latched one tapped). HOME: Story (and the keys back to the acts); FX: Colours; SEL: Effects; EDIT: Lead; GLO: Setup */
enum { V_STORY, V_GARDEN, V_MIX, V_COLR, V_SPACE, V_PAD, V_BELLS, V_BASS, V_PULSE, V_LEAD, V_SETUP, V_SYSTEM, V_BT,
       V_SHOTS, V_VIZ, V_CTRL, V_GROOVE, V_PICK, V_SYNTH, V_REV, V_STUT, V_FILT, V_SCAT, NVIEWS };   /* (0.10: Groove, the modes) */   /* (0.8.25: the Visualizer, the last page;
                                                  * 0.9: the Controller, after Lead) */
#define NPAGES V_CTRL                     /* (0.9: V_CTRL, the Controller, is a mode of its own: no page) */
/* (0.8.1) SELECT's order. (0.10.23, the design review) 13 pages: Effects and Effects 2 one page (V_SPACE), V_COLR now
 * Nature; Setup and System one page, Settings (V_SYSTEM); One-shots and Setup out of the order (their views kept) */
#define NORDER 13
static const uint8_t PAGE_ORDER[NORDER] = {V_STORY, V_GARDEN, V_MIX, V_SPACE, V_COLR, V_PAD, V_BELLS, V_BASS,
                                            V_PULSE, V_LEAD, V_SYSTEM, V_BT, V_VIZ};
static int page_pos(int v)
{
    int k;
    for (k = 0; k < NORDER; k++)
        if (PAGE_ORDER[k] == v)
            return k;
    return -1;
}
#define NOBTN 0xFF
static const char *const VIEW_NAME[NVIEWS] = {"Story", "Acts", "Mixer", "Nature", "Effects", "Pad", "Melody", "Bass",
                                              "Drums", "Lead", "Setup", "Settings", "Connect", "One-shots", "Visualizer", "Controller", "Groove", "Modes", "Synth", "Filter", "Shuffle", "Throw/Cloud", "Glitch"};   /* (0.10.14: the punch-ins: Filter,
                                                  * Shuffle on its own, Throw/Cloud, Glitch) */
static const uint8_t VIEW_BTN[NVIEWS] = {B_HOME, B_SEL, NOBTN, NOBTN, B_FX, NOBTN, NOBTN, NOBTN, NOBTN, B_EDIT, NOBTN, NOBTN,
                                         NOBTN, NOBTN, NOBTN, NOBTN, NOBTN, NOBTN, NOBTN, B_ENV, B_LFO, B_ARP, B_SEQ};
/* the punch-ins (0.10.14): ENV Filter (a DJ's sweep; Harmony's place), LFO Shuffle (Tape Stop's: Tape Stop now PLAY's), ARP
 * Throw / Cloud, SEQ Glitch (held; a double tap latches one on) */
static const uint8_t FX_BTN[EN_NFX] = {B_ENV, B_LFO, B_ARP, B_SEQ};
/* the four knobs of each page: a parameter, or one of these; and what the knob is called there */
enum { K_LEDS = 100, K_CPU, K_NONE, K_PLAYMODE, K_WANDER, K_FADE, K_ACT, K_TIMER, K_ANSWER, K_BTDEV, K_BTOUT, K_BTON, K_BTRANGE, K_SPK,
       K_VGRAV, K_VLEVEL, K_VSKY, K_VGLOW,   /* (0.8.25) the Visualizer's */
       K_CC1, K_CC2, K_CC3, K_CC4, K_CC5, K_CC6,  /* (0.9) the Controller's knobs: K1..K4, PRESETS, ALGORITHM */
       K_GLEN, K_GSND, K_GCUT, K_LRATE, K_LAMT, K_LSHAPE, K_LTGT, K_GQ,
       K_FECHO, K_FSPACE, K_FGRIT, K_FWOB, K_GPUMP, K_GDJ, K_GKIT, K_BTSPK, K_SNDTO, K_SY0, K_SY1, K_SY2, K_SY3, K_RAIN, K_NIGHT, K_THUNDER, K_LABMEM };   /* (0.10.26)
                                                  * Synth's four: its section's */   /* (0.10.23) Connect's Speaker, Sound to */   /* (0.10.22) the Drums lane's Kit */   /* (0.10.18) the DJ filter, a knob */   /* (0.10.17) Pump, a knob on FX's third page */    /* (0.10.15) each Groove lane's effects: Echo, Space, Grit, Wobble */   /* (0.10.6) Groove: Sound (its own, or a synth), Cutoff, the LFO's four */                                  /* (0.10) Groove: the picked lane's Length */
#define NGLENS 6                               /* (0.10) Groove's lengths: Auto, then beats (0.10.23: half a bar, then
                                                  * 1, 2, 4, 8 bars; before, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64) */
static const uint8_t G_LENS[NGLENS] = {0, 2, 4, 8, 16, 32};
static const char *const G_LEN_NAME[NGLENS] = {"Auto", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars"};
static uint8_t g_len_ix(int beats)              /* the nearest of them (a save's) */
{
    int i, best = 0;
    for (i = 1; i < NGLENS; i++)
        if (beats > 0 && (best == 0 || (G_LENS[i] > beats ? G_LENS[i] - beats : beats - G_LENS[i]) <
                                           (G_LENS[best] > beats ? G_LENS[best] - beats : beats - G_LENS[best])))
            best = i;
    return (uint8_t)(beats > 0 ? best : 0);
}
#define CC_FIRST 20                            /* the Controller's knobs: CC 20..25, free in General MIDI */
#define CC_BTN 102                             /* its buttons: CC 102 + the button (FX 102 .. REC 113), 127 held, 0 let go */
static uint8_t VIEW_KNOB[NVIEWS][4] = {     /* (0.10.3: not const: Groove's row follows its lane) */
    {P_TEMPO, P_MOTION, P_TENSION, K_WANDER},    /* (0.10.23: Motion in Structure's place, Structure to Acts) */
    {P_GROOVE, P_EVOLVE, P_FREEDOM, P_DRIFT},    /* (0.10.23: Steady, Restless, Deviate, Chord length) */
    {P_PAD, P_BELLS, P_BASS, P_PULSE},
    {P_SURF, K_RAIN, K_NIGHT, K_THUNDER},        /* (0.10.23) Nature: Surf; (0.10.31) Rain, Night, Thunder */
    {P_REVERB, P_ECHO, P_ETIME, P_SHIMMER},      /* (0.10.23) Effects, one page: Drive and Punch gone */
    {P_PAD, P_SWELL, P_PADTONE, K_LABMEM},       /* (0.10.23: Bright gone; 0.10.31: the memory tests, for now) */
    {P_BELLS, P_DENSITY, P_MSOUND, P_BOCT},
    {P_BASS, K_NONE, P_BSOUND, P_GLIDE},         /* (0.10.23: Fifth gone) */
    {P_PULSE, P_HITS, P_KIT, P_SWING},
    {P_LLEVEL, P_LGLIDE, P_LSOUND, P_LOCT},     /* (0.8: Octave; Answer on OCT- / OCT+) */
    {P_ROOT, P_TEMPO, K_TIMER, K_FADE},          /* (Setup: out of the order since 0.10.23) */
    {P_ROOT, K_TIMER, K_FADE, K_LEDS},           /* (0.10.23) Settings: Setup's and System's (Tune and MIDI out to Connect) */
    {K_BTSPK, K_SNDTO, P_MIDI, P_TUNE},          /* (0.10.23) Connect: a speaker (or Bluetooth off), where the sound
                                                  * goes, MIDI out, Tune */
    {P_OSLEVEL, P_OSSPACE, P_OSECHO, P_OSTONE},   /* (0.8) the one-shots, all together, the story's */
    {K_VGRAV, K_VLEVEL, K_VSKY, K_VGLOW},        /* (0.8.25) the Visualizer: Gravity, Tide, Sky, Glow */
    {K_CC1, K_CC2, K_CC3, K_CC4},                /* (0.9) the Controller: four knobs for Loopy Pro (or anything) */
    {P_PULSE, K_GLEN, K_GKIT, P_SWING},          /* (0.10) Groove, the Drums lane: Level, Length, Kit, Swing */
    {K_NONE, K_NONE, K_NONE, K_NONE},            /* (0.10) the modes */
    {K_SY0, K_SY1, K_SY2, K_SY3},                /* (0.10.26) Synth: its section's four */
    {P_RVMIX, P_HVSHIM, P_HVWIDTH, K_NONE},      /* (0.10.14) Filter: Depth, Res, Time */
    {P_STMIX, P_STLEN, P_STRATE, P_STPITCH},     /* (0.10.15) Shuffle's own: Amount, Size, Vary, Reverse */
    {P_FLTYPE, P_FLRES, P_FLCUT, P_FLSWEEP},     /* (0.8.14) Throw / Cloud: Type, Amount, Tone, Time */
    {P_SCMIX, P_SCPITCH, P_SCSPREAD, P_SCSIZE},  /* (0.8.14) Glitch: Amount, Size, Vary (0.10.15: Pitch) */
};
static const char *KNOB_LABEL[NVIEWS][4] = {
    {"Tempo", "Motion", "Tension", "Wander"},
    {"Steady", "Restless", "Deviate", "Chord len"},
    {"Pad", "Melody", "Bass", "Drums"},
    {"Surf", "Rain", "Night", "Thunder"},
    {"Reverb", "Echo", "Echo time", "Shimmer"},
    {"Level", "Swell", "Sound", "Mem test"},
    {"Level", "Density", "Sound", "Octave"},
    {"Level", "", "Sound", "Glide"},
    {"Level", "Density", "Style", "Swing"},
    {"Level", "Glide", "Sound", "Octave"},
    {"Root", "Tempo", "Sleep", "Fade"},
    {"Root", "Sleep", "Fade", "Lights"},
    {"Speaker", "Sound to", "MIDI out", "Tune"},
    {"Level", "Space", "Echo", "Tone"},
    {"Gravity", "Tide", "Sky", "Glow"},
    {"CC 20", "CC 21", "CC 22", "CC 23"},
    {"Level", "Length", "Kit", "Swing"},
    {"", "", "", ""},
    {"", "", "", ""},
    {"Depth", "Res", "Time", ""},
    {"Amount", "Size", "Vary", "Reverse"},
    {"Type", "Amount", "Tone", "Time"},
    {"Amount", "Size", "Vary", "Pitch"},
};

/* the screen's colours: the cover of Ambient 1: Music for Airports (1978), as the web app and the site.
 * The map's paper, its ink; the land's greens for the pad (the chord) and the scale, its rivers for the
 * bells; the bass and the pulse in darker inks. Each layer has a pale tint for the shapes at rest. */
/* StoryBox: a night palette, high contrast but not bright. Near-black ground, warm white text; yellow for what is
 * selected or turning, green for what plays, fuchsia for alerts (a warning, a low battery, a lot of Tension) */
/* (0.8.26) the interface takes its colours from the Visualizer's Sky: each colour the sky's hue at today's
 * brightness and strength, so every sky is as clear as today. Dawn is today's own. Text, alerts, frost stay. */
enum { T_BG, T_PANEL, T_LINE, T_ACC, T_BELL, T_BELL_T, T_PAD, T_PAD_T, T_PULSE, T_PULSE_T, T_BASS, T_BASS_T, NTHEME };
static const uint16_t THEMES[5][NTHEME] = {
    {RGB(10, 11, 16), RGB(37, 40, 52), RGB(71, 78, 97), RGB(255, 212, 58), RGB(64, 214, 240), RGB(32, 63, 69), RGB(104, 232, 84), RGB(41, 69, 39), RGB(194, 142, 255), RGB(58, 48, 71), RGB(255, 140, 52), RGB(71, 50, 32)},   /* Dawn (today's) */
    {RGB(10, 10, 16), RGB(39, 37, 52), RGB(74, 71, 97), RGB(255, 211, 58), RGB(240, 147, 64), RGB(69, 49, 32), RGB(84, 232, 158), RGB(39, 69, 54), RGB(155, 142, 255), RGB(51, 48, 71), RGB(255, 52, 181), RGB(71, 32, 57)},   /* Dusk */
    {RGB(10, 11, 16), RGB(37, 39, 52), RGB(71, 74, 97), RGB(58, 219, 255), RGB(64, 159, 240), RGB(32, 52, 69), RGB(216, 232, 84), RGB(66, 69, 39), RGB(142, 156, 255), RGB(48, 51, 71), RGB(52, 107, 255), RGB(32, 43, 71)},   /* Night */
    {RGB(10, 14, 16), RGB(37, 48, 52), RGB(71, 90, 97), RGB(58, 255, 201), RGB(64, 240, 224), RGB(32, 69, 66), RGB(84, 232, 114), RGB(39, 69, 45), RGB(142, 223, 255), RGB(48, 64, 71), RGB(52, 232, 255), RGB(32, 67, 71)},   /* Deep sea */
    {RGB(16, 11, 10), RGB(52, 37, 39), RGB(97, 71, 74), RGB(255, 154, 58), RGB(240, 105, 64), RGB(69, 41, 32), RGB(232, 186, 84), RGB(69, 60, 39), RGB(255, 142, 156), RGB(71, 48, 51), RGB(255, 52, 52), RGB(71, 32, 32)},   /* Ember */
};
static const uint16_t *ui_th = THEMES[0];
#define K_BG ui_th[T_BG]
#define K_PANEL ui_th[T_PANEL]
#define K_LINE ui_th[T_LINE]
#define K_DIM RGB(177, 179, 193)
#define K_TEXT RGB(250, 246, 234)
#define K_ACC ui_th[T_ACC]                  /* (yellow today) the page, the knob being turned, a message's word, where it is */
#define K_ALERT RGB(255, 62, 178)        /* fuchsia: alerts */
#define K_BELL ui_th[T_BELL]
#define K_BELL_T ui_th[T_BELL_T]
#define K_PAD ui_th[T_PAD]                  /* (green today) what plays */
#define K_PAD_T ui_th[T_PAD_T]
#define K_PULSE ui_th[T_PULSE]
#define K_PULSE_T ui_th[T_PULSE_T]
#define K_BASS ui_th[T_BASS]
#define K_BASS_T ui_th[T_BASS_T]
#define K_FROST RGB(120, 170, 255)
#define K_FROST_T RGB(43, 54, 89)

#define KEY_HOLD 450u                          /* ACTS: a key held this long fades slowly instead */
static struct {
    uint8_t acts;                      /* ACTS (SEL): the keys pick acts and stories, not notes */
    uint8_t cc[6];                     /* (0.9) the Controller's knobs, as last sent (not kept) */
    uint8_t ctl, ctl_back, ctl_was, ctl_last[3];   /* (0.9) the Controller mode on; the page before it; the story
                                                  * playing before it; the last message sent */
    int8_t ctl_oct;                    /* its keys' octave */
    uint32_t glo_t;                    /* GLO's last tap (twice: the modes) */
    uint8_t pick, pick_from, pick_back;   /* (0.10) the modes' picker up; from (0 StoryBox, 1 Groove, 2 Controller);
                                         * the page it came from */
    uint8_t synth;                     /* (0.10.26) Synth mode on (synth_ui.c) */
    uint8_t groove, glane, g_was, gq_unused, gmap;   /* (0.10) Groove on; the lane picked; the story playing before; quantize;
                                         * the Drums' key map shown */
    uint8_t glen[EN_GL];               /* each lane's Length (an index into G_LENS) */
    uint8_t gpage;                     /* (0.10.6) Groove's knobs: 0 the lane's sound, 1 its LFO (FX flips) */
    uint8_t gsmode, gslot, gconfirm, gkeyused;   /* (0.10.12) the saves: 1 SAVE held (a key saves), 2 HOME held (a key
                                                  * loads); the groove's own slot (1..8, 0 none); a second press asked
                                                  * for (slot + 1); a key used while held (HOME's tap then no toggle) */
    uint8_t gsaved;                    /* the slots holding a groove (bit per slot) */
    uint8_t gq[EN_GL];                 /* (0.10.19) each lane's Quantize: 0 Off, 1 Light, 2 Tight */
    uint8_t gkit;                      /* (0.10.22) Groove's drum kit (EN_KIT_NAME): its own, not a story's */
    int8_t sdj;                        /* (0.10.23) the story's DJ filter (PRESETS): -50 .. 50, 0 off */
    uint8_t snd_want;                  /* (0.10.23) Sound to, as last turned (with no speaker yet) */
    uint32_t gplay_t[EN_GL];           /* (0.10.23) when each lane was last played on the keys (its glow) */
    uint8_t gfx[EN_GL][4];             /* (0.10.15) each lane's Echo, Space, Grit, Wobble */
    int8_t gdj;                        /* PRESETS's DJ filter: -50 low-pass .. 50 high-pass */
    uint8_t gpump;                     /* ALGORITHM's Pump */
    uint8_t gsyn[EN_GL], gcut[EN_GL];  /* each lane's synth (0 its own sound) and Cutoff */
    uint8_t glr[EN_GL], gla[EN_GL], gls[EN_GL], glt[EN_GL];   /* its LFO: Speed, Amount, Shape, what it moves */
    int8_t goct[EN_GL];                /* (0.10.3) each lane's octave */
    uint8_t gkey[NKEYS];               /* (0.10.3) the note each key sent (+1), for its release */
    int8_t g_last;                     /* the last drum played (its name, big) */
    uint32_t grec_t, gedit_t;          /* REC, EDIT: pressed when (held: clear, redo) */
    uint16_t g_bpmn;                   /* (0.10.2) the tempos the first loop has set, seen */
    uint8_t kout[NKEYS];               /* (0.9) each key's note sent out (+1; 0 none), for its note off */
    uint8_t lead;                      /* LEAD (EDIT): the keys play the lead */
    uint8_t edit_done;                 /* EDIT held: the next chord went this hold */
    uint8_t mutes, solos;              /* the layers muted, soloed (bit 0 pad .. 3 drums): the player's, not saved */
    uint8_t bd_asked;                  /* the breakdown asked for (or on) */
    uint8_t timer;                     /* the sleep timer: 0 off, 1..4 a quarter hour each */
    uint8_t dark;                      /* the screen dark: the timer on and nothing touched for 30 s */
    uint8_t sting_k, sting_dbl, sting_was, act_tap_k, ds_asked;   /* (act_tap: an act key's last tap, for a double) */
    uint32_t act_tap_t, rec_t;                  /* (rec_t: REC's last tap, for a double) */                 /* the sting last fired (1..3), and when: its key's flash */
    uint32_t sting_t;
    uint32_t input_t;                  /* the last touch */
    uint32_t timer_end;
    uint8_t fx_held, fx_latch;         /* the punch-ins held, latched (bit FX_*) */
    uint8_t fx_back;                   /* the page to go back to when the last punch-in is let go (+1; 0 none) */
    uint32_t fx_up_t[EN_NFX];          /* when each was let go (a double tap latches) */
    uint32_t key_t[NKEYS], key_held;
    uint8_t view;
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* detents in the current quick run, per knob (accel) */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last knob turn */
    uint8_t help;                      /* a button's card is up: the button + 1 */
    uint8_t reset_done;                /* SAVE held: the piece went back to its recipe this hold */
    uint8_t dirty;                     /* the project changed since the last save */
    uint32_t act_t, saved_t;
    char msg[2][24];
    uint32_t msg_until;
    uint8_t msg_alert;                 /* the message is a warning: its word in fuchsia */
    int8_t touched;                    /* the knob turned last (0..3), shown bright for a moment */
    uint32_t touch_until;
    uint32_t frame;
    uint32_t sig[4];                   /* what each band shows: redrawn when it changes */
} ui;
/* (0.8.25) the Visualizer's knobs and motion (draw_viz) */
static struct {
    uint8_t grav, level, glow;
    float ang, angv, slosh, sloshv, t, mel;
    uint32_t last_ms;
} viz = {0, 40, 50, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0u};
static const char *const VIZ_SKY_NAME[5] = {"Dawn", "Dusk", "Night", "Deep sea", "Ember"};

/* the screen reader (announce.c; speak() below): a message went to it this frame, so speak() leaves what it
 * changed be; and the transport as last said (PLAY says its own: the engine takes it a block later) */
static uint8_t sp_said;
static struct {
    uint8_t playing;
    uint32_t play_t;                   /* when PLAY (or the start) set it: the engine catches up within ms */
} sp_tp;
static void sp_piece(void);
static void sy_enter(void);                     /* (0.10.26) Synth mode: synth_ui.c */
static void sy_leave(void);
static void sy_input(uint32_t btn, uint32_t keys);
static void sy_midi(uint32_t st, uint32_t n, uint32_t v);
static void sy_leds(void);
static void sy_head(void);
static void sy_bar(void);
static void sy_main(void);
static int sy_card_up(void);
static uint16_t sy_col(void);
static void msg_text(const char *a, const char *b, char *t)   /* the message as a reader gets it: "a b" */
{
    uint32_t i, k = 0;
    for (i = 0; i < 23u && a && a[i]; i++)
        t[k++] = a[i];
    if (b && b[0])
        t[k++] = ' ';
    for (i = 0; i < 23u && b && b[i]; i++)
        t[k++] = b[i];
    while (k && t[k - 1] == '.')               /* "UPDATE MODE IN 3..": the dots are for the eye */
        k--;
    t[k] = 0;
}
/* a message for a moment in the header; flags: how a screen reader gets it (0: the caller tells it) */
static void say_as(const char *a, const char *b, uint32_t flags)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.msg_alert = (uint8_t)((flags & ANN_KEEP) != 0);
    if (flags && ann_on()) {
        msg_text(a, b, t);
        ann_say(t, 0, flags);
        sp_said = 1;
    }
}
static void say(const char *a, const char *b) { say_as(a, b, ANN_NOW); }
/* something did not happen: a screen reader says it whole (what follows does not cut it off) */
static void warn(const char *a, const char *b) { say_as(a, b, ANN_NOW | ANN_KEEP); }
void ui_say(const char *a, const char *b) { say(a, b); }

static void itoa_u(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void mark_dirty(void) { ui.dirty = 1; }
int ui_dirty(void) { return ui.dirty != 0; }

static int pool_count(uint32_t p)
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return n;
}
static uint32_t pool_abs(void)                 /* the pool as absolute pitch classes */
{
    uint32_t p = proj.pool, r = (uint32_t)proj.par[P_ROOT];
    return ((p << r) | (p >> (12u - r))) & 0xFFFu;
}
static uint32_t chord_pcs(void)                  /* the chord now's pitch classes */
{
    uint32_t c = 1u << (en_chord_root % 12u);
    int k;
    for (k = 0; k < EN_NPAD; k++)
        c |= 1u << (en_chord[k] % 12);
    return c;
}
static uint32_t lead_pool(void)                  /* (0.6.10) the scale the lead's keys light, following the chord: a chord
                                                  * note outside the scale (Lobby's G7, its B; Abmaj7, its A flat) takes
                                                  * the place of the scale's neighbour next to it (B flat, A) */
{
    uint32_t ap = pool_abs(), ch = chord_pcs(), pc;
    for (pc = 0; pc < 12u; pc++) {
        uint32_t up = (pc + 1u) % 12u, dn = (pc + 11u) % 12u;
        if (!(ch >> pc & 1u) || (ap >> pc & 1u))
            continue;
        if ((ap >> dn & 1u) && !(ch >> dn & 1u))   /* (one neighbour only: the one below first, B for B flat) */
            ap &= ~(1u << dn);
        else if ((ap >> up & 1u) && !(ch >> up & 1u))
            ap &= ~(1u << up);
        ap |= 1u << pc;
    }
    return ap;
}
static const char *mode_name(void)             /* (StoryBox says major or minor, not the mode's name) */
{
    uint32_t ap = pool_abs();
    int r = proj.par[P_ROOT];
    return (ap >> ((r + 3) % 12) & 1u) && !(ap >> ((r + 4) % 12) & 1u) ? "minor" : "major";
}

/* -------------------------------------------------------- transitions --- */
/* StoryBox: moving between acts (and stories). Every setting glides from where it is to the new act's;
 * the switches among them (the mode, the pad's colour, the echo time, the octaves) change halfway.
 *   queued (a tap): starts on the next phrase (PHRASE sixteenths), gliding over one phrase
 *   slow (a hold): starts now, over Fade (5 s .. 2 min)
 * A knob turned meanwhile stays where it is put. Vibe moves on to another act of the story by itself every
 * few phrases (Wander), slowly. */
#define PHRASE_BARS 2u                         /* a phrase: two bars (of 4/4 or 3/4) */
#define LINE_BARS 4u                           /* (0.10.32) a phrase line: four bars. An act asked for (a tap) starts on
                                                  * the last bar of four, gliding over two, so its middle (its scale, its
                                                  * chords from the top, the switches) lands on the next phrase's first bar */
static struct {
    uint8_t on, mid, quick;                    /* gliding; the switches done; (0.10.32) queued: on the phrase line */
    int8_t pending;                            /* a piece waiting for the next phrase, or -1 */
    uint8_t piece;                             /* the piece gliding to */
    int16_t from[P_NPARAMS], to[P_NPARAMS];
    uint16_t to_pool;
    float t, rate;                             /* 0..1; per ms */
    uint32_t last_ms, last_phrase, phrases;    /* phrases since the act last changed (Vibe) */
    uint32_t rng;
} tr;

static int global_p(int p)                     /* the player's: Root and the lead only within a story (a new story brings its own) */
{
    return p == P_TUNE || p == P_MIDI || p == P_ENERGY || (p >= P_RVLEN && p <= P_SCMIX) || (p >= P_HVSHIM && p <= P_SCSPREAD) ||
           ((p == P_ROOT || (p >= P_LSOUND && p <= P_LOCT) || (p >= P_OSLEVEL && p <= P_OSTONE)) &&
            tr.piece / EN_NACT == proj.piece / EN_NACT);
}
static int switch_p(int p)
{
    return p == P_MODE || p == P_PADTONE || p == P_ETIME || p == P_BOCT || p == P_BSOUND || p == P_ROOT || p == P_METER ||
           p == P_LSOUND || p == P_LOCT || p == P_RVLEN || p == P_FLTYPE || p == P_SCSIZE || p == P_SCPITCH;
}
/* (0.8.14) Fade: a detent a step, 1 s .. 2 min, the short ones each a second */
static const char *fx_name(int i)               /* (0.8.14) a punch-in's name: ARP's and SEQ's by their Type */
{
    if (i == 2)
        return proj.par[P_FLTYPE] ? "Cloud" : "Throw";
    return VIEW_NAME[V_REV + i];
}

static uint32_t fade_ms(void) { return 1000u * proj_fade_s[proj.fade < NFADE ? proj.fade : NFADE - 1]; }
static uint32_t phrase_ms(void) { return PHRASE_BARS * en_bar_len * 60000u / ((uint32_t)proj.par[P_TEMPO] * 4u); }
static uint32_t line_ms(void) { return LINE_BARS * en_bar_len * 60000u / ((uint32_t)proj.par[P_TEMPO] * 4u); }
static uint32_t wander_phrases(void)           /* (0.8.7) by time, whatever the tempo: in order (1..50) 5 min .. 2 min an
                                                  * act; roaming (51..100) 90 s .. 10 s; in whole phrases */
{
    uint32_t w = proj.wander, sec = w <= 50u ? 300u - (w - 1u) * 180u / 49u : 90u - (w - 51u) * 80u / 49u, pm = line_ms();
    uint32_t n = (sec * 1000u + pm / 2u) / (pm ? pm : 1u);
    return n < 1u ? 1u : n;
}
static int tr_goal(void) { return tr.pending >= 0 ? tr.pending : tr.on ? tr.piece : proj.piece; }   /* where it's going */
static int tr_shown_act(void)                  /* the act the screen shows: where it is going, else where it is */
{
    return (tr.pending >= 0 ? tr.pending : tr.on ? tr.piece : proj.piece) % EN_NACT;
}

static void tr_start(int piece, uint32_t ms)
{
    int p;
    project_keep();                            /* the act we leave, as it is (unless a glide is already under way) */
    proj_hold_keep = 1;
    for (p = 0; p < P_NPARAMS; p++)
        tr.from[p] = proj.par[p];
    project_target(piece, tr.to, &tr.to_pool);
    tr.piece = (uint8_t)piece;
    tr.t = 0.0f;
    tr.rate = 1.0f / (float)(ms ? ms : 1u);
    tr.on = 1;
    tr.mid = 0;
    tr.quick = 0;
    tr.last_ms = plat_ms();
    tr.phrases = 0;
}

/* to piece i: on the next phrase (slow 0), or now over Fade (slow 1) */
/* (0.8.3) each story's Wander as it starts: Zach's performance stories (Fast and Slow, Inside, Fly) Perform, the acts
 * waiting for him; the house music: Pre-show roaming, its longest (about 45 s an act; 0.8.6), Intermission in order, as long as it goes, Post Show
 * about three minutes, in order (the rest as they were) */
static const int8_t STORY_WANDER[EN_NSTORY] = {51, 51, 51, 51, 0, 0, 0, 1, 34, 51};   /* (0.8.9: the middle bank
                                                  * roaming its longest, 90 s) */   /* (0.8.7: Pre-show roaming 90 s,
                                                  * Intermission in order 5 min, Post Show in order 3 min) */
static void story_wander(void)
{
    int w = STORY_WANDER[proj.piece / EN_NACT % EN_NSTORY];
    if (w >= 0 && proj.wander != w) {
        proj.wander = (uint8_t)w;
        mark_dirty();
    }
}

static void tr_queue(int piece, int slow)
{
    piece = (piece % NPIECES + NPIECES) % NPIECES;
    if (slow || !en_playing) {
        tr.pending = -1;
        tr_start(piece, slow ? fade_ms() : 600u);
        say_as(slow ? "FADING TO" : "ACT", en_act_name(piece), 0);
    } else {
        tr.pending = (int8_t)piece;
        say_as("NEXT", en_act_name(piece), 0);
    }
    mark_dirty();
}

static void tr_hands_on(int p, int v)
{
    if (tr.on) {
        tr.from[p] = tr.to[p] = (int16_t)v;
    }
}

static void timer_tick(void)                   /* the sleep timer: the last three minutes fade out, then it rests */
{
    int32_t left;
    float f;
    if (!ui.timer) {                           /* faded out: silent until it plays again */
        if (en_fade < 1.0f && en_playing && plat_ms() - ui.timer_end > 2000u)
            en_fade = 1.0f;
        return;
    }
    left = (int32_t)(ui.timer_end - plat_ms());
    if (left <= 0) {
        ui.timer = 0;
        en_fade = 0.0f;                        /* (the tails too) */
        if (en_playing)
            en_play(0);
        say("SLEEP", "GOOD NIGHT");
        return;
    }
    f = left < 180000 ? (float)left / 180000.0f : 1.0f;
    en_fade = f * f;                           /* (heard as an even fade) */
}

/* (0.8.3) full improv: now and then (about a minute, on a new phrase) another of the lead's sounds, the player's lead
 * too (Lead's Sound), never the same one twice running */
static void knob_set(int k, int v);
static void chord_hist_tick(void);
static void imp_sound_tick(void)
{
    static uint32_t t0;
    static uint32_t last_phrase;
    uint32_t now = plat_ms(), phrase = en_barno / PHRASE_BARS;
    if (proj.answer < 100 || !en_playing || ui.lead) {
        t0 = now;
        return;
    }
    if (phrase == last_phrase)
        return;
    last_phrase = phrase;
    if (now - t0 >= 55000u + (uint32_t)(phrase % 3u) * 5000u) {
        static const uint8_t PICK[6] = {LEAD_KALIMBA, LEAD_FLUTE, LEAD_RHODES, LEAD_VIOLIN, LEAD_CELLO, LEAD_BELL};
        int k = (int)((now / 7u + phrase) % 6u);
        if (PICK[k] == proj.par[P_LSOUND])
            k = (k + 1) % 6;
        t0 = now;
        knob_set(P_LSOUND, PICK[k]);
        say("IMPROV", EN_LEAD_NAME[PICK[k]]);
    }
}

static void tr_tick(void)
{
    timer_tick();
    if (ui.groove) {                             /* (0.10.4) Groove: the story's Wander and Improv rest (no drifting to
                                                  * another act, no tempo or sounds moving on their own) */
        tr.on = 0;
        tr.last_phrase = en_barno / LINE_BARS;
        tr.last_ms = plat_ms();
        return;
    }
    imp_sound_tick();
    chord_hist_tick();
    uint32_t now = plat_ms(), phrase = en_barno / LINE_BARS;
    int p;
    if (phrase != tr.last_phrase) {             /* a new phrase: a queued act starts, Vibe counts */
        tr.last_phrase = phrase;
        if (tr.pending >= 0) {
            int i = tr.pending;
            tr.pending = -1;
            tr_start(i, phrase_ms());
            tr.quick = 1;                        /* (0.10.32) its scale and its chords from the top on the next bar,
                                                  * the phrase's first: the engine waits for it */
            tr.mid = 1;
            proj.pool = tr.to_pool;
            en_pool_next(proj.pool);
            en_prog(tr.piece);
        } else if (proj.wander && !tr.on && en_playing && ++tr.phrases >= wander_phrases()) {
            int a = proj.piece % EN_NACT, b;
            tr.rng = tr.rng * 1664525u + 1013904223u + now;
            /* up to 50, the next act in order; above, more and more often any other act */
            if ((int)(tr.rng >> 8 & 0xFFu) * 50 < (proj.wander - 50) * 256)
                b = (a + 1 + (int)(tr.rng >> 16) % (EN_NACT - 1)) % EN_NACT;
            else
                b = (a + 1) % EN_NACT;
            tr_start(proj.piece / EN_NACT * EN_NACT + b, fade_ms());
            say_as("DRIFTING TO", en_act_name(proj.piece / EN_NACT * EN_NACT + b), 0);
        }
    }
    if (!tr.on)
        return;
    tr.t += (float)(now - tr.last_ms) * tr.rate;
    tr.last_ms = now;
    if (tr.t > 1.0f)
        tr.t = 1.0f;
    {
        float e = tr.t * tr.t * (3.0f - 2.0f * tr.t);   /* eased */
        for (p = 0; p < P_NPARAMS; p++) {
            int v;
            if (global_p(p))
                continue;
            if (switch_p(p))
                v = tr.t >= 0.5f ? tr.to[p] : tr.from[p];
            else if ((p == P_BASS || p == P_PULSE) && (tr.from[p] == 0) != (tr.to[p] == 0))
                v = tr.quick || tr.t >= 0.5f ? tr.to[p] : tr.from[p];   /* (0.10.32) the bass or the drums leaving or
                                                  * coming in: all at once, and the engine thins them over a bar (on
                                                  * an act asked for: the bar before the phrase line) */
            else
                v = tr.from[p] + (int)((float)(tr.to[p] - tr.from[p]) * e + (tr.to[p] >= tr.from[p] ? 0.5f : -0.5f));
            if (v != proj.par[p]) {
                proj.par[p] = (int16_t)v;
                en_set(p, v);
            }
        }
    }
    if (!tr.mid && tr.t >= 0.5f) {             /* halfway: the new act's scale, and its progression from the top */
        tr.mid = 1;
        proj.pool = tr.to_pool;
        en_pool(proj.pool);
        en_prog(tr.piece);
    }
    if (tr.t >= 1.0f) {
        int story = proj.piece / EN_NACT;
        tr.on = 0;
        proj.piece = tr.piece;
        proj_hold_keep = 0;
        if (proj.piece / EN_NACT != story) {
            say_as("STORY", en_story_name(proj.piece / EN_NACT), 0);
            story_wander();                      /* (0.8.3) the story's own Wander, to start */
        }
        mark_dirty();
    }
}

/* ACTS, the keys in banks with a gap between them. White: F3 G3 A3 B3 the story's four acts; (C4 a gap); D4 .. D5 the
 * eight stories; (E5 a gap); F5 G5 the two stings. Black: F#3 G#3 A#3 C#4 the pad, bells, bass and drums; F#5 the
 * breakdown. KEY_ACT: an act 0..3; a story 10 + s; else as below; -1 nothing */
/* StoryBox 0.5's keyboard, one zone a job: the acts F3 G3 A3 B3, the mix on the black keys around them (F#3 Pad,
 * G#3 Melody, A#3 Bass, C#4 Drums, D#4 the breakdown); the stories on the white keys from middle C (C4 .. E5); the
 * stings on the top black keys (C#5 D#5 F#5); F#4 G#4 A#4, F5 G5 spare. The stories by whose: C4 D4 E4 Zach's (Inside,
 * Fly, Fast and Slow), F4 .. B4 (Palm Wine, Market, Rooftop, Sleep), C5 D5 E5 the show's (Pre-show, Intermission,
 * Post Show) */
#define BLACK_KEY(k) ((0x0252A52Au >> (k)) & 1u)   /* F#3 G#3 A#3 C#4 D#4 F#4 G#4 A#4 C#5 D#5 F#5 */
static const int8_t KEY_ACT[NKEYS] = {0, 30, 1, 31, 2, 32, 3, 15, 41, 16, 40, 14, 12, 50, 13, 51, 19, 52, 11, 10, 53, 17, -1, 18, -1, -1, -1};   /* (0.8.13:
                                                  * the one-shots F#3 G#3 A#3, the drum solo C#4, Break D#4, the mutes
                                                  * F#4 G#4 A#4 C#5) */
static const char *const TRACK_NAME[4] = {"PAD", "MELODY", "BASS", "DRUMS"};
static void mutes_apply(void)                  /* what is heard: the solos if any, else all but the mutes */
{
    en_mute(ui.solos ? (uint32_t)(~ui.solos & 15u) : ui.mutes);
}
#define KEY_STING 30                          /* C#5 D#5 F#5: the story's stings */
#define KEY_BREAK 40                          /* D#4: the breakdown */
#define KEY_SOLO 41                           /* (0.8.13) C#4: the drum solo */
#define KEY_TRACK 50                          /* F#3 G#3 A#3 C#4: the pad, the melody, the bass, the drums (tap mute, hold solo) */
static int key_target(int k)
{
    int v = (unsigned)k < NKEYS ? KEY_ACT[k] : -1;
    if (v < 0 || v >= KEY_STING)
        return -1;
    if (v < EN_NACT)                            /* an act of the story playing (or about to) */
        return (tr.pending >= 0 ? tr.pending : tr.on ? tr.piece : proj.piece) / EN_NACT * EN_NACT + v;
    v -= 10;                                    /* a story, from its first act */
    return v < EN_NSTORY ? v * EN_NACT : -1;
}

/* ------------------------------------------------------------ Bluetooth --- */
/* StoryBox 0.6: the sound to headphones and speakers (fm1-base's A2DP source, plat_bta_*). The Bluetooth page lists
 * the speakers known (the last one first) and those found around (it looks while the page is up and nothing plays);
 * Speaker picks one, SAVE connects it or lets it go, SAVE held forgets it. Sound to: the speaker or the FM-1's own
 * (the link kept). (0.6.9: no longer called again at power-on.) While it streams the FM-1's own output is quiet,
 * and the sound comes 150-300 ms late (the speaker's buffer). */
#if !FM1B_BT_AUDIO                              /* (a build without it, the .rfm1: nothing there) */
#define plat_bta_on(x) ((void)(x))
#define plat_bta_scan(x) ((void)(x))
#define plat_bta_found(i, n) ((void)(i), (void)(n), 0)
#define plat_bta_known(i, n) ((void)(i), (void)(n), 0)
#define plat_bta_pick(i) ((void)(i))
#define plat_bta_reconnect(i) ((void)(i), -1)
#define plat_bta_forget(i) ((void)(i))
#define plat_bta_hangup() ((void)0)
#define plat_bta_state() PLAT_BTA_OFF
#define plat_bta_output(x) ((void)(x))
#define plat_bta_out_device() 0
#define plat_bta_lost() PLAT_BTA_LOST_NONE
#endif
#define BT_N 8
#define BT_RECONNECT_AT_BOOT 0                   /* (0.6.9: off. A connection that crashed at power-on crashed again at the
                                                  * next, twice, into safe mode: a speaker is connected by hand) */
static struct {
    int sel, n, last_state, boot_tries, asked;   /* asked: a connect asked for (its no answer said) */
    uint8_t src[BT_N];                           /* a known one (0..3), or 10 + a found one */
    char name[BT_N][17], want[17], conn[17];     /* the list; the one picked (kept by name); the one connecting */
    uint32_t scan_t, boot_t;
} bt;

static void bt_cpy(char *d, const char *s)      /* a name (17 bytes) */
{
    int i;
    for (i = 0; i < 16 && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
}
static int bt_eq(const char *a, const char *b)
{
    int i;
    for (i = 0; i < 17 && a[i] == b[i]; i++)
        if (!a[i])
            return 1;
    return i == 17;
}

static int bt_busy(int st)
{
    return st == PLAT_BTA_PAGING || st == PLAT_BTA_LINKED || st == PLAT_BTA_SETUP || st == PLAT_BTA_STREAMING;
}

static int bt_connecting(void)
{
    int st = plat_bta_state();
    return bt_busy(st) && st != PLAT_BTA_STREAMING;
}

static void bt_list(void)                       /* the known, then the found not known; the pick kept by its name */
{
    char nm[17];
    int i, j, n = 0;
    for (i = 0; i < 4 && n < BT_N; i++)
        if (plat_bta_known(i, nm)) {
            bt_cpy(bt.name[n], nm);
            bt.src[n++] = (uint8_t)i;
        }
    for (i = 0; i < 8 && n < BT_N; i++)
        if (plat_bta_found(i, nm)) {
            for (j = 0; j < n && !bt_eq(bt.name[j], nm); j++)
                ;
            if (j == n) {
                bt_cpy(bt.name[n], nm);
                bt.src[n++] = (uint8_t)(10 + i);
            }
        }
    bt.n = n;
    for (i = 0; i < n && !bt_eq(bt.name[i], bt.want); i++)
        ;
    bt.sel = i < n ? i : 0;
}

static int bt_range(void) { return 1; }     /* (Range: kept for a later build, with a helper in fm1-base for the
                                                 * radio's strength; the build's checks keep BSP registers in the BSP) */
static void bt_power(void) {}
/* (0.8.21) the FM-1's own speaker (and headphones) off: the sound only over USB (and Bluetooth), at MASTER's level
 * (app_render takes it from MASTER itself; the render's gain after the USB recording, APP_GAIN, 0). Not saved: at
 * power-on it is always on, so the FM-1 is never silent without saying why */
volatile uint8_t app_spk_off, app_bt_quiet, app_ctl;   /* (0.9) app_ctl: the Controller mode, silent */
static void bt_knob(int k, int v)
{
    if (k == K_SPK) {
        v = v != 0;
        if (v == !app_spk_off)
            return;
        app_spk_off = (uint8_t)!v;
        plat_usb_audio_full(!v || app_bt_quiet);
        say("FM-1 OUT", v ? "ON" : "OFF: USB ONLY");
        return;
    }
    if (k == K_BTRANGE) {
        v = v < 0 ? 0 : v > 2 ? 2 : v;
        if (v == bt_range())
            return;
        proj.bt_range = (uint8_t)(v + 1);
        mark_dirty();
        say("RANGE", v == 0 ? "NEAR: THE SPEAKER CLOSE" : v == 1 ? "MEDIUM" : "FAR: MORE POWER");
        return;
    }
    if (k == K_BTON) {
        v = v != 0;
        if (v == !proj.bt_off)
            return;
        proj.bt_off = (uint8_t)!v;
        if (v) {
            plat_ble_enable(1);
            plat_bta_on(1);
        } else {
            plat_bta_hangup();
            plat_bta_on(0);
            plat_ble_enable(0);
        }
        mark_dirty();
        say("BLUETOOTH", v ? "ON" : "OFF");
    } else if (k == K_BTOUT) {
        if (plat_bta_state() != PLAT_BTA_STREAMING) {
            say("PLAY ON", "NO SPEAKER YET");
            return;
        }
        plat_bta_output(v != 0);
        say("PLAY ON", v ? "BLUETOOTH SPEAKER" : "FM-1");
    } else if (k == K_BTDEV && bt.n) {
        bt.sel = v < 0 ? 0 : v >= bt.n ? bt.n - 1 : v;
        bt_cpy(bt.want, bt.name[bt.sel]);
        say("PICK", bt.name[bt.sel]);
    }
}

static void bt_save(void)                       /* SAVE on the page: connect the pick, or let it go */
{
    int st = plat_bta_state();
    if (proj.bt_off) {
        say("BLUETOOTH IS OFF", "TURN IT ON FIRST");
        return;
    }
    if (bt_busy(st)) {
        plat_bta_hangup();
        bt.asked = 0;
        say("LET GO", bt.conn);
        return;
    }
    if (!bt.n) {
        say("NO SPEAKER FOUND", "PUT IT IN PAIRING MODE");
        return;
    }
    bt_cpy(bt.conn, bt.name[bt.sel]);
    plat_bta_scan(0);
    if (bt.src[bt.sel] < 10)
        (void)plat_bta_reconnect(bt.src[bt.sel]);
    else
        plat_bta_pick(bt.src[bt.sel] - 10);
    bt.boot_tries = 99;                          /* (asked: no more calling at power-on) */
    bt.asked = 1;
    say("CONNECTING", bt.conn);
}

static void bt_forget(void)                     /* SAVE held on the page: the pick forgotten */
{
    if (!bt.n || bt.src[bt.sel] >= 10) {
        say("NOTHING TO FORGET", 0);
        return;
    }
    if (bt_busy(plat_bta_state()) && bt_eq(bt.conn, bt.name[bt.sel]))
        plat_bta_hangup();
    bt.asked = 0;
    say("FORGOTTEN", bt.name[bt.sel]);
    plat_bta_forget(bt.src[bt.sel]);
    bt.want[0] = 0;
}

static void bt_tick(int page)                   /* every frame: what happened, said; the page looks; power-on calls */
{
    {                                            /* (0.8.24) a Bluetooth speaker playing: the FM-1's own output off for
                                                  * good, the USB recording at MASTER's level */
        const uint8_t q = (uint8_t)(plat_bta_state() == PLAT_BTA_STREAMING && plat_bta_out_device());
        if (q != app_bt_quiet) {
            app_bt_quiet = q;
            plat_usb_audio_full(app_spk_off || q);
        }
    }
    int st, lost;
    uint32_t now = plat_ms();
    char nm[17];
    if (proj.bt_off)
        return;
    if (!bt.boot_t) {                            /* the radio up, and the last speaker called (for 20 s) */
        bt.boot_t = now ? now : 1u;
        plat_bta_on(1);
    }
    st = plat_bta_state();
    if (BT_RECONNECT_AT_BOOT && bt.boot_tries < 6 && now - bt.boot_t > 1500u + 3000u * (uint32_t)bt.boot_tries && !bt_busy(st) &&
        st != PLAT_BTA_SCANNING && st != PLAT_BTA_OFF) {
        if (plat_bta_known(0, nm) && plat_bta_reconnect(0) == 0) {
            bt_cpy(bt.conn, nm);
            st = plat_bta_state();
        }
        bt.boot_tries++;
    }
    if (bt_busy(st))
        bt.boot_tries = 99;
    if (st == PLAT_BTA_STREAMING) {
        static uint32_t pw_t;
        bt.asked = 0;                            /* (answered) */
        if (now - pw_t >= 250u) {                /* (0.7.1-bt: Range, a few times a second; connecting at full) */
            pw_t = now;
            bt_power();
        }
    }
    if ((lost = plat_bta_lost()) != PLAT_BTA_LOST_NONE)
        warn("SPEAKER LOST", bt.conn);
    else if (st != bt.last_state) {
        if (st == PLAT_BTA_STREAMING)
            say("PLAYING ON", bt.conn);
        else if ((st == PLAT_BTA_FAILED || st == PLAT_BTA_REFUSED) && bt.asked)
            say("NO ANSWER FROM", bt.conn);
    }
    bt.last_state = st;
    if (page) {
        bt_list();
        if (!bt_busy(st) && st != PLAT_BTA_SCANNING && (!bt.scan_t || now - bt.scan_t > 12000u)) {
            plat_bta_scan(bt.scan_t ? 2 : 1);    /* looking, the list kept after the first */
            bt.scan_t = now;
        }
    } else if (bt.scan_t) {
        if (st == PLAT_BTA_SCANNING)
            plat_bta_scan(0);
        bt.scan_t = 0;
    }
}

/* ------------------------------------------------------------ values --- */
/* (0.9) the Controller: with a channel set, the keys (while they play, LEAD) send MIDI notes instead of the lead's
 * sound, OCT- / OCT+ on its page move them an octave, and its page's four knobs send CC 20..23: for Loopy Pro, or
 * anything listening over USB */
static uint32_t ctl_ch(void) { return proj.ctrl >= 1 && proj.ctrl <= 16 ? proj.ctrl - 1u : 0u; }
static void ctrl_out(uint32_t st, uint32_t d1, uint32_t d2)   /* over USB and Bluetooth MIDI, whichever listens */
{
    plat_midi_send(st >> 4 | st << 8 | d1 << 16 | d2 << 24, TO_USB | TO_BLE_HOST);
    ui.ctl_last[0] = (uint8_t)st;
    ui.ctl_last[1] = (uint8_t)d1;
    ui.ctl_last[2] = (uint8_t)d2;
}
static void ctrl_notes_off(void)                /* every key's note sent out: let go */
{
    int i;
    for (i = 0; i < NKEYS; i++)
        if (ui.kout[i]) {
            ctrl_out(0x80u | ctl_ch(), ui.kout[i] - 1u, 0);
            ui.kout[i] = 0;
        }
}
static void ctrl_key(int i, int down)            /* a key: its note out (the Lead's Octave applies) */
{
    if (down) {
        int n = 53 + i + 12 * ui.ctl_oct;
        while (n > 127)
            n -= 12;
        while (n < 0)
            n += 12;
        if (ui.kout[i])
            ctrl_out(0x80u | ctl_ch(), ui.kout[i] - 1u, 0);
        ctrl_out(0x90u | ctl_ch(), (uint32_t)n, 100);
        ui.kout[i] = (uint8_t)(n + 1);
    } else if (ui.kout[i]) {
        ctrl_out(0x80u | ctl_ch(), ui.kout[i] - 1u, 0);
        ui.kout[i] = 0;
    }
}

static void knob_set(int k, int v);
static void set_view(int v);
static void ctl_set(int on)                     /* (0.9) the Controller mode: StoryBox rests, silent, and everything sends
                                                  * MIDI; out: back where it was */
{
    int i;
    if (on == ui.ctl)
        return;
    if (on) {
        if (ui.lead)
            for (i = 0; i < NKEYS; i++)
                if (ui.keys >> i & 1u)
                    en_lead_off(53 + i);
        ui.fx_held = ui.fx_latch = 0;
        ui.fx_back = 0;
        en_fx(0);
        ui.ctl_was = en_playing;
        if (en_playing)
            en_play(0);
        ui.ctl_back = ui.view;
        ui.ctl = 1;
        app_ctl = 1;
        ui.key_held = ui.keys;                   /* (what is down now does nothing until let go) */
        ui.btn_used |= ui.btn;
        set_view(V_CTRL);
        say("CONTROLLER", "ALL SENDS MIDI");   /* (0.10.23: shorter, clear of the badge) */
    } else {
        ctrl_notes_off();
        ui.ctl = 0;
        app_ctl = 0;
        ui.btn_used |= ui.btn;
        ui.key_held |= ui.keys;
        set_view(ui.ctl_back < NPAGES ? ui.ctl_back : V_STORY);
        if (ui.ctl_was)
            en_play(1);
        say("STORYBOX", "BACK");
    }
}
static void turn(int role, int k, int32_t e);
static int32_t enc_in(int n);
static void pick_open(int from);
static void ctl_input(uint32_t btn, uint32_t keys)   /* (0.9) the Controller mode's panel */
{
    uint32_t ch = btn ^ ui.btn, kc = keys ^ ui.keys, now = plat_ms(), i;
    int32_t e;
    ui.btn = btn;
    ui.keys = keys;
    for (i = 0; i < NB; i++) {
        const uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (i == B_GLO) {                        /* twice: (0.10) the modes */
            if (btn & m) {
                if (now - ui.glo_t < 450u) {
                    ui.glo_t = 0;
                    pick_open(2);
                    return;
                }
                ui.glo_t = now;
            }
            continue;
        }
        if (i == B_OCTDN || i == B_OCTUP) {      /* the keys an octave down / up */
            if (btn & m) {
                char t[4];
                int o = ui.ctl_oct + (i == B_OCTUP ? 1 : -1);
                if (o >= -4 && o <= 3) {
                    ctrl_notes_off();
                    ui.ctl_oct = (int8_t)o;
                }
                t[0] = ui.ctl_oct < 0 ? '-' : '+';
                t[1] = (char)('0' + (ui.ctl_oct < 0 ? -ui.ctl_oct : ui.ctl_oct));
                t[2] = 0;
                say("OCTAVE", t);
            }
            continue;
        }
        if (ui.btn_used & m) {                   /* held from before: nothing */
            if (!(btn & m))
                ui.btn_used &= ~m;
            continue;
        }
        ctrl_out(0xB0u | ctl_ch(), CC_BTN + i, btn & m ? 127u : 0u);   /* any other button: its CC, held 127, let go 0 */
    }
    for (i = 0; i < NKEYS; i++) {
        if (!(kc >> i & 1u))
            continue;
        if (ui.key_held >> i & 1u) {             /* held from before: nothing until let go */
            if (!(keys >> i & 1u))
                ui.key_held &= ~(1u << i);
            continue;
        }
        ctrl_key((int)i, (int)(keys >> i & 1u));
    }
    {
        uint32_t pkt;
        while (plat_midi_in(&pkt, 0))            /* (MIDI in: let go of; StoryBox rests) */
            ;
    }
    if ((e = enc_in(EN_SELECT)) != 0) {          /* SELECT: the channel */
        int c = (int)ctl_ch() + 1 + (e > 0 ? 1 : -1);
        char t[4];
        c = c < 1 ? 1 : c > 16 ? 16 : c;
        if (c != (int)ctl_ch() + 1) {
            ctrl_notes_off();
            proj.ctrl = (uint8_t)c;
            mark_dirty();
        }
        itoa_u((uint32_t)c, t);
        say("CHANNEL", t);
    }
    for (i = 0; i < 4; i++)
        if ((e = enc_in(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, K_CC1 + (int)i, e);
            ui.touched = (int8_t)i;
            ui.touch_until = now + 1200u;
        }
    if ((e = enc_in(EN_PRESET)) != 0)
        turn(EN_PRESET, K_CC5, e);
    if ((e = enc_in(EN_ALGO)) != 0)
        turn(EN_ALGO, K_CC6, e);
    if (btn || keys || ch || kc)
        ui.act_t = now;
}

/* (0.10.6) Groove's Sound knob: the lane's own sounds, then Saw, Square, PWM */
#define G_NSYN 9                                 /* (0.10.11: the Saw gone; the groove-box classics) */
static const char *const G_SYN_NAME[G_NSYN] = {"Square", "PWM", "Whine", "Clav", "DX EP", "Wurli", "Brass", "Reese", "Choir"};
static const char *const G_LRATE_NAME[10] = {"Free", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T"};
static const char *const G_LSHAPE_NAME[5] = {"Smooth", "Ramp up", "Ramp dn", "Square", "Random"};
static const char *const G_LTGT_NAME[4] = {"Filter", "Volume", "Pitch", "Pan"};
static void g_knobs(void);
static int g_mute_lane(int i)                   /* SEL held: the key for each lane's mute (StoryBox's, and D#5 the Lead's) */
{
    return i == 13 ? 0 : i == 15 ? 1 : i == 17 ? 2 : i == 20 ? 3 : i == 22 ? 4 : -1;
}
static int g_own_p(int l) { return l == 0 ? P_PADTONE : l == 1 ? P_MSOUND : l == EN_GL_LEAD ? P_LSOUND : P_BSOUND; }
/* (0.10.15) each lane its own sounds, none twice: its instrument's own (a value), then synths (100 + the synth) */
static const uint8_t G_PAL0[] = {0, 1, 2, 3, 109, 107, 102};          /* Pad: Rhodes Voices Strings Organ, Choir Brass PWM */
static const uint8_t G_PAL1[] = {0, 1, 2, 3, 5, 6, 7, 104, 105, 106}; /* Keys: Bells Kalimba Marimba Vibes Glass Felt piano
                                                  * Koto, Clav DX EP Wurli */
static const uint8_t G_PAL2[] = {0, 1, 2, 3, 5, 108, 101};            /* Bass: Round Upright Synth Sub Thump, Reese Square */
static const uint8_t G_PAL4[] = {2, 3, 4, 8, 5, 7, 103, 104, 105, 106, 107};   /* Lead: Flute Guitar Rhodes Piano
                                                  * (0.10.25) Violin Slide, Whine Clav DX EP Wurli Brass (0.10.19) */
static int g_pal_n(int l);
static const uint8_t *g_pal(int l, int *n)
{
    *n = l == 0 ? (int)sizeof G_PAL0 : l == 1 ? (int)sizeof G_PAL1 : l == 2 ? (int)sizeof G_PAL2 : (int)sizeof G_PAL4;
    return l == 0 ? G_PAL0 : l == 1 ? G_PAL1 : l == 2 ? G_PAL2 : G_PAL4;
}
static int g_pal_n(int l)
{
    int n;
    (void)g_pal(l, &n);
    return n;
}
static int g_snd_idx(int l)                      /* the lane's sound now: its place in the lane's list */
{
    int n, i;
    const uint8_t *p = g_pal(l, &n);
    const int e = ui.gsyn[l] ? 100 + ui.gsyn[l] : proj.par[g_own_p(l)];
    for (i = 0; i < n; i++)
        if (p[i] == e)
            return i;
    return 0;
}
static void cpy(char *b, const char *n)
{
    while ((*b++ = *n++))
        ;
}
static int sy_kget(int i);                      /* (0.10.26) Synth's knobs (synth_ui.c) */
static void sy_kset(int i, int v);
static void sy_krange(int i, int *lo, int *hi);
static void sy_ktext(int i, char *b);
static uint8_t lab_mem;                          /* (0.10.30) the memory tests: 0 off, 1 the reverb at half rate, 2 the
                                                  * tape 8-bit, 3 both; not saved, off at power-on */
static const char *const LAB_NAME[4] = {"Off", "Reverb", "Tape", "Both"};
#define K_NAT(k) ((k) >= K_RAIN && (k) <= K_THUNDER)
static int knob_get(int k)
{
    if (k == K_LABMEM)
        return lab_mem;
    if (K_NAT(k))                                /* (0.10.31) Rain, Night, Thunder */
        return proj.nature[k - K_RAIN];
    if (k >= K_SY0 && k <= K_SY3)
        return sy_kget(k - K_SY0);
    if (k < P_NPARAMS)
        return proj.par[k];
    if (k == K_LEDS)
        return proj.leds;
    if (k == K_CPU)
        return (int)plat_cpu_pct();
    if (k == K_PLAYMODE)
        return proj.vibe;
    if (k == K_WANDER)
        return proj.wander;
    if (k == K_FADE)
        return proj.fade;
    if (k == K_ACT)
        return tr_shown_act();
    if (k == K_TIMER)
        return ui.timer;
    if (k == K_ANSWER)
        return proj.answer;
    if (k == K_BTSPK)                            /* (0.10.23) 0 Bluetooth off; 1 .. the speakers found */
        return proj.bt_off ? 0 : bt.sel + 1;
    if (k == K_SNDTO)                            /* (0.10.23) 0 the FM-1, 1 the Bluetooth speaker, 2 USB only */
        return app_spk_off ? 2 : plat_bta_state() == PLAT_BTA_STREAMING ? plat_bta_out_device() : ui.snd_want;
    if (k == K_BTDEV)
        return bt.sel;
    if (k == K_BTOUT)
        return plat_bta_out_device();
    if (k == K_BTON)
        return !proj.bt_off;
    if (k == K_BTRANGE)
        return bt_range();
    if (k == K_SPK)
        return !app_spk_off;
    if (k >= K_CC1 && k <= K_CC6)
        return ui.cc[k - K_CC1];
    if (k == K_GLEN)
        return ui.glen[ui.glane];
    {
        const int l = ui.glane;
        if (k == K_GSND)
            return g_snd_idx(l);
        if (k == K_GQ)
            return ui.gq[l];
        if (k == K_GKIT)
            return ui.gkit;
        if (k == K_GPUMP)
            return ui.gpump;
        if (k == K_GDJ)
            return ui.gdj + 50;
        if (k >= K_FECHO && k <= K_FWOB)
            return ui.gfx[l][k - K_FECHO];
        if (k == K_GCUT || k == K_LRATE || k == K_LAMT || k == K_LSHAPE || k == K_LTGT)
            return k == K_GCUT ? ui.gcut[l] : k == K_LRATE ? ui.glr[l] : k == K_LAMT ? ui.gla[l] : k == K_LSHAPE ? ui.gls[l] : ui.glt[l];
    }
    if (k == K_VGRAV || k == K_VLEVEL || k == K_VSKY || k == K_VGLOW)
        return k == K_VGRAV ? viz.grav : k == K_VLEVEL ? viz.level : k == K_VSKY ? proj.sky : viz.glow;
    return 0;
}
static void knob_range(int k, int *lo, int *hi)
{
    if (k == K_LABMEM || K_NAT(k)) {
        *lo = 0, *hi = k == K_LABMEM ? 3 : 100;
        return;
    }
    if (k >= K_SY0 && k <= K_SY3) {
        sy_krange(k - K_SY0, lo, hi);
        return;
    }
    if (k < P_NPARAMS) {
        *lo = en_param_info(k)->lo;
        *hi = en_param_info(k)->hi;
    } else {
        *lo = 0;
        *hi = k == K_LEDS ? 2 : k == K_FADE ? NFADE - 1 : k == K_CPU || k == K_WANDER ? 100 : k == K_PLAYMODE ? 1 :
              k == K_ACT ? EN_NACT - 1 : k == K_TIMER ? 4 : k == K_ANSWER ? 100 : k == K_BTDEV ? (bt.n ? bt.n - 1 : 0) : k == K_BTSPK ? (bt.n ? bt.n : 1) : k == K_SNDTO ? 2 :
              k == K_BTOUT || k == K_BTON || k == K_SPK ? 1 : k == K_BTRANGE ? 2 : k == K_VGRAV ? 71 :
              k == K_VLEVEL || k == K_VGLOW ? 100 : k == K_VSKY ? 4 : k >= K_CC1 && k <= K_CC6 ? 127 : k == K_GLEN ? NGLENS - 1 :
              k == K_GSND ? g_pal_n(ui.glane) - 1 : k == K_GCUT || k == K_LAMT ? 100 : k == K_LRATE ? 9 :
              k == K_LSHAPE ? 4 : k == K_LTGT ? 3 : k == K_GQ ? 2 : k == K_GKIT ? EN_NKIT - 1 : (k >= K_FECHO && k <= K_FWOB) || k == K_GPUMP || k == K_GDJ ? 100 : 0;
    }
}
static const char *knob_name(int k)
{
    if (k < P_NPARAMS)
        return en_param_info(k)->name;
    if (k == K_LABMEM || K_NAT(k))
        return k == K_LABMEM ? "Mem test" : k == K_RAIN ? "Rain" : k == K_NIGHT ? "Night" : "Thunder";
    return k == K_LEDS ? "Lights" : k == K_CPU ? "CPU" : k == K_PLAYMODE ? "Mode" : k == K_WANDER ? (!proj.wander ? "Wander" : proj.wander <= 50 ? "In order" : "Roaming") :
           k == K_FADE ? "Fade" : k == K_ACT ? "Act" : k == K_TIMER ? "Sleep" : k == K_ANSWER ? "Answer" :
           k == K_BTSPK ? "Speaker" : k == K_SNDTO ? "Sound to" : k == K_BTDEV ? "Pick" : k == K_BTOUT ? "Play on" : k == K_BTON ? "Bluetooth" : k == K_BTRANGE ? "Range" : k == K_SPK ? "FM-1 out" : k == K_VGRAV ? "Gravity" : k == K_VLEVEL ? "Tide" : k == K_VSKY ? "Sky" : k == K_VGLOW ? "Glow" : k >= K_CC1 && k <= K_CC6 ? "CC" : k == K_GLEN ? "Length" : k == K_GKIT ? "Kit" : k == K_GSND ? "Sound" : k == K_GCUT ? "Cutoff" :
           k == K_LRATE ? "Speed" : k == K_LAMT ? "Amount" : k == K_LSHAPE ? "Shape" : k == K_LTGT ? "Moves" : k == K_GQ ? "Quantize" : k == K_FECHO ? "Echo" : k == K_FSPACE ? "Space" :
           k == K_FGRIT ? "Grit" : k == K_FWOB ? "Wobble" : k == K_GPUMP ? "Pump" : k == K_GDJ ? "Filter" : "";
}
static void knob_text(int k, char *b)
{
    int v = knob_get(k);
    if (k == K_LABMEM) {
        cpy(b, LAB_NAME[v & 3]);
        return;
    }
    if (K_NAT(k)) {
        itoa_u((uint32_t)v, b);
        return;
    }
    if (k >= K_SY0 && k <= K_SY3) {
        sy_ktext(k - K_SY0, b);
        return;
    }
    if (k < P_NPARAMS) {
        en_param_text(k, v, b);
    } else if (k == K_LEDS) {                    /* On: the keys, and the unlit buttons glow; Keys: no glow */
        const char *n = v == 2 ? "Keys" : v ? "On" : "Off";
        while ((*b++ = *n++))
            ;
    } else if (k == K_CPU) {
        itoa_u((uint32_t)v, b);
        while (*b)
            b++;
        *b++ = '%';
        *b = 0;
    } else if (k == K_PLAYMODE || k == K_ACT) {
        const char *n = k == K_ACT ? en_act_name(tr_goal() / EN_NACT * EN_NACT + v) : v ? "Vibe" : "Perform";
        int j = 0;
        while (n[j] && j < 9) {
            b[j] = n[j];
            j++;
        }
        b[j] = 0;
    } else if (k >= K_CC1 && k <= K_CC6) {
        itoa_u((uint32_t)v, b);
    } else if (k == K_GKIT) {                    /* (0.10.22) */
        cpy(b, EN_KIT_NAME[(unsigned)v < EN_NKIT ? v : 0]);
    } else if (k == K_GSND) {                    /* (0.10.6) its own sound by name, or a synth */
        int n;
        const uint8_t *pl = g_pal(ui.glane, &n);
        const int e = pl[v < 0 ? 0 : v >= n ? n - 1 : v];
        if (e < 100)
            en_param_text(g_own_p(ui.glane), e, b);
        else
            cpy(b, G_SYN_NAME[e - 101 < G_NSYN ? e - 101 : 0]);
    } else if (k == K_GDJ) {                     /* (0.10.18) Low .. Off .. High */
        const int d = v - 50;
        if (d > -2 && d < 2)
            cpy(b, "Off");
        else {
            cpy(b, d < 0 ? "Low " : "High ");
            itoa_u((uint32_t)(d < 0 ? -d : d) * 2u, b + (d < 0 ? 4 : 5));
        }
    } else if (k == K_GQ) {
        static const char *const Q[3] = {"Off", "Light", "Tight"};
        cpy(b, Q[v > 2 || v < 0 ? 0 : v]);
    } else if (k == K_LRATE || k == K_LSHAPE || k == K_LTGT) {
        cpy(b, k == K_LRATE ? G_LRATE_NAME[v < 10 ? v : 0] : k == K_LSHAPE ? G_LSHAPE_NAME[v < 5 ? v : 0] : G_LTGT_NAME[v & 3]);
    } else if (k == K_GCUT || k == K_LAMT || (k >= K_FECHO && k <= K_FWOB) || k == K_GPUMP) {
        itoa_u((uint32_t)v, b);
    } else if (k == K_GLEN) {                    /* (0.10) Auto, or beats */
        cpy(b, G_LEN_NAME[v >= 0 && v < NGLENS ? v : 0]);   /* (0.10.23: in bars) */
    } else if (k == K_VGRAV || k == K_VSKY || k == K_VLEVEL || k == K_VGLOW) {   /* (0.8.25) the Visualizer's: degrees;
                                                  * the sky by name; Tide and Glow as numbers */
        const char *n = k == K_VSKY ? VIZ_SKY_NAME[v < 5 ? v : 1] : 0;
        int j = 0;
        if (!n) {
            itoa_u((uint32_t)v * (k == K_VGRAV ? 5u : 1u), b);
            return;
        }
        while (n[j] && j < 10) {
            b[j] = n[j];
            j++;
        }
        b[j] = 0;
    } else if (k == K_BTSPK || k == K_SNDTO) {   /* (0.10.23) */
        if (k == K_SNDTO || !v || !bt.n)
            cpy(b, k == K_SNDTO ? (v == 2 ? "USB only" : v ? "BT speaker" : "FM-1") : !v ? "Off" : "Search");
        else {         /* which of the list: "2/3" (its name on the page below) */
            itoa_u((uint32_t)v, b);
            while (*b)
                b++;
            *b++ = '/';
            itoa_u((uint32_t)bt.n, b);
        }
    } else if (k == K_BTDEV && bt.n) {           /* which of the list: "2/3" (its name on the page below) */
        itoa_u((uint32_t)v + 1u, b);
        while (*b)
            b++;
        *b++ = '/';
        itoa_u((uint32_t)bt.n, b);
    } else if (k == K_ANSWER || k == K_BTOUT || k == K_BTON || k == K_BTDEV || k == K_BTRANGE || k == K_SPK) {
        const char *n = k == K_SPK ? (v ? "On" : "Off") : k == K_BTRANGE ? (v == 0 ? "Near" : v == 1 ? "Medium" : "Far") : k == K_ANSWER ? (v ? 0 : "Off") : k == K_BTOUT ? (v ? "BT speaker" : "FM-1") : k == K_BTON ? (v ? "On" : "Off") :
                        bt.n ? bt.name[v] : "None";
        int j = 0;
        if (!n) {
            itoa_u((uint32_t)v, b);
            return;
        }
        while (n[j] && j < 10) {
            b[j] = n[j];
            j++;
        }
        b[j] = 0;
    } else if (k == K_TIMER) {                    /* the sleep timer: off, or the minutes left (rounded up) */
        if (!v) {
            const char *n = "Off";
            while ((*b++ = *n++))
                ;
        } else {
            uint32_t left = ui.timer_end - plat_ms();
            itoa_u((left + 59999u) / 60000u, b);
            while (*b)
                b++;
            *b++ = 'm';
            *b = 0;
        }
    } else if (k == K_WANDER && !v) {             /* 0: Perform, the acts wait for you */
        const char *n = "Perform";
        while ((*b++ = *n++))
            ;
    } else if (k == K_WANDER) {                   /* Vibe: moves on every N phrases, in order up to 50, then roaming */
        {                                         /* how long an act lasts, at this tempo */
            uint32_t sec = (wander_phrases() * line_ms() + 500u) / 1000u;
            if (sec < 60u) {
                itoa_u(sec, b);
                while (*b)
                    b++;
                *b++ = 's';
            } else {
                itoa_u(sec / 60u, b);
                while (*b)
                    b++;
                *b++ = ':';
                *b++ = (char)('0' + sec % 60u / 10u);
                *b++ = (char)('0' + sec % 10u);
            }
            *b = 0;
        }
    } else if (k == K_FADE) {
        uint32_t sec = fade_ms() / 1000u;
        if (sec < 60u) {
            itoa_u(sec, b);
            while (*b)
                b++;
            *b++ = 's';
            *b = 0;
        } else {
            itoa_u(sec / 60u, b);
            while (*b)
                b++;
            *b++ = ':';
            *b++ = (char)('0' + sec % 60u / 10u);
            *b++ = (char)('0' + sec % 10u);
            *b = 0;
        }
    } else {
        b[0] = 0;
    }
}

static void knob_set(int k, int v)
{
    int lo, hi;
    if (k == K_CPU || k == K_NONE)
        return;
    if (k == K_LABMEM) {
        v = v < 0 ? 0 : v > 3 ? 3 : v;
        if (v != lab_mem) {
            lab_mem = (uint8_t)v;
            en_lab(v & 1, v >> 1 & 1);
            say("MEM TEST", v == 0 ? "OFF" : v == 1 ? "REVERB HALF RATE" : v == 2 ? "TAPE 8-BIT" : "BOTH");
        }
        return;
    }
    if (K_NAT(k)) {
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        if (v != proj.nature[k - K_RAIN]) {
            proj.nature[k - K_RAIN] = (uint8_t)v;
            en_nature(k - K_RAIN, v);
            mark_dirty();
        }
        return;
    }
    if (k >= K_SY0 && k <= K_SY3) {
        sy_kset(k - K_SY0, v);
        return;
    }
    if (k == K_VGRAV) {                          /* (0.8.25) round and round */
        viz.grav = (uint8_t)(((v % 72) + 72) % 72);
        return;
    }
    if (k == K_VLEVEL || k == K_VSKY || k == K_VGLOW) {
        const int hi = k == K_VSKY ? 4 : 100;
        v = v < 0 ? 0 : v > hi ? hi : v;
        if (k == K_VLEVEL)
            viz.level = (uint8_t)v;
        else if (k == K_VSKY) {
            if (proj.sky != (uint8_t)v) {        /* (0.8.26) kept: the interface's colours too */
                proj.sky = (uint8_t)v;
                ui.dirty = 1;
            }
        } else
            viz.glow = (uint8_t)v;
        return;
    }
    if (k == K_BTSPK) {                          /* (0.10.23) Off, or a speaker (Bluetooth on to look) */
        if (v <= 0)
            bt_knob(K_BTON, 0);
        else {
            if (proj.bt_off)
                bt_knob(K_BTON, 1);
            if (bt.n)
                bt_knob(K_BTDEV, v - 1);
        }
        return;
    }
    if (k == K_SNDTO) {                          /* (0.10.23) the FM-1, the Bluetooth speaker, or USB only */
        v = v < 0 ? 0 : v > 2 ? 2 : v;
        if (v == 2) {
            bt_knob(K_SPK, 0);
            return;
        }
        if (app_spk_off)
            bt_knob(K_SPK, 1);
        ui.snd_want = (uint8_t)v;                /* (no speaker yet: kept, so the next click on goes to USB only) */
        if (v || plat_bta_state() == PLAT_BTA_STREAMING)
            bt_knob(K_BTOUT, v);
        return;
    }
    if (k == K_BTDEV || k == K_BTOUT || k == K_BTON || k == K_BTRANGE || k == K_SPK) {
        bt_knob(k, v);
        return;
    }
    if (k == K_GLEN) {                           /* (0.10) Groove: the picked lane's length, now (or for its first pass) */
        v = v < 0 ? 0 : v > NGLENS - 1 ? NGLENS - 1 : v;
        if (v != ui.glen[ui.glane]) {
            ui.glen[ui.glane] = (uint8_t)v;
            en_glen(ui.glane, G_LENS[v]);
        }
        return;
    }
    if (k >= K_FECHO && k <= K_FWOB) {           /* (0.10.15) the lane's effects */
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        ui.gfx[ui.glane][k - K_FECHO] = (uint8_t)v;
        en_gset(ui.glane, 8 + (k - K_FECHO), v);
        return;
    }
    if (k == K_GDJ) {                            /* (0.10.18) the DJ filter, a knob: the middle off */
        v = v < 2 ? 2 : v > 98 ? 98 : v;
        if (v > 47 && v < 53)
            v = 50;
        ui.gdj = (int8_t)(v - 50);
        en_gset(0, 6, v);
        return;
    }
    if (k == K_GPUMP) {                          /* (0.10.17) Pump, a knob */
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        ui.gpump = (uint8_t)v;
        en_gset(0, 7, v);
        return;
    }
    if (k == K_GQ) {                             /* (0.10.14) Quantize, a knob */
        v = v < 0 ? 0 : v > 2 ? 2 : v;
        ui.gq[ui.glane] = (uint8_t)v;
        en_gquant_lane(ui.glane, v);
        return;
    }
    if (k == K_GKIT) {                           /* (0.10.22) the Drums lane's kit */
        v = v < 0 ? 0 : v > EN_NKIT - 1 ? EN_NKIT - 1 : v;
        ui.gkit = (uint8_t)v;
        en_gset(EN_GL_DRUMS, 12, v);
        return;
    }
    if (k >= K_GSND && k <= K_LTGT) {            /* (0.10.6) Groove's sound and LFO knobs */
        const int l = ui.glane, old = knob_get(k);
        int lo, hi;
        knob_range(k, &lo, &hi);
        v = v < lo ? lo : v > hi ? hi : v;
        if (k == K_LTGT && v == 2 && (l == EN_GL_DRUMS || ((l == EN_GL_KEYS || l == EN_GL_LEAD) && !ui.gsyn[l])))
            v = old < 2 ? 3 : 1;                 /* (no Pitch for the drums, or the bells) */
        if (v == old)
            return;
        if (k == K_GSND) {
            int n;
            const uint8_t *pl = g_pal(l, &n);
            const int e = pl[v < 0 ? 0 : v >= n ? n - 1 : v];
            if (e < 100) {
                proj.par[g_own_p(l)] = (int16_t)e;
                en_set(g_own_p(l), e);
                ui.gsyn[l] = 0;
            } else
                ui.gsyn[l] = (uint8_t)(e - 100);
            en_gset(l, 0, ui.gsyn[l]);
            g_knobs();
        } else {
            uint8_t *u = k == K_GCUT ? ui.gcut : k == K_LRATE ? ui.glr : k == K_LAMT ? ui.gla : k == K_LSHAPE ? ui.gls : ui.glt;
            u[l] = (uint8_t)v;
            en_gset(l, k == K_GCUT ? 1 : k == K_LRATE ? 2 : k == K_LAMT ? 3 : k == K_LSHAPE ? 4 : 5, v);
        }
        return;
    }
    if (k >= K_CC1 && k <= K_CC6) {              /* (0.9) a Controller knob: its CC, on the Controller's channel */
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        if (v != ui.cc[k - K_CC1]) {
            ui.cc[k - K_CC1] = (uint8_t)v;
            if (ui.ctl)
                ctrl_out(0xB0u | ctl_ch(), (uint32_t)(CC_FIRST + k - K_CC1), (uint32_t)v);
        }
        return;
    }
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (ui.groove && k == P_PADTONE && v > 3)    /* (0.10.5) Groove's Pad: Rhodes, Voices, Strings, Organ (no Horns) */
        v = 3;
    if (v == knob_get(k))
        return;
    if (k < P_NPARAMS && ui.groove) {            /* (0.10.5) Groove's own: not the story's, nothing to save */
        proj.par[k] = (int16_t)v;
        en_set(k, v);
        return;
    }
    if (k < P_NPARAMS) {
        proj.par[k] = (int16_t)v;
        en_set(k, v);
        tr_hands_on(k, v);                       /* a transition leaves a knob you turn where you put it */
    } else if (k == K_LEDS) {
        proj.leds = (uint8_t)v;
    } else if (k == K_PLAYMODE) {
        proj.vibe = (uint8_t)v;
        tr.phrases = 0;
        say("MODE", v ? "VIBE" : "PERFORM");
    } else if (k == K_WANDER) {
        if (!proj.wander != !v)
            say("MODE", v ? "VIBE" : "PERFORM");
        proj.wander = (uint8_t)v;
        tr.phrases = 0;
    } else if (k == K_FADE) {
        proj.fade = (uint8_t)v;
    } else if (k == K_ANSWER) {
        if (!proj.answer != !v || (proj.answer > 50) != (v > 50))
            say(v > 50 ? "IMPROVISING" : "ANSWER", v > 50 ? "ITS OWN LEADS, AND ANSWERS" : v ? "ON" : "OFF");
        proj.answer = (uint8_t)v;
        en_answer(v);
    } else if (k == K_ACT) {
        tr_queue(tr_goal() / EN_NACT * EN_NACT + v, 0);
        return;
    } else if (k == K_TIMER) {                   /* 15, 30, 45 or 60 minutes from now, the last three fading out */
        ui.timer = (uint8_t)v;
        ui.timer_end = plat_ms() + (uint32_t)v * 15u * 60000u;
        en_fade = 1.0f;
        say("SLEEP", v ? "TIMER ON" : "TIMER OFF");
        return;
    }
    mark_dirty();
}

/* (0.8) Answer in five steps, on OCT- / OCT+: Off, a short answer (to the last few notes), a long one (the whole
 * phrase), sparse improvising, full improvising */
static const uint8_t ANS_V[5] = {0, 25, 50, 70, 100};
static const char *const ANS_N[5] = {"OFF", "SHORT ANSWER", "LONG ANSWER", "SPARSE IMPROV", "FULL IMPROV"};
static int ans_cur(void)
{
    int i, b = 0;
    for (i = 1; i < 5; i++)
        if (proj.answer >= ANS_V[i] - 10)
            b = i;
    return b;
}
static void ans_step(int i)
{
    i = i < 0 ? 0 : i > 4 ? 4 : i;
    proj.answer = ANS_V[i];
    en_answer(ANS_V[i]);
    say("ANSWER", ANS_N[i]);
}

/* knob acceleration by speed (X0X's): a few clicks are one step each however quick, so small
 * corrections stay exact; a longer quick turn speeds up to 8 a detent, so half a turn sweeps 0-100.
 * Small ranges never accelerate. */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    return s * (int32_t)m;
}

static void turn(int role, int k, int32_t e)
{
    int lo, hi;
    if (!e || k == K_NONE || k == K_CPU)
        return;
    knob_range(k, &lo, &hi);
    knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}

/* ------------------------------------------------------------- the pool --- */
static void toggle_note(int pc)                 /* a key: its note in or out of the scale */
{
    int rel = (pc - proj.par[P_ROOT] + 12) % 12;
    uint32_t p = proj.pool ^ (1u << rel);
    if (rel == 0) {
        warn("THE ROOT STAYS", "(SETUP)");
        return;
    }
    if (pool_count(p) < 3) {
        warn("3 NOTES", "AT LEAST");
        return;
    }
    proj.pool = (uint16_t)p;
    en_pool(p);
    say(p >> rel & 1u ? "ADDED" : "REMOVED", EN_NOTE_NAME[pc]);
    mark_dirty();
}

static void set_piece(int i)                    /* the piece playing kept as it is; piece i as it was left */
{
    project_piece(i);
    project_apply();
    en_seed(plat_ms());
    en_regrow();
    say_as("PIECE", piece_name(proj.piece), 0);
    sp_piece();                                  /* a screen reader: the piece with its key and tempo */
    mark_dirty();
}

/* ------------------------------------------------------------ buttons --- */
static void set_view(int v)
{
    ui.view = (uint8_t)v;
    ui.touched = -1;
}

static void lead_set(int on)                    /* LEAD on (ACTS off) or off (its notes let go) */
{
    int i;
    if (!on)
        for (i = 0; i < NKEYS; i++)
            if (ui.keys >> i & 1u)
                en_lead_off(53 + i);
    ui.lead = (uint8_t)on;
    ui.acts = (uint8_t)!on;                      /* the keys: the lead, or the acts */
    if (on)
        set_view(V_LEAD);
    else if (ui.view == V_LEAD)
        set_view(V_STORY);
    say(on ? "LEAD" : "ACTS", on ? EN_LEAD_NAME[proj.par[P_LSOUND]] : "ON THE KEYS");
}

static void button(int b)
{
    int v;
    if (b == B_HOME) {                           /* HOME: the story (its page; the keys back to the acts) */
        if (ui.lead)
            lead_set(0);
        ui.acts = 1;
        set_view(V_STORY);
        say("STORY", "ACTS ON THE KEYS");
        return;
    }
    if (b == B_EDIT) {                           /* EDIT: the keys play the lead, again: back to the acts (held: the
                                                  * next chord) */
        lead_set(!ui.lead);
        return;
    }
    for (v = 0; v < NVIEWS; v++)                 /* a page's button: its page */
        if (VIEW_BTN[v] == b) {
            set_view(v);
            return;
        }
    switch (b) {
    case B_GLO:                                  /* (0.9) twice: (0.10) the modes (once: nothing, so a slip is safe) */
        if (plat_ms() - ui.glo_t < 450u) {
            ui.glo_t = 0;
            pick_open(0);
        } else {
            ui.glo_t = plat_ms();
            say("GLO", "AGAIN: THE MODES");
        }
        break;
    case B_PLAY:
        sp_tp.playing = !en_playing || en_winding_down;
        sp_tp.play_t = plat_ms();
        if (en_playing && !en_winding_down) {   /* (0.10.14: winding down, PLAY again: back up) */
            en_play_tape(0);                     /* (0.10.14: winding down like a tape) */
            say("RESTING", 0);
        } else {
            en_seed(plat_ms());
            en_play_tape(1);                     /* (0.10.14: winding up like a tape) */
            say("GROWING", 0);
        }
        break;
    case B_REC:
        if (plat_ms() - ui.rec_t < 450u) {       /* (0.8.3) twice: the keys, lead or acts (the page stays); the first
                                                  * tap's freeze undone */
            int i;
            ui.rec_t = 0;
            en_freeze(!en_frozen);
            if (ui.lead)
                for (i = 0; i < NKEYS; i++)
                    if (ui.keys >> i & 1u)
                        en_lead_off(53 + i);
            ui.lead = (uint8_t)!ui.lead;
            ui.acts = (uint8_t)!ui.lead;
            say(ui.lead ? "LEAD" : "ACTS", ui.lead ? EN_LEAD_NAME[proj.par[P_LSOUND]] : "ON THE KEYS");
            break;
        }
        ui.rec_t = plat_ms();
        say("FREEZE", en_frozen ? "OFF" : "ON");
        en_freeze(!en_frozen);                   /* the engine takes it at its next block */
        break;
    case B_OCTDN: case B_OCTUP:                  /* (0.8) Answer, from any page: five steps (both held: off, above) */
        ans_step(ans_cur() + (b == B_OCTUP ? 1 : -1));
        break;
    case B_SAVE:
        if (ui.view == V_BT) {                   /* the Bluetooth page: connect, or let go */
            bt_save();
            break;
        }
        if (project_save() == 0) {
            ui.dirty = 0;
            say("SAVED", 0);
        } else {
            warn("NOT SAVED", "FLASH ERROR");
        }
        break;
    default: break;
    }
}

/* MIDI in (USB and the TRS jack): channel 1 notes add or remove their note from the scale; clock and
 * start / stop drive the grid */
static void midi_in(void)
{
    uint32_t pkt;
    while (plat_midi_in(&pkt, 0)) {
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu)
            en_clock(st == 0xF8u ? EN_CLK_TICK : st == 0xFAu ? EN_CLK_START : st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        else if (ui.synth)                       /* (0.10.26) Synth: notes on its channel play it */
            sy_midi((pkt >> 8) & 0xFFu, n, v);
        else if (ui.lead && st == 0x90u && v)     /* LEAD: MIDI in plays it */
            en_lead_on((int)n, (int)v);
        else if (ui.lead && (st == 0x80u || st == 0x90u))
            en_lead_off((int)n);
        else if (st == 0x90u && v)               /* (no scale editing: notes in play the lead) */
            en_lead_on((int)n, (int)v);
        else if (st == 0x80u || st == 0x90u)
            en_lead_off((int)n);
    }
}

/* HELP CARDS (X0X's): hold one button alone for HELP_HOLD and a card says what it does. A key, a
 * turn or another button puts it away; letting go after its card does nothing else. PLAY acts on
 * its press, and SEL has no job here: neither has a card. */
#define HELP_HOLD 900u
#define RESET_HOLD 1500u
static void help_tick(uint32_t btn, uint32_t keys)
{
    uint32_t now = plat_ms();
    int i;
    if (ui.help) {
        uint32_t m = 1u << (ui.help - 1);
        if (btn != m || keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0)
            ui.help = 0;
        return;
    }
    if (!btn || (btn & (btn - 1u)) || keys)
        return;
    for (i = 0; i < NB; i++)
        if (btn == 1u << i && i != B_PLAY && !(ui.btn_used & btn) && now - ui.down_t[i] >= (i == B_HOME ? 400u : HELP_HOLD) &&
            (int32_t)(ui.turn_t - ui.down_t[i]) <= 0) {
            ui.help = (uint8_t)(i + 1);
            ui.btn_used |= btn;                  /* its release now does nothing */
        }
}

static int32_t enc_in(int n)                    /* an encoder's turn (any: input, for the dark screen) */
{
    int32_t e = plat_enc(n);
    if (e)
        ui.input_t = plat_ms();
    return e;
}

static void wake(void)                           /* the screen back on: every band drawn again */
{
    int k;
    ui.dark = 0;
    for (k = 0; k < 4; k++)
        ui.sig[k] = 0;
}

/* ------------------------------------------------------------ the modes, Groove (0.10) --- */
/* GLO twice: the modes' picker (F StoryBox, G Groove, A Controller; GLO twice again: back). Groove: live loops on four
 * lanes over the story's key, tempo and sounds (the story's own parts rest); PRESETS picks the lane, the keys play
 * it, REC records (again: the loop closes; on a playing loop: an overdub; held: cleared), EDIT undoes (held: redo),
 * SEL held turns the keys into StoryBox's mutes (F#4 G#4 A#4 C#5), SELECT the tempo, ALGORITHM the quantize. So far
 * the Drums lane plays; the others come next */
static const char *const G_LANE[EN_GL] = {"PAD", "KEYS", "BASS", "DRUMS", "LEAD"};   /* (0.10.5: Chords is Pad, your own notes) */
static const int8_t G_DRUM[NKEYS] = {0, 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 7, 7, 8, 8, 9, 9, 10, 0, 0, 1, 1, 2, 3, 3, 5};
static const char *const G_DRUM_NAME[EN_GDRUMS] = {"KICK", "SNARE", "HAT", "OPEN HAT", "SHAKER", "RIDE", "LOW TOM",
                                                   "MID TOM", "HIGH TOM", "LOW BELL", "HIGH BELL"};
static const char *const G_DRUM_AB[EN_GDRUMS] = {"KK", "SN", "HH", "OH", "SH", "RD", "T1", "T2", "T3", "B1", "B2"};
static int key_black(int i) { const int pc = (5 + i) % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
static uint16_t g_col(int l) { return l == 0 ? K_PAD : l == 1 ? K_BELL : l == 2 ? K_BASS : l == 3 ? K_PULSE : K_ACC; }
static void g_knobs(void)                       /* (0.10.3) the picked lane's knobs: Level, Length, Sound, and its own;
                                                  * (0.10.6) FX: its LFO's: Speed, Amount, Shape, Moves */
{
    /* (0.10.23, the design review) two pages: the lane's Level, Length, Sound (Drums: Kit) and Space; FX: its Wobble,
     * and the whole groove's Filter, Pump and Swing (Swing, every lane's off-sixteenths). Echo, Grit, the groove's
     * Reverb and Echo, Bright, Tone, Glide, Cutoff: no knob (as they were set, or at first) */
    static const uint8_t K[EN_GL][4] = {{P_PAD, K_GLEN, K_GSND, K_FSPACE}, {P_BELLS, K_GLEN, K_GSND, K_FSPACE},
                                         {P_BASS, K_GLEN, K_GSND, K_FSPACE}, {P_PULSE, K_GLEN, K_GKIT, K_FSPACE},
                                         {P_LLEVEL, K_GLEN, K_GSND, K_FSPACE}};
    static const uint8_t KF[4] = {K_FWOB, K_GDJ, K_GPUMP, P_SWING};
    static const char *const LF[4] = {"Wobble", "Filter", "Pump", "Swing"};
    int i, l = ui.glane;
    if (ui.gpage > 1)
        ui.gpage = 1;
    for (i = 0; i < 4; i++) {
        VIEW_KNOB[V_GROOVE][i] = ui.gpage ? KF[i] : K[l][i];
        KNOB_LABEL[V_GROOVE][i] = ui.gpage ? LF[i] : i == 0 ? "Level" : i == 1 ? "Length" : i == 3 ? "Space" : 0;
    }
    if (!ui.gpage)
        KNOB_LABEL[V_GROOVE][2] = l == EN_GL_DRUMS ? "Kit" : "Sound";
}
static void g_keys_off(void)                    /* (0.10.3) the keys held: let go (a lane changed, an octave moved) */
{
    int i;
    for (i = 0; i < NKEYS; i++)
        if (ui.gkey[i]) {
            en_gnote(ui.glane, ui.gkey[i] - 1, 0, 0);
            ui.gkey[i] = 0;
        }
}

/* (0.10.5) Groove stands on its own: its own sounds, tempo and space, nothing from the story. In, the story's settings
 * are put aside and Groove's own put in (kept from the last visit, while the FM-1 is on); out, the story's back */
static int16_t g_story[P_NPARAMS], g_own[P_NPARAMS];
static uint8_t g_own_set;
static int g_swap_p(int p)                      /* the player's own stay: tuning, MIDI, the punch-ins' settings */
{
    return !(p == P_TUNE || p == P_MIDI || (p >= P_RVLEN && p <= P_SCMIX) || (p >= P_HVSHIM && p <= P_SCSPREAD));
}
static void g_apply(const int16_t *v)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        if (g_swap_p(p) && proj.par[p] != v[p]) {
            proj.par[p] = v[p];
            en_set(p, v[p]);
        }
}
static void g_params_in(void)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        g_story[p] = proj.par[p];
    if (!g_own_set) {                            /* the first time: a plain kit, ready to play */
        static const int16_t OWN[][2] = {
            {P_TEMPO, 90}, {P_ROOT, 0}, {P_MODE, 0}, {P_TENSION, 0}, {P_MOTION, 0}, {P_SURF, 0}, {P_ENERGY, 50},
            {P_PAD, 55}, {P_BELLS, 60}, {P_BASS, 70}, {P_PULSE, 75},
            {P_PADTONE, 0}, {P_BRIGHT, 55}, {P_FIFTH, 40},   /* (0.10.24, brief 003: Bright and Fifth fixed, no knob) */
            {P_MSOUND, 0}, {P_BTONE, 50}, {P_BOCT, 0},
            {P_BSOUND, 3}, {P_GLIDE, 0}, {P_KIT, 6}, {P_SWING, 0}, {P_HATS, 50},
            {P_ECHO, 20}, {P_ETIME, 3}, {P_REVERB, 35}, {P_SIZE, 50}, {P_SWELL, 30},
            {P_SHIMMER, 0}, {P_MECHO, 30}, {P_DRIVE, 0}, {P_CRUSH, 0}, {P_METER, 0}, {P_GROOVE, 0},
            {P_LLEVEL, 60}, {P_LSOUND, 2}, {P_LTONE, 55}, {P_LOCT, 0}};   /* (0.10.11) the Lead */
        for (p = 0; p < P_NPARAMS; p++)
            g_own[p] = en_param_info(p)->def;
        for (p = 0; p < (int)(sizeof OWN / sizeof OWN[0]); p++)
            g_own[OWN[p][0]] = OWN[p][1];
        g_own_set = 1;
    }
    g_apply(g_own);
}
static void g_params_out(void)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        g_own[p] = proj.par[p];
    g_apply(g_story);
}
/* (0.10.12) Groove's saves: eight, on the white keys F3 .. F4. Hold SAVE and press one to save there; hold HOME and
 * press one to load it. While held, the slot keys light: a saved groove bright, an empty slot dim, this groove's
 * blinking. Replacing another saved groove, or loading over a groove with notes, asks for a second press. A save: the
 * groove's settings (its sounds, tempo, every knob), each lane's octave, synth, Cutoff, LFO and Length, and the notes;
 * in two store objects (the second starts with the same count as the first: a pair that doesn't match isn't loaded) */
static const uint8_t G_SLOT_KEY[8] = {0, 2, 4, 6, 7, 9, 11, 12};
static int g_slot_of(int key)
{
    int k;
    for (k = 0; k < 8; k++)
        if (G_SLOT_KEY[k] == key)
            return k;
    return -1;
}
static void g_slots_read(void)
{
    int k;
    ui.gsaved = 0;
    for (k = 0; k < 8; k++)
        if (plat_store_size(OBJ_G0 + 2 * k) > 8)
            ui.gsaved |= (uint8_t)(1u << k);
}
static int g_any_notes(void)
{
    int l;
    for (l = 0; l < EN_GL; l++)
        if (en_g_state[l] != EN_GS_EMPTY)
            return 1;
    return 0;
}
#define G_HDR 8
static int g_save(int slot)
{
    uint32_t cap;
    uint8_t *b = en_scratch(&cap), gen;
    int k = G_HDR, l, p, n, r;
    {
        static uint8_t gen_n;
        gen = ++gen_n ? gen_n : ++gen_n;
    }
    b[0] = 'G', b[1] = 'R', b[2] = 'V', b[3] = '5';   /* (0.10.19: 3, each lane's Quantize; 0.10.22: 4, the Kit;
                                                  * 0.10.23: 5, each Length in beats, not a place in a list) */
     /* (0.10.15: 2, the lanes' effects, the DJ knob, Pump) */
    b[6] = gen;
    b[7] = (uint8_t)P_NPARAMS;
    for (p = 0; p < P_NPARAMS; p++, k += 2)
        b[k] = (uint8_t)proj.par[p], b[k + 1] = (uint8_t)((uint16_t)proj.par[p] >> 8);
    for (l = 0; l < EN_GL; l++, k += 12) {
        b[k] = ui.gsyn[l], b[k + 1] = ui.gcut[l], b[k + 2] = ui.glr[l], b[k + 3] = ui.gla[l];
        b[k + 4] = ui.gls[l], b[k + 5] = ui.glt[l], b[k + 6] = (uint8_t)(ui.goct[l] + 8), b[k + 7] = G_LENS[ui.glen[l] < NGLENS ? ui.glen[l] : 0];
        b[k + 8] = ui.gfx[l][0], b[k + 9] = ui.gfx[l][1], b[k + 10] = ui.gfx[l][2], b[k + 11] = ui.gfx[l][3];
    }
    b[k++] = ui.gq[0];
    b[k++] = (uint8_t)(ui.gdj + 50);
    b[k++] = ui.gpump;
    for (l = 0; l < EN_GL; l++)
        b[k++] = ui.gq[l];
    b[k++] = ui.gkit;
    n = en_g_export(b + k, (int)cap - 4096 - k);
    k += n;
    b[4] = (uint8_t)k, b[5] = (uint8_t)(k >> 8);
    r = plat_store_save(OBJ_G0 + 2 * slot, b, (uint32_t)(k < (int)PLAT_STORE_MAX ? k : (int)PLAT_STORE_MAX));
    if (r == 0) {                                /* the rest, after its count */
        const int rest = k > (int)PLAT_STORE_MAX ? k - (int)PLAT_STORE_MAX : 0;
        uint8_t *c = b + cap - 4096;
        c[0] = gen;
        for (l = 0; l < rest; l++)
            c[1 + l] = b[PLAT_STORE_MAX + (uint32_t)l];
        r = plat_store_save(OBJ_G0 + 2 * slot + 1, c, (uint32_t)(1 + rest));
    }
    en_scratch_done();
    if (r == 0) {
        ui.gsaved |= (uint8_t)(1u << slot);
        ui.gslot = (uint8_t)(slot + 1);
    }
    return r;
}
static void g_keys_off(void);
static int g_load(int slot)
{
    uint32_t cap;
    uint8_t *b = en_scratch(&cap);
    int n = plat_store_load(OBJ_G0 + 2 * slot, b, PLAT_STORE_MAX), total, k = G_HDR, l, p, np, r = -1, v2;
    if (n < G_HDR + 2 || b[0] != 'G' || b[1] != 'R' || b[2] != 'V' || (b[3] < '1' || b[3] > '5'))
        goto out;
    v2 = b[3] >= '2';
    total = b[4] | b[5] << 8;
    if (total > n) {                             /* the second part: its count the same, then the rest */
        uint8_t *c = b + cap - 4096;
        int m = plat_store_load(OBJ_G0 + 2 * slot + 1, c, 4096);
        if (m < 1 || c[0] != b[6] || n + m - 1 < total)
            goto out;
        for (l = 0; l < total - n; l++)
            b[n + l] = c[1 + l];
    }
    np = b[7];
    g_keys_off();
    en_play(0);
    for (p = 0; p < np && p < P_NPARAMS; p++, k += 2)
        g_own[p] = (int16_t)((uint16_t)b[k] | (uint16_t)b[k + 1] << 8);
    k = G_HDR + 2 * np;
    g_apply(g_own);
    for (l = 0; l < EN_GL; l++, k += v2 ? 12 : 8) {
        int q;
        ui.gsyn[l] = b[k], ui.gcut[l] = b[k + 1], ui.glr[l] = b[k + 2], ui.gla[l] = b[k + 3];
        ui.gls[l] = b[k + 4], ui.glt[l] = b[k + 5], ui.goct[l] = (int8_t)(b[k + 6] - 8);
        {                                        /* (0.10.23) a Length: beats; an older save's, a place in the old list */
            static const uint8_t OLD[13] = {0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64};
            ui.glen[l] = g_len_ix(b[3] >= '5' ? b[k + 7] : b[k + 7] < 13 ? OLD[b[k + 7]] : 0);
        }
        if (v2)
            for (q = 0; q < 4; q++)
                ui.gfx[l][q] = b[k + 8 + q] > 100 ? 100 : b[k + 8 + q];
        else                                     /* (a save from 0.10.12 .. 14: the effects as at first) */
            ui.gfx[l][0] = ui.gfx[l][1] = 50, ui.gfx[l][2] = ui.gfx[l][3] = 0;
        en_gset(l, 0, ui.gsyn[l]), en_gset(l, 1, ui.gcut[l]);
        for (q = 0; q < 4; q++)
            en_gset(l, 8 + q, ui.gfx[l][q]);
    }
    {
        const uint8_t q0 = b[k++] % 3u;
        for (l = 0; l < EN_GL; l++)
            ui.gq[l] = q0;
    }
    ui.gdj = 0, ui.gpump = 0;
    if (v2) {
        ui.gdj = (int8_t)(b[k] > 100 ? 0 : b[k] - 50);
        ui.gpump = b[k + 1] > 100 ? 100 : b[k + 1];
        k += 2;
    }
    if (b[3] >= '3') {                           /* (each lane's Quantize) */
        for (l = 0; l < EN_GL; l++)
            ui.gq[l] = b[k + l] % 3u;
        k += EN_GL;
    }
    for (l = 0; l < EN_GL; l++)
        en_gquant_lane(l, ui.gq[l]);
    if (b[3] >= '4')                             /* (0.10.22) its Kit; an older save's from its kit (Boom bap: Dusty) */
        ui.gkit = b[k] < EN_NKIT ? b[k] : 0, k++;
    else
        ui.gkit = (uint8_t)en_style_kit(g_own[P_KIT]);
    en_gset(EN_GL_DRUMS, 12, ui.gkit);
    en_gset(0, 6, ui.gdj + 50);
    en_gset(0, 7, ui.gpump);
    r = en_g_import(b + k, total - k);
    for (l = 0; l < EN_GL; l++)
        en_glen(l, G_LENS[ui.glen[l]]);
    if (r == 0)
        ui.gslot = (uint8_t)(slot + 1);
    g_knobs();
out:
    en_scratch_done();
    return r;
}
static void g_slot_key(int slot)                 /* a slot key while SAVE or HOME is held */
{
    static const char *const NUM[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
    const int saved = ui.gsaved >> slot & 1u;
    ui.gkeyused = 1;
    if (ui.gsmode == 1) {
        if (saved && ui.gslot != slot + 1 && ui.gconfirm != slot + 1) {
            ui.gconfirm = (uint8_t)(slot + 1);
            say(NUM[slot], "HAS A GROOVE: PRESS AGAIN TO REPLACE");
            return;
        }
        ui.gconfirm = 0;
        say(NUM[slot], g_save(slot) == 0 ? "SAVED" : "COULDN'T SAVE");
    } else {
        if (!saved) {
            say(NUM[slot], "EMPTY");
            return;
        }
        if (g_any_notes() && ui.gslot != slot + 1 && ui.gconfirm != slot + 1) {
            ui.gconfirm = (uint8_t)(slot + 1);
            say(NUM[slot], "PRESS AGAIN TO LOAD (THIS GROOVE GOES)");
            return;
        }
        ui.gconfirm = 0;
        say(NUM[slot], g_load(slot) == 0 ? "LOADED: PLAY" : "COULDN'T LOAD");
    }
}
static void g_enter(void)
{
    static int once;
    int i;
    if (!once) {
        once = 1;
        for (i = 0; i < EN_GL; i++)
            ui.gq[i] = 1;                        /* (quantize: Light at first) */
        ui.gkit = 4;                             /* (0.10.22: Dusty, as Boom bap was) */
    }
    if (ui.lead)
        for (i = 0; i < NKEYS; i++)
            if (ui.keys >> i & 1u)
                en_lead_off(53 + i);
    ui.fx_held = ui.fx_latch = 0;
    ui.fx_back = 0;
    en_fx(0);
    ui.g_was = en_playing;
    ui.groove = 1;
    g_slots_read();                              /* (0.10.12) which slots hold a groove */
    g_params_in();
    if (once == 1) {                             /* (0.10.3) the octaves: Keys up one, Bass down one */
        once = 2;
        ui.goct[EN_GL_KEYS] = 1;
        ui.goct[EN_GL_BASS] = -1;
        ui.gsyn[EN_GL_LEAD] = 3;                 /* (0.10.11) the Lead: the Whine at first */
        for (i = 0; i < EN_GL; i++)              /* (0.10.15) the lanes' effects: Echo, Space halfway */
            ui.gfx[i][0] = ui.gfx[i][1] = 50;
        en_gset(EN_GL_LEAD, 0, 3);
        for (i = 0; i < EN_GL; i++) {            /* (0.10.6) the synths' Cutoffs, the LFOs' Speeds: as the engine starts */
            static const uint8_t C[EN_GL] = {55, 65, 40, 50, 60}, R[EN_GL] = {4, 5, 6, 7, 5};
            ui.gcut[i] = C[i];
            ui.glr[i] = R[i];
        }
    }
    ui.glane = EN_GL_DRUMS;
    g_knobs();
    ui.gmap = 0;                                 /* (0.10.17: the Drums' key map gone; every lane drawn the same) */
    ui.g_last = -1;
    for (i = 0; i < EN_GL; i++)
        en_gquant_lane(i, ui.gq[i]);
    en_gset(EN_GL_DRUMS, 12, ui.gkit);
    en_groove(1);
    ui.key_held |= ui.keys;
    set_view(V_GROOVE);
    say("GROOVE", "REC, PLAY, REC");
}
static void g_leave(void)
{
    g_keys_off();
    ui.groove = 0;
    ui.fx_held = ui.fx_latch = 0;
    ui.fx_back = 0;
    en_fx(0);
    en_groove(0);
    g_params_out();
    if (!ui.g_was)
        en_play(0);
    set_view(V_STORY);
}
static void pick_open(int from)
{
    ui.pick = 1;
    ui.pick_from = (uint8_t)from;
    ui.pick_back = (uint8_t)ui.view;
    ui.key_held |= ui.keys;
    ui.btn_used |= ui.btn;
    set_view(V_PICK);
    say("MODES", "PICK ONE: F, G, A OR B");
}
static void pick_close(int to)                  /* to: 0 StoryBox, 1 Groove, 2 Controller, 3 Synth (the one it came from:
                                                  * back) */
{
    ui.pick = 0;
    ui.key_held |= ui.keys;
    ui.btn_used |= ui.btn;
    if (to == ui.pick_from) {
        set_view(ui.pick_back);
        return;
    }
    if (ui.pick_from == 1)
        g_leave();
    else if (ui.pick_from == 2)
        ctl_set(0);
    else if (ui.pick_from == 3)
        sy_leave();
    if (to == 1)
        g_enter();
    else if (to == 2)
        ctl_set(1);
    else if (to == 3)
        sy_enter();
    else {
        set_view(V_STORY);
        say("STORYBOX", "BACK");
    }
}
static void pick_input(uint32_t btn, uint32_t keys)
{
    uint32_t ch = btn ^ ui.btn, kc = keys ^ ui.keys, i, now = plat_ms();
    int n;
    ui.btn = btn;
    ui.keys = keys;
    for (n = 0; n < NE; n++)
        (void)enc_in(n);                         /* (the knobs: nothing here) */
    for (i = 0; i < NB; i++) {
        const uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (ui.btn_used & m) {
            if (!(btn & m))
                ui.btn_used &= ~m;
            continue;
        }
        if (i == B_GLO && (btn & m)) {
            if (now - ui.glo_t < 450u) {
                ui.glo_t = 0;
                pick_close(ui.pick_from);
                return;
            }
            ui.glo_t = now;
        }
    }
    for (i = 0; i < NKEYS; i++) {
        if (!(kc >> i & 1u))
            continue;
        if (ui.key_held >> i & 1u) {
            if (!(keys >> i & 1u))
                ui.key_held &= ~(1u << i);
            continue;
        }
        if (keys >> i & 1u) {
            if (i == 0 || i == 2 || i == 4 || i == 6) {   /* F G A B: StoryBox, Groove, Controller, (0.10.26) Synth */
                pick_close((int)i / 2);
                return;
            }
        }
    }
    if (btn || keys)
        ui.act_t = now;
}
static void groove_input(uint32_t btn, uint32_t ch, uint32_t keys)
{
    const uint32_t kc = keys ^ ui.keys, now = plat_ms();
    const int lane = ui.glane, sel = (int)(btn >> B_SEL & 1u);
    uint32_t i;
    int32_t e;
    ui.keys = keys;
    for (i = 0; i < NB; i++) {
        const uint32_t m = 1u << i;
        const int down = (btn & m) != 0;
        if (!(ch & m) || i == B_ENV || i == B_LFO || i == B_ARP || i == B_SEQ)   /* (the punch-ins: above) */
            continue;
        if (ui.btn_used & m) {
            if (!down)
                ui.btn_used &= ~m;
            continue;
        }
        switch (i) {
        case B_GLO:
            if (down) {
                if (now - ui.glo_t < 450u) {
                    ui.glo_t = 0;
                    pick_open(1);
                    return;
                }
                ui.glo_t = now;
            }
            break;
        case B_REC:                              /* (0.10.1: on the press, quick) arm / close / overdub / stop; held:
                                                  * cleared (below) */
            if (!down)
                break;
            ui.grec_t = now;
            {
                const int st = en_g_state[lane];
                en_grec(lane, EN_GREC);
                if (!en_playing)
                    en_play(1);
                {
                    int k, any = 0;
                    for (k = 0; k < EN_GL; k++)
                        if (en_g_state[k] != EN_GS_EMPTY && k != lane)
                            any = 1;
                    if (st == EN_GS_EMPTY && !any) {   /* (0.10.2) the first loop: in your own time */
                        say("ARMED", "PLAY; REC ON THE ONE");
                        break;
                    }
                }
                say(G_LANE[lane], st == EN_GS_EMPTY ? (ui.glen[lane] ? "ARMED: PLAY" : "ARMED: PLAY, THEN REC")
                                  : st == EN_GS_ARM ? "NOT ARMED" : st == EN_GS_REC ? "LOOPING"
                                  : st == EN_GS_PLAY ? "OVERDUB" : "PLAYING");
            }
            break;
        case B_EDIT:                             /* tap: undo the last pass; held: redo */
            if (down)
                ui.gedit_t = now;
            else if (now - ui.gedit_t >= 600u) {
                en_grec(lane, EN_GREDO);
                say(G_LANE[lane], "REDO");
            } else {
                en_grec(lane, EN_GUNDO);
                say(G_LANE[lane], "UNDO");
            }
            break;
        case B_PLAY:
            if (down) {
                const int go = !en_playing || en_winding_down;
                en_play_tape(go);                /* (0.10.14: a tape winding down, or up) */
                say(go ? "PLAY" : "STOP", "ALL THE LANES");
            }
            break;
        case B_HOME:                             /* tap: the Drums' key map, or the lanes; (0.10.12) held: a slot key
                                                  * loads it */
            if (down) {
                ui.gsmode = 2;
                ui.gkeyused = 0;
                ui.gconfirm = 0;
                if (ui.view != V_GROOVE) {       /* (0.10.13) on a punch-in's page: back to the lanes (no toggle) */
                    ui.fx_back = 0;
                    ui.gkeyused = 1;
                    set_view(V_GROOVE);
                }
                say("LOAD", "PRESS A KEY: F3 .. F4");
            } else {
                ui.gsmode = 0;                   /* (0.10.17: a tap no longer shows the Drums' key map) */
            }
            break;
        case B_SEL:
            if (down)
                say("SEL", "F#4 G#4 A#4 C#5: OUT / IN");
            break;
        case B_SAVE:                             /* (0.10.12) held: a slot key saves there */
            if (down) {
                ui.gsmode = 1;
                ui.gconfirm = 0;
                say("SAVE", "PRESS A KEY: F3 .. F4");
            } else if (ui.gsmode == 1)
                ui.gsmode = 0;
            break;
        case B_FX:                               /* (0.10.6) the knobs: the lane's sound, or its LFO */
            if (down) {
                ui.gpage = (uint8_t)!ui.gpage;   /* (0.10.23: two pages) */
                g_knobs();
                say(G_LANE[lane], ui.gpage ? "EFFECTS" : "SOUND");
            }
            break;
        case B_OCTDN: case B_OCTUP:              /* (0.10.3) the lane an octave */
            if (down && lane != EN_GL_DRUMS) {
                char t[4];
                int o = ui.goct[lane] + (i == B_OCTUP ? 1 : -1);
                o = o < -3 ? -3 : o > 3 ? 3 : o;
                g_keys_off();
                ui.goct[lane] = (int8_t)o;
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
    if (en_g_bpmn != ui.g_bpmn) {                /* (0.10.2) the first loop set the tempo: the knob and the story agree */
        char t[24], *p = t;
        ui.g_bpmn = en_g_bpmn;
        proj.par[P_TEMPO] = en_g_bpm;
        mark_dirty();
        itoa_u(en_g_beats, p);
        while (*p)
            p++;
        for (const char *q = " BEATS, "; *q; )
            *p++ = *q++;
        itoa_u(en_g_bpm, p);
        while (*p)
            p++;
        for (const char *q = " BPM"; (*p++ = *q++); )
            ;
        say("LOOP", t);
    }
    if ((btn >> B_REC & 1u) && (btn >> B_EDIT & 1u) && ui.grec_t && ui.gedit_t &&
        now - (ui.grec_t > ui.gedit_t ? ui.grec_t : ui.gedit_t) >= 800u) {   /* (0.10.11) REC and EDIT held: every lane
                                                  * cleared, a new groove (EDIT's letting go: no undo) */
        int k;
        ui.grec_t = 0;
        ui.btn_used |= 1u << B_EDIT;
        g_keys_off();
        for (k = 0; k < EN_GL; k++)
            en_grec(k, EN_GCLEAR);
        say("ALL LANES", "CLEARED: A NEW GROOVE");
    } else if ((btn >> B_REC & 1u) && !(btn >> B_EDIT & 1u) && ui.grec_t && now - ui.grec_t >= 800u) {   /* REC held: the
                                                  * lane cleared */
        ui.grec_t = 0;
        en_grec(lane, EN_GCLEAR);
        say(G_LANE[lane], "CLEARED");
    }
    for (i = 0; i < NKEYS; i++) {
        const uint32_t m = 1u << i;
        if (!(kc & m))
            continue;
        if (ui.key_held & m) {
            if (!(keys & m))
                ui.key_held &= ~m;
            continue;
        }
        if (!(keys & m)) {                       /* (0.10.3) a release: the note it played */
            if (ui.gkey[i]) {
                en_gnote(lane, ui.gkey[i] - 1, 0, 0);
                ui.gkey[i] = 0;
            }
            ui.gplay_t[lane] = now;              /* (0.10.23: its glow fades from here) */
            continue;
        }
        if (!ui.gsmode && !(btn >> B_SEL & 1u))
            ui.gplay_t[lane] = now;
        if (ui.gsmode) {                         /* (0.10.12) SAVE or HOME held: the slots */
            const int sl = g_slot_of((int)i);
            if (sl >= 0)
                g_slot_key(sl);
            continue;
        }
        if (sel) {                               /* SEL held: StoryBox's mutes */
            const int ml = g_mute_lane((int)i);
            if (ml >= 0) {
                en_gmute(ml);
                say(G_LANE[ml], (en_g_mute[ml] != 0) == (en_g_pend[ml] != 0) ? "OUT ON THE BAR" : "IN ON THE BAR");
            }
            continue;
        }
        if (lane == EN_GL_DRUMS) {
            ui.g_last = G_DRUM[i];
            en_gnote(lane, G_DRUM[i], key_black((int)i) ? 48 : 105, 1);
        } else {                                 /* (0.10.3) a note: F3 up, the lane's octave */
            int n = 53 + (int)i + 12 * ui.goct[lane];
            n = n < 12 ? 12 : n > 120 ? 120 : n;
            ui.gkey[i] = (uint8_t)(n + 1);
            en_gnote(lane, n, 100, 1);
        }
    }
    for (i = 0; i < 4; i++)
        if ((e = enc_in(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, VIEW_KNOB[ui.view >= V_REV ? ui.view : V_GROOVE][i], e);
            ui.touched = (int8_t)i;
            ui.touch_until = now + 1200u;
        }
    if ((e = enc_in(EN_SELECT)) != 0) {          /* SELECT: the lane (0.10.14: Tempo and Quantize on FX's third page) */
        int l = ui.glane + (e > 0 ? 1 : -1);
        l = l < 0 ? 0 : l > EN_GL - 1 ? EN_GL - 1 : l;
        if (l != ui.glane) {
            g_keys_off();
            ui.glane = (uint8_t)l;
            g_knobs();
        }
        say(G_LANE[l], "THE KEYS PLAY IT");   /* (the hint after: SEL held, the mutes) */
    }
    if ((e = enc_in(EN_PRESET)) != 0) {          /* (0.10.18) PRESETS: Quantize (the DJ filter on FX's third page) */
        static const char *const Q[3] = {"OFF", "LIGHT", "TIGHT"};
        int q = ui.gq[ui.glane] + (e > 0 ? 1 : -1);   /* (0.10.19: the picked lane's) */
        q = q < 0 ? 0 : q > 2 ? 2 : q;
        ui.gq[ui.glane] = (uint8_t)q;
        en_gquant_lane(ui.glane, q);
        (void)Q;
        say(G_LANE[ui.glane], q == 0 ? "QUANTIZE OFF" : q == 1 ? "QUANTIZE LIGHT" : "QUANTIZE TIGHT");
    }
    if ((e = enc_in(EN_ALGO)) != 0) {            /* (0.10.17) ALGORITHM: the tempo again (Pump on FX's third page) */
        char t[8];
        knob_set(P_TEMPO, proj.par[P_TEMPO] + (e > 0 ? 1 : -1));
        itoa_u((uint32_t)proj.par[P_TEMPO], t);
        say("TEMPO", t);
    }
    if (btn || keys || ch || kc)
        ui.act_t = now;
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int32_t e;
    if (btn != ui.btn || keys != ui.keys)
        ui.input_t = plat_ms();
    if (ui.dark) {                               /* dark (the sleep timer's): the first touch only wakes it */
        int n;
        for (n = 0; n < NE; n++)
            if (plat_enc(n))
                ui.input_t = plat_ms();
        if (plat_ms() - ui.input_t < 100u) {
            wake();
            ui.btn_used |= btn;                  /* (what is down now does nothing when let go) */
            ui.key_held |= keys;
        }
        ui.btn = btn;
        ui.keys = keys;
        return;
    }
    if (ui.pick) {                               /* (0.10) the modes' picker */
        pick_input(btn, keys);
        return;
    }
    if (ui.ctl) {                                /* (0.9) the Controller mode: its own panel */
        ctl_input(btn, keys);
        return;
    }
    if (ui.synth) {                              /* (0.10.26) Synth: its own panel, its own punch-in */
        sy_input(btn, keys);
        midi_in();                               /* (the EP's clock and notes: its tempo, its keys) */
        return;
    }
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < EN_NFX; i++) {             /* the punch-ins: on while held; a quick second press latches */
        uint32_t m = 1u << FX_BTN[i];
        if (!(ch & m))
            continue;
        ui.btn_used |= m;
        ui.help = 0;
        if (btn & m) {
            if ((ui.fx_latch >> i & 1u) && plat_ms() - ui.fx_up_t[i] < 300u) {   /* a latched one, double-tapped: off */
                ui.fx_latch &= (uint8_t)~(1u << i);
                ui.fx_up_t[i] = 0;
                say(fx_name(i), "OFF");
            } else if (ui.fx_latch >> i & 1u) {  /* tapped: its page, to turn its knobs */
                set_view(V_REV + (int)i);
                say(fx_name(i), "LATCHED");
            } else {
                ui.fx_held |= (uint8_t)(1u << i);
                if (!ui.fx_back)
                    ui.fx_back = (uint8_t)(ui.view + 1);
                set_view(V_REV + (int)i);
                if (plat_ms() - ui.fx_up_t[i] < 300u) {
                    ui.fx_latch |= (uint8_t)(1u << i);
                    say(fx_name(i), "LATCHED");
                } else {
                    say(fx_name(i), "ON");
                }
            }
        } else {
            ui.fx_held &= (uint8_t)~(1u << i);
            ui.fx_up_t[i] = plat_ms();
            if (!ui.fx_held && ui.fx_back) {     /* the last let go: back to the page */
                if (ui.view >= V_REV)
                    set_view(ui.fx_back - 1);
                ui.fx_back = 0;
            }
        }
        en_fx((uint32_t)(ui.fx_held | ui.fx_latch));
    }
    if (ui.groove) {                             /* (0.10) Groove: its own panel (the punch-ins as ever, above) */
        groove_input(btn, ch, keys);
        return;
    }
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m) || i == B_ENV || i == B_LFO || i == B_ARP || i == B_SEQ)   /* (the punch-ins: above) */
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (i == B_SAVE)
                ui.reset_done = 0;
            if (i == B_PLAY)                   /* transport on the press */
                button((int)i);
            if ((i == B_OCTDN || i == B_OCTUP) && (btn >> B_OCTDN & 1u) && (btn >> B_OCTUP & 1u)) {
                ui.btn_used |= 1u << B_OCTDN | 1u << B_OCTUP;   /* (0.8) both: Answer off (and nothing when let go) */
                ans_step(0);
            }
        } else if (!(ui.btn_used & m) && i != B_PLAY) {
            button((int)i);
        }
    }
    ch = keys ^ ui.keys;
    ui.keys = keys;
    for (i = 0; i < NKEYS && ui.lead; i++)      /* LEAD: the keys play (F3 is MIDI 53) */
        if (ch >> i & 1u) {
            if (keys >> i & 1u)
                en_lead_on(53 + (int)i, 100);
            else
                en_lead_off(53 + (int)i);
        }
    for (i = 0; i < NKEYS && !ui.lead; i++) {
        int t = ui.acts ? key_target((int)i) : -2;
        if (t == -2) {                           /* (neither mode: nothing; StoryBox has no scale editing) */
        } else if (KEY_ACT[i] >= KEY_TRACK) {   /* ACTS: a track, a tap mutes it, a hold solos it */
            int l = KEY_ACT[i] - KEY_TRACK;
            if ((ch & keys) >> i & 1u) {
                ui.key_t[i] = plat_ms();
                ui.key_held &= ~(1u << i);
            } else if ((keys >> i & 1u) && !(ui.key_held >> i & 1u) && plat_ms() - ui.key_t[i] >= KEY_HOLD) {
                ui.key_held |= 1u << i;
                ui.solos ^= (uint8_t)(1u << l);
                mutes_apply();
                say(ui.solos >> l & 1u ? "SOLO" : "SOLO OFF", TRACK_NAME[l]);
            } else if ((ch >> i & 1u) && !(keys >> i & 1u) && !(ui.key_held >> i & 1u)) {
                if (ui.solos) {                  /* a tap while something is soloed: the solos off */
                    ui.solos = 0;
                    say("SOLOS", "OFF");
                } else {
                    ui.mutes ^= (uint8_t)(1u << l);
                    say(ui.mutes >> l & 1u ? "MUTE" : "UNMUTE", TRACK_NAME[l]);
                }
                mutes_apply();
            }
        } else if (KEY_ACT[i] == KEY_BREAK) {    /* ACTS: the breakdown, on the next bar; again: back, with a fill */
            if ((ch & keys) >> i & 1u) {
                int on = !(en_bd == 1 || ui.bd_asked);
                ui.bd_asked = (uint8_t)on;
                en_breakdown(on);
                say("BREAKDOWN", on ? "NEXT BAR" : "COMING BACK");
            }
        } else if (KEY_ACT[i] == KEY_SOLO) {     /* (0.8.13) ACTS: the drum solo, from the next bar; again: a fill, back */
            if ((ch & keys) >> i & 1u) {
                int on = !ui.ds_asked;
                ui.ds_asked = (uint8_t)on;
                en_drum_solo(on);
                say("DRUM SOLO", on ? "NEXT BAR" : "COMING BACK");
            }
        } else if (KEY_ACT[i] >= KEY_STING) {    /* ACTS: a sting, on the next beat (0.8: a tap, on its release; a hold:
                                                  * the One-shots page) */
            if ((ch & keys) >> i & 1u) {
                ui.key_t[i] = plat_ms();
                ui.key_held &= ~(1u << i);
            } else if ((keys >> i & 1u) && !(ui.key_held >> i & 1u) && plat_ms() - ui.key_t[i] >= KEY_HOLD) {
                ui.key_held |= 1u << i;          /* (0.10.23: the One-shots page gone; a hold, nothing) */
            } else if ((ch >> i & 1u) && !(keys >> i & 1u) && !(ui.key_held >> i & 1u)) {
                int cur = tr.pending >= 0 ? tr.pending : tr.on ? tr.piece : proj.piece;
                if (en_sting_len(cur, KEY_ACT[i] - KEY_STING)) {   /* (0.8.1) a tap: from the loop's start; a
                                                  * second tap soon after: now, joining the loop where it is */
                    int k = KEY_ACT[i] - KEY_STING,
                        dbl = ui.sting_k == k + 1 && plat_ms() - ui.sting_t < 450u && !ui.sting_dbl;
                    if (!dbl)                    /* (was it sounding before this tap? a double tap then stops it) */
                        ui.sting_was = (uint8_t)(ui.sting_k == k + 1 && en_theme_busy());
                    ui.sting_k = (uint8_t)(k + 1);
                    ui.sting_t = plat_ms();
                    ui.sting_dbl = (uint8_t)dbl;
                    if (dbl && ui.sting_was) {   /* (0.8.2) twice while it plays: it stops, now */
                        en_sting(cur, k | 16);
                        ui.sting_k = 0;
                        say("STOP", en_sting_name(cur, k));
                    } else {
                        en_sting(cur, k | (dbl ? 8 : 0));
                        say(dbl ? "NOW" : "STING", en_sting_name(cur, k));
                    }
                }
            }
        } else if (t >= 0) {                     /* ACTS: a tap queues, a hold fades now */
            if ((ch & keys) >> i & 1u) {
                ui.key_t[i] = plat_ms();
                ui.key_held &= ~(1u << i);
            } else if ((keys >> i & 1u) && !(ui.key_held >> i & 1u) && plat_ms() - ui.key_t[i] >= KEY_HOLD) {
                ui.key_held |= 1u << i;
                tr_queue(t, 1);
            } else if ((ch >> i & 1u) && !(keys >> i & 1u) && !(ui.key_held >> i & 1u)) {
                if (ui.act_tap_k == i + 1 && plat_ms() - ui.act_tap_t < 450u) {
                    tr_queue(t, 1);              /* (0.8.2) twice: now, as a hold does */
                    say("NOW", en_act_name(t));
                    ui.act_tap_k = 0;
                } else {
                    tr_queue(t, 0);
                    ui.act_tap_k = (uint8_t)(i + 1);
                    ui.act_tap_t = plat_ms();
                }
            }
        }
    }
    if (btn || keys || ch)
        ui.act_t = plat_ms();
    midi_in();
    if ((e = enc_in(EN_SELECT)) != 0) {        /* SELECT: the pages; with HOME held, the tempo */
        if (btn >> B_HOME & 1u) {                /* (0.8: Fade; Tempo is the Story page's knob 1) */
            turn(EN_SELECT, K_FADE, e);
            ui.btn_used |= 1u << B_HOME;
            if (ui.view == V_SYSTEM) {           /* Fade is Settings' third knob */
                ui.touched = 3;
                ui.touch_until = plat_ms() + 1200u;
            } else {
                char t[8];
                knob_text(K_FADE, t);
                say("FADE", t);
            }
        } else if (ui.view >= V_REV) {           /* from an effect's page: back to Effects */
            set_view(V_SPACE);
        } else {                                 /* round the bend: past the last page to the first, and back */
            set_view(PAGE_ORDER[(page_pos(ui.view) + (e > 0 ? 1 : -1) + NORDER) % NORDER]);
        }
        ui.turn_t = plat_ms();
    }
    if ((e = enc_in(EN_ALGO)) != 0) {         /* ALGORITHM: Energy, from any page */
        char t[8];
        turn(EN_ALGO, P_ENERGY, e);
        itoa_u((uint32_t)proj.par[P_ENERGY], t);
        say("ENERGY", t);
        ui.turn_t = plat_ms();
    }
    if ((e = enc_in(EN_PRESET)) != 0) {       /* (0.10.23) PRESETS: a DJ filter on the story (left a low-pass, right a
                                                 * high-pass, the middle off), as Groove's; the act keys pick the acts */
        char t[12];
        int v = ui.sdj + (e > 0 ? 2 : -2);
        v = v < -50 ? -50 : v > 50 ? 50 : v;
        if (v * ui.sdj < 0)                      /* (through the middle: off, a moment) */
            v = 0;
        ui.sdj = (int8_t)v;
        en_story_dj(v);
        itoa_u((uint32_t)(v < 0 ? -v : v) * 2u, t);
        say("FILTER", v == 0 ? "OFF" : v < 0 ? "LOW-PASS" : "HIGH-PASS");
        (void)t;
        ui.turn_t = plat_ms();
    }
    if (!(btn >> B_EDIT & 1u))
        ui.edit_done = 0;
    else if (!ui.edit_done && plat_ms() - ui.down_t[B_EDIT] > 600u) {   /* EDIT held: the next chord */
        ui.edit_done = 1;
        ui.btn_used |= 1u << B_EDIT;
        ui.help = 0;
        en_next();
        say("NEXT CHORD", en_playing ? "ON THE BAR" : 0);
    }
    if ((btn >> B_SAVE & 1u) && !ui.reset_done && plat_ms() - ui.down_t[B_SAVE] > RESET_HOLD) {
        ui.reset_done = 1;                     /* held: the piece back to its recipe (not saved) */
        ui.btn_used |= 1u << B_SAVE;
        ui.help = 0;
        if (ui.view == V_BT) {                 /* (the Bluetooth page: the speaker picked, forgotten) */
            bt_forget();
        } else {
            project_piece_reset();
            project_apply();
            en_regrow();
            say("RESET", piece_name(proj.piece));
            mark_dirty();
        }
    }
    for (i = 0; i < 4; i++)
        if ((e = enc_in(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, VIEW_KNOB[ui.view][i], e);
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = ui.turn_t = plat_ms();
        }
    help_tick(btn, keys);
}

/* ------------------------------------------------------------- screen --- */
/* four bands: the page (16 px), the knobs (60), the main view (144), the bar (20) */
#define HDR_Y 0
#define HDR_H 16
#define KNB_Y 16
#define KNB_H 60
#define MAIN_Y 76
#define MAIN_H 144
/* (0.10.28) the canvas holds 72 rows (app.h APP_CANVAS_PX: half the RAM): a taller picture is drawn twice, a half at a
 * time, each pass clipped to its rows (cv_part); what moves by itself steps only on the first (ui_pass) */
#define CV_ROWS 72
static uint8_t ui_pass;
static void cv_part(int32_t off, uint32_t h, uint16_t bg)   /* rows off .. off+h-1 of the picture, h <= CV_ROWS */
{
    cv_begin(240, h, bg);
    cv_oy = -off;
    cv_y0 = 0;
    cv_y1 = (int32_t)cv_h;
}
#define BAR_Y 220
#define BAR_H 20

static uint32_t hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

/* a rectangle with rounded corners (radius r, up to 6) */
static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 0, 0}, {4, 2, 1, 1, 0, 0}};
    int32_t j;
    if (r > 6)
        r = 6;
    if (r > h / 2)
        r = h / 2;
    cv_rect(x, y + r, w, h - 2 * r, c);
    for (j = 0; j < r; j++) {
        int32_t d = IN[r][j];
        cv_rect(x + d, y + j, w - 2 * d, 1, c);
        cv_rect(x + d, y + h - 1 - j, w - 2 * d, 1, c);
    }
}

/* a filled circle of radius r centred on (cx, cy): HW[r][d] is the half width d rows from the middle */
static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    static const uint8_t HW[7][7] = {{0}, {1, 0}, {2, 1, 0}, {3, 2, 2, 0}, {4, 4, 3, 2, 0}, {5, 5, 4, 4, 3, 0},
                                     {6, 6, 5, 5, 4, 3, 0}};
    int32_t j;
    if (r <= 0) {
        cv_rect(cx, cy, 1, 1, c);
        return;
    }
    if (r > 6) {                                 /* larger: each row's half width, by the square root */
        for (j = -r + 1; j < r; j++) {
            int32_t w = (int32_t)(fm_sqrtf((float)(r * r - j * j)) - 0.3f);
            cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
        }
        return;
    }
    for (j = -r + 1; j < r; j++) {
        int32_t w = HW[r][j < 0 ? -j : j];
        cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* anti-aliased drawing (X0X's): a pixel blended over the canvas, a disc, and a knob's ring */
static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

static void disc(float cx, float cy, float r, uint16_t c)
{
    int32_t x0 = (int32_t)fm_floorf(cx - r - 1.0f), x1 = (int32_t)(cx + r + 1.0f);
    int32_t y0 = (int32_t)fm_floorf(cy - r - 1.0f), y1 = (int32_t)(cy + r + 1.0f), x, y;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d = fm_sqrtf(dx * dx + dy * dy);
            px_blend(x, y, c, (uint32_t)(fm_clampf(r - d + 0.5f, 0.0f, 1.0f) * 16.0f + 0.5f));
        }
}

/* atan2 in turns, 0..1 from +x going clockwise on screen (y down) */
static float turns(float y, float x)
{
    float ax = fm_fabsf(x), ay = fm_fabsf(y), a = ax < ay ? ax / (ay + 1e-9f) : ay / (ax + 1e-9f), s = a * a, r;
    r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;   /* atan on [0, 1] */
    if (ay > ax)
        r = 1.57079637f - r;
    if (x < 0.0f)
        r = FM_PI - r;
    if (y < 0.0f)
        r = FM_TWO_PI - r;
    return r * (1.0f / FM_TWO_PI);
}

/* a knob: a 270-degree track from 7:30 to 4:30, anti-aliased, round ends; the value filled from
 * the start (or from the top, for a centred value) and a round handle */
static void arc(int32_t cx, int32_t cy, int32_t r, float v, uint16_t track, uint16_t fill, uint16_t bg, int bipolar)
{
    const float th = 3.4f, a0 = 0.375f, sweep = 0.75f;
    float ro = (float)r, ri = ro - th, rm = ro - th * 0.5f, fx = (float)cx + 0.5f, fy = (float)cy + 0.5f, lo, hi;
    int32_t x, y;
    v = fm_clampf(v, 0.0f, 1.0f);
    lo = bipolar ? (v < 0.5f ? v : 0.5f) : 0.0f;
    hi = bipolar ? (v < 0.5f ? 0.5f : v) : v;
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            float dx = (float)x, dy = (float)y, d = fm_sqrtf(dx * dx + dy * dy), t, a;
            a = fm_clampf(ro + 0.5f - d, 0.0f, 1.0f) * fm_clampf(d - ri + 0.5f, 0.0f, 1.0f);
            if (a <= 0.0f)
                continue;
            t = turns(dy, dx) - a0;
            if (t < 0.0f)
                t += 1.0f;
            t /= sweep;
            if (t > 1.0f)
                continue;
            px_blend(cx + x, cy + y, (t >= lo && t <= hi) ? fill : track, (uint32_t)(a * 16.0f + 0.5f));
        }
    {
        float e0 = a0 * FM_TWO_PI, e1 = (a0 + sweep) * FM_TWO_PI, ev = (a0 + sweep * v) * FM_TWO_PI;
        float el = (a0 + sweep * lo) * FM_TWO_PI;
        disc(fx + fm_cosf(e0) * rm - 0.5f, fy + fm_sinf(e0) * rm - 0.5f, th * 0.5f, lo <= 0.0f && hi > 0.0f ? fill : track);
        disc(fx + fm_cosf(e1) * rm - 0.5f, fy + fm_sinf(e1) * rm - 0.5f, th * 0.5f, hi >= 1.0f ? fill : track);
        if (hi > lo)
            disc(fx + fm_cosf(el) * rm - 0.5f, fy + fm_sinf(el) * rm - 0.5f, th * 0.5f, fill);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 1.3f, bg);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 0.6f, fill);
    }
}

static void caps(char *d, const char *s, int n)  /* s in capitals, at most n - 1 characters */
{
    int i;
    for (i = 0; i < n - 1 && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static uint16_t mix(uint16_t a, uint16_t b, int t)   /* t 0..16: a -> b */
{
    int r, g, bl;
    if (t <= 0)
        return a;
    if (t >= 16)
        return b;
    r = ((a >> 11) * (16 - t) + (b >> 11) * t) / 16;
    g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) / 16;
    bl = ((a & 31) * (16 - t) + (b & 31) * t) / 16;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int q16(float x) { return x <= 0.0f ? 0 : x >= 1.0f ? 16 : (int)(x * 16.0f + 0.5f); }

static void tag(int32_t *x, const char *s, uint16_t bg, uint16_t fg)
{
    int32_t w = text_w(&FONT_XS, s) + 10;
    cv_round(*x, 6, w, 16, 6, bg);
    cv_text(*x + 5, 7, &FONT_XS, s, fg);
    *x += w + 4;
}

/* the battery (plat_battery): 0 (low) .. 3 bars, 4 a USB host powers the FM-1, -1 not read yet. The
 * simulator's "battery N" (host.c) stands in for it */
#ifdef PLAT_HOST
static int8_t batt_host = -2;                  /* -2: plat_battery's */
static int batt(void) { return batt_host > -2 ? batt_host : plat_battery(); }
#else
#define batt() plat_battery()
#endif
#define K_LOW K_ALERT                          /* the battery at one bar or none */
#define BATT_W 20                              /* the body 18 wide and its nub */
/* lying down at the header's right, its middle on the beat light's: three bars, rust at one or none; a
 * bolt instead on USB power; nothing until it is read */
static void draw_batt(int32_t x, int b)
{
    static const int8_t BOLT[7][2] = {{10, 2}, {9, 2}, {8, 2}, {7, 5}, {9, 2}, {8, 2}, {7, 2}};
    uint16_t c = b == 0 ? K_LOW : K_DIM;           /* neutral; an alert only when nearly empty */
    int i;
    cv_round(x, 3, 18, 10, 2, c);
    cv_rect(x + 1, 4, 16, 8, K_BG);
    cv_rect(x + 18, 6, 2, 4, c);
    if (b == 4) {
        for (i = 0; i < 7; i++)
            cv_rect(x + BOLT[i][0], 4 + i, BOLT[i][1], 1, K_TEXT);
        return;
    }
    for (i = 0; i < b && i < 3; i++)
        cv_rect(x + 2 + i * 5, 5, 4, 6, K_DIM);
}
static const char *batt_words(int b)
{
    static const char *const W[5] = {"Battery low", "Battery one third", "Battery two thirds", "Battery full",
                                     "On USB power"};
    return b >= 0 && b <= 4 ? W[b] : 0;
}

/* the bar along the bottom: the page and its dots, under it the story and act (where it is going, blinking while it
 * waits, a line under it as it glides) or the page's hint; a message takes the two lines for a moment. On the right:
 * the keys' mode (ACTS yellow, LEAD green) and the battery, neutral */
static const char *view_hint(void)
{
    if (ui.help == B_HOME + 1)
        return "let go of HOME to close";
    if (ui.view == V_STORY && ui.solos)
        return "solo: tap a mute key for all";
    if (ui.view == V_STORY)                      /* (0.10.23: and, by turns, the mutes) */
        return plat_ms() / 4000u & 1u ? "F#4-C#5: mute; hold: solo" : "keys: tap next, hold fade";
    if (ui.view == V_GROOVE && !ui.gsmode)
        return "hold SEL: the mutes";
    if (ui.view == V_SPACE || ui.view >= V_REV)
        return ui.view >= V_REV && (ui.fx_latch >> (ui.view - V_REV) & 1u) ? "double-tap its button: off" : "double-tap: latch";
    return 0;
}
static void draw_head(void)                     /* along the very top: the page and its dots; the battery */
{
    char t[24];
    if (ui.synth) {
        sy_head();
        return;
    }
    int k;
    int32_t x, pg = ui.help == B_HOME + 1 ? -1 : ui.view < NPAGES ? page_pos(ui.view) : -1;
    /* (0.10.1) Groove: a metronome: a small circle blinking on each beat, yellow on the bar's first */
    const uint32_t gt = en_g_tick, bt = gt % EN_GPPQ, bar1 = gt % ((uint32_t)en_bar_len * (EN_GPPQ / 4u)) < EN_GPPQ;
    const int blink = ui.groove && en_playing && !en_g_free ? (bt < EN_GPPQ / 5u ? (bar1 ? 2 : 1) : 0) + 4 : 0;   /* (not
                                                  * while the first loop is played in its own time) */
    const int load = ui.groove ? (int)plat_cpu_pct() : -1;   /* (0.10.6) Groove: how hard the FM-1 is working */
    uint32_t h = hash(hash(hash(2166136261u, (uint32_t)ui.view | (uint32_t)ui.help << 8), (uint32_t)(batt() + 1)), (uint32_t)blink);
    h = hash(h, (uint32_t)(load + 1));
    if (h == ui.sig[3])
        return;
    ui.sig[3] = h;
    cv_begin(240, HDR_H, K_BG);
    caps(t, ui.help == B_HOME + 1 ? "Buttons" : VIEW_NAME[ui.view], sizeof t);
    cv_text(8, 1, &FONT_XS, t, K_ACC);
    x = 82;                                      /* (the dots in one place, whatever the name's length) */
    for (k = 0; k < NORDER && !ui.ctl && ui.view < NPAGES; k++)
        cv_round(x + k * 7, 6, 4, 4, 2, k == pg ? K_ACC : K_LINE);
    if (load >= 0) {
        itoa_u((uint32_t)load, t);
        k = 0;
        while (t[k])
            k++;
        t[k] = '%', t[k + 1] = 0;
        cv_text(240 - 8 - BATT_W - 26 - text_w(&FONT_XS, t), 1, &FONT_XS, t, load > 85 ? K_ALERT : K_LINE);
    }
    if (blink) {                                 /* (lit a fifth of the beat; dim between, so it shows where it is) */
        const int32_t cx = 240 - 8 - BATT_W - 16;
        cv_round(cx - 4, 3, 9, 9, 5, blink == 6 ? K_ACC : blink == 5 ? K_TEXT : K_LINE);
    }
    if (batt() >= 0)
        draw_batt(240 - 8 - BATT_W, batt());
    cv_blit(0, HDR_Y);
}

/* the bar along the bottom: the story and act (where it is going, blinking while it waits, a line under it as it
 * glides), or the page's hint; a message takes it for a moment. At the right, the keys' mode (ACTS yellow, LEAD
 * green) */
static void draw_bar(void)
{
    int msg = plat_ms() < ui.msg_until;
    if (ui.synth) {
        sy_bar();
        return;
    }
    const char *hint = view_hint();
    uint32_t h = hash(hash(hash(2166136261u, proj.piece | (uint32_t)ui.view << 8 | (uint32_t)ui.lead << 16 | (uint32_t)ui.help << 17),
                           (uint32_t)msg),
                      (uint32_t)(tr.pending >= 0 ? plat_ms() / 400u & 1u : 0u) << 30 | (uint32_t)(tr.pending + 1) |
                          (uint32_t)tr.on << 8 | (uint32_t)tr.piece << 9 | (uint32_t)(tr.t * 20.0f) << 16);
    h = hash(h, (uint32_t)proj.par[P_ENERGY]);
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    h = hash(h, (uint32_t)ui.ctl | (uint32_t)ui.groove << 1 | (uint32_t)ui.pick << 2 | (uint32_t)ui.glane << 3 |
                    (uint32_t)en_g_state[ui.glane] << 5);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, BAR_H, K_BG);
    cv_rect(0, 0, 240, 1, K_LINE);
    if (ui.pick || (ui.groove && ui.view < V_REV)) {   /* (0.10) the modes; Groove: its lane, and the way about */
        const int rec = !ui.pick && (en_g_state[ui.glane] == EN_GS_REC || en_g_state[ui.glane] == EN_GS_DUB ||
                                     en_g_state[ui.glane] == EN_GS_ARM);
        const char *box = ui.pick ? "MODES" : en_g_state[ui.glane] == EN_GS_ARM ? "ARMED" : rec ? "REC" : "GROOVE";
        const uint16_t bc = ui.pick ? K_ACC : rec ? K_ALERT : K_PAD;
        const int32_t bw = text_w(&FONT_XS, box) + 12;
        cv_round(236 - bw, 3, bw, 16, 4, bc);
        cv_round(237 - bw, 4, bw - 2, 14, 3, K_BG);
        text_c(236 - bw / 2, 4, &FONT_XS, box, bc);
        if (msg) {
            int32_t x = cv_text(8, 4, &FONT_XS, ui.msg[0], K_TEXT);
            cv_text(x + 6, 4, &FONT_XS, ui.msg[1], ui.msg_alert ? K_ALERT : K_ACC);
        } else if (ui.pick) {
            cv_text(8, 4, &FONT_XS, "GLO twice: back", K_DIM);
        } else {
            int32_t x = cv_text(8, 4, &FONT_XS, G_LANE[ui.glane], g_col(ui.glane));
            cv_text(x + 6, 4, &FONT_XS, "SEL held: mutes", K_DIM);
        }
        cv_blit(0, BAR_Y);
        return;
    }
    if (ui.ctl) {                                /* (0.9) the Controller mode: MIDI, and the way back */
        cv_round(192, 3, 42, 16, 4, K_PAD);
        cv_round(193, 4, 40, 14, 3, K_BG);
        text_c(213, 4, &FONT_XS, "MIDI", K_PAD);
        if (msg) {
            int32_t x = cv_text(8, 4, &FONT_XS, ui.msg[0], K_TEXT);
            cv_text(x + 6, 4, &FONT_XS, ui.msg[1], ui.msg_alert ? K_ALERT : K_ACC);
        } else {
            cv_text(8, 4, &FONT_XS, "GLO twice: back to StoryBox", K_DIM);
        }
        cv_blit(0, BAR_Y);
        return;
    }
    {   /* the mode, boxed, at the right */
        const char *m = ui.lead ? "LEAD" : "ACTS";
        uint16_t c = ui.lead ? K_ALERT : K_ACC;   /* (0.7: LEAD in pink) */
        cv_round(192, 3, 42, 16, 4, c);
        cv_round(193, 4, 40, 14, 3, K_BG);
        text_c(213, 4, &FONT_XS, m, c);
    }
    if (msg) {
        int32_t x = cv_text(8, 4, &FONT_XS, ui.msg[0], K_TEXT);
        cv_text(x + 6, 4, &FONT_XS, ui.msg[1], ui.msg_alert ? K_ALERT : K_ACC);
    } else if (hint) {
        cv_text(8, 4, &FONT_XS, hint, K_DIM);
    } else {   /* the story and act; where it is going */
        int32_t x = cv_text(8, 4, &FONT_XS, en_story_name(proj.piece / EN_NACT), K_DIM);
        x = cv_text(x + 3, 4, &FONT_XS, ".", K_LINE);
        x = cv_text(x + 3, 4, &FONT_XS, en_act_name(proj.piece), K_TEXT);
        if (tr.pending >= 0 || tr.on) {
            int goal = tr.pending >= 0 ? tr.pending : tr.piece;
            const char *g = goal / EN_NACT != proj.piece / EN_NACT ? en_story_name(goal / EN_NACT) : en_act_name(goal);
            int32_t gx = x + 5, gw = text_w(&FONT_XS, g);
            if (gx + 10 + gw <= 150) {
                cv_rect(gx, 11, 6, 1, K_DIM);            /* an arrow */
                cv_rect(gx + 4, 9, 1, 5, K_DIM);
                cv_rect(gx + 5, 10, 1, 3, K_DIM);
                if (tr.on) {                             /* the glide's progress, under the name */
                    cv_rect(gx + 10, 18, gw, 1, K_LINE);
                    cv_rect(gx + 10, 18, (int32_t)((float)gw * tr.t), 1, K_ACC);
                }
                cv_text(gx + 10, 4, &FONT_XS, g, tr.pending >= 0 && (plat_ms() / 400u & 1u) ? K_LINE : K_ACC);
            }
        }
    }
    {   /* 0.7: Energy, always, left of the mode: eight blocks the same size, filling green, yellow, fuchsia */
        int k, lit = (proj.par[P_ENERGY] * 8 + 50) / 100;
        cv_rect(152, 2, 38, 18, K_BG);           /* (over a long line's end) */
        for (k = 0; k < 8; k++)
            cv_rect(156 + k * 4, 7, 3, 8, k < lit ? (k < 3 ? K_PAD : k < 6 ? K_ACC : K_ALERT) : K_PANEL);
    }
    cv_blit(0, BAR_Y);
}

/* HOME: rings, from the outside in: the drums' steps in the bar (hits larger, the step now yellow); the bass, an arc
 * as loud as it is; the bells' notes, fading behind each loop's playhead; the pad, an arc; the chord in the middle */
#define CX 120
#define CY 72
static void polar(int32_t cx, int32_t cy, float r, int i, int n, int32_t *x, int32_t *y)
{
    float a = (float)i * (FM_TWO_PI / (float)n);  /* step i of n, clockwise from the top */
    float sx = fm_sinf(a) * r, sy = fm_cosf(a) * r;
    *x = cx + (int32_t)(sx + (sx < 0.0f ? -0.5f : 0.5f));
    *y = cy - (int32_t)(sy + (sy < 0.0f ? -0.5f : 0.5f));
}

static const char *chord_now(char *nm)          /* the chord's name ("Em7") */
{
    int pcs[EN_NPAD + 1], k;
    pcs[0] = en_chord_root;
    for (k = 0; k < EN_NPAD; k++)
        pcs[k + 1] = en_chord[k] % 12;
    return en_chord_name(pcs, EN_NPAD + 1, nm);
}

/* StoryBox 0.4: everything in segments, like the meters. seg() draws a thick arc from turn a0 to a1 (clockwise from
 * the top), w px wide, as discs along it */
static void seg(float r, float w, float a0, float a1, uint16_t c)
{
    float a, step = 1.6f / (FM_TWO_PI * r);      /* (a disc every ~1.6 px) */
    int32_t rr = (int32_t)(w * 0.5f + 0.5f);
    for (a = a0; a <= a1; a += step) {
        float t = a * FM_TWO_PI, sx = fm_sinf(t) * r, sy = fm_cosf(t) * r;
        cv_disc(CX + (int32_t)(sx + (sx < 0.0f ? -0.5f : 0.5f)), CY - (int32_t)(sy + (sy < 0.0f ? -0.5f : 0.5f)), rr, c);
    }
}
static void seg_ring(float r, float w, int n, float v, uint16_t track, uint16_t fill)   /* n segments, v of them lit */
{
    int i, lit = (int)(fm_clampf(v, 0.0f, 1.0f) * (float)n + 0.5f);
    const float gap = 2.5f / (FM_TWO_PI * r);
    for (i = 0; i < n; i++)
        seg(r, w, (float)i / (float)n + gap, (float)(i + 1) / (float)n - gap, i < lit ? fill : track);
}

static uint32_t drum_steps(void)                 /* the hits in the bar: the thump's, and the backbeat's snare */
{
    uint32_t p = en_drum_pat[0];
    if (proj.par[P_KIT] == 3 && en_bar_len == 16)
        p |= 1u << 12;
    else if (proj.par[P_KIT] && en_bar_len == 16)
        p |= 1u << 4 | 1u << 12;
    if (proj.par[P_KIT] && en_bar_len == 12)
        p |= 1u << 4 | 1u << 8;
    return p;
}

/* the rings, one of them in focus (an instrument's page: the others dimmed; -1 none, 9 all dimmed): the drums a
 * segment a step (hits thick, the step now yellow); the bass and the pad as loud as they are, lit segments; the
 * melody's notes lighting their places in their loops, fading; the chord's name in the middle */
static uint16_t focus_c(int focus, int ring, uint16_t c) { return focus < 0 || focus == ring ? c : mix(K_BG, c, 5); }
static float ring_sc = 1.0f;                     /* (the rings' size) */
static int ring_chord = 1;                       /* (the chord's name in the middle) */
static void draw_rings(int focus)
{
    int i, l, n = en_bar_len, pos = en_drum_pos[0];
    uint32_t p = drum_steps();
    const float gap = 3.0f / (FM_TWO_PI * 66.0f * ring_sc);
    for (i = 0; i < n; i++) {                    /* the drums */
        int cur = en_playing && i == pos, hit = (int)(p >> i & 1u) && proj.par[P_PULSE] > 0;
        uint16_t c = cur ? K_ACC : hit ? (en_pulse_rest ? K_LINE : K_PULSE) : K_PANEL;
        seg(66.0f * ring_sc, hit || cur ? 6.0f : 3.0f, (float)i / (float)n + gap, (float)(i + 1) / (float)n - gap,
            focus_c(focus, 3, c));
    }
    seg_ring(54.0f * ring_sc, 6.0f, 24, en_bass_level * (float)proj.par[P_BASS] * 0.012f, focus_c(focus, 2, K_PANEL),
             focus_c(focus, 2, K_BASS));
    for (l = 0; l < EN_NLOOP; l++) {             /* the melody: each loop's last few notes, fading */
        int len = en_loop_len[l], k;
        if (!en_playing || len <= 0 || !proj.par[P_BELLS])
            continue;
        for (k = 4; k >= 0; k--) {
            int s = ((int)en_loop_pos[l] - k + len) % len;
            float g = (float)s / (float)len, gp = 2.0f / (FM_TWO_PI * 42.0f * ring_sc);
            if (en_loop_note[l][s] < 0)
                continue;
            seg((42.0f - (float)l * 1.5f) * ring_sc, 5.0f, g + gp, g + 1.0f / (float)len - gp,
                focus_c(focus, 1, mix(K_BG, K_BELL, (uint32_t)(16 - k * 3))));
        }
    }
    seg_ring(30.0f * ring_sc, 6.0f, 16, en_pad_level * (float)proj.par[P_PAD] * 0.012f, focus_c(focus, 0, K_PANEL),
             focus_c(focus, 0, K_PAD));
    if (ring_chord) {   /* the chord's name, in the middle; "held" under it while frozen */
        char nm[16];
        chord_now(nm);
        text_c(CX, CY - 9, text_w(&FONT_B, nm) <= 40 ? &FONT_B : &FONT_XS, nm,
               en_frozen ? K_FROST : focus < 0 || focus == 0 ? K_TEXT : K_DIM);
        if (en_frozen)
            text_c(CX, CY + 7, &FONT_XS, "held", K_FROST);
    }
}

/* Feel: Energy, one meter: ALGORITHM's setting lit, a marker riding on it where the music is now (the slow swell,
 * Motion's, about the setting); Tension; how near the next chord is */
static void meter(int32_t y, int32_t h, int v, uint16_t lo, uint16_t hi)   /* 20 segments, v of 100 lit */
{
    int k, lit = (v + 2) / 5;
    for (k = 0; k < 20; k++) {
        uint16_t c = k < lit ? mix(lo, hi, (uint32_t)(k * 16 / 19)) : K_PANEL;
        cv_round(10 + k * 11, y, 9, h, 2, c);
    }
}
static void meter2(int32_t x, int32_t y, int32_t h, int v, uint16_t off, uint16_t lo, uint16_t hi)   /* v of 100 lit, from x
                                                                                               * to 230; unlit tinted */
{
    int k, n = (230 - x + 2) / 11, lit = (v * n + 50) / 100;
    for (k = 0; k < n; k++)
        cv_round(x + k * 11, y, 9, h, 2, k < lit ? mix(lo, hi, (uint32_t)(k * 16 / (n - 1))) : off);
}
/* (0.8.1) the Perform page (the Feel page's knobs): the chord now, big; the progression's loop, a cell a bar, its chords
 * over them and the bar now lit; and the act keys, big: F G A B and their acts, the one playing lit, the one coming
 * outlined */
/* (0.8.11) the one-shots' row and the act tiles, the same on the Acts and Story pages */
static void draw_oneshots(int cur, int32_t y)
{
    static const char *const SK[EN_NSTING] = {"F#", "G#", "A#"};   /* (0.8.13: their keys now) */
    int k, th = en_theme_busy();
    for (k = 0; k < EN_NSTING; k++) {
        int32_t x = 6 + k * 77;
        int has = en_sting_len(cur, k) != 0, me = has && ui.sting_k == k + 1,
            play = me && (th == 2 || (!th && plat_ms() - ui.sting_t < 2500u)), wait = me && th == 1;
        const char *n = has ? en_sting_name(cur, k) : "-";
        cv_round(x, y, 74, 20, 5, play || wait ? K_ALERT : has ? mix(K_BG, K_ALERT, 5) : K_PANEL);   /* (0.8.13: dim pink) */
        if (wait)
            cv_round(x + 2, y + 2, 70, 16, 4, K_BG);
        cv_text(x + 4, y + 3, &FONT_XS, SK[k], play ? K_BG : has ? mix(K_BG, K_ALERT, 12) : K_DIM);
        cv_text(x + 22, text_w(&FONT_S, n) <= 50 ? y + 2 : y + 4, text_w(&FONT_S, n) <= 50 ? &FONT_S : &FONT_XS, n,
                play ? K_BG : wait ? K_ALERT : has ? K_TEXT : K_LINE);
    }
}
static void draw_act_tiles(int base, int cur, int next, int32_t y)   /* base: a piece of the story shown; cur: the act
                                                  * playing; next: the one coming */
{
    static const char *const KN[4] = {"F", "G", "A", "B"};
    int a;
    for (a = 0; a < EN_NACT; a++) {
        int32_t x = 6 + a * 58;
        int pc = base / EN_NACT * EN_NACT + a, on = pc == cur, nx = pc == next && next != cur;
        cv_round(x, y, 54, 40, 8, on ? K_PAD : nx ? K_ACC : K_PANEL);
        if (!on)
            cv_round(x + 2, y + 2, 50, 36, 6, nx ? K_BG : K_PANEL);
        text_c(x + 27, y + 2, &FONT_B, KN[a], on ? K_BG : nx ? K_ACC : K_TEXT);
        {
            const char *an = en_act_name(pc);
            uint16_t c = on ? K_BG : nx ? K_ACC : K_DIM;
            if (text_w(&FONT_XS, an) <= 50) {
                text_c(x + 27, y + 22, &FONT_XS, an, c);
            } else {                             /* (two words, two lines: "Lights / Down") */
                char w1[16];
                int k = 0;
                while (an[k] && an[k] != ' ' && k < 15)
                    w1[k] = an[k], k++;
                w1[k] = 0;
                text_c(x + 27, y + 16, &FONT_XS, w1, c);
                text_c(x + 27, y + 27, &FONT_XS, an[k] ? an + k + 1 : "", c);
            }
        }
    }
}

static void draw_chord_big(int32_t x, int32_t y, const char *nm)   /* (0.8.6) a lead sheet's chord: the root big
                                                  * (FONT_L, capitals), its sharp or flat and its kind beside it */
{
    char r[2], acc[2], q[12];
    int k = 0, n = 0;
    r[0] = nm[0];
    r[1] = 0;
    acc[0] = acc[1] = 0;
    if (nm[0] && (nm[1] == '#' || nm[1] == 'b'))
        acc[0] = nm[1], k = 2;
    else
        k = nm[0] ? 1 : 0;
    if (nm[k] == 'M') {                          /* (a major seventh, as a lead sheet writes it: "maj7") */
        q[n++] = 'm', q[n++] = 'a', q[n++] = 'j';
        k++;
    }
    while (nm[k] && n < 11)
        q[n++] = nm[k++];
    q[n] = 0;
    cv_text(x, y, &FONT_L, r, K_TEXT);
    x += text_w(&FONT_L, r) + 1;
    if (acc[0]) {
        cv_text(x, y + 1, &FONT_B, acc[0] == 'b' ? "b" : "#", K_TEXT);
        x += text_w(&FONT_B, acc) + 1;
    }
    cv_text(x, y + 14, &FONT_B, q, K_ACC);
}
/* (0.8.9) without a written progression (the chords free): the last few chords, the one now lit and filling toward the
 * next (Drift); kept as they come */
#define CH_HIST 6
static char ch_hist[CH_HIST][12];
static int ch_hist_n;
static void chord_hist_tick(void)
{
    char nm[16];
    int k;
    if (!en_playing)
        return;
    chord_now(nm);
    if (ch_hist_n && bt_eq(ch_hist[(ch_hist_n - 1) % CH_HIST], nm))
        return;
    for (k = 0; k < 11 && nm[k]; k++)
        ch_hist[ch_hist_n % CH_HIST][k] = nm[k];
    ch_hist[ch_hist_n % CH_HIST][k] = 0;
    ch_hist_n++;
}
static void draw_perform(void)
{
    char nm[16];
    int cur = tr.on ? tr.piece : proj.piece, next = tr.pending >= 0 ? tr.pending : tr.on ? tr.piece : -1;
    int bars = en_loop_bars, bar = en_loop_bar, ns = en_prog_steps();
    if (en_playing)
        draw_chord_big(8, 0, chord_now(nm));     /* the chord now, big */
    else
        cv_text(8, 0, &FONT_L, "-", K_DIM);
    if (bar >= 0 && bars > 0) {
        char t[16];
        int n = 0;
        itoa_u((uint32_t)(bar + 1), t);
        while (t[n])
            n++;
        t[n++] = ' ';
        t[n++] = 'o';
        t[n++] = 'f';
        t[n++] = ' ';
        itoa_u((uint32_t)bars, t + n);
        cv_text(230 - text_w(&FONT_XS, "BAR"), 2, &FONT_XS, "BAR", K_DIM);
        cv_text(230 - text_w(&FONT_B, t), 15, &FONT_B, t, K_TEXT);
    } else {
        cv_text(230 - text_w(&FONT_XS, "CHORDS"), 2, &FONT_XS, "CHORDS", K_DIM);
        cv_text(230 - text_w(&FONT_B, "free"), 15, &FONT_B, "free", K_TEXT);
    }
    {                                            /* (0.8.9) the story and act, big, in the middle */
        const char *sn = en_story_name(cur / EN_NACT), *an = en_act_name(cur);
        text_c(128, 1, &FONT_XS, sn, K_DIM);
        text_c(128, 14, text_w(&FONT_B, an) <= 96 ? &FONT_B : &FONT_S, an, K_TEXT);
    }
    if (ns == 0 && en_playing) {                 /* (0.8.9) free chords: the last few, the one now filling */
        int k, m = ch_hist_n < CH_HIST ? ch_hist_n : CH_HIST;
        int32_t cw = 34;
        for (k = 0; k < m; k++) {
            const char *c = ch_hist[(ch_hist_n - m + k) % CH_HIST];
            int32_t x = 8 + (k + CH_HIST - m) * (cw + 4);
            int now = k == m - 1;
            cv_text(x, 38, &FONT_XS, c, now ? K_ACC : K_DIM);
            cv_round(x, 54, cw, 18, 3, now ? K_PANEL : mix(K_BG, K_ACC, 6));
            if (now)
                cv_round(x, 54, 3 + (int32_t)((float)(cw - 3) * fm_clampf(en_drift, 0.0f, 1.0f)), 18, 3, K_ACC);
        }
    }
    if (ns > 0 && bars > 0 && bar >= 0) {        /* the loop: (0.8.10) a cell a beat, 3 a bar in 3/4, 4 in 4/4; a
                                                  * wider gap between bars, wider still between chords; its chords over */
        const int bpb = (int)en_bar_len / 4 > 0 ? (int)en_bar_len / 4 : 4, tot = bars * bpb, cb = en_loop_beat;
        int32_t cw = (224 - (tot - 1) - (bars - 1) - 2 * (ns - 1)) / tot, x = 8, b = 0, i;
        if (cw < 2)
            cw = 2;
        for (i = 0; i < ns && b < bars; i++) {
            int nb = en_prog_label(i, nm), k, here;
            int32_t segw;
            if (nb < 1)
                nb = 1;
            here = bar >= b && bar < b + nb;
            segw = nb * bpb * (cw + 1) + nb;
            if (text_w(&FONT_XS, nm) + 2 > segw) {   /* (short: "maj7" as "M7", then the root alone) */
                int q, r;
                for (q = 0; nm[q]; q++)
                    if (nm[q] == 'm' && nm[q + 1] == 'a' && nm[q + 2] == 'j') {
                        nm[q] = 'M';
                        for (r = q + 1; nm[r + 2]; r++)
                            nm[r] = nm[r + 2];
                        nm[r] = 0;
                        break;
                    }
                if (text_w(&FONT_XS, nm) + 2 > segw)
                    nm[nm[1] == '#' || nm[1] == 'b' ? 2 : 1] = 0;
            }
            if (nm[0])
                cv_text(x, 38, &FONT_XS, nm, here ? K_ACC : K_DIM);
            for (k = 0; k < nb && b < bars; k++, b++) {
                int t;
                for (t = 0; t < bpb; t++, x += cw + 1) {
                    int bt = b * bpb + t;
                    cv_round(x, 54, cw, 18, cw >= 5 ? 2 : 1,
                             bt == cb ? K_ACC : bt < cb ? mix(K_BG, K_ACC, 6) : here ? mix(K_BG, K_ACC, 4) : K_PANEL);
                }
                x += 1;                          /* (a bar's gap) */
            }
            x += 2;                              /* (a chord's) */
        }
    }
    if (ns > 0 && en_playing && !(bars > 0 && bar >= 0))   /* (0.10.31) why the loop isn't drawn */
        text_c(120, 54, &FONT_XS, proj.par[P_FREEDOM] >= 100 ? "Deviate at 100: chords free, no loop" : "the loop shows from its next start",
               K_DIM);
    draw_oneshots(cur, 78);                      /* (0.8.14: back at the bottom, as in 0.8.12) */
    draw_act_tiles(cur, cur, next, 102);
}

/* how loud each instrument is now (the Mixer's strips are draw_inst_strips, 0.7) */
static float mix_meter[4];
static void mix_meter_tick(void)                 /* how loud each is now (rising fast, falling slower) */
{
    float m = 0.0f, d = 0.0f, v[4];
    int i;
    for (i = 0; i < EN_NLOOP; i++)
        m = fm_maxf(m, en_loop_glow[i]);
    for (i = 0; i < EN_NDRUM; i++)
        d = fm_maxf(d, en_drum_glow[i]);
    v[0] = en_pad_level * (float)proj.par[P_PAD] * 0.012f;
    v[1] = m * (float)proj.par[P_BELLS] * 0.012f;
    v[2] = en_bass_level * (float)proj.par[P_BASS] * 0.012f;
    v[3] = d * (float)proj.par[P_PULSE] * 0.012f;
    for (i = 0; i < 4; i++) {
        float t = en_playing ? fm_clampf(v[i], 0.0f, 1.0f) : 0.0f;
        mix_meter[i] = t > mix_meter[i] ? t : mix_meter[i] * 0.94f;
    }
}

/* Colours: each instrument's own effect, in the Mixer's order, its card with a picture of what it does */
static void draw_colours(void)
{
    static const char *const EN[4] = {"Shimmer", "Echo", "Drive", "Punch"};
    static const char *const TN[4] = {"Pad", "Melody", "Bass", "Drums"};
    const uint16_t TC[4] = {K_PAD, K_BELL, K_BASS, K_PULSE};
    static const uint8_t EP[4] = {P_SHIMMER, P_MECHO, P_DRIVE, P_CRUSH};
    int i, k;
    for (i = 0; i < 4; i++) {
        int32_t x = 4 + i * 59, cx = x + 26, cy = 40, px = x + 6, py = cy;
        int v = proj.par[EP[i]];
        uint16_t c = v ? TC[i] : mix(K_BG, TC[i], 7);
        cv_round(x, 4, 53, 126, 8, K_PANEL);
        switch (i) {
        case 0:                                  /* a sparkle */
            for (k = 0; k < 8; k++) {
                int32_t ex, ey;
                polar(cx, cy, k & 1 ? 12.0f : 19.0f, k, 8, &ex, &ey);
                cv_line(cx, cy, ex, ey, c);
                cv_disc(ex, ey, 2, c);
            }
            break;
        case 1:                                  /* echoes, fading */
            for (k = 0; k < 5; k++)
                cv_disc(x + 9 + k * 9, cy + (k & 1 ? 6 : -6), 5 - k, mix(K_PANEL, c, (uint32_t)(16 - k * 3)));
            break;
        case 2:                                  /* a wave, clipped */
            for (k = 0; k <= 40; k += 2) {
                float w = 22.0f * fm_sinf((float)k * 0.16f);
                int32_t y = cy - (int32_t)fm_clampf(w, -11.0f, 11.0f);
                if (k)
                    cv_line(px, py, x + 6 + k, y, c);
                px = x + 6 + k, py = y;
            }
            break;
        default:                                 /* (0.7, Punch) three hits, each a tall attack and a short tail */
            for (k = 0; k < 3; k++) {
                int32_t hx = x + 8 + k * 14, j;
                for (j = 0; j < 12; j++) {
                    int32_t h = j == 0 ? 26 : 26 * (12 - j) / 30;
                    cv_rect(hx + j, cy + 13 - h, 1, h, j == 0 ? c : mix(K_PANEL, c, 10));
                }
            }
            break;
        }
        text_c(cx, 74, &FONT_S, EN[i], v ? K_TEXT : K_DIM);
        text_c(cx, 90, &FONT_XS, TN[i], TC[i]);
        {
            char t[8];
            itoa_u((uint32_t)v, t);
            text_c(cx, 108, &FONT_XS, t, v ? K_TEXT : K_LINE);
        }
    }
}

/* a button's card (help_tick): its name, then what it does. A line starting with a space goes on from the one
 * before (a screen reader joins them: sp_line) */
#define HELP_LINES 4
static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "OCT-", "OCT+"};
static const char *const BTN_DOES[12] = {"Colours", "Effects", "Filter", "Shuffle", "Lead", "Setup",
                                         "Story", "Save", "Throw/Cloud", "Glitch", "Play", "Freeze"};
static int help_lines(int b, const char *l[HELP_LINES])
{
    int n = 0;
#define L(t) (l[n++] = (t))
    switch (b) {
    case B_SEL: L("ACTS"); L("THE CHORD, THE LOOP, THE ONE-SHOTS,"); L("THE ACTS (EFFECTS 2: SELECT)"); break;
    case B_FX: L("EFFECTS"); L("EACH INSTRUMENT'S OWN:"); L("SHIMMER, ECHO, DRIVE, PUNCH"); break;
    case B_GLO: L("TWICE: THE MODES"); L("F STORYBOX, G GROOVE"); L("A CONTROLLER"); break;
    case B_EDIT: L("LEAD: THE KEYS PLAY A LEAD"); L("IN THE SCALE. KNOB 4: ITS OCTAVE"); L("AGAIN: BACK TO THE ACTS"); break;
    case B_REC: L("FREEZE: THE CHORD HOLDS"); L(" AND THE REVERB RINGS ON"); L("AGAIN: THAW"); L("TWICE: KEYS LEAD / ACTS"); break;
    case B_OCTDN: L("ANSWER: A STEP DOWN"); L("BOTH: ANSWER OFF"); break;
    case B_OCTUP: L("ANSWER: A STEP UP, TO IMPROVISING"); L("BOTH: ANSWER OFF"); break;
    case B_SAVE:
        if (ui.view == V_BT) {
            L("CONNECTS THE SPEAKER");
            L("OR LETS IT GO");
            L("KEEP HOLDING: FORGET IT");
        } else {
            L("SAVES EVERY ACT");
            L("KEEP HOLDING: THE ACT");
            L(" BACK TO ITS RECIPE");
        }
        break;
    case B_HOME: L("HOME STORY, FX EFFECTS, SEL ACTS,"); L(" ENV FILTER, LFO SHUFFLE,");
        L(" EDIT LEAD, GLO SETUP, SAVE, ARP THROW,"); L(" SEQ GLITCH, PLAY, REC FREEZE"); break;
    default: break;
    }
#undef L
    return n;
}

static void draw_buttons(void)                   /* HOME held: what each button does, laid out as they are */
{
    int r, c;
    text_c(120, 4, &FONT_XS, "WHAT EACH BUTTON DOES", K_DIM);
    for (r = 0; r < 2; r++)
        for (c = 0; c < 6; c++) {
            int i = r * 6 + c;
            int32_t x = 1 + c * 40, y = 20 + r * 48, sh = c == 2 ? -2 : c == 3 ? 2 : 0;   /* (Reverse, Stutter: apart) */
            cv_round(x, y, 38, 44, 5, K_PANEL);
            text_c(x + 19, y + 5, &FONT_XS, BTN_LABEL[i], K_ACC);
            text_c(x + 19 + sh, y + 23, &FONT_XS, BTN_DOES[i], K_TEXT);
        }
    text_c(120, 116, &FONT_XS, "SELECT: pages   PRESETS: act", K_DIM);
    text_c(120, 130, &FONT_XS, "ALGORITHM: energy   HOME+SELECT: fade", K_DIM);
}

static void draw_help(void)
{
    const char *l[HELP_LINES];
    int n, k;
    if (ui.help == B_HOME + 1) {
        draw_buttons();
        return;
    }
    n = help_lines(ui.help - 1, l);
    cv_round(16, 18, 208, 116, 6, K_PANEL);
    cv_round(16, 18, 208, 26, 6, K_TEXT);
    cv_rect(16, 38, 208, 6, K_TEXT);
    text_c(120, 22, &FONT_B, BTN_LABEL[ui.help - 1], K_BG);
    for (k = 0; k < n; k++)
        text_c(120, 60 + k * 20, &FONT_S, l[k] + (l[k][0] == ' '), K_TEXT);
}

/* Story (HOME): the keyboard as four short rows, left to right as under the hands (F3-B3, C4-F4, F#4-B4, C5-E5).
 * Each key its letter; the black keys' jobs above their row, the white keys' under it, each in its zone's colour:
 * the acts yellow, the mix in its instruments' colours (muted dim, soloed yellow), the breakdown and the stings pink,
 * the stories blue. Where it is: filled; where it is going: blinking; a spare key: dark */
/* (0.8.10) the Story page, calmer: rows in the keys' order, centred. Up top the mutes (F#3 G#3 A#3 C#4) and Break
 * (D#4); the four acts (F3 G3 A3 B3) big; the stories, a row a bank (C4 D4 E4 his; F4 .. B4 the middle; C5 D5 E5 the
 * house music); the one-shots (C#5 D#5 F#5) at the bottom. The one playing lit, the one coming blinking */
static int mute_holding(float *f)               /* (0.10.23) a mute key held on the Story page: its layer, how far to a solo */
{
    int i;
    if (ui.lead || !ui.acts)
        return -1;
    for (i = 0; i < NKEYS; i++)
        if (KEY_ACT[i] >= KEY_TRACK && KEY_ACT[i] < KEY_TRACK + 4 && (ui.keys >> i & 1u)) {
            const uint32_t t = plat_ms() - ui.key_t[i];
            *f = ui.key_held >> i & 1u ? 1.0f : t < 120u ? -1.0f : (float)t / (float)KEY_HOLD;
            if (*f < 0.0f)                       /* (a tap: no banner) */
                return -1;
            return KEY_ACT[i] - KEY_TRACK;
        }
    return -1;
}
static void draw_map(void)
{
    const uint16_t TC[4] = {K_PAD, K_BELL, K_BASS, K_PULSE};
    static const char *const SHORT[EN_NSTORY] = {"Pre-show", "Sleep", "Palm Wine", "Market", "Fast & Slow", "Inside",
                                                 "Fly", "Intermission", "Post Show", "Rooftop"};
    static const int8_t BANK[3][4] = {{5, 6, 4, -1}, {2, 3, 9, 1}, {0, 7, 8, -1}};
    int cur = proj.piece, goal = tr.pending >= 0 ? tr.pending : tr.on ? tr.piece : -1, blink = (plat_ms() / 300u) & 1u, k, r;
    int shown = goal >= 0 && goal / EN_NACT != cur / EN_NACT ? goal : cur;   /* the story it is in, or going to */
    int bd_on = en_bd == 1 && ui.bd_asked, bd_wait = en_bd == 2 || (en_bd == 1 && !ui.bd_asked) || (ui.bd_asked && !en_bd);
    {                                            /* the mutes, the drum solo and Break, a row of chips (0.8.13: under the
                                                  * one-shots and acts). (0.10.23) Named: heard in its colour, muted dim
                                                  * and struck through, soloed yellow */
        static const char *const TN[6] = {"Pad", "Melody", "Bass", "Drums", "Drum solo", "Break"};
        const int32_t y = 0;
        int32_t x = 2, rest, cw[6], tw = 0, pad;
        int ds_on = en_ds == 1 && ui.ds_asked, ds_wait = en_ds == 2 || (ui.ds_asked && !en_ds);
        for (k = 0; k < 6; k++)                  /* (each as wide as its name, the room shared out) */
            tw += cw[k] = text_w(&FONT_XS, TN[k]);
        pad = (236 - 2 - tw - 5 * 2) / 6;
        for (k = 0; k < 6; k++)
            cw[k] += pad;
        for (k = 0; k < 4; k++) {
            int solo = ui.solos >> k & 1u, heard = ui.solos ? solo : !(ui.mutes >> k & 1u);
            cv_round(x, y, cw[k], 15, 4, solo ? K_ACC : K_PANEL);
            text_c(x + cw[k] / 2, y + 1, &FONT_XS, TN[k], solo ? K_BG : heard ? TC[k] : mix(K_PANEL, TC[k], 5));
            if (!heard && !ui.solos)
                cv_rect(x + 3, y + 8, cw[k] - 6, 1, mix(K_PANEL, TC[k], 7));
            x += cw[k] + 2;
        }
        rest = cw[4];
        cv_round(x, y, rest, 15, 4, ds_on ? K_PULSE : ds_wait && blink ? K_PULSE : K_PANEL);
        text_c(x + rest / 2, y + 1, &FONT_XS, TN[4], ds_on || (ds_wait && blink) ? K_BG : K_DIM);
        x += rest + 2;
        cv_round(x, y, 236 - x, 15, 4, bd_on ? K_ALERT : bd_wait && blink ? K_ALERT : K_PANEL);
        text_c(x + (236 - x) / 2, y + 1, &FONT_XS, "Break", bd_on || (bd_wait && blink) ? K_BG : K_DIM);
    }
    for (r = 0; r < 3; r++) {                    /* the stories, a row a bank, centred */
        int n = BANK[r][3] < 0 ? 3 : 4;
        int32_t w = n == 3 ? 76 : 58, gap = 2, x0 = (240 - (n * w + (n - 1) * gap)) / 2, y = 19 + r * 19;
        for (k = 0; k < n; k++) {
            int st = BANK[r][k], here = st == cur / EN_NACT, going = goal >= 0 && st == goal / EN_NACT && !here;
            int32_t x = x0 + k * (w + gap);
            cv_round(x, y, w, 17, 4, here ? K_ACC : going && blink ? mix(K_BG, K_ACC, 10) : mix(K_BG, K_ACC, 5));   /* (0.8.13:
                                                  * the rest dim yellow) */
            text_c(x + w / 2, y + 1, &FONT_XS, SHORT[st], here ? K_BG : going ? K_ACC : K_TEXT);
        }
    }
    draw_oneshots(shown, 78);                   /* (0.8.11: as on the Acts page, the acts at the bottom) */
    draw_act_tiles(shown, cur, goal, 102);
    {                                            /* (0.10.23) a mute key held: keep holding to solo, the hold filling */
        int l;
        float f;
        if ((l = mute_holding(&f)) >= 0) {
            static const char *const TN[4] = {"PAD", "MELODY", "BASS", "DRUMS"};
            cv_round(20, 20, 200, 54, 8, TC[l]);
            cv_round(22, 22, 196, 50, 7, K_BG);
            text_c(120, 25, &FONT_B, TN[l], TC[l]);
            if (f >= 1.0f)
                text_c(120, 47, &FONT_XS, ui.solos >> l & 1u ? "soloed" : "solo off", K_ACC);
            else {
                text_c(120, 43, &FONT_XS, "keep holding: solo", K_TEXT);
                cv_round(40, 60, 160, 6, 3, K_PANEL);
                cv_round(40, 60, 4 + (int32_t)(156.0f * f), 6, 3, K_ACC);
            }
        }
    }
}

/* EDIT, the lead: a trace of the melody played: the scale's notes as lines across (the root's brighter, named), each
 * note a bar from when it was struck to when it was let go, drifting left over 8 s and fading from yellow to green;
 * a note held, a yellow head at the right */
#define TRACE_N 24
#define TRACE_MS 8000u
static struct {
    uint8_t pitch, on, ans;                      /* pitch: 0..26 above F3 (the key's, snapped); on: still held; ans: the
                                                  * answer's (0.6: its own colour; on: its note) */
    uint32_t t0, t1;
} trace[TRACE_N];
static int trace_head;
static uint32_t trace_keys;
static uint8_t trace_ans_r;
static void lead_trace_tick(void)                /* the keys down and let go, into the trace */
{
    uint32_t keys = ui.lead ? ui.keys : 0u, ch = keys ^ trace_keys, now = plat_ms();
    int k, e;
    for (k = 0; k < NKEYS; k++) {
        if (!(ch >> k & 1u))
            continue;
        if (keys >> k & 1u) {                    /* struck */
            int pt = k;                          /* (every key its own note) */
            trace[trace_head].pitch = (uint8_t)(pt < 0 ? 0 : pt > 26 ? 26 : pt);
            trace[trace_head].on = (uint8_t)(k + 1);
            trace[trace_head].ans = 0;
            trace[trace_head].t0 = now;
            trace[trace_head].t1 = now;
            trace_head = (trace_head + 1) % TRACE_N;
        } else {                                 /* let go */
            for (e = 0; e < TRACE_N; e++)
                if (trace[e].on == k + 1 && !trace[e].ans) {
                    trace[e].on = 0;
                    trace[e].t1 = now;
                }
        }
    }
    trace_keys = keys;
    while (trace_ans_r != en_ans_w) {            /* the answer's notes */
        uint8_t w = en_ans_ring[trace_ans_r & 15u], key = w & 0x7Fu;
        int pt = (int)key - 53;
        trace_ans_r++;
        while (pt > 26)
            pt -= 12;
        while (pt < 0)
            pt += 12;
        if (!(w & 0x80u)) {
            trace[trace_head].pitch = (uint8_t)pt;
            trace[trace_head].on = key;
            trace[trace_head].ans = 1;
            trace[trace_head].t0 = trace[trace_head].t1 = now;
            trace_head = (trace_head + 1) % TRACE_N;
        } else {
            for (e = 0; e < TRACE_N; e++)
                if (trace[e].ans && trace[e].on == key) {
                    trace[e].on = 0;
                    trace[e].t1 = now;
                }
        }
    }
}
static void draw_lead(void)
{
    char t[24], nm[16];
    int r = proj.par[P_ROOT], p, e, k;
    uint32_t ap = lead_pool(), now = plat_ms(), ct = 1u << (en_chord_root % 12u);
    const int32_t top = 10, bot = 132, x0 = 8, x1 = 232;
    for (k = 0; k < EN_NPAD; k++)                /* the chord's notes */
        ct |= 1u << (en_chord[k] % 12);
    for (p = 0; p <= 26; p++) {                  /* the scale's lines, the chord's notes a little warmer */
        int pc = (53 + p) % 12;
        int32_t y = bot - p * (bot - top) / 26;
        if (!(ap >> pc & 1u))
            continue;
        cv_rect(x0, y, x1 - x0, 1, pc == r ? mix(K_BG, K_PAD, 9) : ct >> pc & 1u ? mix(K_BG, K_ACC, 8) : K_PANEL);
        if (pc == r)
            cv_text(x0 + 2, y - 13, &FONT_XS, EN_NOTE_NAME[r], K_PAD);
    }
    for (e = 0; e < TRACE_N; e++) {              /* the notes */
        uint32_t end = trace[e].on ? now : trace[e].t1, a0, a1;
        int32_t y, xa, xb;
        float age;
        if (!trace[e].t0 || now - end > TRACE_MS)
            continue;
        a0 = now - trace[e].t0;
        a1 = now - end;
        xa = x1 - (int32_t)((uint64_t)(a0 > TRACE_MS ? TRACE_MS : a0) * (uint32_t)(x1 - x0) / TRACE_MS);
        xb = x1 - (int32_t)((uint64_t)a1 * (uint32_t)(x1 - x0) / TRACE_MS);
        if (xb - xa < 6)
            xb = xa + 6;
        y = bot - trace[e].pitch * (bot - top) / 26;
        age = (float)a1 / (float)TRACE_MS;
        cv_round(xa, y - 3, xb - xa, 7, 3, mix(K_BG, mix(trace[e].ans ? K_BELL : K_ACC, trace[e].ans ? K_FROST : K_PAD,
                                                         (uint32_t)(fm_minf(age * 2.0f, 1.0f) * 16.0f)),
                                              (uint32_t)(16.0f - 11.0f * age)));
        if (trace[e].on)
            cv_disc(x1 - 2, y, 6, trace[e].ans ? K_BELL : K_ACC);
    }
    caps(t, EN_LEAD_NAME[proj.par[P_LSOUND]], sizeof t);
    cv_text(x1 - text_w(&FONT_XS, t), 0, &FONT_XS, t, K_PAD);
    {                                            /* the chord now, top left */
        const char *c = chord_now(nm);
        int32_t w = text_w(&FONT_B, c);
        cv_round(x0 - 4, 0, w + 8, 17, 3, K_BG);
        cv_text(x0, 0, &FONT_B, c, K_ACC);
        if (proj.answer)                         /* (0.6: the answer on, in its colour) */
            cv_text(x0 + w + 8, 3, &FONT_XS, proj.answer > 50 ? "improvising" : "answer on", K_BELL);
    }
}

/* Setup: the rings dimmed behind; the sleep timer, when it runs, as a ring of frost draining around the minutes left;
 * else the key and the tempo in the middle */
static void draw_inst_strips(int focus);
static void draw_setup(void)
{
    char t[24];
    int n = 0;
    const char *s;
    draw_inst_strips(-2);                        /* (0.6.6: the strips, all dimmed, behind) */
    cv_round(CX - 48, CY - 38, 96, 76, 14, K_BG);   /* (a clearing in the middle) */
    cv_round(CX - 44, CY - 34, 88, 68, 12, K_PANEL);   /* 0.7: the little StoryBox, its screen showing the key */
    cv_round(CX - 38, CY - 28, 76, 46, 8, K_BG);
    {
        int k, lit = en_playing ? (int)(plat_ms() / (60000u / (uint32_t)(proj.par[P_TEMPO] > 20 ? proj.par[P_TEMPO] : 20)) % 6u) : -1;
        for (k = 0; k < 6; k++)
            cv_rect(CX - 37 + k * 13, CY + 23, 10, 6, k == lit ? K_PAD : K_LINE);
    }
    if (ui.timer) {
        uint32_t left = ui.timer_end - plat_ms(), total = (uint32_t)ui.timer * 15u * 60000u;
        seg_ring(66.0f, 6.0f, 30, fm_clampf((float)left / (float)total, 0.0f, 1.0f), K_PANEL, K_FROST);
        itoa_u((left + 59999u) / 60000u, t);
        text_c(CX, CY - 24, &FONT_M, t, K_FROST);
        text_c(CX, CY - 1, &FONT_XS, left < 180000u ? "fading" : "min", K_FROST);
    } else {
        for (s = EN_NOTE_NAME[proj.par[P_ROOT]]; *s;)
            t[n++] = *s++;
        if (mode_name()[1] == 'i')
            t[n++] = 'm';
        t[n] = 0;
        text_c(CX, CY - 26, &FONT_B, t, K_TEXT);
        itoa_u((uint32_t)proj.par[P_TEMPO], t);
        n = 0;
        while (t[n])
            n++;
        t[n++] = ' ';
        t[n++] = 'b';
        t[n++] = 'p';
        t[n++] = 'm';
        t[n] = 0;
        text_c(CX, CY - 6, &FONT_XS, t, K_DIM);
    }
}

/* Bluetooth (0.6): what it is doing, in words; the speakers, known and found, the one picked outlined, the one
 * connected green; how to work it */
/* (0.8) the One-shots page: the story's three, the one playing lit; its knobs set all of them, kept with the story */
/* (0.8.25) the Visualizer, the last page: Tide. Five layers of water under a sky, rolling; the deepest wave lifted by
 * the kick, the top crest by the melody, the middle with the pad. K1 Gravity: which way is down (5 degrees a click,
 * round and round); turned, the water sloshes and settles. K2 Tide: the layers low under a wide sky .. high, flooding
 * the screen. K3 Sky: Dawn, Dusk, Night, Deep sea, Ember. K4 Glow: the crests lit by the music. Drawn pixel by pixel:
 * each one's depth along gravity against the five surfaces (sampled every 8 px along them, a frame's sines) */

static const uint8_t VIZ_SKY[5][7][3] = {     /* each sky: its top and bottom, then the five layers */
    {{26, 24, 48}, {58, 42, 64}, {110, 120, 200}, {200, 140, 190}, {250, 180, 150}, {250, 215, 160}, {140, 200, 190}},
    {{7, 8, 13}, {21, 18, 38}, {70, 60, 150}, {190, 80, 150}, {240, 150, 70}, {244, 205, 70}, {90, 190, 140}},
    {{2, 3, 8}, {7, 10, 24}, {30, 40, 110}, {50, 80, 160}, {60, 130, 190}, {90, 180, 200}, {200, 210, 120}},
    {{2, 11, 16}, {3, 22, 28}, {20, 70, 90}, {30, 110, 120}, {50, 160, 150}, {90, 200, 170}, {180, 230, 190}},
    {{13, 6, 5}, {28, 11, 8}, {110, 30, 40}, {170, 50, 50}, {220, 90, 50}, {245, 150, 60}, {250, 210, 120}},
};
#define VIZ_NS 41                                /* the surfaces' samples, -160 .. 160 */
static void draw_viz(void)
{
    static const float LY[5] = {-0.12f, 0.0f, 0.12f, 0.26f, 0.4f}, LF[5] = {1.3f, 1.0f, 0.8f, 0.6f, 0.45f},
                       LS[5] = {0.15f, 0.22f, 0.3f, 0.4f, 0.5f};
    const uint32_t now = plat_ms();
    float dt = viz.last_ms ? (float)(now - viz.last_ms) * 0.001f : 0.05f, kick = en_drum_glow[0], mel = 0.0f, pad = en_pad_level;
    float surf[5][VIZ_NS], cw[5], cg[5], hw[5], hg[5], tgt, d, turb, lv = (float)viz.level * 0.01f, glow = (float)viz.glow * 0.01f, ca, sa, m[5];
    const uint8_t(*S)[3] = VIZ_SKY[proj.sky < 5 ? proj.sky : 0];
    const float H = 144.0f, cx = 120.0f, cy = 72.0f;
    int i, k, x, y;
    if (dt > 0.12f)
        dt = 0.12f;
    if (ui_pass)                                 /* (0.10.28: the second half: the same moment) */
        dt = 0.0f;
    else
        viz.last_ms = now;
    viz.t += dt;
    for (i = 0; i < EN_NLOOP; i++)
        mel = fm_maxf(mel, en_loop_glow[i]);
    viz.mel = fm_maxf(mel, viz.mel * fm_expf(-dt * 2.5f));
    tgt = (float)viz.grav * (FM_TWO_PI / 72.0f);   /* gravity, sloshing toward it */
    d = tgt - viz.ang;
    while (d > FM_PI)
        d -= FM_TWO_PI;
    while (d < -FM_PI)
        d += FM_TWO_PI;
    viz.angv += (d * 9.0f - viz.angv * 4.2f) * dt;
    viz.ang += viz.angv * dt;
    viz.sloshv += (-viz.angv * 0.9f - viz.slosh * 14.0f - viz.sloshv * 2.2f) * dt;
    viz.slosh += viz.sloshv * dt;
    turb = fm_minf(1.5f, fm_fabsf(viz.angv) * 0.8f + fm_fabsf(viz.slosh) * 2.0f);
    for (i = 0; i < 5; i++) {                    /* the surfaces, in depth along gravity from the middle (down +) */
        const float lift = i == 4 ? kick * 7.0f : i == 0 ? viz.mel * 9.0f : 2.0f + pad * 3.0f,
                    amp = (8.0f + (float)i * 4.0f) * 0.55f * (1.0f + turb),
                    base = (0.55f - lv * 0.75f) * H + (LY[i] + 0.12f) * H * (0.55f + 0.9f * lv) - cy;
        m[i] = i == 4 ? kick : i == 0 ? viz.mel : 0.35f + 0.3f * kick;
        for (k = 0; k < VIZ_NS; k++) {
            const float u = (float)(k * 8 - 160), un = (u + 160.0f) * (1.0f / 320.0f);
            surf[i][k] = base - lift + viz.slosh * u * (0.5f + (float)i * 0.15f) +
                         fm_sinf(un * FM_TWO_PI * LF[i] * 1.5f + viz.t * LS[i] * FM_TWO_PI) * amp * 0.6f +
                         fm_sinf(un * FM_TWO_PI * LF[i] * 3.4f - viz.t * LS[i] * 4.0f * (1.0f + turb)) * amp * 0.4f * (0.5f + turb);
        }
    }
    ca = fm_cosf(viz.ang);
    sa = fm_sinf(viz.ang);
    for (i = 0; i < 5; i++) {                    /* (0.8.26) Glow, more dramatic: each crest a lit band (wider, brighter with
                                                  * the music, tinted by its water) and a halo rising above it */
        const float e = 0.3f + 0.7f * m[i];
        cw[i] = 1.5f + 8.0f * glow * e;
        cg[i] = glow * (0.4f + 0.6f * m[i]) * 400.0f;
        hw[i] = 3.0f + 26.0f * glow * e;
        hg[i] = glow * (0.25f + 0.75f * m[i]) * 230.0f;
    }
    for (y = 0; y < 144; y++) {
        const float dy = (float)y - cy;
        if (y + cv_oy < cv_y0 || y + cv_oy >= cv_y1)   /* (the other half's rows) */
            continue;
        float u = -cx * ca + dy * sa, v = cx * sa + dy * ca;   /* along the surface, down through it */
        for (x = 0; x < 240; x++, u += ca, v -= sa) {
            float fk = (u + 160.0f) * (1.0f / 8.0f), fr, below = 1e9f;
            int r, g, b, li = -1, j;
            if (fk < 0.0f)
                fk = 0.0f;
            if (fk > (float)(VIZ_NS - 1) - 0.01f)
                fk = (float)(VIZ_NS - 1) - 0.01f;
            k = (int)fk;
            fr = fk - (float)k;
            for (i = 4; i >= 0; i--) {
                const float s = surf[i][k] + (surf[i][k + 1] - surf[i][k]) * fr;
                if (v > s) {
                    const float dep = v - s, sh = 1.0f - fm_minf(0.7f, dep * (1.0f / 110.0f));
                    const uint8_t *c = S[2 + i];
                    r = (int)((float)c[0] * sh);
                    g = (int)((float)c[1] * sh);
                    b = (int)((float)c[2] * sh);
                    if (glow > 0.03f && dep < cw[i]) {   /* the crest, lit */
                        float f = 1.0f - dep / cw[i], w;
                        f *= f;
                        w = cg[i] * f * (1.0f / 255.0f);
                        r += (int)(w * (140.0f + (float)c[0] * 0.45f));
                        g += (int)(w * (140.0f + (float)c[1] * 0.45f));
                        b += (int)(w * (140.0f + (float)c[2] * 0.45f));
                    }
                    li = i;
                    break;
                }
                below = s;                       /* the next surface down from here */
            }
            if (li < 0) {                        /* the sky: top to bottom along gravity */
                const float q = fm_clampf((v + 120.0f) * (1.0f / 240.0f), 0.0f, 1.0f);
                r = (int)((float)S[0][0] + (float)(S[1][0] - S[0][0]) * q);
                g = (int)((float)S[0][1] + (float)(S[1][1] - S[0][1]) * q);
                b = (int)((float)S[0][2] + (float)(S[1][2] - S[0][2]) * q);
            }
            j = li + 1;                          /* the halo of the crest below, rising into this water or the sky */
            if (glow > 0.03f && j <= 4 && below - v < hw[j]) {
                const uint8_t *c = S[2 + j];
                float f = 1.0f - (below - v) / hw[j], w;
                f *= f;
                w = hg[j] * f * (1.0f / 255.0f);
                r += (int)(w * (float)c[0]);
                g += (int)(w * (float)c[1]);
                b += (int)(w * (float)c[2]);
            }
            r = r > 255 ? 255 : r;
            g = g > 255 ? 255 : g;
            b = b > 255 ? 255 : b;
            cv_pset(x, y, RGB(r, g, b));
        }
    }
}

/* (0.9) the Controller mode: the channel and octave; where it goes (USB, Bluetooth MIDI); PRESETS and ALGORITHM's
 * values (K1..K4 are above, as knobs); the keys, the ones down lit; the last message sent */
static void draw_ctrl(void)
{
    char t[32];
    int i, j;
    int32_t x;
    const int ble = plat_ble_state(), bc = plat_ble_connected(), bl = plat_ble_linked(),
              usb = plat_midi_out_room(TO_USB) > 0;
    t[0] = 'C', t[1] = 'H', t[2] = ' ';
    itoa_u(ctl_ch() + 1u, t + 3);
    x = cv_text(8, 0, &FONT_B, t, K_ACC);
    cv_text(x + 10, 5, &FONT_XS, "MIDI CHANNEL (SELECT)", K_DIM);
    t[0] = 'O', t[1] = 'C', t[2] = 'T', t[3] = ' ', t[4] = ui.ctl_oct < 0 ? '-' : '+';
    t[5] = (char)('0' + (ui.ctl_oct < 0 ? -ui.ctl_oct : ui.ctl_oct));
    t[6] = 0;
    cv_text(232 - text_w(&FONT_XS, t), 5, &FONT_XS, t, K_TEXT);
    {                                            /* where it goes: lit when someone listens */
        const char *bt = ble != BLE_READY ? "BT MIDI OFF" : bc ? "BT MIDI ON" : bl ? "BT LINKED" : "BT MIDI";
        uint16_t uc = usb ? K_PAD : K_LINE, bcol = bc ? K_PAD : bl ? K_ACC : K_LINE;
        int32_t w = text_w(&FONT_XS, "USB") + 12;
        cv_round(8, 24, w, 15, 4, uc);
        cv_round(9, 25, w - 2, 13, 3, K_BG);
        cv_text(14, 25, &FONT_XS, "USB", uc);
        x = 8 + w + 6;
        w = text_w(&FONT_XS, bt) + 12;
        cv_round(x, 24, w, 15, 4, bcol);
        cv_round(x + 1, 25, w - 2, 13, 3, K_BG);
        cv_text(x + 6, 25, &FONT_XS, bt, bcol);
    }
    for (j = 0; j < 2; j++) {                    /* PRESETS (CC 24), ALGORITHM (CC 25) */
        const int32_t y = 46 + j * 14, bx = 92, bw = 140;
        const int v = ui.cc[4 + j];
        cv_text(8, y - 3, &FONT_XS, j ? "ALGO  CC 25" : "PRESET CC 24", K_DIM);
        cv_rect(bx, y + 2, bw, 5, K_PANEL);
        cv_rect(bx, y + 2, bw * v / 127, 5, K_BELL);
    }
    for (i = 0; i < NKEYS; i++) {                /* the keys, F3 .. G5: the black ones shorter, the ones down lit */
        const int pc = (5 + i) % 12, blk = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10, on = ui.keys >> i & 1u;
        const int32_t kx = 12 + i * 8, ky = 78, kh = blk ? 22 : 34;
        cv_round(kx, ky, 7, kh, 2, on ? K_ACC : blk ? K_LINE : mix(K_PANEL, K_TEXT, 5));
        if (pc == 0)                             /* the Cs, named */
            cv_text(kx - 1, ky + 36, &FONT_XS, "C", K_DIM);
    }
    if (ui.ctl_last[0]) {                        /* the last message */
        const uint32_t st = ui.ctl_last[0] & 0xF0u, d1 = ui.ctl_last[1], d2 = ui.ctl_last[2];
        char n[8];
        int k = 0;
        const char *a = st == 0x90u ? "NOTE " : st == 0x80u ? "NOTE OFF " : "CC ";
        while (*a)
            t[k++] = *a++;
        if (st == 0xB0u) {
            itoa_u(d1, t + k);
            while (t[k])
                k++;
            t[k++] = ' ';
            t[k++] = '=';
            t[k++] = ' ';
            itoa_u(d2, t + k);
        } else {
            a = EN_NOTE_NAME[d1 % 12u];
            while (*a)
                t[k++] = *a++;
            itoa_u(d1 / 12u - 1u, n);
            for (a = n; *a; )
                t[k++] = *a++;
            t[k] = 0;
        }
        cv_text(8, 130, &FONT_XS, "SENT", K_LINE);
        cv_text(44, 130, &FONT_XS, t, K_TEXT);
    }
}

/* (0.10) Groove's lanes: each its whole loop across, the line where it is; the notes (the Drums': hats up top, the
 * snare and the toms in the middle, the kick below); red while it records, grey while out, yellow while out or in
 * waits for the bar. With the Drums picked (HOME: the lanes) their keys below, the ones down lit */
static void g_lane_row(int l, int32_t y, int32_t h)
{
    const int sel = l == ui.glane, st = en_g_state[l], out = en_g_mute[l], pend = en_g_pend[l],
              rec = st == EN_GS_REC || st == EN_GS_DUB || (st == EN_GS_ARM && (plat_ms() / 300u & 1u));   /* (armed: blinking) */
    const uint16_t col = g_col(l), dim = out ? K_LINE : col;
    const int32_t x0 = 54, w = 148, by = y + 4, bh = h - 8;
    int len = st == EN_GS_REC ? (en_g_pos[l] / EN_GPPQ + 1 > 4 ? en_g_pos[l] / EN_GPPQ + 1 : 4) * EN_GPPQ : en_g_len[l];
    int beats = len / EN_GPPQ, b, n, i;
    const en_gev_t *ev = en_gevents(l, &n);
    char t[8];
    if (sel)
        cv_round(0, y, 240, h, 5, K_PANEL);
    if (rec || pend)
        cv_round(0, y, 240, h, 5, rec ? K_ALERT : K_ACC), cv_round(1, y + 1, 238, h - 2, 4, sel ? K_PANEL : K_BG);
    cv_text(5, y + 2, &FONT_XS, G_LANE[l], dim);
    cv_text(5, y + h - 14, &FONT_XS, st == EN_GS_ARM ? "ARMED" : st == EN_GS_REC ? "REC" : st == EN_GS_DUB ? "DUB" :
                                     pend ? (out ? "IN" : "OUT") : out ? "OUT" : "", rec ? K_ALERT : pend ? K_ACC : K_DIM);
    cv_rect(x0, by, w, bh, K_BG);
    if (len <= 0 || st == EN_GS_EMPTY || st == EN_GS_ARM) {
        const uint32_t since = plat_ms() - ui.gplay_t[l];   /* (held: lit; let go: fading over half a second) */
        const float gw = ui.gplay_t[l] == 0 ? 0.0f : l == ui.glane && ui.keys && !ui.gsmode ? 1.0f :
                         since < 500u ? 1.0f - (float)since / 500.0f : 0.0f;
        cv_rect(x0, by + bh / 2, w, 1, st == EN_GS_ARM ? K_ALERT : K_LINE);
        if (gw > 0.05f)                          /* (0.10.23) played, not recorded: it glows (the Lead, played live) */
            cv_round(x0, by + bh / 2 - 3, w, 7, 3, mix(K_BG, col, (uint32_t)(gw * 16.0f)));
        cv_text(206, y + h / 2 - 6, &FONT_XS, "-", K_DIM);
        return;
    }
    if (st == EN_GS_REC)                         /* what's recorded so far */
        cv_rect(x0, by, (int32_t)en_g_pos[l] * w / len, bh, mix(K_BG, K_ALERT, 4));
    for (b = 1; b < beats; b++)
        cv_rect(x0 + b * w / beats, by, 1, bh, b % 4 == 0 ? K_LINE : mix(K_BG, K_LINE, 7));
    {
        const int base = en_g_base[l] && st != EN_GS_REC ? en_g_base[l] : len, reps = len / (base > 0 ? base : len);
        int r, lo = 127, hi = 0;
        for (i = 0; i < n; i++)                  /* (0.10.3) the notes' span, for their heights */
            if (ev[i].hid != 1) {
                lo = ev[i].note < lo ? ev[i].note : lo;
                hi = ev[i].note > hi ? ev[i].note : hi;
            }
        if (hi - lo < 12)
            lo = (lo + hi) / 2 - 6, hi = lo + 12;
        for (r = 0; r < (reps > 0 ? reps : 1); r++)
            for (i = 0; i < n; i++) {
                int32_t x, yy;
                const int id = ev[i].note;
                if (ev[i].hid == 1 || (int)ev[i].t + r * base >= len)
                    continue;
                x = x0 + ((int32_t)ev[i].t + r * base) * w / len;
                yy = l == EN_GL_DRUMS ? (id >= 2 && id <= 5 ? by + 2 : id == 0 ? by + bh - 5 : by + bh / 2 - 2)
                                      : by + bh - 4 - (id - lo) * (bh - 6) / (hi - lo > 0 ? hi - lo : 1);
                {
                    const int du = ev[i].dur && ev[i].dur != 0xFFFFu ? ev[i].dur : 0;
                    int32_t wd = l == EN_GL_DRUMS || l == EN_GL_KEYS ? 3 : du * w / (len > 0 ? len : 1);
                    if (wd < 3)
                        wd = 3;
                    if (x + wd > x0 + w)
                        wd = x0 + w - x;
                    cv_rect(x, yy - 1, wd, l == EN_GL_CHORDS ? 5 : 3, out ? K_LINE : r ? mix(col, K_BG, 7) : col);
                }
            }
    }
    cv_rect(x0 + (int32_t)en_g_pos[l] * w / len, by - 2, 2, bh + 4, rec ? K_ALERT : out ? K_LINE : K_TEXT);
    itoa_u((uint32_t)(st == EN_GS_REC ? en_g_pos[l] / EN_GPPQ : beats), t);
    cv_text(206, y + 2, &FONT_XS, t, rec ? K_ALERT : K_TEXT);
    cv_text(206, y + h - 14, &FONT_XS, st == EN_GS_REC ? (en_g_free ? "free" : "so far") : "beats", K_DIM);
}
static void draw_slots(void)                     /* (0.10.12) SAVE or HOME held: the eight slots on their keys */
{
    static const char *const KEY[8] = {"F3", "G3", "A3", "B3", "C4", "D4", "E4", "F4"};
    static const char *const NUM[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
    int i;
    text_c(120, 4, &FONT_B, ui.gsmode == 1 ? "Save to a key" : "Load from a key", ui.gsmode == 1 ? K_ALERT : K_ACC);
    for (i = 0; i < 8; i++) {
        const int32_t x = 8 + (i % 4) * 57, y = 32 + (i / 4) * 52;
        const int saved = ui.gsaved >> i & 1u, here = ui.gslot == i + 1, ask = ui.gconfirm == i + 1;
        cv_round(x, y, 53, 46, 5, ask ? K_ALERT : here ? K_ACC : saved ? K_PANEL : mix(K_BG, K_PANEL, 8));
        cv_round(x + 2, y + 2, 49, 42, 4, saved ? K_PANEL : K_BG);
        text_c(x + 26, y + 4, &FONT_B, NUM[i], saved ? K_TEXT : K_DIM);
        text_c(x + 26, y + 28, &FONT_XS, here ? "this one" : saved ? KEY[i] : "empty", here ? K_ACC : K_DIM);
    }
}
static void draw_groove(void)
{
    int l;
    if (ui.gsmode) {
        draw_slots();
        return;
    }
    if (ui.glane == EN_GL_DRUMS && ui.gmap) {
        int i, wi = 0;
        g_lane_row(EN_GL_DRUMS, 2, 34);
        for (i = 0; i < NKEYS; i++) {            /* the whites, then the blacks over them */
            if (key_black(i))
                continue;
            cv_round(8 + wi * 14, 42, 13, 58, 2, ui.keys >> i & 1u ? K_PULSE : mix(K_PANEL, K_TEXT, 9));
            text_c(8 + wi * 14 + 7, wi & 1 ? 112 : 102, &FONT_XS, G_DRUM_AB[(int)G_DRUM[i]], K_DIM);   /* (staggered) */
            wi++;
        }
        for (wi = 0, i = 0; i < NKEYS; i++) {
            if (!key_black(i)) {
                wi++;
                continue;
            }
            cv_round(8 + wi * 14 - 5, 42, 9, 32, 2, ui.keys >> i & 1u ? K_PULSE : K_LINE);
        }
        if (ui.g_last >= 0)
            text_c(120, 125, &FONT_B, G_DRUM_NAME[(int)ui.g_last], K_PULSE);
        else
            text_c(120, 127, &FONT_XS, "black keys: the same, softer", K_DIM);
        return;
    }
    for (l = 0; l < EN_GL; l++)                  /* (0.10.11: five) */
        g_lane_row(l, 2 + l * 28, 27);
}
static void draw_pick(void)                     /* (0.10) the modes; (0.10.26) and Synth */
{
    static const char *const N[4] = {"StoryBox", "Groove", "Controller", "Synth"},
                             *const D[4] = {"the stories, acts and one-shots", "live loops over the beat",
                                            "everything sends MIDI; silent", "play it live: leads, keys, swells"};
    static const char K[4][2] = {"F", "G", "A", "B"};
    int i;
    for (i = 0; i < 4; i++) {
        const int32_t y = 2 + i * 35;
        const int here = i == ui.pick_from;
        const uint16_t c = i == 0 ? K_ACC : i == 1 ? K_PAD : i == 2 ? K_PULSE : K_BELL;
        cv_round(6, y, 228, 33, 6, here ? K_PANEL : mix(K_BG, K_PANEL, 8));
        cv_round(12, y + 5, 23, 23, 5, c);
        text_c(23, y + 6, &FONT_B, K[i], K_BG);
        cv_text(46, y + 1, &FONT_B, N[i], c);
        cv_text(46, y + 18, &FONT_XS, here ? "(here now)" : D[i], K_DIM);
    }
}

static void draw_shots(void)
{
    int k, cur = tr.pending >= 0 ? tr.pending : tr.on ? tr.piece : proj.piece;
    static const char *const KEYN[EN_NSTING] = {"C#5", "D#5", "F#5"};
    cv_text(8, 2, &FONT_B, en_story_name(cur / EN_NACT), K_TEXT);
    for (k = 0; k < EN_NSTING; k++) {
        int32_t y = 26 + k * 26;
        int th = en_theme_busy(), has = en_sting_len(cur, k) != 0, me = has && ui.sting_k == k + 1,
            on = me && (th == 2 || (!th && plat_ms() - ui.sting_t < 2500u)), wt = me && th == 1;
        cv_round(6, y, 228, 22, 5, on || wt ? K_ALERT : K_PANEL);
        cv_round(8, y + 2, 224, 18, 4, on ? K_ALERT : wt ? K_BG : K_PANEL);
        cv_text(14, y + 4, &FONT_XS, KEYN[k], on ? K_BG : K_DIM);
        cv_text(48, y + 3, &FONT_B, has ? en_sting_name(cur, k) : "-", on ? K_BG : wt ? K_ALERT : has ? K_TEXT : K_LINE);
        if (on || wt)                            /* (0.8.1: waiting for the loop's start) */
            cv_text(226 - text_w(&FONT_XS, on ? "playing" : "at the loop"), y + 4, &FONT_XS, on ? "playing" : "at the loop",
                    on ? K_BG : K_ALERT);
    }
    cv_text(8, 112, &FONT_XS, "Tap: from the loop's start", K_LINE);
    cv_text(8, 126, &FONT_XS, "Tap twice: now, where the loop is", K_LINE);
}

static void draw_bt(void)
{
    int st = plat_bta_state(), busy = bt_busy(st), i, first, rows = 5, dots = (int)(plat_ms() / 400u % 4u);
    char t[40];
    const char *w;
    int n = 0;
    if (proj.bt_off)
        w = "Bluetooth is off";
    else if (st == PLAT_BTA_STREAMING)
        w = plat_bta_out_device() ? "Playing on" : "Linked (sound on the FM-1)";
    else if (busy)
        w = "Connecting to";
    else if (st == PLAT_BTA_SCANNING)
        w = "Looking for speakers";
    else
        w = bt.n ? "Pick a speaker" : "No speakers yet";
    while (*w && n < 30)
        t[n++] = *w++;
    if (st == PLAT_BTA_SCANNING && !proj.bt_off)
        for (i = 0; i < dots; i++)
            t[n++] = '.';
    t[n] = 0;
    cv_text(8, 2, &FONT_B, t, proj.bt_off ? K_DIM : busy ? K_PAD : K_TEXT);
    if (busy && !proj.bt_off)
        cv_text(8 + text_w(&FONT_B, t) + 6, 2, &FONT_B, bt.conn, K_ACC);
    first = bt.sel - rows / 2;
    if (first > bt.n - rows)
        first = bt.n - rows;
    if (first < 0)
        first = 0;
    for (i = first; i < bt.n && i < first + rows; i++) {
        int32_t y = 24 + (i - first) * 20;
        int on = busy && bt_eq(bt.name[i], bt.conn), known = bt.src[i] < 10;
        uint16_t c = on ? K_PAD : known ? K_BELL : K_LINE;
        if (i == bt.sel)
            cv_round(6, y, 228, 18, 5, K_ACC);
        cv_round(i == bt.sel ? 8 : 6, y + (i == bt.sel ? 2 : 0), i == bt.sel ? 224 : 228, i == bt.sel ? 14 : 18, 4, K_PANEL);
        cv_disc(18, y + 9, 4, c);
        cv_text(28, y + 2, &FONT_XS, bt.name[i], on ? K_PAD : K_TEXT);
        w = on ? (st == PLAT_BTA_STREAMING ? "playing" : "connecting") : known ? "known" : "new";
        cv_text(228 - text_w(&FONT_XS, w), y + 2, &FONT_XS, w, on ? K_PAD : K_DIM);
    }
    if (!bt.n && !proj.bt_off)
        text_c(120, 56, &FONT_XS, "Put the speaker in pairing mode", K_DIM);
    cv_text(8, 128, &FONT_XS, proj.bt_off ? "Knob 1 turns Bluetooth on" : "Knob 1 picks. SAVE: connect / let go", K_LINE);
}

/* the little StoryBox (0.7: System's, the loading screen's): a box, a face on its screen, blinking now and then, its
 * keys; (cx, y) its top's middle; lit: the key lit, -1 none */
static void draw_guy(int32_t cx, int32_t y, int blink, int lit)
{
    int k;
    cv_round(cx - 34, y, 68, 50, 10, K_PANEL);   /* the box */
    cv_round(cx - 30, y + 4, 60, 30, 7, K_BG);   /* its screen, a face on it */
    if (blink) {
        cv_rect(cx - 14, y + 18, 8, 2, K_ACC);
        cv_rect(cx + 6, y + 18, 8, 2, K_ACC);
    } else {
        cv_disc(cx - 10, y + 17, 3, K_ACC);
        cv_disc(cx + 10, y + 17, 3, K_ACC);
    }
    cv_rect(cx - 5, y + 26, 10, 2, K_ALERT);     /* a smile */
    cv_rect(cx - 7, y + 24, 2, 2, K_ALERT);
    cv_rect(cx + 5, y + 24, 2, 2, K_ALERT);
    for (k = 0; k < 6; k++)                      /* its keys */
        cv_rect(cx - 26 + k * 9, y + 39, 7, 6, k == lit ? K_PAD : K_LINE);
}

/* System: a little StoryBox, blinking now and then, in front of the dimmed rings; under it, in words, how it is */
static void draw_nature(void)                   /* (0.10.23) Nature: Surf; (0.10.31) Rain, Night, Thunder */
{
    static const char *const N[4] = {"Surf", "Rain", "Night", "Thunder"};
    int i, k;
    for (i = 0; i < 4; i++) {
        const int32_t x = 4 + i * 59, cx = x + 26;
        const int on = 1, v = i ? proj.nature[i - 1] : proj.par[P_SURF];   /* (0.10.31: all four) */
        const uint16_t c = on ? (v ? K_BELL : mix(K_BG, K_BELL, 7)) : K_LINE;
        cv_round(x, 4, 53, 126, 8, K_PANEL);
        if (i == 0)                              /* waves */
            for (k = 0; k < 3; k++) {
                int32_t j;
                for (j = 0; j < 40; j += 2)
                    cv_rect(x + 6 + j, 30 + k * 9 + (int32_t)(3.0f * fm_sinf((float)(j + k * 7) * 0.3f)), 2, 2, c);
            }
        else if (i == 1)                         /* drops */
            for (k = 0; k < 9; k++)
                cv_rect(x + 8 + (k * 17) % 38, 24 + (k * 11) % 30, 1, 6, c);
        else if (i == 2)                         /* a moon, and stars */
            cv_disc(cx + 6, 36, 9, c), cv_disc(cx + 10, 33, 8, K_PANEL), cv_disc(x + 10, 26, 1, c), cv_disc(x + 16, 46, 1, c);
        else                                     /* a bolt */
            for (k = 0; k < 14; k++)
                cv_rect(cx - 2 + (k < 7 ? -k / 2 : (k - 7) / 2 - 3), 24 + k * 2, 4, 2, c);
        text_c(cx, 72, &FONT_XS, N[i], on ? K_TEXT : K_LINE);
        if (on) {
            char t[8];
            itoa_u((uint32_t)v, t);
            text_c(cx, 88, &FONT_XS, t, v ? K_BELL : K_DIM);
        } else
            text_c(cx, 88, &FONT_XS, "soon", K_LINE);
    }
}
static void draw_system(void)
{
    char t[16];
    int b = batt(), blink = (plat_ms() % 4200u) < 160u;
    draw_inst_strips(-2);                        /* (0.6.6: the strips, all dimmed, behind) */
    cv_round(CX - 40, 12, 80, 84, 10, K_BG);
    draw_guy(CX, 16, blink, (int)(plat_ms() / 700u % 6u));
    text_c(CX, 70, &FONT_B, "StoryBox", K_TEXT);
    text_c(CX, 86, &FONT_XS, plat_cpu2_on() ? "version " EN_VERSION ", 2 cores" : "version " EN_VERSION, K_ACC);   /* (0.10.21) */
    {   /* how it is: four pills */
        static const char *const L[4] = {"Power", "Lights", "MIDI", "Load"};
        int k;
        for (k = 0; k < 4; k++) {
            int32_t x = 12 + (k % 2) * 112, yy = 104 + (k / 2) * 19;
            uint16_t c = k == 0 ? (b == 0 ? K_ALERT : K_PAD) : k == 1 ? (proj.leds ? K_ACC : K_LINE) :
                         k == 2 ? (proj.par[P_MIDI] ? K_BELL : K_LINE) : K_PULSE;
            cv_round(x, yy, 104, 16, 8, K_PANEL);
            cv_disc(x + 9, yy + 8, 3, c);
            cv_text(x + 17, yy + 1, &FONT_XS, L[k], K_DIM);
            if (k == 0)
            {
                const char *w = b == 4 ? "USB" : b == 3 ? "Full" : b == 2 ? "2/3" : b == 1 ? "1/3" : b == 0 ? "Low" : "-";
                int q = 0;
                while ((t[q] = w[q]) != 0)
                    q++;
            }
            else
                knob_text(k == 1 ? K_LEDS : k == 2 ? P_MIDI : K_CPU, t);
            cv_text(x + 98 - text_w(&FONT_XS, t), yy + 1, &FONT_XS, t, K_TEXT);
        }
    }
}

/* a picture of what an effect does, in the box (x, y, w, h): Reverse a sound swelling backwards; Stutter one moment
 * again and again; Filter a low-pass curve (its corner at Cutoff, a bump of Resonance); Phaser a wave, its notches
 * sweeping */
static void fx_picture(int i, int32_t x0, int32_t y0, int32_t w, int32_t h, uint16_t c)
{
    int k;
    int32_t my = y0 + h / 2;
    switch (i) {
    case 0: {                                    /* (0.10.14) Filter: a low-pass curve, flat, a bump, falling away */
        int32_t py = my;
        for (k = 0; k <= w; k += 2) {
            const float t = (float)k / (float)w, d = t - 0.55f;
            float v = t < 0.55f ? 0.0f : -d * 2.2f;
            int32_t y;
            v += 0.35f * fm_expf(-d * d * 200.0f);
            y = my - h / 6 - (int32_t)((float)h * 0.45f * v);
            y = y > y0 + h - 2 ? y0 + h - 2 : y;
            if (k)
                cv_line(x0 + k - 2, py, x0 + k, y, c);
            py = y;
        }
        break;
    }
    case 2:                                      /* (0.8.14) Throw: a wave dissolving into echoes; Cloud: grains, overlapping */
        if (!proj.par[P_FLTYPE]) {
            int32_t py = my;
            for (k = 0; k <= w; k += 2) {
                float a = 1.0f - (float)k / (float)w;
                int32_t y = my - (int32_t)((float)h * 0.4f * a * fm_sinf((float)k * 0.25f));
                if (k && k < w / 2)
                    cv_line(x0 + k - 2, py, x0 + k, y, c);
                else if (k >= w / 2 && (k / 2) % (2 + k * 4 / w) == 0)
                    cv_rect(x0 + k, y, 2, 2, c);
                py = y;
            }
        } else {
            for (k = 0; k < 7; k++) {
                int32_t cx = x0 + 8 + k * (w - 16) / 6, bh = h / 3 + (k * 37 % 5) * h / 12, j;
                for (j = -9; j <= 9; j += 3) {
                    int32_t hh = bh * (81 - j * j) / 81;
                    cv_rect(cx + j, my - hh / 2, 2, hh > 1 ? hh : 1, c);
                }
            }
        }
        break;
    case 1:                                      /* (0.10.14) Shuffle */
    default: {                                   /* Glitch / Shuffle: slices out of order, some backwards, some high */
        static const int8_t SL[6] = {2, -4, 1, 5, -2, 3};   /* (which slice; negative: backwards) */
        int32_t sw = w / 6;
        for (k = 0; k < 6; k++) {
            int st = sw >= 18 ? 4 : 2, q = SL[k] < 0 ? -SL[k] : SL[k], j, nb = sw / st - 1;
            for (j = 0; j < nb; j++) {
                int jj = SL[k] < 0 ? nb - 1 - j : j;   /* each slice a swell: rising, or falling (backwards) */
                int32_t bh = 3 + (jj * (h - 6) / nb) * (2 + q % 3) / 4;
                cv_rect(x0 + k * sw + j * st, my - bh / 2, st / 2, bh, c);
            }
        }
        break;
    }
    }
}

/* FX, the effects: the four punch-ins as their buttons sit on the FM-1 (ENV LFO above ARP SEQ), each its picture, its
 * name, its button and state (held or latched: fuchsia) */
static void draw_fx_list(void)
{
    int i;
    for (i = 0; i < EN_NFX; i++) {
        int on = ((ui.fx_held | ui.fx_latch) >> i) & 1u, lat = ui.fx_latch >> i & 1u;
        int32_t x = 6 + (i % 2) * 116, y = 4 + (i / 2) * 70;
        const char *st = lat ? "LATCHED" : on ? "ON" : "hold";
        cv_round(x, y, 112, 66, 8, on ? mix(K_BG, K_ALERT, 5) : K_PANEL);
        if (on)
            cv_round(x, y, 112, 2, 1, K_ALERT);
        fx_picture(i, x + 10, y + 6, 92, 26, on ? K_ALERT : mix(K_PANEL, K_ALERT, 9));   /* (0.8.10: pink, softer at rest) */
        cv_text(x + 8, y + 34, &FONT_B, fx_name(i), on ? K_ALERT : K_TEXT);
        cv_text(x + 8, y + 50, &FONT_XS, BTN_LABEL[FX_BTN[i]], K_ACC);
        cv_text(x + 104 - text_w(&FONT_XS, st), y + 50, &FONT_XS, st, on ? K_ALERT : K_DIM);
    }
}

static void draw_fx_page(void)                   /* one effect: its picture, large; its name, its state */
{
    int i = ui.view - V_REV, on = ((ui.fx_held | ui.fx_latch) >> i) & 1u, lat = ui.fx_latch >> i & 1u;
    char t[24] = "hold ";
    fx_picture(i, 30, 14, 180, 64, on ? K_ALERT : mix(K_BG, K_ALERT, 9));
    text_c(120, 90, &FONT_B, fx_name(i), on ? K_ALERT : K_TEXT);
    caps(t + 5, BTN_LABEL[FX_BTN[i]], sizeof t - 5);
    text_c(120, 110, &FONT_XS, lat ? "LATCHED" : on ? "ON" : t, lat || on ? K_ALERT : K_DIM);
    if (lat)
        text_c(120, 126, &FONT_XS, "double-tap its button: off", K_DIM);
}

static void vmeter(int32_t x, int32_t top, int32_t w, int32_t bot, int nseg, float v, uint16_t c, int cur)   /* the Mixer's
                                                                                                   * segmented meter */
{
    int s, lit = (int)(fm_clampf(v, 0.0f, 1.0f) * (float)nseg + 0.5f);
    int32_t h = bot - top;
    for (s = 0; s < nseg; s++) {
        int32_t y = bot - (s + 1) * h / nseg;
        cv_rect(x, y + 1, w, h / nseg - 2, s < lit ? (cur ? K_ACC : mix(K_BG, c, (uint32_t)(6 + s * 10 / (nseg - 1)))) : K_PANEL);
    }
}
static float part_level(int f, int i)            /* an instrument's part i, how loud now (0..1) */
{
    if (!en_playing)
        return 0.0f;
    if (f == 0)
        return en_pad_amp[i] * (float)proj.par[P_PAD] * 0.02f;
    if (f == 1)
        return en_loop_glow[i] * (float)proj.par[P_BELLS] * 0.012f;
    if (f == 2)
        return en_bass_level * (float)proj.par[P_BASS] * 0.012f;
    return en_drum_glow[i] * (float)proj.par[P_PULSE] * 0.012f;
}
static const char *part_label(int f, int i, char *t)
{
    static const char *const DN[3] = {"K", "H", "O"};
    if (f == 0)
        return EN_NOTE_NAME[en_pad_note[i] % 12];
    if (f == 1) {
        itoa_u((uint32_t)en_loop_len[i], t);
        return t;
    }
    if (f == 2)
        return EN_NOTE_NAME[en_chord_root % 12];
    return DN[i];
}
/* 0.7, the instruments as strips (Zach's pick, "E"): each instrument a strip of its parts, as the Mixer's meters,
 * always in the Mixer's order: Pad's four voices (their notes), Melody's four loops (their lengths), Bass (its note),
 * Drums' kick, hat and open hat. On an instrument's page its own strip bright on a panel, the others dimmed; on the
 * Mixer every strip bright, each with its fader (the level) and its black key, or MUTE / SOLO */
static void draw_inst_strips(int focus)
{
    static const char *const TN[4] = {"Pad", "Melody", "Bass", "Drums"};
    static const char *const TK[4] = {"F#", "G#", "A#", "C#"};
    const uint16_t TC[4] = {K_PAD, K_BELL, K_BASS, K_PULSE};
    static const uint8_t TP[4] = {P_PAD, P_BELLS, P_BASS, P_PULSE};
    static const int NP[4] = {EN_NPAD, EN_NLOOP, 1, EN_NDRUM};
    char t[8];
    int f, i, mixer = focus == -1, behind = focus == -2;   /* behind: Setup's, System's, Bluetooth's, all dimmed */
    for (f = 0; f < 4; f++) {
        int me = mixer || f == focus, solo = ui.solos >> f & 1u, heard = ui.solos ? solo : !(ui.mutes >> f & 1u);
        int32_t x = 4 + f * 58, w = 56, x1 = x + (mixer ? 14 : 3), pw = (x + w - 3 - x1) / NP[f], top = 20, bot = 112;
        uint16_t c = heard ? TC[f] : K_LINE;
        if (!mixer && me)
            cv_round(x, 0, w, 132, 6, K_PANEL);
        if (!behind)
            text_c(x + w / 2, 2, &FONT_XS, TN[f], me ? c : mix(K_BG, c, 8));
        if (mixer) {                             /* the fader: its level */
            int32_t fy = bot - proj.par[TP[f]] * (bot - top) / 100;
            cv_rect(x + 6, top, 2, bot - top, K_LINE);
            cv_round(x + 1, fy - 3, 12, 7, 2, heard ? K_TEXT : K_LINE);
            cv_rect(x + 3, fy, 8, 1, c);
        }
        for (i = 0; i < NP[f]; i++) {
            int32_t px = x1 + i * pw;
            float v = heard ? part_level(f, i) : 0.0f;
            if (me)
                vmeter(px + 1, top, pw - 3, bot, 14, v, c, 0);
            else {                               /* (dimmed: the same strips, quieter) */
                int sg, lit = (int)(fm_clampf(v, 0.0f, 1.0f) * 14.0f + 0.5f);
                for (sg = 0; sg < 14; sg++) {
                    int32_t y = bot - (sg + 1) * (bot - top) / 14;
                    cv_rect(px + 1, y + 1, pw - 3, (bot - top) / 14 - 2, sg < lit ? mix(K_BG, c, 6) : mix(K_BG, K_PANEL, 10));
                }
            }
            if (!mixer && !behind)
                text_c(px + pw / 2 - 1, 116, &FONT_XS, part_label(f, i, t), me ? K_TEXT : K_LINE);
        }
        if (mixer)
            text_c(x + w / 2, 118, &FONT_XS, solo ? "SOLO" : !heard ? "MUTE" : TK[f], solo ? K_ACC : heard ? K_DIM : K_LINE);
    }
}

static uint32_t parts_sig(void)                  /* the strips' levels, coarsely: redrawn when they move */
{
    uint32_t h = 2166136261u;
    int f, i;
    static const int NP[4] = {EN_NPAD, EN_NLOOP, 1, EN_NDRUM};
    for (f = 0; f < 4; f++)
        for (i = 0; i < NP[f]; i++)
            h = hash(h, (uint32_t)(part_level(f, i) * 14.0f + 0.5f) | (uint32_t)f << 8 | (uint32_t)i << 12);
    return hash(h, (uint32_t)en_pad_note[0] | (uint32_t)en_pad_note[1] << 8 | (uint32_t)en_pad_note[2] << 16 |
                       (uint32_t)en_pad_note[3] << 24);
}
static uint32_t strips_sig(void)                 /* (0.6.6) parts_sig, at most ~12 times a second: redrawn each frame,
                                                  * the strips took the main loop's time */
{
    static uint32_t sig, t;
    uint32_t now = plat_ms(), per = 80u;
    if (now - t >= per) {
        t = now;
        sig = parts_sig();
    }
    return sig;
}
static int ring_focus(void)                      /* an instrument's page: its ring */
{
    return ui.view == V_PAD ? 0 : ui.view == V_BELLS ? 1 : ui.view == V_BASS ? 2 : ui.view == V_PULSE ? 3 : -1;
}
#include "synth_ui.c"                          /* (0.10.26) Synth mode */

static void draw_main(void)
{
    uint32_t h, i;
    if (ui.synth) {
        sy_main();
        return;
    }
    int what = ui.help ? 1 : ui.view == V_STORY ? 2 : ui.view == V_LEAD ? 3 : ui.view == V_CTRL ? 14 : ui.view == V_GROOVE ? 15 : ui.view == V_PICK ? 16 : ui.view == V_SPACE ? 4 : ui.view >= V_REV ? 5 :
               ui.view == V_GARDEN ? 6 : ui.view == V_SETUP ? 7 : ui.view == V_SYSTEM ? 8 : ui.view == V_MIX ? 9 :
               ui.view == V_COLR ? 17 : ui.view == V_BT ? 11 : ui.view == V_SHOTS ? 12 : ui.view == V_VIZ ? 13 : 0;
    lead_trace_tick();
    mix_meter_tick();
    if (ui.frame % 3u)                           /* 20 frames a second is plenty */
        return;
    {   /* (0.6.7) while Bluetooth connects or streams, its work shares the main loop with the screen: the main area
         * then redrawn at most 4 times a second (a new page at once), so the radio is never kept waiting */
        static uint32_t last_t;
        static int last_view = -1;
        uint32_t now = plat_ms();
        if (ui.view == last_view && (bt_connecting() || (bt_busy(plat_bta_state()) && now - last_t < 1000u)))
            return;                              /* (connecting: kept still; playing: once a second, 0.6.11: each
                                                  * long transfer to the screen holds up the radio's work) */
        last_t = now;
        last_view = ui.view;
    }
    h = hash(hash(2166136261u, (uint32_t)what | (uint32_t)ui.view << 4 | (uint32_t)ui.help << 8), proj.piece);
    switch (what) {
    case 1:
        break;
    case 2:
        h = hash(hash(hash(h, (uint32_t)(tr.pending + 1) << 8 | (uint32_t)tr.on << 16 | (uint32_t)tr.piece << 17),
                      ((plat_ms() / 300u) & 1u) | (uint32_t)(tr.t * 60.0f) << 1),
                 (uint32_t)ui.mutes | (uint32_t)ui.solos << 4 | (uint32_t)en_bd << 8 | (uint32_t)ui.bd_asked << 10 |
                     (uint32_t)en_ds << 12 | (uint32_t)ui.ds_asked << 14);
        {                                        /* (0.10.23: a mute key's hold, filling) */
            float f = 0.0f;
            const int l = mute_holding(&f);
            h = hash(h, (uint32_t)(l + 1) | (uint32_t)(f * 20.0f) << 4);
        }
        h = hash(h, (uint32_t)ui.sting_k | (uint32_t)en_theme_busy() << 4 | (uint32_t)(plat_ms() - ui.sting_t < 2500u) << 6 |
                        (uint32_t)proj.piece << 8);   /* (0.8.10: the one-shots on it too) */
        break;
    case 3:
        h = hash(hash(h, (uint32_t)proj.par[P_LSOUND] | (uint32_t)proj.par[P_LOCT] << 8 | (uint32_t)proj.par[P_ROOT] << 16 | lead_pool() << 20),
                 ui.keys | (uint32_t)ui.lead << 31);
        h = hash(h, plat_ms() / 50u);           /* (the trace drifts) */
        break;
    case 9:
        h = hash(h, strips_sig());
        for (i = 0; i < 4; i++)
            h = hash(h, (uint32_t)proj.par[i] << 8);
        h = hash(h, (uint32_t)ui.mutes | (uint32_t)ui.solos << 4);
        break;
    case 10:
        h = hash(h, (uint32_t)proj.par[P_SHIMMER] | (uint32_t)proj.par[P_MECHO] << 8 | (uint32_t)proj.par[P_DRIVE] << 16 |
                        (uint32_t)proj.par[P_CRUSH] << 24);
        break;
    case 4:
    case 5:
        h = hash(hash(h, (uint32_t)ui.fx_held | (uint32_t)ui.fx_latch << 8),
                 (uint32_t)proj.par[P_FLCUT] | (uint32_t)proj.par[P_FLRES] << 8);
        break;
    case 7:
        h = hash(hash(h, (uint32_t)ui.timer | (uint32_t)proj.par[P_ROOT] << 4 | (uint32_t)proj.par[P_TEMPO] << 8 | pool_abs() << 16),
                 (ui.timer ? (ui.timer_end - plat_ms()) / 2000u : 0u) ^
                     (en_playing ? plat_ms() / (60000u / (uint32_t)(proj.par[P_TEMPO] > 20 ? proj.par[P_TEMPO] : 20)) % 6u << 24 : 0u));
        h = hash(h, strips_sig());
        break;
    case 8:
        h = hash(hash(h, (uint32_t)(batt() + 1) | (uint32_t)proj.leds << 4 | (uint32_t)proj.par[P_MIDI] << 8),
                 (plat_ms() % 4200u < 160u) | (plat_ms() / 700u % 6u) << 1 | (plat_ms() / 1000u) << 4);
        h = hash(h, strips_sig());
        break;
    case 11:
        h = hash(hash(hash(h, (uint32_t)plat_bta_state() | (uint32_t)bt.sel << 4 | (uint32_t)bt.n << 8 |
                                  (uint32_t)plat_bta_out_device() << 12 | (uint32_t)proj.bt_off << 13),
                      plat_ms() / 400u), (uint32_t)bt.name[bt.sel][0] | (uint32_t)bt.conn[0] << 8 | (uint32_t)bt.name[0][1] << 16);
        break;
    case 14:                                     /* (0.9) the Controller */
        h = hash(hash(hash(h, ui.keys), (uint32_t)ui.cc[0] | (uint32_t)ui.cc[1] << 8 | (uint32_t)ui.cc[2] << 16 |
                                           (uint32_t)ui.cc[3] << 24),
                 (uint32_t)ui.cc[4] | (uint32_t)ui.cc[5] << 8 | (uint32_t)(ui.ctl_oct + 8) << 16 | (uint32_t)proj.ctrl << 20);
        h = hash(hash(h, (uint32_t)ui.ctl_last[0] | (uint32_t)ui.ctl_last[1] << 8 | (uint32_t)ui.ctl_last[2] << 16),
                 (uint32_t)plat_ble_state() | (uint32_t)plat_ble_connected() << 4 | (uint32_t)plat_ble_linked() << 5 |
                     (uint32_t)(plat_midi_out_room(TO_USB) > 0) << 6 | (uint32_t)ui.btn << 8);
        break;
    case 15: {                                   /* (0.10) Groove */
        int l;
        h = hash(hash(h, en_g_tick / 6u), ui.keys | (uint32_t)ui.glane << 27 | (uint32_t)ui.gmap << 29);
        h = hash(h, plat_ms() / 300u & 1u);       /* (0.10.1: armed, blinking) */
        for (l = 0; l < EN_GL; l++)
            h = hash(h, (uint32_t)en_g_state[l] | (uint32_t)en_g_mute[l] << 3 | (uint32_t)en_g_pend[l] << 4 |
                            (uint32_t)en_g_n[l] << 5 | (uint32_t)en_g_len[l] << 16 | (uint32_t)(plat_ms() - ui.gplay_t[l] < 600u) << 28 |
                            (uint32_t)((plat_ms() - ui.gplay_t[l]) / 100u & 7u) << 29);
        h = hash(h, (uint32_t)(ui.g_last + 1) | (uint32_t)en_playing << 8 | (uint32_t)(ui.btn >> B_SEL & 1u) << 9);
        h = hash(h, (uint32_t)ui.gsmode | (uint32_t)ui.gslot << 2 | (uint32_t)ui.gsaved << 6 | (uint32_t)ui.gconfirm << 14);
        break;
    }
    case 16:
        break;
    case 17:
        h = hash(h, (uint32_t)proj.par[P_SURF] | (uint32_t)proj.nature[0] << 8 | (uint32_t)proj.nature[1] << 16 |
                        (uint32_t)proj.nature[2] << 24);
        break;
    case 13:                                     /* (0.8.25) the Visualizer: about 12 frames a second (each pixel
                                                  * worked out: the main loop's time kept for the rest) */
        h = hash(h, plat_ms() / 80u);
        break;
    case 12:
        h = hash(hash(h, (uint32_t)ui.sting_k | (uint32_t)en_theme_busy() << 4 | (uint32_t)(plat_ms() - ui.sting_t < 2500u) << 5),
                 (uint32_t)proj.par[P_OSLEVEL] | (uint32_t)proj.par[P_OSSPACE] << 8 | (uint32_t)proj.par[P_OSECHO] << 16 |
                     (uint32_t)proj.par[P_OSTONE] << 24);
        break;
    case 6:                                      /* (0.8.1, Perform) */
        h = hash(hash(h, (uint32_t)en_chord_root | (uint32_t)en_chord[0] << 4 | (uint32_t)en_chord[1] << 11 |
                             (uint32_t)en_chord[2] << 18 | (uint32_t)en_playing << 25),
                 (uint32_t)(en_loop_beat + 1) | (uint32_t)en_loop_bars << 8 | (uint32_t)proj.piece << 16 |
                     (uint32_t)(tr.pending + 1) << 22 | (uint32_t)tr.on << 30);
        h = hash(h, (uint32_t)tr.piece | (uint32_t)proj.par[P_ROOT] << 8 | (uint32_t)ui.sting_k << 16 |
                        (uint32_t)en_theme_busy() << 20 | (uint32_t)(plat_ms() - ui.sting_t < 2500u) << 22);
        h = hash(h, (uint32_t)ch_hist_n | (uint32_t)(en_drift * 30.0f) << 16 | (uint32_t)(proj.par[P_FREEDOM] >= 100) << 31);
        break;
    default:
        if (ring_focus() >= 0) {
            h = hash(hash(h, strips_sig()), (uint32_t)ui.mutes | (uint32_t)ui.solos << 4 | (uint32_t)en_playing << 8);
            for (i = 0; i < 4; i++)
                h = hash(h, (uint32_t)proj.par[i]);
            break;
        }
    /* (the rings: no page left draws them but the Story page) */
        for (i = 0; i < EN_NPAD; i++)
            h = hash(h, en_chord[i]);
        for (i = 0; i < EN_NLOOP; i++)
            h = hash(h, en_loop_pos[i] | (uint32_t)en_loop_len[i] << 8);
        h = hash(h, en_drum_pos[0] | drum_steps() << 8 | (uint32_t)en_bar_len << 24 | (uint32_t)en_pulse_rest << 31);
        h = hash(h, (uint32_t)(en_bass_level * 40.0f) | (uint32_t)(en_pad_level * 40.0f) << 8 | (uint32_t)en_frozen << 16 |
                        (uint32_t)en_playing << 17);
        for (i = 0; i < 4; i++)
            h = hash(h, (uint32_t)proj.par[i]);
        break;
    }
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    for (ui_pass = 0; ui_pass < MAIN_H / CV_ROWS; ui_pass++) {
    cv_part(ui_pass * CV_ROWS, CV_ROWS, K_BG);
    switch (what) {
    case 1: draw_help(); break;
    case 2: draw_map(); break;
    case 3: draw_lead(); break;
    case 4: draw_fx_list(); break;
    case 5: draw_fx_page(); break;
    case 6: draw_perform(); break;
    case 7: draw_setup(); break;
    case 8: draw_system(); break;
    case 9: draw_inst_strips(-1); break;
    case 10: draw_colours(); break;
    case 11: draw_bt(); break;
    case 12: draw_shots(); break;
    case 13: draw_viz(); break;
    case 14: draw_ctrl(); break;
    case 15: draw_groove(); break;
    case 16: draw_pick(); break;
    case 17: draw_nature(); break;
    default:
        if (ring_focus() >= 0)                   /* (0.7: an instrument's page, every instrument's strips, its own bright) */
            draw_inst_strips(ring_focus());
        else
            draw_rings(ring_focus());
        break;
    }
    cv_blit(0, MAIN_Y + ui_pass * CV_ROWS);
    }
    ui_pass = 0;
}

/* the knobs, along the top as they are on the FM-1: a cell a knob, its ring (or pips, for a switch of a few
 * positions), its value, its name. The knob being turned is drawn on a tint. Only redrawn when what it shows
 * changes (the rings cost a square root and an arctangent per pixel). */
static void draw_knobs(void)
{
    uint32_t h = hash(hash(2166136261u, ui.view | (uint32_t)ui.touched << 8), proj.piece), i;
    int now_touch = plat_ms() < ui.touch_until;
    if (ui.synth && sy_card_up())
        return;
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)knob_get(VIEW_KNOB[ui.view][i]));
    h = hash(hash(h, (uint32_t)now_touch), ui.timer ? (ui.timer_end - plat_ms()) / 60000u : 0u);
    if (h == ui.sig[2])
        return;
    ui.sig[2] = h;
    cv_begin(240, KNB_H, K_BG);
    cv_rect(0, KNB_H - 1, 240, 1, K_LINE);
    for (i = 0; i < 4; i++) {
        int k = VIEW_KNOB[ui.view][i], lo, hi, v, hot = now_touch && ui.touched == (int)i;
        int32_t x = (int32_t)i * 60, cx = x + 30;
        char t[16];
        const uint16_t TC[4] = {K_PAD, K_BELL, K_BASS, K_PULSE};
        uint16_t own = ui.view == V_MIX || ui.view == V_COLR || ui.view == V_SPACE ? TC[i] : ui.view == V_PAD ? K_PAD : ui.view == V_BELLS ? K_BELL :
                       ui.view == V_BASS ? K_BASS : ui.view == V_PULSE ? K_PULSE : ui.view == V_SYNTH ? sy_col() : K_PAD;   /* (an
                                                  * instrument's: its colour; Synth's section's) */
        uint16_t bg = hot ? K_PANEL : K_BG, fill = hot ? K_ACC : own;
        if (k == K_NONE)
            continue;
        if (hot)
            cv_round(x + 3, 0, 54, 58, 6, K_PANEL);
        knob_range(k, &lo, &hi);
        v = knob_get(k);
        if (k == P_TENSION && v > 60)            /* a lot of Tension: an alert */
            fill = K_ALERT;
        if (k != K_CPU && (ui.view >= V_PAD && ui.view <= V_LEAD ? i == 2 : hi - lo < 6)) {   /* a switch: its positions
                                                  * as pips (0.8: an instrument's page, only its sound, knob 3) */
            int n = hi - lo + 1, j, gap = n > 6 ? 2 : 3, pw = n > 4 ? (54 + gap) / n - gap : 9, w0;
            if (pw > 9)
                pw = 9;
            if (pw < 3)
                pw = 3;
            w0 = n * (pw + gap) - gap;
            for (j = 0; j < n; j++)
                cv_round(cx - w0 / 2 + j * (pw + gap), 11, pw, 8, 2, j == v - lo ? fill : K_LINE);
        } else if (k != K_CPU) {
            arc(cx, 15, 12, hi > lo ? (float)(v - lo) / (float)(hi - lo) : 0.0f, K_LINE, fill, bg, lo < 0);
        }
        knob_text(k, t);
        text_c(cx, 27, &FONT_B, t, hot ? K_ACC : K_TEXT);
        text_c(cx, 42, &FONT_XS, VIEW_KNOB[ui.view][i] == K_WANDER && proj.wander ? (proj.wander <= 50 ? "In order" : "Roaming") :
                                         VIEW_KNOB[ui.view][i] == K_ANSWER && proj.answer > 50 ? "Improv" : KNOB_LABEL[ui.view][i], hot ? K_TEXT : K_DIM);
    }
    cv_blit(0, KNB_Y);
}

/* lights at three levels: lit, mid (~12 %) and dim. In ACTS: every loaded slot lit; where it is breathes (fading down
 * to dark and back, 2.4 s); where it is going blinks quickly; empty slots and gaps dark. Tracks: heard lit, soloed
 * breathing, muted dark. The breakdown: lit; breathing while down; blinking while it waits or comes back */
#define L_OFF 0
#define L_DIM 1
#define L_MID 2
#define L_LIT 3
static int breath(void)                          /* lit, then fading down to dark and back up: 2.4 s */
{
    uint32_t t = plat_ms() % 2400u;
    return t < 900u ? L_LIT : t < 1150u ? L_MID : t < 1400u ? L_DIM : t < 1700u ? L_OFF : t < 1950u ? L_DIM :
           t < 2200u ? L_MID : L_LIT;
}
static void leds(void)
{
    uint32_t b = 0, k = 0, km = 0, kd = 0, i, ap = lead_pool(), db, play = 1u << B_PLAY;
    if (ui.synth) {
        sy_leds();
        return;
    }
    if (ui.pick || ui.groove) {                  /* (0.10) the modes, Groove: GLO lit; Groove: PLAY while it plays, REC while
                                                  * the lane records, the keys down */
        const int st = en_g_state[ui.glane];
        b = 1u << B_GLO;
        if (ui.groove) {
            if (en_playing)
                b |= play;
            if (st == EN_GS_REC || st == EN_GS_DUB || (st == EN_GS_ARM && (plat_ms() / 300u & 1u)))   /* (armed: blinking) */
                b |= 1u << B_REC;
            b |= ui.btn & ~play;
            for (i = 0; i < EN_NFX; i++)
                if ((ui.fx_held | ui.fx_latch) >> i & 1u)
                    b |= 1u << FX_BTN[i];
            if (ui.gpage)                        /* (0.10.11) the knobs on the LFO: FX lit */
                b |= 1u << B_FX;
            if (ui.gsmode) {                     /* (0.10.12) SAVE or HOME held: the slots, saved bright, empty dim,
                                                  * this groove's blinking */
                const int blink = (int)(plat_ms() / 250u & 1u);
                for (i = 0; i < 8; i++) {
                    const uint32_t m = 1u << G_SLOT_KEY[i];
                    if (ui.gslot == i + 1)
                        k |= blink ? m : 0u, kd |= blink ? 0u : m;
                    else if (ui.gsaved >> i & 1u)
                        k |= m;
                    else
                        kd |= m;
                }
            } else if (ui.btn >> B_SEL & 1u) {   /* (0.10.11) SEL held: the mute keys, a lane heard lit, out dim,
                                                  * one waiting for the bar blinking; the rest dark */
                const int quick = (int)(plat_ms() / 150u & 1u);
                for (i = 0; i < NKEYS; i++) {
                    const int ml = g_mute_lane((int)i);
                    if (ml < 0)
                        continue;
                    if (en_g_pend[ml] != en_g_mute[ml] ? quick : !en_g_mute[ml])
                        k |= 1u << i;
                    else
                        kd |= 1u << i;
                }
            } else {                             /* (0.10.11) the keys lit softly in Groove; the ones down, bright */
                k = ui.keys;
                kd = ((1u << NKEYS) - 1u) & ~k;
            }
        } else
            k = ui.keys;
        if (!proj.leds)
            b = k = kd = 0;
        {                                        /* (0.10.17) in Groove the buttons glow too, lit when pressed or on */
            const uint32_t bd = ui.groove ? ((1u << NB) - 1u) & ~b : 0u;
            if (!proj.leds)
                b = 0;
            plat_lights(b, k, proj.leds ? bd : 0u, kd, kd || bd ? 1 : 0);
        }
        plat_lights_mid(0, 0);
        return;
    }
    if (ui.ctl) {                                /* (0.9) the Controller mode: GLO lit (the way out); what is down lit */
        b = proj.leds ? (1u << B_GLO | ui.btn) & ~play : 0u;
        plat_lights(b, proj.leds ? ui.keys : 0u, 0u, 0u, 0);
        plat_lights_mid(0, 0);
        return;
    }
    if (VIEW_BTN[ui.view] != NOBTN)
        b |= 1u << VIEW_BTN[ui.view];
    for (i = 0; i < EN_NFX; i++)                 /* the punch-ins on: lit */
        if ((ui.fx_held | ui.fx_latch) >> i & 1u)
            b |= 1u << FX_BTN[i];
    if (en_playing)
        b |= 1u << B_PLAY;
    if (en_frozen)
        b |= 1u << B_REC;
    if (ui.lead)
        b |= 1u << B_EDIT;
    if (ui.acts) {
        int goal = tr.pending >= 0 ? tr.pending : tr.on ? tr.piece : -1;
        int quick = (plat_ms() / 150u) & 1u, br = breath();
        b |= 1u << B_HOME;
        for (i = 0; i < NKEYS; i++) {
            int t = key_target((int)i), act = KEY_ACT[i] < EN_NACT, lv = L_OFF;
            if (KEY_ACT[i] >= KEY_TRACK) {
                int l = KEY_ACT[i] - KEY_TRACK;
                lv = ui.solos ? (ui.solos >> l & 1u ? breath() : L_OFF) : ui.mutes >> l & 1u ? L_OFF : L_LIT;
            } else if (KEY_ACT[i] == KEY_BREAK) {
                int down = en_bd == 1 && ui.bd_asked;
                int moving = (en_bd == 1 && !ui.bd_asked) || en_bd == 2 || (ui.bd_asked && en_bd == 0);
                lv = down ? breath() : moving ? (quick ? L_LIT : L_OFF) : L_LIT;
            } else if (KEY_ACT[i] == KEY_SOLO) {     /* (0.8.13) the drum solo: breathing while on, quick while it turns */
                lv = en_ds == 1 && ui.ds_asked ? breath() : en_ds == 2 || (ui.ds_asked && !en_ds) ? (quick ? L_LIT : L_OFF) : L_LIT;
            } else if (KEY_ACT[i] >= KEY_STING) {    /* a sting: dim, a flash as it fires */
                int sn = KEY_ACT[i] - KEY_STING;
                lv = !en_sting_len(proj.piece, sn) ? L_OFF : ui.sting_k == sn + 1 && plat_ms() - ui.sting_t < 500u ? L_LIT : L_DIM;
            } else if (t >= 0) {                 /* the acts bright, the stories softer; where it is, breathing */
                lv = act ? L_LIT : L_MID;
                if (goal >= 0 && (act ? t == goal : t / EN_NACT == goal / EN_NACT && goal / EN_NACT != proj.piece / EN_NACT))
                    lv = quick ? L_LIT : L_OFF;
                else if (act ? t == proj.piece : t / EN_NACT == proj.piece / EN_NACT)
                    lv = br;
            }
            if (lv == L_LIT)
                k |= 1u << i;
            else if (lv == L_MID)
                km |= 1u << i;
            else if (lv == L_DIM)
                kd |= 1u << i;
        }
    } else                                       /* Lead: every key plays its note; the key's notes lit */
        for (i = 0; i < NKEYS; i++)
            if (ap >> ((5u + i) % 12u) & 1u)
                k |= 1u << i;
    if (!proj.leds)                              /* Lights Off: none at all */
        b = k = km = kd = 0;
    /* as plat_leds: PLAY green (its second LED), the unlit buttons glowing with Lights On */
    db = proj.leds == 1 ? ((1u << NB) - 1u) & ~b : 0u;
    b = (b & ~play) | (b & play ? LED_PLAY_GREEN : 0u);
    db = (db & ~play) | (db & play ? LED_PLAY_GREEN : 0u);
    plat_lights(b, k, db, kd, proj.leds == 1 ? 2 : kd ? 1 : 0);
    plat_lights_mid(0, km);
}

/* AUTOSAVE: a few seconds after a change, while resting and quiet, nothing touched (a flash erase
 * silences the audio for a moment: never while the garden grows; SAVE saves then) */
#define AUTOSAVE_QUIET 4000u
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (!ui.dirty || en_playing || ui.btn || ui.keys || now - ui.act_t < AUTOSAVE_QUIET || en_pad_level > 0.01f)
        return;
    if (project_save() == 0) {
        ui.dirty = 0;
        ui.saved_t = now;
    }
}

/* ------------------------------------------------------ screen reader --- */
/* The screen as text for a screen reader on the computer (announce.c; fm1-reader): a page once it settles,
 * with its knobs; a knob's value as it turns; a help card as it comes up; the chord as it moves (queued: the
 * garden moves it by itself, every 20 s at the quickest); growing and resting from MIDI, and a MIDI clock
 * arriving or going; what a button did (say). WHERE (the reader asks, or it has just started listening) is
 * the whole screen in two: the page, its knobs and the header, then the garden (the chord, the scale).
 * Nothing is built while no reader listens. */
static struct {
    uint8_t view, help, ext, started;
    int16_t val[4];
    uint32_t chord;                            /* the chord's name, hashed */
} sp;
static char sp_buf[ANN_MAX + 1];
static uint32_t sp_n;
/* the chord names (en_chord_name's, after the root) in words: "m" and "M7" differ only in capitals, which
 * the words file ignores */
static const char *const CHORD_Q[][2] = {
    {"", "major"}, {"m", "minor"}, {"7", "7"}, {"M7", "major 7"}, {"m7", "minor 7"}, {"6", "6"},
    {"m6", "minor 6"}, {"add9", "add 9"}, {"madd9", "minor add 9"}, {"aug", "augmented"}, {"dim", "diminished"},
    {"dim7", "diminished 7"}, {"m7b5", "half diminished"}, {"mM7", "minor major 7"}, {"sus2", "suspended 2"},
    {"sus4", "suspended 4"}, {"7sus4", "7 suspended 4"}, {"5", "5"},
};
#define NCHORD_Q (sizeof CHORD_Q / sizeof CHORD_Q[0])

static void sp_cat(const char *s)
{
    while (*s && sp_n < ANN_MAX)
        sp_buf[sp_n++] = *s++;
    sp_buf[sp_n] = 0;
}
static void sp_int(uint32_t v)
{
    char t[12];
    itoa_u(v, t);
    sp_cat(t);
}
static int sp_same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* a value as it is said: Drift in minutes and seconds (the screen's "1:05", "45s"), the rest as shown */
static void sp_value(int k)
{
    char t[16];
    if ((k == K_BTDEV || (k == K_BTSPK && !proj.bt_off)) && bt.n) {   /* (the speaker by its name) */
        sp_cat(bt.name[bt.sel]);
        return;
    }
    knob_text(k, t);
    if (k == P_DRIFT) {
        uint32_t m = 0, s = 0, i;
        for (i = 0; t[i] >= '0' && t[i] <= '9'; i++)
            s = s * 10u + (uint32_t)(t[i] - '0');
        if (t[i] == ':') {
            m = s;
            s = 0;
            for (i++; t[i] >= '0' && t[i] <= '9'; i++)
                s = s * 10u + (uint32_t)(t[i] - '0');
        }
        if (m) {
            sp_int(m);
            sp_cat(m == 1u ? " minute" : " minutes");
            if (!s)
                return;
            sp_cat(" ");
        }
        sp_int(s);
        sp_cat(s == 1u ? " second" : " seconds");
        return;
    }
    sp_cat(t);
}
static void sp_knob(int view, int i)           /* "Swell 60": the name the page gives it, then its value */
{
    sp_cat(KNOB_LABEL[view][i]);
    sp_cat(" ");
    sp_value(VIEW_KNOB[view][i]);
}

static void sp_chord_q(int root, const char *q)   /* "E minor 7" */
{
    uint32_t i;
    sp_cat(EN_NOTE_NAME[root % 12]);
    sp_cat(" ");
    for (i = 0; i < NCHORD_Q; i++)
        if (sp_same(q, CHORD_Q[i][0])) {
            sp_cat(CHORD_Q[i][1]);
            return;
        }
    sp_cat(q);
}
static void sp_chord(void)                     /* the chord in the middle of the garden */
{
    char nm[16];
    const char *q = chord_now(nm), *r = EN_NOTE_NAME[en_chord_root % 12u];
    while (*r && *q == *r)
        q++, r++;
    sp_chord_q(en_chord_root % 12u, q);
}

/* the page: its name and its knobs; all: the header too (the piece, its key, the tempo, growing or resting) */
static void sp_page(int all)
{
    int i;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat(VIEW_NAME[ui.view]);
    sp_cat(" page");
    for (i = 0; i < 4; i++) {
        if (VIEW_KNOB[ui.view][i] == K_NONE)
            continue;
        sp_cat(i ? ", " : ": ");
        sp_knob(ui.view, i);
    }
    if (!all)
        return;
    sp_cat(". Piece ");
    sp_cat(piece_name(proj.piece));
    sp_cat(", ");
    sp_cat(EN_NOTE_NAME[proj.par[P_ROOT]]);
    sp_cat(" ");
    sp_cat(mode_name());
    if (en_ext) {
        sp_cat(", tempo EXT");
    } else if (ui.view != V_SETUP) {           /* (Setup's Tempo knob says it) */
        sp_cat(", tempo ");
        sp_int((uint32_t)proj.par[P_TEMPO]);
    }
    sp_cat(sp_tp.playing ? ", growing" : ", resting");
    if (ui.dirty)
        sp_cat(", not saved yet");
    if (ui.view == V_SETUP) {
        sp_cat(". CPU ");
        sp_int(plat_cpu_pct());
        sp_cat("%");
    }
    if (batt_words(batt())) {
        sp_cat(". ");
        sp_cat(batt_words(batt()));
    }
}

/* the garden: the chord and how far to the next, the scale from the root up ("F and F sharp": one letter's
 * two notes joined, so they are heard as two), the pulse sitting out */
static void sp_garden(void)
{
    uint32_t ap = pool_abs();
    int i, last = -1;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat("Chord ");
    sp_chord();
    if (en_frozen) {
        sp_cat(", frozen");
    } else {
        sp_cat(", next chord ");
        sp_int((uint32_t)(fm_clampf(en_drift, 0.0f, 1.0f) * 100.0f + 0.5f));
        sp_cat("% of the way");
    }
    sp_cat(". Scale");
    for (i = 0; i < 12; i++) {
        int pc = (proj.par[P_ROOT] + i) % 12;
        if (ap >> pc & 1u) {
            sp_cat(last < 0 ? " " : EN_NOTE_NAME[last][0] == EN_NOTE_NAME[pc][0] ? " and " : ", ");
            sp_cat(EN_NOTE_NAME[pc]);
            last = pc;
        }
    }
    if (en_pulse_rest && proj.par[P_PULSE])
        sp_cat(". Pulse resting");
}

/* a help card: its button, then its lines ("ENV button. THE PAD. LEVEL, SWELL, BRIGHT, COLOUR") */
static void sp_line(const char *s)
{
    char p = sp_n ? sp_buf[sp_n - 1] : 0;
    if (*s == ' ')                             /* it goes on from the line before */
        s++;
    else if (p != ',' && p != ':')
        sp_cat(".");
    sp_cat(" ");
    sp_cat(s);
}
static void sp_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat(BTN_LABEL[ui.help - 1]);
    sp_cat(" button");
    for (k = 0; k < n; k++)
        sp_line(l[k]);
}

static void sp_piece_text(void)                /* "PIECE Departures, C# Ionian, tempo 60" */
{
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat("PIECE ");
    sp_cat(piece_name(proj.piece));
    sp_cat(", ");
    sp_cat(EN_NOTE_NAME[proj.par[P_ROOT]]);
    sp_cat(" ");
    sp_cat(mode_name());
    sp_cat(", tempo ");
    sp_int((uint32_t)proj.par[P_TEMPO]);
}
static void sp_piece(void)
{
    if (!ann_on())
        return;
    sp_piece_text();
    ann_say(sp_buf, 0, ANN_NOW);
    sp_said = 1;
}

static uint32_t sp_chord_sig(void)
{
    char nm[16];
    const char *s = chord_now(nm);
    uint32_t h = 2166136261u;
    while (*s)
        h = hash(h, (uint8_t)*s++);
    return h;
}
static void sp_snap(void)
{
    int i;
    for (i = 0; i < 4; i++)
        sp.val[i] = (int16_t)knob_get(VIEW_KNOB[ui.view][i]);
    sp.view = ui.view;
    sp.help = ui.help;
    sp.ext = en_ext;
    sp.chord = sp_chord_sig();
}

static void speak(void)
{
    uint32_t now = plat_ms(), c;
    int where = ann_where(), i, changed = -1;
    if (!ann_on()) {
        sp.started = 0;
        sp_said = 0;
        return;
    }
    if (!sp.started || where) {                       /* everything on the screen, in two */
        sp.started = 1;
        sp_snap();
        if (ui.help) {
            sp_help();
            ann_say(sp_buf, 0, ANN_NOW);
            sp_page(1);
        } else {
            sp_page(1);
            ann_say(sp_buf, 0, ANN_NOW);
            sp_garden();
        }
        ann_say(sp_buf, 0, 0);
        sp_said = 0;
        return;
    }
    if (sp_said) {                                    /* a button said what it did (and what it changed) */
        sp_said = 0;
        sp_snap();
        return;
    }
    if ((en_playing && !en_winding_down) != sp_tp.playing && now - sp_tp.play_t > 150u) {   /* MIDI start / stop
                                                  * (0.10.14: winding down: resting already) */
        sp_tp.playing = (uint8_t)(en_playing && !en_winding_down);
        ann_say(sp_tp.playing ? "GROWING" : "RESTING", 0, 0);
    }
    if (en_ext != sp.ext) {                           /* a MIDI clock arrived, or stopped */
        sp.ext = en_ext;
        sp_n = 0;
        sp_cat("Tempo ");
        if (en_ext)
            sp_cat("EXT");
        else
            sp_int((uint32_t)proj.par[P_TEMPO]);
        ann_say(sp_buf, 0, 0);
    }
    if (ui.help != sp.help) {                         /* a help card: at once */
        sp.help = ui.help;
        if (ui.help) {
            sp_help();
            ann_say(sp_buf, 0, ANN_NOW);
            return;
        }
    }
    if (ui.view != sp.view) {                         /* a new page: said when it settles */
        sp_snap();
        sp_page(0);
        ann_later(sp_buf, ANN_NOW, 200u, now);
        return;
    }
    for (i = 0; i < 4; i++) {                         /* a knob turning */
        int v = knob_get(VIEW_KNOB[ui.view][i]);
        if (v != sp.val[i] && VIEW_KNOB[ui.view][i] != K_CPU) {   /* (the load moves by itself: not said) */
            sp.val[i] = (int16_t)v;
            if (changed < 0)
                changed = i;
        }
    }
    if (changed >= 0) {
        sp_n = 0;
        sp_knob(ui.view, changed);
        ann_later(sp_buf, ANN_NOW, 120u, now);
    }
    c = sp_chord_sig();
    if (c != sp.chord) {                              /* the chord moved: queued, after what is being said */
        sp.chord = c;
        sp_n = 0;
        sp_cat("Chord ");
        sp_chord();
        ann_say(sp_buf, 0, 0);
    }
}

#ifdef PLAT_HOST
/* every page, knob value, help card, chord and message as a screen reader gets them (the "speakdump"
 * command): KIND <tab> the text sent (fm1-reader/tools/audit.mjs puts it in words with web/words/ and checks it) */
static void sp_print(const char *kind, const char *t) { printf("%s\t%s\n", kind, t); }
static void speak_dump(void)
{
    static const char *const MSG[][2] = {{"UPDATE MODE IN", "3.."}, {"UPDATE MODE", "CANCELLED"},
                                         {"NEXT CHORD", "ON THE BAR"}, {"NEXT CHORD", 0}, {"RESTING", 0},
                                         {"GROWING", 0}, {"FREEZE", "ON"}, {"FREEZE", "OFF"}, {"SAVED", 0}};
    static const char *const WARN[][2] = {{"THE ROOT STAYS", "(SETUP)"}, {"3 NOTES", "AT LEAST"},
                                          {"NOT SAVED", "FLASH ERROR"}};
    project_t keep = proj;
    uint8_t keep_view = ui.view, keep_help = ui.help, keep_dirty = ui.dirty, keep_play = sp_tp.playing;
    uint8_t keep_ext = en_ext, keep_frozen = en_frozen, keep_rest = en_pulse_rest;
    int v, i, x, lo, hi;
    char t[48];
    for (v = 0; v < NVIEWS; v++) {
        ui.view = (uint8_t)v;
        sp_page(0);
        sp_print("SCREEN", sp_buf);
        for (i = 0; i < 4; i++) {
            int k = VIEW_KNOB[v][i];
            knob_range(k, &lo, &hi);
            for (x = lo; x <= hi; x++) {
                if (k < P_NPARAMS)
                    proj.par[k] = (int16_t)x;
                else
                    proj.leds = (uint8_t)x;
                sp_n = 0;
                sp_knob(v, i);
                sp_print("KNOB", sp_buf);
            }
            proj = keep;
        }
    }
    for (x = 0; x < 8; x++) {                         /* WHERE: growing, resting, unsaved, a clock, frozen, custom */
        ui.view = (uint8_t)(x * 3 % NVIEWS);
        sp_tp.playing = (uint8_t)(x & 1);
        ui.dirty = (uint8_t)(x >> 1 & 1);
        en_ext = (uint8_t)(x == 3);
        en_frozen = (uint8_t)(x == 5);
        en_pulse_rest = (uint8_t)(x == 2);
        proj.pool = x == 6 ? 0xFFFu : x == 7 ? 0x91u : keep.pool;
        proj.par[P_ROOT] = (int16_t)(x * 5 % 12);
        sp_page(1);
        sp_print("WHERE", sp_buf);
        sp_garden();
        sp_print("WHERE", sp_buf);
    }
    proj = keep;
    ui.dirty = keep_dirty;
    sp_tp.playing = keep_play;
    en_ext = keep_ext;
    en_frozen = keep_frozen;
    en_pulse_rest = keep_rest;
    ui.view = keep_view;
    for (i = 0; i < NB; i++) {
        const char *l[HELP_LINES];
        if (!help_lines(i, l))
            continue;
        ui.help = (uint8_t)(i + 1);
        sp_help();
        sp_print("HELP", sp_buf);
    }
    ui.help = keep_help;
    for (x = 0; x < 12; x++)
        for (i = 0; i < (int)NCHORD_Q; i++) {
            sp_n = 0;
            sp_cat("Chord ");
            sp_chord_q(x, CHORD_Q[i][0]);
            sp_print("CHORD", sp_buf);
        }
    for (i = 0; i < (int)(sizeof MSG / sizeof MSG[0]); i++) {
        msg_text(MSG[i][0], MSG[i][1], t);
        sp_print("MSG", t);
    }
    for (i = 0; i < (int)(sizeof WARN / sizeof WARN[0]); i++) {
        msg_text(WARN[i][0], WARN[i][1], t);
        sp_print("WARN", t);
    }
    for (x = 0; x < 12; x++) {
        msg_text("ADDED", EN_NOTE_NAME[x], t);
        sp_print("MSG", t);
        msg_text("REMOVED", EN_NOTE_NAME[x], t);
        sp_print("MSG", t);
    }
    for (x = 0; x < EN_NMODES; x++) {
        msg_text("MODE", EN_MODE_NAME[x], t);
        sp_print("MSG", t);
    }
    for (x = -2; x <= 2; x++) {
        char o[8];
        en_param_text(P_BOCT, x, o);
        msg_text("BELL OCTAVE", o, t);
        sp_print("MSG", t);
    }
    for (x = 30; x <= 120; x += 45) {
        char o[8];
        itoa_u((uint32_t)x, o);
        msg_text("TEMPO", o, t);
        sp_print("MSG", t);
    }
    for (x = 0; x < NPIECES; x++) {
        project_piece(x);
        sp_piece_text();
        sp_print("MSG", sp_buf);
        msg_text("RESET", piece_name(x), t);
        sp_print("MSG", t);
    }
    proj = keep;
    sp_print("MSG", "Tempo EXT");
    sp_print("MSG", "Tempo 72");
    for (x = 0; x <= 4; x++)                          /* the battery, at the end of WHERE's first part */
        sp_print("WHERE", batt_words(x));
}
#endif

/* the loading screen (0.7): the little StoryBox from the System page, its name and version under it; in two bands
 * (the canvas holds 144 rows) */
void ui_splash(void)
{
    int32_t y0;
    for (y0 = 0; y0 < 240; y0 += CV_ROWS) {     /* (0.10.28: in 72-row bands) */
        cv_part(y0, (uint32_t)(240 - y0 < CV_ROWS ? 240 - y0 : CV_ROWS), K_BG);
        draw_guy(120, 64, 0, 2);
        text_c(120, 124, &FONT_B, APP_NAME, K_TEXT);
        text_c(120, 146, &FONT_XS, "version " EN_VERSION, K_ACC);
        text_c(120, 204, &FONT_XS, "stories, music box, sleep", K_DIM);
        cv_blit(0, (uint32_t)y0);
    }
}

void ui_init(void)
{
    memset(&ui, 0, sizeof ui);
    ui.touched = -1;
    ui.acts = 1;                                 /* the keys: the acts, from the start */
    memset(&tr, 0, sizeof tr);
    memset(&bt, 0, sizeof bt);
    tr.pending = -1;
    ui_th = THEMES[proj.sky < 5 ? proj.sky : 0];
    lcd_fill(0, 0, 240, 240, K_BG);
    if (!en_playing)
        en_play(1);                              /* it grows from the start */
    sp_tp.playing = 1;
    sp_tp.play_t = plat_ms();
}

#define DARK_AFTER 30000u
/* (0.6.9) A speaker connected: the radio sends all the time, and its noise corrupts the screen's link at 60 MHz (at the
 * panel's limit): a byte lost mid-transfer shifts the rest (bands of colour, the picture slid down). While it plays,
 * the link at half speed (30 MHz) and one band redrawn every quarter second, in turn, so a glitch heals. While it
 * connects, nothing changed at all (the screen kept still: connecting is the radio's most demanding moment, and
 * 0.6.8's redraws then were followed by a restart) */
static void bt_screen(void)
{
#ifndef PLAT_HOST
    static int slow;
#endif
    static uint32_t heal_t;
    static int heal_k;
    int b = plat_bta_state() == PLAT_BTA_STREAMING;
    uint32_t now = plat_ms();
#ifndef PLAT_HOST
    if (b != slow) {
        lcd_sync();                              /* (between transfers) */
        fm1_lcd_baud(b ? 1u : LCD_BAUD);
    }
    slow = b;
#endif
    if (b && now - heal_t >= 500u) {
        heal_t = now;
        ui.sig[heal_k] ^= 0x5A5A5A5Au;           /* (a signature that band has not: redrawn) */
        heal_k = (heal_k + 1) & 3;
    }
}

void ui_frame(void)
{
    bt_screen();
    input();
    tr_tick();
    bt_tick(ui.view == V_BT);
    autosave();
    if (ui.frame % 60u == 30u)                   /* the mutes said again now and then (a lost word would leave a track
                                                  * silent, the screen saying it's heard) */
        mutes_apply();
    if (!ui.dark && ui.timer && plat_ms() - ui.input_t > DARK_AFTER) {   /* the sleep timer on, untouched: dark */
        ui.dark = 1;
        int32_t y0;
        for (y0 = 0; y0 < 240; y0 += CV_ROWS) {
            cv_begin(240, (uint32_t)(240 - y0 < CV_ROWS ? 240 - y0 : CV_ROWS), 0);
            cv_blit(0, (uint32_t)y0);
        }
        plat_lights(0, 0, 0, 0, 0);
    }
    if (ui.dark) {
        ui.frame++;
        return;
    }
    if (THEMES[proj.sky < 5 ? proj.sky : 0] != ui_th) {   /* (0.8.26) the Sky turned: every band in its colours */
        int b;
        ui_th = THEMES[proj.sky < 5 ? proj.sky : 0];
        for (b = 0; b < 4; b++)
            ui.sig[b] ^= 0x5A5A5A5Au;
    }
    draw_head();
    draw_bar();
    draw_main();
    draw_knobs();
    leds();
    speak();
    ann_tick(plat_ms());
    ui.frame++;
}

void ui_input_only(void)
{
    input();
    tr_tick();
}
