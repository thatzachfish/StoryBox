/* (0.10.21) The second core's job (the Lead, and its Groove lane's synth and effects) shares nothing with the rest of
 * the render: the sound is the same to the bit whether it runs on one core, before the first core's share, or after
 * it (a real second core runs it beside: any order). Each way in its own process, so each starts the same */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "amb.h"

static uint32_t midi_n;
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2) { midi_n += st + d1 + d2; }

static void (*job_fn)(uint32_t);
static uint32_t job_arg;
static int run_now(void (*fn)(uint32_t), uint32_t arg) { fn(arg); return 1; }     /* before the first core's share */
static int run_later(void (*fn)(uint32_t), uint32_t arg) { job_fn = fn, job_arg = arg; return 1; }
static int wait_now(void) { return 0; }
static int wait_later(void) { job_fn(job_arg); return 0; }                         /* after it */

static uint64_t play(int how)
{
    static int32_t buf[512];
    uint64_t h = 1469598103934665603ull;
    int b, i, s;
    en_init();
    if (how == 1)
        en_cpu2(run_now, wait_now);
    else if (how == 2)
        en_cpu2(run_later, wait_later);
    en_set(P_MIDI, 1);
    en_play(1);
    for (s = 0; s < 2; s++) {                     /* the story with the Lead (a flute, then a bowed string), then Groove */
        if (s == 1) {
            en_groove(1);
            en_gset(EN_GL_LEAD, 0, 7);           /* the Lead lane's Brass, with its Echo, Space and Grit up */
            en_gset(EN_GL_LEAD, 8, 90);
            en_gset(EN_GL_LEAD, 9, 80);
            en_gset(EN_GL_LEAD, 10, 40);
        }
        for (b = 0; b < 700; b++) {
            if (b % 60 == 0) {
                if (s == 0) {
                    en_set(P_LSOUND, b < 350 ? 2 : 5);
                    en_lead_on(72 + b % 7, 100);
                } else {
                    en_gnote(EN_GL_LEAD, 72 + b % 7, 100, 1);
                    en_gnote(EN_GL_KEYS, 60 + b % 5, 90, 1);
                }
            }
            if (b % 60 == 40) {
                if (s == 0)
                    en_lead_off(72 + (b - 40) % 7);
                else {
                    en_gnote(EN_GL_LEAD, 72 + (b - 40) % 7, 0, 0);
                    en_gnote(EN_GL_KEYS, 60 + (b - 40) % 5, 0, 0);
                }
            }
            en_render(buf, 256, 4096);
            for (i = 0; i < 512; i++)
                h = (h ^ (uint32_t)buf[i]) * 1099511628211ull;
        }
    }
    return h ^ midi_n;
}

int main(void)
{
    uint64_t h[3];
    int k, fails = 0, fd[2];
    for (k = 0; k < 3; k++) {
        pid_t p;
        if (pipe(fd))
            return 2;
        p = fork();
        if (p == 0) {
            uint64_t v = play(k);
            if (write(fd[1], &v, sizeof v) != (ssize_t)sizeof v)
                _exit(2);
            _exit(0);
        }
        close(fd[1]);
        if (read(fd[0], &h[k], sizeof h[k]) != (ssize_t)sizeof h[k])
            return 2;
        close(fd[0]);
        waitpid(p, 0, 0);
    }
    for (k = 1; k < 3; k++)
        if (h[k] != h[0]) {
            printf("FAIL: the second core's job %s the rest: not the same sound (%016llx, one core %016llx)\n",
                   k == 1 ? "before" : "after", (unsigned long long)h[k], (unsigned long long)h[0]);
            fails++;
        }
    printf(fails ? "cpu2: %d FAILED\n" : "cpu2: ok (the Lead on its own core: the same to the bit, either order)\n", fails);
    return fails != 0;
}
