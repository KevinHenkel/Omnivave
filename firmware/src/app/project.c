/* SPDX-License-Identifier: GPL-3.0-only */
/* OMNI project: one flash object (OBJ_PROJ), the chord progressions in another (OBJ_PROG) and the
 * patches in another (OBJ_PATCH). A project of another format, or none, gives the defaults; so do
 * missing or foreign progressions and patches. Part of the unity build, after app.h. */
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
    proj.patch = 1;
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
                                            * both stand off) */
        proj.velocity = 0;
    if (proj.theme > 11u)                  /* (a project from before the theme knob has the aftertouch
                                            * byte here: 0 or 1, both good themes) */
        proj.theme = 0;
    if (proj.keyfollow > 4u || proj.keyfollow == 1u)   /* (the steps are off, an octave below, an octave
                                                        * above, the white key below: a corrupt one stands off) */
        proj.keyfollow = 0;
    if (proj.patch < 1u || proj.patch > NPATCHES)  /* (a project from before the patch knob has 0 here:
                                                    * patch 1) */
        proj.patch = 1;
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

int prog_changed(int slot)               /* slot 1..98: 1 if the live pads differ from the slot's own chords
                                          * (the pattern was edited but not saved): the name gets a * */
{
    int p;
    if (slot < 1 || slot > NPSLOTS)
        return 0;
    for (p = 0; p < NPADS; p++)
        if (proj.pad_root[p] != pstore.root[slot - 1][p] || proj.pad_type[p] != pstore.type[slot - 1][p])
            return 1;
    return 0;
}

/* ---------------------------------------------------------------- patches --- */
/* patches: saved settings of the sound engine -- the instrument (the ALGORITHM knob), the harp's voice
 * levels (the home page), the delay (the sound page), the envelope and the LFO -- in 20 slots, in their
 * own flash object (OBJ_PATCH). Every slot starts as the factory settings, so every slot always holds
 * a patch; the home page's KNOB 4 browses them (recall), REC saves into the browsed slot. */
#define PATCH_MAGIC 0x4F4D5054u           /* "OMPT" */
#define PATCH_FORMAT 1u

/* what a patch holds: the parameters of the home, sound, envelope and LFO pages, in that order */
static const int16_t PATCH_PARAMS[14] = {P_VOICE1, P_VOICE2, P_CHORD,          /* the harp's levels */
                                         P_REVERB, P_SPACE, P_CREV, P_WIDTH,   /* the delay */
                                         P_ATTACK, P_SUSTAIN, P_REVERSE,       /* the envelope */
                                         P_LFO_SHAPE, P_LFO_RATE, P_LFO_TREM, P_LFO_VIB};

typedef struct {
    uint8_t voice;                       /* the instrument the strings play */
    int16_t par[14];                     /* PATCH_PARAMS */
} patch_t;

typedef struct {
    uint32_t magic, format;
    patch_t slot[NPATCHES];
} patch_store_t;
static patch_store_t ptore;

static void patch_defaults(void)
{
    int i, s;
    memset(&ptore, 0, sizeof ptore);
    ptore.magic = PATCH_MAGIC;
    ptore.format = PATCH_FORMAT;
    for (s = 0; s < NPATCHES; s++) {
        ptore.slot[s].voice = 0;
        for (i = 0; i < 14; i++)
            ptore.slot[s].par[i] = om_param_info(PATCH_PARAMS[i])->def;
    }
}

static int patch_valid(void)
{
    int i, s;
    if (ptore.magic != PATCH_MAGIC || ptore.format != PATCH_FORMAT)
        return 0;
    for (s = 0; s < NPATCHES; s++) {
        if (ptore.slot[s].voice >= OM_NVOICE)
            return 0;
        for (i = 0; i < 14; i++) {
            const om_param_t *p = om_param_info(PATCH_PARAMS[i]);
            if (ptore.slot[s].par[i] < p->lo || ptore.slot[s].par[i] > p->hi)
                return 0;
        }
    }
    return 1;
}

void patch_load(void)
{
    int n;
    memset(&ptore, 0, sizeof ptore);
    n = plat_store_load(OBJ_PATCH, &ptore, sizeof ptore);
    if (n >= 8 && patch_valid())
        return;
    patch_defaults();
}

static int patch_save(void) { return plat_store_save(OBJ_PATCH, &ptore, sizeof ptore); }

void patch_recall(int slot)               /* slot 1..20 into the project and the engine */
{
    int i;
    if (slot < 1 || slot > NPATCHES)
        return;
    proj.voice = ptore.slot[slot - 1].voice;
    om_voice(proj.voice);
    for (i = 0; i < 14; i++) {
        proj.par[PATCH_PARAMS[i]] = ptore.slot[slot - 1].par[i];
        om_set(PATCH_PARAMS[i], proj.par[PATCH_PARAMS[i]]);
    }
}

int patch_capture(int slot)               /* the project's engine settings into slot 1..20, saved */
{
    int i;
    if (slot < 1 || slot > NPATCHES)
        return -1;
    ptore.slot[slot - 1].voice = proj.voice;
    for (i = 0; i < 14; i++)
        ptore.slot[slot - 1].par[i] = proj.par[PATCH_PARAMS[i]];
    return patch_save();
}

int patch_custom(int slot)                /* slot 1..20: 1 if it holds settings other than the factory's
                                           * (a slot starts as the factory settings -- voice 0, every
                                           * parameter at its default -- so this is the slot's own patch:
                                           * REC over it asks first) */
{
    int i;
    if (slot < 1 || slot > NPATCHES)
        return 0;
    if (ptore.slot[slot - 1].voice != 0)
        return 1;
    for (i = 0; i < 14; i++)
        if (ptore.slot[slot - 1].par[i] != om_param_info(PATCH_PARAMS[i])->def)
            return 1;
    return 0;
}
