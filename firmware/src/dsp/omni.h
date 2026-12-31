/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument: an OM-84 style chord harp. Three sections, as on the Omnichord:
 *
 *   HARP    16 strings, one per white key. Each plays a tone of the current chord: the tones
 *           folded into an F#..F window, root / third / fifth, five windows up, a root on top
 *           (the OM-84 / OM-108 strumplate, extended down one octave to fill 16 keys).
 *           Two voices, as the OM-84's: VOICE 1 shimmers (its tremolo), VOICE 2 is plain.
 *   CHORD   the chord itself (3 notes, F#3..F4) and its bass (C2..B2), held while a chord pad
 *           is down, or played in time by the rhythm (AUTO BASS SYNC).
 *   RHYTHM  ten OM-84 rhythms: bass drum, claves, hi-hat, cymbal, snare.
 *
 * The waves, envelopes and rhythm patterns follow Chordian (Jan125/pb.chordian, CC0), an OM-84
 * emulator; dsp/om_data.h and dsp/om_drums.h are generated from it (tools/import_chordian.py).
 *
 * Threads: om_render() runs in the audio interrupt. Everything else posts commands (om_cmd), which
 * the render drains at the start of a block; the state below marked (UI) is written by the render
 * and only read elsewhere. Float only, no libm: fastmath.h. */
#pragma once
#include <stdint.h>

#define OM_SR 44100.0f
#define OM_NSTR 16                     /* harp strings: the white keys */
#define OM_NCHORD 12                   /* the chord register's voices: the widest pattern has twelve */

/* chord types: hard rule, four notes at most; a seventh drops its fifth, an eleventh its ninth, a
 * thirteenth its ninth and eleventh. The triangle is a one-byte placeholder the font maps to a real
 * glyph; the spoken word lives in TYPE_SAID. The seq and sc types are patterns: their notes sound
 * together as a voicing, so they count as that many chord voices and carry their notes up to
 * OM_PAT_MAX wide. */
enum {
    CH_MAJ, CH_MIN, CH_7, CH_MAJ7, CH_M7, CH_DIM, CH_AUG, CH_SUS4, CH_ADD9,
    CH_SUS2, CH_6, CH_M6, CH_69, CH_7S4, CH_7B5, CH_7S5, CH_M7B5, CH_DIM7,
    CH_9, CH_MAJ9, CH_7B9, CH_7S9, CH_11, CH_13, CH_13S4, CH_M11, CH_M13, CH_M7S11, CH_M9,
    CH_MB5, CH_7ALT, CH_MAJ7S5, CH_MB9, CH_MADD2, CH_M6B5, CH_M6S5, CH_M7S5, CH_MMAJ7, CH_M9N7,
    CH_MAJ7B5, CH_MAJ7S5B,
    CH_13B9, CH_913, CH_M69, CH_MAJ7S11, CH_7B13, CH_7S4B9,
    CH_SEQ1, CH_SEQ2, CH_SEQ3, CH_SEQ4,          /* the experiments, in the Other family */
    CH_SC1, CH_SC2, CH_SC3, CH_SC4, CH_SC5,      /* the scales: minor, major, pentatonic, chromatic, blues */
    CH_NTYPES
};
#define OM_PAT_MAX 12                   /* the widest pattern: the chromatic scale's twelve notes */
extern const char *const OM_TYPE_NAME[CH_NTYPES];      /* "", "m", "7", "M7", "m7", "dim", "aug", "sus4", "add9", ... */
extern const char *const OM_NOTE_NAME[12];             /* "C", "C#"... */
extern const uint8_t OM_TYPE_NTONES[CH_NTYPES];        /* each type's chord voices: 3..4, or a pattern's note count */
extern const int8_t OM_TYPE_TONES[CH_NTYPES][OM_PAT_MAX];  /* the tones over the root (semitones); past
                                                            * NTONES the entries are unused */

/* parameters: value ranges in om_param_info() */
enum {
    P_VOICE1, P_VOICE2, P_SUSTAIN, P_CHORD,          /* harp voice levels, harp sustain, chord + bass level */
    P_RHYTHM, P_TEMPO, P_RHYVOL, P_ABC,               /* rhythm, BPM, rhythm level, auto bass sync */
    P_REVERB, P_SPACE, P_TUNE, P_CREV,                /* the delay's mix, the delay time, tune (cents),
                                                       * the delay's repeats (the drums are dry) */
    P_TRANSPOSE, P_OCTAVE, P_WIDTH, P_MIDI,           /* semitones, harp octave, stereo width, MIDI out */
    P_LFO_SHAPE, P_LFO_RATE, P_LFO_TREM, P_LFO_VIB,   /* the LFO page: wave shape, rate, tremolo, vibrato */
    P_ATTACK, P_REVERSE,                              /* the envelope page: attack swell, hard cut after the sustain */
    P_TONE,                                           /* the home page's tone: +50..-50, a 2-pole HP/LP on the
                                                        * selected voice (0 bypasses) */
    P_BLEND,                                          /* the home page's voice blend: far left voice 1 only,
                                                        * far right voice 2 only, the middle an even mix */
    P_VOL,                                            /* the home page's volume: the whole instrument, 0..100 */
    P_NPARAMS
};
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} om_param_t;
const om_param_t *om_param_info(int i);
void om_param_text(int i, int v, char *buf);   /* the value as the screen shows it (10 bytes) */

/* the rhythms (dsp/om_data.h): per step, bass and chord commands (T trigger, R release, O one-shot,
 * N cut, '-' none), the bass note (R root, 5 fifth, 3 third) and the drums (bit: BD CL HH CY SD) */
typedef struct {
    const char *name;
    uint8_t len, alt;
    const char *bass, *chord, *note;
    uint8_t drum[32];
} om_rhythm_t;
const om_rhythm_t *om_rhythm(int i);

/* the instruments the ALGORITHM knob cycles: voice 0 the harp's own waves and shimmer, then the
 * imported ones (dsp/om_voice.h, generated by tools/import_voice.py) — single-cycle waves, and one
 * one-shot sample played at the note's pitch. Keep OM_NVOICE in step with om_voice.h. */
#define OM_NVOICE 9
extern const char *const OM_VOICE_NAME[OM_NVOICE];      /* "OMNI", "Banjo", "Tri", "RMI", "Reso", "Bell",
                                                        * "Tri dot", "Popcorn", "Xylo" */

/* commands (main loop -> render) */
void om_init(void);
void om_set(int param, int value);
void om_voice(int v);                           /* the instrument the strings play (0..OM_NVOICE-1) */
void om_tsel(int v);                            /* which voice (0/1) the tone filter and the volume knob target */
void om_chord(int root, int type);             /* the chord the harp, chord and bass play from now on */
void om_gate(int on);                          /* a chord pad held (1) / released (0): the chord section */
void om_strum(int string);                     /* pluck string 0..15 */
void om_strum_v(int string, int vel);          /* ... at a MIDI velocity (0..127; 127 is full) */
void om_play(int on);                          /* the rhythm: start (from its first step) / stop */
void om_panic(void);                           /* everything quiet, now */
void om_strings(int follow);                   /* on a chord change, strings still ringing keep their notes (0,
                                                * Ring) or go on at the new chord's (1, Follow: the OM-84's legato) */
/* MIDI clock in (the main loop passes it on): OM_CLK_TICK (F8), START, CONTINUE, STOP. While ticks keep
 * coming (the last within ~0.6 s) they drive the rhythm, 6 a step, and its own tempo stands aside;
 * otherwise the rhythm sends clock (24 a quarter note) and start / stop, with MIDI out on. */
enum { OM_CLK_TICK, OM_CLK_START, OM_CLK_CONTINUE, OM_CLK_STOP };
void om_clock(int msg);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (the MASTER pot) */
void om_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* MIDI out, from the render: the app sends it (USB); status, data 1, data 2 */
void om_midi_out(uint32_t st, uint32_t d1, uint32_t d2);

/* state for the screen (UI) */
extern volatile float om_str_level[OM_NSTR];   /* each string's envelope, 0..1 */
extern volatile uint8_t om_str_note[OM_NSTR];  /* the note each string plucks, for the chord now (MIDI) */
extern volatile float om_chord_level, om_bass_level;
extern volatile uint8_t om_playing, om_step, om_steps;
extern volatile uint8_t om_drum_hit;           /* bits: drums hit since the UI last cleared it */
extern volatile uint8_t om_ext;                /* 1: following an external MIDI clock */
/* the notes a chord gives: harp strings (16, with transpose and octave), chord (its tones, OM_TYPE_NTONES
 * of them in the F#3..F4 window) and bass root */
void om_voicing(int root, int type, int transpose, int octave, uint8_t harp[OM_NSTR], uint8_t chord[OM_NCHORD],
                uint8_t *bass);
