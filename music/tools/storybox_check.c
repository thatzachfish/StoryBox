/* storybox_check.c - the full instrument check: every StoryBox sound played through Groove mode and recorded.
   Normally run by music/tools/check.sh. By hand, from the StoryBox repo root (base/ submodule initialised):
     gcc -O2 -std=gnu99 -DEN_HOST -Iapp/dsp -Ibase/include -o check PATH/storybox_check.c app/dsp/amb.c -lm
     ./check OUTDIR          -> OUTDIR/wet/NN_family_Name.wav (a little reverb, for ears) and OUTDIR/dry/... (for timbre.py)
   Every melodic clip: a phrase in D dorian at 90 BPM, then a held C4 (C2 for basses) starting at HOLD_AT seconds.
   Kits: two bars of boom bap (kick, snare, hats), then each of the 11 drum sounds once.
   Prints a manifest line per clip: file, family, name, hold time. */
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include "amb.h"

void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }

static int32_t buf[2 * 256];
static FILE *fo;
static long frames;
static void hdr(FILE *f, long n)
{
    uint32_t d = (uint32_t)n * 4, r = d + 36, sr = 44100, br = sr * 4, s16 = 16;
    uint16_t a = 1, c = 2, ba = 4, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&r, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&s16, 4, 1, f);
    fwrite(&a, 2, 1, f); fwrite(&c, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f);
    fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&d, 4, 1, f);
}
static void run(float secs)
{
    int b, j, nb = (int)(secs * 44100.0f / 256.0f + 0.5f);
    for (b = 0; b < nb; b++) {
        en_render(buf, 256, 2048);
        for (j = 0; j < 512; j++) {
            float x = (float)buf[j] / 8388608.0f * 32767.0f;
            int16_t s = (int16_t)(x > 32767.0f ? 32767 : x < -32768.0f ? -32768 : x);
            fwrite(&s, 2, 1, fo);
        }
        frames += 256;
    }
}
static float T = 60.0f / 90.0f;                 /* a beat at 90 BPM */
static void nt(int lane, int n, int vel, float beats, float gap)
{
    en_gnote(lane, n, vel, 1); run(beats * T * (1.0f - gap)); en_gnote(lane, n, vel, 0); run(beats * T * gap);
}
static void chord(int lane, const int *c, int k, int vel, float beats)
{
    int i;
    for (i = 0; i < k; i++) en_gnote(lane, c[i], vel - 6 * i, 1);
    run(beats * T * 0.95f);
    for (i = 0; i < k; i++) en_gnote(lane, c[i], 0, 0);
    run(beats * T * 0.05f);
}
static float clock_now(void) { return (float)frames / 44100.0f; }

enum { F_LEAD, F_MEL, F_SYNTH, F_PAD, F_BASS, F_KIT };
static const char *FAM[] = {"lead", "melody", "synth", "pad", "bass", "kit"};
static const char *SYNTH[] = {"", "Square", "PWM", "Whine", "Clav", "DX EP", "Wurli", "Brass", "Reese", "Choir"};
static const char *PADS[] = {"Rhodes", "Voices", "Strings", "Organ", "Horns"};
static const char *BASSES[] = {"Round", "Upright", "Synth", "Sub", "Acid", "Thump"};
/* (0.10.22, brief 001) the five kits, Groove choosing its own: EN_KIT_NAME */

static void clip(const char *dir, int idx, int fam, int v, const char *name, int wet)
{
    char path[512], nm[64];
    int i;
    float hold = -1;
    snprintf(nm, sizeof nm, "%s", name);
    for (i = 0; nm[i]; i++) if (nm[i] == ' ') nm[i] = '_';
    snprintf(path, sizeof path, "%s/%02d_%s_%s.wav", dir, idx, FAM[fam], nm);
    fo = fopen(path, "wb"); frames = 0; hdr(fo, 0);
    en_init();
    if (getenv("SB_PRESENCE")) en_presence(atoi(getenv("SB_PRESENCE")));   /* (brief 002: 0 Warm, 1 Natural, 2 Present) */
    en_set(P_TEMPO, 90); en_set(P_ROOT, 2); en_set(P_ECHO, 0); en_set(P_MECHO, 0);
    en_set(P_REVERB, wet ? 40 : 0);
    en_set(P_LGLIDE, 0); en_set(P_GLIDE, 0);
    en_groove(1);
    run(0.1f);
    {
        int lane = fam == F_LEAD ? EN_GL_LEAD : fam == F_PAD ? EN_GL_CHORDS : fam == F_BASS ? EN_GL_BASS
                 : fam == F_KIT ? EN_GL_DRUMS : EN_GL_KEYS;
        if (fam == F_LEAD) en_set(P_LSOUND, v);
        if (fam == F_MEL) { en_set(P_MSOUND, v); en_gset(EN_GL_KEYS, 0, 0); }
        if (fam == F_SYNTH) en_gset(EN_GL_KEYS, 0, v);
        if (fam == F_PAD) en_set(P_PADTONE, v);
        if (fam == F_BASS) en_set(P_BSOUND, v);
        if (fam == F_KIT) en_gset(EN_GL_DRUMS, 12, v);
        run(0.2f);
        if (fam == F_LEAD || fam == F_MEL || fam == F_SYNTH) {
            static const int ph[] = {62, 65, 69, 72, 70, 69, 67, 65, 64, 65, 62};
            static const float ln[] = {.5f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, 1, 1, 2};
            for (i = 0; i < 11; i++) nt(lane, ph[i], 80 + (i % 2 ? -12 : 6), ln[i], 0.12f);
            run(0.6f);
            hold = clock_now(); nt(lane, 60, 90, 3, 0.02f); run(1.8f);
        } else if (fam == F_PAD) {
            static const int c1[] = {53, 57, 60, 64}, c2[] = {53, 57, 59, 64}, c3[] = {52, 55, 59, 62}, c4[] = {55, 58, 62, 65};
            chord(lane, c1, 4, 85, 3); chord(lane, c2, 4, 85, 3); chord(lane, c3, 4, 85, 3); chord(lane, c4, 4, 85, 3);
            run(1.0f);
            hold = clock_now(); nt(lane, 60, 90, 4, 0.02f); run(2.0f);
        } else if (fam == F_BASS) {
            static const int bl[] = {38, 38, 41, 43, 43, 45, 48, 45};
            static const float bd[] = {1.5f, .5f, 1, 1, 1.5f, .5f, .5f, 1.5f};
            for (i = 0; i < 8; i++) nt(lane, bl[i], 95 + (i % 2 ? -15 : 5), bd[i], 0.15f);
            run(0.6f);
            hold = clock_now(); nt(lane, 36, 100, 3, 0.02f); run(1.5f);
        } else {
            static const char *K = "x.....x...x.....", *S = "....x.......x...", *H = "x.x.x.x.x.xxx.x.";
            int bar, s;
            for (bar = 0; bar < 2; bar++)
                for (s = 0; s < 16; s++) {
                    if (K[s] == 'x') en_gnote(lane, 0, 115, 1);
                    if (S[s] == 'x') en_gnote(lane, 1, 110, 1);
                    if (H[s] == 'x') en_gnote(lane, 2, s % 4 ? 60 : 90, 1);
                    if (bar == 1 && s == 14) en_gnote(lane, 3, 80, 1);
                    run(T / 4);
                }
            run(0.5f);
            hold = clock_now();
            for (i = 0; i < 11; i++) { en_gnote(lane, i, 105, 1); run(0.55f); }
            run(1.0f);
        }
    }
    fflush(fo); fseek(fo, 0, SEEK_SET); hdr(fo, frames); fclose(fo);
    if (!wet) printf("%s\t%s\t%s\t%.2f\n", path, FAM[fam], name, hold);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "check";
    char d[2][512];
    int w, i, idx;
    snprintf(d[0], 512, "%s/dry", out); snprintf(d[1], 512, "%s/wet", out);
    mkdir(out, 0755); mkdir(d[0], 0755); mkdir(d[1], 0755);
    for (w = 0; w < 2; w++) {
        idx = 1;
        for (i = 0; i < EN_NLEAD; i++) clip(d[w], idx++, F_LEAD, i, EN_LEAD_NAME[i], w);
        for (i = 0; i < EN_NMEL; i++) clip(d[w], idx++, F_MEL, i, EN_MEL_NAME[i], w);
        for (i = 0; i < 5; i++) clip(d[w], idx++, F_PAD, i, PADS[i], w);
        for (i = 0; i < 6; i++) clip(d[w], idx++, F_BASS, i, BASSES[i], w);
        for (i = 0; i < EN_NKIT; i++) clip(d[w], idx++, F_KIT, i, EN_KIT_NAME[i], w);
        for (i = 1; i < 10; i++) clip(d[w], idx++, F_SYNTH, i, SYNTH[i], w);
    }
    return 0;
}
