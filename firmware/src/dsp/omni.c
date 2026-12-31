/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument (omni.h). One compilation unit, -O2. Waves, envelope shapes, voicing and rhythms
 * after Chordian (Jan125/pb.chordian, CC0 1.0); its rates were written for 96 kHz and are converted
 * here where they are per sample (the filters), not where they are per second (the envelopes). */
#include "omni.h"
#include "fastmath.h"
#include "om_data.h"
#include "om_drums.h"
#include "om_voice.h"

#ifdef OM_HOST
#define OM_POOL
#else
#define OM_POOL __attribute__((section(".pool")))
#endif
#define BARRIER() __asm__ volatile("" ::: "memory")

#define TRI "\x7f"                             /* the triangle placeholder the font draws as a glyph */
const char *const OM_TYPE_NAME[CH_NTYPES] = {"",
                                             "m",
                                             "7",
                                             TRI "7",
                                             "m7",
                                             "dim",
                                             "aug",
                                             "sus4",
                                             "add9",
                                             "sus2",
                                             "6",
                                             "m6",
                                             "69",
                                             "7sus4",
                                             "7b5",
                                             "7#5",
                                             "m7b5",
                                             "dim7",
                                             "9",
                                             TRI "9",
                                             "7b9",
                                             "7#9",
                                             "11",
                                             "13",
                                             "13sus",
                                             "m11",
                                             "m13",
                                             "#11",
                                             "m9",
                                             "b5",
                                             "7alt",
                                             TRI "7_5",
                                             TRI "b9",
                                             "m+2",
                                             "m6b5",
                                             "m6#5",
                                             "m7#5",
                                             "m" TRI "7",
                                             "m9" TRI "7",
                                             TRI "7b5",
                                             TRI "7#5",
                                              "13b9",
                                              "9_13",
                                              "m69",
                                              TRI "#11",
                                              "7b13",
                                              "7susb9",
                                               "seq1",
                                               "seq2",
                                               "seq3",
                                               "seq4",
                                                "sc1",
                                                "sc2",
                                                "sc3",
                                                "sc4",
                                                "sc5"};
const char *const OM_NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
/* the tones (semitones over the root); the third tone of a 7th is the 7th, as on the OM. An 11th drops
 * its 9th, a 13th its 9th and 11th; a dim7's last tone (the root again) is left out, the register
 * holding it once. Unused slots are 0 and never played (OM_TYPE_NTONES). */
const uint8_t OM_TYPE_NTONES[CH_NTYPES] = {3, 3, 3, 3, 4, 3, 3, 3, 4, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
                                           4, 4, 4, 4, 4, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
                                           4, 7, 4, 4, 7, 7, 5, 12, 6};     /* the patterns: seq1..4, sc1..sc5, sounding together */
const int8_t OM_TYPE_TONES[CH_NTYPES][OM_PAT_MAX] = {
    {0, 4, 7, 0, 0},          {0, 3, 7, 0, 0},          {0, 4, 10, 0, 0},         {0, 4, 11, 0, 0},
    {0, 3, 7, 10, 0},         {0, 3, 6, 0, 0},          {0, 4, 8, 0, 0},          {0, 5, 7, 0, 0},
    {0, 4, 7, 14, 0},         {0, 2, 7, 0, 0},          {0, 4, 7, 9, 0},          {0, 3, 7, 9, 0},
    {0, 4, 9, 14, 0},         {0, 5, 7, 10, 0},         {0, 4, 6, 10, 0},         {0, 4, 8, 10, 0},
    {0, 3, 6, 10, 0},         {0, 3, 6, 9, 0},          {0, 4, 10, 14, 0},        {0, 4, 11, 14, 0},
    {0, 4, 10, 13, 0},        {0, 4, 10, 15, 0},        {0, 4, 10, 17, 0},        {0, 4, 10, 21, 0},
    {0, 5, 10, 21, 0},        {0, 3, 10, 17, 0},        {0, 3, 10, 21, 0},        {0, 4, 10, 18, 0},
    {0, 3, 10, 14, 0},        {0, 4, 6, 0, 0},          {0, 4, 10, 20, 0},        {0, 4, 7, 11, 0},
    {0, 4, 11, 13, 0},        {0, 2, 3, 7, 0},          {0, 3, 6, 9, 0},          {0, 3, 8, 9, 0},
    {0, 3, 8, 10, 0},         {0, 3, 7, 11, 0},         {0, 3, 11, 14, 0},
    {0, 4, 6, 11, 0},         {0, 4, 8, 11, 0},
    {0, 4, 10, 1, 0},         /* 13b9 */
    {0, 4, 14, 21, 0},        /* 913 */
    {0, 3, 9, 14, 0},         /* m69 */
    {0, 4, 7, 18, 0},         /* maj7 #11 */
    {0, 4, 10, 8, 0},         /* 7b13 */
    {0, 5, 10, 1, 0},         /* 7sus b9 */
    {2, 3, 7, 8, 0},          /* seq 1: D Eb G Ab over C */
    {0, 5, 3, 7, 5, 10, 7},   /* seq 2: C F Eb G F Bb G */
    {11, 0, 4, 5, 0},         /* seq 3: B C E F */
    {0, 1, -5, -4, 0},        /* seq 4: C C# G Ab (G, Ab an octave down) */
    {0, 2, 3, 5, 7, 8, 10},   /* sc 1: natural minor over C */
    {0, 2, 4, 5, 7, 9, 11},   /* sc 2: major over C */
    {0, 3, 5, 7, 10},         /* sc 3: minor pentatonic over C */
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11},  /* sc 4: chromatic */
    {0, 3, 5, 6, 7, 10}};     /* sc 5: blues over C */


static const om_param_t PARAMS[P_NPARAMS] = {
    {"Voice 1", 0, 100, 80}, {"Voice 2", 0, 100, 80}, {"Sustain", 0, 100, 50}, {"Chord", 0, 100, 0},
    {"Rhythm", 0, OM_NRHYTHM - 1, 0}, {"Tempo", 60, 240, 116}, {"Drums", 0, 100, 70}, {"Auto bass", 0, 1, 1},
    {"Mix", 0, 100, 0}, {"Time", 0, 100, 35}, {"Tune", -50, 50, 0}, {"Repeats", 0, 100, 35},
    {"Transpose", -6, 6, 0}, {"Octave", -1, 1, 0}, {"Width", 0, 100, 0}, {"MIDI out", 0, 1, 1},
    {"Shape", 0, 2, 0}, {"Rate", 0, 100, 50}, {"Tremolo", 0, 100, 0}, {"Vibrato", 0, 100, 0},
    {"Attack", 0, 150, 0}, {"Reverse", 0, 100, 0}, {"Tone", -50, 50, 0},
    {"Blend", 0, 100, 50}, {"Vol", 0, 100, 100},
};

const om_rhythm_t *om_rhythm(int i) { return &OM_RHYTHM[(unsigned)i < OM_NRHYTHM ? i : 0]; }

const om_param_t *om_param_info(int i) { return (i >= 0 && i < P_NPARAMS) ? &PARAMS[i] : &PARAMS[0]; }

static void itoa_s(int v, char *b)
{
    char t[8];
    int n = 0, neg = v < 0;
    if (neg)
        v = -v;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 6);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void om_param_text(int i, int v, char *b)
{
    static const char *const ONOFF[2] = {"Off", "On"};
    static const char *const SHAPE[3] = {"Sine", "Tri", "Sq"};
    const char *s = 0;
    if (i == P_RHYTHM)
        s = OM_RHYTHM[v < 0 ? 0 : v % OM_NRHYTHM].name;
    else if (i == P_LFO_SHAPE)
        s = SHAPE[v < 0 ? 0 : v > 2 ? 2 : v];
    else if (i == P_ABC || i == P_MIDI)
        s = ONOFF[v ? 1 : 0];
    else if (i == P_REVERSE && !v)
        s = ONOFF[0];                         /* 0 is off; above it the knob sets the swell's length */
    if (s) {
        int k = 0;
        while (s[k] && k < 9) {
            b[k] = s[k];
            k++;
        }
        b[k] = 0;
        return;
    }
    if ((i == P_TRANSPOSE || i == P_OCTAVE || i == P_TUNE) && v > 0) {
        *b++ = '+';
    }
    itoa_s(v, b);
}

/* ---- the instruments (om_voice.h): voice 0 the harp's own waves and shimmer (OMNI); the imported ones
 * a single-cycle wave each, or a one-shot sample played from its start at each pluck, at the note's
 * pitch. The ALGORITHM knob cycles them (om_voice / proj.voice). */
const char *const OM_VOICE_NAME[OM_NVOICE] = {"OMNI", "Banjo", "Tri", "RMI", "Reso", "Bell",
                                              "Tri dot", "Popcorn", "Xylo"};

typedef struct {
    const float *wave;             /* the single-cycle table (100 positions) a wave voice plays */
    const float *base, *mod;       /* voice 0's shimmer pair: x1 = base + mod*m; 0: x1 is the wave, tremoloed by m */
    float shimmer;                 /* the tremolo's depth (the harp and the imported waves: full; the one-shots: none) */
    float gain;                    /* the voice's level trim: the dense wavetables sit lower, at the harp's energy */
    const int16_t *sample;         /* a one-shot sample voice, played at the note's pitch from its start */
    uint32_t slen;
    int sref;                      /* the sample's recorded note (MIDI) */
} om_voice_t;

static const om_voice_t VOICES[OM_NVOICE] = {
    {OM_WAVE_HARP, OM_WAVE_HARP_BASE, OM_WAVE_HARP_MOD, 1.0f, 1.0f, 0, 0, 0},   /* OMNI: the harp's own waves */
    {OM_WAVE_BANJO, 0, 0, 1.0f, 1.0f, 0, 0, 0},
    {OM_WAVE_TRI, 0, 0, 1.0f, 0.85f, 0, 0, 0},
    {OM_WAVE_RMI, 0, 0, 1.0f, 0.75f, 0, 0, 0},
    {OM_WAVE_RESO, 0, 0, 1.0f, 0.77f, 0, 0, 0},
    {OM_WAVE_BELL, 0, 0, 1.0f, 0.85f, 0, 0, 0},
    {0, 0, 0, 0.0f, 1.0f, OM_SAMPLE_TRIDOT, (uint32_t)(sizeof OM_SAMPLE_TRIDOT / sizeof OM_SAMPLE_TRIDOT[0]),
     OM_SAMPLE_TRIDOT_REF},
    {0, 0, 0, 0.0f, 1.0f, OM_SAMPLE_POPCORN, (uint32_t)(sizeof OM_SAMPLE_POPCORN / sizeof OM_SAMPLE_POPCORN[0]),
     OM_SAMPLE_POPCORN_REF},
    {0, 0, 0, 0.0f, 1.0f, OM_SAMPLE_XYLO, (uint32_t)(sizeof OM_SAMPLE_XYLO / sizeof OM_SAMPLE_XYLO[0]),
     OM_SAMPLE_XYLO_REF},
};

/* ------------------------------------------------------------- voicing --- */
static int fold(int pc, int lo) { return lo + (((pc - lo) % 12) + 12) % 12; }

void om_voicing(int root, int type, int transpose, int octave, uint8_t harp[OM_NSTR], uint8_t chord[OM_NCHORD],
                uint8_t *bass)
{
    int ty = (unsigned)type < CH_NTYPES ? type : 0;
    const int8_t *t = OM_TYPE_TONES[ty];
    int nt = OM_TYPE_NTONES[ty];
    int r = root + transpose, k, i;
    if (ty >= CH_SC1) {                           /* the scales run clean up the plate: the root an octave
                                                   * above the foot, every string the next note above it,
                                                   * climbing octave after octave, so a swipe up the white
                                                   * keys plays the whole scale one note at a time */
        int lo = fold(r, 54 + 12 * octave);       /* the root, an octave up from the foot of the plate */
        for (i = 0; i < OM_NSTR; i++)
            harp[i] = (uint8_t)(lo + t[i % nt] + 12 * (i / nt));
    } else {
        int w = OM_NSTR / nt;                     /* windows of nt tones each: root, 2nd, 3rd tone... */
        for (k = 0; k < w; k++)
            for (i = 0; i < nt; i++)
                harp[k * nt + i] = (uint8_t)fold(r + t[i], 42 + 12 * k + 12 * octave);
        for (i = w * nt; i < OM_NSTR; i++)        /* the keys left over: the root on top */
            harp[i] = (uint8_t)fold(r, 42 + 12 * w + 12 * octave);
    }
    for (i = 0; i < OM_NCHORD; i++)
        chord[i] = (uint8_t)(i < nt ? fold(r + t[i], 54) : 0);  /* F#3..F4, the OM's chord register */
    *bass = (uint8_t)fold(r, 36);                 /* C2..B2 */
}

/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_CHORD, C_GATE, C_STRUM, C_PLAY, C_PANIC, C_CLOCK, C_STRINGS, C_VOICE, C_TSEL };
#define QN 64u
static uint32_t q[QN];
static volatile uint32_t q_w, q_r;
static void post(uint32_t c, int a, int b)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return;                                   /* full: dropped (never, at the UI's rate) */
    q[w % QN] = c << 24 | ((uint32_t)a & 0xFFu) << 16 | ((uint32_t)b & 0xFFFFu);
    BARRIER();
    q_w = w + 1;
}
void om_set(int p, int v) { post(C_SET, p, v); }
void om_chord(int root, int type) { post(C_CHORD, root, type); }
void om_gate(int on) { post(C_GATE, on, 0); }
void om_strum(int s) { om_strum_v(s, 127); }
void om_strum_v(int s, int vel) { post(C_STRUM, s, vel); }
void om_play(int on) { post(C_PLAY, on, 0); }
void om_panic(void) { post(C_PANIC, 0, 0); }
void om_clock(int msg) { post(C_CLOCK, msg, 0); }
void om_strings(int on) { post(C_STRINGS, on, 0); }
void om_voice(int v) { post(C_VOICE, v, 0); }
void om_tsel(int v) { post(C_TSEL, v, 0); }      /* which voice (0/1) the tone filter and volume target */

/* -------------------------------------------------------------- state --- */
volatile float om_str_level[OM_NSTR];
volatile uint8_t om_str_note[OM_NSTR];        /* the note a pluck plays now */
volatile float om_chord_level, om_bass_level;
volatile uint8_t om_playing, om_step, om_steps = 32;
volatile uint8_t om_drum_hit;
volatile uint8_t om_ext;

static int16_t par[P_NPARAMS];
static float tunefac = 1.0f, v1, v2, cvol, rvol, sus_rate, mvol = 1.0f;
/* the LFO (free-running, its phase 0..1) and the envelope page: tremolo and vibrato depths, the
 * strings' gain rise rate for the attack */
static float lfo_ph, lfo_inc, trem_depth, vib_depth, atk_rate = 0.05f, rev_step = 1.0f;
static float pan_l[OM_NSTR], pan_r[OM_NSTR];
static int root, type;
static uint8_t harp_n[OM_NSTR], chord_n[OM_NCHORD], bass_n;
static uint8_t follow;                            /* om_strings(): strings still ringing follow a chord change */
static int gate;
static uint8_t voice;                             /* om_voice(): the instrument the strings play */
static int tone_mode, tone_sel;                   /* the tone filter: 0 off, 1 high-pass, 2 low-pass; the voice */
static float tone_a;                              /* its one-pole coefficient */

static float sin3[360];                       /* Chordian's shimmer shape: |sin|^0.6 */
static float shim_ph, shim_rate;
/* the shimmer's rate follows the chord's root (Chordian, Hz, C..B) */
static const float SHIM_HZ[12] = {3.761f, 2.910f, 4.275f, 4.565f, 5.050f, 6.333f, 2.843f, 3.125f, 3.162f, 3.419f,
                                  3.667f, 3.953f};

static float note_inc(int n)                   /* wave positions (100 per cycle) per sample */
{
    return 440.0f * tunefac * fm_exp2f((float)(n - 69) * (1.0f / 12.0f)) * (100.0f / OM_SR);
}

static inline float wave(const float *w, float pos)
{
    int i = (int)pos;
    float f = pos - (float)i, a = w[i], b = w[i + 1 < 100 ? i + 1 : 0];
    return a + (b - a) * f;
}
static inline float adv(float pos, float inc)
{
    pos += inc;
    while (pos >= 100.0f)
        pos -= 100.0f;
    return pos;
}

/* ---- harp strings */
typedef struct {
    float pos, inc, v, g, y1, y2, k, c, m, modamt, rv;
    float t1, t2, t3, t4;                   /* the tone filter's four one-poles (the selected voice) */
    uint16_t shim_off;
    uint8_t on, note;
} str_t;
static str_t str[OM_NSTR];

static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (par[P_MIDI])
        om_midi_out(st, d1, d2);
}

/* a string's note: its pitch and its filter (Chordian's per-note brightness, darker as the note decays) */
static void str_note(str_t *v, int n)
{
    float u = fm_exp2f((float)(n - 69) * (1.0f / 12.0f)) * tunefac,
          base = fm_maxf(((18.0f - u) / 18.0f) * 0.31f + 0.34f, 0.05f);
    v->note = (uint8_t)n;
    v->inc = note_inc(n);
    v->k = fm_powf(base, 2.85f);
}

static void strum(int s, int vel)
{
    str_t *v = &str[s];
    int n = harp_n[s];
    if (v->on && v->note != n)
        midi(0x80, v->note, 0);
    if (v->on)
        midi(0x80, n, 0);
    midi(0x90, (uint32_t)n, 100);
    if (!v->on) {
        v->y1 = v->y2 = 0.0f;
        v->g = 0.0f;
    }
    v->on = 1;
    str_note(v, n);
    v->v = 0.06f + 0.94f * fm_powf((float)vel * (1.0f / 127.0f), 1.5f); /* velocity: the harder struck,
                                                * the louder the pluck (127 is full) */
    if (par[P_REVERSE]) {                         /* reverse: the note swells up from silence, then stops
                                                    abruptly; rv counts the swell (negative: a normal note) */
        v->rv = 0.0f;
        v->g = 0.0f;
    } else
        v->rv = -1.0f;
    if (VOICES[voice].sample)
        v->pos = 0.0f;                            /* a one-shot: each pluck plays it from its start */
    {   /* the shimmer: less on the higher strings; each string its own phase (Chordian's offsets) */
        int i = s * 12 / 15;
        v->modamt = 1.0f - (float)i / 17.0f;
        v->shim_off = (uint16_t)(((i & 1) ? 27 * i : 14 * i) % 360);
    }
}

/* ---- chord and bass */
enum { E_OFF, E_DEC, E_SUS, E_REL, E_BDEC, E_CUT };
typedef struct {
    float pos, inc, v, g;
    uint8_t st, note;
} cv_t;
static cv_t chv[OM_NCHORD], bsv;
static uint8_t bass_kind;                      /* 0 root, 1 fifth, 2 third */

static int ntones(void)
{
    return OM_TYPE_NTONES[(unsigned)type < CH_NTYPES ? type : 0];
}

static int bass_note(void)
{
    const int8_t *t = OM_TYPE_TONES[type];   /* t[1] is the 3rd; on a chord without one (an 11th) it is the 5th */
    return bass_n + (bass_kind == 1 ? 7 : bass_kind == 2 ? t[1] : 0);
}

static void chord_cmd(char c)
{
    int i, nt = ntones();
    if (c == 'T' || c == 'O') {
        for (i = 0; i < nt; i++) {
            if (chv[i].st != E_OFF)
                midi(0x81, chv[i].note, 0);
            chv[i].note = chord_n[i];
            chv[i].inc = note_inc(chord_n[i]);
            chv[i].v = 1.0f;
            chv[i].st = c == 'T' ? E_DEC : E_REL;
            midi(0x91, chord_n[i], 90);
        }
    } else if (c == 'R' || c == 'N') {
        for (i = 0; i < OM_NCHORD; i++)
            if (chv[i].st != E_OFF)
                chv[i].st = c == 'R' ? E_REL : E_CUT;
    }
}

static void bass_cmd(char c, char which)
{
    if (c == 'T' || c == 'O') {
        bass_kind = which == '5' ? 1 : which == '3' ? 2 : 0;
        if (bsv.st != E_OFF)
            midi(0x82, bsv.note, 0);
        bsv.note = (uint8_t)bass_note();
        bsv.inc = note_inc(bsv.note);
        bsv.v = 1.0f;
        bsv.st = c == 'T' ? E_SUS : E_BDEC;
        midi(0x92, bsv.note, 100);
    } else if ((c == 'R' || c == 'N') && bsv.st != E_OFF) {
        bsv.st = c == 'R' ? E_REL : E_CUT;
    }
}

/* the chord changed: what sounds moves to it (the OM's chord and bass follow the buttons). The strings still
 * ringing keep their notes, or with Follow (om_strings) each goes on, legato, at the new chord's note for its
 * place on the plate */
static void retune(void)
{
    int i;
    om_voicing(root, type, par[P_TRANSPOSE], par[P_OCTAVE], harp_n, chord_n, &bass_n);
    for (i = 0; i < OM_NSTR; i++) {
        str_t *v = &str[i];
        om_str_note[i] = harp_n[i];
        if (follow && v->on && v->v > 0.0f && v->note != harp_n[i]) {   /* (a string in its last fade just ends) */
            int vel = (int)(v->v * 100.0f);
            midi(0x80, v->note, 0);
            str_note(v, harp_n[i]);
            midi(0x90, harp_n[i], (uint32_t)(vel < 1 ? 1 : vel));
        }
    }
    for (i = 0; i < OM_NCHORD; i++) {
        if (i >= ntones()) {                       /* the chord shrank: release the extra voices */
            if (chv[i].st != E_OFF) {
                midi(0x81, chv[i].note, 0);
                chv[i].st = E_OFF;
            }
            continue;
        }
        if (chv[i].st != E_OFF && chv[i].note != chord_n[i]) {
            midi(0x81, chv[i].note, 0);
            chv[i].note = chord_n[i];
            chv[i].inc = note_inc(chord_n[i]);
            midi(0x91, chord_n[i], 90);
        }
    }
    if (bsv.st != E_OFF && bsv.note != bass_note()) {
        midi(0x82, bsv.note, 0);
        bsv.note = (uint8_t)bass_note();
        bsv.inc = note_inc(bsv.note);
        midi(0x92, bsv.note, 100);
    }
    shim_rate = SHIM_HZ[((root + par[P_TRANSPOSE]) % 12 + 12) % 12] * 360.0f / OM_SR;
}

/* ---- rhythm */
typedef struct {
    uint32_t pos;
    uint8_t on;
} drum_t;
static drum_t drum[OM_NDRUM];
static int rh, rh_next, step, pulse;            /* pulse: MIDI clock, 0..5 within a step */
static float pulse_left, step_len;
static uint32_t ext_age;                         /* render calls since the last clock tick */
static const uint8_t GM_DRUM[OM_NDRUM] = {36, 75, 42, 51, 38};   /* BD, claves, closed hat, ride, snare */

static void tempo_set(void) { step_len = OM_SR * 60.0f / ((float)par[P_TEMPO] * 4.0f); }

static void do_step(void)
{
    const om_rhythm_t *r = &OM_RHYTHM[rh];
    uint8_t d = r->drum[step];
    int i;
    for (i = 0; i < OM_NDRUM; i++)
        if (d >> i & 1u) {
            drum[i].pos = 0;
            drum[i].on = 1;
            midi(0x99, GM_DRUM[i], 100);
            midi(0x89, GM_DRUM[i], 0);
        }
    om_drum_hit |= d;
    if (gate && par[P_ABC]) {
        if (r->bass[step] != '-')
            bass_cmd(r->bass[step], r->note[step]);
        if (r->chord[step] != '-')
            chord_cmd(r->chord[step]);
    }
    om_step = (uint8_t)step;
    if (++step >= r->len) {
        step = 0;
        if (rh_next != rh) {                     /* a new rhythm starts on the bar */
            rh = rh_next;
            om_steps = OM_RHYTHM[rh].len;
        }
    }
}

/* ---- delay: a stereo echo replacing the old plate reverb. The tonal send feeds two delay lines, one
 * a side; every repeat passes back through a one-pole lowpass, so each repeat is a little darker than
 * the last (the filtering builds up repeat by repeat). The feedback is capped below unity, so the
 * echoes always decay and it never self-oscillates. Stereo width separates the channels in time: at
 * zero the echo is mono, widening pushes the right channel further behind the left. Time is the delay
 * length; Repeats is the feedback. */
#define DLY_MAX 23000                    /* ~520 ms a side at 44.1 kHz */
#define DLY_OFF_MAX 661                  /* 15 ms of extra right-channel delay at full width */
static float dly_buf[2 * DLY_MAX] OM_POOL;
static int dly_i;                        /* the write head */
static int dly_t;                        /* the delay time, samples */
static int dly_off;                      /* the width's extra right-channel delay, samples */
static float dly_fb;                     /* the feedback (repeats), kept below 1 */
static float dly_mix;                    /* the wet amount */
static float dly_lpl, dly_lpr;           /* the feedback lowpass state, a side */

static inline void delay(float in, float *ol, float *or_)
{
    float *bl = dly_buf, *br = dly_buf + DLY_MAX, oldl, oldr;
    int i = dly_i, rl = i - dly_t, rr = i - dly_t - dly_off;
    if (rl < 0)
        rl += DLY_MAX;
    if (rr < 0)
        rr += DLY_MAX;
    oldl = bl[rl];
    oldr = br[rr];
    dly_lpl += 0.4f * (oldl - dly_lpl);              /* the lowpass in the feedback: repeats darken */
    dly_lpr += 0.4f * (oldr - dly_lpr);
    bl[i] = fm_flush(in + dly_fb * dly_lpl);
    br[i] = fm_flush(in + dly_fb * dly_lpr);
    if (++dly_i >= DLY_MAX)
        dly_i = 0;
    *ol = oldl;
    *or_ = oldr;
}

static void delay_init(void)
{
    int i;
    for (i = 0; i < 2 * DLY_MAX; i++)
        dly_buf[i] = 0.0f;
    dly_i = 0;
    dly_t = 0;
    dly_off = 0;
    dly_fb = 0.0f;
    dly_mix = 0.0f;
    dly_lpl = dly_lpr = 0.0f;
}

/* ---- parameters */
static void apply(int p, int v)
{
    const om_param_t *pi = &PARAMS[p];
    int i;
    if (v < pi->lo)
        v = pi->lo;
    if (v > pi->hi)
        v = pi->hi;
    par[p] = (int16_t)v;
    switch (p) {
    case P_VOICE1: v1 = (float)v * 0.01f; break;
    case P_VOICE2: v2 = (float)v * 0.01f; break;
    case P_VOL: mvol = (float)v * 0.01f; break;      /* the home page's volume: the whole instrument */
    case P_SUSTAIN: sus_rate = (1.0f / OM_SR) / (0.366f + 2.734f * (float)v * 0.01f); break;
    case P_CHORD: cvol = (float)v * 0.01f; break;
    case P_RHYVOL: rvol = (float)v * 0.01f; break;
    case P_REVERB: dly_mix = (float)v * 0.01f; break;      /* Mix: the wet amount */
    case P_CREV: dly_fb = (float)v * 0.0095f; break;        /* Repeats: capped at 0.95, never oscillates */
    case P_SPACE:                                          /* Time: 10..500 ms */
        dly_t = (int)((10.0f + (float)v * 4.9f) * (OM_SR / 1000.0f));
        break;
    case P_TEMPO: tempo_set(); break;
    case P_RHYTHM:
        rh_next = v;
        if (!om_playing) {
            rh = v;
            om_steps = OM_RHYTHM[rh].len;
        }
        break;
    case P_TUNE:
        tunefac = fm_exp2f((float)v * (1.0f / 1200.0f));
        retune();
        break;
    case P_TRANSPOSE: case P_OCTAVE: retune(); break;
    case P_WIDTH:
        for (i = 0; i < OM_NSTR; i++) {           /* low strings left, high right */
            float p0 = ((float)i / 15.0f * 2.0f - 1.0f) * (float)v * 0.01f, a = (p0 + 1.0f) * (FM_PI / 4.0f);
            pan_l[i] = fm_cosf(a);
            pan_r[i] = fm_sinf(a);
        }
        dly_off = (int)((float)v * 0.01f * DLY_OFF_MAX);   /* the delay's stereo width */
        break;
    case P_MIDI:
        if (!v)
            om_midi_out(0xB0, 123, 0);            /* all notes off, as it goes quiet */
        break;
    case P_LFO_SHAPE: break;                      /* the render reads par[]; nothing derived */
    case P_LFO_RATE:                              /* 0..100: 0.1..10 Hz; the phase step per sample */
        lfo_inc = (0.1f + 0.099f * (float)v) / OM_SR;
        break;
    case P_LFO_TREM: trem_depth = (float)v * 0.01f; break;
    case P_LFO_VIB: vib_depth = (float)v * 0.0005f; break;   /* +-5 % of the pitch at full */
    case P_ATTACK:                                /* 0..150: ~10 ms to ~750 ms, rising steadily (linear);
          * the rate is a one-pole per sample, ~95 % of the swell in T: rate = 3 / (T * SR) */
        atk_rate = 0.0068027f / (1.0f + 0.49333f * (float)v);
        break;
    case P_REVERSE:                               /* 0: off; above: the swell's length, 80 ms (tight) to
          * 2 s (long); rev_step is the swell's progress per sample (0..1 over the swell) */
        rev_step = 1.0f / (OM_SR * (0.08f + 1.92f * (float)v * 0.01f));
        break;
    case P_TONE:                                /* +: high-pass 20 Hz..1 kHz; -: low-pass 1 kHz..20 kHz */
        if (v > 0) {
            tone_mode = 1;
            tone_a = 1.0f - fm_exp2f(-9.0647f * 20.0f * fm_exp2f((float)v / 50.0f * 5.643856f) / OM_SR);
        } else if (v < 0) {                     /* reversed: -50 is the most filtered (cutoff falls to 1 kHz) */
            tone_mode = 2;
            tone_a = 1.0f - fm_exp2f(-9.0647f * 20000.0f * fm_exp2f((float)-v / 50.0f * -4.321928f) / OM_SR);
        } else
            tone_mode = 0;
        break;
    default: break;
    }
}

static void quiet(void)
{
    int i;
    for (i = 0; i < OM_NSTR; i++)
        str[i].on = 0;
    for (i = 0; i < OM_NCHORD; i++)
        chv[i].st = E_OFF;
    bsv.st = E_OFF;
    for (i = 0; i < OM_NDRUM; i++)
        drum[i].on = 0;
    for (i = 0; i < 3; i++)
        om_midi_out(0xB0 | (uint32_t)i, 123, 0);
}

void om_init(void)
{
    int i;
    for (i = 0; i < 360; i++) {
        float s = fm_sinf((float)(i + 125) * (FM_PI / 180.0f));
        sin3[i] = s == 0.0f ? 0.0f : (s > 0.0f ? 1.0f : -1.0f) * fm_powf(fm_fabsf(s), 0.6f);
    }
    delay_init();
    q_r = q_w = 0;
    root = 0;
    type = CH_MAJ;
    follow = 0;
    voice = 0;
    for (i = 0; i < P_NPARAMS; i++)
        apply(i, PARAMS[i].def);
    retune();
}

/* the rhythm's clock: a step every 6 pulses. From its own tempo (pulse_left) or from MIDI clock in */
static void clock_pulse(void)
{
    if (pulse == 0)
        do_step();
    if (!om_ext)
        midi(0xF8, 0, 0);
    if (++pulse >= 6)
        pulse = 0;
}

static void play_start(int from_top)
{
    if (from_top) {
        rh = rh_next;
        om_steps = OM_RHYTHM[rh].len;
        step = 0;
        pulse = 0;
    }
    pulse_left = 0.0f;
    om_playing = 1;
    if (!om_ext)
        midi(from_top ? 0xFA : 0xFB, 0, 0);
}

static void play_stop(void)
{
    om_playing = 0;
    if (!om_ext)
        midi(0xFC, 0, 0);
    if (!gate) {
        chord_cmd('R');
        bass_cmd('R', 'R');
    }
}

static void drain(void)
{
    while (q_r != q_w) {
        uint32_t c = q[q_r % QN];
        int a = (int)(c >> 16 & 0xFFu), b = (int)(int16_t)(c & 0xFFFFu);
        BARRIER();
        q_r++;
        switch (c >> 24) {
        case C_SET:
            if (a < P_NPARAMS)
                apply(a, b);
            break;
        case C_CHORD:
            root = a % 12;
            type = b < CH_NTYPES ? b : 0;
            retune();
            break;
        case C_GATE:
            gate = a;
            if (!(om_playing && par[P_ABC])) {    /* by hand: the chord sounds while the pad is down */
                chord_cmd(a ? 'T' : 'R');
                bass_kind = 0;
                bass_cmd(a ? 'T' : 'R', 'R');
            } else if (!a) {
                chord_cmd('R');
                bass_cmd('R', 'R');
            }
            break;
        case C_STRUM:
            if (a < OM_NSTR)
                strum(a, b);
            break;
        case C_PLAY:
            if (a && !om_playing)
                play_start(1);
            else if (!a && om_playing)
                play_stop();
            break;
        case C_STRINGS:
            follow = (uint8_t)(a != 0);
            break;
        case C_VOICE: {
            int i;
            voice = (uint8_t)(a < OM_NVOICE ? a : 0);
            for (i = 0; i < OM_NSTR; i++)         /* a string's position means different things per voice
                                                   * (a sample's frames, a wave's phase): start them over */
                str[i].pos = 0.0f;
            break;
        }
        case C_TSEL:
            tone_sel = (uint8_t)(a != 0);
            break;
        case C_CLOCK:
            om_ext = 1;                             /* a clock message: someone else leads */
            ext_age = 0;
            if (a == OM_CLK_TICK) {
                if (om_playing)
                    clock_pulse();
            } else if (a == OM_CLK_START) {
                play_start(1);
            } else if (a == OM_CLK_CONTINUE) {
                if (!om_playing)
                    play_start(0);
            } else if (om_playing) {
                play_stop();
            }
            break;
        case C_PANIC:
            quiet();
            break;
        }
    }
}

/* ------------------------------------------------------------- render --- */
#define BLK 256
static float mixl[BLK], mixr[BLK], send[BLK], dml[BLK], dmr[BLK];   /* dml/dmr: the drums, past the tremolo */

/* ---- the LFO (the LFO page): free-running, one value per sample in -1..1. Tremolo wobbles the level
 * before the delay (render_chunk); vibrato wobbles the strings' pitch (render_strings). */
static float lfo_buf[BLK], lfo_lp = 0.0f;

static void lfo_run(uint32_t n)
{
    int shape = par[P_LFO_SHAPE];
    uint32_t j;
    for (j = 0; j < n; j++) {
        float p = lfo_ph, raw;
        lfo_ph += lfo_inc;
        if (lfo_ph >= 1.0f)
            lfo_ph -= 1.0f;
        raw = shape == 2 ? (p < 0.5f ? 1.0f : -1.0f)
            : shape == 1 ? (p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p)
                         : fm_sinf(p * FM_TWO_PI);
        lfo_lp += (1.0f / (OM_SR * 0.004f)) * (raw - lfo_lp); /* a ~4 ms one-pole: the square's edges
         * fade into the tremolo and vibrato instead of clicking */
        lfo_buf[j] = lfo_lp;
    }
}

static void render_strings(uint32_t n)
{
    const om_voice_t *V = &VOICES[voice];
    const float b = (float)par[P_BLEND] * 0.01f,     /* the Voices knob: far left voice 1 only, far right
                                                        * voice 2 only, the middle an even mix; the same
                                                        * gain rides both voices, so neither sits back */
                g1 = v1 * (1.0f - b) * 1.2f,
                g2 = v2 * b * 1.2f;
    int s;
    for (s = 0; s < OM_NSTR; s++) {
        str_t *v = &str[s];
        float pos = v->pos, y1 = v->y1, y2 = v->y2, e = v->v, g = v->g, c = v->c, m = v->m, rv = v->rv;
        const float inc = v->inc, gl = pan_l[s], gr = pan_r[s];
        uint32_t j;
        if (!v->on) {
            om_str_level[s] = 0.0f;
            continue;
        }
        if (V->sample) {                          /* the one-shot: its own decay is the sound; the
                                                   * envelope only gates it (Sustain cuts it short) */
            const int16_t *smp = V->sample;
            const uint32_t slen = V->slen;
            const float rate = tunefac * fm_exp2f((float)(v->note - V->sref) * (1.0f / 12.0f)),
                        lvl = (g1 + g2);   /* the wavetables sum both voices; the one-shots match them */
            for (j = 0; j < n; j++) {
                float o;
                if (pos >= (float)slen - 1.0f) {  /* played out: the string ends */
                    v->on = 0;
                    midi(0x80, v->note, 0);
                    e = 0.0f;
                    break;
                }
                if (rv >= 0.0f) {                          /* a reverse note: it swells up over the swell's
                                                           * length (P_REVERSE), then stops abruptly */
                    rv += rev_step;
                    if (rv < 1.0f)
                        g = rv * e;                        /* e holds the note's velocity level */
                    else {
                        g -= (1.0f / OM_SR) / 0.002f;      /* the abrupt stop: a 2 ms gate, no click */
                        if (g <= 0.0f) {
                            g = 0.0f;
                            e = 0.0f;
                            v->on = 0;
                            midi(0x80, v->note, 0);
                            break;
                        }
                    }
                } else
                    g += (g < e ? atk_rate : 0.05f) * (e - g);   /* the attack swells in (P_ATTACK) */
                {
                    int i = (int)pos;
                    float f = pos - (float)i, a = (float)smp[i],
                          b = (float)smp[i + 1 < (int)slen ? i + 1 : (int)slen - 1];
                    o = (a + (b - a) * f) * (1.0f / 32768.0f) * g * lvl * V->gain;
                    if (tone_mode == 1) {               /* high-pass: 2 poles */
                        v->t1 += tone_a * (o - v->t1);
                        v->t2 += tone_a * (v->t1 - v->t2);
                        o -= v->t2;
                    } else if (tone_mode) {             /* low-pass: 4 poles */
                        v->t1 += tone_a * (o - v->t1);
                        v->t2 += tone_a * (v->t1 - v->t2);
                        v->t3 += tone_a * (v->t2 - v->t3);
                        v->t4 += tone_a * (v->t3 - v->t4);
                        o = v->t4;
                    }
                    if (pos > (float)slen - 64.0f)        /* the tail fades, so the end is clean */
                        o *= ((float)slen - pos) * (1.0f / 64.0f);
                }
                mixl[j] += o * gl;
                mixr[j] += o * gr;
                send[j] += o;
                pos += rate * (1.0f + vib_depth * lfo_buf[j]);   /* vibrato (P_LFO_VIB) */
                if (rv < 0.0f) {                       /* a normal note decays; a reverse note does not */
                    e -= sus_rate * (0.34f + 8.5f * e * e * e);
                    if (e <= 0.0f && g < 1e-4f) {
                        e = 0.0f;
                        v->on = 0;
                        midi(0x80, v->note, 0);
                        break;
                    }
                    if (e < 0.0f)
                        e = 0.0f;
                }
            }
            v->pos = pos;
            v->g = g;
            v->v = e;
            v->rv = rv;
            om_str_level[s] = v->on ? e : 0.0f;
            continue;
        }
        for (j = 0; j < n; j++) {
            float x1, x2, o;
            if (!(j & 15u)) {                       /* every 16 samples: the filter and the shimmer */
                float c96 = (0.15f + 0.85f * e) * v->k;
                int ph = (int)shim_ph + v->shim_off;
                c = 1.0f - fm_exp2f(2.1768707f * fm_log2f(1.0f - c96));   /* 96 kHz coefficient at 44.1 */
                m = V->shimmer * (0.61f + 0.61f * sin3[ph % 360]) * v->modamt;
            }
            x2 = wave(V->wave, pos);
            x1 = V->base ? wave(V->base, pos) + wave(V->mod, pos) * m : x2 * (1.0f + m);
            y1 += c * (x1 - y1);
            y2 += c * (x2 - y2);
            if (rv >= 0.0f) {                          /* a reverse note: it swells up over the swell's
                                                       * length (P_REVERSE), then stops abruptly */
                rv += rev_step;
                if (rv < 1.0f)
                    g = rv * e;                        /* e holds the note's velocity level */
                else {
                    g -= (1.0f / OM_SR) / 0.002f;      /* the abrupt stop: a 2 ms gate, no click */
                    if (g <= 0.0f) {
                        g = 0.0f;
                        e = 0.0f;
                        v->on = 0;
                        midi(0x80, v->note, 0);
                        break;
                    }
                }
            } else {
                g += (g < e ? atk_rate : 0.05f) * (e - g);   /* the attack swells in (P_ATTACK) */
                e -= sus_rate * (0.34f + 8.5f * e * e * e);
                if (e <= 0.0f) {
                    e = 0.0f;
                    if (g < 1e-4f) {
                        v->on = 0;
                        midi(0x80, v->note, 0);
                        break;
                    }
                }
            }
            {                                       /* the tone filter rides the whole harp */
                o = (y1 * g1 + y2 * g2) * g * V->gain;
                if (tone_mode == 1) {               /* high-pass: 2 poles */
                    v->t1 += tone_a * (o - v->t1);
                    v->t2 += tone_a * (v->t1 - v->t2);
                    o -= v->t2;
                } else if (tone_mode) {             /* low-pass: 4 poles */
                    v->t1 += tone_a * (o - v->t1);
                    v->t2 += tone_a * (v->t1 - v->t2);
                    v->t3 += tone_a * (v->t2 - v->t3);
                    v->t4 += tone_a * (v->t3 - v->t4);
                    o = v->t4;
                }
            }
            mixl[j] += o * gl;
            mixr[j] += o * gr;
            send[j] += o;
            pos = adv(pos, inc * (1.0f + vib_depth * lfo_buf[j]));   /* vibrato (P_LFO_VIB) */
        }
        v->pos = pos;
        v->y1 = fm_flush(y1);
        v->y2 = fm_flush(y2);
        v->v = e;
        v->g = g;
        v->rv = rv;
        v->c = c;
        v->m = m;
        om_str_level[s] = v->on ? e : 0.0f;
    }
    shim_ph += shim_rate * (float)n;
    while (shim_ph >= 360.0f)
        shim_ph -= 360.0f;
}

static float env_step(cv_t *v, int bass)
{
    switch (v->st) {
    case E_DEC:
        v->v -= (1.0f / OM_SR) / 0.333f;
        if (v->v <= 0.95f) {
            v->v = 0.95f;
            v->st = E_SUS;
        }
        break;
    case E_BDEC:
        v->v -= (1.0f / OM_SR) / 1.222f;
        if (v->v <= 0.95f) {
            v->v = 0.95f;
            v->st = E_REL;
        }
        break;
    case E_REL:
        v->v -= bass ? (1.0f / OM_SR) / 0.333f * (0.5f + v->v) : (1.0f / OM_SR) / 0.18f;
        break;
    case E_CUT:
        v->v -= (1.0f / OM_SR) / 0.004f;
        break;
    default:
        break;
    }
    if (v->v <= 0.0f) {
        v->v = 0.0f;
        if (v->g < 1e-4f) {
            v->st = E_OFF;
            midi(bass ? 0x82 : 0x81, v->note, 0);
        }
    }
    return v->v;
}

static void render_chord(uint32_t n)
{
    int i;
    uint32_t j;
    const float gc = 0.4f * cvol * 0.7071f * (4.0f / fm_maxf((float)ntones(), 4.0f)), gb = cvol * 0.7071f;
    float lvl = 0.0f;
    for (i = 0; i < OM_NCHORD; i++) {
        cv_t *v = &chv[i];
        if (v->st == E_OFF)
            continue;
        for (j = 0; j < n && v->st != E_OFF; j++) {
            float e = env_step(v, 0), o;
            v->g += 0.05f * (e - v->g);
            o = wave(OM_WAVE_CHORD, v->pos) * v->g * gc;
            mixl[j] += o;
            mixr[j] += o;
            send[j] += o;
            v->pos = adv(v->pos, v->inc);
        }
        lvl = fm_maxf(lvl, v->v);
    }
    om_chord_level = lvl;
    if (bsv.st != E_OFF) {
        cv_t *v = &bsv;
        for (j = 0; j < n && v->st != E_OFF; j++) {
            float e = env_step(v, 1), o;
            v->g += 0.05f * (e - v->g);
            o = (wave(OM_WAVE_BASS_BASE, v->pos) + wave(OM_WAVE_BASS_MOD, v->pos) * (1.0f - e * e)) * v->g * gb;
            mixl[j] += o;
            mixr[j] += o;
            send[j] += o * 0.5f;               /* a little: a wet bass muddies */
            v->pos = adv(v->pos, v->inc);
        }
    }
    om_bass_level = bsv.st != E_OFF ? bsv.v : 0.0f;
}

static void render_drums(uint32_t n)
{
    int i;
    uint32_t j;
    const float g = rvol * (1.0f / 32768.0f) * 0.7071f;
    for (i = 0; i < OM_NDRUM; i++) {
        drum_t *d = &drum[i];
        const int16_t *w = OM_DRUM[i];
        uint32_t len = OM_DRUM_LEN[i];
        if (!d->on)
            continue;
        for (j = 0; j < n; j++) {
            float o;
            if (d->pos >= len) {
                d->on = 0;
                break;
            }
            o = (float)w[d->pos++] * g;
            dml[j] += o;                /* the LFO stays off the drums: their own buffers, added after it */
            dmr[j] += o;
        }
    }
}

static void render_chunk(int32_t *out, uint32_t n, float gain)
{
    uint32_t j;
    for (j = 0; j < n; j++)
        mixl[j] = mixr[j] = send[j] = dml[j] = dmr[j] = 0.0f;
    lfo_run(n);
    render_strings(n);
    render_chord(n);
    render_drums(n);
    for (j = 0; j < n; j++) {
        float wl, wr, l, r, trem = 1.0f - trem_depth * lfo_buf[j];   /* bipolar: at full depth the
                                                                      * level swings 0..2, the trough inverting --
                                                                      * true amplitude modulation */
        mixl[j] *= trem;                 /* tremolo before the delay: the echoes wobble with it; the drums
                                          * skip it: their buffers are added after, unmodulated */
        mixr[j] *= trem;
        send[j] *= trem;
        delay(send[j], &wl, &wr);
        l = (mixl[j] + dml[j] + wl * dly_mix) * 0.42f * gain * mvol;
        r = (mixr[j] + dmr[j] + wr * dly_mix) * 0.42f * gain * mvol;
        out[2 * j] = (int32_t)(fm_tanhf(l) * 8300000.0f);
        out[2 * j + 1] = (int32_t)(fm_tanhf(r) * 8300000.0f);
    }
}

void om_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    const float gain = (float)gain_q12 * (1.0f / 4096.0f) * 2.0f;
    drain();
    if (om_ext && ++ext_age > 100u)                /* ~0.6 s without a tick: back to its own tempo */
        om_ext = 0;
    while (n) {
        uint32_t k = n > BLK ? BLK : n;
        if (om_playing && !om_ext) {
            if (pulse_left <= 0.0f) {
                clock_pulse();
                pulse_left += step_len * (1.0f / 6.0f);
            }
            if ((float)k > pulse_left)
                k = (uint32_t)pulse_left + 1u;
            if (k > n)
                k = n;
            pulse_left -= (float)k;
        }
        render_chunk(out, k, gain);
        out += 2 * k;
        n -= k;
    }
}
