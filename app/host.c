/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* AMB-1 in fm1-base's host simulator (host/plat_host.c, which includes app.c and so this): AMB-1's checks for
 * "expect", its command, a reboot and the screen reader's dump.
 *
 * AMB-1's checks: playing frozen view piece pool dirty sixteenths ext pad_level bass_level chordroot chordN loopnotes
 * parN battery (fm1-base's own: store_writes clocks_out midi_out peak_db_max peak_db_min). Its commands: storeamb
 * (an AMB-1 project where StoryBox keeps its own: not read); battery N (the
 * battery read as N, plat.h's plat_battery: -1..4; "battery off" the simulator's own, full). */

int app_expect(const char *what, int *got)
{
    int g;
    if (!strcmp(what, "playing"))
        g = en_playing;
    else if (!strcmp(what, "gstate"))            /* (0.10) Groove's Drums lane: 0 empty, 1 playing, 2 rec, 3 overdub */
        g = en_g_state[EN_GL_DRUMS];
    else if (!strcmp(what, "gnotes"))            /* its notes */
        g = en_g_n[EN_GL_DRUMS];
    else if (!strcmp(what, "gbeats"))            /* its length, beats */
        g = en_g_len[EN_GL_DRUMS] / EN_GPPQ;
    else if (!strcmp(what, "tempo"))             /* (0.10.5) the tempo the engine is at */
        g = en_g_tempo();
    else if (!strcmp(what, "bstate"))            /* (0.10.3) the Bass lane's state, its notes */
        g = en_g_state[EN_GL_BASS];
    else if (!strcmp(what, "bnotes"))
        g = en_g_n[EN_GL_BASS];
    else if (!strcmp(what, "gmute"))             /* it is out */
        g = en_g_mute[EN_GL_DRUMS];
    else if (!strcmp(what, "groove"))            /* Groove on */
        g = en_g_on;
    else if (!strcmp(what, "frozen"))
        g = en_frozen;
    else if (!strcmp(what, "view"))
        g = ui.view;
    else if (!strcmp(what, "piece"))
        g = proj.piece;
    else if (!strcmp(what, "pool"))               /* the scale, relative to the root (hex ok) */
        g = proj.pool;
    else if (!strcmp(what, "fx"))                 /* StoryBox: the punch-ins heard (bit FX_*) */
        g = en_fx_on;
    else if (!strcmp(what, "bd"))                 /* StoryBox: the breakdown (0 off, 1 down, 2 coming back) */
        g = en_bd;
    else if (!strcmp(what, "answered"))           /* StoryBox 0.6: the answer's notes, started and let go */
        g = en_ans_w;
    else if (!strcmp(what, "answer"))             /* the Answer setting */
        g = proj.answer;
    else if (!strcmp(what, "btout"))              /* the sound to the speaker (1) or the FM-1 (0) */
#if FM1B_BT_AUDIO
        g = plat_bta_out_device();
#else
        g = 0;
#endif
    else if (!strcmp(what, "dark"))               /* StoryBox: the screen dark (the sleep timer's) */
        g = ui.dark;
    else if (!strcmp(what, "mutes"))              /* the layers muted, then soloed << 4 */
        g = ui.mutes | ui.solos << 4;
    else if (!strcmp(what, "battery"))
        g = batt();
    else if (!strcmp(what, "dirty"))
        g = ui.dirty;
    else if (!strcmp(what, "sixteenths"))
        g = (int)en_bars;
    else if (!strcmp(what, "ext"))
        g = en_ext;
    else if (!strcmp(what, "pad_level"))
        g = (int)(en_pad_level * 100.0f);
    else if (!strcmp(what, "bass_level"))
        g = (int)(en_bass_level * 100.0f);
    else if (!strcmp(what, "chordroot"))
        g = en_chord_root;
    else if (!strncmp(what, "chord", 5))          /* chordN: pad voice N's note */
        g = en_chord[atoi(what + 5) & 3];
    else if (!strcmp(what, "loopnotes")) {        /* the notes in all the loops */
        int l, i;
        g = 0;
        for (l = 0; l < EN_NLOOP; l++)
            for (i = 0; i < EN_LOOP_MAX; i++)
                g += en_loop_note[l][i] >= 0;
    } else if (!strncmp(what, "par", 3))          /* parN: parameter N (amb.h P_*) */
        g = proj.par[atoi(what + 3)];
    else
        return 0;
    *got = g;
    return 1;
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "battery")) {               /* battery N: plat_battery as N (-1..4), "battery off" its own */
        batt_host = (int8_t)(strcmp(a, "off") ? atoi(a) : -2);
        return 1;
    }
    if (!strcmp(cmd, "storeamb")) {              /* storeamb: an AMB-1 project ("ENO1") where StoryBox keeps its own */
        static uint32_t o[64];
        memset(o, 0x11, sizeof o);
        o[0] = 0x314F4E45u;
        o[1] = 4u;
        plat_store_save(OBJ_PROJ, o, sizeof o);
        return 1;
    }
    return 0;
}

void app_host_reboot(void) { memset(&proj, 0, sizeof proj); }

void app_speak_dump(void) { speak_dump(); }
