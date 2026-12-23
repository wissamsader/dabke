/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* DABKE's sound engine: lead voices for Arabic wedding and shaabi music (reeds, keyboard leads, strings, plucked
 * lutes), quarter tones on any note, ornaments, a drone, a bass and backing that follow the left hand, a rhythm box of
 * synthesized darbuka, tabl, riq, daf, sagat, kick and claps, an arpeggio, eight tracks each with a recorder, steps
 * and locks (a knob held at a value of its own on a step), and the effects.
 *
 * Two sides, as COMBO's organ.h. The audio side (dabke_render, dabke_key_audio, dabke_bend_audio) runs in the audio
 * interrupt. Everything else is called from the main loop and only queues a message that the audio side takes at its
 * next block, so the two never touch the same data at once. */
#pragma once
#include <stdint.h>

/* the drums, in the rhythm box's lanes; the rhythm's two more lanes are the bass and the backing */
enum { D_DUM, D_TEK, D_KA, D_SLAP, D_TABL, D_TIK, D_RIQ, D_DAF, D_SAGAT, D_KICK, D_CLAP, D_SNARE, D_SHAKER, DAB_NDRUM };
/* (0.41) Where 0.41's own code, constants and statics go on the FM-1: after everything 0.40 has, so every function,
 * constant and static of 0.40 keeps 0.40's address and the caches see 0.40's layout (device/app.ld puts the sections
 * named *_const after all the flash's code and constants, *_bss after all the RAM's statics). With 0.41's code in among
 * 0.40's, the engine's busiest code sat 1,316 B further on and his unit runs dropped a few more notes than 0.40's.
 * A 0.40 function 0.41 adds to is 0.40's still, called through a wrapper of 0.41's (DAB41_CODE: the wrapper calls 0.40's
 * first, so the compiler, laying out the code in the order of its calls, puts 0.40's where it was). A function of 0.40's
 * that 0.41 changed in place, or whose call 0.41 changed, is padded back to 0.40's length (fm1.toml layout_pad,
 * app/layout041.py).
 * A static with its own section is also kept out of the compiler's packing of small statics into shared blocks (LLVM's
 * GlobalMerge): packed with them, a new one moved the others and the registers of code nobody edited (0.41's first
 * build ran some 7 % slower with no lean at all). The host: ordinary code */
#ifdef PLAT_HOST
#define DAB41_CODE __attribute__((noinline))
#define DAB41_RO
#define DAB41_BSS
#else
#define DAB41_CODE __attribute__((noinline, section(".dab41_code_const")))
#define DAB41_RO __attribute__((section(".dab41_ro_const")))
#define DAB41_BSS __attribute__((section(".dab41_bss")))
#endif
/* (0.42) 0.42's own, the same way: after everything 0.41 has (its sections named after 0.41's, so placed after them),
 * every function, constant and static of 0.41 at 0.41's address (fm1.toml layout_pad, app/layout042.py) */
#ifdef PLAT_HOST
#define DAB42_CODE __attribute__((noinline))
#define DAB42_RO
#define DAB42_BSS
#else
#define DAB42_CODE __attribute__((noinline, section(".dab42_code_const")))
#define DAB42_RO __attribute__((section(".dab42_ro_const")))
#define DAB42_BSS __attribute__((section(".dab42_bss")))
#endif
/* (0.43) 0.43's own, after everything 0.42 has, so every function, constant and static of 0.42 keeps 0.42's address
 * (app/layout043.py). The panel's (app.c, DAB43_CODE and DAB43_RO) moved to a unit of its own, x43.c, linked after
 * x42.c, as 0.42's to x42.c. The engine's (dabke.c, DAB43E_CODE and DAB43E_BSS) kept in dabke.c, so the compiler sees
 * start(), dabke_render and block42 as 0.42's did (what they call there, what that touches); its own sections, which
 * base/device/app.ld places last: .dab43_text after all the code and constants, .dab43_zero after all the statics.
 * The host: ordinary code */
#ifdef PLAT_HOST
#define DAB43_CODE __attribute__((noinline))
#define DAB43_RO
#define DAB43E_CODE __attribute__((noinline))
#define DAB43E_BSS
#else
#define DAB43_CODE __attribute__((noinline, section(".dab43_code_const")))
#define DAB43_RO __attribute__((section(".dab43_ro_const")))
#define DAB43E_CODE __attribute__((noinline, section(".dab43_text")))
#define DAB43E_BSS __attribute__((section(".dab43_zero")))
#endif
/* (0.44) 0.44's own, after everything 0.43 has, so every function, constant and static of 0.43 keeps 0.43's address:
 * the engine's new code (dabke.c, DAB44E_CODE) in .dab44_text, the panel's one new constant (app.c, DAB44_RO: ARP
 * ORDER's ten names) in .dab44_ro, both placed by base/device/app.ld after .dab43_text. 0.44 has no statics of its own
 * (no RAM). The host: ordinary code */
#ifdef PLAT_HOST
#define DAB44E_CODE __attribute__((noinline))
#define DAB44_RO
#else
#define DAB44E_CODE __attribute__((noinline, section(".dab44_text")))
#define DAB44_RO __attribute__((section(".dab44_ro")))
#endif
/* (0.45) the fixes' code (the engine's, dabke.c: DAB45E_CODE; the panel's, app.c: DAB45_CODE), in .dab45_text after
 * everything 0.44 has, so every function, constant and static of 0.44 keeps 0.44's address; no constants, no statics of
 * its own. No tail calls: a call that goes on to the old function returns through it. The host: ordinary code */
#ifdef PLAT_HOST
#define DAB45E_CODE __attribute__((noinline))
#define DAB45_CODE __attribute__((noinline))
#else
#define DAB45E_CODE __attribute__((noinline, section(".dab45_text"), disable_tail_calls))
#define DAB45_CODE __attribute__((noinline, section(".dab45_text"), disable_tail_calls))
#endif
/* (0.46) the battery's number (app/batt46.h): its code, its table and its eight bytes, after everything 0.45 has, so every
 * function, constant and variable of 0.45 keeps its address (base/device/app.ld .dab46_text, .dab46_ro, .dab46_zero) */
#ifdef PLAT_HOST
#define DAB46_CODE __attribute__((noinline))
#define DAB46_RO
#define DAB46_BSS
#else
#define DAB46_CODE __attribute__((noinline, section(".dab46_text"), disable_tail_calls))
#define DAB46_RO __attribute__((section(".dab46_ro")))
#define DAB46_BSS __attribute__((section(".dab46_zero")))
#endif
/* (0.47) the tempo kept when a jam is loaded (app/keep47.h) and frozen strings that have rung out (dabke.c rest47): their
 * code after everything 0.46 has, so every function, constant and variable of 0.46 keeps its address (base/device/app.ld
 * .dab47_text, and .dab47_pool after all of the pool; the converter's own few bytes, device/main_fm1.c, in .dab47_zero) */
#ifdef PLAT_HOST
#define DAB47_CODE __attribute__((noinline))
#define DAB47_POOL
#else
#define DAB47_CODE __attribute__((noinline, section(".dab47_text"), disable_tail_calls))
#define DAB47_POOL __attribute__((section(".dab47_pool")))
#endif
#define DAB_NLANE (DAB_NDRUM + 2)
#define DAB_LBASS DAB_NDRUM
#define DAB_LCHORD (DAB_NDRUM + 1)
#define DAB_RMAX 32                     /* steps in a rhythm, at most */
#define DAB_NOWN 4                      /* rhythms of your own */
#define DAB_LOOP_N 128                  /* notes in a keys track's loop, at most */
#define DAB_LOOP_BARS 8                 /* its bars, at most */
#define DAB_TAKES 16                    /* the takes a keys track keeps apart (more: the oldest two become one) */
#define DAB_TPB 24                      /* a loop's ticks a beat (a rhythm's step: 6, 8 or 12 of them; the arpeggio's 3 ..) */
#define DAB_STEPS 16                    /* a page of steps (a bar of sixteen), at most */
#define DAB_TSTEPS 32                   /* a track's own steps: LENGTH two bars, at most */
#define DAB_TPAT (DAB_TSTEPS / 4)       /* (kept 2 bits a step: 0 none, 1 soft, 2 a hit, 3 accented) */
#define DAB_NLOCK 240                   /* the locks, all the tracks' together, at most */
#define DAB_NKT 4                       /* the tracks of the keys as they start: the lead, the drone, the left hand, the bass
                                         * line (the first four parts); the other four start as the drums' */
#define DAB_NTRK 8                      /* the tracks, each with a loop (a note sound on it) or steps (a drum sound) */
#define DAB_TLANE 7                     /* a track's steps: its lanes (each the track's sound's drum by its number) */
#define DAB_EV(pos, len, note) ((uint32_t)(pos) | (uint32_t)(len) << 11 | (uint32_t)(note) << 22)
#define DAB_EV_POS(e) ((e) & 2047u)     /* a loop's note: where it begins and how long it is (ticks), its key */
#define DAB_EV_LEN(e) ((e) >> 11 & 2047u)
#define DAB_EV_NOTE(e) ((e) >> 22 & 127u)
#define DAB_SCOPE 256

#define DAB_NDRONE 7                    /* the drone's sounds */

/* the mixer's eight parts. Each has its volume, and its own LOW, HIGH, DRIVE and filter before the effects */
enum { PART_LEAD, PART_DRONE, PART_LEFT, PART_BASS, PART_KICK, PART_DRUMS, PART_CLAPS, PART_METAL, DAB_NPART };

/* Any sound on any track. A track's sound is one of a family's: the lead's instruments, the drone's sounds, the left
 * hand's instruments, the bass line's sounds, or one of each drum family's four. A note sound makes the track a keys
 * track, a drum sound a drum track. The families in their fixed order (each track starts with its own: track N, family
 * N) */
enum { SF_LEAD, SF_DRONE, SF_LEFT, SF_BASS, SF_KICK, SF_DARB, SF_CLAP, SF_RIQ, SF_N };
#define SF_DRUM(f) ((f) >= SF_KICK)

/* the instruments a sound is made on */
enum { MD_MIJWIZ, MD_ZURNA, MD_LEAD, MD_VIOLIN, MD_NEY, MD_ACCORDION, MD_STRINGS, MD_ORGAN, MD_BUZUQ, MD_OUD, MD_QANUN,
       MD_BRASS, MD_SQUARE, MD_COUNT };
#define MD_PLUCKED(m) ((m) == MD_BUZUQ || (m) == MD_OUD || (m) == MD_QANUN)

/* the knobs and choices, in the engine's own units */
enum {
    P_LEAD, P_LEFT, P_BASS, P_DRUMS, P_DRONE,           /* volumes 0..1 */
    P_TEMPO,                                            /* beats a minute */
    P_TONE, P_BUZZ, P_DETUNE, P_BREATH, P_BODY,         /* 0..1; 0..1; cents 0..40; 0..1; 0..1 */
    P_ATTACK, P_RELEASE, P_GLIDE,                       /* seconds */
    P_VIBRATE, P_VIBDEPTH, P_VIBDELAY,                  /* Hz; 0..1; seconds */
    P_ORNSPEED, P_ORNAMOUNT,                            /* Hz; 0..1 */
    P_ECHO, P_ECHOTIME, P_ECHOFB, P_REVERB,             /* 0..1; seconds 0.06..0.7; 0..0.9; 0..1 */
    P_DRIVE, P_CHORUS, P_PA, P_BRIGHT,                  /* 0..1 */
    P_WOW, P_AGE, P_HISS,                               /* 0..1 */
    P_TRANSPOSE, P_TUNE, P_VELAMT,                      /* semitones; cents; 0..1 */
    P_BASSTONE, P_BASSDECAY,                            /* Hz 60..2500; x 0.3..3 */
    P_SWING, P_ACCENT, P_LOOSE, P_BALANCE,              /* 0..1; 0..1; 0..1; -1..1 */
    P_KITTUNE, P_KITDECAY, P_KITTONE,                   /* x 0.5..2; x 0.4..2.5; 0..1 */
    P_GDRUM, P_GKICK, P_GCLAP, P_GMETAL,                /* the drum parts' volumes 0..1: darbuka and tabl (dum, tek, ka,
                                                         * slap, tabl, stick, daf), the kick, the claps (and the snare),
                                                         * riq and sagat (and the shaker) */
    P_ARPGATE,                                          /* 0..1 */
    P_FILTER, P_FILTER_LAST = P_FILTER + DAB_NPART - 1, /* each part's filter (its CUTOFF; PART_* order), -1 .. 1: below 0
                                                         * the highs close, 0 open, above 0 the lows go */
    P_LOWEQ, P_LOWEQ_LAST = P_LOWEQ + DAB_NPART - 1,    /* each part's LOW (up to 0.22 its BASS), -1 .. 1: less low end, 0
                                                         * as it is, more */
    P_SEND, P_SEND_LAST = P_SEND + DAB_NPART - 1,       /* each part into the delay, 0..1 (its DELAY SEND; up to 0.19 one
                                                         * send fed the delay and the reverb: P_RSEND took its value) */
    P_PITCH, P_PITCH_LAST = P_PITCH + DAB_NPART - 1,    /* each part's pitch, semitones -12..12 (the drums' too). A note
                                                         * sound sounding slides to a new one (0.21, some 0.45 s); a lock
                                                         * on a step, a silent track: there at once */
    P_RSEND, P_RSEND_LAST = P_RSEND + DAB_NPART - 1,    /* each part into the reverb, 0..1 (its REVERB SEND; 0.20) */
    P_TDRIVE, P_TDRIVE_LAST = P_TDRIVE + DAB_NPART - 1, /* each part's own DRIVE, 0..1, and its HIGH (a shelf over 3 kHz),
                                                         * -1 .. 1 as its LOW (P_LOWEQ): RAGA MEOW's track inserts (0.23;
                                                         * the owner, 11-25: "I told you each track should have its own
                                                         * FX"). Its LOW, HIGH and DRIVE, then its filter */
    P_HIGHEQ, P_HIGHEQ_LAST = P_HIGHEQ + DAB_NPART - 1,
    P_MIDEQ, P_MIDEQ_LAST = P_MIDEQ + DAB_NPART - 1,    /* (0.25) each part's MID, -1 .. 1: a wide bell at 1 kHz as the
                                                         * MASTER EQ's middle, 12 dB less .. 12 dB more; after its LOW,
                                                         * before its HIGH. Its places in the settings held 0 before
                                                         * (they were choices'): a song from before has it flat */
    /* choices, as whole numbers */
    P_MODEL, P_PLAY, P_DOUBLE,                          /* MD_*; 0 legato, 1 mono, 2 poly; 0 off, 1 octave down, 2 up */
    P_ORNAMENT, P_TRILLTO, P_PICKING,                   /* ORN_*; 0 the scale's next note, 1 a half step, 2 a quarter tone; 0 single, 1 tremolo */
    P_DRONEMODE, P_DRONESND, P_DRONEOCT,                /* 0 off, 1 tonic, 2 tonic and fifth, 3 the left hand's note; its
                                                         * sound 0..DAB_NDRONE-1: mijwiz, organ, strings, accordion, ney,
                                                         * violin, brass; 0 low, 1 middle */
    P_BENDRANGE, P_PRESS,                               /* semitones; 0 nothing, 1 bend up, 2 bend down, 3 vibrato, 4 tone */
    P_LEFTMODEL, P_BASSMODEL, P_CHORDTYPE,              /* MD_*; DAB_BASSV: 0 round, 1 synth, 2 buzz, 3 woody, 4 picked;
                                                         * 0 fifths, 1 the maqam's notes */
    P_DRUMV, P_DRUMV_LAST = P_DRUMV + 3,                /* each drum track's sound, 0..DAB_DRUMV-1 (0: its first) */
    P_VARIATION, P_ADDCLAP, P_ADDRIQ, P_ADDSAGAT, P_ADDKICK,   /* 0 plain, 1 busy, 2 heavy, 3 by itself; 0 / 1 each */
    P_AUTOFILL, P_FILLTYPE,                             /* 0, 2, 4, 8, 16 bars; 0 roll, 1 break, 2 stops */
    P_ARPON, P_ARPMODE, P_ARPRATE, P_ARPOCT,            /* 0 / 1; ARP_* (its order); notes a beat (1, 2, 3, 4, 6, 8);
                                                         * over ARPO_* (1 octave, 2..4 up, 2..3 down, both ways) */
    P_ARPPAT, P_ARPREP, P_ARPSWING, P_ARPLATCH,         /* its own rhythm (DAB_ARP_PATTERNS); each note 1..4 times; its
                                                         * swing: below 0 the rhythm's, else 0..1; 1: it keeps going after
                                                         * the keys are let go */
    P_DELAYSYNC,                                        /* 0 its own time, 1 an eighth, 2 a dotted eighth, 3 a beat */
    P_ROOT, P_SCALE,                                    /* the maqam's tonic, C = 0; its keys, a bit each (C = bit 0) */
    P_BEND, P_PRESSURE, P_MOD,                          /* -1..1 (x bend range); 0..1 the keys' pressure; 0..1 mod wheel */
    P_COUNT
};
enum { ORN_OFF, ORN_MORDENT, ORN_TURN, ORN_SCOOP, ORN_TRILL, ORN_SHAKE, ORN_AUTO, ORN_COUNT };
/* A lock: a step of a track holds a knob at a value of its own, from that step until the track's next step with a hit
 * or a note (or another lock of the same knob); then the knob is back at its normal value. The knobs a lock can hold
 * are the first DAB_NLK (up to the tracks' DRIVE and HIGH, 0.23; up to 0.22 their reverb sends). One word each: the
 * step (0..127), the track, the knob, its value in the knob's own steps (-64..447), the take it was recorded in (0: made
 * by hand) */
#define DAB_NLK (P_MIDEQ_LAST + 1)               /* (0.25: each track's MID too) */
#define DAB_LK(trk, step, id, val, take) (0x80000000u | (uint32_t)((take) & 31) << 26 | (uint32_t)(((val) + 64) & 511) << 17 | \
                                          (uint32_t)((id) & 127) << 10 | (uint32_t)((trk) & 7) << 7 | (uint32_t)((step) & 127))
#define DAB_LK_STEP(l) ((int)((l) & 127u))
#define DAB_LK_TRK(l) ((int)((l) >> 7 & 7u))
#define DAB_LK_ID(l) ((int)((l) >> 10 & 127u))
#define DAB_LK_VAL(l) ((int)((l) >> 17 & 511u) - 64)
#define DAB_LK_TAKE(l) ((int)((l) >> 26 & 31u))
#define DAB_LK_SOUND 127                /* a lock's knob number that is no knob: the step's sound. Its value: (the drum
                                         * family - SF_KICK) * 16 + the sound's number in it. The hits of a drum sound's
                                         * track on that step play that drum sound instead of the track's own */
/* Each track's own lead sound (dabke_tpar): a lead sound on a track plays with that track's own instrument knobs,
 * vibrato, ornaments, glide, TRANSPOSE, TUNE, PLAY, DOUBLE, PICKING, TRILL TO and BEND RANGE. The whole instrument's
 * knobs of those names (par) are track 1's, and the sounds that have none of their own follow them: the drone, the left
 * hand, the bass line. Their PLAY and GLIDE are their own track's where its keys play them (0.23: not the drone's track,
 * whose keys move the drone; up to 0.22 they played every key POLY). A lock of one of a sound's knobs holds its own
 * track's, whatever sound is on it (0.23, as the pages show it; up to 0.22 on a track without a lead sound: track 1's).
 * DAB_SK: a knob's number among a sound's knobs (-1: not one); DAB_LKK: knob id of track t's sound as dabke_status's
 * lk_at counts the knobs (the whole instrument's, then each track's own) */
#define DAB_NSK 15
#define DAB_SK(id) ((id) >= P_TONE && (id) <= P_ORNAMOUNT ? (id) - P_TONE : (id) == P_TRANSPOSE ? 13 : (id) == P_TUNE ? 14 : -1)
#define DAB_NLKS (DAB_NLK + DAB_NTRK * DAB_NSK)
#define DAB_LKK(t, id) (DAB_SK(id) < 0 ? (id) : DAB_NLK + ((t) & 7) * DAB_NSK + DAB_SK(id))
#define DAB_PLAIN P_COUNT               /* dabke_tpar's: 1 the instrument's own tone (as it plays alone); 0 its knobs' */
/* the arpeggio: its orders, how far it goes, its patterns ('X' an accent, 'x' a note, '.' a rest, a step each) */
enum { ARP_UP, ARP_DOWN, ARP_UPDOWN, ARP_DOWNUP, ARP_PLAYED, ARP_ANY, ARP_CHORD, ARP_INOUT, ARP_THUMB, ARP_NORDER };
/* (0.44) MAQAM, after THUMB: the maqam's own notes (the MAQAM page's, on its root), up from the lowest key held over
 * OVER's octaves and back down, as UP DOWN (dabke.c arp_sound44). ARP_NORDER stays 0.43's nine (the tables made of it
 * keep their sizes: the names', the ARP ORDER picture's); the ORDER's choices and the engine's limit are ARP_NORDER44 */
enum { ARP_MAQAM = ARP_NORDER, ARP_NORDER44 };
enum { ARPO_1, ARPO_2UP, ARPO_3UP, ARPO_4UP, ARPO_2DOWN, ARPO_3DOWN, ARPO_BOTH, ARPO_N };
#define DAB_ARP_NPAT 8
/* (0.25) each track its own arpeggio (dabke_arp): on, its settings, PLAY's stop and return */
enum { DAB_ARPX_ON, DAB_ARPX_MODE, DAB_ARPX_RATE, DAB_ARPX_OCT, DAB_ARPX_GATE, DAB_ARPX_PAT, DAB_ARPX_REP, DAB_ARPX_SWING,
       DAB_ARPX_LATCH, DAB_ARPX_STOP, DAB_ARPX_KEEP };
#define DAB_ARP_PATTERNS {"xxxxxxxx", "X..X..X.", "Xx.xX.x.", "Xx.XX.x.", "X.xxX.xx", ".x.x.x.x", "xx.xx.x.", "XxxXxxXx"}

void dabke_init(void);                                  /* once, before any sound */

/* ---- the audio side ---- */
void dabke_render(int32_t *lr, uint32_t n, float gain); /* n stereo frames; a full-scale sample is 1.0 x gain */
void dabke_key_audio(int manual, int note, int vel);    /* a key, from inside the audio interrupt (MIDI in); vel 0 = off */
void dabke_bend_audio(float bend);                      /* a pitch wheel, -1..1, from inside the audio interrupt */
void dabke_mod_audio(float mod);                        /* a mod wheel, 0..1, from inside the audio interrupt */
void dabke_overload(void);                              /* the render took too long: play fewer notes at once (any side) */
void dabke_load(int pct);                               /* the audio load now, % of a render's time (main loop) */

/* ---- the main loop's side: each call is queued for the audio side ---- */
void dabke_key(int manual, int note, int vel);          /* manual 0..7: that track's keys (track 2, the drone's: its
                                                         * note); 8: the left keys as they are set (track 3 or the
                                                         * bass and backing); + DAB_KEY_TRY: heard, not recorded (a
                                                         * note given to a step); vel 0 = off */
#define DAB_KEY_TRY 16
void dabke_track_sound(int track, int family, int index);   /* a track's sound: SF_*, its number in that family (+
                                                             * DAB_AGAIN: the same again, another sound of its own:
                                                             * what it played stops as for any other) */
#define DAB_AGAIN 128
int dabke_family_size(int family);                      /* the sounds a family has */
int dabke_sound_drums(int family);                      /* a drum family's drums (a track's lanes play them in turn) */
int dabke_sound_drum(int family, int lane);             /* the drum (D_*) a lane of that family's plays */
void dabke_par(int id, float v);
void dabke_arp(int track, int what, float v);           /* (0.25) a track's own arpeggio (DAB_ARPX_*): ON 0/1, MODE
                                                         * ARP_*, RATE notes a beat, OCT ARPO_*, GATE 0..1 (1: into the
                                                         * next note), PAT, REP 1..4, SWING (below 0: the rhythm's), LATCH
                                                         * 0/1, STOP 1: PLAY's stop (its set kept, silent), 0: it plays
                                                         * again; KEEP: a note into the set kept (a jam loaded). Each track's plays its own keys, latched it plays on
                                                         * while another track is picked (the P_ARP* are no longer read) */
void dabke_tpar(int track, int id, float v);            /* a knob or choice of track's own lead sound (above), DAB_PLAIN */
void dabke_press_debug(int32_t o[4]);                   /* (the readout: the lean as it eases %, its bend in cents, its
                                                         * tracks, PRESSURE; up to 0.40 the pressure 0..127 first) */
void dabke_pressure(int tracks, float v);                /* the keys' pressure 0..1 and the tracks leant on (a bit each):
                                                         * it bends, shakes or brightens those tracks' key notes (0.41:
                                                         * each track's eased in some 30 ms, RAGA MEOW's, the track it
                                                         * leaves eased off) */
void dabke_ntune(int pc, int cents);                    /* one note's tuning, C = 0: -50 is a quarter tone flat */
void dabke_rhythms(const uint8_t *list, int n);         /* the rhythms playing together, 1..4, the first leads */
void dabke_run(int on);
void dabke_sync(int on);                                /* the first left-hand key starts the rhythm */
void dabke_acc(int on);                                 /* the left hand plays bass, backing and drone */
void dabke_style(int backing, int bass);                /* 0 the rhythm's, 1 held / root, 2 arpeggio / octaves, 3 none / walking, 4 - / none */
void dabke_fill(int type);                              /* -1 the chosen fill, else FILL type now */
void dabke_fade(int dir);                               /* +1 start and fade in, -1 fade out to a stop */
void dabke_drum(int k, float level, float tune, float length);   /* one drum: 0..1, x 0.25..4, x 0.2..5 */
void dabke_own(int slot, const uint8_t *grid, int len, int div, int bpm);   /* a rhythm of your own: DAB_NDRUM x DAB_RMAX
                                                                             * hits 0..3 (lane by lane) */
/* The tracks are the mixer's parts (PART_*). Each keeps what it plays, by the kind of its sound. A note sound: a loop,
 * its notes on ticks (DAB_TPB a beat), played in time while the rhythm runs; each recording in which something was
 * played is a take; the drone's loop moves the drone's note. A drum sound: steps, its drums' hits lane by lane, on the
 * rhythm's own steps. Until its player adds, takes away or records something, a track follows the rhythm: tracks 5 to
 * 8 the rhythm's own steps, track 4 the automatic bass line, track 3 the backing. From then on it is his: the rhythm,
 * its variations and its fills leave it alone, and the automatic part of that track is silent.
 * A track is one bar long or two (LENGTH; a bar: sixteen steps, or as many whole bars of the rhythm as fit in
 * sixteen: twelve in 6/8, fourteen in 7/8, ten in 10/8); a loop played live is as long as it was played (up to
 * DAB_LOOP_BARS of the rhythm's bars) until LENGTH is turned.
 * dabke_track_rec(t): track t records (one at a time); the rhythm stopped, the first key (a drum: its first hit)
 * starts it; a track with a loop records over it. Again, or -1: it stops at once; what was played stays, as many bars
 * as were begun (the rest of the last one empty), and plays in time from the next bar. A drum sound: its hits are kept
 * on the steps they fall on.
 * Keys reach a recording track whatever their manual. */
#define DAB_BASSV 5                     /* the bass line's sounds */
#define DAB_DRUMV 4                     /* each drum track's sounds */
void dabke_track_rec(int track);
void dabke_take_undo(int track);        /* the last take gone (recording now: that one first); the last: empty. A drum
                                         * sound: its last live take and what was changed since; none: its own steps go */
void dabke_clear_all(void);             /* every recording gone, and every lock */
void dabke_loop_set(int track, const uint32_t *ev, int n, int len, int bars, const uint8_t *takes, int ntakes, int played);
                                        /* a kept loop: its notes (DAB_EV), its length in ticks, where each take begins,
                                         * its length as it was played (0: made by steps) */
enum { DAB_STEP_FLIP, DAB_STEP_ONE, DAB_STEP_NONE };
void dabke_step(int track, int step, int lane, int how);   /* a drum sound's step. FLIP: its hits there go; none
                                         * there, its lane's drum is added. ONE: that lane's drum alone there. NONE: none */
void dabke_note_add(int track, int pos, int len, int note, int newlen, int alone);   /* a note sound's step: a note
                                         * from tick pos, len ticks long; newlen: the loop's length (ticks) if the track
                                         * has none; alone: the notes that began in those ticks go first */
void dabke_note_del(int track, int from, int to);   /* its notes that begin at ticks from .. to - 1 go */
void dabke_track_len(int track, int two, int ticks);   /* LENGTH: two bars (1) or one; a loop: its length now, ticks (0:
                                         * as it is). Longer: what it played is copied into the new part if that is
                                         * empty; shorter: the rest is kept, silent */
void dabke_track_hit(int track, int lane, int record);   /* a drum track's drum (its sound's, by lane) now; record: on
                                         * its nearest step too (the rhythm stopped: it starts, the hit its first step) */
void dabke_track_hit_audio(int track, int lane, int record);   /* the same, from inside the audio interrupt (MIDI in) */
void dabke_steps_set(const uint8_t *lo, const uint8_t *hi, int edited, const uint8_t *steps, int two);
                                        /* kept steps: the tracks' steps 1 to 16 and 17 to 32 (each DAB_NTRK x DAB_TLANE x
                                         * 4 bytes, 2 bits a step; hi 0: none), his tracks a bit each, each one's length
                                         * in steps (0: a bar, as kept before tracks had one), LENGTH two bars a bit each */
void dabke_lock(int place, uint32_t lock, float unit);   /* a lock (DAB_LK) in its place, 0..DAB_NLOCK-1; 0: none there
                                         * now. unit: one step of its knob, in the engine's units */
void dabke_lock_clear(int track, int take);   /* a track's locks gone (-1: every track's); take > 0: only those
                                         * recorded in that take or a later one */
void dabke_mute(int mask);              /* the tracks muted, a bit each (the panel's MUTE, the background's and the SOLOs
                                         * together: a track silent from its next note's first sample) */
/* ---- the one logic (fm1-organ/LOGIC.md version 2, as RAGA MEOW): freezing, the loops' own stop and clear, the MIXER's
 * effects out, the MASTER EQ, the MIDImix's master ---- */
void dabke_freeze(int track, int on);   /* REC: the track frozen: the notes of its keys down now sound on without the
                                         * keys (on 0: its held notes let go); frozen already, the keys down now are
                                         * added to what it holds (0.25). On a frozen track any other key plays on top of
                                         * the hold, as played, ending with its key (0.25, as COMBO 0.26; up to 0.24 a
                                         * one-note sound's key moved the held note there, a POLY sound's was held too);
                                         * its arpeggio on, a plain note, not into its set; the key of a held note again
                                         * lets that note go (the last one: the track no longer frozen) */
void dabke_freeze_kept(int track, int back);   /* (0.38) PLAY's stop (back 0: its notes let go, silent) and return (back 1:
                                          * frozen again): as dabke_freeze, the cloud's lock on it kept for the return */
void dabke_freeze_drop(int track);       /* (0.39) the cloud's lock dabke_freeze_kept kept on it ends, the return never
                                          * coming (a MIDImix REC ARM tapped): nothing let go, nothing frozen; frozen again
                                          * meanwhile, as it is */
void dabke_loop_off(int track, int off);   /* SEQ: the track's loop (a drum sound: its own steps) stopped, kept (off 1);
                                         * playing again (0), from the next bar */
void dabke_track_clear(int track);      /* SEQ held: the track's loop gone, every take (a drum sound: its own steps, the
                                         * rhythm's again); a recording on it ends with nothing kept */
void dabke_fx_off(int mask);            /* the tracks whose effects are out (the MIXER's FX), a bit each: their delay and
                                         * reverb sends, their CHORUS, their LOW, HIGH and DRIVE, each kept as set */
void dabke_chorus(int track, float amount);   /* a track's CHORUS, 0..1 (0.21: the MIDImix's bottom knob): how much of
                                         * its note sound goes through a chorus of its own, a quarter of it out of its dry
                                         * sound (the lead's, the drone's and the left hand's before the pedals, a bass
                                         * sound's beside them, where it joins the mix); a drum sound none */
void dabke_master_eq(float low, float mid, float high);   /* the MASTER EQ, dB each, -24 (that band out, about 40 dB
                                         * down) .. +12: a shelf under 250 Hz, a wide bell at 1 kHz, a shelf over 3.5 kHz,
                                         * the last on the whole sound, after every effect; out when all three are 0 */
enum { DAB_RVB_ROOM, DAB_RVB_HALL, DAB_RVB_TEMPLE, DAB_NRVB };   /* the reverb's kinds (0.23, RAGA MEOW's) */
void dabke_reverb(int type, float size, float damp, int pre_ms);   /* the reverb (0.23, RAGA MEOW's): its kind
                                         * (DAB_RVB_*), SIZE 0..1, DAMP 0..1, PRE 0..90 ms; its REVERB MIX is P_REVERB */
void dabke_master(float level);         /* the MIDImix's master fader: the whole level, 0..1, gliding */
/* (0.27) MOVE (fm1-organ/docs/midimix-move-1201.md; the MIDImix's third layer, the EFFECTS page's MOVE row): each track's
 * PAN, CHOP SPEED and CHOP DEPTH, on everything the track sounds (its notes, holds, loops, arpeggios, its drone, its
 * drums, the rhythm's own on its track too), whichever core made it: where its line joins the mix (post_chain).
 * PAN: its dry sound left .. right, equal power (as loud as ever at the centre, 3 dB up on the side it goes to, the other
 * side silent at an end); a spread sound (the left hand's ensemble, a track's own CHORUS) its balance; its delay and
 * reverb sends as they were (into the song's delay and reverb, which spread it). CHOP: its level dipping by DEPTH on the
 * second half of each pulse, SPEED pulses a beat (1/4: 1, 1/8: 2, 1/8T: 3, 1/16: 4, 1/16T: 6, 1/32: 8), on the rhythm's
 * clock from its bar's start (stopped: at the tempo, on from where it is), its edges some 3 ms, so nothing clicks; its
 * sends dip with it. Every track's DEPTH 0 and PAN centre: nothing done at all, the sound 0.26's to the bit */
#define DAB_CHOPS 6                     /* CHOP SPEED's choices */
void dabke_move(int track, float pan, int speed, float depth);   /* one track's: PAN -1 (left) .. 0 .. 1 (right), CHOP
                                         * SPEED 0..5 (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32), CHOP DEPTH 0 (off) .. 1 (silent
                                         * between the pulses) */
void dabke_moves(const float *pan, const uint8_t *speed, const float *depth);   /* every track's at once (DAB_NTRK each):
                                         * one message (a start, a jam loaded: the queue has little room then) */
/* (0.28) ANSWER (fm1-organ/docs/answer-1201.md; RAGA MEOW 0.29's, the owner's 12-01 "should be like that", after Joe
 * C.S.'s "Cumulus Keys" rack: its idea rebuilt with DABKE's own instruments, none of the rack's files): a note cloud
 * answering what he plays on the picked track (the core: it plays as ever). Three answer voices, each one of DABKE's
 * instruments (DAB_ANSV), answer each note he plays on the core (its keys and MIDI in; never a loop's, an arpeggio's or
 * the rhythm's) with CHANCE each: voice 1 a quarter of a beat after his note, voice 2 half a beat, voice 3 three quarters
 * (the tempo's beat), voice 1 on the left, voice 2 a little right of the centre, voice 3 on the right; each answer his
 * note most of the time, now and then the maqam's next note up or down or the octave up, never outside the maqam (a key
 * outside it answered by the maqam's nearest), in the maqam's own tuning (its quarter tones, as every note of DABKE's),
 * a little softer than his. ARP: while he holds keys on the core (or REC holds notes there) each voice plays them on the
 * rhythm's clock (stopped: the tempo's, as the arpeggios), ARP RATE notes a beat, its own order (up, down, wandering),
 * on the clock's points moved on by its onset, CHANCE gating each. REVERSES: each answer followed a quarter of a beat
 * later by its reversed echo on the other side (the same note, its level rising over three quarters of a beat as a ring
 * played backwards, then cut in 8 ms), at REVERSES' level. CLOUD its level, REVERB AMT its own send into the reverb.
 * HIS NOTES ARE NEVER CUT BY IT (the owner, 12-01): it plays only on voices nothing of his needs, inside the cap, the
 * load's guard and the shed order letting its notes go first, before any of his; an answer that finds no spare voice is
 * not played. ANSWER OFF: none of it runs, the sound 0.27's to the bit. (0.33, RAGA MEOW 0.37's) ARP spells the core's
 * own arpeggio's set too while it runs (keys down, LATCH, REC); an overload read takes its newest note alone, no rest */
#define DAB_NANS 3                      /* its voices */
#define DAB_AN_OFF 255                  /* (0.30) a voice OFF (dabke_answer_voice's model): it never plays */
enum { DAB_ANS_OFF, DAB_ANS_ON, DAB_ANS_ARP };
void dabke_answer(int core, int mode, int npb, int chance, int rev, int amt, int cloud);   /* the core (the picked
                                         * track), ANSWER (DAB_ANS_*), ARP RATE (notes a beat: 1, 2, 3, 4, 6, 8), CHANCE,
                                         * REVERSES, REVERB AMT, CLOUD (each 0..100) */
void dabke_answer_delay(int delay);     /* (0.32) DELAY: each voice's onset after his note, 0 TOGETHER (with it), 1 SMALL
                                         * (1/16, 1/8, 3/16 of a beat), 2 MEDIUM (1/8, 1/4, 3/8), 3 WIDE (1/4, 1/2, 3/4); ARP's
                                         * points moved on as much */
void dabke_answer_voice(int i, int model, float gain, const float *kn);   /* answer voice i's sound: its instrument
                                         * (MD_*), its gain (each instrument's answers evened to sit at one level:
                                         * DAB_AN_DB), its knobs (kn: TONE, BUZZ, PIPES APART in cents, BREATH, BODY,
                                         * ATTACK s, RELEASE s: a ready sound's or a MY SOUND's, as a track plays it; 0: the
                                         * instrument alone, plain, as ANSWER's voices start). Answering, its start at most
                                         * 60 ms (8 ms plain), a plucked one ringing its own ring, the others 0.25 to 1.5 s
                                         * (0.6 s plain; the ORGAN plain without buzz: the soft round keys) */
#define DAB_AN_DB {-37, -49, -29, -37, -36, -30, -41, -21, 3, 6, -9, -31, -21}   /* each instrument's answers' gain, dB x
                                         * 10, in MD_* order (MIJWIZ, ZURNA, KEY LEAD, VIOLIN, NEY, ACCORDION, STRINGS,
                                         * ORGAN, BUZUQ, OUD, QANUN, BRASS, SQUARE): measured on the host, a phrase answered
                                         * by its three voices at CHANCE 100 % against the core's notes (the MIJWIZ at
                                         * LEVEL 80), each 5 dB under them at CLOUD 70, K-weighted: every instrument as
                                         * loud as the others (app/tests/answer_check.c checks it) */
void dabke_cores(int two);              /* (0.25) the second core runs (app_init: plat_cpu2_set's answer): the notes split
                                         * between the two; 0: all on the first, as up to 0.24 */
int dabke_cpu2_quit(void);              /* 1: the engine gave the second core up this start (a doubt: one core from then) */
void dabke_cpu2_said(uint32_t *jobs, uint32_t *here, uint32_t *trips);   /* (its jobs done there, here, its doubts) */
void dabke_shed_split(uint32_t o[8]);   /* (0.40) DROPPED split, since the start: a released note's tail, a key held, an
                                         * arpeggio's note, a latched arpeggio's, a note REC holds, a loop's, a part's (the
                                         * backing's, the bass line's, the drone line's), a note that never started */
uint32_t dabke_drums_late(void);        /* (0.40) the blocks whose drums the second core made (a block late); 0: none */
#ifdef PLAT_HOST
int dabke_host_voices(int track);
void dabke_host_drums_now(int on);      /* (0.40: 1, the drums made at once on the first core on two cores too, as up to
                                         * 0.39, from when they are next silent) */
int dabke_host_shed(int kind);          /* (0.39: DROPPED's notes, since the start, by what each was when let go: dabke.c
                                         * shedK) */
int dabke_host_cpu(int scale_pct);      /* (the tests: the render's measured time as if this % of it; the cap now) */
int dabke_host_drone(void);
int dabke_host_drone_note(void);
int dabke_host_par(int id);
int dabke_host_tpar(int track, int id);
uint32_t dabke_host_lock(int i);
int dabke_host_lock_sums(void);
int dabke_host_dsound(int drum);
int dabke_host_orn(void);
int dabke_host_vfam(int track);
int dabke_host_ins(int track, int what);   /* (track's HIGH as it sounds now, its gain less 1 (0), its DRIVE (1), its MID
                                         * in dB (2, 0.25); x 1000) */
int dabke_host_move(int track, int what);   /* (0.27: track's PAN as it sounds (0) and as set (1), its CHOP's gain now (2),
                                         * its DEPTH as set (3), x 1000; its SPEED (4); the chop's place in its beat, of
                                         * 4096 (5); MOVE at work this block, 0 or 1 (6)) */
int dabke_host_answer(int i, int what); /* (0.28: ANSWER's, for the tests: dabke.c's list) */
void dabke_host_load(int pct);          /* (0.28: the platform's load as if pct %, the tests'; -1: as it reads; 0.29: -2
                                         * as the FM-1 would read it, the plan's time at the tests' speed, smoothed) */
void dabke_host_over(int pts);          /* (0.29: the FM-1's reading this many points over the plan's time, as -2 reads
                                         * it: its other work) */
int dabke_host_maqam(int what);       /* (the maqamat: 0 lines it cannot read, 1 those not as 0.17 had them, 2 how many) */
int dabke_host_maqam_try(const char *notes, int *root, int *scale, int *flat);
void dabke_host_c2(int what);           /* (the next job of the second core: 1 a guard word read wrong, 2 its argument read
                                         * wrong, 3 a number that is no number in what it made, 4 dropped by the platform;
                                         * -1: the second core trusted again, as after a power-off) */
#endif
void dabke_hold(int press);             /* HOLD pressed (1): the notes of the keys down now sound on after they are let
                                         * go (the lead's, the left hand's, the bass line's), instead of those held
                                         * before; no key down: the held notes let go. 0: they are let go */
void dabke_hold_off(int manual, int note);   /* a held note's own key pressed again: that note let go (as its key
                                         * would), the other held notes still held */
void dabke_hold_move(int manual, int from, int to, int last);   /* a held note moved to another note (the octave
                                         * changed under its key): it sounds there, held still, with no new attack
                                         * (last: the last of a set, hold_ver counts it when they are all done) */
int dabke_held(int manual, int note);   /* HOLD keeps that note of that manual sounding now */
void dabke_panic(void);                                 /* every note off, now */
int dabke_idle(void);                                   /* 1: the audio side has taken everything asked of it (what it
                                                         * shows is up to date with the main loop's calls) */
int dabke_room45(void);                                 /* (0.45) how many more calls it could take before its next block */

/* ---- what the engine shows ---- */
typedef struct {
    uint8_t running;
    uint8_t beat, beats;                /* the beat of the bar now, and how many it has */
    uint8_t step, steps;                /* the leading rhythm's step now, and its length */
    uint8_t in_fill;
    uint32_t beat_count, bar;           /* beats since the rhythm started (a change is a new beat), bars */
    int8_t left_root;                   /* the left hand's note, 0..11; -1 none */
    int8_t rec_track;                   /* the track recording, -1 none */
    uint8_t rec_waiting, overdub;       /* (for its first key: the rhythm stopped); recording over its loop */
    uint8_t trk_bars[DAB_NTRK];         /* each track's loop: its bars (recording a first take: so far) */
    uint16_t trk_len[DAB_NTRK], trk_n[DAB_NTRK];   /* its length in ticks (0: none), its notes */
    uint8_t trk_takes[DAB_NTRK], trk_take[DAB_NTRK][DAB_TAKES];   /* its takes, where each begins in its notes */
    const uint32_t *trk_ev[DAB_NTRK];   /* its notes (the engine's own: read them while that track does not record) */
    uint32_t loop_ver;                  /* a change of a loop's notes or length (the app keeps them) */
    uint32_t loop_plays;                /* notes the loops have played */
    uint32_t loop_last;                 /* the last of them: its track << 24 | its tick << 8 | its key */
    uint16_t trk_played[DAB_NTRK];      /* its length as it was played, ticks (0: made by steps) */
    uint8_t dedit;                      /* the tracks with steps of their own (his), a bit each */
    uint8_t tpat[DAB_NTRK][DAB_TLANE][DAB_TPAT];   /* their steps by lane, 2 bits each: 0 none, 1 soft, 2 a hit, 3 accented */
    uint8_t tn[DAB_NTRK];               /* each track's steps on the rhythm's clock: his own, or a bar's or two (LENGTH) */
    uint8_t two;                        /* LENGTH two bars, a bit a track */
    uint8_t page;                       /* a bar in steps, as LENGTH counts it: the rhythm's whole bars in sixteen */
    uint8_t tstep[DAB_NTRK];            /* the step each track is on now (its loop's, or the rhythm's clock's) */
    uint8_t drum_take;                  /* 1 + the drum track whose last recording kept a take (0: none) */
    uint8_t dtakes[DAB_NTRK];           /* a drum sound's takes that can be taken back, each track's */
    uint8_t hand;                       /* the tracks whose last take he wrote by hand (not a recording), a bit each */
    uint8_t lk_at[DAB_NLKS];            /* each knob (DAB_LKK): the lock that holds it now (its place + 1; 0: none, its
                                         * normal value) */
    uint32_t full;                      /* notes that found no room */
    uint8_t tfam[DAB_NTRK], tidx[DAB_NTRK];   /* each track's sound */
    uint8_t voice_cap, voices;          /* the notes that may sound at once now (the load's guard), sounding now */
    uint32_t shed;                      /* notes the guard has let go early */
    uint32_t steps_ver;                 /* a change of them */
    uint8_t hold, held_n;               /* HOLD keeps notes sounding; how many */
    uint32_t hold_ver;                  /* a HOLD press done */
    uint32_t hold_letgo;                /* held notes let go by a note of theirs again from MIDI (not the panel's keys) */
    uint8_t arp_n, arp_step;            /* the arpeggio that played last (arp_trk's): the notes in its set; its pattern's
                                         * step now */
    uint8_t arp_last;                   /* the last note it played */
    uint32_t arp_plays;                 /* notes the arpeggios have played */
    uint16_t arp_count;                 /* notes it has played since its set began */
    uint8_t arp_first[16];              /* and the first sixteen of them */
    uint8_t tarp_n[DAB_NTRK], tarp_set[DAB_NTRK][16];   /* (0.25) each track's arpeggio: its set's notes, as played (none:
                                         * those PLAY's stop keeps) */
    uint8_t tarp_kn[DAB_NTRK];          /* the notes PLAY's stop (or a jam) keeps of it */
    uint8_t tarp_step[DAB_NTRK];        /* its pattern's step now */
    uint16_t tarp_count[DAB_NTRK];      /* the notes it has played */
    uint8_t tarp_lat, tarp_kept;        /* the tracks whose arpeggio plays on latched (no key of it down), whose set PLAY's
                                         * stop keeps, a bit each */
    float level, lead;                  /* how loud the output and the lead are now, 0..1 */
    float music;                        /* how loud the output is without the tape's HISS, 0..1 (the save waits for
                                         * it to be silent: 0.22) */
    float bend;                         /* the lead's bend now, semitones */
    uint32_t notes;                     /* keys pressed since the start: a change is a new note */
    uint32_t hits[DAB_NDRUM];           /* each drum's hits since the start */
    uint8_t lead_on;                    /* a lead note sounds */
    uint32_t starts[DAB_NPART];         /* each track's notes and hits since the start (the drone's: none) */
    uint32_t late;                      /* renders that ran past the guard's budget (its model too low) */
    uint8_t frozen;                     /* the tracks REC holds (frozen), a bit each */
    uint8_t holds;                      /* the tracks with a note held now, a bit each */
    uint8_t fz_n[DAB_NTRK], fz_note[DAB_NTRK][4];   /* each track's held notes (four at most; the left keys' with track
                                         * 1's), for PLAY to bring back */
    uint8_t loop_off;                   /* the tracks whose loop (or own steps) SEQ stopped, a bit each */
    uint8_t arp_trk;                    /* the track whose arpeggio played last (or began a set) */
    float tlevel[DAB_NTRK];             /* how loud each track is now (after its level), 0..1: the MIXER's live bars */
    uint8_t cores;                      /* (0.25) the notes made on 1 or 2 cores now */
    uint16_t cost, cost1, cost2;        /* the render's cost in units as planned (on two cores: the core with more to do);
                                         * the first core's share on two (the effects, the mix and its notes); the
                                         * second's job */
    uint16_t budget;                    /* (0.25) the units a render may cost (three quarters of its time), the guard's */
    uint8_t load;                       /* (0.25) the processor's load as the platform reads it, percent */
    uint8_t load2, wait1;               /* (0.25) the second core's busy time, the first's wait for it at the join: % of a
                                         * render's time, measured, smoothed over some 16 renders (COMBO 0.31's) */
    uint8_t cloud;                      /* (0.28) ANSWER: its voices sounding now, a bit each (the picture's) */
    uint8_t an_voices;                  /* its notes sounding now (inside VOICES) */
    uint32_t answers;                   /* the notes it has played (answers, arpeggios' and echoes) */
    uint32_t an_drop;                   /* its notes not played (no spare voice) or let go for his (never counted in
                                         * shed: DROPPED is his notes' alone) */
} dabke_status_t;
const dabke_status_t *dabke_status(void);
float dabke_lean(void);                                 /* (0.41) the keys' lean as it eases, 0..1, the most leant track's:
                                                         * the ORNAMENTS page's LEAN (RAGA MEOW 0.47's, its track's press).
                                                         * Not in dabke_status_t: kept as 0.40's, every static after it too */
/* (0.42) the owner's 12-06. A first take (dabke_track_rec on a track with a note sound and no loop) is whole beats of the
 * rhythm: from the beat nearest the press that starts it to the beat nearest the press that ends it (one beat at least,
 * any number of them), each note where it was played against the drums, one played before the first beat at the loop's
 * end; the notes sounding as it starts (keys down, HOLD's) in it from its first beat. Its end pressed before that beat:
 * closed at once, playing from the beat, what is played until then still going in; pressed after: it plays at once
 * from where it is, what was played after the beat not kept. The rhythm stopped: the first key starts it, as ever. Its
 * first tick is the bar line before its first beat (its notes turned by that beat's place in the bar), so a restart,
 * which puts a loop's first tick on a bar line, brings it back where it was played against the bar.
 * Not in dabke_status_t (kept as 0.41's, every static after it too) */
void dabke_layer(int track);            /* (0.42) a layer on top of the track's loop: it records on top while the loop plays
                                         * (a loop stopped: playing at once, where it would be); dabke_track_rec(-1) ends it
                                         * at once, kept */
void dabke_layer_off(int track);        /* (0.42) the loop's last layer gone (a layer recording: that one too, first), the
                                         * loop playing on; its first take never */
void dabke_loop_speed(int track, int speed);   /* (0.42) the loop's speed: 0 NORMAL, 1 HALF, 2 DOUBLE (its notes as slow or
                                         * as fast, the drums as they are), from the next beat; a new loop: NORMAL */
int dabke_loop_speed_of(int track);     /* (0.42) the speed asked for it (0 NORMAL, 1 HALF, 2 DOUBLE) */
int dabke_loop_beats(int track);        /* (0.42) the loop's length in beats when whole beats and not whole bars (said so:
                                         * "5 BEATS"), else 0 (said in bars, as 0.41) */
void dabke_poly_glide(int track, int on);   /* (0.43) POLY GLIDE on track's notes, RAGA MEOW's GLIDE (ONLY IN POLY): on
                                         * a POLY track a new note slides in from the note of its track sounding nearest
                                         * it (or its last, within 1.5 s), over its GLIDE as RAGA MEOW's SLIDE TIME. Off:
                                         * 0.42's glide. Kept by the panel (set.x.rsv[1]), given at every load */
#ifdef PLAT_HOST
int dabke_host_pglide(int track, int what);   /* (0.43, the tests) track's newest note of its keys or loop: 0 its POLY
                                         * GLIDE, 1 its pitch from its key now (cents, its octave's layer not), 2 sliding,
                                         * 3 its slide's time (ms), 4 the track's notes sliding (a DOUBLE's octave too) */
#endif
const int16_t *dabke_scope(void);                       /* the last DAB_SCOPE samples of the output, +-32767 full scale */

/* the rhythms (built in; then the DAB_NOWN of your own) */
int dabke_rhythm_count(void);                           /* the built-in ones */
const char *dabke_rhythm_name(int i);
const char *dabke_rhythm_group(int i);
int dabke_rhythm_bpm(int i);
int dabke_rhythm_grid(int i, uint8_t grid[DAB_NLANE][DAB_RMAX], int *len, int *div);   /* a built-in one, step by step */

/* the maqamat: their names, tonic, and the cents each key is moved by (0 or -depth) with a tonic on root */
int dabke_maqam_count(void);
const char *dabke_maqam_name(int m);
int dabke_maqam_root(int m);                            /* its usual tonic */
int dabke_maqam_detune(int m, int root, int pc, int depth);   /* the cents key pc is moved by */
uint32_t dabke_maqam_scale(int m, int root);            /* its keys, a bit each */
int dabke_maqam_tonic_flat(int m);                      /* 1: its tonic itself is a quarter tone flat (Sikah, Huzam, Iraq) */
