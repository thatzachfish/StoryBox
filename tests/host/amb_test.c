/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* The instrument on the host: the pure parts (Euclid, scales, chords, voice leading, names) and the
 * render (sound, no NaN, bounded, the loops evolve, the chord drifts, freeze holds). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "amb.h"

static int fails;
#define CHECK(c, ...)                                                                                              \
    do {                                                                                                           \
        if (!(c)) {                                                                                                \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                            \
            printf(__VA_ARGS__);                                                                                   \
            printf("\n");                                                                                          \
            fails++;                                                                                               \
        }                                                                                                          \
    } while (0)

static uint32_t midi_count, drum_hits, drum_note[128], bass_on, bass_off;
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0x92u && d2 > 0u)                  /* (0.10.3) the bass's notes */
        bass_on++;
    if (st == 0x82u || (st == 0x92u && d2 == 0u))
        bass_off++;
    if (st == 0x99u && d2 > 0u) {                /* (0.10) the drums' hits, for Groove's tests */
        drum_hits++;
        drum_note[d1 & 127u]++;
    }
    midi_count++;
}

/* (0.10) Groove: render to the sample (a beat at 120 is 22050) */
static int32_t gbuf[2 * 256];
static float g_hf(uint32_t n)                    /* (0.10.14) the output's brightness: its sample-to-sample change */
{
    double acc = 0.0;
    float last = 0.0f;
    uint32_t m = n;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, j;
        en_render(gbuf, k, 2048);
        for (j = 0; j < k; j++) {
            const float a = (float)gbuf[2u * j], d = a - last;
            last = a;
            acc += (double)d * (double)d;
        }
        n -= k;
    }
    return (float)sqrt(acc / (double)m);
}
static float g_rms(uint32_t n, int *bad)         /* (0.10.6) the output's level over n samples */
{
    double acc = 0.0;
    uint32_t m = n;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, j;
        en_render(gbuf, k, 2048);
        for (j = 0; j < 2u * k; j++) {
            const float a = (float)gbuf[j];
            if (a != a)
                *bad = 1;
            acc += (double)a * (double)a;
        }
        n -= k;
    }
    return (float)sqrt(acc / (2.0 * m));
}
static void run_n(uint32_t n)
{
    while (n) {
        uint32_t k = n > 256u ? 256u : n;
        en_render(gbuf, k, 2048);
        n -= k;
    }
}

static uint32_t pat(const char *s)
{
    uint32_t m = 0;
    int i;
    for (i = 0; s[i]; i++)
        if (s[i] == 'x')
            m |= 1u << i;
    return m;
}

static int popcount(uint32_t m)
{
    int c = 0;
    while (m) {
        c += (int)(m & 1u);
        m >>= 1;
    }
    return c;
}

static int32_t buf[2 * 256];
static float peak, sum2;
static int bad;
static void run(float secs)
{
    int blocks = (int)(secs * 44100.0f / 256.0f), b, j;
    for (b = 0; b < blocks; b++) {
        en_render(buf, 256, 2048);
        for (j = 0; j < 512; j++) {
            float x = (float)buf[j] / 8388608.0f;
            if (x != x)
                bad++;
            if (fabsf(x) > peak)
                peak = fabsf(x);
            sum2 += x * x;
        }
    }
}

int main(void)
{
    int pcs[4], n, i;
    char name[16];

    /* Euclid: the classic patterns */
    CHECK(en_euclid(3, 8, 0) == pat("x..x..x."), "E(3,8) %x", en_euclid(3, 8, 0));
    CHECK(en_euclid(5, 8, 0) == pat("x.xx.xx."), "E(5,8) %x", en_euclid(5, 8, 0));
    CHECK(en_euclid(4, 16, 0) == pat("x...x...x...x..."), "E(4,16)");
    CHECK(en_euclid(0, 16, 0) == 0, "E(0,16)");
    CHECK(en_euclid(7, 7, 0) == 0x7Fu, "E(7,7)");
    for (i = 0; i <= 12; i++)
        CHECK(popcount(en_euclid(i, 12, 5)) == i, "E(%d,12) has %d hits", i, popcount(en_euclid(i, 12, 5)));
    CHECK(en_euclid(1, 7, 3) == 1u << 3, "rotation");

    /* scales and chords */
    {
        int st[12];
        CHECK(en_scale(EN_MODE_POOL[MODE_DORIAN], st) == 7 && st[2] == 3 && st[6] == 10, "Dorian steps");
        CHECK(en_scale(EN_MODE_POOL[MODE_PENT_MIN], st) == 5, "pentatonic minor has 5");
        CHECK(en_scale(0, st) == 1, "the root is always in");
    }
    n = en_chord_tones(EN_MODE_POOL[MODE_IONIAN], 0, 0, pcs);
    CHECK(n == 4 && pcs[0] == 0 && pcs[1] == 4 && pcs[2] == 7 && pcs[3] == 11, "C Ionian I = Cmaj7");
    CHECK(!strcmp(en_chord_name(pcs, n, name), "CM7"), "name %s", name);
    n = en_chord_tones(EN_MODE_POOL[MODE_DORIAN], 2, 0, pcs);
    CHECK(!strcmp(en_chord_name(pcs, n, name), "Dm7"), "D Dorian i: %s", name);
    n = en_chord_tones(EN_MODE_POOL[MODE_DORIAN], 2, 3, pcs);
    CHECK(!strcmp(en_chord_name(pcs, n, name), "G7"), "D Dorian IV: %s", name);
    n = en_chord_tones(EN_MODE_POOL[MODE_PENT_MAJ], 0, 0, pcs);
    CHECK(n == 3, "pentatonic chords have three tones (%d)", n);
    n = en_chord_tones(1u | 1u << 4 | 1u << 7 | 1u << 9, 0, 0, pcs);   /* four notes: no doubled tones */
    CHECK(n == 3 && pcs[0] != pcs[1] && pcs[1] != pcs[2] && pcs[0] != pcs[2], "4-note pool: distinct");
    n = en_chord_tones(1u | 1u << 4 | 1u << 7, 0, 1, pcs);
    CHECK(n == 3, "3-note pool: all three (%d)", n);

    /* voice leading: small moves, in range, no unisons */
    {
        int from[4] = {50, 57, 62, 66}, to[4], cm7[4] = {0, 4, 7, 11}, f7[4] = {5, 9, 0, 4}, tot = 0;
        en_voice_lead(from, cm7, 4, to, 48, 77);
        for (i = 0; i < 4; i++) {
            CHECK(to[i] >= 48 && to[i] <= 77, "range %d", to[i]);
            tot += abs(to[i] - from[i]);
        }
        CHECK(tot <= 8, "Cmaj7 from D-ish: moved %d", tot);
        memcpy(from, to, sizeof from);
        en_voice_lead(from, f7, 4, to, 48, 77);
        tot = 0;
        for (i = 0; i < 4; i++)
            tot += abs(to[i] - from[i]);
        CHECK(tot <= 6, "CM7 -> FM7 moved %d", tot);
        CHECK(to[0] != to[1] && to[1] != to[2] && to[2] != to[3] && to[0] != to[3], "no unisons");
    }

    /* texts */
    {
        char t[12];
        en_param_text(P_DRIFT, 0, t);
        CHECK(!strcmp(t, "20s"), "drift 0: %s", t);
        en_param_text(P_DRIFT, 100, t);
        CHECK(!strcmp(t, "5:00"), "drift 100: %s", t);
        en_param_text(P_ETIME, 3, t);
        CHECK(!strcmp(t, "1 bar"), "etime: %s", t);
        en_param_text(P_BOCT, 1, t);
        CHECK(!strcmp(t, "+1"), "boct: %s", t);
    }

    /* the render: silent at rest, sound when growing, never NaN, bounded */
    en_init();
    run(1.0f);
    CHECK(peak == 0.0f, "silent before play (%f)", (double)peak);
    en_play(1);
    peak = sum2 = 0.0f;
    run(20.0f);
    CHECK(!bad, "NaN in the output");
    CHECK(peak > 0.05f && peak < 0.99f, "peak %f", (double)peak);
    printf("  20 s playing: peak %.3f, rms %.4f, bars %u\n", (double)peak,
           (double)sqrtf(sum2 / (20.0f * 44100.0f * 2.0f)), en_bars / 16u);
    CHECK(en_bars / 16u >= 5u, "the grid ran (%u sixteenths)", en_bars);
    CHECK(en_pad_level > 0.5f, "the pad swelled (%f)", (double)en_pad_level);

    /* the chord drifts: with Drift at its shortest, a few changes in two minutes */
    {
        int changes = 0, last = en_chord_root * 16 + en_chord[0] % 16, k;
        en_set(P_DRIFT, 0);
        for (k = 0; k < 120; k++) {
            int now;
            run(1.0f);
            now = en_chord_root * 16 + en_chord[0] % 16;
            changes += now != last;
            last = now;
        }
        CHECK(changes >= 3, "chord changes in 2 min at Drift 0: %d", changes);
        printf("  chord changes in 2 min: %d\n", changes);
    }

    /* a chord change is heard: within 2 s no sounding voice sings a note outside the new chord */
    {
        int k, i, bad_s = 0, changes = 0, last = -1;
        en_set(P_DRIFT, 0);
        for (k = 0; k < 90 * 4; k++) {
            int sig = en_chord[0] | en_chord[1] << 7 | en_chord[2] << 14 | en_chord[3] << 21;
            static int since = -1;
            run(0.25f);
            if (sig != last) {
                if (last >= 0) {
                    changes++;
                    since = 0;
                }
                last = sig;
            } else if (since >= 0 && ++since == 8) {   /* 2 s after a change */
                uint32_t pcs = 0;
                for (i = 0; i < EN_NPAD; i++)
                    pcs |= 1u << (en_chord[i] % 12);
                for (i = 0; i < EN_NPAD; i++)
                    if (en_pad_amp[i] > 0.05f && !(pcs >> (en_pad_note[i] % 12) & 1u))
                        bad_s++;
                since = -1;
            }
        }
        CHECK(changes >= 3, "chord changes in 90 s at Drift 0: %d", changes);
        CHECK(!bad_s, "%d voices still off the new chord 2 s after a change", bad_s);
    }

    /* the loops evolve: with Evolve at 100, the phrases change */
    {
        int8_t before[EN_NLOOP][EN_LOOP_MAX];
        int diff = 0, l;
        en_set(P_EVOLVE, 100);
        en_set(P_DENSITY, 80);
        memcpy(before, (const void *)en_loop_note, sizeof before);
        run(90.0f);
        for (l = 0; l < EN_NLOOP; l++)
            for (i = 0; i < EN_LOOP_MAX; i++)
                diff += before[l][i] != en_loop_note[l][i];
        CHECK(diff > 0, "the loops evolved");
        for (l = 0; l < EN_NLOOP; l++)
            for (i = en_loop_len[l]; i < EN_LOOP_MAX; i++)
                CHECK(en_loop_note[l][i] == -1, "loop %d slot %d past its end", l, i);
    }

    /* freeze: the chord holds */
    {
        int held = en_chord[0] + 128 * en_chord[1], k;
        en_freeze(1);
        for (k = 0; k < 60; k++) {
            run(1.0f);
            CHECK(en_chord[0] + 128 * en_chord[1] == held, "the chord moved while frozen");
        }
        en_freeze(0);
    }

    /* a new key while playing (a piece, the root, the scale): within 3 s no voice still sings the old
     * chord (a voice only takes its note at its next breath otherwise, up to a minute later) */
    {
        int k, stale = 0;
        en_freeze(0);
        en_set(P_ROOT, 6);                       /* a tritone away: nothing in common to hide behind */
        en_pool(EN_MODE_POOL[MODE_LYDIAN]);
        en_regrow();
        run(3.0f);
        for (k = 0; k < EN_NPAD; k++)
            if (en_pad_amp[k] > 0.02f && en_pad_note[k] != en_chord[k]) {
                printf("  voice %d sings %d, the chord has %d (amp %.2f)\n", k, en_pad_note[k], en_chord[k],
                       (double)en_pad_amp[k]);
                stale++;
            }
        CHECK(!stale, "%d voices still in the old key after 3 s", stale);
        en_set(P_ROOT, 2);
    }

    /* a pool change: the chord's tones are in it */
    {
        uint32_t pent = EN_MODE_POOL[MODE_PENT_MIN];
        en_pool(pent);
        run(0.1f);
        for (i = 0; i < 4; i++)
            CHECK(pent >> ((en_chord[i] - 2 + 120) % 12) & 1u, "chord note %d not in the pool", en_chord[i]);
    }

    /* every setting at its extremes: still bounded */
    {
        int p;
        for (p = 0; p < P_NPARAMS; p++)
            en_set(p, en_param_info(p)->hi);
        en_set(P_MIDI, 1);
        peak = 0.0f;
        run(30.0f);
        CHECK(!bad && peak < 1.0f, "all at max: peak %f", (double)peak);
        for (p = 0; p < P_NPARAMS; p++)
            en_set(p, en_param_info(p)->lo);
        en_set(P_TEMPO, 30);
        run(10.0f);
        CHECK(!bad, "all at min: NaN");
    }

    /* Bell tone and Bell oct are heard: brighter (zero crossings) and higher with them, bells alone */
    {
        float zc[3], hf[3];
        int k;
        static const int TONE[3] = {0, 100, 0}, OCT[3] = {0, 0, 2};
        for (k = 0; k < 3; k++) {
            int b2, j;
            long z = 0;
            float prev = 0.0f;
            double dd = 0.0, ee = 0.0;
            en_init();
            en_seed(12345u);                     /* (0.9: the same notes for each, so only the tone differs: the dice
                                                  * left by the tests before made this a matter of luck) */
            en_set(P_PAD, 0);
            en_set(P_BASS, 0);
            en_set(P_PULSE, 0);
            en_set(P_ECHO, 0);
            en_set(P_REVERB, 0);
            en_set(P_DENSITY, 100);
            en_set(P_BTONE, TONE[k]);
            en_set(P_BOCT, OCT[k]);
            en_play(1);
            for (b2 = 0; b2 < 20 * 44100 / 256; b2++) {
                en_render(buf, 256, 2048);
                for (j = 0; j < 256; j++) {
                    float x = (float)buf[2 * j];
                    z += (x > 0.0f) != (prev > 0.0f);
                    dd += (double)(x - prev) * (double)(x - prev);
                    ee += (double)x * (double)x;
                    prev = x;
                }
            }
            zc[k] = (float)z;
            hf[k] = (float)(dd / (ee > 0.0 ? ee : 1.0));
        }
        CHECK(hf[1] > 2.0f * hf[0], "Bell tone 100 not brighter: %.4f vs %.4f", (double)hf[1], (double)hf[0]);   /* (StoryBox
                                                  * 0.8.19: brightness as the high frequencies' share of the energy, the
                                                  * slope's against the level's; zero crossings, as before, counted the
                                                  * quiet tails, where the fundamental rings on) */
        CHECK(zc[2] > 1.8f * zc[0], "Bell oct +2 not higher: %.0f vs %.0f", (double)zc[2], (double)zc[0]);
        en_init();
        en_play(1);
    }

    /* (0.10) Groove: a four-beat drum loop played in, then played back; an overdub; undo; out on the bar; longer */
    {
        const uint32_t B = 22050u;               /* a beat at 120 */
        en_init();
        en_set(P_TEMPO, 120);
        en_set(P_PULSE, 80);
        en_gquant(2);
        en_groove(1);
        run_n(B / 4u);
        en_glen(EN_GL_DRUMS, 4);
        run_n(B - B / 4u - 300u);                /* just before beat 1 */
        en_grec(EN_GL_DRUMS, EN_GREC);
        run_n(300u);
        CHECK(en_g_state[EN_GL_DRUMS] == EN_GS_ARM, "Groove: armed, waiting for the first note");
        for (i = 0; i < 4; i++) {                /* kick, snare, kick, snare: in its own time (the first loop) */
            en_gnote(EN_GL_DRUMS, i & 1, 100, 1);
            run_n(i == 1 ? B + 300u : i == 2 ? B - 300u : B);   /* (a little uneven) */
        }
        en_grec(EN_GL_DRUMS, EN_GREC);           /* REC on the one: 4 beats (Length 4), 120 */
        run_n(B / 2u);
        CHECK(en_g_state[EN_GL_DRUMS] == EN_GS_PLAY, "Groove: closed by REC (state %d)", en_g_state[EN_GL_DRUMS]);
        CHECK(en_g_bpm == 120, "Groove: the first loop's tempo, 120 (%d)", en_g_bpm);
        CHECK(en_g_len[EN_GL_DRUMS] == 4 * EN_GPPQ, "Groove: 4 beats long (%d)", en_g_len[EN_GL_DRUMS]);
        CHECK(en_g_n[EN_GL_DRUMS] == 4, "Groove: 4 notes (%d)", en_g_n[EN_GL_DRUMS]);
        {
            int ne;
            const en_gev_t *e = en_gevents(EN_GL_DRUMS, &ne);
            CHECK(ne == 4 && e[0].t == 0 && e[1].t == 96 && e[3].t == 288, "Groove: on the beats (%d %d %d)", e[0].t, e[1].t, e[3].t);
        }
        drum_hits = 0;
        memset(drum_note, 0, sizeof drum_note);
        run_n(4u * B);
        CHECK(drum_hits == 4, "Groove: 4 hits a loop (%u)", drum_hits);
        CHECK(drum_note[36] == 2 && drum_note[38] == 2, "Groove: 2 kicks, 2 snares (%u, %u)", drum_note[36], drum_note[38]);
        en_grec(EN_GL_DRUMS, EN_GREC);           /* an overdub: two hats */
        run_n(B / 2u);
        en_gnote(EN_GL_DRUMS, 2, 90, 1);
        run_n(B);
        en_gnote(EN_GL_DRUMS, 2, 90, 1);
        run_n(B / 2u);
        en_grec(EN_GL_DRUMS, EN_GREC);
        run_n(2u * B);
        drum_hits = 0;
        run_n(4u * B);
        CHECK(drum_hits == 6, "Groove: overdubbed, 6 hits a loop (%u)", drum_hits);
        en_grec(EN_GL_DRUMS, EN_GUNDO);
        run_n(B / 4u);
        drum_hits = 0;
        run_n(4u * B);
        CHECK(drum_hits == 4, "Groove: undone, 4 again (%u)", drum_hits);
        en_grec(EN_GL_DRUMS, EN_GREDO);
        run_n(B / 4u);
        drum_hits = 0;
        run_n(4u * B);
        CHECK(drum_hits == 6, "Groove: redone, 6 again (%u)", drum_hits);
        en_glen(EN_GL_DRUMS, 8);                 /* longer: the loop twice */
        run_n(B / 4u);
        drum_hits = 0;
        run_n(8u * B);
        CHECK(drum_hits == 12, "Groove: 8 beats, the 4 twice (%u)", drum_hits);
        en_gmute(EN_GL_DRUMS);                   /* out, on the bar */
        run_n(4u * B + B / 2u);
        CHECK(en_g_mute[EN_GL_DRUMS] == 1, "Groove: out by the next bar");
        drum_hits = 0;
        run_n(8u * B);
        CHECK(drum_hits == 0, "Groove: out, silent (%u)", drum_hits);
        en_grec(EN_GL_DRUMS, EN_GCLEAR);
        run_n(B / 4u);
        CHECK(en_g_state[EN_GL_DRUMS] == EN_GS_EMPTY && en_g_n[EN_GL_DRUMS] == 0, "Groove: cleared");
        en_glen(EN_GL_DRUMS, 0);                 /* (0.10.2) the first loop, Length Auto: 8 hits at 90, 8 beats found */
        en_grec(EN_GL_DRUMS, EN_GREC);
        run_n(B / 3u);
        for (i = 0; i < 8; i++) {
            en_gnote(EN_GL_DRUMS, 2, 90, 1);
            run_n(29400u);                       /* (a beat at 90) */
        }
        en_grec(EN_GL_DRUMS, EN_GREC);
        run_n(B / 4u);
        CHECK(en_g_bpm == 90 && en_g_len[EN_GL_DRUMS] == 8 * EN_GPPQ, "Groove: 8 beats at 90 found (%d, %d)", en_g_bpm, en_g_len[EN_GL_DRUMS] / EN_GPPQ);
        en_grec(EN_GL_DRUMS, EN_GCLEAR);
        en_set(P_TEMPO, 120);
        run_n(B / 4u);
        en_gquant(1);                            /* (0.10.1) Light, with a Length set: tight (a second lane, so in
                                                  * time: the drums' loop going) */
        en_grec(EN_GL_DRUMS, EN_GREC);
        run_n(B / 4u);
        en_gnote(EN_GL_DRUMS, 0, 100, 1);
        run_n(4u * B);
        en_grec(EN_GL_DRUMS, EN_GREC);
        run_n(B / 4u);
        en_glen(EN_GL_BASS, 4);
        en_grec(EN_GL_BASS, EN_GREC);
        run_n(B / 2u);
        en_gnote(EN_GL_BASS, 40, 100, 1);
        run_n(B + B / 5u);                       /* a fifth of a beat late */
        en_gnote(EN_GL_BASS, 43, 100, 1);
        run_n(B / 4u);
        {
            int ne;
            const en_gev_t *e = en_gevents(EN_GL_BASS, &ne);
            CHECK(ne == 2 && e[0].t % 24 == 0 && e[1].t % 24 == 0, "Groove: a Length set: on the sixteenths (%d)", ne == 2 ? e[1].t : -1);
        }
        en_grec(EN_GL_BASS, EN_GCLEAR);
        run_n(B / 4u);
        en_grec(EN_GL_BASS, EN_GREC);            /* (0.10.3) the Bass lane held: two notes, a beat and a half-beat */
        run_n(B / 2u);
        en_gnote(EN_GL_BASS, 41, 100, 1);
        run_n(B);
        en_gnote(EN_GL_BASS, 41, 0, 0);
        run_n(B);
        en_gnote(EN_GL_BASS, 45, 100, 1);
        run_n(B / 2u);
        en_gnote(EN_GL_BASS, 45, 0, 0);
        run_n(2u * B);
        {
            int ne;
            const en_gev_t *e = en_gevents(EN_GL_BASS, &ne);
            CHECK(ne == 2 && e[0].dur >= 80 && e[0].dur <= 112 && e[1].dur >= 36 && e[1].dur <= 60,
                  "Groove: the bass's notes, held a beat and a half (%d: %d %d)", ne, ne ? e[0].dur : -1, ne > 1 ? e[1].dur : -1);
        }
        bass_on = bass_off = 0;
        run_n(4u * B);
        CHECK(bass_on == 2 && bass_off >= 2, "Groove: the bass played back, struck and let go (%u on, %u off)", bass_on, bass_off);
        en_grec(EN_GL_BASS, EN_GCLEAR);
        en_glen(EN_GL_CHORDS, 4);                /* (0.10.3) Chords and Keys: they sound, no NaN */
        en_grec(EN_GL_CHORDS, EN_GREC);
        en_glen(EN_GL_KEYS, 4);
        en_grec(EN_GL_KEYS, EN_GREC);
        run_n(B / 2u);
        en_gnote(EN_GL_CHORDS, 60, 100, 1);
        en_gnote(EN_GL_KEYS, 72, 100, 1);
        run_n(B);
        en_gnote(EN_GL_KEYS, 72, 0, 0);
        run_n(B);
        en_gnote(EN_GL_CHORDS, 60, 0, 0);
        run_n(2u * B + B / 2u);
        CHECK(en_g_state[EN_GL_CHORDS] == EN_GS_PLAY && en_g_n[EN_GL_CHORDS] == 1, "Groove: a chord looped (%d, %d)", en_g_state[EN_GL_CHORDS], en_g_n[EN_GL_CHORDS]);
        CHECK(en_g_state[EN_GL_KEYS] == EN_GS_PLAY && en_g_n[EN_GL_KEYS] == 1, "Groove: a key looped (%d, %d)", en_g_state[EN_GL_KEYS], en_g_n[EN_GL_KEYS]);
        {
            float pk = 0.0f;
            int bad = 0;
            uint32_t n = 4u * B;
            while (n) {
                uint32_t k = n > 256u ? 256u : n, j;
                en_render(gbuf, k, 2048);
                for (j = 0; j < 2u * k; j++) {
                    float a = fabsf((float)gbuf[j]);
                    if (a != a)
                        bad = 1;
                    pk = a > pk ? a : pk;
                }
                n -= k;
            }
            CHECK(!bad && pk > 1000.0f, "Groove: chords and keys heard (%f)", (double)pk);
        }
        {                                        /* (0.10.5) the Pad: the notes played, all of them, nothing added */
            int has[3] = {0, 0, 0}, j;
            en_set(P_TENSION, 90);
            en_gnote(EN_GL_CHORDS, 60, 100, 1);
            en_gnote(EN_GL_CHORDS, 63, 100, 1);
            en_gnote(EN_GL_CHORDS, 70, 100, 1);
            run_n(B / 4u);
            for (j = 0; j < 4; j++)
                has[0] |= en_chord[j] == 60, has[1] |= en_chord[j] == 63, has[2] |= en_chord[j] == 70;
            en_gnote(EN_GL_CHORDS, 60, 0, 0);
            en_gnote(EN_GL_CHORDS, 63, 0, 0);
            en_gnote(EN_GL_CHORDS, 70, 0, 0);
            en_set(P_TENSION, 0);
            CHECK(has[0] && has[1] && has[2], "Groove: the Pad holds C, Eb and Bb as played (%d %d %d %d)", en_chord[0], en_chord[1], en_chord[2], en_chord[3]);
        }
        en_grec(EN_GL_CHORDS, EN_GCLEAR);
        en_grec(EN_GL_KEYS, EN_GCLEAR);
        en_grec(EN_GL_DRUMS, EN_GCLEAR);
        {                                        /* (0.10.6) the synths: each heard, none silent or broken; the LFO */
            int w, bad = 0;
            float q, lv[4], lo = 1e9f, hi = 0.0f;
            run_n(2u * B);
            q = g_rms(B / 2u, &bad);
            run_n(6u * B);
            q = g_rms(B / 2u, &bad);
            en_gnote(EN_GL_BASS, 36, 100, 1);
            lv[0] = g_rms(B, &bad);
            en_gnote(EN_GL_BASS, 36, 0, 0);
            run_n(B);
            en_gnote(EN_GL_CHORDS, 60, 100, 1);
            en_gnote(EN_GL_CHORDS, 64, 100, 1);
            en_gnote(EN_GL_CHORDS, 67, 100, 1);
            run_n(B / 2u);
            lv[1] = g_rms(B, &bad);
            CHECK(lv[0] > 0.0f && lv[1] > 0.0f, "Groove: the bass and pad of their own (%.0f %.0f)", (double)lv[0], (double)lv[1]);
            en_gnote(EN_GL_CHORDS, 60, 0, 0);
            en_gnote(EN_GL_CHORDS, 64, 0, 0);
            en_gnote(EN_GL_CHORDS, 67, 0, 0);
            run_n(6u * B);
            for (w = 1; w <= 3; w++) {
                en_gset(EN_GL_BASS, 0, w);
                en_gnote(EN_GL_BASS, 36, 100, 1);
                lv[w] = g_rms(B, &bad);
                en_gnote(EN_GL_BASS, 36, 0, 0);
                run_n(B / 2u);
            }
            {                                    /* (0.10.11) the groove-box classics: each heard on the Keys lane, none
                                                  * broken; the Lead lane, its own sound and a synth */
                static const char *const NM[10] = {"", "Square", "PWM", "Whine", "Clav", "DX EP", "Wurli", "Brass", "Reese", "Choir"};
                float lw;
                int ok = 1;
                for (w = 1; w <= 9; w++) {
                    en_gset(EN_GL_KEYS, 0, w);
                    en_gnote(EN_GL_KEYS, 60, 100, 1);
                    en_gnote(EN_GL_KEYS, 67, 100, 1);
                    lw = g_rms(B / 2u, &bad);
                    en_gnote(EN_GL_KEYS, 60, 0, 0);
                    en_gnote(EN_GL_KEYS, 67, 0, 0);
                    run_n(B);
                    if (!(lw > 2.5f * q + 1000.0f) || lw > 4000000.0f) {
                        printf("  %s: %.0f\n", NM[w], (double)lw);
                        ok = 0;
                    }
                }
                en_gset(EN_GL_KEYS, 0, 0);
                CHECK(ok && !bad, "Groove: Square .. Choir each heard on Keys, none broken (quiet %.0f)", (double)q);
                en_gnote(EN_GL_LEAD, 72, 100, 1);
                lw = g_rms(B / 2u, &bad);
                en_gnote(EN_GL_LEAD, 72, 0, 0);
                run_n(B);
                en_gset(EN_GL_LEAD, 0, 3);
                en_gnote(EN_GL_LEAD, 72, 100, 1);
                lv[0] = g_rms(B / 2u, &bad);
                en_gnote(EN_GL_LEAD, 72, 0, 0);
                en_gset(EN_GL_LEAD, 0, 0);
                run_n(2u * B);
                CHECK(!bad && lw > 4.0f * q + 1000.0f && lv[0] > 4.0f * q + 1000.0f,
                      "Groove: the Lead lane heard, its own sound and the Whine (%.0f, %.0f)", (double)lw, (double)lv[0]);
            }
            en_gset(EN_GL_CHORDS, 0, 1);         /* a square pad, four notes */
            en_gnote(EN_GL_CHORDS, 60, 100, 1);
            en_gnote(EN_GL_CHORDS, 64, 100, 1);
            en_gnote(EN_GL_CHORDS, 67, 100, 1);
            en_gnote(EN_GL_CHORDS, 71, 100, 1);
            run_n(B / 2u);
            lv[0] = g_rms(B, &bad);
            CHECK(!bad && lv[1] > 4.0f * q + 1000.0f && lv[2] > 4.0f * q + 1000.0f && lv[3] > 4.0f * q + 1000.0f
                  && lv[0] > 4.0f * q + 1000.0f && lv[0] < 3000000.0f,
                  "Groove: Square, PWM, Whine bass and a square pad heard (%.0f %.0f %.0f %.0f, quiet %.0f)", (double)lv[1], (double)lv[2], (double)lv[3], (double)lv[0], (double)q);
            en_gset(EN_GL_CHORDS, 2, 5);         /* a square on Volume, every beat: it chops */
            en_gset(EN_GL_CHORDS, 4, 3);
            en_gset(EN_GL_CHORDS, 5, 1);
            en_gset(EN_GL_CHORDS, 3, 100);
            for (w = 0; w < 16; w++) {
                const float r = g_rms(B / 8u, &bad);
                lo = r < lo ? r : lo;
                hi = r > hi ? r : hi;
            }
            CHECK(!bad && hi > 2.5f * lo + 1000.0f, "Groove: the LFO on Volume chops the pad (%.0f .. %.0f)", (double)lo, (double)hi);
            en_gset(EN_GL_CHORDS, 5, 0);         /* on the Filter: it sweeps */
            en_gset(EN_GL_CHORDS, 4, 0);
            lo = 1e9f, hi = 0.0f;
            for (w = 0; w < 16; w++) {
                const float r = g_rms(B / 8u, &bad);
                lo = r < lo ? r : lo;
                hi = r > hi ? r : hi;
            }
            CHECK(!bad && hi > 1.5f * lo, "Groove: the LFO on the Filter sweeps the pad (%.0f .. %.0f)", (double)lo, (double)hi);
            en_gset(EN_GL_CHORDS, 3, 0);
            en_gnote(EN_GL_CHORDS, 60, 0, 0);
            en_gnote(EN_GL_CHORDS, 64, 0, 0);
            en_gnote(EN_GL_CHORDS, 67, 0, 0);
            en_gnote(EN_GL_CHORDS, 71, 0, 0);
            run_n(B);
            q = g_rms(B / 2u, &bad);
            en_gset(EN_GL_DRUMS, 5, 0);          /* the drums on a filter: a kick heard through it */
            en_gset(EN_GL_DRUMS, 3, 100);
            en_gnote(EN_GL_DRUMS, 0, 110, 1);
            lv[0] = g_rms(B / 4u, &bad);
            en_gset(EN_GL_DRUMS, 3, 0);
            en_gset(EN_GL_CHORDS, 0, 0);
            en_gset(EN_GL_BASS, 0, 0);
            CHECK(!bad && lv[0] > q, "Groove: the drums through their LFO's filter, still heard (%.0f, quiet %.0f)", (double)lv[0], (double)q);
        }
        en_set(P_TEMPO, 120);
        run_n(B / 4u);
        en_groove(0);
        run_n(B);
    }

    {   /* (0.10.14) PLAY's tape: stopping winds down (still playing a moment, then stopped); starting winds up. The
         * Filter (ENV) darkens the sound; Shuffle (LFO) shows as LFO's */
        int bad = 0;
        float lo, hi;
        en_play(1);
        run_n(44100u);
        en_play_tape(0);
        run_n(8820u);
        CHECK(en_playing && en_winding_down, "the tape: still winding down after 0.2 s (%d %d)", en_playing, en_winding_down);
        run_n(44100u);
        CHECK(!en_playing && !en_winding_down, "the tape: stopped after 1.2 s (%d)", en_playing);
        en_play_tape(1);
        run_n(4410u);
        CHECK(en_playing, "the tape: started again");
        run_n(44100u);
        hi = g_hf(22050u);
        en_fx(1u);
        run_n(66150u);
        lo = g_hf(22050u);
        CHECK(!bad && (en_fx_on & 1u) && lo < 0.5f * hi, "the Filter: on, the sound swept down (%.0f -> %.0f)", (double)hi, (double)lo);
        en_fx(0u);
        run_n(22050u);
        en_fx(2u);
        run_n(22050u);
        CHECK((en_fx_on & 2u) && !(en_fx_on & 8u), "Shuffle: on LFO's (%x)", en_fx_on);
        en_fx(0u);
        run_n(22050u);
    }
    {   /* (0.10.15) Groove's DJ knob: left darkens the whole groove, right thins it; Pump: the pad ducked at a kick;
         * a lane's Grit: no NaN, still heard */
        int bad = 0;
        float mid, dark, thin, a0, a1;
        en_groove(1);
        en_gnote(EN_GL_CHORDS, 60, 100, 1);
        en_gnote(EN_GL_CHORDS, 67, 100, 1);
        run_n(22050u);
        mid = g_hf(11025u);
        en_gset(0, 6, 10);                       /* (-40: a low-pass well down) */
        run_n(22050u);
        dark = g_hf(11025u);
        en_gset(0, 6, 95);                       /* (+45: a high-pass well up) */
        run_n(22050u);
        thin = g_rms(11025u, &bad);
        en_gset(0, 6, 50);
        run_n(22050u);
        a0 = g_rms(11025u, &bad);
        CHECK(!bad && dark < 0.5f * mid && thin < 0.7f * a0, "Groove's DJ knob: low-pass darkens (%.0f -> %.0f), high-pass thins (%.0f -> %.0f)",
              (double)mid, (double)dark, (double)a0, (double)thin);
        en_gset(0, 7, 100);
        en_set(P_PULSE, 0);                      /* (the kick unheard: it still pumps) */
        run_n(4410u);
        en_gnote(EN_GL_DRUMS, 0, 110, 1);
        run_n(441u);
        a1 = g_rms(2205u, &bad);
        run_n(22050u);
        a0 = g_rms(2205u, &bad);
        CHECK(!bad && a1 < 0.6f * a0, "Pump: the pad ducked at the kick (%.0f, after %.0f)", (double)a1, (double)a0);
        en_gset(0, 7, 0);
        en_set(P_PULSE, en_param_info(P_PULSE)->def);
        en_gset(EN_GL_CHORDS, 10, 100);
        run_n(11025u);
        a1 = g_rms(11025u, &bad);
        en_gset(EN_GL_CHORDS, 10, 0);
        CHECK(!bad && a1 > 1000.0f, "a lane's Grit: heard, unbroken (%.0f)", (double)a1);
        en_gnote(EN_GL_CHORDS, 60, 0, 0);
        en_gnote(EN_GL_CHORDS, 67, 0, 0);
        run_n(4u * 44100u);
        {                                        /* (0.10.19) a lane's Space and Echo: a short bass note leaves a tail
                                                  * with them up, well over both at 0 */
            float t[3];
            int k;
            en_gset(EN_GL_BASS, 0, 1);
            for (k = 0; k < 3; k++) {
                en_gset(EN_GL_BASS, 8, k == 1 ? 100 : 0);
                en_gset(EN_GL_BASS, 9, k == 2 ? 100 : 0);
                run_n(2205u);
                en_gnote(EN_GL_BASS, 43, 110, 1);
                run_n(4410u);
                en_gnote(EN_GL_BASS, 43, 0, 0);
                run_n(26460u);
                t[k] = g_rms(44100u, &bad);
                run_n(5u * 44100u);
            }
            en_gset(EN_GL_BASS, 8, 50);
            en_gset(EN_GL_BASS, 9, 50);
            en_gset(EN_GL_BASS, 0, 0);
            CHECK(!bad && t[1] > 2.0f * t[0] + 300.0f && t[2] > 2.0f * t[0] + 300.0f,
                  "a lane's Echo and Space: tails (%.0f, %.0f), well over both at 0 (%.0f)", (double)t[1], (double)t[2], (double)t[0]);
        }
        en_groove(0);
        run_n(22050u);
    }
    /* stop: the tails die away */
    for (i = 0; i < P_NPARAMS; i++)
        en_set(i, en_param_info(i)->def);
    en_play(0);
    run(40.0f);
    peak = 0.0f;
    run(1.0f);
    CHECK(peak < 0.01f, "quiet after stopping (%f)", (double)peak);
    CHECK(midi_count > 50u, "MIDI out (%u)", midi_count);

    printf(fails ? "amb: %d FAILED\n" : "amb: ok\n", fails);
    return fails != 0;
}
