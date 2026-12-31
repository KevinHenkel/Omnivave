/* SPDX-License-Identifier: GPL-3.0-only */
/* OMNI UI: the panel and the screen. Part of the unity build (after gfx.c and project.c); the host
 * simulator includes it too.
 *
 *   white keys     the strum plate: each one plucks a string of the chord
 *   black keys     the chord buttons: each plays its saved chord
 *   LFO ENV        the LFO and Envelope pages (their keys are page buttons)
 *   PLAY           the rhythm on / off (with SYNC START: it waits for the first chord)
 *   REC            patch save: the engine's settings into the patch KNOB 4 browses; on the rhythm page
 *                  it is SYNC START instead (the rhythm waits for the first chord). Over a patch already
 *                  in use it asks first — press REC again to confirm
 *   ARP            CHORD HOLD          OCT- / OCT+   the plate's octave
 *   HOME SEQ FX SEL GLO LFO ENV   the pages: PLAY, RHYTHM, SOUND, CHORDS, SETUP, SETUP 2, LFO,
 *                  Envelope (EDIT steps through them)
 *   SELECT         the rhythm page's tempo; elsewhere the transpose
 *   ALGORITHM      the instrument (OMNI, Banjo, Tri, RMI, Reso, Bell, Tri dot, Popcorn, Xylo),
 *                  on every page
 *   PRESETS        the rhythm page's rhythm; elsewhere the chord progression browsed; in the save
 *                  popup it picks the slot (the function KNOB 1 had)
 *   KNOB 1-4 the page's four values
 *   SAVE           the save popup: PRESETS picks the slot, SAVE again saves it; a slot holding its own
 *                  pattern asks first ("OVERWRITE SAVED PRESET?", OCT+ yes, OCT- no; the OCT keys idle
 *                  while picking) — it saves the progression and the project (a dot in the header shows
 *                  unsaved changes) */

enum { V_PLAY, V_RHYTHM, V_SOUND, V_PADS, V_SETUP, V_SETUP2, V_LFO, V_ENV, NVIEWS };
static const char *const VIEW_NAME[NVIEWS] = {"Play", "Rhythm", "Sound", "Chords", "Setup", "Setup 2", "LFO",
                                              "Envelope"};
/* the four knobs of each page: a parameter, or one of these. K_INST is the instrument the
 * ALGORITHM knob cycles on every page (not a page knob; the voices of om_voice.h). K_VEL (MIDI keyboard
 * velocity) and K_THEME (the screen's theme, kept across power) are the Setup 2 page's; K_KF (Follow)
 * sits on the Setup page and K_LEDS (Lights) on Setup 2 -- they swapped places. K_PATCH is the patch the
 * home page's fourth knob browses (REC saves into it) */
enum { K_PADROOT = 100, K_PADMAJ, K_PADMIN, K_PADOTH, K_LEDS, K_STRINGS, K_INST, K_VEL, K_THEME, K_KF, K_PATCH,
       K_VOICESEL, K_VOLSEL, K_NONE };
static int g_vsel;                          /* the home page's selected voice (0/1) the volume and tone ride */
static const uint8_t VIEW_KNOB[NVIEWS][4] = {
    {P_BLEND, P_VOL, P_CHORD, P_TONE},            /* the home page: the voice blend, the volume, the chord,
                                                     the tone */
    {P_RHYTHM, P_TEMPO, P_RHYVOL, P_ABC},
    {P_REVERB, P_SPACE, P_CREV, P_WIDTH},
    {K_PADROOT, K_PADMAJ, K_PADMIN, K_PADOTH},
    {P_TUNE, K_PATCH, K_KF, K_STRINGS},               /* the patch browsed here; MIDI out moved to Setup 2 */
    {K_VEL, K_THEME, K_LEDS, P_MIDI},
    {P_LFO_SHAPE, P_LFO_RATE, P_LFO_TREM, P_LFO_VIB},   /* the LFO page: shape, rate, tremolo, vibrato */
    {P_ATTACK, P_SUSTAIN, P_REVERSE, K_NONE},           /* the envelope page: attack, the harp sustain, reverse */
};
/* the three type knobs of the Chords page each walk one family of chord types: Maj (major and
 * dominant), Min (minor), Other (dim, aug, sus, and the patterns: the seq experiments and the sc
 * scales). The entries are type indices; the knob turns the chord through its family's list, the
 * popup shows the whole list */
static const uint8_t CAT_MAJ[] = {0, 29, 10, 30, 3, 31, 39, 40, 44, 19, 12, 8, 2, 14, 15, 18, 42, 20, 21, 45, 22, 27, 23, 41};
static const uint8_t CAT_MIN[] = {1, 33, 11, 34, 35, 43, 4, 16, 36, 37, 28, 38, 25, 26};
static const uint8_t CAT_OTH[] = {6, 5, 17, 7, 9, 13, 24, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55};
static const uint8_t *const CATS[3] = {CAT_MAJ, CAT_MIN, CAT_OTH};
static const int CAT_LEN[3] = {(int)sizeof CAT_MAJ, (int)sizeof CAT_MIN, (int)sizeof CAT_OTH};
static int cat_of(int k) { return k == K_PADMAJ ? 0 : k == K_PADMIN ? 1 : k == K_PADOTH ? 2 : -1; }

static const uint8_t WHITE_K[OM_NSTR] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK_K[NPADS] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};

/* the screen's colours: twelve themes -- the Setup 2 page's Theme knob picks one, and
 * it is kept across power (saved with the project). Cool stands first and is the default; Navy, the
 * original, stands last: navy paper (#202b3d), white ink
 * for everything without a box of its own, one soft colour per section (harp coral, chords teal, rhythm
 * pink), each with a dark tint for the shapes at rest. Sand is light.png's: cream paper, tan panels, light
 * aqua piano keys with white edges, clay harp, teal chords. The rest follow the palette cards: Cool is
 * cool.jpg's dark slate with deep teal; Cute is bubblegum pink, a shade deeper, with hot-pink chords and
 * lilac rhythm; Cute 2 is cute2.jpg's pale lilac with blush, salmon, orchid and periwinkle; Classy is Classy.jpg's
 * grey with steel blue, pink and light teal; Modern is moderndark.jpg's near-black with a vivid blue;
 * Vintage is vintage.jpg's camel on a navy paper with brightened cream ink; Rocket is rocket.jpg's navy
 * paper with red labels, red piano keys and white ink; Denim is denim.jpg's dark denim with light denim;
 * Omni is omni2.png's pale cool paper with purple-blue key slabs and white letters, and a dark indigo
 * select box; OS is OS.png's white settings paper with macOS blue, the key letters
 * in the highlight blue. The key letters stand in K_KEY_T, separate from the ink on the paper.
 * The chord labels stand as piano keys (key) on the bed below */
typedef struct {
    const char *name;
    uint16_t bg, panel, line, dim, text, white;
    uint16_t harp, harp_t, chord, chord_t, rhy, rhy_t, key, key_e, key_t;   /* key_t: the letter in the key */
} theme_t;
static const theme_t THEMES[] = {
    {"Cool", RGB(33, 42, 49), RGB(46, 57, 68), RGB(116, 141, 146), RGB(148, 162, 166), RGB(211, 217, 212),
     RGB(255, 255, 255), RGB(116, 141, 146), RGB(46, 62, 66), RGB(16, 77, 99), RGB(10, 42, 54),
     RGB(211, 217, 212), RGB(64, 74, 72), RGB(16, 48, 60), RGB(58, 84, 96), RGB(211, 217, 212)},
    {"Modern", RGB(18, 19, 26), RGB(30, 31, 40), RGB(58, 60, 75), RGB(113, 112, 119), RGB(226, 228, 236),
     RGB(255, 255, 255), RGB(140, 138, 148), RGB(52, 50, 58), RGB(20, 92, 227), RGB(8, 36, 90),
     RGB(113, 112, 119), RGB(44, 44, 50), RGB(24, 26, 36), RGB(58, 60, 75), RGB(226, 228, 236)},
    {"Sand", RGB(243, 234, 217), RGB(231, 217, 193), RGB(199, 179, 150), RGB(124, 107, 88), RGB(52, 44, 37),
     RGB(255, 255, 255), RGB(200, 124, 92), RGB(120, 82, 62), RGB(56, 152, 138), RGB(212, 234, 228),
     RGB(196, 128, 100), RGB(226, 202, 186), RGB(176, 214, 204), RGB(255, 255, 255), RGB(52, 44, 37)},
    {"Omni", RGB(228, 230, 238), RGB(216, 219, 229), RGB(52, 66, 168), RGB(100, 106, 130), RGB(30, 34, 60),
     RGB(255, 255, 255), RGB(52, 66, 168), RGB(24, 32, 92), RGB(26, 36, 110), RGB(150, 160, 220),
     RGB(86, 100, 200), RGB(30, 38, 96), RGB(92, 104, 190), RGB(46, 58, 150), RGB(255, 255, 255)},
    {"Classy", RGB(53, 55, 58), RGB(70, 76, 82), RGB(134, 179, 209), RGB(136, 144, 152), RGB(236, 238, 240),
     RGB(255, 255, 255), RGB(237, 181, 191), RGB(96, 60, 68), RGB(77, 109, 154), RGB(34, 52, 74),
     RGB(153, 206, 211), RGB(44, 74, 78), RGB(44, 62, 86), RGB(134, 179, 209), RGB(236, 238, 240)},
    {"Vintage", RGB(41, 57, 82), RGB(27, 40, 60), RGB(108, 90, 73), RGB(122, 104, 86), RGB(239, 227, 211),
     RGB(255, 255, 255), RGB(184, 147, 106), RGB(92, 72, 52), RGB(108, 90, 73), RGB(52, 44, 36),
     RGB(184, 147, 106), RGB(60, 48, 38), RGB(27, 40, 60), RGB(184, 147, 106), RGB(239, 227, 211)},
    {"Cute", RGB(244, 186, 213), RGB(246, 206, 225), RGB(230, 67, 152), RGB(146, 86, 114), RGB(92, 40, 66),
     RGB(255, 255, 255), RGB(241, 114, 161), RGB(128, 46, 76), RGB(230, 67, 152), RGB(246, 208, 226),
     RGB(179, 156, 200), RGB(96, 82, 116), RGB(243, 196, 219), RGB(255, 255, 255), RGB(92, 40, 66)},
    {"Cute 2", RGB(237, 222, 248), RGB(255, 255, 255), RGB(140, 110, 196), RGB(140, 116, 150), RGB(74, 58, 86),
     RGB(255, 255, 255), RGB(245, 188, 186), RGB(140, 84, 82), RGB(200, 168, 233), RGB(232, 218, 244),
     RGB(227, 170, 221), RGB(244, 222, 240), RGB(195, 199, 243), RGB(168, 140, 214), RGB(74, 58, 86)},
    {"Denim", RGB(11, 26, 42), RGB(27, 53, 80), RGB(62, 95, 122), RGB(127, 159, 182), RGB(215, 225, 232),
     RGB(255, 255, 255), RGB(127, 159, 182), RGB(34, 54, 72), RGB(62, 95, 122), RGB(20, 38, 56),
     RGB(215, 225, 232), RGB(46, 60, 74), RGB(16, 40, 62), RGB(62, 95, 122), RGB(215, 225, 232)},
    {"Rocket", RGB(18, 58, 107), RGB(8, 27, 52), RGB(40, 88, 150), RGB(230, 57, 70), RGB(255, 255, 255),
     RGB(255, 255, 255), RGB(255, 255, 255), RGB(110, 124, 146), RGB(230, 57, 70), RGB(92, 26, 34),
     RGB(46, 110, 165), RGB(14, 44, 72), RGB(230, 57, 70), RGB(255, 255, 255), RGB(255, 255, 255)},
    {"OS", RGB(245, 245, 247), RGB(255, 255, 255), RGB(142, 142, 147), RGB(108, 108, 112), RGB(29, 29, 31),
     RGB(255, 255, 255), RGB(0, 122, 255), RGB(0, 60, 140), RGB(0, 122, 255), RGB(204, 225, 255),
     RGB(90, 115, 140), RGB(214, 226, 236), RGB(0, 122, 255), RGB(255, 255, 255), RGB(255, 255, 255)},
    {"Navy", RGB(32, 43, 61), RGB(30, 30, 36), RGB(64, 64, 72), RGB(150, 150, 158), RGB(240, 240, 244),
     RGB(255, 255, 255), RGB(242, 120, 72), RGB(96, 50, 34), RGB(38, 166, 154), RGB(24, 76, 70),
     RGB(232, 88, 128), RGB(92, 38, 52), RGB(25, 28, 33), RGB(62, 78, 100), RGB(240, 240, 244)},
};
#define NTHEMES ((int)(sizeof THEMES / sizeof THEMES[0]))
/* the strum animation's highlight (the strings as they ring), per theme; 0 means "use the theme's
 * harp colour". Cool, Modern, Classy and Rocket name one; the rest keep their harp tint */
static const uint16_t STRUM_HI[NTHEMES] = {[0] = RGB(28, 129, 165), [1] = RGB(16, 93, 230), [4] = RGB(74, 109, 156),
                                           [9] = RGB(230, 57, 66)};
static theme_t kth;                             /* set to THEMES[0] in ui_init (not a constant init) */
static uint32_t theme_gen;                 /* bumped on every switch: each band's signature carries it, so the
                                           * whole screen repaints at once, not just the knob band */
static void theme_set(uint32_t i) { kth = THEMES[i % (uint32_t)NTHEMES]; theme_gen++; }
#define K_BG kth.bg
#define K_PANEL kth.panel
#define K_LINE kth.line
#define K_DIM kth.dim
#define K_TEXT kth.text
#define K_WHITE kth.white
#define K_HARP kth.harp
#define K_HARP_T kth.harp_t
#define K_CHORD kth.chord
#define K_CHORD_T kth.chord_t
#define K_STRUM_HI (STRUM_HI[proj.theme % (uint8_t)NTHEMES] ? STRUM_HI[proj.theme % (uint8_t)NTHEMES] : kth.harp)
#define K_RHY kth.rhy
#define K_RHY_T kth.rhy_t
#define K_KEY kth.key
#define K_KEY_E kth.key_e
#define K_KEY_T kth.key_t

static struct {
    uint8_t view;
    uint32_t btn, keys;
    uint32_t enc_t[NE];
    int8_t pad;                        /* the chord button sounding (or held), -1 none, -2 a chord from MIDI */
    int8_t pad_last;                   /* the last chord button played: its slab stays marked, off the SEL page */
    uint8_t pad_sel;                   /* the chord button the CHORDS page edits */
    uint8_t npads_down;
    uint8_t root, type;                /* the chord (before transpose) */
    uint8_t armed;                     /* SYNC START waiting for a chord */
    uint8_t dirty;                     /* the project changed since the last save */
    uint32_t dirty_at;                 /* when it last changed: kept across power once it settles */
    uint8_t saving;                    /* the save popup is up: PRESETS picks the slot, SAVE again saves */
    uint8_t save_ask;                  /* the popup asks first: the slot holds its own pattern (OCT+ yes, OCT- no) */
    uint8_t patch_ask;                 /* REC over a patch already in use asks first: REC again confirms */
    uint8_t discard_ask;               /* turning PRESETS over edited chords asks first (OCT+ yes, OCT- no) */
    int pre_pending;                   /* the PRESETS step the discard question is waiting on */
    uint8_t save_slot;                 /* the slot the popup shows (1..98 inside; screen and reader
                                        * call it by its user number, the same) */
    uint8_t prog;                      /* the chord progression browsed (0 = the factory default one) */
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;                    /* the knob turned last (0..3), shown bright for a moment */
    uint32_t touch_until;
    int8_t popup_knob;                 /* the Chords-page knob whose list popup is up (-1 none) */
    uint32_t popup_until;              /* the list stays while the knob turns, a moment after */
    uint32_t frame;
    uint32_t sig[3];                   /* what each band shows: redrawn when it changes */
} ui;

static uint8_t sp_said;                 /* a message went to the screen reader this frame: speak() leaves it be */
static void msg_text(const char *a, const char *b, char *t)   /* the message as a reader says it: "a b" */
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
    if (ann_on()) {                            /* and to a screen reader (announce.c) */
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

static int str_len_(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

static uint32_t quiet_since;             /* when the instrument last went quiet: 0 while sound is still ringing */
static void mark_dirty(void) { ui.dirty = 1; ui.dirty_at = plat_ms(); quiet_since = 0; }

static uint32_t kb_held[4];                    /* MIDI in channel 2: the notes held (128) */
static int kb_any(void) { return (kb_held[0] | kb_held[1] | kb_held[2] | kb_held[3]) != 0; }
int ui_dirty(void) { return ui.dirty != 0; }

static void chord_name(int root, int type, char *b)
{
    const char *n = OM_NOTE_NAME[((root + proj.par[P_TRANSPOSE]) % 12 + 12) % 12], *t = OM_TYPE_NAME[type];
    while (*n)
        *b++ = *n++;
    while (*t)
        *b++ = *t++;
    *b = 0;
}

/* ------------------------------------------------------------ values --- */
static int knob_get(int k)
{
    if (k < P_NPARAMS)
        return proj.par[k];
    if (k == K_PADROOT)
        return proj.pad_root[ui.pad_sel];
    if (cat_of(k) >= 0)
        return proj.pad_type[ui.pad_sel];
    if (k == K_LEDS)
        return proj.leds;
    if (k == K_STRINGS)
        return proj.strings;
    if (k == K_INST)
        return proj.voice;
    if (k == K_VEL)
        return proj.velocity;
    if (k == K_THEME)
        return proj.theme;
    if (k == K_KF)
        return proj.keyfollow;
    if (k == K_PATCH)
        return proj.patch;
    if (k == K_VOICESEL)
        return g_vsel;
    if (k == K_VOLSEL)
        return proj.par[g_vsel ? P_VOICE2 : P_VOICE1];
    return 0;
}
static void knob_range(int k, int *lo, int *hi)
{
    if (k < P_NPARAMS) {
        *lo = om_param_info(k)->lo;
        *hi = om_param_info(k)->hi;
    } else {
        *lo = k == K_PATCH ? 1 : 0;
        *hi = k == K_VOICESEL ? 1 : k == K_VOLSEL ? 100
              : k == K_PADROOT ? 11 : cat_of(k) >= 0 ? CH_NTYPES - 1 : k == K_LEDS ? 2 : k == K_STRINGS ? 1
                                                                                                         : k == K_INST ? OM_NVOICE - 1 : k == K_VEL ? 1 : k == K_THEME ? NTHEMES - 1 : k == K_KF ? 4 : k == K_PATCH ? NPATCHES
                                                                                                                       : 0;
    }
}
static const char *knob_name(int k)
{
    if (k < P_NPARAMS)
        return om_param_info(k)->name;
    return k == K_PADROOT   ? "Root"
           : k == K_PADMAJ  ? "Maj"
           : k == K_PADMIN  ? "Min"
           : k == K_PADOTH  ? "Other"
           : k == K_LEDS    ? "Lights"
           : k == K_STRINGS ? "Strings"
           : k == K_INST    ? "Instrument"
           : k == K_VEL     ? "Velocity"
           : k == K_THEME   ? "Theme"
           : k == K_KF      ? "Follow"
           : k == K_PATCH   ? "Patch"
            : k == K_VOICESEL ? "Voice"
            : k == K_VOLSEL  ? "Vol"
                            : "";
}
static void knob_text(int k, char *b)
{
    int v = knob_get(k);
    if (k == K_VOICESEL) {
        const char *n = v ? "2" : "1";
        while ((*b++ = *n++))
            ;
        return;
    }
    if (k == K_VOLSEL) {
        om_param_text(g_vsel ? P_VOICE2 : P_VOICE1, v, b);
        return;
    }
    if (k == P_BLEND) {                            /* the blend's box shows which voices dominate (>60 %) */
        const char *s = v < 40 ? "1" : v > 60 ? "2" : "1+2";
        while ((*b++ = *s++))
            ;
        return;
    }
    if (k < P_NPARAMS) {
        om_param_text(k, v, b);
    } else if (k == K_PADROOT) {
        const char *n = OM_NOTE_NAME[(v + proj.par[P_TRANSPOSE] + 12) % 12];  /* as it sounds */
        while ((*b++ = *n++))
            ;
    } else if (cat_of(k) >= 0) {                /* each family's box: the chord now, if it is in that
                                                  family, else the family's first chord */
        const uint8_t *list = CATS[cat_of(k)];
        int len = CAT_LEN[cat_of(k)], i, t = list[0];
        for (i = 0; i < len; i++)
            if (list[i] == v) {
                t = v;
                break;
            }
        const char *n = OM_TYPE_NAME[t];
        if (t == CH_MAJ)
            n = "M";                             /* the plain triad reads as M in the box */
        while ((*b++ = *n++))
            ;
    } else if (k == K_LEDS) {                    /* On: the keys, and the unlit buttons glow; Keys: no glow */
        const char *n = v == 2 ? "Keys" : v ? "On" : "Off";
        while ((*b++ = *n++))
            ;
    } else if (k == K_STRINGS) {                 /* on a chord change, ringing strings keep their notes or follow */
        const char *n = v ? "Follow" : "Ring";
        while ((*b++ = *n++))
            ;
    } else if (k == K_INST) {                    /* the instrument: its name (the voices of om_voice.h) */
        const char *n = OM_VOICE_NAME[v < OM_NVOICE ? v : 0];
        while ((*b++ = *n++))
            ;
    } else if (k == K_VEL) {                     /* touch sensitivity: on or off */
        const char *n = v ? "On" : "Off";
        while ((*b++ = *n++))
            ;
    } else if (k == K_KF) {                      /* follow: off, then 1 (an octave below), 2 (an octave
                                                  above), 3 (the white key below) */
        if (v)
            itoa_u((uint32_t)(v - 1), b);
        else {
            const char *n = "Off";
            while ((*b++ = *n++))
                ;
        }
    } else if (k == K_PATCH) {                    /* the patch browsed: its number */
        itoa_u((uint32_t)v, b);
    } else if (k == K_THEME) {                    /* the screen's theme: its name */
        const char *n = THEMES[v < NTHEMES ? v : 0].name;
        while ((*b++ = *n++))
            ;
    } else {
        b[0] = 0;
    }
}

static void sound_chord(void);
static void knob_set(int k, int v)
{
    int lo, hi;
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (v == knob_get(k))
        return;
    if (k < P_NPARAMS) {
        proj.par[k] = (int16_t)v;
        om_set(k, v);
    } else if (k == K_PADROOT || cat_of(k) >= 0) {
        if (k == K_PADROOT)
            proj.pad_root[ui.pad_sel] = (uint8_t)v;
        else
            proj.pad_type[ui.pad_sel] = (uint8_t)v;
        if (ui.pad == (int8_t)ui.pad_sel) {        /* the button being edited is the one sounding */
            ui.root = proj.pad_root[ui.pad_sel];
            ui.type = proj.pad_type[ui.pad_sel];
            om_chord(ui.root, ui.type);
        }
    } else if (k == K_LEDS) {
        proj.leds = (uint8_t)v;
    } else if (k == K_STRINGS) {
        proj.strings = (uint8_t)v;
        om_strings(v);
    } else if (k == K_INST) {
        proj.voice = (uint8_t)v;
        om_voice(v);
    } else if (k == K_VEL) {
        proj.velocity = (uint8_t)v;
    } else if (k == K_THEME) {
        proj.theme = (uint8_t)v;
        theme_set(v);                            /* the screen changes at once */
        if (project_save() != 0)                 /* and is kept across power: saved right away */
            warn("NOT SAVED", "FLASH ERROR");
    } else if (k == K_KF) {
        if (v == 1)                              /* the note-itself step is gone: up from Off lands on 2,
                                                  * down from 2 lands on Off */
            v = knob_get(k) < 1 ? 2 : 0;
        proj.keyfollow = (uint8_t)v;
    } else if (k == K_PATCH) {
        proj.patch = (uint8_t)v;
        patch_recall((int)v);                    /* the browsed patch's settings become the engine's */
        ui.patch_ask = 0;                        /* the target moved: any overwrite question drops */
    } else if (k == K_VOICESEL) {
        g_vsel = v;
        om_tsel(v);                              /* the tone and the volume now ride this voice */
    } else if (k == K_VOLSEL) {
        /* one shared volume: both voices carry the same value, so switching voices holds it constant */
        proj.par[P_VOICE1] = (int16_t)v;
        proj.par[P_VOICE2] = (int16_t)v;
        om_set(P_VOICE1, v);
        om_set(P_VOICE2, v);
    }
    mark_dirty();
}

/* knob acceleration by speed: a slow turn is one step a detent, a quick one up to 6 */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (range <= 24 || !a || accel_off)
        return s;
    if (a > 1)
        dt /= a;
    m = dt < 15u ? 6u : dt < 30u ? 4u : dt < 60u ? 2u : 1u;
    return s * (int32_t)m;
}

static void turn(int role, int k, int32_t e)
{
    int lo, hi;
    if (!e || k == K_NONE)
        return;
    knob_range(k, &lo, &hi);
    if (k == K_PADROOT) {                         /* the root loops: past B it is C again, below C is B */
        int n = hi - lo + 1, v = (knob_get(k) + (int)e - lo) % n;
        knob_set(k, (v < 0 ? v + n : v) + lo);
        return;
    }
    knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}

/* The Chords page's three type knobs (Maj, Min, Other): each walks the selected pad's type through
 * its family's list, the list the popup shows. The chord not being in the family, the knob enters it
 * at an end — forward takes the family's first, back its last. */
static void set_pad_type(uint8_t v)
{
    proj.pad_type[ui.pad_sel] = v;
    if (ui.pad == (int8_t)ui.pad_sel) {         /* the pad being edited is the one sounding */
        ui.type = v;
        om_chord(ui.root, ui.type);
    }
    mark_dirty();
}
static void cat_turn(int cat, int32_t e)
{
    const uint8_t *list = CATS[cat];
    int len = CAT_LEN[cat], type = proj.pad_type[ui.pad_sel], i, idx = -1;
    for (i = 0; i < len; i++)
        if (list[i] == type) {
            idx = i;
            break;
        }
    int steps = accel(EN_K1 + cat + 1, e, len);
    int nidx;
    if (idx < 0)
        nidx = e > 0 ? 0 : len - 1;
    else {
        nidx = ((idx + steps) % len + len) % len;
    }
    set_pad_type(list[nidx]);
}

/* ------------------------------------------------------------- chords --- */
static void sound_chord(void) { om_chord(ui.root, ui.type); }

static void pad_down(int p)
{
    int type = proj.pad_type[p];                 /* the saved chord: the LFO / ENV keys are pages now */
    if (ui.view == V_PADS)
        ui.pad_sel = (uint8_t)p;
    if (proj.hold && ui.pad == p && !ui.npads_down && ui.root == proj.pad_root[p] && ui.type == type) {
        ui.pad = -1;                             /* HOLD: the sounding button again lets it go */
        om_gate(0);
        ui.npads_down++;
        return;
    }
    ui.npads_down++;
    ui.pad = (int8_t)p;
    ui.pad_last = (int8_t)p;
    ui.root = proj.pad_root[p];
    ui.type = (uint8_t)type;
    sound_chord();
    om_gate(1);
    if (ui.armed) {                              /* SYNC START: the rhythm starts with the chord */
        ui.armed = 0;
        om_play(1);
    }
}

static void pad_up(int p)
{
    if (ui.npads_down)
        ui.npads_down--;
    if (ui.npads_down || proj.hold)
        return;
    if (ui.pad == p || ui.pad >= 0) {
        om_gate(0);
        ui.pad = -1;
    }
}

/* ------------------------------------------------------------ buttons --- */
static void set_view(int v)
{
    ui.view = (uint8_t)v;
    ui.touched = -1;
    if (v == V_PADS) {                            /* the chord on screen becomes the pad being edited: the
                                                     button holding its root and type, else the first button
                                                     with its root; else the selection stands as it was */
        int p, found = -1, root = -1;
        for (p = 0; p < NPADS; p++) {
            if (proj.pad_root[p] == ui.root && proj.pad_type[p] == ui.type) {
                found = p;
                break;
            }
            if (root < 0 && proj.pad_root[p] == ui.root)
                root = p;
        }
        if (found < 0)
            found = root;
        if (found >= 0)
            ui.pad_sel = (uint8_t)found;
    }
}

static void save_slot_now(void)                 /* the popup's slot, saved: its chords, and the project too */
{
    char t[12];
    ui.saving = 0;
    ui.save_ask = 0;
    ui.prog = ui.save_slot;                     /* what was saved is what is browsed now (saved with it) */
    proj.prog = ui.prog;
    if (prog_capture((int)ui.save_slot) == 0 && project_save() == 0) {
        ui.dirty = 0;
        t[0] = 'P'; t[1] = 'A'; t[2] = 'T'; t[3] = ' ';
        itoa_u((uint32_t)ui.save_slot, t + 4);
        say("SAVED", t);
    } else {
        warn("NOT SAVED", "FLASH ERROR");
    }
}

static void patch_save_now(void)             /* the patch browsed, saved into its slot */
{
    char t[12];
    if (patch_capture((int)proj.patch) == 0) {
        const char *p = "PATCH ";
        int k = 0;
        while (*p)
            t[k++] = *p++;
        itoa_u((uint32_t)proj.patch, t + k);
        say("SAVED", t);
    } else {
        warn("NOT SAVED", "FLASH ERROR");
    }
}

static void button(int b)
{
    if (ui.saving && b != B_SAVE && b != B_OCTDN && b != B_OCTUP) {
        ui.saving = 0;                          /* any other button: the popup closes, then its own act */
        ui.save_ask = 0;
    }
    if (ui.patch_ask && b != B_REC) {
        ui.patch_ask = 0;                       /* any other button: the question steps away, then its own act */
    }
    if (ui.discard_ask && b != B_OCTDN && b != B_OCTUP) {
        ui.discard_ask = 0;                     /* any other button: the question steps away */
        ui.pre_pending = 0;
    }
    switch (b) {
    case B_HOME: set_view(V_PLAY); break;
    case B_SEQ: set_view(V_RHYTHM); break;
    case B_FX: set_view(V_SOUND); break;
    case B_SEL: set_view(V_PADS); break;
    case B_GLO: set_view(V_SETUP); break;
    case B_LFO: set_view(V_LFO); break;
    case B_ENV: set_view(V_ENV); break;
    case B_EDIT: set_view((ui.view + 1) % NVIEWS); break;
    case B_PLAY:
        if (om_playing) {
            om_play(0);
            ui.armed = 0;
        } else if (ui.armed) {
            ui.armed = 0;
            say("SYNC START", "CANCELLED");
        } else if (proj.sync && ui.pad == -1) {
            ui.armed = 1;
            say("WAITING FOR", "A CHORD");
        } else {
            om_play(1);
        }
        break;
    case B_REC:
        if (ui.view == V_RHYTHM) {               /* SYNC START is the rhythm page's */
            proj.sync = (uint8_t)!proj.sync;
            if (!proj.sync)
                ui.armed = 0;
            say("SYNC START", proj.sync ? "ON" : "OFF");
            mark_dirty();
        } else {                                 /* elsewhere: REC saves the patch browsed */
            if (ui.patch_ask) {                  /* REC again: the overwrite is confirmed */
                ui.patch_ask = 0;
                patch_save_now();
            } else if (patch_custom((int)proj.patch)) {   /* the slot is in use: ask first */
                ui.patch_ask = 1;
                say("OVERWRITE PATCH", "ARE YOU SURE?");
            } else {
                patch_save_now();
            }
        }
        break;
    case B_ARP:
        proj.hold = (uint8_t)!proj.hold;
        if (!proj.hold && !ui.npads_down && ui.pad != -1 && !(ui.pad == -2 && kb_any())) {
            om_gate(0);
            ui.pad = -1;
        }
        say("CHORD HOLD", proj.hold ? "ON" : "OFF");
        mark_dirty();
        break;
    case B_OCTDN: case B_OCTUP:
        if (ui.discard_ask) {                    /* the discard question's no / yes */
            if (b == B_OCTUP) {                  /* yes: drop the edits, then browse to the pattern */
                int v = (int)ui.prog + ui.pre_pending;
                ui.prog = (uint8_t)(v < 0 ? 0 : v >= NPROGS ? NPROGS - 1 : v);
                proj.prog = ui.prog;
                prog_recall((int)ui.prog);       /* the stored pattern replaces the edits */
                if (ui.pad >= 0 && ui.pad == (int8_t)ui.pad_sel) {
                    ui.root = proj.pad_root[ui.pad_sel];
                    ui.type = proj.pad_type[ui.pad_sel];
                    om_chord(ui.root, ui.type);
                }
                mark_dirty();
                say("DISCARDED", "EDITS");
            } else {
                say("EDITS", "KEPT");
            }
            ui.discard_ask = 0;
            ui.pre_pending = 0;
            break;
        }
        if (ui.saving) {                         /* the popup's: the OCT keys are not octaves now */
            if (ui.save_ask) {                   /* the overwrite question's no / yes */
                if (b == B_OCTUP)
                    save_slot_now();
                else {
                    ui.saving = 0;
                    say("SAVE", "CANCELLED");
                }
            }
            break;                               /* while the slot is picked they idle */
        }
        knob_set(P_OCTAVE, proj.par[P_OCTAVE] + (b == B_OCTUP ? 1 : -1));
        {
            char t[8];
            om_param_text(P_OCTAVE, proj.par[P_OCTAVE], t);
            say("OCTAVE", t);
        }
        break;
    case B_SAVE:
        if (ui.saving) {
            if (ui.save_ask) {                   /* SAVE while it asks: it steps away, nothing saved */
                ui.saving = 0;
                say("SAVE", "CANCELLED");
            } else if (prog_custom((int)ui.save_slot)) {   /* the slot holds its own pattern: ask first */
                ui.save_ask = 1;
                say("OVERWRITE", "SAVED PRESET?");
            } else {                             /* SAVE again: the slot and the project, saved */
                save_slot_now();
            }
        } else {
            ui.saving = 1;                       /* the popup: PRESETS picks the slot, SAVE again saves */
            ui.save_ask = 0;
            ui.save_slot = ui.prog >= 1 ? ui.prog : 1;
            {
                char t[12];
                t[0] = 'P'; t[1] = 'A'; t[2] = 'T'; t[3] = ' ';
                itoa_u((uint32_t)ui.save_slot, t + 4);
                say("SAVE", t);
            }
        }
        break;
    default: break;
    }
}

/* MIDI in, channel 2: the chord held on a keyboard. The best fit of the types: a root among the
 * notes (the lowest preferred), as many of its tones held as possible — a full fit beats a bigger
 * chord with one left out — and nothing left over but its fifth (a held C E G Bb is C7, which the
 * OM plays without the G). Under two notes: no chord. */
static int kb_chord(int *root, int *type)
{
    uint32_t pcs = 0, n;
    int low = -1, r, t, best = -1;
    for (n = 0; n < 128u; n++)
        if (kb_held[n >> 5] >> (n & 31u) & 1u) {
            pcs |= 1u << (n % 12u);
            if (low < 0)
                low = (int)(n % 12u);
        }
    if (low < 0 || !(pcs & (pcs - 1u)))
        return 0;
    for (r = 0; r < 12; r++) {
        if (!(pcs >> r & 1u))
            continue;
        for (t = 0; t < CH_NTYPES; t++) {
            if (t >= CH_SEQ1)                      /* the patterns are not chords to detect */
                continue;
            uint32_t tones = 0, k;
            int score, hit = 0, extra = 0, miss;
            for (k = 0; k < OM_TYPE_NTONES[t]; k++)
                tones |= 1u << ((r + OM_TYPE_TONES[t][k]) % 12);
            for (k = 0; k < 12u; k++) {
                hit += (pcs & tones) >> k & 1u;
                extra += (pcs & ~tones & ~(1u << ((r + 7) % 12))) >> k & 1u;
            }
            miss = (int)OM_TYPE_NTONES[t] - hit;        /* tones not held */
            score = hit * 10 - extra * 3 + (miss == 0) * 10 + (r == low) * 2 - t / 4;   /* the common types first, on a tie */
            if (score > best) {
                best = score;
                *root = r;
                *type = t;
            }
        }
    }
    return best >= 20;
}

static void kb_update(void)
{
    int root, type;
    if (kb_chord(&root, &type)) {
        if (ui.pad == -2 && ui.root == root && ui.type == type)
            return;
        ui.root = (uint8_t)root;
        ui.type = (uint8_t)type;
        ui.pad = -2;                             /* a chord from MIDI: no button lit */
        sound_chord();
        om_gate(1);
        if (ui.armed) {
            ui.armed = 0;
            om_play(1);
        }
    } else if (ui.pad == -2 && !kb_any() && !proj.hold) {
        ui.pad = -1;                             /* all let go */
        om_gate(0);
    }
}

/* channel 3: the FM-1's own keys, F3..G5 (key 0 is F3): a white key's note plucks its string, a black
 * key's note presses its chord button until its note off (a foot controller changes the chords) */
#define MIDI_KEY0 53
static uint32_t midi_keys;                       /* the keys channel 3 holds down */
static void kf_ghost(int n);                     /* key follow's ghost note (defined after white_below) */
static void midi_key(uint32_t n, int down)
{
    int k = (int)n - MIDI_KEY0, i;
    uint32_t m;
    if (k < 0 || k >= NKEYS)
        return;
    m = 1u << k;
    if (down == !!(midi_keys & m))
        return;                                  /* a second note on, or an off for a key not held */
    midi_keys ^= m;
    for (i = 0; i < OM_NSTR; i++)
        if (WHITE_K[i] == k && down) {
            om_strum(i);
            kf_ghost((int)om_str_note[i]);       /* the note below sounds with it (key follow) */
        }
    for (i = 0; i < NPADS; i++)
        if (BLACK_K[i] == k) {
            if (down)
                pad_down(i);
            else
                pad_up(i);
        }
}

/* the note k white keys below n, counting the diatonic whites (C D E F G A B) down from n; clamped at
 * 0, so a low note's ghost stays on the keyboard (key follow) */
static int white_below(int n, int k)
{
    int m = n, cnt = 0;
    while (cnt < k && m > 0) {
        m--;
        switch (m % 12) {
        case 0: case 2: case 4: case 5: case 7: case 9: case 11:
            cnt++;
            break;
        }
    }
    return m;
}

/* the note the ghost finger presses for the step on: 1 an octave below, 2 an octave above,
 * 3 the white key below (clamped to the keyboard's ends) */
static int kf_target(int n)
{
    if (proj.keyfollow == 2)
        return n - 12 < 0 ? 0 : n - 12;
    if (proj.keyfollow == 3)
        return n + 12 > 127 ? 127 : n + 12;
    return white_below(n, 1);
}

/* key follow: with it on, the step's note sounds with the played one. The built-in keys and the
 * channel 3 keys strum with it (channel 1's MIDI notes do their own, with velocity) */
static void kf_ghost(int n)
{
    int t, s, b2 = 0, d2 = 999;
    if (!proj.keyfollow)
        return;
    t = kf_target(n);
    for (s = 0; s < OM_NSTR; s++) {
        int d = om_str_note[s] - t;
        d = d < 0 ? -d : d;
        if (d < d2) {
            d2 = d;
            b2 = s;
        }
    }
    om_strum(b2);
}

/* channel 1's black keys: F#3 through F#5, the FM-1's own keyboard's range, left to right, one per
 * chord button -- a note on presses the button, its off lets go; the white keys and the black keys
 * outside the range still pluck */
static const uint8_t KB_MIDI[NPADS] = {54, 56, 58, 61, 63, 66, 68, 70, 73, 75, 78};
static uint32_t kb1_keys;                       /* channel 1's black-key buttons held down */

/* MIDI in (USB and the TRS jack): channel 1 notes pluck the nearest string (its centred black keys
 * press the chord buttons), channel 2 notes pick the chord, channel 3 notes are the FM-1's keys,
 * clock and start / stop drive the rhythm */
static void midi_in(void)
{
    uint32_t pkt;
    int chords = 0, i;
    while (plat_midi_in(&pkt)) {
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24;
        if (st == 0x92u || st == 0x82u) {
            midi_key(n, st == 0x92u && v);
            continue;
        }
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu) {
            om_clock(st == 0xF8u ? OM_CLK_TICK : st == 0xFAu ? OM_CLK_START : st == 0xFBu ? OM_CLK_CONTINUE : OM_CLK_STOP);
            if (st == 0xFAu)
                ui.armed = 0;
        } else if (st == 0x90u || st == 0x80u) {  /* channel 1: its centred black keys are the chord
                                                  * buttons -- a note on presses, its off lets go; the
                                                  * white keys and the black keys outside the range
                                                  * pluck the nearest string */
            int on = st == 0x90u && v, b = -1;
            for (i = 0; i < NPADS; i++)
                if (KB_MIDI[i] == (int)n) {
                    b = i;
                    break;
                }
            if (b >= 0) {
                uint32_t m = 1u << b;
                if (on != !!(kb1_keys & m)) {     /* a second note on, or an off for a key not held */
                    kb1_keys ^= m;
                    if (on)
                        pad_down(b);
                    else
                        pad_up(b);
                }
            } else if (on) {
                int s, best = 0, bd = 999;
                for (s = 0; s < OM_NSTR; s++) {
                    int d = om_str_note[s] - (int)n;
                    d = d < 0 ? -d : d;
                    if (d < bd) {
                        bd = d;
                        best = s;
                    }
                }
                om_strum_v(best, proj.velocity ? (int)v : 127);
                if (proj.keyfollow) {             /* the step's note sounds with it */
                    int t = kf_target((int)n), b2 = 0, d2 = 999;
                    for (s = 0; s < OM_NSTR; s++) {
                        int d = om_str_note[s] - t;
                        d = d < 0 ? -d : d;
                        if (d < d2) {
                            d2 = d;
                            b2 = s;
                        }
                    }
                    om_strum_v(b2, proj.velocity ? (int)v : 127);
                }
            }
        } else if (st == 0x91u || st == 0x81u) {
            if (st == 0x91u && v)
                kb_held[n >> 5] |= 1u << (n & 31u);
            else
                kb_held[n >> 5] &= ~(1u << (n & 31u));
            chords = 1;
        }
    }
    if (chords)
        kb_update();
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int32_t e;
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            if (i == B_PLAY)                   /* transport on the press */
                button((int)i);
        } else if (i != B_PLAY) {              /* the page buttons: LFO and ENV open their pages */
            button((int)i);
        }
    }
    ch = keys ^ ui.keys;
    ui.keys = keys;
    for (i = 0; i < OM_NSTR; i++)              /* strings first: a strum is the fastest thing here */
        if ((ch & keys) >> WHITE_K[i] & 1u) {
            om_strum((int)i);
            kf_ghost((int)om_str_note[i]);       /* the note below sounds with it (key follow) */
        }
    for (i = 0; i < NPADS; i++)
        if (ch >> BLACK_K[i] & 1u) {
            if (keys >> BLACK_K[i] & 1u)
                pad_down((int)i);
            else
                pad_up((int)i);
        }
    midi_in();
    if (ui.saving) {                             /* the popup is up: PRESETS picks the slot (the function
                                                  * KNOB 1 had); the other dedicated knobs and the page's
                                                  * knobs idle (and are drained) */
        if ((e = plat_enc(EN_PRESET)) != 0) {
            int v = (int)ui.save_slot + (int)e;
            ui.save_slot = (uint8_t)(v < 1 ? 1 : v > NPSLOTS ? NPSLOTS : v);
            ui.save_ask = 0;                     /* a new slot: the picker again (any question was its own) */
        }
        (void)plat_enc(EN_SELECT);
        (void)plat_enc(EN_ALGO);
        (void)plat_enc(EN_K1);
        for (i = 1; i < 4; i++)
            (void)plat_enc(EN_K1 + (int)i);
    } else {
        if ((e = plat_enc(EN_SELECT)) != 0) {    /* the rhythm section's own knob on its page,
                                                  * the transpose elsewhere: its list pops up while the
                                                  * knob turns, the choice clamping at the ends */
            if (ui.view == V_RHYTHM)
                turn(EN_SELECT, P_TEMPO, e);
            else {
                turn(EN_SELECT, P_TRANSPOSE, e);
                ui.popup_knob = 4;                 /* the transpose's own slot: the chords page's
                                                   * knobs take 0 to 3 */
                ui.popup_until = plat_ms() + 1000u;
            }
        }
        if ((e = plat_enc(EN_ALGO)) != 0)                              /* the instrument, on every page */
            turn(EN_ALGO, K_INST, e);
        if ((e = plat_enc(EN_PRESET)) != 0) {                          /* the rhythm on its page,
                                                                      * the chord progression elsewhere */
            if (ui.view == V_RHYTHM) {
                turn(EN_PRESET, P_RHYTHM, e);
            } else if (!ui.discard_ask) {
                if (prog_changed((int)ui.prog)) {      /* the pattern was edited: ask before browsing away */
                    ui.discard_ask = 1;
                    ui.pre_pending = (int)e;
                    say("DISCARD EDITS", "OCT plus yes, OCT minus no");
                } else {
                    int v = (int)ui.prog + (int)e;
                    ui.prog = (uint8_t)(v < 0 ? 0 : v >= NPROGS ? NPROGS - 1 : v);
                    proj.prog = ui.prog;
                    prog_recall((int)ui.prog);       /* the browsed slot's chords become the buttons' */
                    if (ui.pad >= 0 && ui.pad == (int8_t)ui.pad_sel) {     /* the button edited is the one sounding */
                        ui.root = proj.pad_root[ui.pad_sel];
                        ui.type = proj.pad_type[ui.pad_sel];
                        om_chord(ui.root, ui.type);
                    }
                    mark_dirty();
                }
            }
        }
        for (i = 0; i < 4; i++)
            if ((e = plat_enc(EN_K1 + (int)i)) != 0) {
                int k = VIEW_KNOB[ui.view][i];
                if (cat_of(k) >= 0)
                    cat_turn(cat_of(k), e);
                else
                    turn(EN_K1 + (int)i, k, e);
                if (ui.view == V_PADS) {        /* the list pops up while the knob turns */
                    ui.popup_knob = (int8_t)i;
                    ui.popup_until = plat_ms() + 1000u;
                    ui.root = proj.pad_root[ui.pad_sel];  /* the edit moves the chord at once; the */
                    ui.type = proj.pad_type[ui.pad_sel];  /* chord voice rings only while held */
                    sound_chord();
                }
                ui.touched = (int8_t)i;
                ui.touch_until = plat_ms() + 1200u;
            }
    }
}

/* ------------------------------------------------------------- screen --- */
/* three bands: the header (28 px), the instrument (144), the knobs (68) */
#define HDR_H 28
#define MAIN_Y 28
#define MAIN_H 144
#define KNB_Y 172
#define KNB_H 68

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

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

static void draw_header(void)
{
    char t[24];
    int msg = plat_ms() < ui.msg_until;
    uint32_t h = hash(hash(hash(2166136261u, ui.view),
                             om_playing | ui.armed << 1 | proj.hold << 2 | proj.sync << 3 | ui.dirty << 4 |
                                 (uint32_t)msg << 5 | ui.saving << 6 | (uint32_t)ui.save_slot << 7 |
                                 (uint32_t)ui.save_ask << 14),
                      (uint32_t)proj.par[P_RHYTHM] << 8 | (uint32_t)proj.par[P_TEMPO] | (uint32_t)om_ext << 20 |
                          (uint32_t)ui.prog << 21 | (uint32_t)proj.voice << 28);
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    if (om_playing)
        h = hash(h, om_step / 4u);
    h = hash(h, theme_gen);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, HDR_H, K_BG);
    if (msg) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], K_TEXT);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], K_HARP);
    } else {
        int32_t x = 10;
        cv_text(x, 6, &FONT_B, VIEW_NAME[ui.view], K_TEXT);
        x = 232;
        {   /* right: tempo, the rhythm, its state */
            if (om_ext) {                         /* following MIDI clock */
                t[0] = 'E';
                t[1] = 'X';
                t[2] = 'T';
                t[3] = 0;
            } else {
                itoa_u((uint32_t)proj.par[P_TEMPO], t);
            }
            x -= text_w(&FONT_S, t);
            cv_text(x, 6, &FONT_S, t, om_playing ? K_TEXT : K_DIM);
            x -= 8 + text_w(&FONT_S, om_rhythm(proj.par[P_RHYTHM])->name);
            cv_text(x, 6, &FONT_S, om_rhythm(proj.par[P_RHYTHM])->name, om_playing ? K_RHY : K_DIM);
            x -= 16;
            if (om_playing) {                     /* a beat light */
                int on = (om_step & 3u) < 2u;
                cv_round(x, 8, 10, 10, 5, on ? K_RHY : K_RHY_T);
            } else if (ui.armed) {
                cv_round(x, 8, 10, 10, 5, (ui.frame / 8u) & 1u ? K_RHY : K_RHY_T);
            } else {
                int32_t j;                        /* stopped: a play triangle */
                for (j = 0; j < 5; j++)
                    cv_rect(x + j, 9 + j, 1, 11 - 2 * j, K_DIM);
            }
        }
        x = 18 + text_w(&FONT_B, VIEW_NAME[ui.view]);
        if (proj.hold) {                          /* little tags */
            int32_t w = text_w(&FONT_XS, "HOLD") + 10;
            cv_round(x, 6, w, 16, 6, K_CHORD_T);
            cv_text(x + 5, 7, &FONT_XS, "HOLD", K_CHORD);
            x += w + 4;
        }
        if (proj.sync) {
            int32_t w = text_w(&FONT_XS, "SYNC") + 10;
            cv_round(x, 6, w, 16, 6, K_RHY_T);
            cv_text(x + 5, 7, &FONT_XS, "SYNC", K_RHY);
            x += w + 4;
        }
        if (proj.voice) {                        /* the instrument the ALGORITHM knob cycles, by name
                                                  * (HOLD and SYNC come first; it skips when the room
                                                  * is gone: the tempo and rhythm come from the right);
                                                  * an outlined teal chip on the navy */
            char t[16];
            int k = 0;
            const char *n = OM_VOICE_NAME[proj.voice < OM_NVOICE ? proj.voice : 0];
            while (*n)
                t[k++] = *n++;
            t[k] = 0;
            int32_t w = text_w(&FONT_XS, t) + 12;
            if (x + w <= 136) {
                cv_round(x, 6, w, 16, 7, K_CHORD);            /* the teal outline */
                cv_round(x + 1, 7, w - 2, 14, 6, K_BG);       /* the navy inside */
                cv_text(x + 6, 7, &FONT_XS, t, K_HARP);    /* the name in the theme's grey-blue: the chord
                                                            * blue was too dark to read on the paper */
                x += w + 4;
            }
        }
        if (ui.dirty)
            cv_round(x, 12, 5, 5, 2, K_DIM);
    }
    cv_blit(0, 0);
}

static uint16_t mix(uint16_t a, uint16_t b, int t)   /* t 0..16: a -> b */
{
    int r = ((a >> 11) * (16 - t) + (b >> 11) * t) / 16, g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) / 16,
        bl = ((a & 31) * (16 - t) + (b & 31) * t) / 16;
    return (uint16_t)(r << 11 | g << 5 | bl);
}

static void draw_strings(int32_t y0, int32_t h)
{
    int s;
    for (s = 0; s < OM_NSTR; s++) {
        float lv = om_str_level[s];
        int t = (int)(lv * 16.0f + 0.5f), x = 9 + s * 14, w = 1 + (int)(lv * 4.0f + 0.3f);
        uint16_t c = mix(mix(K_HARP_T, K_STRUM_HI, 8), K_STRUM_HI, t > 16 ? 16 : t);   /* a brighter floor: the quiet strings still read */
        int amp = (int)(lv * 3.0f), y;
        if (amp && (ui.frame & 1u))
            amp = -amp;
        for (y = 0; y < h; y++) {                  /* a string: bowed out in the middle while it rings */
            int d = (y < h / 2 ? y : h - 1 - y) * amp * 2 / h;
            cv_rect(x + 6 - w / 2 + d, y0 + y, w, 1, c);
        }
        if ((om_str_note[s] % 12) == (uint8_t)(((ui.root + proj.par[P_TRANSPOSE]) % 12 + 12) % 12))
            cv_round(x + 4, y0 + h + 3, 5, 5, 2, t > 2 ? K_HARP : K_LINE);   /* the roots: the plate's dots */
    }
}

static void draw_rhythm(int32_t y0, int32_t h)
{
    const om_rhythm_t *r = om_rhythm(proj.par[P_RHYTHM]);
    int len = r->len, s, d, cw = 224 / len;
    int32_t x0 = 120 - cw * len / 2, rowh = h / 6;
    static const char *const DN[5] = {"BD", "CL", "HH", "CY", "SD"};
    for (d = 0; d < 6; d++) {
        for (s = 0; s < len; s++) {
            int on, cur = om_playing && om_step == s;
            uint16_t c;
            if (d < 5) {
                on = r->drum[s] >> d & 1u;
                c = on ? (cur ? K_TEXT : K_RHY) : (s % 4 ? K_PANEL : K_RHY_T);
            } else {                               /* the bass line */
                on = r->bass[s] == 'T' || r->bass[s] == 'O';
                c = on ? (cur ? K_TEXT : K_CHORD) : (s % 4 ? K_PANEL : K_CHORD_T);
            }
            cv_round(x0 + s * cw, y0 + d * rowh, cw - 1, rowh - 2, 2, c);
        }
        (void)DN;
    }
}

static void draw_pads(int32_t y0)
{
    int p;
    for (p = 0; p < NPADS; p++) {
        char t[12];
        int32_t x = 14 + p * 18 + ((p >= 3) + (p >= 5) + (p >= 8) + (p >= 10)) * 4;   /* grouped 3-2-3-2-1, as the keys are */
        int on = ui.pad == p, sel = ui.view == V_PADS && ui.pad_sel == p, hot = on || ui.pad_last == p || sel;
        if (sel)
            cv_round(x - 2, y0 - 2, 20, 32, 6, K_CHORD);       /* the key being edited: a teal ring */
        cv_round(x, y0, 16, 28, 3, hot ? K_CHORD : K_KEY_E);   /* the key's lit edge */
        cv_round(x + 1, y0 + 1, 14, 26, 2, (on || sel) ? K_CHORD : (hot ? K_CHORD_T : K_KEY));
        chord_name(proj.pad_root[p], 0, t);
        text_c(x + 8, y0 + 1, &FONT_XS, t, on ? K_WHITE : K_KEY_T);
        text_c(x + 8, y0 + 13, &FONT_XS, proj.pad_type[p] ? OM_TYPE_NAME[proj.pad_type[p]] : "", on ? K_WHITE : K_DIM);
    }
}

/* one row of chord labels, off the rhythm page, much taller: a real piano keyboard -- the white bed
 * fills the row edge to edge, level with the knob box below; the fine lines between the white keys
 * run through it, and where no black key falls (B-C and E-F) the seam stands a touch wider, so the
 * row reads as a keyboard; the eleven labels stand as the dark keys where the piano's black keys sit
 * -- grouped 3-2-3-2-1 -- and the whole name stands up in the key, one letter a line ("Csus4" top to
 * bottom), the lines as close as they fit; the strings above are smaller to make the room */
static void draw_pads_tall(int32_t y0, int32_t h)
{
    /* the keyboard: 16 white keys over the bed, F to G -- the bare E at the left end went, its space
     * given to the keys, which are a touch wider now. The black keys sit on the seams between the
     * white keys -- F# G# A# | C# D# | F# G# A# | C# D# | F# -- the 3-2-3-2-1 grouping; the seams with
     * no black key (B-C, E-F) are where the wider dividing lines go */
    static const uint8_t BK[NPADS] = {1, 2, 3, 5, 6, 8, 9, 10, 12, 13, 15};
    static const uint8_t NAT[4] = {4, 7, 11, 14};
    int bed = 12, keyH = h - bed, p, i;
    cv_rect(4, y0, 232, h, K_WHITE);                    /* the white keyboard, edge to edge with the box below */
    for (i = 1; i <= 15; i++)                           /* the fine lines between the white keys */
        cv_rect(4 + (int32_t)(i * 232 / 16), y0, 1, h, K_BG);
    for (i = 0; i < 4; i++)                             /* the natural seams: B-C and E-F, a touch wider */
        cv_rect(4 + (int32_t)(NAT[i] * 232 / 16), y0, 2, h, K_BG);
    for (p = 0; p < NPADS; p++) {
        char t[12];
        int32_t x = 4 + (int32_t)(BK[p] * 232 / 16) - 6;   /* the dark key, centred on its seam */
        int on = ui.pad == p, sel = ui.view == V_PADS && ui.pad_sel == p, hot = on || ui.pad_last == p || sel;
        int n, pitch;
        if (sel)
            cv_round(x - 2, y0 - 2, 17, keyH + 2, 5, K_CHORD);       /* the key being edited: a teal ring */
        cv_round(x, y0, 13, keyH, 2, hot ? K_CHORD : K_KEY_E);       /* the key's lit edge */
        cv_round(x + 1, y0 + 1, 11, keyH - 2, 1, (on || sel) ? K_CHORD : (hot ? K_CHORD_T : K_KEY));
        chord_name(proj.pad_root[p], proj.pad_type[p], t);
        n = str_len_(t);
        {   /* the name stands up in the key, one letter a line: the bigger face for the short
             * names most chords carry, the small face when a name runs long (sus4, maj9 ...) */
            const felucca_font_t *f = n <= 3 ? &FONT_S : &FONT_XS;
            pitch = (keyH - 4) / n;
            if (pitch > (int)f->h)
                pitch = (int)f->h;
            int32_t y = y0 + (keyH - ((n - 1) * pitch + (int)f->h)) / 2;
            for (i = 0; i < n; i++) {
                char c[2] = {t[i], 0};
                text_c(x + 6, y + i * pitch, f, c, on ? K_WHITE : K_KEY_T);
            }
        }
    }
}

/* The chord-edit list: when a Chords-page knob turns, its choices appear as a grid panel over the
 * strings and the keyboard, the current choice lit. It stays while the knob turns, a moment after. */
static void draw_pad_popup(void)
{
    char items[24][8];                        /* the largest chord family (major, 24) */
    int knob = ui.popup_knob, n = 0, sel = -1, i;
    const char *title;
    if (knob == 0) {                                /* the root: the twelve keys, C to B */
        title = "ROOT";
        n = 12;
        for (i = 0; i < 12; i++) {
            const char *nm = OM_NOTE_NAME[i];
            int k = 0;
            while (k < 7 && *nm)
                items[i][k++] = *nm++;
            items[i][k] = 0;
        }
        sel = proj.pad_root[ui.pad_sel];
    } else {
        int cat = cat_of(VIEW_KNOB[V_PADS][knob]);
        const uint8_t *list = CATS[cat];
        int len = CAT_LEN[cat], type = proj.pad_type[ui.pad_sel];
        title = cat == 0 ? "MAJOR" : cat == 1 ? "MINOR" : "OTHER";
        n = len;
        for (i = 0; i < len; i++) {
            int t = list[i];
            const char *nm = OM_TYPE_NAME[t];
            if (t == CH_MAJ)                           /* the plain triad shows the root's letter */
                nm = OM_NOTE_NAME[(proj.pad_root[ui.pad_sel] + proj.par[P_TRANSPOSE] + 12) % 12];
            int k = 0;
            while (k < 7 && *nm)
                items[i][k++] = *nm++;
            items[i][k] = 0;
            if (t == type)
                sel = i;
        }
    }
    {
        const felucca_font_t *f = &FONT_XS;
        int rows = (n + 5) / 6, cols = (n + rows - 1) / rows;
        int32_t px = 6, py = 34, pw = 228, ph = 106, th = f->h;
        int32_t cw = pw / cols, chh = (ph - th - 4) / rows;
        cv_round(px - 2, py - 2, pw + 4, ph + 4, 6, K_LINE);
        cv_round(px, py, pw, ph, 5, K_PANEL);
        text_c(120, py + 2, f, title, K_DIM);
        for (i = 0; i < n; i++) {
            int r = i / cols, c = i % cols;
            int32_t cx = px + c * cw, cy = py + th + 4 + r * chh;
            if (i == sel)
                cv_round(cx + 2, cy + 1, cw - 4, chh - 2, 3, K_CHORD);
            text_c(cx + cw / 2, cy + (chh - th) / 2, f, items[i], i == sel ? K_WHITE : K_TEXT);
        }
    }
}

static void draw_transpose_popup(void);

static int g_main_redrew;                  /* did draw_main composite this frame? the popup rides on it */
static uint32_t g_sig_tp = 0xFFFFFFFFu;   /* the transpose popup's last drawn value */
static void draw_main(void)
{
    char name[16], notes[24];
    uint32_t h = hash(2166136261u, ui.view), s;
    g_main_redrew = 0;
    for (s = 0; s < OM_NSTR; s++)
        h = hash(h, (uint32_t)(om_str_level[s] * 24.0f) | (uint32_t)om_str_note[s] << 8);
    h = hash(hash(h, (uint32_t)ui.pad | ui.pad_sel << 8 | ui.root << 16 | ui.type << 24),
             (uint32_t)proj.par[P_TRANSPOSE] << 8 | (uint32_t)(om_chord_level * 8.0f));
    h = hash(h, (uint32_t)(uint8_t)ui.pad_last);   /* the last chord played: its slab stays marked */
    for (s = 0; s < NPADS; s++)
        h = hash(h, proj.pad_root[s] | proj.pad_type[s] << 4);
    h = hash(h, (uint32_t)ui.saving | (uint32_t)ui.save_slot << 8 | (uint32_t)ui.save_ask << 15 |
                   (uint32_t)ui.prog << 16 | (uint32_t)ui.patch_ask << 23 | (uint32_t)ui.discard_ask << 24);
    if (ui.view == V_RHYTHM)
        h = hash(hash(h, om_playing ? om_step : 255u), (uint32_t)proj.par[P_RHYTHM]);
    h = hash(h, (uint32_t)(ui.popup_knob >= 0 && plat_ms() < ui.popup_until) |
                   (uint32_t)(ui.popup_knob + 1) << 8);   /* the list opening and closing each redraw */
    h = hash(h, theme_gen);
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    g_main_redrew = 1;
    cv_begin(240, MAIN_H, K_BG);
    chord_name(ui.root, ui.type, name);
    {   /* the chord: its name, big, and its notes */
        uint8_t hp[OM_NSTR], cn[OM_NCHORD], bn;
        int i, k = 0;
        uint16_t c = mix(K_TEXT, K_CHORD, (int)(om_chord_level * 16.0f));
        int32_t x = 12;
        const char *tn = OM_TYPE_NAME[ui.type];
        name[str_len_(name) - str_len_(tn)] = 0;        /* the root, big and high; the type beside it */
        x = cv_text(x, 0, &FONT_L, name, c);
        x = cv_text(x + 2, 12, &FONT_B, tn, c);
        if (ui.prog) {                             /* the progression browsed, small, right beside the
                                                    * chord's name: PAT 1 .. PAT 98 for the user's */
            char t[10];
            const char *p = "PAT ";
            int pk = 0;
            while (*p)
                t[pk++] = *p++;
            itoa_u((uint32_t)ui.prog, t + pk);
            if (prog_changed((int)ui.prog)) {    /* the pattern was edited: a * beside the name */
                int L = str_len_(t);
                t[L] = '*';
                t[L + 1] = 0;
            }
            cv_text(x + 10, 12, &FONT_XS, t, K_DIM);
        }
        om_voicing(ui.root, ui.type, proj.par[P_TRANSPOSE], proj.par[P_OCTAVE], hp, cn, &bn);
        for (i = 0; i < OM_TYPE_NTONES[ui.type]; i++) {
            const char *n = OM_NOTE_NAME[cn[i] % 12];
            if (i)
                notes[k++] = ' ';
            while (*n)
                notes[k++] = *n++;
        }
        notes[k] = 0;
        cv_text(240 - 12 - text_w(&FONT_S, notes), 10, &FONT_S, notes, K_DIM);
    }
    if (ui.view == V_RHYTHM) {
        draw_rhythm(48, 58);
        draw_pads(112);                           /* the rhythm page keeps the old format */
    } else {
        draw_strings(38, 20);                     /* up, to make room for the taller labels below */
        draw_pads_tall(68, 74);
        if (ui.view == V_PADS && ui.popup_knob >= 0 && ui.popup_knob < 4 &&
            plat_ms() < ui.popup_until)
            draw_pad_popup();                     /* the list, while the knob turns */
    }
    if (proj.par[P_TRANSPOSE]) {                   /* the transpose's own value, small, left under the
                                                     chord's big name, even between it and the strings
                                                     ("+1", "-2") */
        char t[4];
        int tv = proj.par[P_TRANSPOSE], k = 0;
        t[k++] = tv > 0 ? '+' : '-';
        t[k++] = (char)('0' + (tv < 0 ? -tv : tv));   /* the range is -6..6, one digit */
        t[k] = 0;
        cv_text(12, 26, &FONT_XS, t, K_DIM);
    }
    if (ui.saving) {                             /* the save popup: the user's number; picking: SAVE
                                                  * again saves, asking: OCT- no / OCT+ yes */
        cv_round(34, 40, 172, 72, 6, K_LINE);
        cv_round(36, 42, 168, 68, 5, K_PANEL);
        text_c(120, 46, &FONT_XS, ui.save_ask ? "OVERWRITE SAVED PRESET?" : "SAVE TO PAT", K_DIM);
        {
            char t[4];
            itoa_u((uint32_t)ui.save_slot, t);
            text_c(120, 58, &FONT_L, t, K_TEXT);
        }
        if (ui.save_ask) {
            text_c(76, 98, &FONT_XS, "OCT- NO", K_DIM);
            text_c(168, 98, &FONT_XS, "OCT+ YES", K_CHORD);
        } else {
            text_c(120, 98, &FONT_XS, "SAVE AGAIN TO SAVE", K_DIM);
        }
    }
    if (ui.patch_ask) {                          /* REC over a patch already in use: REC again confirms */
        cv_round(34, 40, 172, 72, 6, K_LINE);
        cv_round(36, 42, 168, 68, 5, K_PANEL);
        text_c(120, 46, &FONT_XS, "OVERWRITE PATCH?", K_DIM);
        {
            char t[4];
            itoa_u((uint32_t)proj.patch, t);
            text_c(120, 58, &FONT_L, t, K_TEXT);
        }
        text_c(120, 98, &FONT_XS, "PRESS REC AGAIN", K_CHORD);
    }
    if (ui.discard_ask) {                        /* turning PRESETS over edited chords: OCT- no / OCT+ yes */
        cv_round(34, 60, 172, 60, 6, K_LINE);
        cv_round(36, 62, 168, 56, 5, K_PANEL);
        text_c(120, 70, &FONT_XS, "DISCARD EDITS?", K_DIM);
        text_c(76, 100, &FONT_XS, "OCT- NO", K_DIM);
        text_c(168, 100, &FONT_XS, "OCT+ YES", K_CHORD);
    }
    cv_blit(0, MAIN_Y);
}

/* The transpose list: a thin window, one line of numbers -6 to +6, the choice lit as usual. */
static void draw_transpose_popup(void)
{
    char t[8];
    int32_t v = proj.par[P_TRANSPOSE], k = 0;
    if (v > 0)
        t[k++] = '+';
    else if (v < 0)
        t[k++] = '-';
    itoa_u((uint32_t)(v < 0 ? -v : v), t + k);   /* itoa_u ends the string: "+3", "-2", "0" */
    const int32_t w = text_w(&FONT_L, t) + 28, h = 52;              /* the one large number, centred */
    const int32_t x0 = (240 - w) / 2, y0 = (240 - h) / 2;
    cv_begin(w, h, K_BG);
    text_c(w / 2, (h - 32) / 2, &FONT_L, t, K_TEXT);
    cv_blit(x0, y0);
}

static void draw_knobs(void)
{
    uint32_t h = hash(2166136261u, ui.view | (uint32_t)ui.touched << 8 | ui.pad_sel << 16), i;
    int now_touch = plat_ms() < ui.touch_until;
    int hl = -1;                                  /* the Chords page: which family knob the chord's
                                                   * type stands in (the box ringed in teal) */
    if (ui.view == V_PADS) {
        int c, j, t = proj.pad_type[ui.pad_sel];
        for (c = 0; c < 3 && hl < 0; c++)
            for (j = 0; j < CAT_LEN[c]; j++)
                if (CATS[c][j] == t) {
                    hl = c + 1;                    /* the family's knob is the page's second, third, fourth */
                    break;
                }
    }
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)knob_get(VIEW_KNOB[ui.view][i]));
    h = hash(h, (uint32_t)now_touch);
    h = hash(h, theme_gen);
    h = hash(h, (uint32_t)(ui.popup_knob >= 0 && plat_ms() < ui.popup_until) |
                   (uint32_t)(ui.popup_knob + 1) << 8);   /* the list opens and closes: the boxes
                                                           * repaint under it and return after it */
    if (h == ui.sig[2])
        return;
    ui.sig[2] = h;
    cv_begin(240, KNB_H, K_BG);
    cv_round(4, 2, 232, KNB_H - 6, 6, K_PANEL);
    for (i = 0; i < 4; i++) {
        int k = VIEW_KNOB[ui.view][i], lo, hi, v;
        int32_t x = (int32_t)i * 60, cx = x + 30, bw;
        int hot = now_touch && ui.touched == (int)i;
        char t[16];
        if (k == K_NONE)
            continue;
        if (i)
            cv_rect(x, 14, 1, KNB_H - 30, K_LINE);
        if ((int)i == hl) {                        /* the box the current chord's family turns: a teal ring */
            cv_round(x + 2, 4, 56, KNB_H - 10, 4, K_CHORD);
            cv_round(x + 4, 6, 52, KNB_H - 14, 3, K_PANEL);
        }
        knob_range(k, &lo, &hi);
        v = knob_get(k);
        text_c(cx, 6, &FONT_XS, knob_name(k), hot ? K_TEXT : K_DIM);
        knob_text(k, t);
        {   /* the value: big, unless it has lower case (the big face has none) or is long */
            const char *q = t;
            int lower = 0;
            for (; *q; q++)
                lower |= *q >= 'a' && *q <= 'z';
            if (lower || text_w(&FONT_M, t) > 56)
                text_c(cx, 26, &FONT_B, t, hot ? K_HARP : K_TEXT);
            else
                text_c(cx, 22, &FONT_M, t, hot ? K_HARP : K_TEXT);
        }
        bw = hi > lo ? (int32_t)(44 * (v - lo) / (hi - lo)) : 0;
        cv_round(cx - 22, 50, 44, 6, 3, K_LINE);        /* the track */
        if (lo < 0) {                                /* centred values: a bar from the middle; the fill
                                                      * stands in the theme's chord blue at rest and while
                                                      * turning (the harp colour matched the track in Cool) */
            int32_t m = cx - 22 + 44 * (0 - lo) / (hi - lo), e = cx - 22 + bw;
            cv_round(e < m ? e : m, 50, (e < m ? m - e : e - m) + 6, 6, 3, K_CHORD);
        } else if (bw) {
            cv_round(cx - 22, 50, bw < 6 ? 6 : bw, 6, 3, K_CHORD);
        }
    }
    cv_blit(0, KNB_Y);
}

static void leds(void)
{
    uint32_t b = 0, k = 0, i;
    static const uint8_t VIEW_BTN[NVIEWS] = {B_HOME, B_SEQ, B_FX, B_SEL, B_GLO, B_GLO, B_LFO, B_ENV};
    b |= 1u << VIEW_BTN[ui.view];
    if (om_playing)
        b |= (om_step & 3u) < 2u ? 1u << B_PLAY : 0u;
    else if (ui.armed && (ui.frame / 8u) & 1u)
        b |= 1u << B_PLAY;
    if (proj.sync)
        b |= 1u << B_REC;
    if (proj.hold)
        b |= 1u << B_ARP;
    if (proj.leds) {
        if (ui.pad >= 0)
            k |= 1u << BLACK_K[ui.pad];
        for (i = 0; i < OM_NSTR; i++)
            if (om_str_level[i] > 0.2f)
                k |= 1u << WHITE_K[i];
    }
    plat_glow(proj.leds == 1);
    plat_leds(b, k);
}

/* ------------------------------------------------------ screen reader --- */
/* The screen as text for a screen reader on the computer (announce.c; fm1-reader): a page once it settles,
 * with its knobs; a knob's value as it turns; the chord a button (or MIDI) plays; play and stop; what a
 * button did (say). WHERE (the reader asks, or it has just started listening) is everything on the screen.
 * Nothing is built while no reader listens. */
#define SP_NV (P_NPARAMS + 11)                 /* the values watched: the parameters, the button's root and its three
                                                * type families, lights, strings, the instrument, the touch knobs, the patch */
static struct {
    uint32_t ctx;                              /* the page, hashed: a change is said */
    int32_t chord;                             /* the chord said last: button | root | type, -1 none */
    uint8_t prog;                              /* the progression browsed, said last */
    int16_t slot;                              /* the save popup's slot, said last */
    int16_t val[SP_NV];
    int8_t playing, armed;
    uint8_t started;
} sp OM_POOL;
static char sp_buf[ANN_MAX + 1] OM_POOL;
static uint32_t sp_n;
/* the chord types in words: the screen's "m" and "M7" differ only in capitals, which the words file ignores */
static const char *const TYPE_SAID[CH_NTYPES] = {"major",     "minor",       "7",
                                                 "major 7",  "minor 7",     "diminished",
                                                 "augmented","suspended 4", "add 9",
                                                 "suspended 2", "6",          "minor 6",
                                                 "6 9",         "7 suspended 4", "7 flat 5",
                                                 "7 sharp 5",  "minor 7 flat 5", "diminished 7",
                                                 "9",          "major 9",    "7 flat 9",
                                                 "7 sharp 9",  "11",         "13",
                                                 "13 suspended 4", "minor 11", "minor 13",
                                                 "sharp 11", "minor 9",
                                                 "major flat 5", "7 altered", "major 7",
                                                 "major flat 9", "minor add 2", "minor 6 flat 5",
                                                 "minor 6 sharp 5", "minor 7 sharp 5", "minor major 7",
                                                 "minor 9 major 7",
                                                 "major 7 flat 5", "major 7 sharp 5",
                                                  "13 flat 9", "9 13", "minor 6 9",
                                                  "major 7 sharp 11", "7 flat 13", "7 suspended flat 9",
                                                   "seq 1", "seq 2", "seq 3", "seq 4",
                                                    "sc 1", "sc 2", "sc 3", "sc 4", "sc 5"};

static void sp_cat(const char *s)
{
    while (*s && sp_n < ANN_MAX)
        sp_buf[sp_n++] = *s++;
    sp_buf[sp_n] = 0;
}
static int sp_knob_of(int i) { return i < P_NPARAMS ? i : K_PADROOT + (i - P_NPARAMS); }
static void sp_knob(int k)                     /* "Voice 1 80", "Maj major 7" */
{
    char t[16];
    sp_cat(knob_name(k));
    sp_cat(" ");
    if (cat_of(k) >= 0) {
        sp_cat(TYPE_SAID[knob_get(k)]);        /* the type family: says its chord in words */
    } else {
        knob_text(k, t);
        sp_cat(t);
    }
}
static void sp_chord(int root, int type)       /* "C# minor 7" (transposed, as the screen shows it) */
{
    sp_cat(OM_NOTE_NAME[((root + proj.par[P_TRANSPOSE]) % 12 + 12) % 12]);
    sp_cat(" ");
    sp_cat(TYPE_SAID[type]);
}

/* the page: its name, and its knobs; all: the header and the chord too. The save popup stands for
 * the page while it is up. */
static void sp_screen(int all)
{
    char t[12];
    int i;
    sp_n = 0;
    sp_buf[0] = 0;
    if (ui.saving) {
        sp_cat(ui.save_ask ? "Save popup, overwrite user " : "Save popup, user ");
        itoa_u((uint32_t)ui.save_slot, t);
        sp_cat(t);
        return;
    }
    if (ui.patch_ask) {                          /* the overwrite question stands for the page while up */
        sp_cat("Patch overwrite popup, are you sure? press REC again to confirm, patch ");
        itoa_u((uint32_t)proj.patch, t);
        sp_cat(t);
        return;
    }
    sp_cat(VIEW_NAME[ui.view]);
    sp_cat(" page");                           /* "Play page": not the transport's "Play" */
    if (ui.view == V_PADS) {
        sp_cat(", button ");
        itoa_u(ui.pad_sel + 1u, t);
        sp_cat(t);
    }
    for (i = 0; i < 4; i++)
        if (VIEW_KNOB[ui.view][i] != K_NONE) {
            sp_cat(i ? ", " : ": ");
            sp_knob(VIEW_KNOB[ui.view][i]);
        }
    if (!all)
        return;
    sp_cat(". Chord ");                        /* the big name in the middle, then the header */
    sp_chord(ui.root, ui.type);
    sp_cat(". Rhythm ");
    sp_cat(om_rhythm(proj.par[P_RHYTHM])->name);
    sp_cat(", tempo ");
    if (om_ext) {
        sp_cat("EXT");
    } else {
        itoa_u((uint32_t)proj.par[P_TEMPO], t);
        sp_cat(t);
    }
    sp_cat(om_playing ? ", playing" : ui.armed ? ", waiting for a chord" : ", stopped");
    if (proj.hold)
        sp_cat(". Chord hold on");
    if (proj.sync)
        sp_cat(". Sync start on");
}

static uint32_t sp_ctx_sig(void) { return hash(hash(2166136261u, ui.view), ui.view == V_PADS ? ui.pad_sel : 0u); }
static int32_t sp_chord_now(void) { return ui.pad == -1 ? -1 : (int32_t)((uint8_t)ui.pad | ui.root << 8 | ui.type << 16); }
static void sp_snap(void)
{
    int i;
    for (i = 0; i < SP_NV; i++)
        sp.val[i] = (int16_t)knob_get(sp_knob_of(i));
    sp.chord = sp_chord_now();
    sp.prog = ui.prog;                          /* said by the progression itself, not as a knob */
    sp.slot = (int16_t)ui.save_slot;            /* (a save said the slot: not again as one) */
    sp.playing = (int8_t)om_playing;
    sp.armed = (int8_t)ui.armed;
}

static void speak(void)
{
    uint32_t now = plat_ms(), c;
    int where = ann_where(), i, changed = -1;
    int32_t ch;
    if (!ann_on()) {
        sp.started = 0;
        sp_said = 0;
        return;
    }
    if (!sp.started || where) {                       /* everything on the screen */
        sp.started = 1;
        sp.ctx = sp_ctx_sig();
        sp_snap();
        sp_screen(1);
        ann_say(sp_buf, 0, ANN_NOW);
        sp_said = 0;
        return;
    }
    if (sp_said) {                                    /* a button said what it did (and what it changed) */
        sp_said = 0;
        sp_snap();
        return;
    }
    if (om_playing != sp.playing) {
        sp.playing = (int8_t)om_playing;
        ann_say(om_playing ? "Play" : "Stop", 0, ANN_NOW);
    }
    c = sp_ctx_sig();
    if (c != sp.ctx) {                                /* a new page: said when it settles */
        sp.ctx = c;
        sp_snap();
        sp_screen(0);
        ann_later(sp_buf, ANN_NOW, 200u, now);
        return;
    }
    if (ui.prog != sp.prog) {                         /* the progression browsed (the PRESETS knob) */
        char t[12];
        sp.prog = ui.prog;
        sp_snap();                                    /* the buttons' new chords: not said as knob turns */
        sp_n = 0;
        if (ui.prog) {
            sp_cat("PAT ");
            itoa_u((uint32_t)ui.prog, t);
            sp_cat(t);
        } else {
            sp_cat("Default progression");            /* the factory's: the first slot, never saved over */
        }
        ann_say(sp_buf, 0, ANN_NOW);
        return;
    }
    if (ui.saving && ui.save_slot != sp.slot) {       /* the popup's slot picker (PRESETS) */
        char t[12];
        sp.slot = (int16_t)ui.save_slot;
        sp_n = 0;
        sp_cat("PAT ");
        itoa_u((uint32_t)ui.save_slot, t);
        sp_cat(t);
        ann_say(sp_buf, 0, ANN_NOW);
        return;
    }
    for (i = 0; i < SP_NV; i++) {                     /* a knob turning (or an encoder) */
        int v = knob_get(sp_knob_of(i));
        if (v != sp.val[i]) {
            sp.val[i] = (int16_t)v;
            if (changed < 0)
                changed = i;
        }
    }
    ch = sp_chord_now();
    if (changed >= 0) {
        int k = sp_knob_of(changed);
        sp.chord = ch;                                /* (a root or a type turned: the readout says it) */
        if (ui.view == V_PADS && ui.touched >= 0 && now < ui.touch_until &&
            cat_of(VIEW_KNOB[V_PADS][ui.touched]) >= 0)
            k = VIEW_KNOB[V_PADS][ui.touched];        /* which family knob turned: say that one */
        sp_n = 0;
        sp_knob(k);
        ann_later(sp_buf, ANN_NOW, 120u, now);
        return;
    }
    if (ch != sp.chord) {                             /* a chord played: its name */
        sp.chord = ch;
        if (ch >= 0) {
            sp_n = 0;
            sp_chord(ui.root, ui.type);
            ann_say(sp_buf, 0, ANN_NOW);
        }
    }
}

#ifdef OM_HOST
/* every page, knob value, chord and message as a screen reader gets them (the "speakdump" command):
 * KIND <tab> the text sent (fm1-reader/tools/audit.mjs puts it in words with web/words/ and checks it) */
static void sp_print(const char *kind, const char *t) { printf("%s\t%s\n", kind, t); }
static void speak_dump(void)
{
    static const char *const MSG[][2] = {{"UPDATE MODE IN", "3.."}, {"UPDATE MODE", "CANCELLED"}};
    uint8_t keep_view = ui.view, keep_sel = ui.pad_sel, keep_ext = om_ext;
    project_t keep = proj;
    int v, q, i, x, lo, hi;
    for (v = 0; v < NVIEWS; v++)
        for (q = 0; q < (v == V_PADS ? NPADS : 1); q++) {
            ui.view = (uint8_t)v;
            ui.pad_sel = (uint8_t)q;
            sp_screen(0);
            sp_print("SCREEN", sp_buf);
            for (i = 0; i < 4; i++) {
                int k = VIEW_KNOB[v][i];
                if (k == K_NONE || (v == V_PADS && q))
                    continue;
                knob_range(k, &lo, &hi);
                for (x = lo; x <= hi; x++) {
                    if (k == K_KF && x == 1)
                        continue;                /* the 1-below step is gone: the dump skips it */
                    if (k < P_NPARAMS)
                        proj.par[k] = (int16_t)x;
                    else if (k == K_PADROOT)
                        proj.pad_root[0] = (uint8_t)x;
                    else if (cat_of(k) >= 0)
                        proj.pad_type[0] = (uint8_t)x;
                    else if (k == K_LEDS)
                        proj.leds = (uint8_t)x;
                    else if (k == K_INST)
                        proj.voice = (uint8_t)x;
                    else if (k == K_VEL)
                        proj.velocity = (uint8_t)x;
                    else if (k == K_THEME)
                        proj.theme = (uint8_t)x;
                    else if (k == K_KF)
                        proj.keyfollow = (uint8_t)x;
                    else if (k == K_PATCH)
                        proj.patch = (uint8_t)x;
                    else
                        proj.strings = (uint8_t)x;
                    sp_n = 0;
                    sp_knob(k);
                    sp_print("KNOB", sp_buf);
                }
                proj = keep;
            }
        }
    ui.view = V_PLAY;
    for (x = 0; x < 4; x++) {                         /* WHERE: stopped, playing, waiting, the clock from MIDI */
        proj.hold = proj.sync = (uint8_t)(x & 1);
        om_ext = (uint8_t)(x == 3);
        om_playing = (uint8_t)(x == 1 || x == 3);
        ui.armed = (uint8_t)(x == 2);
        sp_screen(1);
        sp_print("WHERE", sp_buf);
    }
    proj = keep;
    om_ext = keep_ext;
    om_playing = 0;
    ui.armed = 0;
    for (x = 0; x < 12; x++)
        for (i = 0; i < CH_NTYPES; i++) {
            sp_n = 0;
            sp_chord(x, i);
            sp_print("CHORD", sp_buf);
        }
    for (i = 0; i < (int)(sizeof MSG / sizeof MSG[0]); i++) {   /* main_fm1.c's (not in the simulator) */
        msg_text(MSG[i][0], MSG[i][1], sp_buf);
        sp_print("MSG", sp_buf);
    }
    ui.view = keep_view;
    ui.pad_sel = keep_sel;
}
#endif

/* the boot splash: OMNIVAVE fills the screen, OMNI over VAVE. The letters draw in one at a time over
 * one second, off-white with a touch of the theme's accent, each landing under a brief white glimmer on
 * its top. It is frame driven (ui_frame draws it), so it animates on the emu and the host sim too */
static uint32_t splash_t0;
static uint8_t splash_on;
static uint32_t splash_step = 0xFFFFFFFFu;    /* the last letter step drawn; the splash only repaints on a change */

/* one handwriting letter: a pen polyline (and the join to the next letter) in 240x120 row coords,
 * points stored x,y interleaved */
typedef struct {
    int16_t xy[16];
    uint8_t n;                       /* pen points */
    int16_t tx, ty;                  /* join from this letter's end to the next letter's start */
} cursive_t;

/* "omni" and "vave" as connected cursive pen strokes, drawn in the splash */
static const cursive_t CURS_OMNI[4] = {
    {{62, 58, 52, 50, 44, 58, 50, 68, 60, 62, 56, 52, 0, 0, 0, 0}, 6, 66, 68},    /* o */
    {{66, 68, 66, 56, 70, 50, 74, 56, 74, 68, 78, 50, 82, 56, 82, 68}, 8, 86, 68}, /* m */
    {{86, 68, 86, 56, 90, 50, 94, 56, 94, 68, 0, 0, 0, 0, 0, 0}, 5, 98, 68},      /* n */
    {{98, 68, 98, 56, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 2, 0, 0},             /* i (+ dot) */
};
static const cursive_t CURS_VAVE[4] = {
    {{52, 56, 58, 68, 64, 56, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 3, 68, 62},         /* v */
    {{70, 58, 64, 54, 60, 60, 64, 68, 70, 64, 70, 56, 0, 0, 0, 0}, 6, 74, 68},   /* a */
    {{74, 56, 80, 68, 86, 56, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 3, 90, 62},         /* v */
    {{96, 62, 90, 56, 88, 62, 92, 68, 98, 64, 0, 0, 0, 0, 0, 0}, 5, 0, 0},       /* e */
};

/* lay one pen stroke: Catmull-Rom through the control points (smooth handwriting), slanted, thick */
static void pen(const cursive_t *c, uint16_t col, float S, float ox, float oy)
{
    int16_t px[10], py[10];
    int m = 0, i, t;
    for (i = 0; i < c->n && m < 9; i++) {
        px[m] = c->xy[2 * i];
        py[m] = c->xy[2 * i + 1];
        m++;
    }
    if (c->tx && m < 10) {
        px[m] = c->tx;
        py[m] = c->ty;
        m++;
    }
    if (m < 2)
        return;
#define P(i) (px[(i) < 0 ? 0 : (i) >= m ? m - 1 : (i)])
#define Q(i) (py[(i) < 0 ? 0 : (i) >= m ? m - 1 : (i)])
    for (i = 0; i + 1 < m; i++) {                            /* smooth each control segment */
        int32_t lx = -1, ly = -1;
        for (t = 0; t <= 4; t++) {
            float u = t / 4.0f, u2 = u * u, u3 = u2 * u;
            float x = 0.5f * (2 * P(i) + (-P(i - 1) + P(i + 1)) * u +
                              (2 * P(i - 1) - 5 * P(i) + 4 * P(i + 1) - P(i + 2)) * u2 +
                              (-P(i - 1) + 3 * P(i) - 3 * P(i + 1) + P(i + 2)) * u3);
            float y = 0.5f * (2 * Q(i) + (-Q(i - 1) + Q(i + 1)) * u +
                              (2 * Q(i - 1) - 5 * Q(i) + 4 * Q(i + 1) - Q(i + 2)) * u2 +
                              (-Q(i - 1) + 3 * Q(i) - 3 * Q(i + 1) + Q(i + 2)) * u3);
            int32_t X = (int32_t)(ox + (x + (70.0f - y) * 0.3f) * S);   /* the slant */
            int32_t Y = (int32_t)(oy + y * S);
            if (lx >= 0) {
                cv_line(lx, ly, X, Y, col);
                cv_line(lx, ly + 1, X, Y + 1, col);          /* thicken the pen */
            }
            lx = X;
            ly = Y;
        }
    }
#undef P
#undef Q
}

static void draw_cursive(const cursive_t *L, int count, int shown, uint16_t ink, uint16_t glow,
                         uint32_t el, int base)
{
    int32_t minx = 999, maxx = -999, miny = 999, maxy = -999, i, j;
    float sw, sh, S, ox, oy;
    for (i = 0; i < count; i++)                              /* bounds of the whole word: centred, sized */
        for (j = 0; j < L[i].n; j++) {
            if (L[i].xy[2 * j] < minx)
                minx = L[i].xy[2 * j];
            if (L[i].xy[2 * j] > maxx)
                maxx = L[i].xy[2 * j];
            if (L[i].xy[2 * j + 1] < miny)
                miny = L[i].xy[2 * j + 1];
            if (L[i].xy[2 * j + 1] > maxy)
                maxy = L[i].xy[2 * j + 1];
        }
    sw = (float)(maxx - minx);
    sh = (float)(maxy - miny);
    S = sw > 0.0f ? 200.0f / sw : 2.0f;
    if (sh * S > 96.0f)
        S = 96.0f / sh;
    ox = (240.0f - sw * S) / 2.0f - (float)minx * S;
    oy = (120.0f - sh * S) / 2.0f - (float)miny * S;
    for (i = 0; i < count && base + i < shown; i++) {
        const cursive_t *c = &L[i];
        uint16_t col = (el - (uint32_t)(base + i) * 125u < 120u) ? glow : ink;
        pen(c, col, S, ox, oy);
        if (i == 3 && base == 0) {                            /* the dot on the i */
            int32_t X = (int32_t)(ox + (c->xy[0] + (70 - 48) * 0.3f) * S);
            int32_t Y = (int32_t)(oy + 48 * S);
            cv_rect(X, Y, 2, 2, col);
        }
        if (col == glow) {                                    /* glimmer across the letter's top */
            int32_t t = 999, lo = 999, hi = -999;
            for (j = 0; j < c->n; j++) {
                int32_t Y = (int32_t)(oy + c->xy[2 * j + 1] * S);
                int32_t X = (int32_t)(ox + c->xy[2 * j] * S);
                if (Y < t)
                    t = Y;
                if (X < lo)
                    lo = X;
                if (X > hi)
                    hi = X;
            }
            cv_rect(lo, t, hi - lo, 2, RGB(255, 255, 255));
        }
    }
#undef CX
}

/* the splash face carries only the logo's letters, in SP_CHARS order; map a character to its glyph */
static int sp_idx(char c)
{
    static const char S[] = "OMNAIVE";
    int i;
    for (i = 0; i < 7; i++)
        if (S[i] == c)
            return i;
    return 0;
}

/* draw one glyph (the splash face is indexed, not first..last), returns the next pen x */
static int32_t cv_glyph(int32_t x, int32_t y, const felucca_font_t *f, int gi, uint16_t c)
{
    uint32_t r = c >> 11, g = (c >> 5) & 63u, b = c & 31u;
    uint32_t w = f->bw[gi], bpr = (w + 1u) / 2u, gx, gy;
    const uint8_t *gd = f->data + f->off[gi];
    for (gy = 0; gy < f->h; gy++)
        for (gx = 0; gx < w; gx++) {
            uint32_t a = gd[gy * bpr + gx / 2u];
            a = (gx & 1u) ? (a & 15u) : (a >> 4);
            if (!a)
                continue;
            int32_t px = x - f->pad + (int32_t)gx, py = y + (int32_t)gy + cv_oy;
            if ((uint32_t)px >= cv_w || py < cv_y0 || py >= cv_y1)
                continue;
            if (a == 15u) {
                cv_px[(uint32_t)py * cv_w + (uint32_t)px] = swap16(c);
            } else {
                uint32_t bg = swap16(cv_px[(uint32_t)py * cv_w + (uint32_t)px]);
                uint32_t br = bg >> 11, bgg = (bg >> 5) & 63u, bb = bg & 31u;
                uint32_t nr = (r * a + br * (15u - a)) / 15u, ng = (g * a + bgg * (15u - a)) / 15u,
                         nb = (b * a + bb * (15u - a)) / 15u;
                cv_px[(uint32_t)py * cv_w + (uint32_t)px] = swap16((nr << 11) | (ng << 5) | nb);
            }
        }
    return x + f->adv[gi];
}

static void draw_splash(void)
{
    static const char *const ROWS[2] = {"OMNI", "VAVE"};
    const uint32_t el = plat_ms() - splash_t0;
    const uint16_t front = RGB(0, 255, 156), back = RGB(19, 90, 116);
    const int step = 112;                                    /* the rows overlap at 111 pt */
    int shown = (int)(el / 100u) + 1, row;                    /* eight letters, faster, then a pause */
    lcd_fill(0, 0, 240, 240, RGB(14, 61, 79));
    for (row = 0; row < 2; row++) {
        const char *w = ROWS[row];
        int32_t wd = 0, x, y = row * step - row * 120, j;     /* row-local canvas Y */
        for (j = 0; w[j]; j++)
            wd += FONT_SP.adv[sp_idx(w[j])];
        x = (240 - wd) / 2;
        cv_begin(240, 120, RGB(14, 61, 79));
        for (j = 0; w[j] && row * 4 + j < shown; j++) {       /* both layers land together */
            int32_t x0 = x;
            cv_glyph(x - 2, y - 2, &FONT_SP, sp_idx(w[j]), back);
            x = cv_glyph(x, y, &FONT_SP, sp_idx(w[j]), front);
            if (el - (uint32_t)(row * 4 + j) * 100u < 100u)
                cv_rect(x0, y, x - x0, 2, RGB(255, 255, 255));
        }
        cv_blit(0, row * 120);
    }
    lcd_sync();
}

void ui_splash(void)
{
    splash_on = 1;
    splash_t0 = plat_ms();
    splash_step = 0xFFFFFFFFu;                /* force the first repaint */
}

void ui_init(void)
{
    kth = THEMES[0];                            /* the default theme, before any kth.bg is read */
    memset(&ui, 0, sizeof ui);
    ui.pad = -1;
    ui.pad_last = -1;
    ui.touched = -1;
    ui.prog = proj.prog;                         /* the progression browsed, as saved in the project */
    ui.save_slot = 1;                            /* (the save popup always sets it when it opens) */
    ui.root = proj.pad_root[1];                  /* C, the second button */
    ui.type = proj.pad_type[1];
    sound_chord();
    lcd_fill(0, 0, 240, 240, K_BG);
}

static int audio_quiet(void)   /* the save erases a flash sector IRQs off, which would drop the sound:
                                * wait until nothing is ringing, so the write lands in silence */
{
    int i;
    if (om_playing)
        return 0;
    for (i = 0; i < OM_NSTR; i++)
        if (om_str_level[i] > 0.0f)
            return 0;
    return om_chord_level <= 0.0f && om_bass_level <= 0.0f;
}

void ui_frame(void)
{
    if (splash_on) {                           /* the boot splash draws in, letter by letter */
        if (plat_ms() - splash_t0 >= 900u)     /* last E at 0.7 s, then a 0.2 s pause */
            splash_on = 0;
        else {
            /* the picture only changes when a new letter lands (every 100 ms); repainting on every frame
             * made the hardware flicker, so it redraws just on the step change */
            uint32_t st = (plat_ms() - splash_t0) / 100u;
            if (st != splash_step) {
                splash_step = st;
                draw_splash();
            }
            return;
        }
    }
    input();
    if (audio_quiet()) {                                 /* nothing is ringing: start (or keep) the silence clock */
        if (quiet_since == 0)
            quiet_since = plat_ms();
    } else {
        quiet_since = 0;                                 /* sound again: the minute starts over */
    }
    if (ui.dirty && quiet_since != 0 && plat_ms() - quiet_since >= 60000u) {  /* a full minute of silence, then save */
        if (project_save() == 0)
            ui.dirty = 0;
    }
    draw_header();
    draw_main();
    draw_knobs();
    if (ui.popup_knob == 4 && plat_ms() < ui.popup_until) {
        /* the list stands last, over all of it. It is only recomposited when its value changed or the
         * screen under it redrew, so holding it steady does not flicker on every frame */
        uint32_t hs = hash((uint32_t)proj.par[P_TRANSPOSE], 0x74A9u);
        if (hs != g_sig_tp || g_main_redrew) {
            g_sig_tp = hs;
            draw_transpose_popup();
        }
    } else
        g_sig_tp = 0xFFFFFFFFu;                   /* closed: the next opening always draws */
    leds();
    speak();
    ann_tick(plat_ms());
    ui.frame++;
}

void ui_input_only(void) { input(); }
