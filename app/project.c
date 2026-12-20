/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* AMB-1 project: one flash object (OBJ_PROJ). A project of another format, or none, gives the
 * defaults. Part of the unity build, after app.h.
 *
 * The pieces (their recipes are the engine's, en_piece): each keeps its own settings as you leave it;
 * Tune and MIDI out are global. */
project_t proj;

const char *piece_name(int i) { return en_piece_name(i); }

/* the player's, not an act's: Tune, MIDI out and Energy always; Root and the lead within a story (a story brings its own) */
static int story_par(int p) { return p == P_ROOT || (p >= P_LSOUND && p <= P_LOCT) || (p >= P_OSLEVEL && p <= P_OSTONE); }
static int global_par(int p)
{
    return p == P_TUNE || p == P_MIDI || p == P_ENERGY || (p >= P_RVLEN && p <= P_SCMIX) || (p >= P_HVSHIM && p <= P_SCSPREAD) ||
           story_par(p);
}   /* the player's */

int proj_hold_keep;                              /* a transition is under way: proj.par is between two acts */

static void recipe(int i, slot_t *s)
{
    int16_t par[P_NPARAMS];
    int p;
    en_piece(i, par, &s->pool);
    for (p = 0; p < P_NPARAMS; p++)
        s->par[p] = (int8_t)par[p];
}

static void take(const slot_t *s)                /* a piece's settings into play, the globals kept */
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        if (!global_par(p))
            proj.par[p] = s->par[p];
    proj.pool = s->pool;
}

static void keep(void)                           /* the piece playing, into its slot */
{
    int p;
    if (proj_hold_keep)
        return;
    for (p = 0; p < P_NPARAMS; p++) {
        proj.slot[proj.piece].par[p] = (int8_t)proj.par[p];
        if (p >= P_OSLEVEL && p <= P_OSTONE) {   /* (0.8) the one-shots': the story's, in each of its acts */
            int a, s0 = proj.piece / EN_NACT * EN_NACT;
            for (a = 0; a < EN_NACT; a++)
                proj.slot[s0 + a].par[p] = (int8_t)proj.par[p];
        }
    }
    proj.slot[proj.piece].pool = proj.pool;
}

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < NPIECES; i++)
        recipe(i, &proj.slot[i]);
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = en_param_info(i)->def;
    take(&proj.slot[0]);
    proj.leds = 1;
    proj.wander = 51;                   /* (0.8.3: Pre-show's, about a minute an act) */
    proj.fade = 4;                       /* (0.8: 5 s; 0.8.14: a step a detent, 4 is 5 s) */
    proj.recipes = 12;
}

static int pool_ok(uint32_t p)                   /* the root and at least two more notes */
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return (p & 1u) && !(p >> 12) && n >= 3;
}

static int pars_ok(const int16_t *par)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++) {
        const en_param_t *p = en_param_info(i);
        if (par[i] < p->lo || par[i] > p->hi)
            return 0;
    }
    return 1;
}
static int slot_ok(const slot_t *s)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++) {
        const en_param_t *p = en_param_info(i);
        if (s->par[i] < p->lo || s->par[i] > p->hi)
            return 0;
    }
    return pool_ok(s->pool);
}

static void clamp_pars(void)                    /* (0.5) a value out of range (a sound since removed: the lead's banjo)
                                                  * brought into it, not the whole project refused */
{
    int i, p;
    for (p = 0; p < P_NPARAMS; p++) {
        const en_param_t *e = en_param_info(p);
        if (proj.par[p] < e->lo)
            proj.par[p] = (int16_t)e->lo;
        if (proj.par[p] > e->hi)
            proj.par[p] = (int16_t)e->hi;
        for (i = 0; i < NPIECES; i++) {
            if (proj.slot[i].par[p] < e->lo)
                proj.slot[i].par[p] = (int8_t)e->lo;
            if (proj.slot[i].par[p] > e->hi)
                proj.slot[i].par[p] = (int8_t)e->hi;
        }
    }
}

const uint8_t proj_fade_s[NFADE] = {1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 50, 60, 75, 90, 105, 120};

static void recipes_update(void)                /* (0.7) a saved act still on a kit its recipe changed: the new one */
{
    static const struct { uint8_t piece, was; } KIT_WAS[] = {
        {0, 1}, {1, 1}, {2, 1}, {3, 1},            /* Pre-show: the backbeat, now Lounge (Lights Down brushed) */
        {33, 1}, {34, 1},                          /* Post Show's Encore, Stage Door: the backbeat, now Bright */
        {32, 2},                                   /* and its Bows: the brushes, now Bright */
    };
    unsigned i;
    if (proj.recipes < 5) {                      /* (3, 0.7: Deep Forest's place is Fast and Slow's: its acts from their
                                                  * recipes; 4, 0.7.2: again, once: Zach's FM-1 still had Deep Forest's
                                                  * D in them; 5, 0.7.3: at 95 bpm, Dream brighter) */
        for (i = 4u * EN_NACT; i < 5u * EN_NACT; i++)
            recipe((int)i, &proj.slot[i]);
        if (proj.piece / EN_NACT == 4)
            take(&proj.slot[proj.piece]);
        if (proj.recipes < 3) {
            proj.par[P_RVLEN] = 0;               /* (and Reverse's Length is Harmony's Interval: a fifth) */
            proj.par[P_RVMIX] = 60;
        }
    }
    if (proj.recipes < 6) {                      /* (6, 0.8.3: the house music, Pre-show, Intermission, Post Show, more
                                                  * Evolve and Freedom: 20 more each, as saved) */
        static const uint8_t HOUSE[3] = {0, 7, 8};
        int h, a;
        for (h = 0; h < 3; h++)
            for (a = 0; a < EN_NACT; a++) {
                int8_t *v = proj.slot[HOUSE[h] * EN_NACT + a].par;
                v[P_EVOLVE] = (int8_t)(v[P_EVOLVE] + 20 > 85 ? (v[P_EVOLVE] > 85 ? v[P_EVOLVE] : 85) : v[P_EVOLVE] + 20);
                if (v[P_FREEDOM] < 100)
                    v[P_FREEDOM] = (int8_t)(v[P_FREEDOM] + 20 > 75 ? (v[P_FREEDOM] > 75 ? v[P_FREEDOM] : 75) : v[P_FREEDOM] + 20);
            }
        if (proj.piece / EN_NACT == 0 || proj.piece / EN_NACT == 7 || proj.piece / EN_NACT == 8)
            take(&proj.slot[proj.piece]);
    }
    if (proj.recipes < 7) {                      /* (7, 0.8.7: the lead quieter, 40, everywhere) */
        int i;
        for (i = 0; i < NPIECES; i++)
            proj.slot[i].par[P_LLEVEL] = 40;
        proj.par[P_LLEVEL] = 40;
        proj.slot[6 * EN_NACT].par[P_MSOUND] = MEL_SLIDE;   /* (and Fly's Entry on the slide guitar) */
    }
    if (proj.recipes < 8) {                      /* (8, 0.8.8: Fly's Approach and Devour swap their music, the names
                                                  * staying: Approach's music suits Devour) */
        slot_t t = proj.slot[6 * EN_NACT + 1];
        proj.slot[6 * EN_NACT + 1] = proj.slot[6 * EN_NACT + 2];
        proj.slot[6 * EN_NACT + 2] = t;
        if (proj.piece == 6 * EN_NACT + 1 || proj.piece == 6 * EN_NACT + 2)
            take(&proj.slot[proj.piece]);
    }
    if (proj.recipes < 9) {                      /* (9, 0.8.14: Fade a step a detent from 1 s; Harmony's thirds before its
                                                  * fifth; ARP Throw / Cloud and SEQ Glitch / Shuffle in Filter's and
                                                  * Sparkle's places, their knobs their defaults; Lighthouse acid house,
                                                  * Riebeck hip hop, from their recipes) */
        static const uint8_t NEWP[8] = {P_FLCUT, P_FLRES, P_FLSWEEP, P_FLTYPE, P_SCSIZE, P_SCMIX, P_SCPITCH, P_SCSPREAD};
        float f = (float)(proj.fade > 100 ? 100 : proj.fade) * 0.01f, sec = 5.0f + 115.0f * f * f, bd = 1e9f;
        int j, s, q;
        for (j = 0; j < NFADE; j++) {
            float d = (float)proj_fade_s[j] - sec;
            d = d < 0.0f ? -d : d;
            if (d < bd)
                bd = d, proj.fade = (uint8_t)j;
        }
        for (s = -1; s < NPIECES; s++) {
            int16_t v;
            if (s < 0) {
                v = proj.par[P_RVLEN];
                proj.par[P_RVLEN] = (int16_t)(v < 0 ? 1 : v > 2 ? 3 : v + 1);
                for (q = 0; q < 8; q++)
                    proj.par[NEWP[q]] = (int16_t)en_param_info(NEWP[q])->def;
            } else {
                v = proj.slot[s].par[P_RVLEN];
                proj.slot[s].par[P_RVLEN] = (int8_t)(v < 0 ? 1 : v > 2 ? 3 : v + 1);
                for (q = 0; q < 8; q++)
                    proj.slot[s].par[NEWP[q]] = (int8_t)en_param_info(NEWP[q])->def;
            }
        }
        for (s = 0; s < EN_NACT; s++) {
            recipe(2 * EN_NACT + s, &proj.slot[2 * EN_NACT + s]);
            recipe(9 * EN_NACT + s, &proj.slot[9 * EN_NACT + s]);
        }
        if (proj.piece / EN_NACT == 2 || proj.piece / EN_NACT == 9)
            take(&proj.slot[proj.piece]);
    }
    if (proj.recipes < 12) {                     /* (12, 0.9: Rooftop, Palm Wine and Intermission rebuilt round the new sounds
                                                  * (Thump, Boom bap, Horns): from their recipes) */
        static const uint8_t ST[3] = {2, 7, 9};
        int s, k;
        for (k = 0; k < 3; k++) {
            for (s = 0; s < EN_NACT; s++)
                recipe(ST[k] * EN_NACT + s, &proj.slot[ST[k] * EN_NACT + s]);
            if (proj.piece / EN_NACT == ST[k])
                take(&proj.slot[proj.piece]);
        }
    }
    if (proj.recipes < 11) {                     /* (11, 0.8.20: Palm Wine in Warehouse's place, from its recipe) */
        int s;
        for (s = 0; s < EN_NACT; s++)
            recipe(2 * EN_NACT + s, &proj.slot[2 * EN_NACT + s]);
        if (proj.piece / EN_NACT == 2)
            take(&proj.slot[proj.piece]);
    }
    if (proj.recipes < 10) {                     /* (10, 0.8.16: Tape Stop in Repeat's place: its knobs their defaults) */
        static const uint8_t TSP[4] = {P_STRATE, P_STMIX, P_STLEN, P_STPITCH};
        int s, q;
        for (q = 0; q < 4; q++) {
            proj.par[TSP[q]] = (int16_t)en_param_info(TSP[q])->def;
            for (s = 0; s < NPIECES; s++)
                proj.slot[s].par[TSP[q]] = (int8_t)en_param_info(TSP[q])->def;
        }
    }
    if (proj.recipes >= 2) {                     /* (1: 0.6.3's kits; 2: and Bows) */
        proj.recipes = 12;
        return;
    }
    for (i = 0; i < sizeof KIT_WAS / sizeof KIT_WAS[0]; i++) {
        slot_t r;
        int pc = KIT_WAS[i].piece;
        if (pc >= NPIECES || proj.slot[pc].par[P_KIT] != KIT_WAS[i].was)
            continue;
        recipe(pc, &r);
        proj.slot[pc].par[P_KIT] = r.par[P_KIT];
        if (pc == proj.piece)
            proj.par[P_KIT] = r.par[P_KIT];
    }
    proj.recipes = 12;
}

static int project_valid(void)                  /* an older format: the recipes again */
{
    int i;
    if (proj.magic == PROJ_MAGIC && proj.format == PROJ_FORMAT) {
        clamp_pars();
        recipes_update();
        proj.bt_off = proj.bt_off != 0;          /* (0.6's settings, in bytes kept spare before) */
        if (proj.answer > 100)
            proj.answer = 100;
        if (proj.sky > 4)
            proj.sky = 0;
        if (proj.ctrl > 16)
            proj.ctrl = 0;
        for (i = 0; i < 3; i++)                  /* (0.10.31) */
            if (proj.nature[i] > 100)
                proj.nature[i] = 0;
    }
    if (proj.magic != PROJ_MAGIC || !pool_ok(proj.pool) || !pars_ok(proj.par))
        return 0;
    if (proj.format != PROJ_FORMAT || proj.piece >= NPIECES || proj.vibe > 1 || proj.wander > 100 || proj.fade > 100)
        return 0;
    for (i = 0; i < NPIECES; i++)
        if (!slot_ok(&proj.slot[i]))
            return 0;
    return 1;
}

/* 0.3's project (format 7): 49 values a piece, as int16, 32 pieces (eight stories) */
#define P7 49
#define N7 32
typedef struct {
    int16_t par[P7];
    uint16_t pool;
} slot7_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[P7];
    uint16_t pool;
    uint8_t leds, piece, vibe, wander, fade, rsv0[3];
    slot7_t slot[N7];
    uint8_t rsv[16];
} project7_t;

static int from7(const project7_t *o)            /* 0.3's: its pieces kept (Fly's acts, reworked, from their recipes),
                                                  * the new values and Post Show's from theirs */
{
    int i, p;
    project_defaults();
    for (p = 0; p < P7; p++)
        proj.par[p] = o->par[p];
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < N7 ? o->piece : 0;
    proj.wander = o->wander;
    proj.fade = o->fade;
    proj.recipes = 8;                            /* (0.8.14: the old Fade, and the rest of 9's, brought in) */
    for (i = 0; i < N7; i++) {
        if (i / EN_NACT == 6)                    /* (Fly: 0.4 reworks it) */
            continue;
        for (p = 0; p < P7; p++)
            proj.slot[i].par[p] = (int8_t)o->slot[i].par[p];
        proj.slot[i].pool = o->slot[i].pool;
    }
    for (p = P7; p < P_NPARAMS; p++)             /* the new values: the piece's own */
        proj.par[p] = proj.slot[proj.piece].par[p];
    return project_valid() ? 0 : -1;
}

/* 0.7's project (format 8): 53 values a piece, as now otherwise */
#define P8 53
typedef struct {
    int8_t par[P8];
    uint16_t pool;
} slot8_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[P8];
    uint16_t pool;
    uint8_t leds, piece, vibe, wander, fade, bt_off, answer, recipes;
    slot8_t slot[NPIECES];
    uint8_t bt_range;
    uint8_t rsv[15];
} project8_t;

static int from8(const project8_t *o)            /* 0.7's: everything kept, the new values (0.8's) their defaults */
{
    int i, p;
    project_defaults();
    for (p = 0; p < P8; p++)
        proj.par[p] = o->par[p];
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    proj.wander = o->wander;
    proj.fade = o->fade;
    proj.bt_off = o->bt_off;
    proj.recipes = o->recipes;
    proj.bt_range = o->bt_range;
    for (i = 0; i < NPIECES; i++) {
        for (p = 0; p < P8; p++)
            proj.slot[i].par[p] = o->slot[i].par[p];
        proj.slot[i].pool = o->slot[i].pool;
    }
    if (!project_valid())                        /* (clamped, the recipes' changes brought in) */
        return -1;
    proj.piece = 0;
    proj.answer = 0;
    proj.par[P_ENERGY] = 50;
    proj.wander = 51;
    take(&proj.slot[0]);
    return 0;
}

int project_load(void)
{
    union pl_u {
        project_t p;
        project7_t p7;
        project8_t p8;
    } *const bp = (union pl_u *)en_boot_scratch(sizeof(union pl_u));   /* (0.10.28) power-on only: in the reverb's
                                                  * memory, lent before the sound starts (app_init: en_boot_done) */
#define buf (*bp)
    int n;
    if (!bp) {
        project_defaults();
        return -1;
    }
    memset(&buf, 0, sizeof buf);
    n = plat_store_load(OBJ_PROJ, &buf, sizeof buf);
    if (n >= 8 && buf.p.magic == PROJ_MAGIC && buf.p.format == 7u && n >= (int)sizeof(project7_t) - 16) {
        if (from7(&buf.p7) == 0)
            return 0;
        project_defaults();
        return -1;
    }
    if (n >= 8 && buf.p.magic == PROJ_MAGIC && buf.p.format == 8u && n >= (int)sizeof(project8_t)) {
        if (from8(&buf.p8) == 0)
            return 0;
        project_defaults();
        return -1;
    }
    proj = buf.p;
    if (n >= 8 && project_valid()) {
        proj.piece = 0;                          /* (0.6.10) every start on Pre-show's Doors, not the act last played */
        proj.answer = 0;                         /* (0.7) and the Answer off */
        proj.par[P_ENERGY] = 50;                 /* (0.7.3) and Energy in the middle */
        proj.wander = 51;                        /* (0.8.3) and Pre-show's Wander: about a minute an act */
        take(&proj.slot[0]);
        return 0;
    }
    project_defaults();
    return -1;
}
#undef buf

int project_save(void)
{
    keep();
    return plat_store_save(OBJ_PROJ, &proj, sizeof proj);
}

void project_piece(int i)
{
    keep();
    proj.piece = (uint8_t)((i % NPIECES + NPIECES) % NPIECES);
    take(&proj.slot[proj.piece]);
}

/* a transition's target: piece i's settings as it was left (the globals as they are now), without taking it up */
void project_target(int i, int16_t *par, uint16_t *pool)
{
    int p;
    i = (i % NPIECES + NPIECES) % NPIECES;
    for (p = 0; p < P_NPARAMS; p++)               /* Root and the lead: a new story brings its own */
        par[p] = global_par(p) && !(story_par(p) && i / EN_NACT != proj.piece / EN_NACT) ? proj.par[p] : proj.slot[i].par[p];
    *pool = proj.slot[i].pool;
}

void project_keep(void) { keep(); }

void project_piece_reset(void)
{
    slot_t s;
    recipe(proj.piece, &s);
    take(&s);
}

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        en_set(i, proj.par[i]);
    en_pool(proj.pool);
    en_prog(proj.piece);
    en_answer(proj.answer);
    for (i = 0; i < 3; i++)                      /* (0.10.31) Rain, Night, Thunder */
        en_nature(i, proj.nature[i]);
}
