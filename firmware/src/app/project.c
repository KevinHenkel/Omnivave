/* SPDX-License-Identifier: GPL-3.0-only */
/* OMNI project: one flash object (OBJ_PROJ), and the chord progressions in another (OBJ_PROG). A
 * project of another format, or none, gives the defaults; so do missing or foreign progressions.
 * Part of the unity build, after app.h. */
project_t proj;

/* the factory chord buttons, left to right, in C: the primary chords on the first group of three,
 * their relative minors on the next two, then the dominants that lead into them */
static const uint8_t PAD_ROOT[NPADS] = {5, 0, 7, 2, 9, 4, 7, 4, 2, 10, 9};
static const uint8_t PAD_TYPE[NPADS] = {CH_MAJ, CH_MAJ, CH_MAJ, CH_MIN, CH_MIN, CH_MIN, CH_7, CH_7, CH_7, CH_MAJ,
                                        CH_7};

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = om_param_info(i)->def;
    for (i = 0; i < NPADS; i++) {
        proj.pad_root[i] = PAD_ROOT[i];
        proj.pad_type[i] = PAD_TYPE[i];
    }
    proj.leds = 1;
}

static int project_valid(void)
{
    int i;
    if (proj.magic != PROJ_MAGIC || (proj.format != PROJ_FORMAT && proj.format != 1u))
        return 0;
    if (proj.format == 1u) {                     /* 0.1: that slot was Lo-fi (0 / 1) */
        proj.par[P_CREV] = om_param_info(P_CREV)->def;
        proj.format = PROJ_FORMAT;
    }
    for (i = 0; i < P_NPARAMS; i++) {
        const om_param_t *p = om_param_info(i);
        if (proj.par[i] < p->lo || proj.par[i] > p->hi)
            return 0;
    }
    for (i = 0; i < NPADS; i++)
        if (proj.pad_root[i] > 11u || proj.pad_type[i] >= CH_NTYPES)
            return 0;
    if (proj.strings > 1u)                       /* (a project from before Strings has 0 here: Ring) */
        proj.strings = 0;
    if (proj.voice >= OM_NVOICE)                 /* (a project from before the instrument knob, or one
                                                  * that cycled past the voices that now exist: OMNI) */
        proj.voice = 0;
    if (proj.prog >= NPROGS)
        proj.prog = 0;
    if (proj.velocity > 1u)                /* (a project from before the touch knobs, or a corrupt one:
                                            * all three stand off) */
        proj.velocity = 0;
    if (proj.aftertouch > 1u)
        proj.aftertouch = 0;
    if (proj.keyfollow > 4u || proj.keyfollow == 1u)   /* (the 1-below step is gone: a project that had
                                                        * it, or a corrupt one, stands off) */
        proj.keyfollow = 0;
    return 1;
}

int project_load(void)
{
    int n;
    memset(&proj, 0, sizeof proj);
    n = plat_store_load(OBJ_PROJ, &proj, sizeof proj);
    if (n >= 8 && project_valid())
        return 0;
    project_defaults();
    return -1;
}

int project_save(void) { return plat_store_save(OBJ_PROJ, &proj, sizeof proj); }

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        om_set(i, proj.par[i]);
    om_strings(proj.strings);
    om_voice(proj.voice);
}

/* ------------------------------------------------------- progressions --- */
/* the chord progressions: the chords of the eleven buttons, in 99 slots, in their own flash object
 * (OBJ_PROG). Slot 0 is the factory progression above, never written; the user's 98 slots start as
 * copies of it, so every slot always holds chords. */
#define PROG_MAGIC 0x47504D4Fu           /* "OMGP" */
#define PROG_FORMAT 1u

typedef struct {
    uint32_t magic, format;
    uint8_t root[NPSLOTS][NPADS], type[NPSLOTS][NPADS];
    uint8_t rsv[2];
} prog_store_t;
static prog_store_t pstore;

static void prog_defaults(void)
{
    int i, p;
    memset(&pstore, 0, sizeof pstore);
    pstore.magic = PROG_MAGIC;
    pstore.format = PROG_FORMAT;
    for (i = 0; i < NPSLOTS; i++)
        for (p = 0; p < NPADS; p++) {
            pstore.root[i][p] = PAD_ROOT[p];
            pstore.type[i][p] = PAD_TYPE[p];
        }
}

static int prog_valid(void)
{
    int i, p;
    if (pstore.magic != PROG_MAGIC || pstore.format != PROG_FORMAT)
        return 0;
    for (i = 0; i < NPSLOTS; i++)
        for (p = 0; p < NPADS; p++)
            if (pstore.root[i][p] > 11u || pstore.type[i][p] >= CH_NTYPES)
                return 0;
    return 1;
}

void prog_load(void)
{
    int n;
    memset(&pstore, 0, sizeof pstore);
    n = plat_store_load(OBJ_PROG, &pstore, sizeof pstore);
    if (n >= 8 && prog_valid())
        return;
    prog_defaults();
}

int prog_save(void) { return plat_store_save(OBJ_PROG, &pstore, sizeof pstore); }

void prog_recall(int slot)                /* slot 0..98 into the project's pads */
{
    int p;
    if (slot < 1) {
        for (p = 0; p < NPADS; p++) {
            proj.pad_root[p] = PAD_ROOT[p];
            proj.pad_type[p] = PAD_TYPE[p];
        }
        return;
    }
    for (p = 0; p < NPADS; p++) {
        proj.pad_root[p] = pstore.root[slot - 1][p];
        proj.pad_type[p] = pstore.type[slot - 1][p];
    }
}

int prog_capture(int slot)                /* the project's pads into slot 1..98, saved */
{
    int p;
    if (slot < 1 || slot > NPSLOTS)
        return -1;
    for (p = 0; p < NPADS; p++) {
        pstore.root[slot - 1][p] = proj.pad_root[p];
        pstore.type[slot - 1][p] = proj.pad_type[p];
    }
    return prog_save();
}

int prog_custom(int slot)                 /* slot 1..98: 1 if it holds chords other than the factory's
                                           * (a slot starts as a copy of the factory, so this is the
                                           * slot's own pattern: saving over one asks first) */
{
    int p;
    if (slot < 1 || slot > NPSLOTS)
        return 0;
    for (p = 0; p < NPADS; p++)
        if (pstore.root[slot - 1][p] != PAD_ROOT[p] || pstore.type[slot - 1][p] != PAD_TYPE[p])
            return 1;
    return 0;
}
