/* SPDX-License-Identifier: GPL-3.0-only */
/* OMNI app: the project (everything that is saved) and the app's entry points. Included by the unity
 * build after gfx.c (drawing helpers in scope) and by the host simulator. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "../dsp/omni.h"

#ifndef OM_VERSION                       /* a release build passes its own (tools/build.py --release) */
#define OM_VERSION "DEV"
#endif
#define PROJ_MAGIC 0x494E4D4Fu           /* "OMNI" */
#define PROJ_FORMAT 3u                   /* 3: Blend and Vol joined the parameters; a format 1 loads, 2 resets */
#define NPADS 11                         /* the black keys: chord buttons */
#define NPROGS 99                        /* chord progressions: slot 1 (index 0) is the factory one, never saved
                                          * over; the other 98 are the user's */
#define NPSLOTS (NPROGS - 1)             /* the user slots */
#define NPATCHES 20                      /* patches: saved settings of the sound engine */

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];              /* omni.h P_* */
    uint8_t pad_root[NPADS], pad_type[NPADS];
    uint8_t hold;                        /* CHORD HOLD: the chord keeps playing after its button is let go */
    uint8_t sync;                        /* SYNC START: the rhythm starts with the first chord */
    uint8_t leds;                        /* lights: 0 off, 1 keys and the buttons' glow, 2 keys only */
    uint8_t strings;                     /* on a chord change, strings still ringing: 0 Ring (keep their notes),
                                          * 1 Follow (go on at the new chord's) */
    uint8_t voice;                       /* the instrument the ALGORITHM knob cycles (omni.h OM_NVOICE) */
    uint8_t prog;                        /* the chord progression browsed (0 = the factory one) */
    uint8_t velocity;                    /* MIDI note-on velocity scales the pluck (MIDI keyboard) */
    uint8_t theme;                       /* the screen's theme (0..3, ui.c THEMES): the Setup 2 page's
                                          * KNOB 2 (an older project has the aftertouch byte here: 0 or 1,
                                          * both good themes) */
    uint8_t keyfollow;                   /* each played note also sounds this many white keys below (0 off) */
    uint8_t patch;                       /* the patch browsed (1..20): the home page's KNOB 4 (an older,
                                          * shorter project has 0 here: patch 1) */
    uint8_t rsv[6];                      /* room to grow: an older, shorter project loads (zeros here) */
} project_t;

extern project_t proj;

void project_defaults(void);
int project_load(void);                  /* 0 = loaded; else defaults are in place */
int project_save(void);                  /* 0 = saved and verified */
void project_apply(void);                /* every value to the engine (boot, load) */

/* chord progressions: the chords of the eleven buttons, in 99 slots (its own flash object, OBJ_PROG).
 * Slot 0 is the factory progression (the constants in project.c), never written; slots 1..98 are the
 * user's. prog_load() at boot, with project_load(); prog_recall() puts a slot's chords into the
 * project's pads; prog_capture() writes the project's pads into a slot and saves. */
void prog_load(void);                    /* 0 = loaded; else all slots hold the factory progression */
int prog_save(void);                     /* 0 = saved and verified */
void prog_recall(int slot);              /* slot 0..98 into proj's pads */
int prog_capture(int slot);              /* proj's pads into slot 1..98, saved; 0 = ok */
int prog_custom(int slot);               /* slot 1..98: 1 if it holds its own pattern (not the factory's) */
int prog_changed(int slot);              /* slot 1..98: 1 if the live pads differ from what the slot holds */

/* patches: saved settings of the sound engine -- the instrument, the harp's voice levels, the delay,
 * the envelope and the LFO -- in 20 slots of their own flash object (OBJ_PATCH). Every slot starts as
 * the factory settings. The home page's KNOB 4 browses them (each turn recalls one); REC saves the
 * engine's current settings into the browsed slot (on the rhythm page REC is SYNC START). REC over a
 * slot already in use asks first: press REC again to confirm. */
void patch_load(void);                   /* 0 = loaded; else all slots hold the factory settings */
void patch_recall(int slot);             /* slot 1..20 into the project and the engine */
int patch_capture(int slot);             /* the project's engine settings into slot 1..20, saved; 0 = ok */
int patch_custom(int slot);              /* slot 1..20: 1 if it holds settings other than the factory's
                                         * (a slot starts as the factory settings, so this is the slot's
                                         * own patch: REC over it asks first) */

void ui_init(void);
void ui_frame(void);
void ui_splash(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_say(const char *a, const char *b);
