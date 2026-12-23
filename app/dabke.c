/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* DABKE's sound engine. See dabke.h.
 *
 * The audio side keeps COMBO's frame (organ.c): a queue of messages from the main loop, the sound made 32 samples at a
 * time, the rhythm's clock counted in whole steps, the effects after the notes, the floor under every feedback path,
 * the number of notes adapted to the processor's load. What sounds is new: oscillators and filters for reeds and
 * keyboard leads, plucked strings, synthesized drums, quarter tones on every note, ornaments and a drone. No double
 * and no libm (fastmath.h): the FM-1's processor has neither. */
#include <stdint.h>
#ifdef PLAT_HOST
#include <stdio.h>
#include <string.h>
#endif
#include "plat.h"
#include "fastmath.h"
#include "dabke.h"

/* (0.25) THE SECOND CORE (one-feel-plan-1201.md B6, as COMBO 0.24 to 0.33 and DRIFT's voices_all): its code in RAM
 * (section .c1_text: out of the one instruction cache's way, as COMBO's from 0.24; from the flash it made COMBO's load
 * 93 to 115 %), its calls into the flash only through PLAT_FAR. The host simulator and a one-core build: ordinary code */
#if defined(PLAT_HOST) || defined(DAB_ONE_CORE)
#define C1_CODE
#else
#define C1_CODE __attribute__((section(".c1_text")))
#endif
/* (0.25) fastmath.h's own, line for line, forced inline (COMBO 0.31's c1_*): code in RAM for the second core calls none
 * in the flash (a call from there does not reach; the same operations in the same order, so the same samples as the
 * flash's copies give) */
#define C1_INLINE static inline __attribute__((always_inline))
C1_INLINE float c1_floorf(float x)
{
    int32_t i = (int32_t)x;
    float f = (float)i;
    return f > x ? f - 1.0f : f;
}
C1_INLINE float c1_exp2_nf(int32_t n, float f)
{
    fm_bits_t b;
    float p;
    if (n < -126)
        return 0.0f;
    p = 1.534580891e-04f;
    p = p * f + 1.339993158e-03f;
    p = p * f + 9.618488972e-03f;
    p = p * f + 5.550328776e-02f;
    p = p * f + 2.402264689e-01f;
    p = p * f + 6.931472057e-01f;
    p = p * f + 1.0f;
    b.f = p;
    b.i += n << 23;
    return b.f;
}
C1_INLINE float c1_exp2f(float x)
{
    float fl;
    if (x < -126.0f)
        return 0.0f;
    if (x > 127.0f)
        x = 127.0f;
    fl = c1_floorf(x + 0.5f);
    return c1_exp2_nf((int32_t)fl, x - fl);
}
C1_INLINE float c1_expf(float x)
{
    float n;
    if (x < -87.3f)
        return 0.0f;
    if (x > 88.7f)
        x = 88.7f;
    n = c1_floorf(x * FM_LOG2E + 0.5f);
    x = (x - n * 0.693145752f) - n * 1.42860677e-6f;
    return c1_exp2_nf((int32_t)n, x * FM_LOG2E);
}
C1_INLINE float c1_sin_pi(float x)
{
    float x2 = x * x, p;
    p = 1.345176048e-10f;
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}
C1_INLINE float c1_wrap_pi(float x)
{
    float k = c1_floorf(x * (1.0f / FM_TWO_PI) + 0.5f);
    return ((x - k * 6.28125f) - k * 1.9353071693331003e-3f) - k * 1.0253131561401567e-11f;
}
C1_INLINE float c1_sinf(float x) { return c1_sin_pi(c1_wrap_pi(x)); }
#define SR 44100.0f
#define BS 32                       /* the sound is made 32 samples at a time */
#define NV 16                       /* notes sounding at once (the drone has its own) */
#define TWO_PI 6.2831853f
#define BEAT 4096u                  /* the clocks count 4096 to a beat */
#define ECHO_N 30870                /* 0.7 s of echo */
#define KSN 1024                    /* a plucked string's delay line (lowest pitch 43 Hz) */
#define SLAP_N 4096                 /* the PA's slap-back, 93 ms */
#define DN 1e-20f                   /* the floor under every feedback path (see bq_run) */

typedef struct {
    const char *name, *group;
    uint8_t div, bpm, len;          /* steps in a beat, its tempo, steps in all */
    const char *lane[DAB_NLANE];    /* the 13 drums, then bass, then backing; one character a step */
} rhythm_t;
#include "dabke_rhythms.h"

/* ---------------------------------------------------------------- maqamat --- */
/* each written as its notes (dabke_maqamat.h), turned once, as DABKE starts, into the keys of its scale and the keys a
 * quarter tone flat, a bit each from its tonic (bit 0 the tonic), and its tonic's key (0 C .. 11 B) */
typedef struct {
    const char *name, *notes;
} maqam_text_t;
#include "dabke_maqamat.h"
#define NMAQAM ((int)(sizeof MAQAMAT / sizeof MAQAMAT[0]))
typedef struct {
    uint8_t root;
    uint16_t scale, flat;
} maqam_t;
static maqam_t MAQAM[NMAQAM];
static uint8_t mqMade;
/* a line's notes into o: how many it could not read (a letter that is not a note, more after its sign, two notes on
 * one key, no note at all); those are left out. The tests read every line (dabke_host_maqam): 0 for each */
static int mq_make(const char *s, maqam_t *o)
{
    static const uint8_t KEY[7] = {9, 11, 0, 2, 4, 5, 7};   /* A B C D E F G */
    int bad = 0, any = 0;
    o->root = 0;
    o->scale = o->flat = 0;
    while (*s) {
        int k, half = 0, rel;
        if (*s == ' ') {
            s++;
            continue;
        }
        if (*s < 'A' || *s > 'G') {
            bad++;
            while (*s && *s != ' ') s++;
            continue;
        }
        k = KEY[*s++ - 'A'];
        if (*s == 'b') k += 11, s++;
        else if (*s == '#') k += 1, s++;
        else if (*s == 'h') half = 1, s++;
        if (*s && *s != ' ') {
            bad++;
            while (*s && *s != ' ') s++;
            continue;
        }
        k %= 12;
        if (!any) {                     /* (the first note: the tonic) */
            o->root = (uint8_t)k;
            any = 1;
        }
        rel = (k - o->root + 12) % 12;
        if (o->scale >> rel & 1u)
            bad++;
        o->scale |= (uint16_t)(1u << rel);
        if (half) o->flat |= (uint16_t)(1u << rel);
    }
    return bad + !any;
}
static void mq_ready(void)              /* the maqamat as keys: once, at the start (dabke_init) */
{
    int m;
    if (mqMade) return;
    for (m = 0; m < NMAQAM; m++) (void)mq_make(MAQAMAT[m].notes, &MAQAM[m]);
    mqMade = 1;
}
int dabke_maqam_count(void) { return NMAQAM; }
const char *dabke_maqam_name(int m) { return m >= 0 && m < NMAQAM ? MAQAMAT[m].name : ""; }
int dabke_maqam_root(int m)
{
    mq_ready();
    return m >= 0 && m < NMAQAM ? MAQAM[m].root : 0;
}
int dabke_maqam_detune(int m, int root, int pc, int depth)
{
    int rel;
    if (m < 0 || m >= NMAQAM)
        return 0;
    mq_ready();
    rel = ((pc - root) % 12 + 12) % 12;
    return (MAQAM[m].flat >> rel & 1u) ? -depth : 0;
}
uint32_t dabke_maqam_scale(int m, int root)
{
    uint32_t s, r;
    if (m < 0 || m >= NMAQAM)
        m = 0;
    mq_ready();
    r = (uint32_t)(((root % 12) + 12) % 12);
    s = MAQAM[m].scale;
    return ((s << r) | (s >> (12u - r))) & 0xFFFu;
}
int dabke_maqam_tonic_flat(int m)
{
    mq_ready();
    return m >= 0 && m < NMAQAM ? (int)(MAQAM[m].flat & 1u) : 0;
}
#ifdef PLAT_HOST
/* (the tests: what 0 = the lines of dabke_maqamat.h with a note that cannot be read; 1 = of the first fifteen, those whose
 * keys differ from 0.17's, which wrote them as masks by hand (root, scale, flat); 2 = the maqamat. A line of your own:
 * dabke_host_maqam_try) */
int dabke_host_maqam(int what)
{
    static const uint16_t V017[15][3] = {
        {0, 0xAB5, 0x000}, {0, 0xAB5, 0x810}, {2, 0x5AD, 0x004}, {2, 0x59D, 0x004}, {4, 0x5AB, 0x081},
        {4, 0x59B, 0x001}, {11, 0x56B, 0x021}, {2, 0x66D, 0x004}, {2, 0x5B3, 0x000}, {0, 0x9B3, 0x000},
        {2, 0x5AB, 0x000}, {0, 0x9AD, 0x000}, {10, 0xAB5, 0x000}, {0, 0x6CD, 0x000}, {2, 0x59B, 0x000}};
    static const char *const N017[15] = {"Plain", "Rast", "Bayati", "Saba", "Sikah", "Huzam", "Iraq", "Bayati Shuri",
                                         "Hijaz", "Hijaz Kar", "Kurd", "Nahawand", "Ajam", "Nakriz", "Saba Zamzam"};
    int m, n = 0;
    maqam_t o;
    if (what == 2) return NMAQAM;
    for (m = 0; m < (what ? 15 : NMAQAM); m++) {
        int bad = m < NMAQAM ? mq_make(MAQAMAT[m].notes, &o) : 1;
        if (what == 0) {
            if (bad) {
                printf("  maqam %d \"%s\": %d of its notes cannot be read: \"%s\"\n", m, MAQAMAT[m].name, bad, MAQAMAT[m].notes);
                n++;
            }
        } else if (m >= NMAQAM || o.root != V017[m][0] || o.scale != V017[m][1] || o.flat != V017[m][2] ||
                   strcmp(MAQAMAT[m].name, N017[m])) {
            if (m < NMAQAM)
                printf("  maqam %d \"%s\": root %d scale %03X flat %03X, 0.17's \"%s\" %d %03X %03X\n", m, MAQAMAT[m].name,
                       o.root, o.scale, o.flat, N017[m], V017[m][0], V017[m][1], V017[m][2]);
            n++;
        }
    }
    return n;
}
int dabke_host_maqam_try(const char *notes, int *root, int *scale, int *flat)   /* (a line read as the list's are: its
                                         * keys, and the notes it could not read) */
{
    maqam_t o;
    int bad = mq_make(notes, &o);
    *root = o.root;
    *scale = o.scale;
    *flat = o.flat;
    return bad;
}
#endif

/* ------------------------------------------------------------------ tables --- */
static float SINE[2049] PLAT_POOL;              /* one cycle in 2048 points */
static float ksbuf[NV][KSN] PLAT_POOL;          /* each note's string, for the plucked instruments */

C1_INLINE float sin_ph(uint32_t ph)         /* sine of a 32-bit phase */
{
    uint32_t j = ph >> 21;
    return SINE[j] + (SINE[j + 1] - SINE[j]) * ((float)(ph & 0x1FFFFFu) * (1.0f / 2097152.0f));
}
C1_INLINE float sin_turn(float t)           /* sine of a phase in turns, 0 <= t < 1 */
{
    float x = t * 2048.0f;
    int32_t j = (int32_t)x & 2047;      /* (bounded: a phase misread on the second core reads in the table, 0.25) */
    return SINE[j] + (SINE[j + 1] - SINE[j]) * (x - (float)j);
}
C1_INLINE float fracf(float x) { return x - (float)(int32_t)x; }   /* x >= 0 */
C1_INLINE float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
#define PHF(ph) ((float)((ph) >> 8) * (1.0f / 16777216.0f))
C1_INLINE float saw_s(uint32_t ph, float dt) { float p = PHF(ph); return 2.0f * p - 1.0f - blep(p, dt); }
C1_INLINE float pulse_s(uint32_t ph, float dt, float pw)   /* a pulse of width pw, its mean taken out */
{
    float p = PHF(ph), q = p - pw;
    if (q < 0.0f) q += 1.0f;
    return (p < pw ? 1.0f : -1.0f) + blep(p, dt) - blep(q, dt) + (1.0f - 2.0f * pw);
}
C1_INLINE float clip3(float x)              /* a soft clip: x, rounding off to +-1 at 1.5 */
{
    if (x > 1.5f) return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - x * x * x * 0.148148148f;
}

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } bq_t;
enum { LP, HP, BP };
static void bq_set(bq_t *f, int type, float fc, float q)
{
    float w, c, s, al, b0, b1, b2, a0;
    if (fc > SR * 0.45f) fc = SR * 0.45f;
    w = TWO_PI * fc / SR; c = fm_cosf(w); s = fm_sinf(w); al = s / (2.0f * q);
    if (type == LP) { b0 = (1.0f - c) * 0.5f; b1 = 1.0f - c; b2 = b0; }
    else if (type == HP) { b0 = (1.0f + c) * 0.5f; b1 = -(1.0f + c); b2 = b0; }
    else { b0 = al; b1 = 0.0f; b2 = -al; }
    a0 = 1.0f / (1.0f + al);
    f->b0 = b0 * a0; f->b1 = b1 * a0; f->b2 = b2 * a0; f->a1 = -2.0f * c * a0; f->a2 = (1.0f - al) * a0;
}
/* A floor under every feedback path (COMBO's finding): left alone, a filter or a reverb comb decays into subnormal
 * numbers and stays there; how the FM-1's FPU treats those is not documented. */
static inline float bq_run(bq_t *f, float x)
{
    float y;
    x += DN;
    y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}
/* the state-variable filter's frequency coefficient (Chamberlin), kept where it is stable */
static float svf_f(float fc)
{
    if (fc < 20.0f) fc = 20.0f;
    if (fc > 8800.0f) fc = 8800.0f;
    return 2.0f * fm_sinf(3.14159265f * fc / SR);
}
/* its top for a damping q: at f*f + 2*q*f = 4 the filter feeds itself and its output never comes back (TONE near its
 * top with a damped sound did that: no sound until the next start). Kept a little under */
static float svf_top(float q) { return (fm_sqrtf(q * q + 4.0f) - q) * 0.96f; }

/* ------------------------------------------------------------------- state --- */
/* an instrument's sound worked out from its knobs: the lead's, the left hand's, the bass's, the drone's */
typedef struct {
    uint8_t model;
    float lpF, lpQ, lpTop;          /* the tone filter: coefficient, damping, the coefficient's top for that damping */
    float bpF, bpQ, bpMix, dryMix;  /* the body: a formant */
    float drive, driveN;            /* the buzz: gain into the clip, gain after it */
    float noise, detA, detB, pw, gain;   /* breath, the two oscillators' ratios (apart around the note), a pulse's width, loudness */
    float atkN, relN;               /* the envelope, a block at a time */
    float atkW;                     /* (0.34) how far ATTACK fades a plucked string in: 0 up to 30 ms, 1 from 100 ms */
    float rings, bright, fenv;      /* a string's ring (s), its pick's brightness (0..1); brass: the filter's opening */
} tone_t;
static tone_t TT[DAB_NTRK];             /* each track's note sound, worked out (a drum sound: unused) */
#define TD TT[PART_DRONE]               /* (the drone's line, made by its own generator while its track has a drone sound) */
static uint8_t tfam[DAB_NTRK] = {SF_LEAD, SF_DRONE, SF_LEFT, SF_BASS, SF_KICK, SF_DARB, SF_CLAP, SF_RIQ}, tidx[DAB_NTRK];
enum { R_KEY, R_BASS = 2, R_BACK, R_LOOP, R_DRN, R_ANS };   /* a note's role: a key's, the bass line's, the backing's, a
                                         * loop's, the drone line's (its track's sound not the drone's own); (0.28) one
                                         * of ANSWER's (its cloud's: never his) */

typedef struct {
    uint8_t used, m, n, gate, model;    /* m: its role (R_*) */
    uint8_t die;                        /* (0.25) the guard let it go: it fades out in some 5 ms, then ends (shed_one) */
    uint8_t an;                         /* (0.28) ANSWER's: its place in the cloud's list + 1 (in the bytes the struct had
                                         * spare: as long as ever) */
    float dg;                           /* (its fade's level now, 1 to 0: render_voice) */
    uint8_t tr, fam;                    /* its track, that track's sound's family as it began */
    int8_t oct;                         /* the octave layer: -12, 0, +12 */
    uint8_t orn, ostep, slot, pick;
    float vel, g, pp;                   /* the velocity's gain, the envelope, bass pluck / brass filter */
    float ag;                           /* (0.34) a plucked note's fade in by ATTACK, 0 at its pluck, 1 once up */
    float gl, oo, ot, okk, up, down;    /* glide offset, the ornament's offset and target and pace, neighbours */
    float vamt, age, shake, oph, base;  /* vibrato's share, seconds since on, shake's start, its phase, the pitch */
    int32_t otime, kexc, kpick;
    uint32_t ph1, ph2, vage;
    float s1, s2, s3, s4, kprev, kexl, kloss, klen, kexa;
    uint32_t kw;
} voice_t;
static voice_t vo[NV];
static uint32_t vo_age;
static int voice_cap = NV;
static volatile uint32_t overloads;
static uint32_t overloads_seen, calm;
/* (0.28) ANSWER (dabke.h): its notes (the cloud's: each a voice of vo with the role R_ANS, its place in cn), its sounds,
 * its lines. In the pool (app.h: the RAM's room is for what the platform needs; the pool's is the app's), zero at the
 * start. Its notes on the voices only where nothing of his is: at most AN_MAX at once, under the voice cap and the load's
 * guard, AN_SPARE voices always left free; the shed order, the guard and the load's let them go first */
#define AN_MAX 6                        /* the cloud's notes at once, at most: three answers and their echoes */
#define AN_SPARE 2                      /* voices it always leaves free (his next notes find one at once, nothing cut) */
#define AQN 12                          /* answers (and echoes) waiting for their time */
typedef struct {
    uint8_t slot, vi, rv, live;         /* its voice (vo); its answer voice (0..2); 1: a reversed echo; in use */
    float g;                            /* its level (an echo's: REVERSES) */
    float gl, gr, gl1, gr1;             /* its gains, left and right, at this block's start and end */
    uint32_t off, at, len;              /* its note's end (the cloud's clock); an echo's start and its swell's length */
} cn_t;
static cn_t cn[AN_MAX] PLAT_POOL;
static float anL[2][BS] PLAT_POOL, anR[2][BS] PLAT_POOL;   /* the cloud's lines, left and right: the first core's, the
                                         * second's (added to the first's after the join, as bus2) */
static struct {
    uint8_t on, core, npb;              /* ANSWER (DAB_ANS_*), the core (the picked track), ARP RATE (notes a beat) */
    uint8_t model[DAB_NANS];            /* each voice's instrument (MD_*) */
    float chance, rev, amt, cloud;      /* CHANCE, REVERSES, REVERB AMT, CLOUD: 0..1 */
    float vg[DAB_NANS];                 /* each voice's instrument's gain (evened) */
    float kn[DAB_NANS][7];              /* each voice's sound's knobs (TONE, BUZZ, cents apart, BREATH, BODY, ATTACK s,
                                         * RELEASE s); a plain instrument's: its own */
    uint8_t plain[DAB_NANS];            /* (1: the instrument alone, plain) */
    struct { uint32_t at; uint8_t note, vel, vi, rev, his; } q[AQN];   /* (at: the cloud's clock; his: the key it answers) */
    uint8_t nq;
    uint8_t key[8], kvel[8], nk;        /* the core's keys down, newest last, their velocities (ARP's velocity) */
    uint8_t dly;                        /* (0.32) DELAY: 0 TOGETHER .. 3 WIDE (AN_DLY) */
    uint8_t lko[DAB_NTRK];              /* (0.38) the cloud's locks, newest first: a track + 1 each (0: none from there).
                                         * ARP plays the newest one still holding, whatever track is picked (0.31: one) */
    uint8_t lkept;                      /* (0.38) the locks PLAY's stop silenced, a bit a track: kept for its return */
    uint32_t anext[DAB_NANS];           /* ARP: each voice's next point (the rhythm's clock, BEAT a beat), its place */
    int8_t aidx[DAB_NANS];
    uint8_t arun, arunRun, anpb;        /* (stepping; the clock and ARP RATE it found its points on) */
    uint32_t clk;                       /* the cloud's own clock, samples (onsets, ends) */
    uint32_t hold;                      /* the load's pause: samples left (no new note meanwhile) */
    uint8_t n;                          /* its notes now (cn in use) */
    uint32_t rs;                        /* its own dice (the engine's noise and ornaments untouched) */
    float pk, pend;                     /* (0.29) the load as measured at its peak of late (%: the highest reading, falling
                                         * back AN_FALL points a second); the cost of its notes started lately that the
                                         * reading has yet to take in (%: going as the platform's smoothing takes it in) */
    float rec;                          /* (0.29) its own share of the reading (%: what its notes add to the plan, each
                                         * render, smoothed as the platform smooths its reading): the guard reads his load
                                         * without it */
    uint8_t was;                        /* (0.29) its notes sounded in the last render (a render out of time: theirs) */
    uint8_t keep, crit, ovr;            /* (0.36) THE KEPT VOICE (an_kept): ARP with notes to spell (an_arp's, each
                                         * block); nothing kept now (two renders in a row over 90 % of their time, or the
                                         * load read at AN_KEEP_CRIT); the renders over 90 % in a row (two at most) */
#ifdef PLAT_HOST
    float hq;                           /* (0.29, the host's own reading is the computer's: the load as the FM-1 would read
                                         * it, the plan's time at the tests' speed, smoothed as the platform smooths) */
    uint32_t why[4];                    /* (0.29, the tests': answers not played: paused by the load, its line, the
                                         * guard's budget, no spare voice) */
    uint32_t hooked;                    /* (0.33, the tests': its notes an overload read let go) */
    uint32_t kstart, kgone;             /* (0.36, the tests': the kept voice's notes started past the cloud's own gates;
                                         * the kept voice let go: past the parts' line, nothing kept, every voice in use) */
    uint32_t cnt[DAB_NANS], echoes, outside, adrop, eover, hisfirst, cut, varied;   /* (the tests': each voice's notes; echoes;
                                         * notes outside the maqam; answers not played; echoes started on a voice
                                         * sounding; his notes let go while one of the cloud's sounded; the cloud's cut
                                         * at once for a note of his, every voice in use; (0.30) its notes not his key,
                                         * an echo not its answer's) */
    int16_t lnote[DAB_NANS], lms[DAB_NANS], lkey[DAB_NANS];   /* (each voice's last: its key, its onset after his note
                                         * (ms; -1 an arpeggio's), his key) */
    uint8_t lvel[DAB_NANS];
    uint32_t lph[DAB_NANS];             /* (its last arpeggio note's place on the clock, BEAT a beat) */
#endif
} AN PLAT_POOL;
#define AN_TRIM 0.8f                    /* (the cloud's level at CLOUD 100: a track's at LEVEL 80) */
#define AN_ESW 6.0f                     /* (an echo's swell: from 36 dB under, doubling each sixth of its length: a ring
                                         * dying 36 dB over it, played backwards) */
#define AN_CUT (0.008f * SR)            /* (its cut: 8 ms; then its voice free at once) */
#define AN_GL 0.15f                     /* (its gains' glide a block: some 5 ms) */
#define AN_LOAD 75u                     /* (the load, %, at which its notes go and none start for half a second: under
                                         * the guard's 80; 0.28: 70, 0.29: 75, over its line (AN_LINE), the guard reading
                                         * his load without the cloud's share) */
static const uint8_t AN_U[MD_COUNT] = {33, 30, 19, 26, 20, 36, 19, 12, 20, 20, 20, 19, 19};   /* (one of its notes'
                                         * work in the load's units, each instrument's: its sound's at its heaviest knobs
                                         * (BUZZ, BREATH up) and its two gains into the cloud's lines; measured on the host
                                         * against his MIJWIZ note's 26, app/tests/answer_check.c prints it again) */
#define AN_LINE 70.0f                   /* (0.29) its notes start only while the load as measured (the platform's reading,
                                         * at its peak of late), with the cost of its notes started lately and this one's,
                                         * stays under 70 % of a render's time (COMBO's plan's line): under the one where
                                         * they all go (AN_LOAD, 75), so a note of its own never brings the cloud to it,
                                         * and the guard's (80) further; and only while the plan with it stays in the
                                         * guard's budget (past it, it would go at once), its own share of the plan under
                                         * AN_SHARE. Up to 0.28 the plan's 70 % of the budget (53 % of the time; each note
                                         * at its heaviest, a unit at its slowest of late): the rhythm alone came near it,
                                         * and the cloud barely played with it (the FM-1, 12-01) */
#define AN_FALL 10.0f                   /* (0.29) the load's peak falling back: 10 points a second */
#define AN_SHARE 0.25f                  /* (0.29) what the cloud's notes add to the plan (fading ones too), at most a
                                         * quarter of the guard's budget (19 % of a render's time): his notes taking the
                                         * whole budget at once while the cloud's fade out (5 ms), the render still in its
                                         * time (94 % of it, the plan's unit at its slowest of late) */
#define AN_KEEP_LOAD 80.0f              /* (0.36) the kept voice's note on a voice of its own again (its last one gone)
                                         * starts while the load as measured stays under the guard's line (80 %): his
                                         * notes never go for it */
#define AN_KEEP_CRIT 95.0f              /* (0.36) the load as measured at 95 %: nothing kept (RAGA MEOW 0.39's, COMBO
                                         * 0.51's) */
static const float AN_PAN[DAB_NANS] = {-0.7f, 0.15f, 0.7f};   /* (left, a little right of the centre, right) */

static float par[P_COUNT];
/* each track's own lead sound (dabke.h DAB_SK): its knobs, then its choices; the whole instrument's of the same names
 * (par) are track 1's */
enum { S_TONE, S_BUZZ, S_DETUNE, S_BREATH, S_BODY, S_ATTACK, S_RELEASE, S_GLIDE, S_VIBRATE, S_VIBDEPTH, S_VIBDELAY,
       S_ORNSPEED, S_ORNAMOUNT, S_TRANSPOSE, S_TUNE, S_MODEL, S_PLAY, S_DOUBLE, S_ORNAMENT, S_TRILLTO, S_PICKING,
       S_BENDRANGE, NSP };
static float tpar[DAB_NTRK][NSP];
static uint8_t tplain[DAB_NTRK];        /* 1: the track's tone is its instrument's own (tone_default), not its knobs' */
static int sp_of(int id)                /* where a knob or choice is in a track's own sound, -1: not there */
{
    int k = DAB_SK(id);
    return k >= 0 ? k : id >= P_MODEL && id <= P_PICKING ? S_MODEL + id - P_MODEL : id == P_BENDRANGE ? S_BENDRANGE : -1;
}
static int sp_id(int k)                 /* and back: the knob or choice at k */
{
    return k <= S_ORNAMOUNT ? P_TONE + k : k == S_TRANSPOSE ? P_TRANSPOSE : k == S_TUNE ? P_TUNE
           : k == S_BENDRANGE ? P_BENDRANGE : P_MODEL + k - S_MODEL;
}
static int16_t ntune[12];
static uint32_t seed = 22222u;

static struct {                     /* worked out from the knobs when one moves */
    float tune, vib, vibDelay, ornD, velAmt, stabRelN;
    float d[DAB_NDRUM], dt[DAB_NDRUM], dg[DAB_NDRUM];
    float tone, acc, balLow, balHigh, glideK, bassDecN, bassRelN, bassAtk;
    float ageLp, ageHp, ageG, ageN, dg2, dn2, echoTarget, kclick;
} K;
static struct { float tune, vib, vibDelay, ornD, glideK; } KT[DAB_NTRK];   /* the same, from each track's own sound */
static int clapV;                       /* (the claps' band as last set) */

/* the lines the notes add into, a block at a time: a track each */
#define NBUS DAB_NTRK

/* the tracks' that the rest reads: the drone's note from its track, the drum tracks' own steps, the left hand's hold */
static int16_t droneNote = -1;          /* the drone's note from its track (-1: the maqam's tonic, as set) */
static uint8_t tpat[DAB_NTRK][DAB_TLANE][DAB_TPAT], dedit;   /* the tracks' own steps, 2 bits each (lanes: their drum
                                         * sound's drums in turn); the tracks with them (his), a bit each */
static uint8_t dn[DAB_NTRK], tl2;       /* how many steps his track has; LENGTH two bars, a bit a track */
static uint8_t muteM;                   /* the tracks muted, a bit each */
static uint8_t frz;                     /* the tracks frozen (REC), a bit each */
static uint8_t loopOff, dJoin;          /* the tracks whose loop (or own steps) SEQ stopped; those that play again from
                                         * the next bar (their own steps: the loops wait in their own way) */
static uint8_t fxOff;                   /* the tracks whose effects are out (the MIXER's FX): no sends, no BASS */
#define TP_GET(t, j, s) ((uint32_t)tpat[t][j][(s) >> 2] >> (((s) & 3) << 1) & 3u)
static void tp_put(int t, int j, int s, int v)
{
    uint8_t *b = &tpat[t][j][s >> 2];
    int sh = (s & 3) << 1;
    *b = (uint8_t)((*b & ~(3u << sh)) | (uint32_t)(v & 3) << sh);
}
/* The locks (dabke.h DAB_LK). The main loop puts each in its place; the audio side holds a knob at a lock's value
 * from its step on, and gives the knob its normal value back at that track's next step with a hit or a note. */
static uint32_t lk[DAB_NLOCK] PLAT_POOL;
static uint8_t lkN[DAB_NTRK], lkHeld[DAB_NTRK];   /* each track's locks; the knobs it holds now */
static uint8_t lkAt[DAB_NLKS];          /* each knob (DAB_LKK): the lock that holds it (its place + 1; 0: none) */
static uint8_t sndLk[DAB_NTRK];         /* the sound lock of the step each track is on (1 + its value; 0: none): that
                                         * step's hits play that drum sound */
static float parN[DAB_NLKS], lkU[DAB_NLK];   /* each knob's normal value (DAB_LKK); one step of a knob in its units */
/* a knob whose jump would click (a filter, an effect's amount) goes to its new value in a few blocks (4 ms): half
 * of what is left each block, then there */
#define NGL 12
#define GL_BLOCKS 6
static struct { uint8_t id, left; float to; } gl[NGL];
static int glN;
#define NMAN (DAB_NTRK + 1)             /* the manuals (dabke_key): a track's keys each, and the left keys as set */
static uint32_t keyDn[NMAN][4];         /* the keys down, a bit a note */
static uint32_t heldK[NMAN][4];         /* the notes HOLD keeps sounding (those in a track's arpeggio's set: its own,
                                         * AR[t].held, 0.25) */
static uint32_t eatK[NMAN][4];          /* the keys whose press let their held note go: their letting go does nothing */
#define BGET(a, n) ((a)[(n) >> 5] >> ((n) & 31) & 1u)
#define BSET(a, n) ((a)[(n) >> 5] |= 1u << ((n) & 31))
#define BCLR(a, n) ((a)[(n) >> 5] &= ~(1u << ((n) & 31)))
static uint32_t droneIdle = 0x7FFFFFFFu;   /* samples since a drone key was down or held */

/* rhythm, accompaniment, arpeggio */
static uint8_t grid[4][DAB_NLANE][DAB_RMAX], glen[4], gdiv[4];
static uint8_t ownG[DAB_NOWN][DAB_NDRUM][DAB_RMAX], ownLen[DAB_NOWN] = {16, 16, 16, 16}, ownDiv[DAB_NOWN] = {4, 4, 4, 4};
static uint8_t active[4], nact = 1;
static int32_t cnt[4];
static uint32_t nextt[4], beatFix, bar, uaClock, arpPos, walkPos;
static float beatAcc, uaAcc, fadeG = 1.0f;
static int8_t fadeDir;
static uint8_t running, syncOn, accOn, fill, inFill, fillType, backStyle, bassStyle, holding, varNow;
static uint8_t lowerHeld[128];
static int nLower, chordRoot = -1, accId = -1, bassNote = -1;
static uint8_t accNotes[8];
static int nAcc;
static float dlv[DAB_NDRUM], dtune[DAB_NDRUM], ddec[DAB_NDRUM];

/* One note at a time (PLAY on LEGATO or MONO): the keys held, oldest first, the last one sounding. The lead's keys keep
 * one such set, for the track they play (leadTr); each other note sound played from keys keeps its own, track by track
 * (0.23: the left hand's, the bass line's, a drone sound's off the drone's track; up to 0.22 they played every key) */
typedef struct { uint8_t st[16]; int n, mono; } one_t;
static one_t leadO = {{0}, 0, -1}, othO[DAB_NTRK];
static void one_reset(one_t *o) { o->n = 0; o->mono = -1; }
static float lastPitch = 60.0f;
static uint32_t leadIdle;           /* samples since the last lead note let go (the drone's hold) */

/* movement */
static float vibPh, bendS, droneG, droneLvl;
static uint32_t pressOn;                 /* (0.41) the tracks the lean moves now (leant on, or easing back), a bit each:
                                         * their keys' notes take it. None: block() leaves the lean alone (press_block).
                                         * In 0.40's pressS's place (one lean for all, some 3 ms) */
static float pbendS, vibP;               /* the keys' lean as a bend and as vibrato by the whole instrument's. (0.41) the
                                         * most bent track's bend (the singer's lean, st.bend), and the vibrato one whole
                                         * lean makes now: each leant track's notes take it times their track's lean */
static float pressT[DAB_NTRK] DAB41_BSS; /* (0.41) each track's lean as it eases, 0..1: RAGA MEOW 0.47's (meend.c trk_ctl,
                                         * a track's press), toward the keys' lean on the tracks they lean on, back to
                                         * none on the others (the track the lean leaves eases off, its M_PRESS). Up to
                                         * 0.40 one lean for all (pressS, some 3 ms): a track joining had the whole bend
                                         * at once, one leaving lost it at once */
static float pbendGT[DAB_NTRK] DAB41_BSS;   /* (0.41) each track's lean as a bend by the whole instrument's range (its notes
                                         * of a sound with no bend range of its own: up to 0.40 pbendS) */
static float pressG[DAB_NTRK] DAB41_BSS; /* (0.41) what a leant note of a sound with no bend range of its own takes, each
                                         * track's: the bend by the whole instrument's range and the vibrato, by the
                                         * track's lean (block, once a block; up to 0.40 pbendS + vibP, the one lean's) */
static float pressLean DAB41_BSS;        /* (0.41) the LEAN picture's: the most leant track's lean as it eases (dabke_lean) */
static float vibPhT[DAB_NTRK], vibST[DAB_NTRK], vibPT[DAB_NTRK], bendST[DAB_NTRK], pbendST[DAB_NTRK];   /* the same,
                                         * a lead sound's on each track: its own vibrato's speed and depth, its bend range.
                                         * (0.41: vibPT by the track's own lean, pressT; up to 0.40 by the one lean) */
static uint8_t pressTr;                  /* the tracks whose keys are leant on, a bit each */
#define PRESS_EASE 0.023856f             /* (0.41) RAGA MEOW's ease of the lean, 0.012 a 16-sample block (1 - 0.988^2 a
                                         * 32-sample one): some 30 ms */
#define PBEND_EASE 0.2775f               /* (0.41) and of the bend it makes, 0.15 a 16-sample block (1 - 0.85^2): some
                                         * 2 ms. Up to 0.40 0.2 and 0.08 a block: some 3 ms and 9 ms */
static float pitchS[DAB_NTRK];          /* each track's pitch as it sounds now (semitones): its knob's, eased in ~3 ms */
/* 0.21 (the owner, 11-25: "the pitch should be more smooth"; "make sure it works similar to RAGA MEOW ... compare"):
 * a note track's PITCH turned while it sounds slides there exactly as RAGA MEOW's PITCH does (its PITCH KNOB as it
 * starts, RAAG NOTES: a meend to the new note), as COMBO 0.17's: from where it sounds now, over RAGA MEOW's slide time
 * at its SLIDE TIME as it starts, 550 ms a fourth (a semitone 0.13 s, a tone 0.24 s, an octave 1.2 s; 35 ms at least),
 * on RAGA MEOW's curve at its SHAPE as it starts, 75 (meend_curve: mostly the S of a smootherstep); a turn on the way
 * starts again from where it is. Its notes keep sounding through it; a note started on the way starts where the slide
 * is. A lock on a step, a silent track, the settings as they load: there at once, as before */
static float pgFrom[DAB_NTRK], pgTo[DAB_NTRK], pgT[DAB_NTRK], pgDur[DAB_NTRK];
static uint8_t pgGl;                    /* the tracks sliding, a bit each */
#define PG_FOURTH 0.55f                 /* RAGA MEOW's SLIDE TIME as it starts: a fourth's slide, s */
#define PG_SHAPE 0.75f                  /* its SHAPE as it starts */
static uint32_t busWas;                 /* the tracks that sounded in the last block */
static uint32_t seedOrn = 777u;

/* the drone */
static struct { uint32_t ph1, ph2; float s1, s2, s3, s4; } DR;

/* effects */
static bq_t fBass, fBrL, fBrR, fBassT[DAB_NTRK];   /* (the bass sound's tone: one setting, a filter a track) */
static float dlpT[DAB_NTRK];            /* the kit's tone, a track's drums */
static float gm[9][BS];                 /* the mix's places: through the chorus, the left hand's, after; the delay's send;
                                         * the reverb's send; into the tracks' own CHORUS (the lead's, the drone's and
                                         * the left hand's; a bass sound's); (0.27) the PAN's side lines, before the pedals
                                         * and after the effects (used only while a PAN is at work: dabke_out.h) */
static bq_t eqf[6];                     /* the MASTER EQ: LOW, MID, HIGH on the left, then on the right */
static float eqDb[3], eqT[3];           /* its three gains as they sound now (gliding) and as set, dB; all 0: out */
static uint8_t eqSet, eqOn;              /* (eqOn: the bands not flat, a bit each: only those run) */
static float mgT = 1.0f, mgS = 1.0f;    /* the MIDImix's master fader: as set, as it sounds (gliding) */
static float ensBuf[1024] PLAT_POOL, chBuf[1024] PLAT_POOL, wowL[1024] PLAT_POOL, wowR[1024] PLAT_POOL;
static int16_t echoBuf[ECHO_N] PLAT_POOL;
static int16_t slapBuf[SLAP_N] PLAT_POOL;
static uint32_t ensW, chW, wowW, echoW, slapW;
static float ensPh, ensPh2, chPh, echoD = 0.3f * SR, echoLp, wowPh, wowPh2, agL, agR, ahL, ahR;
static float paH, paL, paB, paLp, paF, paHk, paLk;
static int32_t ensLive;             /* the ensemble's taps still have something in them */
/* each track's CHORUS (0.21, the MIDImix's bottom knob; the owner, 11-25: the knob under the cutoff "the chorus instead
 * of the space"): that much of its note sound into a chorus of its own, two swept taps as the CHORUS pedal's (14 ms
 * behind, +-4.5 ms at 0.5 Hz, left and right opposite). The lead's, the drone's and the left hand's go into one that
 * joins them before the pedals; a bass sound's into one beside it, where it joins the mix; a drum sound none */
static float choT[DAB_NTRK], choS[DAB_NTRK];   /* as set, 0..1; as the last block mixed it */
static float choBufP[1024] PLAT_POOL, choBufB[1024] PLAT_POOL;
static uint32_t choW;
static float choPh;
static int32_t choTailP, choTailB;      /* (each runs on until what went into it has come out: 1024 samples) */
static uint8_t choStaleP = 1, choStaleB = 1;
/* (0.27) MOVE (dabke.h): each track's PAN and CHOP, as set and as they sound (move_block, post_chain) */
static float mvPan[DAB_NTRK], mvDep[DAB_NTRK];   /* PAN -1..1, CHOP DEPTH 0..1, as set */
static uint8_t mvSpd[DAB_NTRK] = {3, 3, 3, 3, 3, 3, 3, 3};   /* CHOP SPEED (1/16 as it starts) */
static float panS[DAB_NTRK];            /* its PAN as it sounds (gliding to mvPan) */
static float panMm[DAB_NTRK] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f}, panSs[DAB_NTRK];   /* its sound's middle
                                         * and side gains as the last block mixed them (1, 0: the centre, as ever) */
static float panMt[DAB_NTRK], panSt[DAB_NTRK];   /* (and this block's) */
static float chopG[DAB_NTRK] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};   /* its CHOP's gain now */
static uint32_t chopT, chopBar;         /* the chop's clock (BEAT a beat): from the rhythm's bar's start while it runs (its
                                         * step 0's time, chopBar), else its own at the tempo, on from where it was */
static float chopAcc;
static float balE0, balP0, balB0;       /* the balance of the shared spread sounds (the ensemble, the tracks' two CHORUS
                                         * lines), as the last block had it: (left - right) / 2 over their middle */
static uint8_t mvOn;                    /* anything of MOVE not at rest (a PAN, a DEPTH, a glide, a chop's gain): else
                                         * nothing of it runs */

/* drums */
static struct {
    float dum, dumP, dumPh, dumPh2, tek, tekPh, ka, kaPh, slap, slapPh, tabl, tablP, tablPh, tablC, tik, tikPh;
    float riq, riqS, daf, dafP, dafPh, dafJ, sag, sagPh[3], kick, kickP, kickPh, kickC;
    float clap, clapT, snare, snareN, snPh, snPh2, shk, shkA;
    int32_t clapN;
} D;
static bq_t fTek, fKa, fClap, fSn, fRiq, fClapS;
static float hp1, hp2, dlp, mph[4], mhp;
static int32_t drumLive;
/* (0.40) THE DRUMS ON THE SECOND CORE, A BLOCK LATE (the owner's FM-1, 12-03, his jam built a layer at a time: the first
 * core at the guard's line, LOAD 69 %, COST1 about 300 of 308, his notes dropping; the second core 5 to 8 % busy). The
 * drums take nothing from the notes' block (the rhythm struck them before it began), so the second core makes block k's
 * drums while the first makes block k+1's notes, beside its share of them (voices_job), into lines of their own (dl); the
 * first mixes them into block k+1 (post_chain), where block k's would have gone up to 0.39. Each drum sample the same
 * to the bit, 32 samples (0.73 ms) later than the notes. What block k's drums read is kept with them as the block left
 * it (DJ: each drum's decay and tuning, the kick's click, the claps' band, the track each goes out on, the hits struck in
 * the block, the drum tracks it mixed, where in the noise their draws begin: the first core takes the noise past them,
 * so every other draw is 0.39's); the drums' own state (D, their filters, the jingles) is the job's alone. A hit in
 * the block waits in its record (its drum's last; each drum's fields its own, so the last of a block is all that counts,
 * as up to 0.39) and is struck as the job begins. One core (the second never started, or given up): the drums made
 * where they always were, at once (dLate 0: 0.39's way, to the bit); given up with drums still ringing, the first core
 * makes the late ones itself until they are silent, then back to 0.39's way (no block lost, none twice) */
typedef struct {
    float d[DAB_NDRUM], dt[DAB_NDRUM], kclick;   /* each drum's decay a sample, its tuning; the kick's click */
    float cb[5];                        /* the claps' band (fClap's b0, b1, b2, a1, a2) */
    float qg[DAB_NDRUM];                /* the hits: each drum's level (struck when its bit is in qm) */
    uint8_t tr[DAB_NDRUM];              /* the track each drum goes out on */
    uint16_t qm;                        /* the drums struck in the block */
    uint8_t mix;                        /* the drum tracks its block mixed (partLive, a drum sound: 0.39's rule there) */
    uint32_t sd;                        /* the noise where its draws begin */
    int32_t m;                          /* its samples (0: none: no job) */
} djob_t;
static djob_t DJ[2] PLAT_POOL;          /* the block being made (djF) and the one before (djRun: the next block's job) */
static float dl[DAB_NTRK][BS] PLAT_POOL;   /* what the job made: each track's drums */
static uint8_t djF, djRun, dLate, dlNew;   /* (dLate: the drums a block late, made by the job; dlNew: its lines made
                                         * this block, for post_chain) */
static volatile uint32_t c2Dsh, c2Dshn = 0xFFFFFFFFu;   /* (the job's record handed over, + 1 (0 none), and inverted) */
#define U_DRUMS 158
#ifdef PLAT_HOST
static int hostDrumsNow;                /* (the tests: 1, the drums made at once on the first core on two cores too, as up
                                         * to 0.39: the checks of what 0.40 leaves as it was, the notes' split and 0.27's
                                         * sound; dabke_host_drums_now) */
#define HOST_DRUMS_NOW hostDrumsNow
void dabke_host_drums_now(int on) { hostDrumsNow = on != 0; }
#else
#define HOST_DRUMS_NOW 0
#endif                     /* (the drums' units, base_units' since 0.25) */
C1_INLINE void drum_hit(int k, float g)   /* drum k struck at level g: its fields from the start (trig's, up to 0.39) */
{
    switch (k) {
    case D_DUM: D.dum = g; D.dumP = 1.0f; D.dumPh = 0.0f; D.dumPh2 = 0.0f; break;
    case D_TEK: D.tek = g; D.tekPh = 0.0f; break;
    case D_KA: D.ka = g * 0.7f; D.kaPh = 0.0f; break;
    case D_SLAP: D.slap = g; D.slapPh = 0.0f; break;
    case D_TABL: D.tabl = g; D.tablP = 1.0f; D.tablPh = 0.0f; D.tablC = g; break;
    case D_TIK: D.tik = g; D.tikPh = 0.0f; break;
    case D_RIQ: D.riq = g; D.riqS = g; break;
    case D_DAF: D.daf = g; D.dafP = 1.0f; D.dafPh = 0.0f; D.dafJ = g * 0.6f; break;
    case D_SAGAT: D.sag = g; break;
    case D_KICK: D.kick = g; D.kickP = 1.0f; D.kickPh = 0.0f; D.kickC = g; break;
    case D_CLAP: D.clap = g; D.clapN = 0; break;
    case D_SNARE: D.snare = g; D.snareN = g; break;
    default: D.shk = g; D.shkA = 0.0f; break;
    }
}
static const uint8_t DR_LOW[DAB_NDRUM] = {1, 0, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 0};
static uint8_t dtr[DAB_NDRUM] = {PART_DRUMS, PART_DRUMS, PART_DRUMS, PART_DRUMS, PART_DRUMS, PART_DRUMS, PART_METAL,
                                 PART_DRUMS, PART_METAL, PART_KICK, PART_CLAPS, PART_CLAPS, PART_METAL};   /* each drum's
                                         * track as it was last hit (its sound goes out there), and that sound's number */
static uint8_t dvar[DAB_NDRUM];
/* each drum family's drums, in the order a track's lanes play them (the rhythm's lanes of the drum tracks as they
 * start: the kick's one, the darbuka and tabl's seven, the claps' two, the riq and sagat's three) */
static const uint8_t GDR[4][DAB_TLANE] = {{D_KICK}, {D_DUM, D_TEK, D_KA, D_SLAP, D_TABL, D_TIK, D_DAF}, {D_CLAP, D_SNARE},
                                          {D_RIQ, D_SAGAT, D_SHAKER}};
static const uint8_t GN[4] = {1, 7, 2, 3};
static const int8_t DR_LANE[DAB_NDRUM] = {0, 1, 2, 3, 4, 5, 0, 6, 1, 0, 0, 1, 2};   /* each drum's lane on its own track */
static const uint8_t DR_PART[DAB_NDRUM] = {PART_DRUMS, PART_DRUMS, PART_DRUMS, PART_DRUMS, PART_DRUMS, PART_DRUMS,
                                           PART_METAL, PART_DRUMS, PART_METAL, PART_KICK, PART_CLAPS, PART_CLAPS,
                                           PART_METAL};   /* the mixer's part each drum is in */
static const uint8_t PART_VOL[DAB_NPART] = {P_LEAD, P_DRONE, P_LEFT, P_BASS, P_GKICK, P_GDRUM, P_GCLAP, P_GMETAL};

/* the mixer: each part's filter (a state-variable one, solved each sample: stable to the top) and its bass (a
 * shelf: the part plus some of its own lows, or less of them). A part that is flat, or silent a while, skips both. */
#define SVF_K 1.2f                      /* the filter's damping: a little rise at its corner */
#define SHELF_C 0.0211430f              /* the bass's low-pass: 1 - e^(-2 pi 150 / 44100) */
typedef struct {
    float a1, a2, a3;                   /* the filter's coefficients, for its g as the last block left it */
    float gf, gt, gw;                   /* its g (tan(pi fc / SR)): as the last block left it; where this block takes
                                         * it; the one it is to come in with */
    float g, gS, ic1, ic2, lp;          /* its bass as set and as last mixed; the filter's and the bass's memory */
    int8_t mode, want;                  /* -1 low-pass, 0 none, 1 high-pass: what runs now, what is to run */
} strip_t;
static strip_t sp[DAB_NPART];
static int32_t partLive[DAB_NPART];     /* samples a part has still to be filtered after its last sound */
static void strip_coef(strip_t *s, float g)
{
    float a1 = 1.0f / (1.0f + g * (g + SVF_K));
    s->a1 = a1; s->a2 = g * a1; s->a3 = g * g * a1;
}
static void strip_settle(strip_t *s)    /* nothing sounds on it: the filter as it is to be, at once, its memory empty */
{
    s->mode = s->want; s->gf = s->gt = s->gw;
    strip_coef(s, s->gf);
    s->ic1 = s->ic2 = s->lp = 0.0f; s->gS = s->g;
}
/* A part's block, in place, in RAGA MEOW's order (0.23): its LOW (strip_low), its HIGH and DRIVE (ins_block), then its
 * filter, the CUTOFF (strip_filt). Up to 0.22 the filter came before the LOW: both are linear and still, so the order
 * changes nothing heard. Nothing in it jumps while the part sounds: a filter that comes in or goes out (or changes its
 * kind, by way of none) does so across a block, faded with the sound as it is; one that moves goes from the last
 * block's place to this one's a sample at a time; the LOW's amount the same. */
static void strip_low(strip_t *s, float *x, int n)
{
    float g = s->g, g0 = s->gS, lp = s->lp;
    int i;
    if (g != g0) {                      /* its LOW on its way to another amount: along a line through this block */
        float dg = (g - g0) / (float)n;
        for (i = 0; i < n; i++) { lp += SHELF_C * (x[i] - lp) + DN; g0 += dg; x[i] += g0 * lp; }
        s->gS = g;
    } else if (g != 0.0f)
        for (i = 0; i < n; i++) { lp += SHELF_C * (x[i] - lp) + DN; x[i] += g * lp; }
    s->lp = lp;
}
static void strip_filt(strip_t *s, float *x, int n)
{
    float a1, a2, a3, ic1, ic2, w = 0.0f, dw = 1.0f / (float)n;
    int i;
    if (s->want != s->mode) {
        int out = s->mode != 0, hp;
        if (!out) {                     /* it comes in: a low-pass at rest on the sound, a high-pass empty */
            s->mode = s->want; s->gf = s->gt = s->gw;
            strip_coef(s, s->gf);
            s->ic1 = 0.0f; s->ic2 = s->mode < 0 ? x[0] : 0.0f;
        }
        a1 = s->a1; a2 = s->a2; a3 = s->a3; ic1 = s->ic1; ic2 = s->ic2; hp = s->mode > 0;
        for (i = 0; i < n; i++) {
            float x0 = x[i] + DN, v3 = x0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3, y;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            y = hp ? x0 - SVF_K * v1 - v2 : v2;
            x[i] = out ? y + (x0 - y) * w : x0 + (y - x0) * w;
            w += dw;
        }
        if (out) { s->mode = 0; ic1 = ic2 = 0.0f; }
        s->ic1 = ic1; s->ic2 = ic2;
    } else if (s->mode && s->gf != s->gt) {   /* it moves: its g along a line through the block */
        float gg = s->gf, dg = (s->gt - s->gf) * dw;
        int hp = s->mode > 0;
        ic1 = s->ic1; ic2 = s->ic2;
        for (i = 0; i < n; i++) {
            float x0 = x[i] + DN, v3 = x0 - ic2, v1, v2;
            gg += dg;
            a1 = 1.0f / (1.0f + gg * (gg + SVF_K)); a2 = gg * a1; a3 = gg * a2;
            v1 = a1 * ic1 + a2 * v3; v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            x[i] = hp ? x0 - SVF_K * v1 - v2 : v2;
        }
        s->gf = s->gt;
        strip_coef(s, s->gf);
        s->ic1 = ic1; s->ic2 = ic2;
    } else if (s->mode) {
        a1 = s->a1; a2 = s->a2; a3 = s->a3; ic1 = s->ic1; ic2 = s->ic2;
        if (s->mode < 0)
            for (i = 0; i < n; i++) {
                float v3 = x[i] + DN - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
                x[i] = v2;
            }
        else
            for (i = 0; i < n; i++) {
                float x0 = x[i] + DN, v3 = x0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
                x[i] = x0 - SVF_K * v1 - v2;
            }
        s->ic1 = ic1; s->ic2 = ic2;
    }
}
/* Each part's HIGH and DRIVE (0.23), RAGA MEOW's track inserts (meend.c fx_ins; the owner, 11-25: "I select track one,
 * I change the drive, the chorus, I select track two, I still have the same. I told you each track should have its own
 * FX"). HIGH: a one-pole shelf over 3 kHz, x + g (x - low(x)), g as its LOW's (-0.95: 26 dB less, 2.2: 10 dB more).
 * DRIVE: a tube's or a tape's soft saturation; only what is under 6 kHz goes into the curve (two one-poles: its
 * harmonics stay under the Nyquist rate), the rest passes clean; what the curve changes (and a little of its square: a
 * tube's even harmonics) is added to the sound, its DC taken out; its gain into the curve grows as the knob's 1.5th
 * power, from the part's own level (a note sound's, a drum sound's); its way out as loud as its way in, within a dB.
 * Each glides (some 4 ms); one at rest costs nothing; the MIXER's FX takes both out, gliding. Its gains are worked out
 * a block at a time, the drive's only while its amount moves */
#define INS_HI 0.34787f                 /* (3 kHz: 1 - e^(-2 pi 3000 / 44100)) */
#define INS_KA 0.003f                   /* (the drive's levels: a sample in eight, some 60 ms) */
#define INS_GL 0.15f                    /* (a glide's share a block: RAGA MEOW's 0.08 a 16-sample block) */
#define INS_REF_NOTE 0.3f               /* (the level into the curve: a note sound's on its track, a drum sound's) */
#define INS_REF_DRUM 1.1f
typedef struct {
    float gh, hi;                       /* HIGH: its gain less 1 as it sounds (gliding); its low-pass's memory */
    float drv, dka, g, ig, ev;          /* DRIVE as it sounds (gliding); the amount and level its gains are for; its gains */
    float band, band2, dc, ei, eo, mku; /* its memory; its levels in and out, the gain that makes them one */
    float ref;
    uint32_t nb;
} ins_t;
static ins_t INS[DAB_NTRK];
static inline float glide_to(float v, float to, float k)   /* (a knob's glide a block, landing on it) */
{
    v += (to - v) * k;
    return fm_fabsf(to - v) < 0.0005f ? to : v;
}
static inline float soft3(float u)      /* clip3 without its branches: at +-1.5 the curve is +-1, the same values */
{
    u = u > 1.5f ? 1.5f : u < -1.5f ? -1.5f : u;
    return u - u * u * u * 0.148148148f;
}
static void ins_rest(ins_t *f)          /* (the part silent a while, or the drive at rest: its memory empty) */
{
    f->band = f->band2 = f->dc = 0.0f;
    f->ei = f->eo = f->mku = 0.0f;
}
static int ins_on(const ins_t *f, float ht, float dt)   /* (anything to do this block) */
{
    return ht != 0.0f || dt != 0.0f || f->gh != 0.0f || f->drv != 0.0f;
}
static void ins_block(ins_t *f, float ht, float dt, float ref, float *y, int n)   /* ht: HIGH's gain less 1; dt: DRIVE
                                         * 0..1; ref: the part's level into the curve */
{
    float gh = f->gh;
    int i;
    if (!ins_on(f, ht, dt))
        return;
    f->gh = glide_to(f->gh, ht, INS_GL);
    if (gh != 0.0f || f->gh != 0.0f) {  /* HIGH, its gain along a line through the block */
        float hi = f->hi, dgh = (f->gh - gh) / (float)n;
        for (i = 0; i < n; i++) {
            float x = y[i];
            gh += dgh;
            hi += (x - hi) * INS_HI + DN;
            y[i] = x + gh * (x - hi);
        }
        f->hi = f->gh != 0.0f ? hi : 0.0f;
    } else
        f->hi = 0.0f;
    f->drv = glide_to(f->drv, dt, INS_GL);
    if (f->drv > 0.0f) {                /* DRIVE */
        float band = f->band, band2 = f->band2, dc = f->dc, ei = f->ei, eo = f->eo, g, ig, ev, mk;
        if (f->drv != f->dka || ref != f->ref) {   /* (its gains: while its amount moves, a block at a time) */
            float d = f->drv * fm_sqrtf(f->drv) * 2.8f;
            f->dka = f->drv;
            f->ref = ref;
            f->g = d / ref;
            f->ig = d > 1e-6f ? ref / d : 0.0f;
            f->ev = 0.22f * f->drv;
        }
        g = f->g; ig = f->ig; ev = f->ev;
        if (f->mku <= 0.0f)             /* (just on: its gain from the curve's own, then the levels') */
            f->mku = 1.0f + 0.2f * f->drv;
        mk = f->mku;
        for (i = 0; i < n; i++) {
            float x = y[i], u, c, r, o;
            band += (x - band) * 0.575f + DN;
            band2 += (band - band2) * 0.575f;
            u = band2 * g;
            c = soft3(u);
            r = (c - u + ev * c * c) * ig;
            dc += (r - dc) * 0.0021f + DN;
            o = x + r - dc;
            if (!(i & 7)) {             /* (the levels in and out, a sample in eight) */
                ei += (x * x - ei) * INS_KA + DN;
                eo += (o * o - eo) * INS_KA + DN;
            }
            y[i] = o * mk;
        }
        f->band = band; f->band2 = band2; f->dc = dc; f->ei = ei; f->eo = eo;
        if (!(f->nb++ & 1u) && ei > 1e-9f && eo > 1e-9f)   /* (its way out as loud as its way in: every 64 samples) */
            f->mku += (fm_clampf(ei * fm_rsqrtf(ei * eo), 0.5f, 4.0f) - f->mku) * 0.1f;
    } else
        ins_rest(f);
}
static const float DRUM_TIME[DAB_NDRUM] = {0.22f, 0.05f, 0.04f, 0.07f, 0.42f, 0.03f, 0.13f, 0.32f, 0.55f, 0.30f, 0.09f, 0.07f, 0.05f};

/* what the screen reads */
static dabke_status_t st;
static int16_t scopeRing[DAB_SCOPE], scopeOut[DAB_SCOPE];
static uint32_t scopeW, scopeDiv;

/* messages from the main loop */
enum { M_KEY, M_PAR, M_NTUNE, M_RHY, M_RUN, M_SYNC, M_ACC, M_STYLE, M_FILL, M_FADE, M_DRUM, M_OWN,
       M_TRKREC, M_UNDO, M_CLEARALL, M_LOOPSET, M_STEP, M_DHIT, M_STEPSSET, M_HOLD, M_TSND, M_PANIC,
       M_NADD, M_NDEL, M_TLEN, M_LOCK, M_LKCLEAR, M_MUTE, M_TPAR, M_HOLDOFF, M_HOLDMV, M_FREEZE, M_LOOPOFF, M_TCLEAR,
       M_FXOFF, M_MEQ, M_MASTER, M_CHO, M_RVB, M_ARP, M_MOVE, M_ANS, M_ANSV, M_ANSD };
typedef struct { uint8_t t; int16_t a, b; float f, g, h; } msg_t;
#define QN 512u
static msg_t q[QN];
static volatile uint32_t q_w, q_r;
static uint8_t sh_rhy[4], sh_nrhy;
static uint32_t sh_ev[DAB_NTRK][DAB_LOOP_N];  /* kept loops on their way to the audio side */
static uint16_t sh_n[DAB_NTRK], sh_len[DAB_NTRK], sh_flen[DAB_NTRK];
static uint8_t sh_bars[DAB_NTRK], sh_takes[DAB_NTRK][DAB_TAKES], sh_ntakes[DAB_NTRK];
static uint8_t sh_pat[DAB_NTRK][DAB_TLANE][DAB_TPAT], sh_edit, sh_dn[DAB_NTRK], sh_two;
static uint8_t sh_own[DAB_NDRUM * DAB_RMAX];
static float sh_mvp[DAB_NTRK], sh_mvd[DAB_NTRK];   /* (0.27) every track's PAN and CHOP DEPTH, SPEED on their way */
static uint8_t sh_mvs[DAB_NTRK];
static float sh_an[DAB_NANS][7] PLAT_POOL;   /* (0.28) each ANSWER voice's sound's knobs on their way (in the pool, as
                                         * its other state) */

#ifdef DAB_TRACE
void dab_trace(int drum, float amp, uint32_t clock);   /* the test harness's: each drum hit, when */
static uint64_t trace_t;
#endif

static inline float noise(void)
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (float)(int32_t)seed * (1.0f / 2147483648.0f);
}
static inline float rnd01(void)                 /* the ornaments' own dice, 0..1 */
{
    seedOrn ^= seedOrn << 13; seedOrn ^= seedOrn >> 17; seedOrn ^= seedOrn << 5;
    return (float)(seedOrn >> 8) * (1.0f / 16777216.0f);
}
C1_INLINE float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* ----------------------------------------------------------- the instruments --- */
/* each instrument's own knobs when the left hand or the drone plays it: tone, buzz, cents apart, breath, body,
 * attack s, release s */
static const float MD_DEF[MD_COUNT][7] = {
    {0.70f, 0.45f, 14.0f, 0.15f, 0.55f, 0.010f, 0.05f},    /* mijwiz */
    {0.85f, 0.60f, 6.0f, 0.10f, 0.75f, 0.015f, 0.06f},     /* zurna */
    {0.65f, 0.15f, 10.0f, 0.00f, 0.40f, 0.005f, 0.12f},    /* keyboard lead */
    {0.60f, 0.10f, 4.0f, 0.15f, 0.50f, 0.060f, 0.15f},     /* violin */
    {0.40f, 0.00f, 0.0f, 0.55f, 0.50f, 0.080f, 0.20f},     /* ney */
    {0.60f, 0.20f, 12.0f, 0.05f, 0.50f, 0.015f, 0.08f},    /* accordion */
    {0.55f, 0.00f, 10.0f, 0.00f, 0.40f, 0.200f, 0.60f},    /* strings */
    {0.60f, 0.10f, 0.0f, 0.00f, 0.50f, 0.005f, 0.06f},     /* organ */
    {0.75f, 0.35f, 0.0f, 0.20f, 0.50f, 0.005f, 1.50f},     /* buzuq */
    {0.45f, 0.05f, 0.0f, 0.15f, 0.35f, 0.005f, 1.10f},     /* oud */
    {0.85f, 0.10f, 0.0f, 0.10f, 0.60f, 0.005f, 0.90f},     /* qanun */
    {0.55f, 0.30f, 12.0f, 0.00f, 0.50f, 0.030f, 0.10f},    /* brass */
    {0.70f, 0.20f, 8.0f, 0.00f, 0.50f, 0.005f, 0.08f},     /* square */
};
static float kexpN(float sec) { return fm_expf(-(float)BS / (sec * SR)); }
static float kexp(float sec) { return fm_expf(-1.0f / (sec * SR)); }

static void make_tone(tone_t *t, int model, float tone, float buzz, float det, float breath, float body, float atk,
                      float rel)
{
    float fc = 300.0f * fm_exp2f(tone * 5.0f), bf;   /* 300 Hz .. 9.6 kHz */
    if (model < 0 || model >= MD_COUNT) model = MD_MIJWIZ;
    t->model = (uint8_t)model;
    t->lpQ = 1.2f; t->bpQ = 0.6f; t->bpMix = 0.0f; t->dryMix = 1.0f;
    t->drive = 1.0f + buzz * 5.0f; t->driveN = 1.0f / (0.6f + 0.4f * t->drive);
    t->noise = breath * 0.35f;
    t->detA = fm_exp2f(-det / 2400.0f); t->detB = fm_exp2f(det / 2400.0f);
    t->pw = 0.5f; t->gain = 1.0f; t->rings = rel; t->bright = 0.25f + tone * 0.7f; t->fenv = 0.0f;
    bf = 700.0f * fm_exp2f(body * 2.0f);             /* 700 Hz .. 2.8 kHz */
    switch (model) {
    case MD_MIJWIZ:                                  /* two pipes, a little apart: the beating, a nasal body, the buzz */
        t->pw = 0.46f; t->bpMix = 1.6f; t->dryMix = 0.55f; t->bpQ = 0.45f; t->gain = 0.55f; break;   /* (each gain: about -18 dB on a phrase) */
    case MD_ZURNA:                                   /* a double reed through a narrow bell: loud and nasal */
        bf *= 1.25f; t->bpMix = 2.6f; t->dryMix = 0.25f; t->bpQ = 0.25f; t->drive += 2.0f; t->gain = 0.60f; break;
    case MD_LEAD:                                    /* the keyboard's lead: two saws through a resonant low-pass */
        t->lpQ = 1.4f - body * 1.15f; t->gain = 0.50f; break;
    case MD_VIOLIN:
        bf *= 0.8f; t->bpMix = 1.0f; t->dryMix = 0.7f; t->bpQ = 0.7f; t->gain = 0.5f; break;
    case MD_NEY:                                     /* a pure tone and breath tuned to the note */
        t->noise = breath * 1.6f; t->gain = 0.38f; t->bpQ = 0.18f; break;
    case MD_ACCORDION:
        t->pw = 0.32f; t->bpMix = 0.9f; t->dryMix = 0.7f; t->bpQ = 0.6f; t->gain = 0.45f; break;
    case MD_STRINGS:
        t->gain = 0.40f; break;
    case MD_ORGAN:
        t->gain = 0.27f; break;
    case MD_BRASS:
        t->fenv = 2.5f; t->lpQ = 1.0f; t->gain = 0.55f; break;
    case MD_SQUARE:
        t->pw = 0.5f - body * 0.42f; t->gain = 0.40f; break;
    default:                                         /* the strings plucked: the pick's brightness, the body's resonance */
        t->bpF = svf_f(bf * 0.35f); t->bpMix = model == MD_OUD ? 1.2f : 0.6f; t->bpQ = 0.5f;
        t->gain = model == MD_QANUN ? 1.3f : model == MD_OUD ? 1.1f : 0.9f; t->bright = 0.08f + tone * 0.85f; break;
    }
    if (!MD_PLUCKED(model)) t->bpF = svf_f(bf);
    if (t->lpQ < 0.15f) t->lpQ = 0.15f;
    t->lpTop = svf_top(t->lpQ);
    if (t->lpTop > 1.18f) t->lpTop = 1.18f;
    t->lpF = svf_f(fc);
    if (t->lpF > t->lpTop) t->lpF = t->lpTop;
    t->atkN = 1.0f - kexpN((atk < 0.001f ? 0.001f : atk) * 0.33f);   /* (most of the way there in the attack's time) */
    t->atkW = MD_PLUCKED(t->model) ? clampf((atk - 0.03f) * (1.0f / 0.07f), 0.0f, 1.0f) : 0.0f;   /* (0.34, the owner's
                                         * 12-02 "fix the attack on all instruments": up to 0.33 a plucked string's
                                         * ATTACK did nothing, its pluck whole at once) */
    t->relN = kexpN((rel < 0.01f ? 0.01f : rel) * 0.145f);            /* (60 dB down in the release's time) */
}
static float clip_rms(float dr)          /* clip3's output, RMS, for a sine of 0.8 driven by dr (BUZZ's level, below) */
{
    float s = 0.0f;
    int k;
    for (k = 0; k < 32; k++) { float y = clip3(0.8f * sin_turn((float)k * (1.0f / 32.0f)) * dr); s += y * y; }
    return fm_sqrtf(s * (1.0f / 32.0f));
}
static void buzz_heard(tone_t *t, int model, float tone, float buzz)   /* a lead sound's BUZZ as buzz: as loud at any
                                         * BUZZ as at its instrument's own, and the low-pass after the drive opening
                                         * with it (an octave over its own BUZZ, closing one under), so what the drive
                                         * adds is heard. At its own BUZZ, exactly as before. Up to 0.23 the drive's
                                         * normalising alone left BUZZ 100 some 6 dB under 0 on the mijwiz, and the
                                         * low-pass took what it added: the owner, 11-25: "when it's on 0 it feels more
                                         * buzz and when it's on 100 it feels no buzz" */
{
    float b0 = MD_DEF[model][1], d0 = 1.0f + b0 * 5.0f + (model == MD_ZURNA ? 2.0f : 0.0f);
    float fc = 300.0f * fm_exp2f(tone * 5.0f + (buzz - b0));
    if (buzz == b0 || MD_PLUCKED(model)) return;   /* (a string: too quiet at its drive to be clipped by it, BUZZ
                                         * only its level there, as before) */
    t->driveN = clip_rms(d0) / (clip_rms(t->drive) * (0.6f + 0.4f * d0));
    t->lpF = svf_f(fc);
    if (t->lpF > t->lpTop) t->lpF = t->lpTop;
}
static void tone_default(tone_t *t, int model)
{
    const float *d;
    if (model < 0 || model >= MD_COUNT) model = MD_STRINGS;
    d = MD_DEF[model];
    make_tone(t, model, d[0], d[1], d[2], d[3], d[4], d[5], d[6]);
}

/* every note's pitch: its key, that key's tuning (the quarter tones), the transposition and the fine tuning */
C1_INLINE float key_pitch(int n)   /* (inline: the second core's code has it too) */
{
    return (float)n + (float)ntune[((n % 12) + 12) % 12] * 0.01f;
}
static uint32_t scale_mask(void) { uint32_t s = (uint32_t)par[P_SCALE]; return s ? s & 0xFFFu : 0xAB5u; }
static int scale_has(int n) { return (int)(scale_mask() >> (((n % 12) + 12) % 12) & 1u); }
static float step_up(int n, int tr)    /* to the neighbour above, semitones (TRILL TO, of track tr's sound) */
{
    int k, t = (int)tpar[tr][S_TRILLTO];
    if (t == 2) return 0.5f;
    if (t == 1) return 1.0f;
    for (k = n + 1; k <= n + 4; k++) if (scale_has(k)) return key_pitch(k) - key_pitch(n);
    return 2.0f;
}
static float step_down(int n, int tr)
{
    int k, t = (int)tpar[tr][S_TRILLTO];
    if (t == 2) return 0.5f;
    if (t == 1) return 1.0f;
    for (k = n - 1; k >= n - 4; k--) if (scale_has(k)) return key_pitch(n) - key_pitch(k);
    return 2.0f;
}
static int scale_deg(int r, int k)  /* the k-th note of the maqam above key r, semitones (by its keys) */
{
    uint32_t s = scale_mask();
    int d = 0, i = 0;
    if (!(s >> (r % 12) & 1u)) {    /* r is not one of its keys: the major scale's steps */
        static const int8_t MAJ[8] = {0, 2, 4, 5, 7, 9, 11, 12};
        return MAJ[k & 7] + 12 * (k >> 3);
    }
    while (i < k && d < 36) { d++; if (s >> ((r + d) % 12) & 1u) i++; }
    return d;
}

/* ----------------------------------------------------------- what follows --- */
static uint8_t dirty;               /* a knob moved: derive() before anything that reads what it works out */
static void drum_shape(int i);
static void derive(void)
{
    int i;
    float g;
    for (i = 0; i < DAB_NTRK; i++) {    /* each track's note sound, by its family */
        tone_t *t = &TT[i];
        int x = tidx[i];
        switch (tfam[i]) {
        case SF_LEAD: {                 /* a lead sound: its track's own knobs (or its instrument's own tone) */
            const float *p = tpar[i];
            if (!tplain[i]) {
                make_tone(t, x, p[S_TONE], p[S_BUZZ], p[S_DETUNE], p[S_BREATH], p[S_BODY], p[S_ATTACK], p[S_RELEASE]);
                buzz_heard(t, t->model, p[S_TONE], p[S_BUZZ]);
            }
            else tone_default(t, x);
            break;
        }
        case SF_LEFT:
            tone_default(t, x);
            t->gain *= 0.8f;
            break;
        case SF_BASS:
            make_tone(t, MD_ORGAN, 0.5f, x == 2 ? 0.6f : 0.1f, 0.0f, 0.0f, 0.5f, 0.004f, 0.08f);
            t->model = (uint8_t)(x < 0 || x >= DAB_BASSV ? 0 : x);
            break;
        case SF_DRONE: {                /* the drone's sound: one of the lead's instruments that hold a note */
            static const uint8_t DM[DAB_NDRONE] = {MD_MIJWIZ, MD_ORGAN, MD_STRINGS, MD_ACCORDION, MD_NEY, MD_VIOLIN, MD_BRASS};
            tone_default(t, DM[x < 0 || x >= DAB_NDRONE ? 0 : x]);
            if (t->model == MD_MIJWIZ) { t->drive = 1.0f + 0.25f * 5.0f; t->driveN = 1.0f / (0.6f + 0.4f * t->drive); }
            if (t->model == MD_BRASS) t->lpF = svf_f(2200.0f);    /* (held: its filter as it sits once the note is open) */
            break;
        }
        default:
            break;
        }
    }
    K.tune = par[P_TUNE] * 0.01f + par[P_TRANSPOSE];
    K.vib = par[P_VIBDEPTH] * 0.5f;                                     /* semitones at full depth */
    K.vibDelay = par[P_VIBDELAY];
    K.ornD = 0.5f / clampf(par[P_ORNSPEED], 2.0f, 40.0f) * SR;          /* a grace note's length, samples */
    K.velAmt = par[P_VELAMT];
    K.glideK = par[P_GLIDE] < 0.002f ? 1.0f : 1.0f - kexpN(par[P_GLIDE] * 0.5f);
    for (i = 0; i < DAB_NTRK; i++) {    /* (each track's own sound's: as the whole instrument's from its knobs) */
        const float *p = tpar[i];
        KT[i].tune = p[S_TUNE] * 0.01f + p[S_TRANSPOSE];
        KT[i].vib = p[S_VIBDEPTH] * 0.5f;
        KT[i].vibDelay = p[S_VIBDELAY];
        KT[i].ornD = 0.5f / clampf(p[S_ORNSPEED], 2.0f, 40.0f) * SR;
        KT[i].glideK = p[S_GLIDE] < 0.002f ? 1.0f : 1.0f - kexpN(p[S_GLIDE] * 0.5f);
    }
    K.stabRelN = kexpN(0.025f);          /* the backing's stabs let go in 0.17 s */
    K.bassDecN = kexpN(0.5f * par[P_BASSDECAY]); K.bassRelN = kexpN(0.06f); K.bassAtk = 1.0f - kexpN(0.003f);
    for (i = 0; i < DAB_NDRUM; i++) {
        /* each drum: its decay and tuning by the sound it was last hit with (DRUMV_*), its track's pitch */
        drum_shape(i);
        K.dg[i] = dlv[i] * (DR_LOW[i] ? (par[P_BALANCE] > 0.0f ? 1.0f - par[P_BALANCE] : 1.0f)    /* (its part's volume: */
                                     : (par[P_BALANCE] < 0.0f ? 1.0f + par[P_BALANCE] : 1.0f));  /* at the mix) */
    }
    K.tone = par[P_KITTONE] >= 0.999f ? 1.0f : 1.0f - fm_expf(-TWO_PI * 1200.0f * fm_exp2f(par[P_KITTONE] * 3.8f) / SR);
    K.acc = 1.0f + par[P_ACCENT] * 0.7f;
    K.ageLp = 1.0f - fm_expf(-TWO_PI * 16000.0f * fm_exp2f(-par[P_AGE] * 2.3f) / SR);
    K.ageHp = 1.0f - fm_expf(-TWO_PI * (30.0f + par[P_AGE] * 150.0f) / SR);
    K.ageG = 1.0f + par[P_AGE] * 2.2f; K.ageN = 1.0f / (1.0f + par[P_AGE] * 0.9f);
    K.dg2 = 1.0f + par[P_DRIVE] * 6.0f; K.dn2 = 1.0f / (0.55f + 0.45f * K.dg2);
    {
        int sy = (int)par[P_DELAYSYNC];
        float beat = 60.0f / clampf(par[P_TEMPO], 30.0f, 300.0f), tm = sy == 1 ? beat * 0.5f : sy == 2 ? beat * 0.75f
                     : sy == 3 ? beat : par[P_ECHOTIME];
        while (tm > 0.69f) tm *= 0.5f;
        K.echoTarget = clampf(tm * SR, 100.0f, (float)(ECHO_N - 4));
    }
    g = 500.0f * fm_exp2f(par[P_BRIGHT] * 4.9f);
    bq_set(&fBrL, LP, g, 0.7f); bq_set(&fBrR, LP, g, 0.7f);
    bq_set(&fBass, LP, par[P_BASSTONE] < 60.0f ? 60.0f : par[P_BASSTONE], 0.8f);
    for (i = 0; i < DAB_NTRK; i++) {     /* (each track's bass filter: the setting, its own state) */
        fBassT[i].b0 = fBass.b0; fBassT[i].b1 = fBass.b1; fBassT[i].b2 = fBass.b2; fBassT[i].a1 = fBass.a1; fBassT[i].a2 = fBass.a2;
    }
}

/* ---------------------------------------------------- a knob's move, the locks --- */
static void strip_set(int k, float v)   /* a track's filter, -1..1: a low-pass from 20 kHz (just left of 0) down to 150 Hz;
                                         * a high-pass from 20 Hz up to 2.5 kHz; 0 none. Taken up by its next block */
{
    strip_t *t = &sp[k];
    float fc, g;
    int mode;
    v = clampf(v, -1.0f, 1.0f);
    mode = v > -0.015f && v < 0.015f ? 0 : v < 0.0f ? -1 : 1;
    t->want = (int8_t)mode;
    if (!mode) return;
    fc = v < 0.0f ? 20000.0f * fm_exp2f(v * 7.06f) : 20.0f * fm_exp2f(v * 6.97f);
    g = fm_tanf(3.14159265f * fc / SR);
    t->gw = g;
    if (mode == t->mode) t->gt = g;     /* (the kind it is already: it moves there) */
}
static void shelf_set(int k, float v)   /* its lows under 150 Hz: x + g lp(x), g -0.95 (-26 dB) .. 2.2 (+10 dB) */
{
    float g = v < 0.0f ? clampf(v, -1.0f, 0.0f) * 0.95f : clampf(v, 0.0f, 1.0f) * 2.2f;
    if (sp[k].g == 0.0f && sp[k].gS == 0.0f) sp[k].lp = 0.0f;
    sp[k].g = g;
}
static int par_plain(int id)            /* read where it is used: nothing to work out again when it moves */
{
    return id <= P_DRONE || (id >= P_GDRUM && id <= P_GMETAL) || (id >= P_SEND && id <= P_SEND_LAST) ||
           (id >= P_RSEND && id <= P_MIDEQ_LAST) || id == P_ECHO ||   /* (the reverb sends, each part's DRIVE,
                                         * HIGH and MID: read and glided in the mix) */
           id == P_ECHOFB || id == P_REVERB || id == P_CHORUS || id == P_PA || id == P_WOW || id == P_HISS;
}
static int par_glides(int id)           /* a jump of it would click: it goes along a line (the volumes and the effects'
                                         * shares: the mix does that itself, a sample at a time) */
{
    return (id >= P_FILTER && id <= P_LOWEQ_LAST) || id == P_ECHO || id == P_ECHOFB || id == P_REVERB || id == P_CHORUS ||
           id == P_PA || id == P_WOW || id == P_HISS;
}
static void par_now(int id, float v)    /* a knob at a value, now */
{
    par[id] = v;
    if (id >= P_FILTER && id <= P_FILTER_LAST) strip_set(id - P_FILTER, v);
    else if (id >= P_LOWEQ && id <= P_LOWEQ_LAST) shelf_set(id - P_LOWEQ, fxOff >> (id - P_LOWEQ) & 1u ? 0.0f : v);
    else if (!par_plain(id)) dirty = 1;
    if (id >= P_PITCH && id <= P_PITCH_LAST)   /* (a track's pitch: there at once, a lock's too; its knob's message
                                         * slides it, pitch_turned) */
        pgGl &= (uint8_t)~(1u << (id - P_PITCH));
}
static void pitch_turned(int t)         /* track t's PITCH from its knob (no lock holds it): a note sound sounding slides
                                         * there; a silent track, a drum sound's, there at once */
{
    if (!SF_DRUM(tfam[t]) && (busWas >> t & 1u)) {   /* (RAGA MEOW's meend: from where it is, its time by the distance) */
        float d = fm_fabsf(par[P_PITCH + t] - pitchS[t]) * (100.0f / 498.045f);
        pgFrom[t] = pitchS[t]; pgTo[t] = par[P_PITCH + t]; pgT[t] = 0.0f;
        pgDur[t] = d > 0.005f ? PG_FOURTH * fm_powf(d, 0.9f) : 0.0f;
        if (pgDur[t] < 0.035f) pgDur[t] = 0.035f;
        pgGl |= (uint8_t)(1u << t);
    } else
        pitchS[t] = par[P_PITCH + t];
}
static void par_to(int id, float v)     /* a knob to a value: at once, or in a few blocks */
{
    int i;
    for (i = 0; i < glN; i++) if (gl[i].id == id) break;
    if (!par_glides(id) || v == par[id] || (i == glN && glN >= NGL)) {
        if (i < glN) gl[i] = gl[--glN];
        par_now(id, v);
        return;
    }
    if (i == glN) glN++;
    gl[i].id = (uint8_t)id; gl[i].to = v; gl[i].left = GL_BLOCKS;
}
static void glide_block(void)           /* each block: the knobs on their way */
{
    int i;
    for (i = 0; i < glN; i++) {
        int id = gl[i].id;
        if (--gl[i].left == 0) { par_now(id, gl[i].to); gl[i] = gl[--glN]; i--; }
        else par_now(id, par[id] + (gl[i].to - par[id]) * 0.5f);
    }
}
static void kn_to(int k, float v)       /* a knob (DAB_LKK) to a value: the whole instrument's, or a track's own sound's
                                         * (track 1's: the whole instrument's of that name with it) */
{
    int t, s;
    if (k < DAB_NLK) { par_to(k, v); return; }
    t = (k - DAB_NLK) / DAB_NSK; s = (k - DAB_NLK) % DAB_NSK;
    tpar[t][s] = v; dirty = 1;
    if (!t) par_to(sp_id(s), v);
}
static int lk_knob(uint32_t l)          /* the knob a lock holds: one of a sound's, its own track's whatever sound is on it
                                         * (0.23, as the pages show it; up to 0.22 on a track without a lead sound track
                                         * 1's) */
{
    return DAB_LKK(DAB_LK_TRK(l), DAB_LK_ID(l));
}
static void lock_free(int k)            /* a knob no lock holds any more: its normal value again */
{
    int i = lkAt[k];
    if (!i) return;
    if (lkHeld[DAB_LK_TRK(lk[i - 1])]) lkHeld[DAB_LK_TRK(lk[i - 1])]--;
    lkAt[k] = 0; st.lk_at[k] = 0;
    kn_to(k, parN[k]);
}
static void lock_hold(int i)            /* the lock in place i holds its knob from now */
{
    uint32_t l = lk[i];
    int k = lk_knob(l), t = DAB_LK_TRK(l);
    if (lkAt[k] && lkHeld[DAB_LK_TRK(lk[lkAt[k] - 1])]) lkHeld[DAB_LK_TRK(lk[lkAt[k] - 1])]--;
    lkAt[k] = (uint8_t)(i + 1); st.lk_at[k] = lkAt[k];
    lkHeld[t]++;
    kn_to(k, (float)DAB_LK_VAL(l) * lkU[DAB_LK_ID(l)]);
}
static void lock_put(int i, uint32_t v) /* a lock in its place (0: none there now) */
{
    uint32_t old;
    int id, k;
    if (i < 0 || i >= DAB_NLOCK || (v && DAB_LK_ID(v) >= DAB_NLK && DAB_LK_ID(v) != DAB_LK_SOUND)) return;
    old = lk[i];
    if (old) {
        id = DAB_LK_ID(old);
        k = id < DAB_NLK ? lk_knob(old) : 0;
        if (id < DAB_NLK && lkAt[k] == i + 1 &&
            (!v || DAB_LK_ID(v) != id || DAB_LK_TRK(v) != DAB_LK_TRK(old) || DAB_LK_STEP(v) != DAB_LK_STEP(old)))
            lock_free(k);               /* (it held its knob: gone, or moved) */
        if (lkN[DAB_LK_TRK(old)]) lkN[DAB_LK_TRK(old)]--;
    }
    lk[i] = v;
    if (!v) return;
    id = DAB_LK_ID(v);
    lkN[DAB_LK_TRK(v)]++;
    if (id >= DAB_NLK) return;          /* (a step's sound: no knob to hold; taken when that step plays) */
    k = lk_knob(v);
    if (lkAt[k] == i + 1) kn_to(k, (float)DAB_LK_VAL(v) * lkU[id]);   /* (holding now: its new value) */
    else if (running && st.tstep[DAB_LK_TRK(v)] == DAB_LK_STEP(v)) lock_hold(i);   /* (its step plays now: from now) */
}
static void lock_clear(int t, int take) /* a track's locks gone (t < 0: every track's); take > 0: those of that take on */
{
    int i;
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = lk[i];
        if (l && (t < 0 || DAB_LK_TRK(l) == t) && (take <= 0 || DAB_LK_TAKE(l) >= take)) lock_put(i, 0);
    }
}
static void lk_step(int t, int s, int trig)   /* track t comes to its step s (trig: a hit or a note begins there) */
{
    int i;
    if (trig && lkHeld[t])              /* what it held ends here (a lock of the same knob here: that value, below): the
                                         * whole instrument's knobs, a sound's */
        for (i = 0; i < DAB_NLKS; i++) if (lkAt[i] && DAB_LK_TRK(lk[lkAt[i] - 1]) == t) lock_free(i);
    if (lkN[t])
        for (i = 0; i < DAB_NLOCK; i++) {
            uint32_t l = lk[i];
            if (!l || DAB_LK_STEP(l) != s || DAB_LK_TRK(l) != t) continue;
            if (DAB_LK_ID(l) == DAB_LK_SOUND) sndLk[t] = (uint8_t)(1 + (DAB_LK_VAL(l) & 63));   /* (this step's sound) */
            else lock_hold(i);
        }
}
static void lk_stop(void)               /* the rhythm stops: every knob its normal value, no step's sound */
{
    int i;
    for (i = 0; i < DAB_NLKS; i++) lock_free(i);
    for (i = 0; i < DAB_NTRK; i++) sndLk[i] = 0;
}

/* ------------------------------------------------------------------- notes --- */
static void release(int m, int tr, int note)   /* a note of that role on that track let go */
{
    int i;
    for (i = 0; i < NV; i++) if (vo[i].used && vo[i].m == m && vo[i].tr == tr && vo[i].n == note && vo[i].gate) vo[i].gate = 0;
}
static int voices_used(void) { int i, used = 0; for (i = 0; i < NV; i++) if (vo[i].used) used++; return used; }
static int voices_live(void) { int i, n = 0; for (i = 0; i < NV; i++) if (vo[i].used && !vo[i].die) n++; return n; }
#define PARTS_OVER (95.0f / 88.0f)      /* (a part's notes: up to here past the budget, COMBO 0.29.1's; 0.36: the kept
                                         * voice's too, an_kept) */
#define U_NOTE 28                       /* (a note of his at its heaviest, the guard's units: below) */
/* (0.36) THE KEPT VOICE (the owner's 12-03: "the answer cut when i play multiple notes on track 7 while the others tracks
 * are playing"; his FM-1 at LOAD 62 to 70 %, Malfuf, track 7's chords, ARP 16THS: four in ten of the cloud's points not
 * played, with his chords most of them. RAGA MEOW 0.38's an_keep1 and cloud_last, COMBO 0.51's an_kc). While ANSWER is
 * ARP with notes to spell, the cloud's last note sounding is kept, as a part of his playing on by itself: its next point
 * a fresh note on it (an_own, even while the load pauses the cloud), and it lives past his cap, in the room his parts have
 * past his budget: his cap counts his notes without it (voices_his), so none of his goes for it, and the shed order, the
 * guard's budget, the load's line and a render over 90 % of its time never take it. It goes only with all that sounds
 * past the parts' line (guard), every voice in use (free_slot: his notes first, as ever), or nothing kept (AN.crit). Its
 * voice gone (rung out, let go), its next point takes a voice anew while the load reads under AN_KEEP_LOAD and all that
 * sounds with it stays under the parts' line, AN_SPARE left free (an_take); up to 0.35 the shed order took it first for
 * any note of his and its next note then met the cloud's line (70 %): with the rhythm and his chords the load sat there */
static int an_kept(void)                /* the kept voice: ANSWER ARP with notes to spell, the cloud's only note sounding (not
                                         * fading out), an answer's: its slot; -1 none */
{
    int i, k = -1;
    if (!AN.keep || AN.crit || AN.on != DAB_ANS_ARP) return -1;
    for (i = 0; i < NV; i++)
        if (vo[i].used && vo[i].m == R_ANS && !vo[i].die) {
            if (k >= 0) return -1;
            k = i;
        }
    return k >= 0 && !cn[(vo[k].an - 1u) % AN_MAX].rv ? k : -1;
}
static int voices_his(void) { return voices_live() - (an_kept() >= 0); }   /* (0.36) the notes his cap counts */
static int plan_units(int ans, int extra, int *pw0, int *pw1);
static void an_kept_room(int extra)     /* (0.36) the kept voice lets go (5 ms, as the guard lets a note go) while all that
                                         * sounds, with extra units more (a note of his starting), is past the parts' line */
{
    int k = an_kept(), w0, w1;
    if (k >= 0 && (float)plan_units(0, extra, &w0, &w1) > (float)st.budget * PARTS_OVER) {
        vo[k].die = 1; vo[k].gate = 0; vo[k].dg = 1.0f;
        st.an_drop++;
#ifdef PLAT_HOST
        AN.kgone++;
#endif
    }
}
static int an_shed1(void);
static void an_unkept(void)             /* (0.36) a voice kept no longer (nothing to spell, ANSWER not ARP): the cloud's notes
                                         * past the guard's budget go now, as the guard would let them (before this block,
                                         * not the next) */
{
    int w0, w1;
    while (AN.n && (float)plan_units(0, 0, &w0, &w1) > (float)st.budget && an_shed1())
        ;
}
static int guard_cap = NV, guard_parts = NV;   /* the notes the load's guard lets sound at once now (below); a part's
                                         * notes up to its own line */
/* (0.25) THE SHED ORDER (one-feel-plan-1201.md B6, COMBO 0.28's shed_rank): which note goes first when the processor has
 * no room: a released note's tail; then the notes of the track that asks for room (its own, the oldest); then the
 * others'; a part that plays on by itself last: a held note (REC), a latched arpeggio's, the backing's chords, the bass
 * line's, the drone line's (the owner: "held parts last"). Within each, the heaviest sound's note first (its units), then
 * the oldest. It fades out in some 5 ms (DIE_K) instead of stopping dead (up to 0.24 the oldest went, a released one
 * first, cut: a click). A note that is not a part's never takes the room of one: with none left but theirs, it does not
 * start, and they play on */
static int held_on(int t, int n);
static int arp_lat(int t);              /* (a track's latched arpeggio playing on by itself, no key of it down) */
#define AR_LATCHED(t) arp_lat(t)
static void shed_count(int m, int tr, int note, int gate, int started);   /* (0.39, the tests; 0.40 the FM-1's readout too:
                                         * below) */
static int v_part(const voice_t *v)
{
    int t = v->tr & 7;
    return v->m == R_BACK || v->m == R_BASS || v->m == R_DRN ||
           (v->m == R_KEY && (held_on(t, v->n) || (AR_LATCHED(t))));
}
static int shed_rank(const voice_t *v, int want)
{
    if (!v->gate) return 0;
    if (v_part(v)) return 3;
    return want >= 0 && (v->tr & 7) == want ? 1 : 2;
}
static int v_units(const voice_t *v);
static int an_shed1(void)               /* (0.28) the shed order's first: one of ANSWER's notes let go (an echo first, then
                                         * one ringing on, then the oldest), fading out as any note the guard lets go: 1;
                                         * 0: none of its sounding (then his, in the order below). (0.36) Never the kept
                                         * voice (an_kept) */
{
    int i, best = -1, br = 0, kk = an_kept();
    for (i = 0; i < NV; i++) {
        const voice_t *v = &vo[i];
        int r;
        if (!v->used || v->m != R_ANS || v->die || i == kk) continue;
        r = cn[(v->an - 1u) % AN_MAX].rv ? 0 : !v->gate ? 1 : 2;
        if (best < 0 || r < br || (r == br && v->vage < vo[best].vage)) { best = i; br = r; }
    }
    if (best < 0) return 0;
    vo[best].die = 1; vo[best].gate = 0; vo[best].dg = 1.0f;
    st.an_drop++;
    return 1;
}
static int an_shed_newest(void)         /* (0.33, RAGA MEOW 0.37's) the newest of ANSWER's notes let go, fading out as any
                                         * note the guard lets go: 1; 0 none sounding. (0.36) Never the kept voice */
{
    int i, best = -1, kk = an_kept();
    for (i = 0; i < NV; i++) {
        const voice_t *v = &vo[i];
        if (!v->used || v->m != R_ANS || v->die || i == kk) continue;
        if (best < 0 || (int32_t)(v->vage - vo[best].vage) > 0) best = i;
    }
    if (best < 0) return 0;
    vo[best].die = 1; vo[best].gate = 0; vo[best].dg = 1.0f;
    st.an_drop++;
#ifdef PLAT_HOST
    AN.hooked++;
#endif
    return 1;
}
static int an_shed_all(void)            /* (0.28, the load's guard) every note of ANSWER's let go: how many */
{
    int k = 0;
    while (an_shed1()) k++;
    return k;
}
static int shed_one(int want, int maxr) /* a note goes (shed_rank's order, below rank maxr; within it the heaviest, then the
                                         * oldest): 1; 0: none. (0.28) ANSWER's before any of his, whatever their rank */
{
    int i, best = -1, br = 0, bu = 0;
    if (AN.n && an_shed1()) return 1;
    for (i = 0; i < NV; i++) {
        const voice_t *v = &vo[i];
        int r, u;
        if (!v->used || v->die || v->used == 2 || v->m == R_ANS) continue;   /* (2: a note starting now, start's octave
                                         * layer; ANSWER's: above, never ranked with his) */
        r = shed_rank(v, want);
        if (r >= maxr) continue;
        u = v_units(v);
        if (best < 0 || r < br || (r == br && (u > bu || (u == bu && v->vage < vo[best].vage)))) { best = i; br = r; bu = u; }
    }
    if (best < 0) return 0;
#ifdef PLAT_HOST
    {                                   /* (0.28: never; 0.36: the kept voice is not in his room) */
        int kk = an_kept();
        for (i = 0; i < NV; i++) if (vo[i].used && vo[i].m == R_ANS && !vo[i].die && i != kk) AN.hisfirst++;
    }
#endif
    shed_count(vo[best].m, vo[best].tr, vo[best].n, vo[best].gate, 1);
    vo[best].die = 1; vo[best].gate = 0; vo[best].dg = 1.0f;
    st.shed++;
    return 1;
}
static int free_slot(int want, int part)   /* a slot for a note of track want (part: one of a part's): room first, in the
                                         * shed order; -1: it gives way */
{
    int i, slot = -1, cap = voice_cap < guard_cap ? voice_cap : guard_cap, capp = voice_cap < guard_parts ? voice_cap : guard_parts;
    while (voices_his() >= (part ? capp : cap))   /* (0.36: his notes, the kept voice past his cap) */
        if (!shed_one(want, part ? 4 : 3)) {
            if (!part) return -1;       /* (none left but a part's: this one gives way) */
            break;
        }
    for (i = 0; i < NV && slot < 0; i++) if (!vo[i].used) slot = i;
    if (slot < 0) {                 /* every slot in use (some fading): the faded furthest goes now, else the shed order's
                                     * (0.28: one of ANSWER's first, its furthest faded, else its oldest: never one of his
                                     * fading out cut short for the cloud's; 0.36: the kept voice too) */
        int best = -1, kk = an_kept();
        for (i = 0; AN.n && i < NV; i++)
            if (vo[i].used && vo[i].m == R_ANS && i != kk &&   /* (0.40: the kept voice after his tails, below) */
                (best < 0 || (vo[i].die && (!vo[best].die || vo[i].dg < vo[best].dg)) ||
                 (!vo[i].die && !vo[best].die && vo[i].vage < vo[best].vage)))
                best = i;
        if (best >= 0 && !vo[best].die) st.an_drop++;
#ifdef PLAT_HOST
        if (best >= 0) AN.cut++;        /* (the tests: one of the cloud's cut for his, every voice in use: never) */
#endif
        if (best < 0)
            for (i = 0; i < NV; i++) if (vo[i].used && vo[i].die && (best < 0 || vo[i].dg < vo[best].dg)) best = i;
        if (best < 0 && kk >= 0 && shed_one(want, 3))   /* (0.40) the cloud's kept voice (the owner's "the answer
                                         * doesnt stop if its locked"): his notes below the parts in the shed order give
                                         * way first (a released note's tail, then a key held, the track asking first, its
                                         * oldest), then the kept voice, then his parts. Up to 0.39 the guard's cap let his
                                         * notes go long before every voice was in use (the processor the limit, the
                                         * drums on the first core); with the drums on the second core more of his sound,
                                         * the sixteen voices are the limit, and his next note took the kept voice: the
                                         * cloud stopped till a voice was free (app/tests/answer_lock_load.txt, part 2) */
            for (i = 0; i < NV; i++) if (vo[i].used && vo[i].die && (best < 0 || vo[i].dg < vo[best].dg)) best = i;
        if (best < 0 && kk >= 0) {
            best = kk;
            st.an_drop++;
#ifdef PLAT_HOST
            AN.cut++;
            AN.kgone++;
#endif
        }
        if (best < 0) {
            if (!shed_one(want, part ? 4 : 3)) return -1;
            for (i = 0; i < NV; i++) if (vo[i].used && vo[i].die && (best < 0 || vo[i].dg < vo[best].dg)) best = i;
        }
        slot = best < 0 ? -1 : best;
        if (slot >= 0) vo[slot].used = 0;
    }
    return slot;
}
static uint8_t leadTr;                  /* the track the lead's keys (and their one-note playing) are on */
static float vel_gain(int vel)
{
    float x = (float)(vel < 1 ? 1 : vel > 127 ? 127 : vel) * (1.0f / 127.0f);
    return 1.0f - K.velAmt + K.velAmt * (0.3f * x + 0.7f * x * x);
}
static inline __attribute__((always_inline)) void ks_pluck(voice_t *v, float amp)   /* a string struck: a period of noise
                                                                                    * into its loop (inline: the second
                                                                                    * core's code has it too) */
{
    v->kexc = (int32_t)v->klen + 2;
    v->kexa = amp;
}
static void orn_start(voice_t *v)       /* (its track's own sound's ornament) */
{
    const float *p = tpar[v->tr];
    int o = (int)p[S_ORNAMENT];
    v->up = step_up(v->n, v->tr); v->down = step_down(v->n, v->tr);
    v->ostep = 0; v->otime = 0; v->ot = 0.0f; v->okk = 0.6f; v->shake = -1.0f; v->oph = 0.0f;
    if (o == ORN_AUTO) {            /* the fast automatic ornament: now and then a grace, a scoop, a turn, a shake */
        float r = rnd01();
        o = ORN_OFF;
        if (r < p[S_ORNAMOUNT]) {
            float c = rnd01();
            o = c < 0.35f ? ORN_MORDENT : c < 0.6f ? ORN_SCOOP : c < 0.75f ? ORN_TURN : 7;   /* 7: two graces */
        }
        if (!MD_PLUCKED(v->model) && rnd01() < p[S_ORNAMOUNT] * 0.5f) v->shake = 0.32f;
    }
    v->orn = (uint8_t)o;
    if (o == ORN_SCOOP) { v->oo = -v->down; v->okk = 1.0f - kexpN(KT[v->tr].ornD * 1.4f / SR); }
    if (o == ORN_SHAKE) v->shake = 0.0f;
}
static C1_CODE void orn_block(voice_t *v, int n)     /* the ornament's offset, a block at a time */
{
    float d = KT[v->tr & 7].ornD;
    if (v->orn == ORN_MORDENT || v->orn == ORN_TURN || v->orn == 7 || v->orn == ORN_TRILL) {
        if ((v->otime -= n) <= 0) {
            static const int8_t MOR[2] = {1, 0}, TRN[4] = {1, 0, -1, 0}, TWO[4] = {1, 0, 1, 0};
            int s = v->ostep++;
            if (v->orn == ORN_MORDENT) { if (s < 2) { v->ot = MOR[s] > 0 ? v->up : 0.0f; v->otime = s < 1 ? (int32_t)d : 0x7FFFFFFF; } }
            else if (v->orn == ORN_TURN || v->orn == 7) {
                const int8_t *p = v->orn == 7 ? TWO : TRN;
                if (s < 4) { v->ot = p[s] > 0 ? v->up : p[s] < 0 ? -v->down : 0.0f; v->otime = s < 3 ? (int32_t)d : 0x7FFFFFFF; }
            } else {                /* the trill: the note, then the neighbour and back while it is held */
                v->ot = s == 0 ? 0.0f : (s & 1) ? v->up : 0.0f;
                v->otime = s == 0 ? (int32_t)(2.0f * d) : (int32_t)d;
                if (!v->gate) { v->ot = 0.0f; v->otime = 0x7FFFFFFF; }
            }
        }
    }
    if (v->shake >= 0.0f && v->age >= v->shake && v->gate) {   /* the shake: the wheel rocked up and back */
        v->oph += clampf(tpar[v->tr & 7][S_ORNSPEED], 2.0f, 40.0f) * 0.55f * (float)n / SR;
        if (v->oph >= 1.0f) v->oph -= 1.0f;
        v->ot = v->up * 0.5f * (1.0f - sin_turn(fracf(v->oph + 0.25f)));
        v->okk = 0.5f;
    } else if (v->shake >= 0.0f && !v->gate) v->ot = 0.0f;
    v->oo += (v->ot - v->oo) * v->okk;
}
static uint8_t ornOff;                  /* the notes started now get no ornament (a fast arpeggio's) */
static void voice_init(voice_t *v, int slot, int m, int tr, int note, int vel, int oct)
{
    const tone_t *t = &TT[tr];
    v->used = 1; v->die = 0; v->dg = 1.0f; v->m = (uint8_t)m; v->n = (uint8_t)note; v->gate = 1; v->oct = (int8_t)oct; v->slot = (uint8_t)slot;
    v->tr = (uint8_t)tr; v->fam = tfam[tr];
    v->model = t->model; v->vel = vel_gain(vel); v->g = 0.0f; v->pp = 1.0f; v->vage = ++vo_age;
    v->gl = 0.0f; v->oo = 0.0f; v->ot = 0.0f; v->okk = 0.6f; v->orn = ORN_OFF; v->shake = -1.0f;
    v->vamt = 0.0f; v->age = 0.0f; v->kexc = 0; v->kpick = 0; v->pick = 0;
    v->s1 = v->s2 = v->s3 = v->s4 = 0.0f; v->kprev = 0.0f; v->kexl = 0.0f; v->kw = 0;
    v->ph1 = seed; v->ph2 = seed * 2654435761u;
    v->base = key_pitch(note) + (float)oct + (v->fam == SF_LEAD ? KT[tr].tune : K.tune);   /* (a lead sound: its own) */
    if (v->fam != SF_BASS && MD_PLUCKED(t->model)) {
        float f = 440.0f * fm_exp2f((v->base - 69.0f) * (1.0f / 12.0f)), L = SR / f - 0.5f;
        int i;
        while (L > (float)(KSN - 4)) L *= 0.5f;
        v->klen = L < 2.0f ? 2.0f : L;
        for (i = 0; i < KSN; i++) ksbuf[slot][i] = 0.0f;
        v->g = 1.0f;
        v->ag = 0.0f;                   /* (0.34: its own voice, a fade in from nothing; the note before rings on its own) */
        ks_pluck(v, v->vel);
    }
    if (v->fam == SF_LEAD && (m == R_KEY || m == R_LOOP) && !ornOff) orn_start(v);
}
static DAB43E_CODE void glide43(int slot, int lead, float last);
static int start(int m, int tr, int note, int vel)   /* a note of that role on that track, with the track's sound (a
                                                      * drum sound on it: none) */
{
    int slot, oct = 0, lead, dbl;
    if (tr < 0 || tr >= DAB_NTRK || SF_DRUM(tfam[tr])) return -1;
    lead = tfam[tr] == SF_LEAD && (m == R_KEY || m == R_LOOP);
    dbl = lead ? (int)tpar[tr][S_DOUBLE] : 0;
    release(m, tr, note);
    {                               /* (0.25: room in the shed order; a part's note: the held, latched, backing, bass,
                                     * drone line's) */
        int part = m == R_BACK || m == R_BASS || m == R_DRN || (m == R_KEY && (held_on(tr, note) || AR_LATCHED(tr)));
        slot = free_slot(tr, part);
        if (slot < 0) {
            shed_count(m, tr, note, 1, 0);
            st.shed++;
            return -1;
        }
    }
    st.starts[tr]++;
    voice_init(&vo[slot], slot, m, tr, note, vel, 0);
    if (dbl) {                      /* the octave layer: a second note with it */
        int s2;
        oct = dbl == 1 ? -12 : 12;
        vo[slot].used = 2;          /* (kept while the second slot is chosen) */
        s2 = free_slot(tr, 0);
        vo[slot].used = 1;
        if (s2 >= 0 && s2 != slot) {
            voice_init(&vo[s2], s2, m, tr, note, vel, oct);
            vo[s2].vel *= 0.6f;
            vo[s2].orn = vo[slot].orn; vo[s2].up = vo[slot].up; vo[s2].down = vo[slot].down; vo[s2].oo = vo[slot].oo;
            vo[s2].okk = vo[slot].okk; vo[s2].shake = vo[slot].shake;
        }
    }
    glide43(slot, lead, lastPitch); /* (0.43) its glide, and its octave's: 0.42's lead glide (up to 0.42 written here,
                                     * before the octave, which took its glide: from lastPitch, read here as 0.42 read
                                     * it), or POLY GLIDE's slide */
    an_kept_room(0);                    /* (0.36: his note in, all that sounds past the parts' line: the kept voice lets go
                                         * now, not a block on) */
    return slot;
}
static void move_voice(voice_t *v, int note, int vel)   /* legato: a sounding note moves to another, no new attack, with
                                                         * its track's GLIDE. (Another note sound than a lead's, 0.23:
                                                         * track 1's tuning, as render_voice gives it, no ornament, and
                                                         * lastPitch, where the next lead note glides from, as it is) */
{
    int lead = v->fam == SF_LEAD;
    float now = v->base + v->gl, nb = key_pitch(note) + (float)v->oct + (lead ? KT[v->tr].tune : K.tune);
    v->n = (uint8_t)note; v->base = nb; v->gl = KT[v->tr].glideK < 1.0f ? now - nb : 0.0f;
    if (v->gl > 24.0f || v->gl < -24.0f) v->gl = 0.0f;
    v->vel += (vel_gain(vel) * (v->oct ? 0.6f : 1.0f) - v->vel) * 0.5f;
    if (lead && !ornOff) orn_start(v);
    else if (lead) {                    /* (a fast arpeggio's note: no ornament, as a note it starts gets none) */
        v->up = step_up(note, v->tr); v->down = step_down(note, v->tr);
        v->orn = ORN_OFF; v->shake = -1.0f; v->ot = 0.0f;
    }
    v->age = 0.0f;
    if (v->oct == 0 && lead) lastPitch = nb;
}
static int held_on(int t, int n)        /* a note HOLD (REC) keeps on track t (the left keys' as set: on track 3's) */
{
    return BGET(heldK[t & 7], n & 127) || (t == PART_LEFT && BGET(heldK[DAB_NTRK], n & 127));
}
#define KEYV(i, t) (vo[i].used && vo[i].m == R_KEY && vo[i].tr == (t) && vo[i].gate && !held_on(t, vo[i].n))
                                        /* (a key's note sounding, not a held one: the keys played on top of a hold move
                                         * and end their own notes, never the held ones, 0.25) */
static void retarget(int t, int note, int vel)   /* one note at a time, legato: track t's key note sounding moves to
                                                  * another key */
{
    int i;
    for (i = 0; i < NV; i++)
        if (KEYV(i, t)) move_voice(&vo[i], note, vel);
}
static void loop_one(int t, int note)   /* a loop's note on a sound that plays one note at a time (LEGATO, MONO), as its
                                         * keys would: LEGATO moves the note sounding there, MONO starts it afresh (0.22,
                                         * a lead sound's; 0.23, any note sound's played from keys; up to 0.21 a loop
                                         * played every sound POLY) */
{
    int i, moved = 0, legato = (int)tpar[t][S_PLAY] == 0 && !MD_PLUCKED(TT[t].model);
    for (i = 0; i < NV; i++) {
        voice_t *v = &vo[i];
        if (!v->used || v->m != R_LOOP || v->tr != t || !v->gate) continue;
        if (legato) { move_voice(v, note, 100); moved = 1; }
        else v->gate = 0;
    }
    if (!moved) start(R_LOOP, t, note, 100);
}

/* --------------------------------------------------------- (0.28) ANSWER --- */
/* (dabke.h) RAGA MEOW 0.29's (meend.c an_*), on DABKE's voices: the answers wait for their onsets in AN.q (the cloud's
 * own clock, samples); ARP steps on the rhythm's clock (its arpeggios'); each of the cloud's notes a voice of vo with
 * the role R_ANS and its sound in TA (TT's are the tracks'), rendered by render_voice as any note, on either core, into
 * the cloud's lines (anL, anR), each its place in the field and its level by cn's gains; mixed after the effects, with
 * its own send into the reverb (post_chain). Its voices only where nothing of his is: an_take */
static tone_t TA[2 * DAB_NANS] PLAT_POOL;   /* each answer voice's sound, then its echoes' */
static float an_rnd(void)               /* 0 .. 1 */
{
    AN.rs = AN.rs * 1664525u + 1013904223u;
    return (float)(AN.rs >> 8) * (1.0f / 16777216.0f);
}
static const float AN_DLY[4] = {0.0f, 0.0625f, 0.125f, 0.25f};   /* (0.32, the owner's 12-02 "it's not the same time it
                                         * plays the other one") DELAY: each voice's onset after his note, a beat's share
                                         * a voice: TOGETHER (as it starts), SMALL (1/16, 1/8, 3/16), MEDIUM (1/8, 1/4, 3/8),
                                         * WIDE (1/4, 1/2, 3/4: up to 0.31's); ARP's points moved on as much */
static const uint8_t AN_DD[4] = {0, 16, 8, 4};   /* (its share as BEAT's part: 1/16, 1/8, 1/4) */
static float an_beat(void) { return 60.0f * SR / clampf(par[P_TEMPO], 30.0f, 300.0f); }   /* (a beat at the tempo:
                                         * samples) */
static int an_snap(int n)               /* the maqam's key nearest key n, by pitch (its quarter tones in; a tie: the lower;
                                         * n itself when it is one) */
{
    float p = key_pitch(n), bd = 1e9f;
    int k, best = n;
    if (scale_has(n)) return n;
    for (k = n - 6; k <= n + 6; k++)
        if (k >= 0 && k <= 127 && scale_has(k) && fm_fabsf(key_pitch(k) - p) < bd) { bd = fm_fabsf(key_pitch(k) - p); best = k; }
    return best;
}
static int an_next_key(int n, int up)   /* the maqam's next key above (below) key n */
{
    int k;
    for (k = 1; k <= 12; k++) {
        int m = up ? n + k : n - k;
        if (m >= 0 && m <= 127 && scale_has(m)) return m;
    }
    return n;
}
static int an_pitch(int n)              /* an answer to his key n: (0.30, the owner's 12-02 "I want them the same note I'm
                                         * playing, not varied") his key exactly, as the maqam tunes it (up to 0.29 now and
                                         * then the maqam's next note or the octave up: an_snap, an_next_key). Its draw
                                         * kept: CHANCE and the velocities fall as they did */
{
    (void)an_rnd();
    return n;
}
static int an_off(int vi)               /* (0.30) VOICE vi OFF: it never plays (no answer, no arpeggio, no echo) */
{
    return AN.model[vi % DAB_NANS] == DAB_AN_OFF;
}
static int an_vel(int vel)              /* a little under his */
{
    float v = (float)vel * (0.72f + 0.14f * an_rnd());
    return v < 8.0f ? 8 : (int)v;
}
static int an_key_of(int note)          /* (his key as the cloud answers it: a bass sound's two octaves up, where his key
                                         * is: the cloud in the keys' register) */
{
    return tfam[AN.core & 7] == SF_BASS && note + 24 <= 127 ? note + 24 : note;
}
static void an_tone(int i)              /* answer voice i's sound for answering (TA[i]) and its echoes' (TA[i + DAB_NANS]).
                                         * An instrument alone (plain, as the voices start): its own tone (as the left hand
                                         * plays it), a quick start (8 ms at most), a plucked one ringing its own ring, the
                                         * others a soft ring (0.6 s), the ORGAN plain (no buzz: the soft round keys). A ready
                                         * sound or a MY SOUND: its own knobs, its start at most 60 ms, a plucked one its
                                         * own ring, the others ringing 0.25 to 1.5 s. Its echoes: the same, held steady (a
                                         * string ringing on, 8 s), their swell made in the mix */
{
    int j = i % DAB_NANS, m = AN.model[j] < MD_COUNT ? AN.model[j] : MD_QANUN;
    const float *d = AN.plain[j] ? MD_DEF[m] : AN.kn[j];
    float atk, rel, buzz = AN.plain[j] && m == MD_ORGAN ? 0.0f : d[1];
    if (AN.plain[j]) {
        atk = d[5] < 0.008f ? d[5] : 0.008f;
        rel = MD_PLUCKED(m) ? d[6] : 0.6f;
    } else {
        atk = clampf(d[5], 0.001f, 0.06f);
        rel = MD_PLUCKED(m) ? clampf(d[6], 0.05f, 4.0f) : clampf(d[6], 0.25f, 1.5f);
    }
    if (AN.rev > 0.0f) {                /* (0.35, the owner's 12-02 "remove the reverses and put attack there instead ...
                                         * it starts always like today and if I want to add attack then I increase": the
                                         * answer's own ATTACK, where REVERSES was: 0 its start as ever, up to 2 s; a
                                         * plucked answer fades in, as a track's (atkW)) */
        float a = 0.005f * fm_exp2f(8.64386f * AN.rev);
        if (a > atk) atk = a;
    }
    make_tone(&TA[j], m, d[0], buzz, d[2], d[3], d[4], atk, rel);
    if (!AN.plain[j]) buzz_heard(&TA[j], m, d[0], buzz);   /* (its BUZZ as a track's sound has it) */
    make_tone(&TA[j + DAB_NANS], m, d[0], buzz, d[2], d[3], d[4], 0.005f, MD_PLUCKED(m) ? 8.0f : 0.04f);
    if (!AN.plain[j]) buzz_heard(&TA[j + DAB_NANS], m, d[0], buzz);
}
static void an_target(const cn_t *c, uint32_t at, float *l, float *r)   /* its gains at the cloud's clock at: its place
                                         * in the field (equal power), CLOUD, its instrument's gain, its level; an echo
                                         * rising as a ring played backwards to its end, there cut in 8 ms */
{
    int vi = c->vi % DAB_NANS;
    float g = AN.cloud * AN_TRIM * AN.vg[vi] * c->g, p = c->rv ? -AN_PAN[vi] : AN_PAN[vi], u = (p + 1.0f) * 0.125f;
    if (c->rv) {
        float tt = (float)(int32_t)(at - c->at), ln = (float)c->len + 1.0f;
        g *= tt < ln ? fm_exp2f(AN_ESW * (tt / ln - 1.0f)) : fm_maxf(0.0f, 1.0f - (tt - ln) * (1.0f / AN_CUT));
    }
    *l = g * 1.4142136f * sin_turn(u + 0.25f);
    *r = g * 1.4142136f * sin_turn(u);
}
static int plan_units(int ans, int extra, int *pw0, int *pw1);
static float an_cost(int units);
static float an_meas(void);
#ifdef PLAT_HOST
#define AN_WHY(k) (AN.why[k]++)
#else
#define AN_WHY(k) ((void)0)
#endif
static int an_take(int rev, int vi, int may_free, int *ci)   /* a voice for one of the cloud's notes (answer voice vi's):
                                         * a free one, from the top (his take the lowest), under the voice cap and the
                                         * load's guard, AN_SPARE left free, AN_MAX of its own at most; the load as
                                         * measured at its peak of late, with its notes started lately and this one,
                                         * under AN_LINE (0.29), the plan with it in the guard's budget, the load under
                                         * its line (AN.hold): its slot (>= 0; its place in the list in ci). None: -1 when
                                         * one of its own was let go for it (may_free; no free voice: an answer lets go an
                                         * echo, else one ringing on, else its oldest; an echo only an echo or one ringing
                                         * on): the next block tries again; -2 none (never one of his: it is not played) */
{
    int cap = voice_cap < guard_cap ? voice_cap : guard_cap, i, k = -1, best = -1, br = 0, w0, w1, kk;
    int u = AN_U[AN.model[vi % DAB_NANS] % MD_COUNT];
    if (!rev && AN.keep && !AN.crit && AN.on == DAB_ANS_ARP) {   /* (0.36) the kept cloud with no note sounding (its
                                         * last one rung out or let go): a voice anew, past the cloud's own gates (the
                                         * load's pause, its line, the guard's budget and its share): the load as measured
                                         * under the guard's line (AN_KEEP_LOAD), all that sounds with it under the parts'
                                         * line, AN_SPARE left free; it lives past his cap (an_kept). Its last one of
                                         * another instrument now (VOICE turned): that one lets go for it (5 ms) */
        int live = 0, last = -1;
        for (i = 0; i < NV; i++) if (vo[i].used && vo[i].m == R_ANS && !vo[i].die) { live++; last = i; }
        if (live == 1 && cn[(vo[last].an - 1u) % AN_MAX].vi == vi % DAB_NANS && vo[last].model != TA[vi % DAB_NANS].model) {
            vo[last].die = 1; vo[last].gate = 0; vo[last].dg = 1.0f;
            live = 0;
        }
        for (i = 0; i < AN_MAX && k < 0; i++) if (!cn[i].live) k = i;
        if (!live && k >= 0 && voices_used() < NV - AN_SPARE && an_meas() < AN_KEEP_LOAD &&
            (float)plan_units(0, u, &w0, &w1) <= (float)st.budget * PARTS_OVER)
            for (i = NV - 1; i >= 0; i--)
                if (!vo[i].used) {
#ifdef PLAT_HOST
                    AN.kstart++;
#endif
                    *ci = k;
                    return i;
                }
        k = -1;
    }
    if (AN.hold) {
        AN_WHY(0);
        return -2;
    }
    if (AN.pk + AN.pend + an_cost(u) > AN_LINE) {   /* (0.29: the load as measured, its peak, its notes on their way
                                         * and this one past the line: not played) */
        AN_WHY(1);
        return -2;
    }
    if (plan_units(0, u, &w0, &w1) > (int)st.budget ||   /* (past the guard's budget: it would go at once; or the
                                         * cloud's own past its share of it) */
        (float)(plan_units(1, u, &w0, &w1) - plan_units(-1, 0, &w0, &w1)) > AN_SHARE * (float)st.budget) {
        AN_WHY(2);
        return -2;
    }
    for (i = 0; i < AN_MAX && k < 0; i++) if (!cn[i].live) k = i;
    if (k >= 0 && voices_live() < cap && voices_used() < NV - AN_SPARE)
        for (i = NV - 1; i >= 0; i--)
            if (!vo[i].used) { *ci = k; return i; }
    kk = an_kept();
    for (i = 0; may_free && i < NV; i++) {
        const voice_t *v = &vo[i];
        int r;
        if (!v->used || v->m != R_ANS || v->die || i == kk) continue;   /* (0.36: never the kept voice) */
        r = cn[(v->an - 1u) % AN_MAX].rv ? 0 : !v->gate ? 1 : 2;
        if (rev && r > 1) continue;
        if (best < 0 || r < br || (r == br && v->vage < vo[best].vage)) { best = i; br = r; }
    }
    if (best < 0) {
        AN_WHY(3);
        return -2;
    }
    vo[best].die = 1; vo[best].gate = 0; vo[best].dg = 1.0f;
    return -1;
}
static int an_own(int vi)               /* (RAGA MEOW's "its own last one: a fresh note on it") answer voice vi's last
                                         * answer, sounding still (not fading out, its sound as it is now): its place in
                                         * the list; -1 none */
{
    int i;
    for (i = 0; i < AN_MAX; i++) {
        const cn_t *c = &cn[i];
        const voice_t *v = &vo[c->slot % NV];
        if (c->live && !c->rv && c->vi == vi && v->used && v->m == R_ANS && v->an == i + 1 && !v->die &&
            v->model == TA[vi].model)
            return i;
    }
    return -1;
}
static void an_again(int ci, int note, int vel)   /* the new note on its voice's last one: its key, its gate again; a
                                         * string's ring damped to a quarter and plucked anew (as a hand stops it and
                                         * plays); another's envelope on from where it is, its velocity half the way */
{
    voice_t *v = &vo[cn[ci].slot % NV];
    v->n = (uint8_t)note;
    v->base = key_pitch(note) + K.tune;
    v->gate = 1;
    v->age = 0.0f;
    v->vage = ++vo_age;
    if (MD_PLUCKED(v->model)) {
        int i;
        for (i = 0; i < KSN; i++) ksbuf[v->slot][i] *= 0.25f;
        v->vel = vel_gain(vel);
        v->g = 1.0f;
        if (TA[cn[ci].vi % DAB_NANS].atkW > 0.0f) v->ag = 0.0f;   /* (0.35: the answer's ATTACK, each note again) */
        ks_pluck(v, v->vel);
    } else
        v->vel += (vel_gain(vel) - v->vel) * 0.5f;
}
static void an_start(int slot, int ci, int note, int vel)   /* cloud note ci on voice slot: voice_init's, with its own
                                         * sound (TA), the maqam's tuning (K's, as every note not a lead sound's), no
                                         * ornament, no glide */
{
    voice_t *v = &vo[slot % NV];
    const tone_t *t = &TA[cn[ci].vi % DAB_NANS + (cn[ci].rv ? DAB_NANS : 0)];
    v->used = 1; v->die = 0; v->dg = 1.0f; v->m = R_ANS; v->n = (uint8_t)note; v->gate = 1; v->oct = 0; v->slot = (uint8_t)(slot % NV);
    v->tr = 0; v->fam = SF_N; v->an = (uint8_t)(ci + 1);
    v->model = t->model; v->vel = vel_gain(vel); v->g = 0.0f; v->pp = 1.0f; v->vage = ++vo_age;
    v->gl = 0.0f; v->oo = 0.0f; v->ot = 0.0f; v->okk = 0.6f; v->orn = ORN_OFF; v->shake = -1.0f; v->ostep = 0; v->otime = 0;
    v->up = v->down = 0.0f; v->oph = 0.0f;
    v->vamt = 0.0f; v->age = 0.0f; v->kexc = 0; v->kpick = 0; v->pick = 0;
    v->s1 = v->s2 = v->s3 = v->s4 = 0.0f; v->kprev = 0.0f; v->kexl = 0.0f; v->kw = 0;
    v->ph1 = AN.rs; v->ph2 = AN.rs * 2654435761u;   /* (its own dice: the engine's noise untouched) */
    v->base = key_pitch(note) + K.tune;
    if (MD_PLUCKED(t->model)) {
        float f = 440.0f * fm_exp2f((v->base - 69.0f) * (1.0f / 12.0f)), L = SR / f - 0.5f;
        int i;
        while (L > (float)(KSN - 4)) L *= 0.5f;
        v->klen = L < 2.0f ? 2.0f : L;
        for (i = 0; i < KSN; i++) ksbuf[v->slot][i] = 0.0f;
        v->g = 1.0f;
        v->ag = 0.0f;                   /* (0.35: the answer's ATTACK fades it in) */
        ks_pluck(v, v->vel);
    }
}
#ifdef PLAT_HOST
static int an_ms, an_his;               /* (the tests': the note's onset after his, ms (-1: an arpeggio's); his key) */
#endif
static int an_play(int vi, int note, int vel, int rev, uint32_t len, int last)   /* one of the cloud's notes now (an
                                         * answer, an arpeggio's, an echo), sounding len samples: an answer on its voice's
                                         * last one still sounding (a fresh note on it), else on a voice nothing sounds on;
                                         * 1 done (played, or no voice for it: not played); 0 (not its last try) one of
                                         * the cloud's own let go for it: the next block */
{
    int ci = -1, s = 0;
    cn_t *c;
    vi %= DAB_NANS;
    if (an_off(vi)) return 1;           /* (0.30: its voice OFF since: not played) */
    if (!rev && (!AN.hold || an_kept() >= 0))   /* (0.36: the kept voice's next point on it, even while the load pauses
                                         * the cloud: the load's line let its others go, it sounds on) */
        ci = an_own(vi);
    if (ci >= 0) {                      /* (its own last one: the new note on it) */
        c = &cn[ci];
        an_again(ci, note, vel);
        c->g = 1.0f;
        c->at = AN.clk; c->len = len; c->off = AN.clk + len;
    } else {
        ci = 0;
        s = an_take(rev, vi, !last, &ci);
        if (s == -1 && !last) return 0;
        if (s < 0) {                    /* (no spare voice: not played) */
            st.an_drop++;
#ifdef PLAT_HOST
            AN.adrop += !rev;
#endif
            return 1;
        }
        c = &cn[ci];
        c->slot = (uint8_t)s; c->vi = (uint8_t)vi; c->rv = (uint8_t)(rev != 0); c->live = 1;
        c->g = rev ? AN.rev : 1.0f;
        c->at = AN.clk; c->len = len;
        c->off = AN.clk + len + (rev ? (uint32_t)AN_CUT + 2u : 0u);   /* (an answer: let go there, ringing on; an echo:
                                         * its cut done there, its voice free at the next block) */
#ifdef PLAT_HOST
        AN.eover += rev && vo[s].used;
#endif
        an_start(s, ci, note, vel);
        an_target(c, AN.clk, &c->gl, &c->gr);   /* (new: its gains at once where it sounds) */
        c->gl1 = c->gl; c->gr1 = c->gr;
        AN.n++;
        AN.pend += an_cost(AN_U[vo[s].model % MD_COUNT]);   /* (0.29: on its way into the load's reading) */
    }
    st.answers++;
#ifdef PLAT_HOST
    if (rev) AN.echoes++;
    else {
        AN.cnt[c->vi]++;
        AN.lnote[c->vi] = (int16_t)note;
        AN.lms[c->vi] = (int16_t)an_ms;
        AN.lkey[c->vi] = (int16_t)an_his;
        AN.lvel[c->vi] = (uint8_t)vel;
    }
    if (!scale_has(note)) AN.outside++;
    AN.varied += note != an_his;
#endif
    if (!rev && 0 && AN.nq < AQN) {     /* (its reversed echo, a quarter of a beat on: 0.35, none, REVERSES' place is
                                         * the answer's ATTACK) */
        AN.q[AN.nq].at = AN.clk + (uint32_t)(0.25f * an_beat());
        AN.q[AN.nq].note = (uint8_t)note;
        AN.q[AN.nq].vel = (uint8_t)vel;
        AN.q[AN.nq].vi = (uint8_t)(vi % DAB_NANS);
        AN.q[AN.nq].his = (uint8_t)note;
        AN.q[AN.nq++].rev = 1;
    }
    return 1;
}
static void an_key(int note, int vel)   /* a key of the core's, his (its keys, MIDI in), down (vel) or up (0): ON, each
                                         * voice answers it with CHANCE at its onset (the queue full: in an echo's place,
                                         * else not) */
{
    int i, j;
    for (i = 0; i < AN.nk && AN.key[i] != note; i++)
        ;
    if (!vel) {                         /* (let go: no longer held) */
        if (i < AN.nk) {
            for (j = i; j < AN.nk - 1; j++) { AN.key[j] = AN.key[j + 1]; AN.kvel[j] = AN.kvel[j + 1]; }
            AN.nk--;
        }
        return;
    }
    if (i == AN.nk) {
        if (AN.nk >= 8) {               /* (the oldest gone) */
            for (j = 0; j < 7; j++) { AN.key[j] = AN.key[j + 1]; AN.kvel[j] = AN.kvel[j + 1]; }
            AN.nk = 7;
        }
        AN.key[AN.nk] = (uint8_t)note;
        AN.kvel[AN.nk++] = (uint8_t)vel;
    }
    if (AN.on != DAB_ANS_ON) return;
    {
        float b = an_beat();
        int n = an_key_of(note);
        for (i = 0; i < DAB_NANS; i++)
            if (!an_off(i) && an_rnd() < AN.chance) {   /* (0.30: a voice OFF never) */
                uint32_t d = (uint32_t)(AN_DLY[AN.dly & 3] * b * (float)(i + 1));   /* (0.32: DELAY's) */
                int k = AN.nq;
                if (k >= AQN)
                    for (k = 0; k < AQN && !AN.q[k].rev; k++)
                        ;
                if (k >= AQN) {
                    st.an_drop++;
#ifdef PLAT_HOST
                    AN.adrop++;
#endif
                    continue;
                }
                if (k == AN.nq) AN.nq++;
                else st.an_drop++;      /* (the echo it takes the place of) */
                AN.q[k].at = AN.clk + d;
                AN.q[k].note = (uint8_t)an_pitch(n);
                AN.q[k].vel = (uint8_t)an_vel(vel);
                AN.q[k].vi = (uint8_t)i;
                AN.q[k].rev = 0;
                AN.q[k].his = (uint8_t)n;
            }
    }
}
static int an_holds(int t)              /* (0.38) track t holds notes by REC (its frozen notes, its REC-held arpeggio's) */
{
    return t >= 0 && t < DAB_NTRK && (heldK[t][0] | heldK[t][1] | heldK[t][2] | heldK[t][3]) != 0;
}
static void an_unlock(int t)            /* (0.38) track t no longer one of the cloud's locks */
{
    int i, j;
    for (i = j = 0; i < DAB_NTRK; i++)
        if (AN.lko[i] && AN.lko[i] != t + 1)
            AN.lko[j++] = AN.lko[i];
    while (j < DAB_NTRK)
        AN.lko[j++] = 0;
    AN.lkept &= (uint8_t)~(1u << (t & 7));
}
static void an_lock(int t)              /* (0.38) track t the cloud's newest lock */
{
    int i;
    an_unlock(t);
    for (i = DAB_NTRK - 1; i > 0; i--)
        AN.lko[i] = AN.lko[i - 1];
    AN.lko[0] = (uint8_t)(t + 1);
}
static int an_locked(int t)             /* (0.38) track t one of the cloud's locks */
{
    int i;
    for (i = 0; i < DAB_NTRK && AN.lko[i]; i++)
        if (AN.lko[i] == t + 1) return 1;
    return 0;
}
static int an_hold_trk(void)            /* (0.31, the owner's 12-02: "when I select a different track while the notes are
                                         * freezing ... it stops"; 0.38, his 12-03: "if I lock the answer with a specific
                                         * instrument it should stay with it, and if I change instrument it keeps playing
                                         * with that unless I go back and stop it from that instrument") the cloud's hold:
                                         * the newest of its locks still holding a note. A lock whose notes all went (each
                                         * let go by its lit key) is no longer one, unless PLAY's stop keeps it for its
                                         * return; none left: -1 (the picked track's, as ever) */
{
    int i, j, n, t;
    for (n = 0; n < DAB_NTRK && AN.lko[n]; n++)
        ;
    for (i = j = 0; i < n; i++) {
        t = AN.lko[i] - 1;
        if (an_holds(t) || (AN.lkept >> t & 1u))
            AN.lko[j++] = AN.lko[i];
    }
    while (j < n)
        AN.lko[j++] = 0;
    for (i = 0; i < DAB_NTRK && AN.lko[i]; i++)
        if (an_holds(AN.lko[i] - 1))
            return AN.lko[i] - 1;
    return -1;
}
static void an_freeze(int t, int how)   /* (0.31) REC on track t (after it), held on the core while ANSWER is ARP: the
                                         * cloud's lock (the newest: it leads; let go, the one before it leads again,
                                         * 0.38). how: 0 let go (none on it), 1 frozen by REC, (0.38) 2 let go by PLAY's
                                         * stop (a lock kept for its return), 3 frozen again by PLAY's return or after a
                                         * power-on (a lock as it was: in its place; none at all and it the core while
                                         * ANSWER is ARP: one, as REC), (0.39) 4 a lock 2 kept whose return never comes
                                         * (a REC ARM tapped, its press's letting go stands): it ends, its track holding
                                         * nothing (frozen again meanwhile: as it is) */
{
    if (t < 0 || t >= DAB_NTRK) return;
    if (how == 0 || (how == 4 && !an_holds(t))) {
        an_unlock(t);
        return;
    }
    if (how == 4)
        return;
    if (how == 2) {
        if (an_locked(t)) AN.lkept |= (uint8_t)(1u << t);
        return;
    }
    AN.lkept &= (uint8_t)~(1u << t);
    if (!an_holds(t) || (how == 3 && AN.lko[0]))   /* (PLAY's return: a lock back in its place; another track back
                                         * picked takes over none, as RAGA MEOW 0.45's: a lock forms there only with
                                         * none at all, after a power-on or a jam loaded) */
        return;
    if (t == AN.core && AN.on == DAB_ANS_ARP)
        an_lock(t);
}
static int an_arpset(int t, uint32_t *m);   /* (0.33) track t's arpeggio's set while it runs, into m (a bit a note; 0:
                                         * only counted): its notes, 0 none */
static int an_held(uint8_t *c, int *vel)   /* (ARP) the notes held on the core: his keys down, and what REC holds there;
                                         * (0.31) the cloud's hold: its held notes alone, as they are (keys played on top
                                         * of it, on any track, change nothing); low to high, one each, eight at most (as
                                         * the cloud answers them); their velocity (his keys' mean; none down, or the
                                         * hold's: 90). (0.33, RAGA MEOW 0.37's: the owner's 12-02 "you should be playing
                                         * now the sitar and the answer") and its own arpeggio's set while it runs,
                                         * whatever keeps it (keys down, LATCH, REC; up to 0.32 a LATCHed arpeggio with its
                                         * keys let go gave the cloud nothing) */
{
    int t = AN.core & 7, w, n = 0, i, vs = 0, h = an_hold_trk(), s = h >= 0 ? h : t;
    uint32_t m[4];
    for (w = 0; w < 4; w++)
        m[w] = h >= 0 ? heldK[h][w] : keyDn[t][w] | heldK[t][w];
    an_arpset(s, m);
    for (w = 0; w < 4 && n < 8; w++) {
        uint32_t b = m[w];
        for (i = 0; b && i < 32 && n < 8; i++, b >>= 1)
            if (b & 1u) {
                int k = w * 32 + i;
                c[n++] = (uint8_t)(tfam[s] == SF_BASS && k + 24 <= 127 ? k + 24 : k);   /* (an_key_of's, its track's) */
            }
    }
    for (i = 0; i < AN.nk; i++) vs += AN.kvel[i];
    *vel = h < 0 && AN.nk ? vs / AN.nk : 90;
    return n;
}
static int an_clock(void)               /* (ARP) its arpeggios step now (their clock runs, as the arpeggios') */
{
    int t = AN.core & 7, w;
    if (AN.on != DAB_ANS_ARP) return 0;
    if (an_hold_trk() >= 0) return 1;   /* (0.31: the cloud's hold) */
    for (w = 0; w < 4; w++) if (keyDn[t][w] | heldK[t][w]) return 1;
    return an_arpset(t, 0) > 0;         /* (0.33: its own arpeggio running) */
}
static uint32_t an_pt(uint32_t k, int npb, uint32_t s)   /* (ARP) point k of a voice's: npb a beat, s its shift */
{
    return (k / (uint32_t)npb) * BEAT + ((k % (uint32_t)npb) * BEAT + s) / (uint32_t)npb;
}
static uint32_t an_point(uint32_t clock, int npb, int i)   /* (ARP) voice i's next point after clock (BEAT a beat):
                                         * npb a beat, each voice's moved on by its onset (a quarter, a half, three
                                         * quarters of a beat, as its answers: at 8THS voices 1 and 3 on the 16ths
                                         * between, voice 2 on the 8ths; at 16THS all on the 16ths) */
{
    uint32_t dd = AN_DD[AN.dly & 3], s = dd ? (uint32_t)(((i + 1) * npb) % (int)dd) * (BEAT / dd) : 0u;   /* (0.32: DELAY's;
                                         * TOGETHER: every voice on the same points) */
    uint32_t k = (clock / BEAT) * (uint32_t)npb + (clock % BEAT) * (uint32_t)npb / BEAT;
    k = k ? k - 1u : 0u;
    while (an_pt(k, npb, s) <= clock) k++;
    return an_pt(k, npb, s);
}
static void an_arp(void)                /* (ARP) while notes are held on the core, each voice plays them on the clock's
                                         * points, its own order (voice 1 up, voice 2 down, voice 3 wandering), CHANCE
                                         * gating each; let go, the arpeggios end (their tails ringing) */
{
    uint8_t c[8];
    int vel, n = AN.on == DAB_ANS_ARP ? an_held(c, &vel) : 0, i, npb = AN.npb;
    uint32_t clock = running ? beatFix : uaClock;
    float step;
    {                                   /* (0.36: notes to spell, a voice on: its last note kept, an_kept) */
        uint8_t was = AN.keep;
        AN.keep = (uint8_t)(n > 0 && (!an_off(0) || !an_off(1) || !an_off(2)));
        if (was && !AN.keep) an_unkept();
    }
    if (!n) {
        AN.arun = 0;
        return;
    }
    if (npb != 1 && npb != 2 && npb != 3 && npb != 4 && npb != 6 && npb != 8) npb = 2;
    step = an_beat() / (float)npb;
    if (!AN.arun || AN.arunRun != running || AN.anpb != npb) {   /* (the first held, another clock, another ARP RATE:
                                         * each voice from its next point; the first held: up from the lowest, down from
                                         * the highest, wandering from the middle) */
        if (!AN.arun)
            for (i = 0; i < DAB_NANS; i++) AN.aidx[i] = (int8_t)(i == 0 ? -1 : i == 1 ? n : n / 2);
        AN.arun = 1; AN.arunRun = running; AN.anpb = (uint8_t)npb;
        for (i = 0; i < DAB_NANS; i++) AN.anext[i] = an_point(clock, npb, i);
    }
    for (i = 0; i < DAB_NANS; i++) {
        int k;
        if ((int32_t)(clock - AN.anext[i]) < 0) continue;
        AN.anext[i] = an_point(clock, npb, i);
        k = AN.aidx[i];
        if (i == 0) k = k + 1 >= n ? 0 : k + 1;   /* (up) */
        else if (i == 1) k = k - 1 < 0 ? n - 1 : k - 1;   /* (down) */
        else {                          /* (wandering: a step either way, now and then two, turning back at the ends; one
                                         * note held: that one) */
            float u = an_rnd();
            k += u < 0.4f ? -1 : u < 0.8f ? 1 : u < 0.9f ? 2 : -2;
            if (n < 2) k = 0;
            else if (k < 0) k = -k > n - 1 ? n - 1 : -k;
            else if (k >= n) k = 2 * (n - 1) - k < 0 ? 0 : 2 * (n - 1) - k;
        }
        k = k < 0 ? 0 : k >= n ? n - 1 : k;
        AN.aidx[i] = (int8_t)k;
        if (!an_off(i) && an_rnd() < AN.chance) {   /* (0.30: a voice OFF steps on, silent) */
#ifdef PLAT_HOST
            an_ms = -1;
            an_his = c[k];
            AN.lph[i] = clock;
#endif
            an_play(i, an_pitch(c[k]), an_vel(vel), 0, (uint32_t)(0.6f * step), 1);
        }
    }
}
static void an_block(int n)             /* (each block, before its notes) the cloud's notes ending, the answers due, ARP's
                                         * steps, the gains of this block; its lines empty */
{
    int i, j;
    uint8_t cl = 0;
    AN.clk += (uint32_t)n;
    AN.hold = AN.hold > (uint32_t)n ? AN.hold - (uint32_t)n : 0u;
    for (i = 0; i < AN_MAX; i++) {      /* each of its notes: ended (its voice silent, or another's now: his, the guard's),
                                         * its time's end (an answer let go, ringing on; an echo's cut done: free) */
        cn_t *c = &cn[i];
        voice_t *v = &vo[c->slot % NV];
        if (!c->live) continue;
        if (!v->used || v->m != R_ANS || v->an != i + 1) { c->live = 0; AN.n--; continue; }
        if ((int32_t)(AN.clk - c->off) >= 0) {
            if (c->rv) { v->used = 0; c->live = 0; AN.n--; continue; }
            v->gate = 0;
        }
    }
    for (j = 0; j < AN.nq;)             /* the answers whose onset has come (one waiting for a voice of the cloud's let go
                                         * for it: an eighth of a beat at most) */
        if ((int32_t)(AN.clk - AN.q[j].at) >= 0) {
            float b = an_beat();
            int r = AN.q[j].rev;
#ifdef PLAT_HOST
            an_ms = (int)(AN_DLY[AN.dly & 3] * b * (float)(AN.q[j].vi + 1) * (1000.0f / SR) + 0.5f);
            an_his = AN.q[j].his;
#endif
            if (an_play(AN.q[j].vi, AN.q[j].note, AN.q[j].vel, r, (uint32_t)((r ? 0.75f : 0.5f) * b),
                        (int32_t)(AN.clk - AN.q[j].at) >= (int32_t)(0.125f * b)))
                AN.q[j] = AN.q[--AN.nq];
            else
                j++;
        } else
            j++;
    an_arp();
    for (i = 0; i < AN_MAX; i++) {      /* the gains: this block from where the last ended to where this one ends (an
                                         * answer's glide, some 5 ms: CLOUD turned; an echo's swell and cut as they are) */
        cn_t *c = &cn[i];
        float l, r;
        if (!c->live) continue;
        an_target(c, AN.clk + (uint32_t)n, &l, &r);
        c->gl = c->gl1;
        c->gr = c->gr1;
        if (!c->rv) {
            l = fm_fabsf(l - c->gl) <= 0.001f * fm_maxf(l, c->gl) ? l : c->gl + (l - c->gl) * AN_GL;
            r = fm_fabsf(r - c->gr) <= 0.001f * fm_maxf(r, c->gr) ? r : c->gr + (r - c->gr) * AN_GL;
        }
        c->gl1 = l;
        c->gr1 = r;
        if (!vo[c->slot % NV].die) cl |= (uint8_t)(1u << c->vi);
    }
    if (AN.n)
        for (i = 0; i < n; i++) anL[0][i] = anR[0][i] = 0.0f;
    st.cloud = cl;
    st.an_voices = AN.n;
}
static void an_reset(void)              /* (stopped, a panic) no answer waits, no key held, ARP from its start */
{
    AN.nq = 0;
    AN.nk = 0;
    AN.arun = 0;
    if (AN.keep) {                      /* (0.36: nothing kept till ARP spells again) */
        AN.keep = 0;
        an_unkept();
    }
}
static void an_quiet(void)              /* (ANSWER OFF) nothing waits; its notes let go, ringing out */
{
    int i;
    an_reset();
    for (i = 0; i < NV; i++)
        if (vo[i].used && vo[i].m == R_ANS && vo[i].gate) vo[i].gate = 0;
}

/* ------------------------------------------------- automatic accompaniment --- */
static void chord_off(void)
{
    int i;
    for (i = 0; i < nAcc; i++) release(R_BACK, PART_LEFT, accNotes[i]);
    nAcc = 0;
}
static int loop_has(int t);             /* (track t has a loop: it is his) */
static void chord_on(void)
{
    int i, iv[3], n = 3;
    chord_off();
    accId = chordRoot;
    if (loop_has(PART_LEFT)) return;    /* (track 3 is his: what he recorded, not the backing with it) */
    if ((int)par[P_CHORDTYPE] == 1 && scale_has(chordRoot)) { iv[0] = 0; iv[1] = scale_deg(chordRoot, 2); iv[2] = scale_deg(chordRoot, 4); }
    else { iv[0] = 0; iv[1] = 7; iv[2] = 12; }
    for (i = 0; i < n; i++) {
        int nt = 48 + chordRoot + iv[i];
        start(R_BACK, PART_LEFT, nt, 100); accNotes[nAcc++] = (uint8_t)nt;
    }
    accId = chordRoot;
}
static void play_bass(int iv)
{
    int n = 28 + ((chordRoot - 4 + 24) % 12) + iv;      /* E1 .. Eb2, and above */
    if (bassNote >= 0) release(R_BASS, PART_BASS, bassNote);
    bassNote = -1;
    if (loop_has(PART_BASS)) return;    /* (track 4 is his: no bass line with it) */
    bassNote = n;
    start(R_BASS, PART_BASS, n, 100);
}
static void stop_acc(void)
{
    chord_off();
    if (bassNote >= 0) { release(R_BASS, PART_BASS, bassNote); bassNote = -1; }
}
static void hold_chord(void)
{
    stop_acc();
    if (backStyle != 3) chord_on();
    if (bassStyle != 4) play_bass(0);
    holding = 1;
}
static void find_root(void)
{
    int i, root = -1;
    for (i = 0; i < 128; i++) if (lowerHeld[i]) { root = i % 12; break; }
    if (root < 0) return;
    st.left_root = (int8_t)root;        /* (the same root again: shown again) */
    if (root != chordRoot) { chordRoot = root; if (!running) hold_chord(); }
    else if (!running && !holding) hold_chord();
}
static void acc_step(int a, int step)
{
    int div = gdiv[a];
    if (backStyle == 0) {
        uint8_t c = grid[a][DAB_LCHORD][step];
        if (c != 2) chord_off();
        if (c == 1) chord_on();
    } else if (backStyle == 1) {
        if (!nAcc || accId != chordRoot) chord_on();
    } else if (backStyle == 2) {    /* the maqam's notes in turn, an eighth at a time */
        if (div != 4 || !(step & 1)) {
            static const int8_t DEG[6] = {0, 2, 4, 7, 4, 2};
            int nt = 48 + chordRoot + scale_deg(chordRoot, DEG[arpPos++ % 6u]);
            chord_off(); start(R_BACK, PART_LEFT, nt, 90); accNotes[nAcc++] = (uint8_t)nt;
        }
    }
    if (bassStyle <= 2) {
        uint8_t b = grid[a][DAB_LBASS][step];
        if (b) {
            if (bassStyle == 1) play_bass(0);
            else if (bassStyle == 2) play_bass((walkPos++ & 1u) ? 12 : 0);
            else play_bass(b == 2 ? scale_deg(chordRoot, 4) : b == 3 ? 12 : b == 4 ? scale_deg(chordRoot, 2)
                           : b == 5 ? scale_deg(chordRoot, 3) : b == 6 ? scale_deg(chordRoot, 6) : 0);
        }
    } else if (bassStyle == 3 && step % div == 0) {
        static const int8_t WK[8] = {0, 1, 2, 3, 4, 3, 2, 1};
        play_bass(scale_deg(chordRoot, WK[walkPos++ % 8u]));
    }
}

/* ------------------------------------------------------------------- drums --- */
static void drum_shape(int i)           /* drum i's decay and tuning, by the sound and the track it is hit from */
{
    static const float VT[4][DAB_DRUMV] = {{1.0f, 0.72f, 1.4f, 0.9f}, {1.0f, 0.78f, 1.3f, 1.12f}, {1.0f, 0.85f, 1.8f, 1.0f},
                                           {1.0f, 1.35f, 0.72f, 1.0f}};
    static const float VD[4][DAB_DRUMV] = {{1.0f, 2.2f, 0.4f, 0.7f}, {1.0f, 1.6f, 0.7f, 2.4f}, {1.0f, 1.9f, 0.35f, 3.0f},
                                           {1.0f, 0.8f, 1.3f, 2.4f}};
    static const float KC[DAB_DRUMV] = {1.0f, 0.3f, 1.6f, 3.0f}, CF[DAB_DRUMV] = {1250.0f, 900.0f, 2600.0f, 1100.0f};
    static const float CQ[DAB_DRUMV] = {1.4f, 0.9f, 2.0f, 1.2f};
    int g = DR_PART[i] - PART_KICK, dv = dvar[i] & 3, tr = dtr[i];
    K.d[i] = kexp(DRUM_TIME[i] * par[P_KITDECAY] * ddec[i] * VD[g][dv]);
    K.dt[i] = par[P_KITTUNE] * dtune[i] * VT[g][dv] * fm_exp2f(par[P_PITCH + tr] * (1.0f / 12.0f)) / SR;
    if (i == D_KICK) K.kclick = KC[dv];
    if (i == D_CLAP && dv != clapV) {
        clapV = dv;
        bq_set(&fClapS, BP, CF[dv], CQ[dv]);   /* (0.40: the first core's; the drums' own fClap takes it at once when
                                         * made here, else as their job begins: DJ's cb) */
        if (!dLate) { fClap.b0 = fClapS.b0; fClap.b1 = fClapS.b1; fClap.b2 = fClapS.b2; fClap.a1 = fClapS.a1; fClap.a2 = fClapS.a2; }
    }
}
static void trig(int k, float a, int tr, int var)   /* drum k now, from track tr's sound (number var of its family) */
{
    float g = a * K.dg[k];
    if (par[P_LOOSE] > 0.001f) g *= 1.0f + par[P_LOOSE] * 0.35f * noise();
    if (g <= 0.001f || par[PART_VOL[tr]] <= 0.0f || (muteM >> tr & 1u)) return;   /* (its track turned down or
                                                                                     * muted: not played at all) */
    if (dtr[k] != tr || dvar[k] != var) { dtr[k] = (uint8_t)tr; dvar[k] = (uint8_t)var; drum_shape(k); }
    st.hits[k]++;
    st.starts[tr]++;
    partLive[tr] = (int32_t)(SR * 2.0f);
#ifdef DAB_TRACE
    dab_trace(k, g, (uint32_t)trace_t);
#endif
    drumLive = (int32_t)(SR * 2.0f);
    if (dLate) {                        /* (0.40) struck as its block's job begins (the drums of the block before may be in
                                         * the making on the second core now) */
        DJ[djF & 1u].qm |= (uint16_t)(1u << k);
        DJ[djF & 1u].qg[k] = g;
        return;
    }
    drum_hit(k, g);
}
#define WRAP(p) do { if ((p) >= 1.0f) (p) -= 1.0f; } while (0)
static void trig_lane(int t, int lane, float a);
/* the rhythm's drum k (its steps, its variations, its fills): its track's sound plays it, unless that track is his */
#define RTRIG(k, a) do { if (!(dedit >> DR_PART[k] & 1u)) trig_lane(DR_PART[k], DR_LANE[k], a); } while (0)
static float bus[DAB_NTRK][BS];
C1_INLINE float c1_bq_run(bq_t *f, float x)   /* (0.40) bq_run's own, line for line, forced inline: the job's code calls
                                         * none in the flash */
{
    float y;
    x += DN;
    y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}
C1_INLINE float c1_noise(uint32_t *s)  /* (0.40) noise()'s own, from the drums' place in the noise (sd) */
{
    uint32_t x = *s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}
/* the drums' m samples of a block: each drum into the line of the track it was hit from (o: the mix's own lines, bus,
 * at once as up to 0.39; or the job's, dl, a block late). T, kd: each drum's tuning and decay, kc the kick's click, tr
 * each drum's track, sd where their noise is (0.40: one block at a time, on either core: the same operations in the
 * same order as 0.39's drums(i), sample by sample, so the same samples) */
static C1_CODE void drums_blk(float (*o)[BS], int m, const float *T, const float *kd, float kc, const uint8_t *tr,
                              uint32_t *sd)
{
    int i;
    for (i = 0; i < m; i++) {
    float n = c1_noise(sd), h1, h2;
    if (D.dum > 0.0005f) {          /* the darbuka's dum: a deep ring that drops as it starts */
        D.dumPh += (92.0f + 70.0f * D.dumP) * T[D_DUM]; WRAP(D.dumPh);
        D.dumPh2 += 215.0f * T[D_DUM]; WRAP(D.dumPh2);
        o[tr[D_DUM]][i] += (sin_turn(D.dumPh) + 0.25f * D.dumP * sin_turn(D.dumPh2)) * D.dum * 1.15f;
        D.dum *= kd[D_DUM]; D.dumP *= 0.9975f;
    }
    if (D.tek > 0.0005f) {          /* tek: the rim, bright, with the drum's metal ringing */
        D.tekPh += 2350.0f * T[D_TEK]; WRAP(D.tekPh);
        o[tr[D_TEK]][i] += (c1_bq_run(&fTek, n) * 1.1f + sin_turn(D.tekPh) * 0.45f) * D.tek;
        D.tek *= kd[D_TEK];
    }
    if (D.ka > 0.0005f) {
        D.kaPh += 1880.0f * T[D_KA]; WRAP(D.kaPh);
        o[tr[D_KA]][i] += (c1_bq_run(&fKa, n) * 0.9f + sin_turn(D.kaPh) * 0.3f) * D.ka;
        D.ka *= kd[D_KA];
    }
    if (D.slap > 0.0005f) {
        D.slapPh += 330.0f * T[D_SLAP]; WRAP(D.slapPh);
        o[tr[D_SLAP]][i] += (n * 0.6f + sin_turn(D.slapPh) * 0.5f) * D.slap;
        D.slap *= kd[D_SLAP];
    }
    if (D.tabl > 0.0005f) {         /* the tabl's big side: a boom and the beater */
        D.tablPh += (56.0f + 85.0f * D.tablP) * T[D_TABL]; WRAP(D.tablPh);
        o[tr[D_TABL]][i] += sin_turn(D.tablPh) * D.tabl * 1.3f + n * D.tablC * 0.35f;
        D.tabl *= kd[D_TABL]; D.tablP *= 0.997f; D.tablC *= 0.985f;
    }
    if (D.tik > 0.0005f) {          /* its thin stick on the other side */
        D.tikPh += 1650.0f * T[D_TIK]; WRAP(D.tikPh);
        o[tr[D_TIK]][i] += (n - hp1) * D.tik * 0.6f + sin_turn(D.tikPh) * D.tik * 0.3f;
        D.tik *= kd[D_TIK];
    }
    hp1 += 0.6f * (n - hp1); h1 = n - hp1;
    hp2 += 0.6f * (h1 - hp2); h2 = h1 - hp2;
    if (D.riq > 0.0005f || D.dafJ > 0.0005f) {      /* the jingles: four squares out of tune with each other */
        float mm = 0.0f, j;
        int k;
        for (k = 0; k < 4; k++) { static float MT[4] = {3110.0f, 4370.0f, 5530.0f, 6820.0f}; mph[k] += MT[k] * T[D_RIQ]; WRAP(mph[k]); mm += mph[k] < 0.5f ? 0.25f : -0.25f; }
        mhp += 0.5f * (mm - mhp);
        j = (mm - mhp) * 0.8f + h2 * 0.5f;
        o[tr[D_RIQ]][i] += j * D.riq * 0.45f + c1_bq_run(&fRiq, n) * D.riqS * 0.5f;
        o[tr[D_DAF]][i] += j * D.dafJ * 0.3f;
        D.riq *= kd[D_RIQ]; D.dafJ *= kd[D_RIQ]; D.riqS *= 0.992f;
    }
    if (D.daf > 0.0005f) {
        D.dafPh += (78.0f + 30.0f * D.dafP) * T[D_DAF]; WRAP(D.dafPh);
        o[tr[D_DAF]][i] += sin_turn(D.dafPh) * D.daf * 0.95f;
        D.daf *= kd[D_DAF]; D.dafP *= 0.996f;
    }
    if (D.sag > 0.0005f) {          /* sagat: finger cymbals, three partials apart */
        static float SG[3] = {2930.0f, 4410.0f, 6230.0f};   /* (0.40: in RAM, as the job's code reads nothing in the
                                         * flash; MT the same) */
        int k;
        float s = 0.0f;
        for (k = 0; k < 3; k++) { D.sagPh[k] += SG[k] * T[D_SAGAT]; WRAP(D.sagPh[k]); s += sin_turn(D.sagPh[k]); }
        o[tr[D_SAGAT]][i] += s * D.sag * 0.22f;
        D.sag *= kd[D_SAGAT];
    }
    if (D.kick > 0.0005f) {         /* the drum machine's kick */
        D.kickPh += (46.0f + 120.0f * D.kickP) * T[D_KICK]; WRAP(D.kickPh);
        o[tr[D_KICK]][i] += clip3(sin_turn(D.kickPh) * 1.4f) * D.kick * 1.1f + n * D.kickC * 0.3f * kc;
        D.kick *= kd[D_KICK]; D.kickP *= 0.9965f; D.kickC *= 0.9f;
    }
    if (D.clap > 0.0005f) {         /* hands: three quick slaps and a tail */
        int32_t c = D.clapN++;
        float e;
        if (c < 1300) e = 1.0f - (float)(c % 433) * (1.0f / 433.0f);
        else { D.clapT = c == 1300 ? 0.75f : D.clapT * kd[D_CLAP]; e = D.clapT; }
        o[tr[D_CLAP]][i] += c1_bq_run(&fClap, n) * e * D.clap * 1.6f;
        if (c > 1300 && D.clapT < 0.0005f) D.clap = 0.0f;
    }
    if (D.snare > 0.0005f || D.snareN > 0.0005f) {
        D.snPh += 185.0f * T[D_SNARE]; WRAP(D.snPh);
        D.snPh2 += 330.0f * T[D_SNARE]; WRAP(D.snPh2);
        o[tr[D_SNARE]][i] += (sin_turn(D.snPh) + 0.6f * sin_turn(D.snPh2)) * D.snare * 0.3f + c1_bq_run(&fSn, n) * D.snareN * 0.85f;
        D.snare *= kd[D_SNARE]; D.snareN *= kd[D_SNARE] * 0.9995f;
    }
    if (D.shk > 0.0005f) {
        D.shkA += (1.0f - D.shkA) * 0.01f;
        o[tr[D_SHAKER]][i] += h2 * D.shk * D.shkA * 0.35f;
        D.shk *= kd[D_SHAKER];
    }
    }
}
/* (0.40) the job's drums: block k's, from its record (the hits struck as it begins, its drums' settings as the block
 * left them), into dl. Every index it reads bounded (a misread core's: one drum's track, a hit's drum). 0: a doubt */
static C1_CODE int drums_job(const djob_t *J)
{
    uint8_t tr[DAB_NDRUM];
    uint32_t sd = J->sd, qm = J->qm;
    int k, i, m = (int)J->m, ok = 1;
    for (k = 0; k < DAB_NTRK; k++) for (i = 0; i < BS; i++) dl[k][i] = 0.0f;   /* (a doubt: silent, never the last
                                         * block's again) */
    if (m < 1 || m > BS || (qm >> DAB_NDRUM)) return 0;
    for (k = 0; k < DAB_NDRUM; k++) {
        tr[k] = J->tr[k];
        if (tr[k] >= DAB_NTRK) { tr[k] = 0; ok = 0; }
        if (qm >> k & 1u) drum_hit(k, J->qg[k]);
    }
    fClap.b0 = J->cb[0]; fClap.b1 = J->cb[1]; fClap.b2 = J->cb[2]; fClap.a1 = J->cb[3]; fClap.a2 = J->cb[4];
    drums_blk(dl, m, J->dt, J->d, J->kclick, tr, &sd);
    return ok;
}

/* ------------------------------------------------------------------ rhythm --- */
static void compile(int r, int slot)            /* a rhythm into the slot's steps */
{
    int k, s;
    if (r < DAB_NRHYTHM) {
        int len, div;
        dabke_rhythm_grid(r, grid[slot], &len, &div);
        glen[slot] = (uint8_t)len; gdiv[slot] = (uint8_t)div;
        return;
    }
    r -= DAB_NRHYTHM;
    if (r >= DAB_NOWN) r = 0;
    glen[slot] = ownLen[r]; gdiv[slot] = ownDiv[r];
    for (k = 0; k < DAB_NDRUM; k++) for (s = 0; s < DAB_RMAX; s++) grid[slot][k][s] = ownG[r][k][s];
    for (s = 0; s < DAB_RMAX; s++) {    /* your own: the bass on its low drums, the backing on its teks */
        int lo = ownG[r][D_DUM][s] >= 2 || ownG[r][D_TABL][s] >= 2 || ownG[r][D_KICK][s] >= 2;
        grid[slot][DAB_LBASS][s] = (uint8_t)(lo ? (s * 2 >= ownLen[r] && s % ownDiv[r] ? 2 : 1) : 0);
        grid[slot][DAB_LCHORD][s] = (uint8_t)(ownG[r][D_TEK][s] >= 2 || ownG[r][D_CLAP][s] >= 2);
    }
}
static uint32_t step_time(int32_t s, int div)   /* when step s is due, with its swing */
{
    uint32_t t = (uint32_t)(s / div) * BEAT + (uint32_t)(s % div) * BEAT / (uint32_t)div;
    if ((s & 1) && div != 3) t += (uint32_t)(par[P_SWING] * 0.42f * (float)BEAT / (float)div);
    return t;
}
static void set_active(const uint8_t *list, int n)
{
    uint8_t a[4];
    int na = 0, i, k;
    for (i = 0; i < n && na < 4; i++) {
        int dup = 0;
        if (list[i] >= DAB_NRHYTHM + DAB_NOWN) continue;
        for (k = 0; k < na; k++) if (a[k] == list[i]) dup = 1;
        if (!dup) a[na++] = list[i];
    }
    if (!na) return;
    nact = (uint8_t)na;
    for (i = 0; i < na; i++) {      /* each joins on the common beat */
        int32_t s;
        active[i] = a[i];
        compile(a[i], i);
        s = (int32_t)(beatFix / BEAT * gdiv[i] + ((beatFix % BEAT) * gdiv[i] + BEAT - 1u) / BEAT);
        cnt[i] = s; nextt[i] = step_time(s, gdiv[i]);
    }
    st.steps = glen[0];
}
static void trk_runs(int go);
static void trk_first_key(void);
static void set_run(int go)
{
    int i;
    running = go ? 1 : 0;
    beatFix = 0; beatAcc = 0.0f; bar = 0; fill = 0; inFill = 0; arpPos = 0; walkPos = 0;
    for (i = 0; i < 4; i++) { cnt[i] = 0; nextt[i] = 0; }
    stop_acc(); holding = 0;
    if (!running && accOn && chordRoot >= 0 && nLower) hold_chord();
    st.running = running; st.beat = 0; st.beat_count = 0; st.bar = 0; st.in_fill = 0;
    trk_runs(go);
    if (go) trk_first_key();            /* (a track waiting to record: it records from the rhythm's start, PLAY's too) */
}
static void trk_bar(uint32_t t0);
/* A bar as LENGTH counts it: sixteen steps, or as many whole bars of the leading rhythm as fit in sixteen (twelve in
 * 6/8, fourteen in 7/8, ten in 10/8); a rhythm longer than sixteen: its own bar */
static int bar_steps(void)
{
    int L = glen[0] < 1 ? 1 : glen[0];
    return L >= 16 ? L : L * (16 / L);
}
static int trk_steps(int t)             /* a track's steps on the rhythm's clock: his own; else a bar's, or two bars' */
{
    int b;
    if ((dedit >> t & 1u) && dn[t]) return dn[t];
    b = bar_steps();
    return (tl2 >> t & 1u) && 2 * b <= DAB_TSTEPS ? 2 * b : b > DAB_TSTEPS ? DAB_TSTEPS : b;
}
static void grid_clock(int32_t s);
static void fire(int a)
{
    int32_t s = cnt[a];
    int len = glen[a], div = gdiv[a], step = (int)(s % len), k;
    uint32_t t0 = nextt[a];         /* (when this step was due) */
    cnt[a] = s + 1;
    nextt[a] = step_time(s + 1, div);
    if (a == 0) grid_clock(s);      /* (each track's step now and its locks, before this step's hits) */
    if (a == 0) {
        if (step == 0) {
            chopBar = t0;               /* (0.27: the chop's pulses count from the bar's start) */
            trk_bar(t0);
            int nb = (int)par[P_AUTOFILL], v = (int)par[P_VARIATION];
            if (fill == 2) {        /* out of a fill: the downbeat lands hard */
                fill = 0; inFill = 0; st.in_fill = 0;
                if (fillType == 0) { RTRIG(D_SAGAT, 1.2f); RTRIG(D_TABL, 1.2f); }
                else { RTRIG(D_DUM, 1.3f); RTRIG(D_TABL, 1.3f); RTRIG(D_KICK, 1.2f); RTRIG(D_SAGAT, 1.2f); }
            }
            bar++; st.bar = bar;
            if (nb > 0 && bar % (uint32_t)nb == 0u && !fill) { fill = 1; fillType = (uint8_t)par[P_FILLTYPE]; }
            varNow = (uint8_t)(v == 3 ? (bar % 4u == 0u ? 1 : bar % 8u == 6u ? 2 : 0) : v);
        }
        if (fill == 1 && len - step <= 2 * div) { fill = 2; inFill = 1; st.in_fill = 1; }
        if (fill == 2) {            /* the last two beats of the bar: the fill */
            int qq = step - (len - 2 * div);
            if (qq < 0) qq = 0;
            if (fillType == 0) {    /* a roll: tek and ka in turn, louder and louder, a dum on each beat */
                RTRIG((qq & 1) ? D_KA : D_TEK, 0.45f + 0.8f * (float)qq / (float)(2 * div));
                if (qq % div == 0) { RTRIG(D_DUM, 1.0f); RTRIG(D_TABL, 0.8f); }
            } else if (fillType == 1) {   /* a break: silence, then everyone on the last step */
                if (step == len - 1) { RTRIG(D_TEK, 1.3f); RTRIG(D_SLAP, 1.2f); RTRIG(D_CLAP, 1.2f); RTRIG(D_TIK, 1.2f); }
            } else if (qq % div == 0) {   /* stops: the band hits each beat together */
                RTRIG(D_DUM, 1.3f); RTRIG(D_TABL, 1.2f); RTRIG(D_CLAP, 1.1f); RTRIG(D_KICK, 1.0f);
                if (accOn && chordRoot >= 0 && bassStyle != 4) play_bass(0);
            }
        }
    }
    if (a == 0 && dedit) {              /* his tracks' own steps, lane by lane: their sounds' drums (through a fill too:
                                         * the rhythm's fills are for the tracks it drives) */
        int t, j;
        for (t = 0; t < DAB_NTRK; t++)
            if ((dedit >> t & 1u) && !((loopOff | dJoin) >> t & 1u)) {   /* (SEQ stopped them: kept, silent) */
                int s2 = (int)(s % (dn[t] ? dn[t] : 1));
                for (j = 0; j < DAB_TLANE; j++) {
                    uint32_t c = TP_GET(t, j, s2);
                    if (c) trig_lane(t, j, c == 3 ? K.acc : c == 1 ? 0.45f : 1.0f);
                }
            }
    }
    if (!inFill) {
        int busy = a == 0 && varNow == 1, heavy = a == 0 && varNow == 2, dk = 0;
        for (k = 0; k < DAB_NDRUM; k++) {   /* (a track that is his: its own steps, above; the rhythm's not) */
            uint8_t c = grid[a][k][step];
            if (c) RTRIG(k, c == 3 ? K.acc : c == 1 ? 0.45f : 1.0f);
        }
        dk = grid[a][D_DUM][step] | grid[a][D_TEK][step] | grid[a][D_KA][step] | grid[a][D_SLAP][step];
        if (busy && !dk) RTRIG(D_KA, 0.35f + 0.1f * (float)(step & 1));   /* the ka fills every gap */
        if (busy && step % 2 == 0) RTRIG(D_RIQ, 0.5f);
        if (heavy) {                /* the tabl doubles the dums, its stick the teks, claps on the accents */
            if (grid[a][D_DUM][step] >= 2) { RTRIG(D_TABL, 1.0f); RTRIG(D_KICK, 0.8f); }
            if (grid[a][D_TEK][step] >= 2) { RTRIG(D_TIK, 1.0f); RTRIG(D_CLAP, 0.8f); }
        }
        if (a == 0) {               /* the added voices, over any rhythm */
            int b = step % div;
            if (par[P_ADDCLAP] != 0.0f && grid[a][D_TEK][step] >= 2) RTRIG(D_CLAP, 0.9f);
            if (par[P_ADDRIQ] != 0.0f && (div != 4 || !(step & 1))) RTRIG(D_RIQ, b == 0 ? 0.9f : 0.55f);
            if (par[P_ADDSAGAT] != 0.0f && (b == 0 || (div == 4 && b == 2))) RTRIG(D_SAGAT, b == 0 ? 0.9f : 0.5f);
            if (par[P_ADDKICK] != 0.0f && b == 0) RTRIG(D_KICK, 1.0f);
        }
    }
    if (a != 0) return;
    if (accOn && chordRoot >= 0 && !(inFill && fillType != 0)) acc_step(a, step);
    st.step = (uint8_t)step;
    if (step % div == 0) { st.beat = (uint8_t)(step / div); st.beats = (uint8_t)((len + div - 1) / div); st.beat_count++; }
}

/* ---------------------------------------------------------------- arpeggio --- */
/* The keys held (or kept, latched) make a set; the arpeggio plays it a note at a time (or all together: CHORD) on its
 * own grid of ticks, SPEED a beat, in time with the rhythm's beat when it runs (its own clock when not). Each tick takes
 * its pattern's step (a rest plays nothing, an accent louder); each note sounds REPEAT times before the next; the
 * order walks the set over the octaves of OVER. The notes are the keys' own, so the maqam's quarter tones go with them
 * into every octave. A note shorter than four of the ornaments' graces gets no ornament.
 * (0.25) EACH TRACK ITS OWN ARPEGGIO (one-feel-plan-1201.md B5, as COMBO 0.22 and RAGA MEOW): its settings, its set,
 * its keys down, what it sounds, its place in its pattern and order (AR[t]), each function as the one arpeggio's was
 * up to 0.24, of its own track's notes. A latched one plays on when another track is picked: the keys play that
 * track (its own arpeggio, or plain notes); up to 0.24 the one arpeggio left its track as soon as another's keys
 * played. Its track frozen (REC), a key plays on top, a plain note (plain), as COMBO 0.30: REC with it down adds it */
static const char *const ARP_PAT[DAB_ARP_NPAT] = DAB_ARP_PATTERNS;
typedef struct { uint8_t note; uint32_t off; } asnd_t;
typedef struct {
    uint8_t on, latch, mode, oct, pat, rep, rate;   /* its settings (dabke_arp, DAB_ARPX_*): on; LATCH; ORDER; OVER;
                                         * PATTERN; REPEAT 1..4; SPEED, notes a beat */
    float gate, swing;                  /* LENGTH 0..1 (its top: into the next note); SWING (below 0: the rhythm's) */
    uint8_t notes[16], ord[16];         /* the set lowest first; in the order the keys went down */
    int n, nDown;                       /* (nDown: its keys down) */
    uint32_t down[4], held[4], plain[4];   /* its keys down; its notes HOLD (REC) keeps, in its set; keys played on top
                                         * of it while its track is frozen (plain notes, not in the set), a bit a note */
    uint32_t k, next, played;           /* the next tick, when it is due, the notes played in this set */
    uint8_t sync, wasRun;               /* (a new set or another clock: the grid found again) */
    uint8_t kr;                         /* (0.26) the SPEED k is counted in: another, and the grid is found again */
    int32_t gather;                     /* a new set's first note waits this many samples for the rest of a chord */
    asnd_t snd[16];                     /* its notes sounding, each until its time */
    int nSnd;
    uint8_t kept[16], nkept;            /* (PLAY's stop: its set kept, silent, DAB_ARPX_STOP) */
} arp_t;
static arp_t AR[DAB_NTRK];
#define ARPK(a, n) BGET((a)->down, n)
static int arp_lat(int t) { const arp_t *a = &AR[t & 7]; return a->on && a->latch && a->n && !a->nDown; }
static int an_arpset(int t, uint32_t *m)   /* (0.33, ANSWER's) */
{
    const arp_t *a = &AR[t & 7];
    int i;
    if (!a->on || !a->n) return 0;
    for (i = 0; m && i < a->n; i++) BSET(m, a->notes[i]);
    return a->n;
}
static void trk_key(int manual, int note, int vel);
static int arp_rate(int t)
{
    int r = AR[t & 7].rate;
    return r < 1 ? 4 : r > 8 ? 8 : r;
}
static uint32_t arp_time(int t, uint32_t k, int r)   /* when tick k is due: on the beat's grid, the odd ones swung */
{
    uint32_t tt = (k / (uint32_t)r) * BEAT + (k % (uint32_t)r) * BEAT / (uint32_t)r;
    float sw = AR[t & 7].swing < 0.0f ? par[P_SWING] : AR[t & 7].swing;
    if ((k & 1u) && r != 3 && r != 6 && sw > 0.001f) tt += (uint32_t)(sw * 0.42f * (float)BEAT / (float)r);
    return tt;
}
static void arp_tell(int t)             /* (what the screen and PLAY read of it) */
{
    arp_t *a = &AR[t & 7];
    int k;
    t &= 7;
    st.tarp_n[t] = (uint8_t)a->n;
    st.tarp_kn[t] = a->nkept;
    for (k = 0; k < 16; k++) st.tarp_set[t][k] = a->n ? (k < a->n ? a->ord[k] : 0) : k < a->nkept ? a->kept[k] : 0;
    if (a->on && a->latch && a->n && !a->nDown) st.tarp_lat |= (uint8_t)(1u << t);
    else st.tarp_lat &= (uint8_t)~(1u << t);
    if (a->nkept) st.tarp_kept |= (uint8_t)(1u << t);
    else st.tarp_kept &= (uint8_t)~(1u << t);
    if (st.arp_trk == t) st.arp_n = (uint8_t)a->n;
}
static void arp_off_all(int t)
{
    arp_t *a = &AR[t];
    int i;
    for (i = 0; i < a->nSnd; i++) { release(R_KEY, t, a->snd[i].note); trk_key(t, a->snd[i].note, 0); }
    a->nSnd = 0;
}
static void arp_clear(int t)            /* its set gone (the sounding notes end at their time) */
{
    AR[t].n = 0; AR[t].played = 0; AR[t].sync = 1;
    arp_tell(t);
}
static void arp_flush(int t)            /* its ARP off: its notes end; the keys still held sound as they are */
{
    arp_t *a = &AR[t];
    int i;
    arp_off_all(t);
    arp_clear(t);
    for (i = 0; i < 128; i++) {         /* (the held ones too, held still) */
        int h = (int)BGET(a->held, i);
        if (h) BCLR(a->held, i);
        if (ARPK(a, i) || h) { BCLR(a->down, i); start(R_KEY, t, i, 100); }
    }
    a->nDown = 0;
    a->plain[0] = a->plain[1] = a->plain[2] = a->plain[3] = 0u;   /* (plain notes already: their keys end them) */
    a->nkept = 0;
    arp_tell(t);
}
static void held_count(void);
static void arp_forget(int t)           /* track t's arpeggio loses its notes (its sound changed): its notes end there, its
                                         * set is gone, its keys still down are plain keys with nothing sounding, its held
                                         * notes are let go. (Left as they were, ARP off or HOLD let go started or ended
                                         * them in the wrong sound: a note that never stopped) */
{
    arp_t *a = &AR[t];
    int n;
    arp_off_all(t);
    arp_clear(t);
    for (n = 0; n < 128; n++) {
        BCLR(a->down, n);
        BCLR(a->plain, n);
        if (BGET(a->held, n)) { BCLR(a->held, n); BCLR(heldK[t], n); }
    }
    a->nDown = 0;
    a->nkept = 0;
    arp_tell(t);
    held_count();                       /* (the frozen tracks and their notes again: a track whose held notes were the
                                         * arpeggio's is frozen no more) */
}
static void arp_add(int t, int note)
{
    arp_t *a = &AR[t];
    int i;
    for (i = 0; i < a->n; i++) if (a->notes[i] == note) return;
    if (a->n >= 16) return;
    a->ord[a->n] = (uint8_t)note;
    for (i = a->n; i > 0 && a->notes[i - 1] > note; i--) a->notes[i] = a->notes[i - 1];
    a->notes[i] = (uint8_t)note; a->n++;
}
static void arp_remove(int t, int note)
{
    arp_t *a = &AR[t];
    int i, k;
    for (i = 0; i < a->n; i++) if (a->notes[i] == note) { for (k = i; k < a->n - 1; k++) a->notes[k] = a->notes[k + 1]; break; }
    for (i = 0; i < a->n; i++) if (a->ord[i] == note) { for (k = i; k < a->n - 1; k++) a->ord[k] = a->ord[k + 1]; a->n--; break; }
    if (!a->n) arp_clear(t);
}
static void arp_latch_off(int t)        /* LATCH let go: only the keys held stay in the set */
{
    arp_t *a = &AR[t];
    int i;
    for (i = a->n - 1; i >= 0; i--) if (!ARPK(a, a->notes[i]) && !BGET(a->held, a->notes[i])) arp_remove(t, a->notes[i]);
}
static void arp_start_set(int t)        /* a new set: counted from here; its first note once the chord is in */
{
    int k;
    AR[t].sync = 1; AR[t].gather = (int32_t)(SR * 0.02f);
    st.arp_trk = (uint8_t)t; st.arp_count = 0;
    for (k = 0; k < 16; k++) st.arp_first[k] = 0;
}
static void arp_counted(int t, int note)   /* (a note it plays: the screen's counts) */
{
    st.arp_trk = (uint8_t)t;
    st.arp_plays++; st.arp_last = (uint8_t)note;
    if (st.arp_count < 16u) st.arp_first[st.arp_count] = (uint8_t)note;
    if (st.arp_count < 65535u) st.arp_count++;
    if (st.tarp_count[t] < 65535u) st.tarp_count[t]++;
}
static __attribute__((noinline)) void arp_sound(int t, int note, int vel, uint32_t off, int one)   /* one: its track
                                         * plays one note at a time
                                         * (LEGATO, MONO): this note ends the last, and on LEGATO the note sounding moves
                                         * to it, no new attack (0.22, as its loop and its keys play, and as RAGA MEOW's
                                         * arpeggio; up to 0.21 the arpeggio played every sound POLY) */
{
    arp_t *a = &AR[t & 7];
    t &= 7;
    if (note < 0 || note > 127) return;
    if (one && a->nSnd > 0) {
        int i, k, keep = -1, kn = -1;
        if ((int)tpar[t][S_PLAY] == 0 && !MD_PLUCKED(TT[t].model))   /* LEGATO: the newest still sounding moves */
            for (k = a->nSnd - 1; k >= 0 && keep < 0; k--)
                for (i = 0; i < NV; i++)
                    if (vo[i].used && vo[i].m == R_KEY && vo[i].tr == t && vo[i].n == a->snd[k].note && vo[i].gate) {
                        keep = k;
                        kn = a->snd[k].note;
                        break;
                    }
        for (k = 0; k < a->nSnd; k++) {  /* the others end */
            if (k == keep) continue;
            if (a->snd[k].note != kn) release(R_KEY, t, a->snd[k].note);
            trk_key(t, a->snd[k].note, 0);
        }
        a->nSnd = 0;
        if (keep >= 0) {
            for (i = 0; i < NV; i++)    /* (a DOUBLE's octave with it) */
                if (vo[i].used && vo[i].m == R_KEY && vo[i].tr == t && vo[i].n == kn && vo[i].gate)
                    move_voice(&vo[i], note, vel);
            trk_key(t, kn, 0);
            trk_key(t, note, vel);
            a->snd[0].note = (uint8_t)note; a->snd[0].off = off; a->nSnd = 1;
            arp_counted(t, note);
            return;
        }
    }
    if (a->nSnd >= 16) {                /* (full: the oldest ends) */
        int i;
        release(R_KEY, t, a->snd[0].note); trk_key(t, a->snd[0].note, 0);
        for (i = 0; i < 15; i++) a->snd[i] = a->snd[i + 1];
        a->nSnd = 15;
    }
    start(R_KEY, t, note, vel);
    trk_key(t, note, vel);              /* (its track records what is heard: the arpeggio's notes) */
    a->snd[a->nSnd].note = (uint8_t)note; a->snd[a->nSnd].off = off; a->nSnd++;
    arp_counted(t, note);
}
static DAB44E_CODE void arp_sound44(int t, int note, int vel, uint32_t off, int one);
static DAB45E_CODE void arp_sound45(int t, int note, int vel, uint32_t off, int one);
static void arp_tick(int t, uint32_t k, uint32_t tt, int r)   /* track t's tick k, due at tt */
{
    static const int8_t OLO[ARPO_N] = {0, 0, 0, 0, -1, -2, -1}, OHI[ARPO_N] = {0, 1, 2, 3, 0, 0, 1};
    arp_t *a = &AR[t];
    int pat = a->pat, mode = a->mode, o = a->oct, rep = a->rep;
    int lo, noct, L, i, vel, n = a->n;
    char c;
    uint32_t pos, tick = BEAT / (uint32_t)r, off;
    float g = lkAt[P_ARPGATE] && DAB_LK_TRK(lk[lkAt[P_ARPGATE] - 1]) == t ? par[P_ARPGATE] : a->gate;   /* (a lock of
                                         * its track's ARP LENGTH holds it there) */
    if (pat < 0 || pat >= DAB_ARP_NPAT) pat = 0;
    if (o < 0 || o >= ARPO_N) o = 0;
    if (rep < 1) rep = 1;
    c = ARP_PAT[pat][k % 8u];
    st.arp_step = (uint8_t)(k % 8u);
    st.tarp_step[t] = (uint8_t)(k % 8u);
    if (c == '.' || !n) return;
    vel = c == 'X' ? 124 : 96;
    lo = OLO[o]; noct = OHI[o] - lo + 1; L = n * noct;
    pos = a->played++ / (uint32_t)rep;
    off = g >= 0.999f ? tt + tick + tick / 8u : tt + (uint32_t)(g * (float)tick);   /* (at the top: into the next note) */
    ornOff = SR * 60.0f / (par[P_TEMPO] < 20.0f ? 20.0f : par[P_TEMPO]) / (float)r < KT[t].ornD * 4.0f;
    if (mode == ARP_CHORD) {            /* all the set together, an octave a time (whatever PLAY says: a chord) */
        int oc = lo + (int)(pos % (uint32_t)noct);
        for (i = 0; i < n; i++) arp_sound45(t, a->notes[i] + 12 * oc, vel, off, 0);   /* (0.45) */
        ornOff = 0;
        return;
    }
    switch (mode) {
    case ARP_DOWN: i = L - 1 - (int)(pos % (uint32_t)L); break;
    case ARP_UPDOWN: case ARP_DOWNUP: {
        int per = 2 * L - 2 < 1 ? 1 : 2 * L - 2, q = (int)(pos % (uint32_t)per);
        i = q < L ? q : per - q;
        if (mode == ARP_DOWNUP) i = L - 1 - i;
        break;
    }
    case ARP_ANY: i = (int)(rnd01() * (float)L); if (i > L - 1) i = L - 1; break;
    case ARP_INOUT: { int q = (int)(pos % (uint32_t)L); i = (q & 1) ? L - 1 - q / 2 : q / 2; break; }
    case ARP_THUMB: {                   /* the lowest between each of the others */
        int per = L < 2 ? 1 : 2 * (L - 1), q = (int)(pos % (uint32_t)per);
        i = (q & 1) ? 1 + q / 2 : 0;
        break;
    }
    default: i = (int)(pos % (uint32_t)L); break;   /* UP; AS PLAYED (its own list, below) */
    }
    arp_sound44(t, (mode == ARP_PLAYED ? a->ord[i % n] : a->notes[i % n]) + 12 * (lo + i / n), vel, off,
                (int)tpar[t][S_PLAY] != 2);   /* (0.44: MAQAM's note there, any other order's as 0.43's) */
    ornOff = 0;
}
static void arp_step(int t, uint32_t clock, int n)   /* track t's, each block of n: notes ending, the ticks due */
{
    arp_t *a = &AR[t];
    int r = arp_rate(t), i, guard = 16;
    for (i = 0; i < a->nSnd; i++)
        if ((int32_t)(clock - a->snd[i].off) >= 0) {
            release(R_KEY, t, a->snd[i].note); trk_key(t, a->snd[i].note, 0);
            a->snd[i] = a->snd[--a->nSnd]; i--;
        }
    if (!a->n) return;
    if (a->gather > 0) { a->gather -= n; return; }   /* (20 ms: the keys of a chord are seldom down at once) */
    if (a->sync || a->wasRun != running || a->kr != r) {   /* the grid found again: the tick now plays at once, then the
                                         * beat's grid. (0.26) Its SPEED changed: the next note on the new SPEED's next
                                         * point after the clock (COMBO's arp_point). Up to 0.25 k stayed the old SPEED's
                                         * count, read at the new one: slower, silent about as long as it had played;
                                         * faster, every tick due at once (the owner, 12-01: "changing ARP SPEED stops the
                                         * arp") */
        uint32_t kf = (clock / BEAT) * (uint32_t)r + (clock % BEAT) * (uint32_t)r / BEAT;
        int first = a->sync;
        a->sync = 0; a->wasRun = running; a->kr = (uint8_t)r;
        a->k = kf + 1u; a->next = arp_time(t, a->k, r);
        if (first) arp_tick(t, kf, clock, r);
    }
    while ((int32_t)(clock - a->next) >= 0 && guard-- > 0) {
        arp_tick(t, a->k, a->next, r);
        a->k++; a->next = arp_time(t, a->k, r);
    }
    arp_tell(t);
}
static void arp_set(int t, int what, float v)   /* (dabke_arp) one of track t's arpeggio's settings */
{
    arp_t *a = &AR[t & 7];
    int i, iv = (int)v;
    t &= 7;
    switch (what) {
    case DAB_ARPX_ON:                   /* off: its notes end, its keys still down sound on as plain keys */
        if (a->on && v == 0.0f) { a->on = 0; arp_flush(t); }
        a->on = v != 0.0f;
        break;
    case DAB_ARPX_LATCH:
        if (a->latch && v == 0.0f) { a->latch = 0; arp_latch_off(t); }
        a->latch = v != 0.0f;
        break;
    case DAB_ARPX_MODE: a->mode = (uint8_t)(iv < 0 ? 0 : iv >= ARP_NORDER44 ? ARP_NORDER44 - 1 : iv); break;   /* (0.44:
                                         * MAQAM too) */
    case DAB_ARPX_RATE: a->rate = (uint8_t)(iv < 1 ? 1 : iv > 8 ? 8 : iv); break;
    case DAB_ARPX_OCT: a->oct = (uint8_t)(iv < 0 ? 0 : iv >= ARPO_N ? ARPO_N - 1 : iv); break;
    case DAB_ARPX_GATE: a->gate = clampf(v, 0.0f, 1.0f); break;
    case DAB_ARPX_PAT: a->pat = (uint8_t)(iv < 0 ? 0 : iv % DAB_ARP_NPAT); break;
    case DAB_ARPX_REP: a->rep = (uint8_t)(iv < 1 ? 1 : iv > 4 ? 4 : iv); break;
    case DAB_ARPX_SWING: a->swing = clampf(v, -1.0f, 1.0f); break;
    case DAB_ARPX_KEEP:                 /* (a jam loaded: a note of its latched set, kept for PLAY to bring back) */
        if (iv >= 0 && iv < 128 && a->nkept < 16) a->kept[a->nkept++] = (uint8_t)iv;
        break;
    case DAB_ARPX_STOP:
        if (v != 0.0f) {                /* PLAY's stop: its set kept, silent */
            a->nkept = (uint8_t)(a->n > 16 ? 16 : a->n);
            for (i = 0; i < a->nkept; i++) a->kept[i] = a->ord[i];
            arp_off_all(t);
            for (i = 0; i < 128; i++) BCLR(a->down, i);
            a->nDown = 0;
            arp_clear(t);
        } else {                        /* PLAY's return: it plays again (its arpeggio still on, its track's sound a note
                                         * sound's) */
            if (a->on && a->nkept && !SF_DRUM(tfam[t]) && t != PART_DRONE) {
                if (!a->n) arp_start_set(t);
                for (i = 0; i < a->nkept; i++) arp_add(t, a->kept[i]);
            }
            a->nkept = 0;
        }
        break;
    }
    arp_tell(t);
}

/* -------------------------------------------------------------------- keys --- */
static void lower_hold(int note, uint8_t bit, int on)   /* a left key held, by a finger (bit 1) or by the loop (2) */
{
    uint8_t was = lowerHeld[note];
    lowerHeld[note] = (uint8_t)(on ? was | bit : was & ~bit);
    if (!was && lowerHeld[note]) nLower++;
    else if (was && !lowerHeld[note]) nLower--;
}
static void left_after_off(void)        /* a left key let go, the left hand playing bass and backing */
{
    int i;
    if (!running && !nLower) { stop_acc(); holding = 0; }
    if (!nLower) st.left_root = -1;
    else { int r = -1; for (i = 0; i < 128; i++) if (lowerHeld[i]) { r = i % 12; break; } if (r >= 0 && r != chordRoot) find_root(); }
}
static void trk_first_key(void);
static void trk_key(int manual, int note, int vel);
static int lead_poly(void) { return (int)tpar[leadTr][S_PLAY] == 2; }   /* (the lead's track's own sound's PLAY) */
static int other_keys(int t)            /* track t plays another note sound than a lead's from its keys, as its PLAY says
                                         * (0.23): the left hand's, the bass line's, a drone sound's off the drone's track
                                         * (there a key moves the drone) */
{
    return t >= 0 && t < DAB_NTRK && t != PART_DRONE && tfam[t] != SF_LEAD && !SF_DRUM(tfam[t]);
}
static void one_on(one_t *o, int t, int note, int vel)   /* a key of track t: one note or many, as its PLAY says (o: the
                                                          * keys it holds) */
{
    int i, legato = (int)tpar[t][S_PLAY] == 0 && !MD_PLUCKED(TT[t].model), sounding = 0;
    if ((int)tpar[t][S_PLAY] == 2) { start(R_KEY, t, note, vel); return; }
    for (i = 0; i < o->n; i++) if (o->st[i] == note) { for (; i < o->n - 1; i++) o->st[i] = o->st[i + 1]; o->n--; break; }
    if (o->n >= 16) { for (i = 0; i < 15; i++) o->st[i] = o->st[i + 1]; o->n = 15; }
    o->st[o->n++] = (uint8_t)note;
    for (i = 0; i < NV; i++) if (KEYV(i, t)) sounding = 1;
    if (legato && sounding && o->mono >= 0) retarget(t, note, vel);
    else {
        for (i = 0; i < NV; i++) if (KEYV(i, t)) vo[i].gate = 0;
        start(R_KEY, t, note, vel);
    }
    o->mono = note;
}
static void one_off(one_t *o, int t, int note)
{
    int i, was = -1;
    if ((int)tpar[t][S_PLAY] == 2) { release(R_KEY, t, note); return; }
    for (i = 0; i < o->n; i++) if (o->st[i] == note) { was = i; break; }
    if (was < 0) { release(R_KEY, t, note); return; }
    for (i = was; i < o->n - 1; i++) o->st[i] = o->st[i + 1];
    o->n--;
    if (note != o->mono) return;
    if (o->n > 0) {                 /* back to the key still held */
        int top = o->st[o->n - 1];
        if ((int)tpar[t][S_PLAY] == 0 && !MD_PLUCKED(TT[t].model)) retarget(t, top, 100);
        else { for (i = 0; i < NV; i++) if (KEYV(i, t)) vo[i].gate = 0; start(R_KEY, t, top, 100); }
        o->mono = top;
    } else {
        for (i = 0; i < NV; i++) if (KEYV(i, t)) vo[i].gate = 0;
        o->mono = -1;
    }
}
static void lead_on(int note, int vel) { one_on(&leadO, leadTr, note, vel); }   /* a lead sound's key, on its track
                                                                                 * (leadTr) */
static void lead_off(int note) { one_off(&leadO, leadTr, note); }
static void other_on(int t, int note, int vel) { one_on(&othO[t & 7], t, note, vel); }   /* another note sound's key
                                                                                         * (other_keys) */
static void other_off(int t, int note) { one_off(&othO[t & 7], t, note); }
static void lead_track(int t)           /* the lead's keys move to another track: its one-note playing starts afresh */
{
    if (t == leadTr) return;
    leadTr = (uint8_t)t; one_reset(&leadO);
}
#define KTRK(m) ((m) < DAB_NTRK ? (m) : PART_LEFT)   /* a manual's track (8, the left keys as set: the left hand's) */
static int arp_keys(int m)              /* a manual whose keys go into its track's arpeggio, its ARP on: a track's keys with
                                         * any note sound (0.23, as RAGA MEOW's arpeggio plays any instrument; up to 0.22 a
                                         * lead sound's only), not the drone's track's (a key moves the drone) */
{
    return m >= 0 && m < DAB_NTRK && m != PART_DRONE && !SF_DRUM(tfam[m]) && AR[m].on;
}
static void one_forget(int t, int note) /* a key's note now held (HOLD, REC): out of its track's one-note keys, so a key
                                         * played on top neither moves it nor goes back to it (0.25) */
{
    one_t *o = tfam[t & 7] == SF_LEAD && (t & 7) == leadTr ? &leadO : other_keys(t) ? &othO[t & 7] : 0;
    int i;
    if (!o) return;
    for (i = 0; i < o->n; i++) if (o->st[i] == note) { for (; i < o->n - 1; i++) o->st[i] = o->st[i + 1]; o->n--; break; }
    if (o->mono == note) o->mono = -1;
}
static void hold_off(int m, int n);
static void held_count(void);
static void hold_move(int m, int from, int to, int slide);
#define FZTRK(m) ((m) < DAB_NTRK ? (m) : PART_LEAD)   /* the track a manual's notes freeze with (the left keys as set:
                                         * track 1's, whose split they are) */
static uint8_t kOrd[DAB_NTRK][8], nOrd[DAB_NTRK];   /* each track's keys down, in the order pressed (the newest last):
                                         * where a frozen one-note track goes back to when its newest key is let go */
static void ord_put(int m, int note)
{
    int i;
    if (m < 0 || m >= DAB_NTRK) return;
    for (i = 0; i < nOrd[m]; i++)
        if (kOrd[m][i] == note) { for (; i < nOrd[m] - 1; i++) kOrd[m][i] = kOrd[m][i + 1]; nOrd[m]--; break; }
    if (nOrd[m] >= 8) { for (i = 0; i < 7; i++) kOrd[m][i] = kOrd[m][i + 1]; nOrd[m] = 7; }
    kOrd[m][nOrd[m]++] = (uint8_t)note;
}
static int ord_drop(int m, int note)    /* (1: it was the newest) */
{
    int i;
    if (m < 0 || m >= DAB_NTRK) return 0;
    for (i = 0; i < nOrd[m]; i++)
        if (kOrd[m][i] == note) {
            int top = i == nOrd[m] - 1;
            for (; i < nOrd[m] - 1; i++) kOrd[m][i] = kOrd[m][i + 1];
            nOrd[m]--;
            return top;
        }
    return 0;
}
static void key_on(int manual, int note, int vel, int norec)   /* (norec: heard, not recorded: a note given to a step) */
{
    int t, plain;
    if (note < 0 || note > 127 || manual < 0 || manual >= NMAN) return;
    t = KTRK(manual);
    if (!norec) ord_put(manual, note);
    if (BGET(heldK[manual], note) && !norec && !BGET(keyDn[manual], note)) {   /* HOLD: a held note's key pressed again
                                         * lets it go, now, as letting go of its key would; that press plays nothing
                                         * (and is not recorded), its letting go does nothing */
        hold_off(manual, note);
        BSET(eatK[manual], note);
        st.hold_letgo++;                /* (not the panel's doing: it says what is left) */
        return;
    }
    BCLR(eatK[manual], note);
    /* (0.25) On a frozen track any other key plays ON TOP of what REC holds, as played, ending with its key (the owner,
     * one-feel-plan-1201.md B4, as COMBO 0.26 and 0.30); REC with it down adds it to the hold (freeze). Up to 0.24 a key
     * there moved a one-note sound's held note (LEGATO: sliding) or was held too. Its track's arpeggio on: a plain note
     * on top, not into the arpeggio's set */
    plain = manual < DAB_NTRK && !norec && (frz >> t & 1u) && arp_keys(manual);
    st.notes++;
    if (!norec) trk_first_key();        /* (waiting to record: the first key starts) */
    if ((!arp_keys(manual) || plain) && !norec)
        trk_key(t, note, vel);          /* (recording: what is played goes into its track; the arpeggio's keys: its notes) */
    BSET(keyDn[manual], note);
    if (AN.on && manual == AN.core && !norec && !SF_DRUM(tfam[t]))   /* (0.28) a key of the picked track's: ANSWER's */
        an_key(note, vel);
    if (BGET(heldK[manual], note)) {    /* (a note tried for a step on a held note: the key has it now, it ends when let
                                         * go) */
        BCLR(heldK[manual], note);
        if (manual < DAB_NTRK) BCLR(AR[manual].held, note);
        if (st.held_n) st.held_n--;
        st.hold = st.held_n != 0;
        if (manual == DAB_NTRK) lower_hold(note, 4, 0);
    }
    if (manual == DAB_NTRK) {           /* the left keys as set: the bass and backing's chord, or the left hand's notes */
        lower_hold(note, 1, 1);
        if (syncOn && !running) set_run(1);
        if (accOn) { find_root(); return; }
        if (other_keys(PART_LEFT)) other_on(PART_LEFT, note, vel);   /* (as its track's PLAY says, 0.23) */
        else start(R_KEY, PART_LEFT, note, vel);
        return;
    }
    if (SF_DRUM(tfam[t])) return;       /* (a drum sound: its keys hit its drums, dabke_track_hit) */
    if (t == PART_DRONE) { droneNote = (int16_t)note; return; }   /* the drone's track: its line's note (it sounds while
                                                                    * a key is down) */
    if (arp_keys(manual) && !plain) {   /* into its track's arpeggio's set (latched, with no key held: a new set, the held
                                         * notes in it still), whatever note sound is on the track (0.23) */
        arp_t *a = &AR[t];
        if (a->latch && !a->nDown) {
            int k;
            arp_clear(t);
            for (k = 0; k < 128; k++) if (BGET(a->held, k)) arp_add(t, k);
        }
        if (!ARPK(a, note)) { BSET(a->down, note); a->nDown++; }
        if (!a->n) arp_start_set(t);
        arp_add(t, note);
        arp_tell(t);
        return;
    }
    if (plain) BSET(AR[t].plain, note);
    if (tfam[t] != SF_LEAD) { other_on(t, note, vel); return; }   /* (another note sound: as its PLAY says, 0.23; up to
                                                                    * 0.22 every key a note of its own, POLY) */
    lead_track(t);
    lead_on(note, vel);
}
static void orn_settle(int t, int note)  /* a held note: its ornament was at its start; no trill or shake for ever */
{
    int i;
    for (i = 0; i < NV; i++) {
        voice_t *v = &vo[i];
        if (!v->used || v->tr != t || v->n != note || !v->gate || v->m == R_ANS) continue;
        if (v->orn == ORN_TRILL) { v->orn = ORN_OFF; v->ot = 0.0f; v->otime = 0x7FFFFFFF; }
        if (v->shake >= 0.0f) { v->shake = -1.0f; v->ot = 0.0f; }
    }
}
static void key_off(int manual, int note)
{
    int t;
    if (note < 0 || note > 127 || manual < 0 || manual >= NMAN) return;
    t = KTRK(manual);
    (void)ord_drop(manual, note);
    if (BGET(eatK[manual], note)) {     /* (its press let a held note go: nothing more) */
        BCLR(eatK[manual], note);
        return;
    }
    BCLR(keyDn[manual], note);
    if (AN.nk && manual == AN.core)     /* (0.28) ANSWER: no longer held (REC's hold: still, an_held) */
        an_key(note, 0);
    if (BGET(heldK[manual], note)) {    /* HOLD keeps it: it sounds on (recorded until the hold lets it go) */
        if (manual < DAB_NTRK && ARPK(&AR[t], note) && arp_keys(manual)) { BCLR(AR[t].down, note); AR[t].nDown--; }   /* (in
                                         * the arpeggio's set still) */
        if (manual == DAB_NTRK) { lower_hold(note, 4, 1); lower_hold(note, 1, 0); }
        else one_forget(t, note);       /* (0.25: held now, out of the one-note keys: a key on top never moves it) */
        orn_settle(t, note);
        return;
    }
    if (manual < DAB_NTRK && BGET(AR[t].plain, note))   /* (0.25) a plain note on top of a frozen track's arpeggio: it
                                         * ends as any key's */
        BCLR(AR[t].plain, note);
    else if (manual < DAB_NTRK && arp_keys(manual) && ARPK(&AR[t], note)) {   /* an arpeggio's key: out of the set (latched:
                                         * it stays) */
        arp_t *a = &AR[t];
        BCLR(a->down, note); a->nDown--;
        if (!a->latch) arp_remove(t, note);
        arp_tell(t);
        return;
    }
    trk_key(t, note, 0);
    if (manual == DAB_NTRK) {
        lower_hold(note, 1, 0);
        if (accOn) { left_after_off(); return; }
        if (other_keys(PART_LEFT)) other_off(PART_LEFT, note);
        else release(R_KEY, PART_LEFT, note);
        return;
    }
    if (SF_DRUM(tfam[t]) || t == PART_DRONE) return;   /* (the drone holds its note) */
    if (tfam[t] != SF_LEAD) { other_off(t, note); return; }
    if (t != leadTr) { release(R_KEY, t, note); return; }
    lead_off(note);
}

/* --------------------------------------------------------------- the tracks --- */
/* The eight tracks are the mixer's parts. Each keeps a loop (what a note sound plays): what was played on it, on the
 * rhythm's steps (the arpeggio's when finer), a whole number of bars, or written step by step, played in time while
 * the rhythm runs; each recording in which something was played is a take. The drone's loop moves the drone's note.
 * And each keeps steps (what a drum sound plays), its own once changed. One track records at a time. A track with
 * something of its player's is his: the rhythm leaves it alone. All of it on the audio side, on whole ticks (DAB_TPB
 * a beat); the clocks compared by difference, so their wrapping does no harm. */
typedef struct {
    uint32_t ev[DAB_LOOP_N];            /* its notes, DAB_EV (a note still being recorded: length 0) */
    uint16_t n, len;                    /* its notes; its length in ticks (0: none) */
    uint16_t flen;                      /* its length as it was played (0: written step by step) */
    uint8_t bars, takes, take[DAB_TAKES];
    uint32_t base, next;                /* this pass's start (a clock); when its next tick is due */
    uint16_t tk;                        /* that tick */
    uint8_t wait;                       /* (a take just ended: it plays from the next bar) */
    uint8_t snd[DAB_LOOP_N / 8];        /* its notes sounding, a bit each */
} ktrack_t;
static ktrack_t kt[DAB_NTRK];
static int loop_has(int t) { return kt[t].len != 0; }
#define LOOP_POOL (DAB_LOOP_N * 4)      /* the loops' notes, all tracks together, at most (as the settings keep them) */
static int loop_total(void) { int t, c = 0; for (t = 0; t < DAB_NTRK; t++) c += kt[t].n; return c; }
static int8_t recTrk = -1;              /* the track recording, -1 none */
static uint8_t recWait, recOver, recBars, recQ = 6, recMax = DAB_LOOP_BARS;   /* waiting for its first key; over its
                                         * loop; bars so far (a first take); ticks of a step; its bars at most */
static uint16_t recFrom, recBarT;       /* where this take's notes begin; a bar, in ticks */
static uint32_t recAnchor, barAt;       /* the take's first bar's start; the leading rhythm's bar's */
static int16_t recOpen[128];            /* the note each key is recording (+1; 0 none) */
/* A drum sound's last takes can be taken back, the newest first: its steps as they were before each. A take: a
 * recording in which a hit was recorded, and what he wrote by hand after a recording (what he wrote before any take is
 * no take: taken back, the track is empty). DAB_SNAPS are kept, of all the tracks together; the oldest goes first. */
#define DAB_SNAPS 4
typedef struct {
    int8_t t;                           /* its track */
    uint8_t n, his, hand;               /* its steps then, his then; this take is written by hand */
    uint8_t p[DAB_TLANE][DAB_TPAT];
} snap_t;
static snap_t snaps[DAB_SNAPS];         /* oldest first */
static uint8_t nSnap, drumTake;         /* how many; 1 + the track whose last recording kept a take */
static int8_t snapArm = -1;             /* the track whose next recorded hit begins a take */
static uint16_t takeHand[DAB_NTRK];     /* a loop's takes written by hand, a bit a take (the others: recordings). What he
                                         * writes by hand after a recording is a take of its own */
static int snap_top(int t)              /* track t's newest kept take (-1: none) */
{
    int i;
    for (i = (int)nSnap - 1; i >= 0; i--) if (snaps[i].t == t) return i;
    return -1;
}

static int step_ticks(void) { return DAB_TPB / (gdiv[0] ? gdiv[0] : 4); }   /* a step of the leading rhythm, ticks */
static int bars_of(int ticks)           /* a loop's length in the leading rhythm's bars, for the screen (1 .. 8) */
{
    int bt = glen[0] * step_ticks(), b;
    if (bt < 1) bt = 1;
    b = (ticks + bt - 1) / bt;
    return b < 1 ? 1 : b > DAB_LOOP_BARS ? DAB_LOOP_BARS : b;
}
static void takes_tell(void)            /* each track's takes that can be taken back; the tracks whose last one he wrote
                                         * by hand */
{
    int t, i;
    uint8_t h = 0;
    for (t = 0; t < DAB_NTRK; t++) {
        int c = 0, top = -1;
        for (i = 0; i < nSnap; i++) if (snaps[i].t == t) { c++; top = i; }
        st.dtakes[t] = (uint8_t)c;
        if (SF_DRUM(tfam[t]) ? top >= 0 && snaps[top].hand : kt[t].takes && (takeHand[t] >> (kt[t].takes - 1) & 1u))
            h |= (uint8_t)(1u << t);
    }
    st.hand = h; st.drum_take = drumTake;
}
static void trk_tell(int notes)
{
    int t;
    takes_tell();
    st.rec_track = recTrk; st.rec_waiting = recWait; st.overdub = recOver;
    for (t = 0; t < DAB_NTRK; t++) {
        st.trk_len[t] = kt[t].len; st.trk_n[t] = kt[t].n; st.trk_takes[t] = kt[t].takes; st.trk_ev[t] = kt[t].ev;
        st.trk_played[t] = kt[t].flen;
        st.trk_bars[t] = recTrk == t && !recOver ? recBars : kt[t].bars;
        if (notes) { int k; for (k = 0; k < DAB_TAKES; k++) st.trk_take[t][k] = kt[t].take[k]; }
    }
    if (notes) st.loop_ver++;
}
static void loop_start(int t, int note)   /* a loop's note on: as its track's PLAY says (a lead sound's, 0.22; another
                                           * note sound's played from keys, 0.23), POLY as played */
{
    if ((tfam[t] == SF_LEAD || other_keys(t)) && (int)tpar[t][S_PLAY] != 2) loop_one(t, note);
    else start(R_LOOP, t, note, 100);
}
static void trk_note(int t, int note, int on)   /* track t's note sounds (or stops) in that track's own way (a drum
                                                 * sound on it: silent, the loop kept) */
{
    if (t == PART_DRONE) { if (on && !SF_DRUM(tfam[t])) droneNote = (int16_t)note; }   /* (the drone holds its last note) */
    else if (t == PART_LEFT && accOn && !SF_DRUM(tfam[t])) {   /* (the left hand's loop: its own notes, as its PLAY says,
                                                                * and the chord the bass line follows, as he played it) */
        if (on) { loop_start(t, note); lower_hold(note, 2, 1); find_root(); }
        else {
            release(R_LOOP, t, note);
            if (lowerHeld[note] & 2) { lower_hold(note, 2, 0); left_after_off(); }
        }
    } else if (on)
        loop_start(t, note);
    else {
        release(R_LOOP, t, note);
        if (t == PART_LEFT && (lowerHeld[note] & 2)) { lower_hold(note, 2, 0); if (accOn) left_after_off(); }
    }
}
static void trk_off(int t)              /* track t's notes all stop */
{
    int i;
    for (i = 0; i < kt[t].n; i++)
        if (kt[t].snd[i >> 3] >> (i & 7) & 1u) { kt[t].snd[i >> 3] &= (uint8_t)~(1u << (i & 7)); trk_note(t, (int)DAB_EV_NOTE(kt[t].ev[i]), 0); }
    if (t == PART_DRONE) droneNote = -1;
}
static void auto_hush(int t)            /* track t has a loop now: it is his, the automatic part on it stops */
{
    if (t == PART_LEFT) chord_off();
    else if (t == PART_BASS && bassNote >= 0) { release(R_BASS, PART_BASS, bassNote); bassNote = -1; }
}
static void trk_empty(int t)            /* track t's loop gone */
{
    trk_off(t);
    kt[t].n = 0; kt[t].len = 0; kt[t].bars = 0; kt[t].takes = 0; kt[t].flen = 0;
    if (!(dedit >> t & 1u)) { loopOff &= (uint8_t)~(1u << t); st.loop_off = loopOff; }
}
static uint32_t trk_time(int t, uint32_t k) { return kt[t].base + k * BEAT / DAB_TPB; }
static void trk_join(int t, uint32_t base)   /* its first tick at base (a bar's start): on from where that puts it now */
{
    ktrack_t *k = &kt[t];
    k->base = base; k->tk = 0; k->wait = 0;
    while (k->tk < k->len && (int32_t)(beatFix - trk_time(t, k->tk)) > 0) k->tk++;
    if (k->tk >= k->len) { k->tk = 0; k->base += (uint32_t)k->len * BEAT / DAB_TPB; }
    k->next = trk_time(t, k->tk);
}
static void trk_align(int t)            /* a loop written step by step (or given another length) while the rhythm runs:
                                         * its first step where the rhythm's clock puts it, as the drum tracks' steps
                                         * are, so a step 5 written on one track sounds with a step 5 on another */
{
    ktrack_t *k = &kt[t];
    int q = DAB_TPB / (gdiv[0] ? gdiv[0] : 4), n = k->len / q, d = gdiv[0] ? gdiv[0] : 4;
    int32_t cur = cnt[0] > 0 ? cnt[0] - 1 : 0, s0;
    if (!running || !k->len) return;
    if (n < 1 || k->len % q) { trk_join(t, barAt); return; }
    s0 = cur - cur % n;
    trk_join(t, (uint32_t)(s0 / d) * BEAT + (uint32_t)(s0 % d) * BEAT / (uint32_t)d);
}
static void trk_grid(void)              /* a first take's steps: the rhythm's, or the arpeggio's (finer, a multiple) */
{
    int d0 = gdiv[0] ? gdiv[0] : 4, d = d0, r = recTrk >= 0 ? arp_rate(recTrk) : 4, m;
    if (recTrk >= 0 && arp_keys(recTrk) && r > d0 && r % d0 == 0) d = r;   /* (its own track's arpeggio, 0.25) */
    recQ = (uint8_t)(DAB_TPB / d);
    recBarT = (uint16_t)(glen[0] * (DAB_TPB / d0));
    if (recBarT < 1) recBarT = 1;
    m = 2047 / recBarT;
    recMax = (uint8_t)(m < 1 ? 1 : m > DAB_LOOP_BARS ? DAB_LOOP_BARS : m);
}
static DAB42_CODE void trk_stop42(void);
static __attribute__((noinline)) void trk_stop(void)   /* the recording stops at once (0.42: trk_stop42, its
                                         * 0.41 body with 0.42's first take; this one keeps 0.41's address) */
{
    trk_stop42();
}
static void trk_rec(int t)              /* REC, a REC ARM: track t records; again (or -1): it stops at once */
{
    if (recTrk >= 0 && (t < 0 || t == recTrk)) { trk_stop(); return; }
    if (t < 0 || t >= DAB_NPART) return;
    trk_stop();
    loopOff &= (uint8_t)~(1u << t); dJoin &= (uint8_t)~(1u << t); st.loop_off = loopOff;   /* (a recording plays) */
    recTrk = (int8_t)t; recWait = !running;
    if (SF_DRUM(tfam[t])) { snapArm = (int8_t)t; if (drumTake == t + 1) drumTake = 0; }   /* (its first recorded hit begins
                                                                                         * a take) */
    else {
        ktrack_t *k = &kt[t];
        int i;
        for (i = 0; i < 128; i++) recOpen[i] = 0;
        recOver = k->len > 0; recFrom = k->n;
        if (!recOver) { trk_grid(); recAnchor = barAt; recBars = running ? 1 : 0; k->n = 0; k->takes = 0; }
        else if (running && k->wait) trk_join(t, barAt);
    }
    trk_tell(0);
}
static void trk_first_key(void)         /* waiting to record, the first key: the rhythm starts with it */
{
    if (!recWait || recTrk < 0) return;
    recWait = 0;
    if (!running) set_run(1);
    if (!SF_DRUM(tfam[recTrk])) {
        if (!recOver) { recAnchor = 0; recBars = 0; }
        else trk_join(recTrk, 0);
    }
    trk_tell(0);
}
static DAB42_CODE void trk_key42(int t, int note, int vel);
static __attribute__((noinline)) void trk_key(int t, int note, int vel)   /* a key of track t while it records
                                         * (0.42: trk_key42, its 0.41 body with 0.42's first take and layers;
                                         * this one keeps 0.41's address) */
{
    trk_key42(t, note, vel);
}
static void dsteps_tell(void);
static void trk_undo(int t)             /* the last take gone (recording now: that one first); the last: empty. A drum
                                         * sound: its steps as they were before its last take; none kept: its own steps
                                         * go (the rhythm's again) */
{
    ktrack_t *k;
    if (t < 0 || t >= DAB_NTRK) return;
    if (SF_DRUM(tfam[t])) {
        int i = snap_top(t);
        if (recTrk == t) { recTrk = -1; recWait = 0; }
        snapArm = -1;
        if (i >= 0 && snaps[i].his) {
            int j, s;
            for (j = 0; j < DAB_TLANE; j++) for (s = 0; s < DAB_TPAT; s++) tpat[t][j][s] = snaps[i].p[j][s];
            dn[t] = snaps[i].n; dedit |= (uint8_t)(1u << t);
        } else dedit &= (uint8_t)~(1u << t);
        if (i >= 0) {                   /* (that take is no more) */
            for (; i < (int)nSnap - 1; i++) snaps[i] = snaps[i + 1];
            nSnap--;
        }
        if (drumTake == t + 1) drumTake = 0;
        dsteps_tell();
        trk_tell(0);
        return;
    }
    k = &kt[t];
    trk_off(t);
    if (recTrk == t) {
        int was_over = recOver, i;
        for (i = 0; i < 128; i++) recOpen[i] = 0;
        k->n = recFrom; recTrk = -1; recWait = 0; recOver = 0;
        if (!was_over) { k->n = 0; k->len = 0; k->bars = 0; k->takes = 0; }
    } else if (k->takes) k->n = k->take[--k->takes];
    if (!k->takes) { k->n = 0; k->len = 0; k->bars = 0; k->flen = 0; }
    trk_tell(1);
}
static void loop_off(int t, int off)    /* SEQ: track t's loop (a drum sound: its own steps) stopped, kept; or playing
                                         * again, from the next bar */
{
    uint8_t b;
    if (t < 0 || t >= DAB_NTRK) return;
    b = (uint8_t)(1u << t);
    if (off) {
        loopOff |= b; dJoin &= (uint8_t)~b;
        trk_off(t);
    } else if (loopOff & b) {
        loopOff &= (uint8_t)~b;
        if (kt[t].len) { if (running) kt[t].wait = 1; }
        else if (running) dJoin |= b;
    }
    st.loop_off = loopOff;
}
static void track_clear(int t)          /* SEQ held: track t's loop gone, all its takes (a drum sound: its own steps, the
                                         * rhythm's again); a recording on it ends with nothing kept */
{
    int i;
    uint8_t b;
    if (t < 0 || t >= DAB_NTRK) return;
    b = (uint8_t)(1u << t);
    if (recTrk == t) {
        for (i = 0; i < 128; i++) recOpen[i] = 0;
        recTrk = -1; recWait = 0; recOver = 0;
    }
    if (snapArm == t) snapArm = -1;
    trk_empty(t);
    takeHand[t] = 0;
    dedit &= (uint8_t)~b;
    for (i = 0; i < (int)nSnap;) {
        if (snaps[i].t == t) { int j; for (j = i; j < (int)nSnap - 1; j++) snaps[j] = snaps[j + 1]; nSnap--; }
        else i++;
    }
    if (drumTake == t + 1) drumTake = 0;
    loopOff &= (uint8_t)~b; dJoin &= (uint8_t)~b; st.loop_off = loopOff;
    dsteps_tell();
    trk_tell(1);
}
static void trk_runs(int go)            /* the rhythm started (the loops from their start) or stopped */
{
    int t;
    for (t = 0; t < DAB_NTRK; t++) {
        trk_off(t);
        if (go) { kt[t].base = 0; kt[t].tk = 0; kt[t].next = 0; kt[t].wait = 0; }
        st.tstep[t] = 0;
    }
    if (!go) lk_stop();                 /* (every knob a lock held: its normal value) */
    if (!go && recTrk >= 0 && !recWait) trk_stop();   /* (a recording ends with the rhythm) */
    trk_tell(0);
}
static void trk_bar(uint32_t t0)        /* the leading rhythm's bar begins, at t0 */
{
    int t;
    barAt = t0;
    dJoin = 0;                          /* (a track's own steps SEQ played again: from this bar) */
    for (t = 0; t < DAB_NTRK; t++) if (kt[t].wait && kt[t].len) trk_join(t, t0);
    if (recTrk < 0 || SF_DRUM(tfam[recTrk]) || recOver || recWait) return;
    if (t0 == recAnchor) { recBars = 1; trk_tell(0); return; }   /* (the take's first bar) */
    if (recBars >= recMax) {            /* as long as a loop may be: it ends here and plays from here */
        trk_stop();
        for (t = 0; t < DAB_NTRK; t++) if (kt[t].wait && kt[t].len) trk_join(t, t0);
        return;
    }
    recBars++;
    trk_tell(0);
}
static int loop_trig(const ktrack_t *k, int tick, int q)   /* a note of the loop begins in the step that starts at tick */
{
    int i;
    for (i = 0; i < k->n; i++) {
        int p = (int)DAB_EV_POS(k->ev[i]);
        if (p >= tick && p < tick + q && DAB_EV_LEN(k->ev[i])) return 1;
    }
    return 0;
}
static void trk_run(void)               /* each block while the rhythm runs: the loops' ticks now due */
{
    int t, i, q = step_ticks();
    for (t = 0; t < DAB_NTRK; t++) {
        ktrack_t *k = &kt[t];
        int guard = 64;
        if (!k->len || k->wait || (recTrk == t && !recOver) || (loopOff >> t & 1u)) continue;
        while ((int32_t)(beatFix - k->next) >= 0 && guard-- > 0) {
            uint32_t tick = k->tk;
            if (!SF_DRUM(tfam[t]) && tick % (uint32_t)q == 0u) {   /* a step of its own begins: where it is, its locks
                                                                    * (before the step's notes) */
                int s = (int)(tick / (uint32_t)q);
                if (s > 127) s = 127;
                st.tstep[t] = (uint8_t)s;
                if (lkN[t] | lkHeld[t]) lk_step(t, s, loop_trig(k, (int)tick, q));
            }
            for (i = 0; i < k->n; i++) {       /* the notes ending here, then the ones starting */
                uint32_t e = k->ev[i], ln = DAB_EV_LEN(e);
                if ((k->snd[i >> 3] >> (i & 7) & 1u) && ln && (DAB_EV_POS(e) + ln) % k->len == tick) {
                    k->snd[i >> 3] &= (uint8_t)~(1u << (i & 7)); trk_note(t, (int)DAB_EV_NOTE(e), 0);
                }
            }
            for (i = 0; i < k->n; i++) {
                uint32_t e = k->ev[i];
                if (DAB_EV_POS(e) == tick && DAB_EV_LEN(e) && !(recTrk == t && recOpen[DAB_EV_NOTE(e)] == i + 1)) {
                    if (k->snd[i >> 3] >> (i & 7) & 1u) trk_note(t, (int)DAB_EV_NOTE(e), 0);
                    k->snd[i >> 3] |= (uint8_t)(1u << (i & 7));
                    trk_note(t, (int)DAB_EV_NOTE(e), 1);
                    st.loop_plays++; st.loop_last = (uint32_t)t << 24 | tick << 8 | DAB_EV_NOTE(e);
                }
            }
            if (++k->tk >= k->len) { k->tk = 0; k->base += (uint32_t)k->len * BEAT / DAB_TPB; }
            k->next = trk_time(t, k->tk);
        }
    }
}

/* the tracks on the rhythm's own clock (a drum sound's steps; a note sound with no loop, for its locks): the step each
 * is on, counted from the rhythm's start, and whether something of the track begins there */
static int grid_trig(int t, int s2, int r)   /* (s2: the track's step; r: the rhythm's) */
{
    int j;
    if (SF_DRUM(tfam[t])) {
        if (dedit >> t & 1u) {
            for (j = 0; j < DAB_TLANE; j++) if (TP_GET(t, j, s2)) return 1;
            return 0;
        }
        if (t >= PART_KICK) for (j = 0; j < GN[t - PART_KICK]; j++) if (grid[0][GDR[t - PART_KICK][j]][r]) return 1;
        return 0;
    }
    if (!accOn || chordRoot < 0) return 0;   /* (the automatic bass line and backing: the rhythm's own) */
    if (t == PART_BASS) return bassStyle <= 2 ? grid[0][DAB_LBASS][r] != 0 : bassStyle == 3 && r % (gdiv[0] ? gdiv[0] : 4) == 0;
    if (t == PART_LEFT) return backStyle == 0 && grid[0][DAB_LCHORD][r] == 1;
    return 0;
}
static void grid_clock(int32_t s)       /* the leading rhythm's step s, before its hits */
{
    int t, r = (int)(s % (glen[0] ? glen[0] : 1));
    for (t = 0; t < DAB_NTRK; t++) {
        int n, s2;
        sndLk[t] = 0;                   /* (the step before's sound lock is over) */
        if (!SF_DRUM(tfam[t]) && (kt[t].len || recTrk == t)) continue;   /* (its loop's clock, or its first take's) */
        n = trk_steps(t);
        s2 = (int)(s % (n < 1 ? 1 : n));
        st.tstep[t] = (uint8_t)s2;
        if (lkN[t] | lkHeld[t]) lk_step(t, s2, grid_trig(t, s2, r));
    }
}

/* the tracks' steps: their drums (lane by lane) on the rhythm's steps */
static int trk_lanes(int t)             /* the rhythm's lanes a track has (the drum tracks as they start: their drums) */
{
    return t >= PART_KICK && t < DAB_NTRK ? GN[t - PART_KICK] : 0;
}
static void snap_push(int t, int hand)  /* track t's steps as they are now, kept: a take begins (no room: the oldest
                                         * kept one goes) */
{
    snap_t *p;
    int i, j, s;
    if (nSnap >= DAB_SNAPS) {
        for (i = 0; i < DAB_SNAPS - 1; i++) snaps[i] = snaps[i + 1];
        nSnap = DAB_SNAPS - 1;
    }
    p = &snaps[nSnap++];
    p->t = (int8_t)t; p->n = dn[t]; p->his = (uint8_t)(dedit >> t & 1u); p->hand = (uint8_t)hand;
    for (j = 0; j < DAB_TLANE; j++) for (s = 0; s < DAB_TPAT; s++) p->p[j][s] = tpat[t][j][s];
}
static void dsteps_own(int t)           /* a track's steps changed the first time: his from now, the rhythm's own to
                                         * begin with, over a bar or two (LENGTH) */
{
    int j, s, nl = trk_lanes(t), n, len = glen[0] < 1 ? 1 : glen[0];
    if (dedit >> t & 1u) return;
    n = trk_steps(t);
    for (j = 0; j < DAB_TLANE; j++)
        for (s = 0; s < DAB_TSTEPS; s++)
            tp_put(t, j, s, j < nl && s < n ? grid[0][GDR[t - PART_KICK][j]][s % len] : 0);
    dn[t] = (uint8_t)n;
    dedit |= (uint8_t)(1u << t);
}
static void dsteps_tell(void)
{
    int t, j, s;
    for (t = 0; t < DAB_NTRK; t++) {
        for (j = 0; j < DAB_TLANE; j++) for (s = 0; s < DAB_TPAT; s++) st.tpat[t][j][s] = tpat[t][j][s];
        st.tn[t] = (uint8_t)trk_steps(t);
    }
    st.dedit = dedit; st.two = tl2; st.page = (uint8_t)bar_steps(); st.steps_ver++;
    takes_tell();
}
static void dstep(int t, int s, int d, int how)   /* track t's step s. FLIP: lane d's drum there goes, or is added (0.23,
                                         * a drum at a time, as the EDIT page's DRUM shows them; up to 0.22 every hit
                                         * there went). ONE: lane d's drum alone there. NONE: nothing there */
{
    int j, any = 0;
    if (t < 0 || t >= DAB_NTRK || s < 0 || s >= DAB_TSTEPS || d < 0 || d >= DAB_TLANE) return;
    if (recTrk == t) {                  /* (written while it records: this take's) */
        if (snapArm == t) { snap_push(t, 0); snapArm = -1; drumTake = (uint8_t)(t + 1); }
    } else {                            /* (by hand: after a recording, a take of its own; more by hand joins it) */
        int i = snap_top(t);
        if (i >= 0 && !snaps[i].hand) snap_push(t, 1);
    }
    dsteps_own(t);
    if (s < dn[t]) {
        if (how == DAB_STEP_FLIP)
            any = TP_GET(t, d, s) != 0;
        else
            for (j = 0; j < DAB_TLANE; j++) tp_put(t, j, s, 0);
        if (how == DAB_STEP_ONE || (how == DAB_STEP_FLIP && !any)) tp_put(t, d, s, 2);
        else if (how == DAB_STEP_FLIP) tp_put(t, d, s, 0);
    }
    dsteps_tell();
}
static void trig(int k, float a, int tr, int var);
static void trig_lane(int t, int lane, float a)   /* track t's lane on the step it is on: its drum sound's drum (by
                                         * lane, in turn). A sound lock on that step: that drum sound's instead, the
                                         * same stroke where it has it, else its strokes in turn. Nothing more is
                                         * worked out than when two tracks share a drum: its shape, on the hit */
{
    int f = tfam[t], g, x = tidx[t];
    if (!SF_DRUM(f)) return;
    g = f - SF_KICK;
    if (sndLk[t]) {
        g = (sndLk[t] - 1) >> 4 & 3; x = (sndLk[t] - 1) & 15;
        if (x >= DAB_DRUMV) x = 0;
    }
    trig(GDR[g][lane % GN[g]], a, t, x);
}
static void dhit(int t, int lane, int record)   /* track t's lane now; recording: on its nearest step too */
{
    if (t < 0 || t >= DAB_NTRK || !SF_DRUM(tfam[t])) return;
    lane = lane % GN[tfam[t] - SF_KICK];
    if (record && !running) { set_run(1); recWait = 0; }   /* (the rhythm stopped: it starts, the hit its first step) */
    trig(GDR[tfam[t] - SF_KICK][lane], 1.0f, t, tidx[t]);   /* (played by hand: the track's own sound, whatever the
                                                             * step playing has locked) */
    if (record) {
        int32_t c = cnt[0] - 1;         /* the step playing now; nearer the next one: that */
        uint32_t half = BEAT / (uint32_t)(gdiv[0] ? gdiv[0] : 4) / 2u;
        if (c < 0) c = 0;
        else if ((int32_t)(nextt[0] - beatFix) < (int32_t)half) c++;
        if (snapArm == t) { snap_push(t, 0); snapArm = -1; drumTake = (uint8_t)(t + 1); }   /* (this take's first hit: the
                                                                                         * steps as they were, kept) */
        dsteps_own(t);
        tp_put(t, lane, (int)(c % (dn[t] ? dn[t] : 1)), 2);
        dsteps_tell();
    }
}

/* a loop's notes written step by step */
static void ev_cut(int t, int idx)      /* a note out of track t's loop: the takes, the keys recording and the notes
                                         * sounding follow */
{
    ktrack_t *k = &kt[t];
    int i, j;
    if (k->snd[idx >> 3] >> (idx & 7) & 1u) trk_note(t, (int)DAB_EV_NOTE(k->ev[idx]), 0);
    for (i = idx; i < k->n - 1; i++) {
        k->ev[i] = k->ev[i + 1];
        if (k->snd[(i + 1) >> 3] >> ((i + 1) & 7) & 1u) k->snd[i >> 3] |= (uint8_t)(1u << (i & 7));
        else k->snd[i >> 3] &= (uint8_t)~(1u << (i & 7));
    }
    k->snd[(k->n - 1) >> 3] &= (uint8_t)~(1u << ((k->n - 1) & 7));
    k->n--;
    for (j = 0; j < k->takes; j++) if (k->take[j] > idx) k->take[j]--;
    if (recTrk == t) {
        if (recFrom > idx) recFrom--;
        for (i = 0; i < 128; i++) {
            if (recOpen[i] == idx + 1) recOpen[i] = 0;
            else if (recOpen[i] > idx + 1) recOpen[i]--;
        }
    }
}
static void takes_tidy(int t)           /* a take with no note left is no take */
{
    ktrack_t *k = &kt[t];
    int j, o = 0;
    uint16_t hb = 0;
    for (j = 0; j < k->takes; j++) {
        int end = j + 1 < k->takes ? k->take[j + 1] : recTrk == t ? recFrom : k->n;
        if (k->take[j] < end) {
            if (takeHand[t] >> j & 1u) hb |= (uint16_t)(1u << o);
            k->take[o++] = k->take[j];
        }
    }
    k->takes = (uint8_t)o; takeHand[t] = hb;
}
static void ndel(int t, int p0, int p1) /* track t's notes that begin at ticks p0 .. p1 - 1 go; none left: empty */
{
    ktrack_t *k;
    int i, cut = 0;
    if (t < 0 || t >= DAB_NTRK) return;
    k = &kt[t];
    for (i = k->n - 1; i >= 0; i--) {
        int p = (int)DAB_EV_POS(k->ev[i]);
        if (p >= p0 && p < p1) { ev_cut(t, i); cut = 1; }
    }
    if (!cut) return;
    takes_tidy(t);
    if (!k->n && recTrk != t) trk_empty(t);
    trk_tell(1);
}
static void nadd(int t, int pos, int len, int note, int newlen, int alone)   /* a note on track t, from tick pos, len
                                         * ticks long (the track has no loop: one of newlen ticks, his from now); alone:
                                         * the notes that began in those ticks go first */
{
    ktrack_t *k;
    int i, first;
    if (t < 0 || t >= DAB_NTRK || note < 0 || note > 127 || pos < 0 || pos > 2047 || len < 1) return;
    k = &kt[t];
    if (alone) {
        for (i = k->n - 1; i >= 0; i--) {
            int p = (int)DAB_EV_POS(k->ev[i]);
            if (p >= pos && p < pos + len) ev_cut(t, i);
        }
        takes_tidy(t);
    }
    first = !k->len && recTrk != t;     /* (no loop, and not recording its first take: this note makes one) */
    if (first) {
        if (newlen < 1 || newlen > 2047) return;
        if (loop_total() - k->n >= LOOP_POOL) { st.full++; return; }
        k->n = 0; k->takes = 0; k->len = (uint16_t)newlen; k->flen = 0; k->bars = (uint8_t)bars_of(newlen); k->wait = 0;
        for (i = 0; i < DAB_LOOP_N / 8; i++) k->snd[i] = 0;
        auto_hush(t);
        trk_align(t);
    } else {
        if (k->n >= DAB_LOOP_N || loop_total() >= LOOP_POOL) { st.full++; return; }
        for (i = 0; i < k->n; i++) if ((int)DAB_EV_POS(k->ev[i]) == pos && (int)DAB_EV_NOTE(k->ev[i]) == note) return;
    }
    if (recTrk != t && k->takes < DAB_TAKES && (!k->takes || !(takeHand[t] >> (k->takes - 1) & 1u))) {
        takeHand[t] |= (uint16_t)(1u << k->takes);   /* (written by hand: a take of its own, the first of all or after a
                                                     * recording; more by hand joins it) */
        k->take[k->takes++] = (uint8_t)k->n;
    }
    k->ev[k->n] = DAB_EV(pos, len > 2047 ? 2047 : len, note);
    k->snd[k->n >> 3] &= (uint8_t)~(1u << (k->n & 7));
    k->n++;
    trk_tell(1);
}
static void tlen(int t, int two, int ticks)   /* LENGTH: a bar or two. His steps: that many; longer, what they played
                                         * again in the new part if it is empty; shorter, the rest kept, silent. A loop
                                         * (ticks > 0): the same, in ticks */
{
    ktrack_t *k;
    int b, n;
    if (t < 0 || t >= DAB_NTRK) return;
    b = bar_steps();
    n = two && 2 * b <= DAB_TSTEPS ? 2 * b : b > DAB_TSTEPS ? DAB_TSTEPS : b;
    tl2 = (uint8_t)(two ? tl2 | 1u << t : tl2 & ~(1u << t));
    if (dedit >> t & 1u) {
        int old = dn[t], j, s, any = 0;
        if (n > old && old > 0) {
            for (j = 0; j < DAB_TLANE; j++) for (s = old; s < n; s++) if (TP_GET(t, j, s)) any = 1;
            if (!any) for (j = 0; j < DAB_TLANE; j++) for (s = old; s < n; s++) tp_put(t, j, s, (int)TP_GET(t, j, s % old));
        }
        dn[t] = (uint8_t)n;
    }
    dsteps_tell();
    k = &kt[t];
    if (ticks > 0 && k->len && recTrk != t) {
        int old = k->len, i, m, any = 0, nn = k->n, need = 0;
        if (ticks > 2047) ticks = 2047;
        if (ticks > old) {
            for (i = 0; i < nn; i++) { int p = (int)DAB_EV_POS(k->ev[i]); if (p >= old && p < ticks) any = 1; }
            if (!any) {
                for (i = 0; i < nn; i++) { int p = (int)DAB_EV_POS(k->ev[i]); if (p < old) for (m = old; p + m < ticks; m += old) need++; }
                if (k->n + need <= DAB_LOOP_N && loop_total() + need <= LOOP_POOL) {
                    for (i = 0; i < nn; i++) {
                        uint32_t e = k->ev[i];
                        int p = (int)DAB_EV_POS(e);
                        if (p < old)
                            for (m = old; p + m < ticks; m += old) {
                                k->ev[k->n] = DAB_EV(p + m, DAB_EV_LEN(e), DAB_EV_NOTE(e));
                                k->snd[k->n >> 3] &= (uint8_t)~(1u << (k->n & 7));
                                k->n++;
                            }
                    }
                } else if (need) st.full++;
            }
        }
        trk_off(t);
        k->len = (uint16_t)ticks; k->bars = (uint8_t)bars_of(ticks);
        trk_align(t);
        trk_tell(1);
    }
}

/* HOLD: pressed with keys down, the notes of those keys (the lead's, the left hand's, the bass line's) sound on after
 * they are let go, with their sound and tuning, until HOLD again: with other keys down, those are held instead; with
 * none, the held notes are let go. What is played meanwhile is not held. */
static void held_end(int m, int n)      /* a held note let go, as its key would have been */
{
    int t = KTRK(m), arp = m < DAB_NTRK && BGET(AR[t].held, n) && arp_keys(m);
    BCLR(heldK[m], n);
    if (arp) BCLR(AR[t].held, n);
    if (m == DAB_NTRK) {
        trk_key(PART_LEFT, n, 0);
        lower_hold(n, 4, 0);
        if (accOn) left_after_off();
        else if (other_keys(PART_LEFT)) other_off(PART_LEFT, n);
        else release(R_KEY, PART_LEFT, n);
    } else if (SF_DRUM(tfam[t])) {
    } else if (t == PART_DRONE) {
        trk_key(t, n, 0);               /* (the drone stays on its note) */
    } else if (arp) {
        if (!AR[t].latch) arp_remove(t, n);
        arp_tell(t);
    } else {
        trk_key(t, n, 0);
        if (tfam[t] == SF_LEAD && t == leadTr) lead_off(n);
        else if (other_keys(t)) other_off(t, n);
        else release(R_KEY, t, n);
    }
}
static void hold_release(void)          /* every held note let go */
{
    int m, n;
    for (m = 0; m < NMAN; m++) for (n = 0; n < 128; n++) if (BGET(heldK[m], n)) held_end(m, n);
    st.held_n = 0; st.hold = 0;
}
static void hold_press(void)            /* HOLD pressed: the keys down held (instead of what was); none down: let go */
{
    int m, n, c = 0;
    uint32_t any = 0;
    for (m = 0; m < NMAN; m++) for (n = 0; n < 4; n++) any |= keyDn[m][n];
    for (m = 0; m < NMAN; m++) for (n = 0; n < 128; n++)
        if (BGET(heldK[m], n) && (!any || !BGET(keyDn[m], n))) held_end(m, n);
    if (any)
        for (m = 0; m < NMAN; m++) for (n = 0; n < 128; n++)
            if (BGET(keyDn[m], n)) {
                BSET(heldK[m], n);
                if (arp_keys(m) && ARPK(&AR[m], n)) BSET(AR[m].held, n);
                c++;
            }
    st.held_n = (uint8_t)c; st.hold = c != 0; st.hold_ver++;
}
static void held_count(void)            /* (the screen's count of the held notes; the tracks holding, frozen, and their
                                         * notes, for PLAY to bring back: a frozen track that holds nothing any more is
                                         * frozen no more) */
{
    int m, n, c = 0, t;
    uint8_t hs = 0;
    for (t = 0; t < DAB_NTRK; t++) st.fz_n[t] = 0;
    for (m = 0; m < NMAN; m++)
        for (n = 0; n < 4; n++) {
            uint32_t w = heldK[m][n];
            while (w) {
                int b = 0, tt = FZTRK(m);
                while (!(w >> b & 1u)) b++;
                w &= w - 1u;
                c++;
                hs |= (uint8_t)(1u << tt);
                if (st.fz_n[tt] < 4) st.fz_note[tt][st.fz_n[tt]++] = (uint8_t)((n * 32 + b) | (m == DAB_NTRK ? 0x80 : 0));
            }
        }
    frz &= hs;
    st.held_n = (uint8_t)c; st.hold = c != 0; st.holds = hs; st.frozen = frz;
}
static void freeze(int t, int on)       /* REC: track t frozen (the notes of its keys down held; track 1's: the left keys'
                                         * as set too), or let go */
{
    int k, n;
    if (t < 0 || t >= DAB_NTRK) return;
    for (k = 0; k < 2; k++) {
        int m = k ? DAB_NTRK : t;
        if (k && t != PART_LEAD) break;
        for (n = 0; n < 128; n++) {
            if (on && BGET(eatK[m], n) && !SF_DRUM(tfam[KTRK(m)])) {   /* (a key down whose press let its held note go:
                                         * its note again, held with the others: the notes of the keys down freeze) */
                BCLR(eatK[m], n);
                key_on(m, n, 100, 0);
            }
            if (on && BGET(keyDn[m], n) && !SF_DRUM(tfam[KTRK(m)])) {
                if (m < DAB_NTRK && BGET(AR[m].plain, n)) {   /* (0.25) a plain note on top of its arpeggio: into it now
                                         * (REC with its key down: added to what it holds) */
                    BCLR(AR[m].plain, n);
                    release(R_KEY, m, n);
                    one_forget(m, n);
                    if (arp_keys(m)) {
                        if (!AR[m].n) arp_start_set(m);
                        if (!ARPK(&AR[m], n)) { BSET(AR[m].down, n); AR[m].nDown++; }
                        arp_add(m, n);
                        arp_tell(m);
                    }
                }
                BSET(heldK[m], n);
                if (arp_keys(m) && ARPK(&AR[m], n)) BSET(AR[m].held, n);
                if (m < DAB_NTRK) one_forget(m, n);   /* (held now: a key on top never goes back to it) */
            } else if (!on && BGET(heldK[m], n)) {
                if (BGET(keyDn[m], n) || BGET(eatK[m], n)) {   /* (its key still down, the one that moved it there too: a
                                         * key's note again, ending when that key is let go) */
                    BCLR(heldK[m], n);
                    if (m < DAB_NTRK) BCLR(AR[m].held, n);
                    if (BGET(eatK[m], n)) { BCLR(eatK[m], n); BSET(keyDn[m], n); }
                    if (m == DAB_NTRK) lower_hold(n, 4, 0);
                } else
                    held_end(m, n);
            }
        }
    }
    if (on) frz |= (uint8_t)(1u << t);
    else frz &= (uint8_t)~(1u << t);
    held_count();
    st.hold_ver++;
}
static void hold_off(int m, int n)      /* a held note's own key pressed again: that note let go (out of the arpeggio's
                                         * set too, latched or not), the others held still */
{
    int k;
    if (m < 0 || m >= NMAN || n < 0 || n > 127 || !BGET(heldK[m], n)) return;
    held_end(m, n);
    if (arp_keys(m) && !ARPK(&AR[m], n))
        for (k = 0; k < AR[m].n; k++) if (AR[m].notes[k] == n) { arp_remove(m, n); arp_tell(m); break; }
    held_count();
    st.hold_ver++;
    an_hold_trk();                      /* (0.39, the answer-lock review's 2: its last note let go, a lock there is gone
                                         * now, whatever ANSWER is set to; up to 0.38 only ARP dropped it, so a later REC
                                         * there brought it back) */
}
static void hold_move(int m, int from, int to, int slide)   /* a held note to another note (the octave changed under its
                                         * key, a key of a frozen one-note track): its voice moves there as it sounds (no
                                         * new attack), held still, its key's note. slide: from where it sounds, with
                                         * its track's GLIDE (LEGATO, as move_voice), else at once */
{
    int t, i;
    if (m < 0 || m >= DAB_NTRK || from < 0 || from > 127 || to < 0 || to > 127 || from == to) return;
    if (!BGET(heldK[m], from) || BGET(heldK[m], to)) return;   /* (not held, or that note held already: as it is) */
    t = m;
    BCLR(heldK[m], from); BSET(heldK[m], to);
    if (BGET(keyDn[m], from)) { BCLR(keyDn[m], from); BSET(keyDn[m], to); }
    if (SF_DRUM(tfam[t])) return;
    if (t == PART_DRONE) {              /* (the drone: its note, in its own octave) */
        if (droneNote == from) droneNote = (int16_t)to;
        trk_key(t, from, 0); trk_key(t, to, 100);
        return;
    }
    if (BGET(AR[m].held, from) && arp_keys(m)) {   /* in its arpeggio's set: the set takes the new note in its place */
        arp_t *a = &AR[m];
        int k;
        BCLR(a->held, from); BSET(a->held, to);
        if (ARPK(a, from)) { BCLR(a->down, from); BSET(a->down, to); }
        for (k = 0; k < a->n; k++) if (a->ord[k] == from) a->ord[k] = (uint8_t)to;
        for (k = 0; k < a->n; k++) if (a->notes[k] == from) {   /* (lowest first still) */
            for (; k < a->n - 1; k++) a->notes[k] = a->notes[k + 1];
            for (k = a->n - 1; k > 0 && a->notes[k - 1] > to; k--) a->notes[k] = a->notes[k - 1];
            a->notes[k] = (uint8_t)to;
            break;
        }
        arp_tell(m);
        return;
    }
    for (i = 0; i < NV; i++)            /* its voices (a DOUBLE's octave too): the new note, from the next block */
        if (vo[i].used && vo[i].m == R_KEY && vo[i].tr == t && vo[i].n == from && vo[i].gate) {
            voice_t *v = &vo[i];
            if (slide) {                /* (its ornament and its loudness as they are: a held note's. Another note sound
                                         * than a lead's: track 1's tuning, as it sounds) */
                int lead = v->fam == SF_LEAD;
                float now = v->base + v->gl, nb = key_pitch(to) + (float)v->oct + (lead ? KT[t].tune : K.tune);
                v->base = nb; v->gl = KT[t].glideK < 1.0f ? now - nb : 0.0f;
                if (v->gl > 24.0f || v->gl < -24.0f) v->gl = 0.0f;
                if (v->oct == 0 && lead) lastPitch = nb;
            }
            v->n = (uint8_t)to;
            v->up = step_up(to, t); v->down = step_down(to, t);
        }
    {                                   /* (one note at a time: the note under its key) */
        one_t *o = tfam[t] == SF_LEAD && t == leadTr && !lead_poly() ? &leadO
                   : other_keys(t) && (int)tpar[t][S_PLAY] != 2 ? &othO[t] : 0;
        if (o) {
            for (i = 0; i < o->n; i++) if (o->st[i] == from) o->st[i] = (uint8_t)to;
            if (o->mono == from) o->mono = to;
        }
    }
    trk_key(t, from, 0); trk_key(t, to, 100);   /* (recording: the note ends there, the new one goes on) */
}

/* a track's sound changed: its notes end (held ones too), its loop goes on in the new sound (silent with a drum sound),
 * its steps play the new drums (silent with a note sound) */
static int8_t drnV[2];
static void held_again(int t, const uint32_t *keep, const uint32_t *keepL, const uint32_t *keepA)
{                                       /* a track's sound changed with notes held on it: they go on in the new sound,
                                         * held still (a new attack each, as on any new sound). The drone holds its
                                         * note by itself; in the arpeggio's set they stay in its set */
    int n;
    for (n = 0; n < 128; n++) {
        if (BGET(keep, n)) {
            BSET(heldK[t], n);
            if (t == PART_DRONE) continue;
            if (BGET(keepA, n) && arp_keys(t)) {
                BSET(AR[t].held, n);
                if (!AR[t].n) { AR[t].sync = 1; AR[t].gather = (int32_t)(SR * 0.02f); }
                arp_add(t, n);
                arp_tell(t);
            } else if (tfam[t] == SF_LEAD) {
                lead_track(t);
                lead_on(n, 100);
            } else
                other_on(t, n, 100);
        }
        if (BGET(keepL, n)) {           /* (the left keys as set: the left hand's notes, or its chord's root) */
            BSET(heldK[DAB_NTRK], n);
            lower_hold(n, 4, 1);
            if (!accOn) {
                if (other_keys(PART_LEFT)) other_on(PART_LEFT, n, 100);
                else start(R_KEY, PART_LEFT, n, 100);
            }
        }
    }
    if (t == PART_LEFT && accOn && nLower) find_root();
}
static void track_sound(int t, int f, int x, int again)   /* (again: the same, as a new sound) */
{
    int i, n;
    uint32_t keep[4], keepL[4], keepA[4];
    uint8_t fz;
    if (t < 0 || t >= DAB_NTRK || f < 0 || f >= SF_N) return;
    if (x < 0 || x >= dabke_family_size(f)) x = 0;
    if (tfam[t] == f && tidx[t] == x && !again) return;
    fz = (uint8_t)(frz & (1u << t));    /* (frozen: still frozen in the new sound, its held notes in it) */
    for (i = DAB_NLK; i < DAB_NLKS; i++)  /* (a sound's knobs it holds: let go with its sound; held again from their next
                                         * step) */
        if (lkAt[i] && DAB_LK_TRK(lk[lkAt[i] - 1]) == t) lock_free(i);
    if (recTrk == t && !SF_DRUM(tfam[t]) != !SF_DRUM(f))   /* recording, and its sound of the other kind now (notes, drums):
                                                             * the recording ends here as REC would end it, what was played
                                                             * kept. (Ended later, it ended as the other kind: a note left
                                                             * with no loop around it, or a loop's length made up) */
        trk_stop();
    trk_off(t);
    for (i = 0; i < 4; i++) {           /* (what HOLD keeps on it: to go on in the new sound, below) */
        keep[i] = heldK[t][i];
        keepL[i] = t == PART_LEFT ? heldK[DAB_NTRK][i] : 0u;
        keepA[i] = AR[t].held[i] & heldK[t][i];
    }
    for (i = 0; i < NV; i++) if (vo[i].used && vo[i].tr == t && vo[i].gate && vo[i].m != R_ANS) vo[i].gate = 0;
    for (n = 0; n < 128; n++) {
        if (BGET(heldK[t], n)) BCLR(heldK[t], n);
        if (t == PART_LEFT && BGET(heldK[DAB_NTRK], n)) { BCLR(heldK[DAB_NTRK], n); lower_hold(n, 4, 0); }
    }
    if (t == PART_LEFT && accOn) stop_acc();
    if (t == PART_BASS && bassNote >= 0) bassNote = -1;
    if (t == PART_DRONE) drnV[0] = drnV[1] = -1;
    arp_forget(t);
    if (t == leadTr) one_reset(&leadO);
    one_reset(&othO[t]);
    tfam[t] = (uint8_t)f; tidx[t] = (uint8_t)x;
    st.tfam[t] = (uint8_t)f; st.tidx[t] = (uint8_t)x;
    derive();
    if (!SF_DRUM(f)) {
        held_again(t, keep, keepL, keepA);   /* (a drum sound holds no note: they are let go) */
        frz |= fz;
        if (t != PART_DRONE && !arp_keys(t))   /* (the one logic: the new sound playing on: a key of the track still
                                         * down sounds on in it, as a held note does; the arpeggio's keys are plain keys
                                         * now, silent) */
            for (n = 0; n < 128; n++)
                if (BGET(keyDn[t], n) && !BGET(heldK[t], n)) {
                    if (f == SF_LEAD) { lead_track(t); lead_on(n, 100); }
                    else other_on(t, n, 100);
                }
    }
    held_count();
}

/* ---------------------------------------------------------------- messages --- */
static void post(int t, int a, int b, float f, float g, float h)
{
    uint32_t w = q_w, nx = (w + 1u) % QN;
    if (nx == q_r) return;                                  /* full: the audio side is not running; this one is lost */
    q[w].t = (uint8_t)t; q[w].a = (int16_t)a; q[w].b = (int16_t)b; q[w].f = f; q[w].g = g; q[w].h = h;
    q_w = nx;
}
static uint8_t echoStale = 1, revStale = 1, slapStale = 1;

/* ---- the reverb (0.23): RAGA MEOW's, as its meend.c has it (the owner, 11-25, on track 6's drums: "the reverb is not
 * so strong ... I put it at the highest now and still barely I can hear the reverb", and "is there like a more type of
 * reverb I can choose"). A pre-delay (PRE), four allpasses to blur the sound, then four delay lines feeding each other
 * through a Hadamard matrix, each with its own loss and darkening (DAMP). SIZE stretches the lines and the time it
 * rings. Its kinds (REVERB TYPE): HALL from 0.7 s (SIZE 0) to 8 s (SIZE 100); ROOM shorter (0.25 to 1.1 s), brighter,
 * its walls close (six early reflections, 4 to 21 ms, left and right in turn); TEMPLE long  (3 to 12 s) and dark, its
 * stone walls answering first (four slaps, 31 to 83 ms, darkened). A change of kind glides its ring, its colour and
 * its walls (some 60 ms), never its lines' lengths. Up to 0.22: four combs and two allpasses, one hall of about a
 * second, at an eighth of this one's level ---- */
#define LOG2_1000 9.96578428f           /* (for T60s: a gain of 1/1000 in T seconds) */
#define RVL 2048u                       /* (it runs at half the rate, 22.05 kHz: its lines half as long in samples, the same
                                         * in time; its work and its memory half RAGA MEOW's, about the old hall's, so it
                                         * costs no note. What it gives back stops at 11 kHz, under its DAMP anyway) */
#define APL 256u
#define PDL 2048u
#define RSR (SR * 0.5f)
#define RV_OUT 1.5f                     /* (its return at REVERB MIX 100: RAGA MEOW's) */
static float rv_buf[4][RVL] PLAT_POOL;
static float ap_buf[4][APL] PLAT_POOL;
static int16_t pd_buf[PDL] PLAT_POOL;
static const float RV_BASE[4] = {1499.0f, 1637.0f, 1789.0f, 1951.0f};
static const float AP_LEN[4] = {71.0f, 53.0f, 189.0f, 138.0f};   /* (RAGA MEOW's 142, 107, 379, 277 at the half rate) */
static const uint16_t ER_ROOM[6] = {90, 147, 205, 282, 361, 467}, ER_TEMPLE[4] = {683, 1036, 1455, 1830};
static const float ERG_ROOM[6] = {0.42f, 0.36f, 0.31f, 0.26f, 0.21f, 0.16f}, ERG_TEMPLE[4] = {0.34f, 0.27f, 0.21f, 0.15f};
static float rvT[4] = {(float)DAB_RVB_HALL, 0.35f, 0.5f, 0.02f};   /* as set: its kind, SIZE 0..1, DAMP 0..1, PRE s */
static struct { float L[4], g[4], lp[4], damp, size, pre; uint32_t w; float ty, er[2], erlp[2], key[4], Lt[4]; uint32_t Li[4]; } RV;
static struct { float x, l0, r0, l1, r1; uint8_t ph; } RH;   /* (the half rate: the sample waiting for its pair; the last
                                         * two outputs, the one between them given in between) */
static void reverb_clear(void)          /* (its lines empty, as it starts again after resting) */
{
    uint32_t i, k;
    for (k = 0; k < 4; k++) {
        for (i = 0; i < RVL; i++) rv_buf[k][i] = 0.0f;
        for (i = 0; i < APL; i++) ap_buf[k][i] = 0.0f;
    }
    for (i = 0; i < PDL; i++) pd_buf[i] = 0;
    RV.lp[0] = RV.lp[1] = RV.lp[2] = RV.lp[3] = 0.0f;
    RV.erlp[0] = RV.erlp[1] = 0.0f;
    RH.x = RH.l0 = RH.r0 = RH.l1 = RH.r1 = 0.0f;
    RH.ph = 0;
}
static void reverb_ctl(void)            /* once a render: its SIZE, PRE and kind gliding to where they are set */
{
    float s, t60, ty = clampf(rvT[0], 0.0f, 2.0f);
    int i;
    RV.size += (rvT[1] - RV.size) * 0.01f;
    RV.pre += (rvT[3] * RSR - RV.pre) * 0.02f;
    RV.ty += (ty - RV.ty) * 0.0067f;
    if (fm_fabsf(RV.ty - ty) < 0.001f)
        RV.ty = ty;
    if (fm_fabsf(RV.size - rvT[1]) < 0.0005f)
        RV.size = rvT[1];
    if (RV.size == RV.key[0] && RV.ty == RV.key[1] && rvT[2] == RV.key[2] && RV.key[3] != 0.0f)
        return;                          /* (nothing moved: its lines' lengths and losses as they are) */
    RV.key[0] = RV.size;
    RV.key[1] = RV.ty;
    RV.key[2] = rvT[2];
    RV.key[3] = 1.0f;
    s = 0.45f + 1.3f * RV.size;
    t60 = 0.7f + 7.3f * RV.size * RV.size;
    RV.damp = 0.85f - 0.7f * rvT[2] * (0.6f + 0.4f * RV.size);
    if (RV.ty != (float)DAB_RVB_HALL) {  /* ROOM below HALL, TEMPLE above: their ring and colour, blended as it glides */
        float u = RV.ty < 1.0f ? 1.0f - RV.ty : RV.ty - 1.0f, t, dm;
        if (RV.ty < 1.0f) {
            t = 0.25f + 0.85f * RV.size * RV.size;
            dm = 0.93f - 0.45f * rvT[2];
        } else {
            t = 3.0f + 9.0f * RV.size;
            dm = 0.6f - 0.4f * rvT[2];
        }
        t60 += (t - t60) * u;
        RV.damp += (dm - RV.damp) * u;
    }
    RV.damp = 1.0f - (1.0f - RV.damp) * (1.0f - RV.damp);   /* (its darkening at the half rate: the same corner) */
    RV.er[0] = RV.ty < 1.0f ? 1.0f - RV.ty : 0.0f;   /* the walls: ROOM's, TEMPLE's */
    RV.er[1] = RV.ty > 1.0f ? RV.ty - 1.0f : 0.0f;
    for (i = 0; i < 4; i++) {
        float fi;
        RV.L[i] = RV_BASE[i] * s * 0.5f;
        RV.g[i] = fm_exp2f(-LOG2_1000 * RV.L[i] / (t60 * RSR));
        fi = fm_floorf(RV.L[i]);         /* (its read: whole samples, and the fraction between, while L stays) */
        RV.Li[i] = (uint32_t)(int32_t)fi + (fi == RV.L[i] ? 0u : 1u);
        RV.Lt[i] = fi == RV.L[i] ? 0.0f : (fi + 1.0f) - RV.L[i];
    }
}
static inline void reverb_walls(uint32_t w, float *ol, float *or_)   /* ROOM's and TEMPLE's early reflections, from
                                         * the pre-delay's line (the sound before its PRE) */
{
    float l = 0.0f, r = 0.0f;
    int k;
    if (RV.er[0] > 0.0f) {
        float g = RV.er[0] * (1.0f / 16384.0f);
        for (k = 0; k < 6; k += 2) {
            l += (float)pd_buf[(w - ER_ROOM[k]) & (PDL - 1u)] * ERG_ROOM[k];
            r += (float)pd_buf[(w - ER_ROOM[k + 1]) & (PDL - 1u)] * ERG_ROOM[k + 1];
        }
        l *= g;
        r *= g;
    }
    if (RV.er[1] > 0.0f) {               /* (the stone's slaps, darkened: a one-pole at 1.8 kHz) */
        float g = RV.er[1] * (1.0f / 16384.0f), a, b;
        a = ((float)pd_buf[(w - ER_TEMPLE[0]) & (PDL - 1u)] * ERG_TEMPLE[0] +
             (float)pd_buf[(w - ER_TEMPLE[2]) & (PDL - 1u)] * ERG_TEMPLE[2]) * g;
        b = ((float)pd_buf[(w - ER_TEMPLE[1]) & (PDL - 1u)] * ERG_TEMPLE[1] +
             (float)pd_buf[(w - ER_TEMPLE[3]) & (PDL - 1u)] * ERG_TEMPLE[3]) * g;
        RV.erlp[0] += (a - RV.erlp[0]) * 0.401f + DN;   /* (RAGA MEOW's 0.226 at the half rate) */
        RV.erlp[1] += (b - RV.erlp[1]) * 0.401f + DN;
        l += RV.erlp[0];
        r += RV.erlp[1];
    }
    *ol += l;
    *or_ += r;
}
static inline void reverb(float x, float *ol, float *or_)
{
    float o[4], h[4], v;
    int i;
    uint32_t w = RV.w, pd = (uint32_t)RV.pre;
    pd_buf[w & (PDL - 1u)] = (int16_t)(clampf(x, -1.9f, 1.9f) * 16384.0f);
    v = (float)pd_buf[(w - pd) & (PDL - 1u)] * (1.0f / 16384.0f);
    for (i = 0; i < 4; i++) {
        float *b = ap_buf[i], d = b[(w - (uint32_t)AP_LEN[i]) & (APL - 1u)], u = v + 0.62f * d;
        b[w & (APL - 1u)] = u + DN;
        v = d - 0.62f * u;
    }
    for (i = 0; i < 4; i++) {            /* (each line read between two samples, its place worked out with its length) */
        const float *b = rv_buf[i];
        float x0 = b[(w - RV.Li[i]) & (RVL - 1u)];
        o[i] = x0 + (b[(w - RV.Li[i] + 1u) & (RVL - 1u)] - x0) * RV.Lt[i];
        RV.lp[i] += (o[i] - RV.lp[i]) * RV.damp;
    }
    h[0] = (RV.lp[0] + RV.lp[1] + RV.lp[2] + RV.lp[3]) * 0.5f;
    h[1] = (RV.lp[0] - RV.lp[1] + RV.lp[2] - RV.lp[3]) * 0.5f;
    h[2] = (RV.lp[0] + RV.lp[1] - RV.lp[2] - RV.lp[3]) * 0.5f;
    h[3] = (RV.lp[0] - RV.lp[1] - RV.lp[2] + RV.lp[3]) * 0.5f;
    rv_buf[0][w & (RVL - 1u)] = v + h[0] * RV.g[0] + DN;
    rv_buf[1][w & (RVL - 1u)] = v + h[1] * RV.g[1] + DN;
    rv_buf[2][w & (RVL - 1u)] = v + h[2] * RV.g[2] + DN;
    rv_buf[3][w & (RVL - 1u)] = v + h[3] * RV.g[3] + DN;
    RV.w = w + 1u;
    {                                    /* (each side with a share of their mid: a narrow tail never cancels in mono) */
        float l = o[0] + 0.6f * o[2], r = o[1] + 0.6f * o[3], m = 0.2f * (l + r);
        *ol = 0.6f * l + m;
        *or_ = 0.6f * r + m;
    }
    if (RV.er[0] > 0.0f || RV.er[1] > 0.0f)
        reverb_walls(w, ol, or_);
}
static inline __attribute__((always_inline)) void reverb_half(float x, float *ol, float *or_)   /* each sample in, each
                                         * out; the reverb on every second, fed the pair's mean, its outputs and the point
                                         * between them given in turn. (0.27: forced inline, as the compiler put it in the
                                         * mix out up to 0.26; with the mix out in two copies, dabke_out.h, it would call it
                                         * from both, a call a sample) */
{
    if (!RH.ph) {
        RH.x = x;
        *ol = (RH.l0 + RH.l1) * 0.5f;
        *or_ = (RH.r0 + RH.r1) * 0.5f;
        RH.ph = 1;
        return;
    }
    RH.l0 = RH.l1;
    RH.r0 = RH.r1;
    reverb((RH.x + x) * 0.5f, &RH.l1, &RH.r1);
    *ol = RH.l0;
    *or_ = RH.r0;
    RH.ph = 0;
}
static uint8_t lite;                /* out of time with the fewest notes: the ensemble and chorus are left out */
static volatile uint8_t load_pct;
static uint32_t shed_wait, took;
static void take(const msg_t *m)
{
    int i, k;
    if (dirty && m->t != M_PAR && m->t != M_TPAR && m->t != M_NTUNE && m->t != M_DRUM && m->t != M_MOVE && m->t != M_ANS &&
        m->t != M_ANSV && m->t != M_ANSD) { dirty = 0; derive(); }
    switch (m->t) {
    case M_KEY: if (m->b) key_on(m->a >> 8 & 15, m->a & 255, m->b, m->a >> 12 & 1); else key_off(m->a >> 8 & 15, m->a & 255); break;
    case M_PAR:
        if (m->a >= 0 && m->a < P_COUNT) {
            if (m->a == P_PRESSURE && m->b) pressTr = (uint8_t)m->b;   /* (eased off: the bend comes back on the same tracks) */
            if (m->a == P_PLAY && m->f != par[P_PLAY]) one_reset(&leadO);
            if (m->a < DAB_NLK) {       /* a knob a lock can hold: its normal value, heard unless a lock holds it now */
                parN[m->a] = m->f;
                if (!lkAt[m->a]) {
                    par_to(m->a, m->f);
                    if (m->a >= P_PITCH && m->a <= P_PITCH_LAST) pitch_turned(m->a - P_PITCH);
                }
            } else { par[m->a] = m->f; dirty = 1; }
        }
        break;
    case M_TPAR:                        /* a track's own sound: a knob (its normal value, heard unless a lock holds it
                                         * now), a choice, or its tone as its instrument's own */
        if (m->b >= 0 && m->b < DAB_NTRK) {
            int t = m->b, s = sp_of(m->a);
            if (m->a == DAB_PLAIN) { tplain[t] = m->f != 0.0f; dirty = 1; }
            else if (s >= 0 && s < DAB_NSK) {
                k = DAB_NLK + t * DAB_NSK + s;
                parN[k] = m->f;
                if (!lkAt[k]) kn_to(k, m->f);
            } else if (s >= 0) {
                if (s == S_PLAY && m->f != tpar[t][s]) {   /* (PLAY changed: its one-note playing starts afresh) */
                    if (t == leadTr) one_reset(&leadO);
                    one_reset(&othO[t]);
                }
                tpar[t][s] = m->f; dirty = 1;
                if (!t) par[m->a] = m->f;   /* (track 1's: the whole instrument's of that name) */
            }
        }
        break;
    case M_NTUNE: if (m->a >= 0 && m->a < 12) ntune[m->a] = (int16_t)(m->b < -100 ? -100 : m->b > 100 ? 100 : m->b); break;
    case M_RHY: set_active(sh_rhy, sh_nrhy); dsteps_tell(); break;   /* (a bar as LENGTH counts it may change) */
    case M_RUN: fadeDir = 0; fadeG = 1.0f; set_run(m->a); break;
    case M_SYNC: syncOn = m->a ? 1 : 0; break;
    case M_ACC:
        accOn = m->a ? 1 : 0;
        if (!accOn) { stop_acc(); holding = 0; chordRoot = -1; st.left_root = -1; }
        break;
    case M_STYLE:
        backStyle = (uint8_t)m->a; bassStyle = (uint8_t)m->b; stop_acc(); holding = 0;
        if (accOn && chordRoot >= 0 && !running && nLower) hold_chord();
        break;
    case M_FILL: if (running && !fill) { fill = 1; fillType = (uint8_t)(m->a < 0 ? (int)par[P_FILLTYPE] : m->a); } break;
    case M_FADE:
        if (m->a > 0 && !running) { set_run(1); fadeG = 0.0f; fadeDir = 1; }
        else if (m->a < 0 && running) fadeDir = -1;
        break;
    case M_DRUM:
        if (m->a >= 0 && m->a < DAB_NDRUM) { dlv[m->a] = clampf(m->f, 0.0f, 1.0f); dtune[m->a] = clampf(m->g, 0.25f, 4.0f); ddec[m->a] = clampf(m->h, 0.2f, 5.0f); dirty = 1; }
        break;
    case M_OWN:
        if (m->a >= 0 && m->a < DAB_NOWN) {
            int s = m->a;
            ownLen[s] = (uint8_t)clampf((float)(m->b & 255), 2.0f, (float)DAB_RMAX);
            ownDiv[s] = (uint8_t)clampf((float)(m->b >> 8), 2.0f, 4.0f);
            for (k = 0; k < DAB_NDRUM; k++) for (i = 0; i < DAB_RMAX; i++) ownG[s][k][i] = (uint8_t)(sh_own[k * DAB_RMAX + i] & 3u);
            for (i = 0; i < nact; i++) if (active[i] == DAB_NRHYTHM + s) compile(active[i], i);
            st.steps = glen[0];
            dsteps_tell();
        }
        break;
    case M_TRKREC: trk_rec(m->a); break;
    case M_UNDO: trk_undo(m->a); break;
    case M_CLEARALL:                    /* every loop, every track's own steps, every lock */
        for (i = 0; i < DAB_NTRK; i++) trk_empty(i);
        recTrk = -1; recWait = 0; recOver = 0; dedit = 0; nSnap = 0; drumTake = 0; snapArm = -1;
        loopOff = dJoin = 0; st.loop_off = 0;
        lock_clear(-1, 0);
        dsteps_tell(); trk_tell(1);
        break;
    case M_LOOPSET:                     /* a kept loop */
        if (m->a >= 0 && m->a < DAB_NTRK) {
            ktrack_t *kk = &kt[m->a];
            trk_off(m->a);
            kk->n = sh_n[m->a] > DAB_LOOP_N ? DAB_LOOP_N : sh_n[m->a];
            kk->len = sh_len[m->a] > 2047u ? 2047u : sh_len[m->a];
            kk->bars = sh_bars[m->a]; kk->takes = sh_ntakes[m->a] > DAB_TAKES ? DAB_TAKES : sh_ntakes[m->a];
            takeHand[m->a] = 0;         /* (kept takes: all as recordings) */
            kk->flen = sh_flen[m->a] > 2047u ? 0 : sh_flen[m->a];
            for (i = 0; i < kk->n; i++) kk->ev[i] = sh_ev[m->a][i] & 0x1FFFFFFFu;
            for (i = 0; i < DAB_TAKES; i++) kk->take[i] = sh_takes[m->a][i];
            if (!kk->n || !kk->len) { kk->n = 0; kk->len = 0; kk->bars = 0; kk->takes = 0; kk->flen = 0; }
            trk_align(m->a);
            trk_tell(1);
        }
        break;
    case M_STEP: dstep(m->a, m->b >> 8 & 127, m->b & 15, m->b >> 4 & 3); break;
    case M_DHIT: dhit(m->a, m->b & 255, m->b >> 8); break;
    case M_STEPSSET: {
        int t;
        for (t = 0; t < DAB_NTRK; t++) for (i = 0; i < DAB_TLANE; i++) for (k = 0; k < DAB_TPAT; k++)
            tpat[t][i][k] = sh_pat[t][i][k];
        dedit = sh_edit; tl2 = sh_two; nSnap = 0; drumTake = 0; snapArm = -1;
        for (t = 0; t < DAB_NTRK; t++) {
            dn[t] = sh_dn[t] > DAB_TSTEPS ? DAB_TSTEPS : sh_dn[t];
            if ((dedit >> t & 1u) && !dn[t]) {   /* (kept before a track had a length: its steps went round with the
                                                 * rhythm's bar; the same now, over a bar as LENGTH counts it) */
                int L = glen[0] < 1 ? 1 : glen[0], n = bar_steps(), s2;
                if (n > DAB_TSTEPS) n = DAB_TSTEPS;
                for (i = 0; i < DAB_TLANE; i++) for (s2 = L; s2 < DAB_TSTEPS; s2++) tp_put(t, i, s2, s2 < n ? (int)TP_GET(t, i, s2 % L) : 0);
                dn[t] = (uint8_t)n;
            }
        }
        dsteps_tell();
        break;
    }
    case M_NADD: nadd(m->a & 7, m->b, (int)m->f, m->a >> 4 & 127, (int)m->g, m->a >> 11 & 1); break;
    case M_NDEL: ndel(m->a, m->b, (int)m->f); break;
    case M_TLEN: tlen(m->a, m->b, (int)m->f); break;
    case M_LOCK: {                      /* a lock in its place: a = its low half, b = its high half, f = the place */
        uint32_t v = (uint32_t)(uint16_t)m->a | (uint32_t)(uint16_t)m->b << 16;
        if (v && DAB_LK_ID(v) < DAB_NLK) lkU[DAB_LK_ID(v)] = m->g;
        lock_put((int)m->f, v);
        break;
    }
    case M_LKCLEAR: lock_clear(m->a, m->b); break;
    case M_MUTE: muteM = (uint8_t)m->a; break;
    case M_TSND:                        /* a track's sound: what it played stops (its held notes too), the rest as it was */
        track_sound(m->a, m->b >> 8, m->b & 127, m->b & DAB_AGAIN);
        an_hold_trk();                  /* (0.39, the answer-lock review's 2: a drum sound let its held notes go: a lock
                                         * there gone now, whatever ANSWER is set to; up to 0.38 only ARP dropped it, so a
                                         * later REC there brought it back. One asleep for PLAY's return stays) */
        break;
    case M_HOLD:
        if (m->a) hold_press(); else { hold_release(); st.hold_ver++; }
        break;
    case M_HOLDOFF: hold_off(m->a, m->b); break;
    case M_FREEZE:                      /* (0.31: the cloud's hold; 0.38: b 2 and 3, PLAY's stop and return, its lock kept;
                                         * 0.39: b 4, a lock kept that ends, nothing let go) */
        if (m->b == 2 && AN.on == DAB_ANS_ARP && m->a == AN.core && an_holds(m->a) && an_hold_trk() < 0 && !AN.lkept)
            an_lock(m->a);              /* (0.39, the answer-lock review's 1: REC first, ARP after, PLAY's stop, another
                                         * track picked while stopped, PLAY: the answer was gone. ARP playing what REC
                                         * holds on the picked track, no lock at all: that track the lock, asleep with
                                         * its notes, back with them whatever track is picked then) */
        if (m->b != 4) freeze(m->a, m->b & 1);
        an_freeze(m->a, m->b);
        break;
    case M_LOOPOFF: loop_off(m->a, m->b); break;
    case M_TCLEAR: track_clear(m->a); break;   /* (0.39, the owner's 12-03: only letting its notes go on its track ends
                                         * a lock; a clear takes the loop, the notes REC holds there stay, their lock
                                         * with them, sounding or kept for PLAY's return. 0.38: no lock) */
    case M_CHO: if (m->a >= 0 && m->a < DAB_NTRK) choT[m->a] = clampf(m->f, 0.0f, 1.0f); break;   /* (the mix glides
                                         * there) */
    case M_FXOFF:                       /* the MIXER's FX: the tracks' sends and CHORUS to none (the mix glides there),
                                         * their LOW flat; their HIGH and DRIVE out, gliding (post_chain) */
        fxOff = (uint8_t)m->a;
        for (i = 0; i < DAB_NPART; i++) shelf_set(i, fxOff >> i & 1u ? 0.0f : par[P_LOWEQ + i]);
        break;
    case M_MEQ: eqT[0] = m->f; eqT[1] = m->g; eqT[2] = m->h; break;
    case M_RVB: rvT[0] = (float)(m->a % DAB_NRVB); rvT[1] = m->f; rvT[2] = m->g; rvT[3] = (float)m->b * 0.001f; break;
    case M_MASTER: mgT = clampf(m->f, 0.0f, 1.0f); break;
    case M_ARP: arp_set(m->a & 7, m->b, m->f); break;   /* (0.25) a track's arpeggio */
    case M_MOVE:                        /* (0.27) a track's PAN, CHOP SPEED and DEPTH (a < 0: every track's, sh_mv*); it
                                         * glides there (move_block) */
        for (i = 0; i < DAB_NTRK; i++)
            if (m->a < 0 || m->a == i) {
                float p = m->a < 0 ? sh_mvp[i] : m->f, d = m->a < 0 ? sh_mvd[i] : m->g;
                int s = m->a < 0 ? sh_mvs[i] : m->b;
                mvPan[i] = p == p ? clampf(p, -1.0f, 1.0f) : 0.0f;
                mvDep[i] = d == d ? clampf(d, 0.0f, 1.0f) : 0.0f;
                mvSpd[i] = (uint8_t)(s < 0 ? 0 : s >= DAB_CHOPS ? DAB_CHOPS - 1 : s);
                if (mvPan[i] != 0.0f || mvDep[i] != 0.0f)
                    mvOn = 1;
            }
        break;
    case M_HOLDMV:
        hold_move(m->a >> 8 & 15, m->a & 255, m->b, 0);
        if (m->f != 0.0f) st.hold_ver++;   /* (the last of them: the panel's lights may look again) */
        break;
    case M_ANS: {                       /* (0.28) ANSWER's settings (dabke_answer): a, the core | ANSWER << 4 | ARP RATE <<
                                         * 8; b, CHANCE | REVERSES << 7; f, REVERB AMT; g, CLOUD */
        int core = m->a & 7, mode = m->a >> 4 & 3, npb = m->a >> 8 & 15;
        if (core != AN.core) {          /* (another core: the keys held on the last one are not his here; 0.31: the
                                         * cloud's hold plays on as it was) */
            if (AN.on == DAB_ANS_ARP && an_hold_trk() < 0 && an_holds(AN.core & 7))
                an_lock(AN.core & 7);   /* (0.38, his 12-03 "I have put the answer on with track 3 and when changing
                                         * track the answer stops": ARP playing what REC holds on the track he leaves,
                                         * whichever came first, REC or ARP: it stays with it, a lock) */
            AN.core = (uint8_t)core;
            AN.nk = 0;
            if (an_hold_trk() < 0) AN.arun = 0;
        }
        if (!mode && AN.on) an_quiet();   /* (OFF: nothing waits; its notes let go, ringing out) */
        if (mode != DAB_ANS_ARP) AN.arun = 0;
        AN.on = (uint8_t)(mode > DAB_ANS_ARP ? DAB_ANS_OFF : mode);
        if (AN.on != DAB_ANS_ARP && AN.keep) {   /* (0.36: not ARP, nothing kept) */
            AN.keep = 0;
            an_unkept();
        }
        AN.npb = (uint8_t)(npb == 1 || npb == 2 || npb == 3 || npb == 4 || npb == 6 || npb == 8 ? npb : 2);
        AN.chance = clampf((float)(m->b & 127) * 0.01f, 0.0f, 1.0f);
        {
            float r = clampf((float)(m->b >> 7 & 127) * 0.01f, 0.0f, 1.0f);   /* (0.35: the answer's ATTACK) */
            if (r != AN.rev) {
                AN.rev = r;
                an_tone(0); an_tone(1); an_tone(2);
            }
        }
        AN.amt = m->f == m->f ? clampf(m->f, 0.0f, 1.0f) : 0.3f;
        AN.cloud = m->g == m->g ? clampf(m->g, 0.0f, 1.0f) : 0.7f;
        break;
    }
    case M_ANSD:                        /* (0.32) DELAY (dabke_answer_delay): a, 0 TOGETHER .. 3 WIDE */
        AN.dly = (uint8_t)(m->a & 3);
        AN.arun = 0;                    /* (ARP: from the clock's next points) */
        break;
    case M_ANSV:                        /* (0.28) an answer voice's sound and its gain (dabke_answer_voice): b, its
                                         * instrument | 256 for its own knobs (sh_an); (0.30) DAB_AN_OFF: OFF */
        if (m->a >= 0 && m->a < DAB_NANS) {
            int md = m->b & 255, j;
            if (md == DAB_AN_OFF) {     /* (0.30: it never plays; its sound kept as it was) */
                AN.model[m->a] = DAB_AN_OFF;
                break;
            }
            AN.model[m->a] = (uint8_t)(md < MD_COUNT ? md : MD_QANUN);
            AN.vg[m->a] = m->f == m->f ? clampf(m->f, 0.0f, 4.0f) : 1.0f;
            AN.plain[m->a] = (uint8_t)!(m->b & 256);
            for (j = 0; j < 7; j++) {   /* (in their ranges: a number that is none, its instrument's own) */
                static const float LO[7] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.001f, 0.01f}, HI[7] = {1.0f, 1.0f, 40.0f, 1.0f, 1.0f, 2.0f, 4.0f};
                float x = sh_an[m->a][j];
                AN.kn[m->a][j] = x == x ? clampf(x, LO[j], HI[j]) : MD_DEF[AN.model[m->a]][j];
            }
            an_tone(m->a);
        }
        break;
    default:                                                /* panic */
        for (i = 0; i < NV; i++) vo[i].used = 0;
        an_reset();                                         /* (0.28: ANSWER: nothing waits, no key held) */
        for (i = 0; i < DAB_NTRK; i++) AN.lko[i] = 0;      /* (0.38: no lock) */
        AN.lkept = 0;
        for (i = 0; i < 128; i++) lowerHeld[i] = 0;
        for (i = 0; i < DAB_NTRK; i++) for (k = 0; k < DAB_LOOP_N / 8; k++) kt[i].snd[k] = 0;
        drnV[0] = drnV[1] = -1;
        for (k = 0; k < NMAN; k++) for (i = 0; i < 4; i++) { keyDn[k][i] = 0; heldK[k][i] = 0; eatK[k][i] = 0; }
        for (i = 0; i < DAB_NTRK; i++) nOrd[i] = 0;
        for (i = 0; i < DAB_NTRK; i++) {   /* (each track's arpeggio: nothing in it, nothing sounding; its settings kept) */
            arp_t *a = &AR[i];
            for (k = 0; k < 4; k++) a->down[k] = a->held[k] = a->plain[k] = 0u;
            a->n = a->nDown = a->nSnd = 0; a->nkept = 0; a->played = 0; a->sync = 1;
            arp_tell(i);
        }
        if (recWait) { recTrk = -1; recWait = 0; }
        st.held_n = 0; st.hold = 0; frz = 0; st.frozen = 0; st.holds = 0;
        for (i = 0; i < DAB_NTRK; i++) st.fz_n[i] = 0;
        nLower = 0; nAcc = 0; bassNote = -1; holding = 0; one_reset(&leadO);
        for (i = 0; i < DAB_NTRK; i++) one_reset(&othO[i]);
        running = 0; st.running = 0; fadeDir = 0; droneG = 0.0f; chordRoot = -1; st.left_root = -1;
        snapArm = -1;
        trk_runs(0);
        break;
    }
}
/* (0.41) A message, as take() takes it, but for the keys' lean: on its tracks (eased off: the bend comes back on the same
 * tracks), and nothing else: no sound is made again for it (derive), as RAGA MEOW's M_PRESS; up to 0.40 every sound and
 * drum was, a message at a time (take, 0.40's, as it was: never given the lean now) */
static DAB41_CODE void take41(const msg_t *m)
{
    if (m->t != M_PAR || m->a != P_PRESSURE) {
        take(m);
        return;
    }
    if (m->b) pressTr = (uint8_t)m->b;
    par[P_PRESSURE] = m->f;
}

/* ------------------------------------------------- one note's share of a block --- */
/* (0.25) each core its own: the scratch, the tracks' lines a note adds into (the first core's are the mix's own, bus;
 * the second's added in after its job, bus2) and the noise's dice (the first core's the engine's own, seed: on one core
 * every sample as before; the second its own) */
static float vtmp[2][BS];
static float bus2[DAB_NTRK][BS];
static uint32_t seed2 = 0x1B873593u;
static uint32_t seedA[2] = {0x6C078965u, 0x5D588B65u};   /* (0.28) ANSWER's own noise, each core's: its notes never
                                         * take a number from his (their breath, their strings' picks his as without it) */
static inline __attribute__((always_inline)) float noise_c(int core)   /* (core: 0 or 1; 0.28: + 2, ANSWER's own) */
{
    uint32_t x = core & 2 ? seedA[core & 1] : core ? seed2 : seed;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    if (core & 2) seedA[core & 1] = x;
    else if (core) seed2 = x;
    else seed = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}
static C1_CODE float svf_f1(float fc)    /* (svf_f, in the second core's RAM too) */
{
    if (fc < 20.0f) fc = 20.0f;
    if (fc > 8800.0f) fc = 8800.0f;
    return 2.0f * c1_sinf(3.14159265f * fc / SR);
}
#define DIE_K 0.37f                     /* (a note the guard lets go: its level x this a block, -60 dB in some 5 ms) */
C1_INLINE const cn_t *an_of(const voice_t *v) { return &cn[(v->an - 1u) % AN_MAX]; }   /* (0.28: ANSWER's note's place
                                         * in its list: bounded, a misread on the second core reads in it) */
C1_INLINE int an_out(voice_t *v, const float *vt, int n, int core)   /* (0.28) ANSWER's note into the cloud's lines (this
                                         * core's), each side by its gain, along a line through the block (cn: an_block);
                                         * let go by the guard: faded out as any (DIE_K). 0: it has ended */
{
    const cn_t *c = an_of(v);
    float *L = anL[core & 1], *R = anR[core & 1], inN = 1.0f / (float)n, d0 = 1.0f, d1 = 1.0f, a, b, da, db;
    int i;
    if (v->die) {
        d0 = v->dg;
        d1 = d0 * DIE_K;
        v->dg = d1;
    }
    a = c->gl * d0; b = c->gr * d0;
    da = (c->gl1 * d1 - a) * inN; db = (c->gr1 * d1 - b) * inN;
    for (i = 0; i < n; i++) { L[i] += vt[i] * a; R[i] += vt[i] * b; a += da; b += db; }
    return !v->die || v->dg > 0.0003f;
}
static C1_CODE int render_voice(voice_t *v, int n, float vibS, int core)
{
    float *vt = vtmp[core & 1];
    const tone_t *t = v->m == R_ANS ? &TA[an_of(v)->vi % DAB_NANS + (an_of(v)->rv ? DAB_NANS : 0)] : &TT[v->tr & 7];
                                        /* (0.28: ANSWER's, its own sound) */
    int nc = v->m == R_ANS ? (core & 1) | 2 : core;   /* (0.28: its noise: ANSWER's own) */
    float inN = 1.0f / (float)n, g0 = v->g, g1, a0, da, pitch, pp0, f, dt, dt2, sec = (float)n / SR, lpF = t->lpF;
    uint32_t d1, d2, p1 = v->ph1, p2 = v->ph2;
    int lead = v->fam == SF_LEAD, bassv = v->fam == SF_BASS, plucked = MD_PLUCKED(v->model) && !bassv, i, live;
    int leant = v->m == R_KEY && (pressOn >> (v->tr & 7) & 1u);   /* a key's note on a track whose keys are leant on: the
                                         * pressure is its own (not a loop's notes, not another track's). (0.41: or easing
                                         * back, pressOn; up to 0.40 pressTr) */
    float s1 = v->s1, s2 = v->s2, s3 = v->s3, s4 = v->s4;
    /* the pitch: the key with its quarter tones, the glide, the ornament, vibrato and the bend */
    v->age += sec;
    if (v->gl != 0.0f) { v->gl -= v->gl * KT[v->tr & 7].glideK; if (v->gl < 0.002f && v->gl > -0.002f) v->gl = 0.0f; }
    pitch = v->base + v->gl;
    if (v->m != R_ANS) pitch += pitchS[v->tr & 7];   /* (0.28: ANSWER's in the maqam, no track's PITCH) */
    {
        float kb = key_pitch(v->n) + (float)v->oct + (lead ? KT[v->tr & 7].tune : K.tune);   /* (a key's tuning may change
                                         * while it sounds) */
        pitch += kb - v->base;
        v->base = kb;
    }
    if (lead) {                     /* (its track's own vibrato and bend range) */
        orn_block(v, n);
        if (v->age > KT[v->tr & 7].vibDelay) v->vamt += (1.0f - v->vamt) * 0.04f;
        pitch += v->oo + vibST[v->tr & 7] * v->vamt + bendST[v->tr & 7];
    } else if (!bassv && v->m != R_ANS) pitch += vibS * 0.35f;   /* (0.28: ANSWER's plain, no vibrato) */
    if (leant) pitch += lead ? pbendST[v->tr & 7] + vibPT[v->tr & 7] : pressG[v->tr & 7];
    f = 440.0f * c1_exp2f((pitch - 69.0f) * (1.0f / 12.0f));
    if (f > 16000.0f) f = 16000.0f;
    dt = f / SR; dt2 = dt * t->detB;
    if (!bassv && (v->model == MD_MIJWIZ || v->model == MD_ACCORDION || v->model == MD_LEAD || v->model == MD_STRINGS ||
                      v->model == MD_BRASS))
        dt *= t->detA;              /* (two of a size: the note between them; a weak second one stays above) */
    else dt2 = dt * t->detB * t->detB;
    d1 = (uint32_t)(dt * 4294967296.0f); d2 = (uint32_t)(dt2 * 4294967296.0f);
    /* the envelope */
    pp0 = v->pp;
    if (bassv) {                    /* the bass: plucked, holding at a part */
        if (v->gate) { g1 = g0 + (1.0f - g0) * K.bassAtk; v->pp = 0.45f + (v->pp - 0.45f) * K.bassDecN; }
        else g1 = g0 * K.bassRelN;
    } else if (plucked) {
        float rs = v->gate || v->m == R_ANS ? t->rings : (t->rings < 0.25f ? t->rings : 0.25f);   /* (0.28: ANSWER's
                                         * let go rings out its own ring, never damped) */
        g1 = g0 * c1_expf(-6.9f * sec / rs);
        v->kloss = c1_expf(-6.9f / (rs * f));
        if (v->gate && lead && tpar[v->tr & 7][S_PICKING] != 0.0f && v->m == R_KEY) {   /* tremolo picking: struck again
                                         * and again */
            if ((v->kpick -= n) <= 0) { v->kpick = (int32_t)(SR / clampf(tpar[v->tr & 7][S_ORNSPEED], 3.0f, 30.0f)); if (v->age > 0.01f) ks_pluck(v, v->vel * 0.7f); g1 = 1.0f; }
        }
    } else g1 = v->gate ? g0 + (1.0f - g0) * t->atkN : g0 * (v->m == R_BACK && backStyle != 1 ? K.stabRelN : t->relN);
    v->g = g1;
    live = g0 > 0.0003f || g1 > 0.0003f;
    if (!live) return v->gate;      /* (a string rung out while its key is held: kept, not worked) */
    float pa0 = 1.0f, pda = 0.0f;       /* (0.34) a plucked string's fade in by ATTACK, across the block */
    if (plucked && !bassv && t->atkW > 0.0f) {   /* (0.34, the owner's 12-02 "fix the attack on all instruments") ATTACK
                                         * on a plucked string: its sound fades in, rising while its key is down, held
                                         * when let go (its ring and release as ever); up to 0.33 nothing (its string's
                                         * sound never went through the envelope) */
        float w = t->atkW;
        pa0 = 1.0f - w + w * v->ag;
        if (v->gate)
            v->ag += (1.0f - v->ag) * t->atkN;
        pda = (1.0f - w + w * v->ag - pa0) * inN;
    }
    a0 = g0 * v->vel * t->gain; da = (g1 - g0) * v->vel * t->gain * inN;
    if (bassv) { a0 = g0 * pp0 * v->vel * t->gain; da = (g1 * v->pp - g0 * pp0) * v->vel * t->gain * inN; }
    if (leant && par[P_PRESS] == 4.0f) lpF = clampf(lpF * (1.0f + pressT[v->tr & 7] * 1.5f), 0.0f, t->lpTop);
    if (v->model == MD_BRASS && !bassv) {   /* the brass's filter opens as it starts */
        v->pp *= 0.94f;
        lpF = clampf(lpF * (1.0f + t->fenv * v->pp * (v->gate ? 1.0f : 0.0f)), 0.0f, t->lpTop);
    }
    if (bassv) {                    /* the bass's sounds */
        float bf = svf_f1(180.0f + 1400.0f * v->pp * v->pp);
        for (i = 0; i < n; i++) {
            float s;
            if (t->model == 0) s = sin_ph(p1) + 0.25f * sin_ph(p1 << 1);
            else if (t->model == 1) { s = saw_s(p1, dt); s2 += bf * s3; s4 = s - s2 - 0.9f * s3; s3 += bf * s4 + DN; s = s2; }
            else if (t->model == 3) {   /* woody: a triangle, round, a little of the filter */
                float ph = PHF(p1);
                s = (ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph) * 1.2f; s2 += bf * s3; s4 = s - s2 - 1.2f * s3; s3 += bf * s4 + DN; s = s2;
            } else if (t->model == 4) { /* picked: a narrow pulse through a ringing filter */
                s = pulse_s(p1, dt, 0.18f) * 1.4f; s2 += bf * s3; s4 = s - s2 - 0.45f * s3; s3 += bf * s4 + DN; s = s2 * 0.9f;
            }
            else { s = clip3(pulse_s(p1, dt, 0.5f) * 1.6f) * 0.8f; s2 += bf * s3; s4 = s - s2 - 0.7f * s3; s3 += bf * s4 + DN; s = s2 * 1.2f; }
            p1 += d1;
            vt[i] = s * a0; a0 += da;
        }
    } else if (plucked) {           /* a string: its loop, the pick's noise into it, the body, the buzz */
        float *buf = ksbuf[v->slot & (NV - 1)], L = 44100.0f / f - 0.5f, loss = v->kloss, amp = t->gain;   /* (its loop decays it) */
        float br = t->bright, bpF = t->bpF, bq = t->bpQ, bm = t->bpMix, dr = t->drive, dn = t->driveN;
        uint32_t w = v->kw & (KSN - 1u);   /* (bounded: the second core's reads, 0.25) */
        while (L > (float)(KSN - 4)) L *= 0.5f;
        if (L < 2.0f) L = 2.0f;
        v->klen = L;
        for (i = 0; i < n; i++) {
            float rp = (float)w - L, fr, y, x;
            uint32_t ri;
            if (rp < 0.0f) rp += (float)KSN;
            ri = (uint32_t)rp; fr = rp - (float)ri;
            y = buf[ri & (KSN - 1u)] * (1.0f - fr) + buf[(ri + 1u) & (KSN - 1u)] * fr;
            x = (y + v->kprev) * 0.5f * loss;
            v->kprev = y;
            if (v->kexc > 0) { v->kexc--; v->kexl += (noise_c(nc) * v->kexa - v->kexl) * br; x += v->kexl; }
            buf[w] = x + DN;
            w = (w + 1u) & (KSN - 1u);
            s1 += bpF * s2; s3 = y - s1 - bq * s2; s2 += bpF * s3 + DN;
            x = y + s2 * bm;
            x = clip3(x * dr) * dn;
            vt[i] = x * amp * pa0;
            pa0 += pda;
        }
        v->kw = w;
    } else {
        float lq = t->lpQ, bpF = t->bpF, bq = t->bpQ, bm = t->bpMix, dm = t->dryMix, dr = t->drive, dn = t->driveN, nz = t->noise, pw = t->pw;
        if (v->model == MD_NEY) bpF = svf_f1(f * 2.0f);
        switch (v->model) {
        case MD_MIJWIZ:
        case MD_ACCORDION:
        case MD_VIOLIN:
        case MD_ZURNA:
            for (i = 0; i < n; i++) {
                float s, h;
                if (v->model == MD_MIJWIZ || v->model == MD_ACCORDION) s = (pulse_s(p1, dt, pw) + pulse_s(p2, dt2, pw)) * 0.5f;
                else s = saw_s(p1, dt) + (v->model == MD_ZURNA ? 0.35f : 0.3f) * saw_s(p2, dt2);
                p1 += d1; p2 += d2;
                if (nz != 0.0f) s += nz * noise_c(nc);
                s1 += bpF * s2; h = s - s1 - bq * s2; s2 += bpF * h + DN;
                s = s * dm + s2 * bm;
                s = clip3(s * dr) * dn;
                s3 += lpF * s4; h = s - s3 - lq * s4; s4 += lpF * h + DN;
                vt[i] = s3 * a0; a0 += da;
            }
            break;
        case MD_NEY:
            for (i = 0; i < n; i++) {
                float s = sin_ph(p1) + 0.12f * sin_ph(p1 << 1) + 0.05f * sin_ph(p1 * 3u), h, b = noise_c(nc);
                p1 += d1;
                s1 += bpF * s2; h = b - s1 - bq * s2; s2 += bpF * h + DN;   /* breath, tuned to the note */
                s += s2 * nz * 0.6f + b * nz * 0.04f;
                s3 += lpF * s4; h = s - s3 - lq * s4; s4 += lpF * h + DN;
                vt[i] = s3 * a0; a0 += da;
            }
            break;
        case MD_ORGAN:
            for (i = 0; i < n; i++) {
                float s = sin_ph(p1) + 0.55f * sin_ph(p1 << 1) + 0.3f * sin_ph(p1 * 3u) + 0.15f * sin_ph(p1 << 2);
                p1 += d1;
                if (dr > 1.05f) s = clip3(s * 0.5f * dr) * dn * 2.0f;
                vt[i] = s * a0; a0 += da;
            }
            break;
        case MD_SQUARE:
            for (i = 0; i < n; i++) {
                float s = pulse_s(p1, dt, pw) + 0.25f * pulse_s(p2, dt2, pw), h;
                p1 += d1; p2 += d2;
                s = clip3(s * dr * 0.7f) * dn;
                s3 += lpF * s4; h = s - s3 - lq * s4; s4 += lpF * h + DN;
                vt[i] = s3 * a0; a0 += da;
            }
            break;
        default:                    /* keyboard lead, strings, brass: two saws through the low-pass */
            for (i = 0; i < n; i++) {
                float s = saw_s(p1, dt) + 0.8f * saw_s(p2, dt2), h;
                p1 += d1; p2 += d2;
                if (nz != 0.0f) s += nz * noise_c(nc);
                if (dr > 1.05f) s = clip3(s * 0.6f * dr) * dn;
                s3 += lpF * s4; h = s - s3 - lq * s4; s4 += lpF * h + DN;
                vt[i] = s3 * a0; a0 += da;
            }
            break;
        }
    }
    v->ph1 = p1; v->ph2 = p2;
    v->s1 = s1; v->s2 = s2; v->s3 = s3; v->s4 = s4;
    if (v->m == R_ANS) return an_out(v, vt, n, core);   /* (0.28: ANSWER's: into the cloud's lines) */
    {
        float *o = core ? bus2[v->tr & 7] : bus[v->tr & 7];
        if (v->die) {               /* (0.25) the guard let it go: faded out in some 5 ms (never a click), then it ends */
            float a = v->dg, d = a * (DIE_K - 1.0f) * inN;
            for (i = 0; i < n; i++) { o[i] += vt[i] * a; a += d; }
            v->dg *= DIE_K;
            if (!(v->dg > 0.0003f)) return 0;
        } else
            for (i = 0; i < n; i++) o[i] += vt[i];
    }
    return 1;
}

static int8_t drnV[2] = {-1, -1};       /* the drone line's notes as voices (its track's sound not the drone's) */
static void drone_block(int n, float vibS)
{
    float target = 0.0f, g0 = droneG, dg, f, dt, f2 = 0.0f, dt2 = 0.0f, lpF = TD.lpF, lq = TD.lpQ, bpF = TD.bpF, bq = TD.bpQ;
    int mode = (int)par[P_DRONEMODE], i, pc, k;
    uint32_t d1, d2 = 0, p1 = DR.ph1, p2 = DR.ph2;
    float s1 = DR.s1, s2 = DR.s2, s3 = DR.s3, s4 = DR.s4, base;
    const uint32_t *kd = keyDn[PART_DRONE], *hd = heldK[PART_DRONE];
    if ((kd[0] | kd[1] | kd[2] | kd[3] | hd[0] | hd[1] | hd[2] | hd[3]) != 0u)
        droneIdle = 0;                  /* (its own keys, down or held: it sounds, switched off or not) */
    else if (droneIdle < 0x7FFFFFFFu) droneIdle += (uint32_t)n;
    if (!mode && droneIdle < (uint32_t)(SR * 0.6f)) mode = 1;
    if (mode) {                     /* it sounds while the lead plays (and 0.6 s after), or the rhythm runs */
        int on = running || leadIdle < (uint32_t)(SR * 0.6f) || (accOn && nLower > 0) || droneIdle < (uint32_t)(SR * 0.6f);
        target = on ? 1.0f : 0.0f;
    }
    if (tfam[PART_DRONE] != SF_DRONE) { /* another sound on its track: the line played as that sound's notes (a drum
                                         * sound: none) */
        int want[2] = {-1, -1};
        droneG = 0.0f;
        if (target > 0.0f && !SF_DRUM(tfam[PART_DRONE])) {
            pc = droneNote >= 0 ? droneNote % 12 : mode == 3 && st.left_root >= 0 ? st.left_root : (int)par[P_ROOT];
            want[0] = 36 + pc + ((int)par[P_DRONEOCT] ? 12 : 0);
            if (mode == 2) want[1] = want[0] + 7;
        }
        for (k = 0; k < 2; k++)
            if (drnV[k] != want[k]) {
                if (drnV[k] >= 0) release(R_DRN, PART_DRONE, drnV[k]);
                if (want[k] >= 0) start(R_DRN, PART_DRONE, want[k], 90);
                drnV[k] = (int8_t)want[k];
            }
        return;
    }
    if (drnV[0] >= 0 || drnV[1] >= 0) {   /* (back to the drone's own sound: its notes as voices end) */
        for (k = 0; k < 2; k++) if (drnV[k] >= 0) release(R_DRN, PART_DRONE, drnV[k]);
        drnV[0] = drnV[1] = -1;
    }
    droneG += (target - droneG) * (target > droneG ? 0.012f : 0.008f);
    if (droneG < 0.0002f && target == 0.0f) { droneG = 0.0f; return; }
    dg = (droneG - g0) / (float)n;
    pc = droneNote >= 0 ? droneNote % 12 : mode == 3 && st.left_root >= 0 ? st.left_root : (int)par[P_ROOT];   /* (its track's
                                         * note, the left key's, or the maqam's tonic) */
    base = 36.0f + (float)pc + ((int)par[P_DRONEOCT] ? 12.0f : 0.0f) + pitchS[PART_DRONE];
    f = 440.0f * fm_exp2f((base + (float)ntune[pc % 12] * 0.01f + K.tune - 69.0f + vibS * 0.1f) * (1.0f / 12.0f));
    dt = f / SR; d1 = (uint32_t)(dt * 4294967296.0f);
    if (mode == 2) {                /* and its fifth (the maqam's fifth key, as tuned) */
        k = (pc + 7) % 12;
        f2 = 440.0f * fm_exp2f((base + 7.0f + (float)ntune[k] * 0.01f + K.tune - 69.0f) * (1.0f / 12.0f));
        dt2 = f2 / SR; d2 = (uint32_t)(dt2 * 4294967296.0f);
    }
    switch (TD.model) {                 /* each sound its own loop: no choice made a sample at a time */
    case MD_ORGAN:
        for (i = 0; i < n; i++) {
            float s = sin_ph(p1) + 0.5f * sin_ph(p1 << 1) + (d2 ? 0.7f * sin_ph(p2) : 0.0f);
            p1 += d1; p2 += d2;
            bus[PART_DRONE][i] += s * (g0 + dg * (float)i) * 0.27f;   /* (each sound's level: as loud as the reed's) */
        }
        break;
    case MD_STRINGS:
    case MD_BRASS:                      /* saws through the low-pass (brass: brighter, a little rise at its corner) */
        for (i = 0; i < n; i++) {
            float s = saw_s(p1, dt) + (d2 ? 0.7f * saw_s(p2, dt2) : 0.0f), h;
            s3 += lpF * s4; h = s - s3 - lq * s4; s4 += lpF * h + DN;
            p1 += d1; p2 += d2;
            bus[PART_DRONE][i] += s3 * (g0 + dg * (float)i) * (TD.model == MD_BRASS ? 0.36f : 0.35f);
        }
        break;
    case MD_VIOLIN:
    case MD_ACCORDION:                  /* a saw (bowed) or a narrow pulse (the reeds), its body, the low-pass */
        for (i = 0; i < n; i++) {
            float s = TD.model == MD_VIOLIN ? saw_s(p1, dt) + (d2 ? 0.7f * saw_s(p2, dt2) : 0.0f)
                                            : pulse_s(p1, dt, TD.pw) + (d2 ? 0.7f * pulse_s(p2, dt2, TD.pw) : 0.0f), h;
            s1 += bpF * s2; h = s - s1 - bq * s2; s2 += bpF * h + DN;
            s = s * TD.dryMix + s2 * TD.bpMix;
            s3 += lpF * s4; h = s - s3 - lq * s4; s4 += lpF * h + DN;
            p1 += d1; p2 += d2;
            bus[PART_DRONE][i] += s3 * (g0 + dg * (float)i) * (TD.model == MD_VIOLIN ? 0.45f : 0.30f);
        }
        break;
    case MD_NEY: {                      /* a pure tone and its breath, the breath tuned to the note */
        float nf = svf_f(f), nz = TD.noise * 0.6f;
        for (i = 0; i < n; i++) {
            float s = sin_ph(p1) + (d2 ? 0.7f * sin_ph(p2) : 0.0f), h, b = noise();
            s1 += nf * s2; h = b - s1 - 0.12f * s2; s2 += nf * h + DN;
            s += s2 * nz;
            p1 += d1; p2 += d2;
            bus[PART_DRONE][i] += s * (g0 + dg * (float)i) * 0.30f;
        }
        break;
    }
    default:                            /* the reed: the arghul's long pipe */
        for (i = 0; i < n; i++) {
            float s = pulse_s(p1, dt, 0.46f) + (d2 ? 0.7f * pulse_s(p2, dt2, 0.46f) : 0.0f), h;
            s1 += bpF * s2; h = s - s1 - bq * s2; s2 += bpF * h + DN;
            s = clip3((s * 0.5f + s2 * 1.2f) * TD.drive) * TD.driveN;
            s3 += lpF * s4; h = s - s3 - lq * s4; s4 += lpF * h + DN;
            p1 += d1; p2 += d2;
            bus[PART_DRONE][i] += s3 * (g0 + dg * (float)i) * 0.35f;
        }
        break;
    }
    DR.ph1 = p1; DR.ph2 = p2; DR.s1 = s1; DR.s2 = s2; DR.s3 = s3; DR.s4 = s4;
}

/* reads a delay line of a power-of-two length, `d` samples back, between two points */
static inline float tap(const float *b, uint32_t w, uint32_t mask, float d)
{
    float rp = (float)w - d + (float)(mask + 1u) * 4.0f;
    uint32_t ri = (uint32_t)rp;
    float fr = rp - (float)ri;
    return b[ri & mask] * (1.0f - fr) + b[(ri + 1u) & mask] * fr;
}

#ifdef PLAT_HOST
static double hostTE[DAB_NTRK];         /* (0.28, the tests: each track's energy into the mix, post_chain) */
#endif
static float volS[DAB_NTRK], sndS[DAB_NTRK], rsndS[DAB_NTRK];   /* each track's volume and shares of the delay and the
                                         * reverb as the last block mixed them */
enum { EQ_LSH, EQ_PEAK, EQ_HSH };
static void bq_eq(bq_t *f, int type, float hz, float db)   /* a shelf (slope 1) or a wide bell, db at hz (RBJ's, q 0.7071) */
{
    float w = TWO_PI * hz / SR, c = fm_cosf(w), sn = fm_sinf(w), al = sn / (2.0f * 0.7071f);
    float A = fm_exp2f(db * (0.166096405f * 0.5f)), a0, b0, b1, b2, a1, a2;
    if (type == EQ_LSH) {
        float r = 2.0f * fm_sqrtf(A) * al, p = A + 1.0f, m = A - 1.0f;
        b0 = A * (p - m * c + r); b1 = 2.0f * A * (m - p * c); b2 = A * (p - m * c - r);
        a0 = p + m * c + r; a1 = -2.0f * (m + p * c); a2 = p + m * c - r;
    } else if (type == EQ_HSH) {
        float r = 2.0f * fm_sqrtf(A) * al, p = A + 1.0f, m = A - 1.0f;
        b0 = A * (p + m * c + r); b1 = -2.0f * A * (m + p * c); b2 = A * (p + m * c - r);
        a0 = p - m * c + r; a1 = 2.0f * (m - p * c); a2 = p - m * c - r;
    } else {
        b0 = 1.0f + al * A; b1 = -2.0f * c; b2 = 1.0f - al * A; a0 = 1.0f + al / A; a1 = -2.0f * c; a2 = 1.0f - al / A;
    }
    a0 = 1.0f / a0;
    f->b0 = b0 * a0; f->b1 = b1 * a0; f->b2 = b2 * a0; f->a1 = a1 * a0; f->a2 = a2 * a0;
}
static void eq_block(void)              /* the MASTER EQ for this block: each gain gliding to its knob (-24, OFF: 40 dB
                                         * down, that band out), its filters set again while one moves; all flat: out */
{
    static const uint8_t EQK[3] = {EQ_LSH, EQ_PEAK, EQ_HSH};
    static const float EQHZ[3] = {250.0f, 1000.0f, 3500.0f};
    int k, on = 0;
    if (!eqSet) {
        for (k = 0; k < 6; k++) bq_eq(&eqf[k], EQK[k % 3], EQHZ[k % 3], 0.0f);
        eqSet = 1;
    }
    for (k = 0; k < 3; k++) {
        float t = clampf(eqT[k], -24.0f, 12.0f), g = eqDb[k];
        if (t <= -23.5f) t = -40.0f;
        if (g != t) {
            g += (t - g) * 0.06f;
            if (g - t < 0.01f && t - g < 0.01f) g = t;
            eqDb[k] = g;
            bq_eq(&eqf[k], EQK[k], EQHZ[k], g);
            eqf[k + 3].b0 = eqf[k].b0; eqf[k + 3].b1 = eqf[k].b1; eqf[k + 3].b2 = eqf[k].b2;
            eqf[k + 3].a1 = eqf[k].a1; eqf[k + 3].a2 = eqf[k].a2;
        }
        if (g != 0.0f) on |= 1 << k;
        else if (eqOn >> k & 1u)        /* (that band flat again: out, its filters at rest; at 0 dB a band passes the sound
                                         * as it is, so it comes back in from rest without a step) */
            eqf[k].z1 = eqf[k].z2 = eqf[k + 3].z1 = eqf[k + 3].z2 = 0.0f;
    }
    eqOn = (uint8_t)on;
}
/* Each part's MID (0.25; the owner, 12-01: the MIDImix's third layer, "EQ HIGH, MID, LOW"): a wide bell at 1 kHz, the
 * MASTER EQ's middle (bq_eq's, q 0.7071), its knob -1 .. 1 as 12 dB less .. 12 dB more; after its LOW, before its HIGH
 * and DRIVE. Its gain glides (as its HIGH does: some 4 ms), its filter set again while it moves; flat, it is out and its
 * memory empty (at 0 dB the bell passes the sound as it is: nothing steps); the MIXER's FX takes it out with the rest */
static bq_t midF[DAB_NPART];
static float midDb[DAB_NPART];          /* its gain as it sounds now (gliding), dB */
static float mid_db(int k)              /* as its knob and the MIXER's FX say */
{
    return fxOff >> k & 1u ? 0.0f : clampf(par[P_MIDEQ + k], -1.0f, 1.0f) * 12.0f;
}
static void mid_glide(int k, float to, int at_once)
{
    float g = midDb[k];
    if (g == to) return;
    g = at_once ? to : g + (to - g) * INS_GL;
    if (fm_fabsf(to - g) < 0.01f) g = to;
    midDb[k] = g;
    if (g != 0.0f) bq_eq(&midF[k], EQ_PEAK, 1000.0f, g);
}
static void mid_block(int k, float *x, int n)
{
    int i;
    mid_glide(k, mid_db(k), 0);
    if (midDb[k] == 0.0f) { midF[k].z1 = midF[k].z2 = 0.0f; return; }
    for (i = 0; i < n; i++) x[i] = bq_run(&midF[k], x[i]);
}
static void mid_quiet(int k)            /* (a silent block of its part: there at once, its memory empty) */
{
    mid_glide(k, mid_db(k), 1);
    midF[k].z1 = midF[k].z2 = 0.0f;
}
static float ins_ht(int k)              /* track k's HIGH as its knob and the MIXER's FX say: its gain less 1 */
{
    float v = fxOff >> k & 1u ? 0.0f : par[P_HIGHEQ + k];
    return v < 0.0f ? clampf(v, -1.0f, 0.0f) * 0.95f : clampf(v, 0.0f, 1.0f) * 2.2f;
}
static float ins_dt(int k)              /* its DRIVE (out with the MIXER's FX, and while the load's guard has the effects
                                         * resting, as the chorus) */
{
    return (fxOff >> k & 1u) || lite ? 0.0f : clampf(par[P_TDRIVE + k], 0.0f, 1.0f);
}
static void ins_quiet(ins_t *f, float ht, float dt)   /* (a silent block of its part: its glides there, its memory
                                         * emptying as it would) */
{
    f->gh = ht;
    f->drv = dt;
    f->hi = f->band = f->band2 = 0.0f;
    f->dc = fm_fabsf(f->dc) < 1e-9f ? 0.0f : f->dc * 0.935f;   /* (32 samples of its 0.0021 a sample; then none, no
                                         * subnormal numbers: see bq_run) */
    if (dt == 0.0f)
        ins_rest(f);
}
/* (0.27) MOVE (dabke.h), each block while any of it is at work (mvOn; else none of this runs): the chop's clock, each
 * track's CHOP gain and its PAN's two gains for this block. The chop: DEPTH down on the second half of each pulse,
 * SPEED pulses a beat, counted from the rhythm's bar (stopped: its own clock at the tempo, on from where it was); each
 * edge a line of 4 blocks at most (CHOP_RAMP a block: some 3 ms, no click), started CHOP_LA blocks early so that a
 * pulse is up as its beat comes (the mix then eases a volume's move over a block or two, as it does a fader's); looking
 * that far ahead past the bar's end, the next bar's start (a bar of 7/8 ends on half a pulse, up into the next bar's
 * first). The gain is folded into the track's volume, so its sends and its own CHORUS dip with it, and the MIXER's bar
 * shows it. The PAN glides (some 3 ms) and gives two gains: the middle cos(p pi / 4) and the side -sin(p pi / 4) (left
 * = middle + side, right = middle - side: the two sides' power 2, as at the centre, wherever it is; at the centre
 * exactly 1 and 0). Returns MV_PANS while a PAN is at work (the mix's side lines and the spread sounds' balances:
 * post_chain), MV_CHOPS while a chop is */
#define CHOP_RAMP 0.25f                 /* (a chop's gain: at most this far in a block of BS samples) */
#define CHOP_LA 5.0f                    /* (its pulses this many blocks early) */
#define MV_PANS 1
#define MV_CHOPS 2
#define MV_U_CHOP 3                     /* (its cost in units, base_units: a sounding track chopped (its volume along a line
                                         * through its edges), one panned (its side line), the mix out with a PAN (its side
                                         * lines and balances): measured on the host, a busy jam, six tracks sounding, all
                                         * chopped +18 units (+5 %), all panned +17 (+5 %), both +28 (+8.5 %); none: 0) */
#define MV_U_PAN 1
#define MV_U_OUT 8
static const uint8_t CHOP_RATE[DAB_CHOPS] = {1, 2, 3, 4, 6, 8};   /* (pulses a beat: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32) */
static int move_block(int n)
{
    int k, out = 0, rest = 1;
    for (k = 0; k < DAB_NTRK; k++)
        if (mvDep[k] > 0.0f || chopG[k] != 1.0f)
            out = MV_CHOPS;
    if (out) {
        uint32_t la;
        float step = CHOP_RAMP * (float)n * (1.0f / (float)BS);
        if (running)                    /* (the rhythm's clock: its bar's start on) */
            chopT = beatFix - chopBar;
        else {                          /* (its own: at the tempo, on from where it is) */
            uint32_t whole;
            chopAcc += par[P_TEMPO] / 60.0f / SR * (float)n * (float)BEAT;
            whole = (uint32_t)chopAcc;
            chopT += whole;
            chopAcc -= (float)whole;
        }
        la = chopT + (uint32_t)(par[P_TEMPO] / 60.0f / SR * (float)BS * (float)BEAT * CHOP_LA);
        if (running) {                  /* (looking ahead past the bar's end: the next bar's start, a pulse's start; a bar
                                         * not whole beats long, 7/8, ends on half a pulse) */
            uint32_t bl = (uint32_t)glen[0] * BEAT / (uint32_t)(gdiv[0] ? gdiv[0] : 4);
            if (bl && la >= bl)
                la -= bl;
        }
        for (k = 0; k < DAB_NTRK; k++) {
            float to = 1.0f, g = chopG[k];
            if (mvDep[k] > 0.0f && ((la * CHOP_RATE[mvSpd[k] % DAB_CHOPS]) & (BEAT - 1u)) >= BEAT / 2u)
                to = 1.0f - mvDep[k];  /* (a pulse's second half: down by DEPTH) */
            g = g < to ? (to - g > step ? g + step : to) : (g - to > step ? g - step : to);
            chopG[k] = g;
            if (g != 1.0f || mvDep[k] > 0.0f)
                rest = 0;
        }
    }
    for (k = 0; k < DAB_NTRK; k++) {
        float p = panS[k], to = mvPan[k];
        if (p != to) {
            p += (to - p) * 0.25f;
            if (p - to < 0.0005f && to - p < 0.0005f)
                p = to;
            panS[k] = p;
        }
        if (p == 0.0f) {
            panMt[k] = 1.0f;
            panSt[k] = 0.0f;
        } else {
            float a = p * 0.785398163f;
            panMt[k] = fm_cosf(a);
            panSt[k] = -fm_sinf(a);
        }
        if (p != 0.0f || to != 0.0f || panMm[k] != 1.0f || panSs[k] != 0.0f)
            out |= MV_PANS;
    }
    if (balE0 != 0.0f || balP0 != 0.0f || balB0 != 0.0f)
        out |= MV_PANS;
    if (out & MV_PANS)
        rest = 0;
    mvOn = (uint8_t)!rest;
    return out;
}
static float bal_glide(float b, float to)   /* (0.27) a spread sound's balance a block: a quarter of the way, landing */
{
    to = clampf(to, -1.0f, 1.0f);
    b += (to - b) * 0.25f;
    return b - to < 0.0005f && to - b < 0.0005f ? to : b;
}
static void post_chain(int32_t *lr, int n, float gain, int lowAny, uint32_t busOn)
{
    float vol[DAB_NTRK], snd[DAB_NTRK], rsnd[DAB_NTRK], cho[DAB_NTRK], sq_sum = 0.0f, dq_sum = 0.0f, lsum = 0.0f, lvl, mg, dmg;
    float gd = par[P_DRUMS] * 0.34f * fadeG;   /* (the drums all together; the bass with them in a fade) */
    uint8_t act[DAB_NTRK], grp[DAB_NTRK];
    int on[DAB_NTRK], nact2 = 0, drumAny, choInP = 0, choInB = 0, choRunP, choRunB;
    float hissAmt = par[P_HISS] * 0.012f, pa = par[P_PA];
    int brightOn = par[P_BRIGHT] < 0.999f, driveOn = par[P_DRIVE] > 0.001f, chorusOn = par[P_CHORUS] > 0.001f && !lite, ensOn;
    int wowOn = par[P_WOW] > 0.001f, ageOn = par[P_AGE] > 0.001f, paOn = pa > 0.001f;
    int echoOn = par[P_ECHO] > 0.001f, revOn = par[P_REVERB] > 0.001f, i, k;
    int mv = mvOn ? move_block(n) : 0;   /* (0.27: MOVE at work this block, MV_PANS, MV_CHOPS; 0: none of it) */
    float wE = 0.0f, wES = 0.0f, wP = 0.0f, wPS = 0.0f, wB = 0.0f, wBS = 0.0f;   /* (its spread sounds' weights: below) */
    float bE = 0.0f, dbE = 0.0f, bP = 0.0f, dbP = 0.0f, bB = 0.0f, dbB = 0.0f;   /* (and their balances: dabke_out.h) */
    if (lowAny) ensLive = 2048;
    else if (ensLive > 0) ensLive -= n;
    for (k = 0; k < DAB_NTRK; k++) {     /* the mixer: which tracks' filters run this block */
        if (busOn >> k & 1u) partLive[k] = partLive[k] > 4096 ? partLive[k] : 4096;
        if (partLive[k] > 0) partLive[k] -= n;
        on[k] = partLive[k] > 0 && (sp[k].mode || sp[k].want || sp[k].g != 0.0f || sp[k].gS != 0.0f);
        if (partLive[k] <= 0) { partLive[k] = 0; strip_settle(&sp[k]); }
    }
    /* the drums, each into the track it was hit from, the kit's tone over each track's */
    drumAny = drumLive > 0;
    if (dLate) {                        /* (0.40) a block late: the block before's drums, made by the job this block (its
                                         * lines, dl), into the tracks they went out on; the drum tracks that block mixed
                                         * (0.39's rule, at that block) with the kit's tone, as 0.39 mixed them there. Then
                                         * this block's record for the next block's job: what its drums read as it leaves
                                         * them, its samples, where in the noise their draws begin (the noise taken past
                                         * them here: the draws after them are 0.39's) */
        djob_t *J = &DJ[djF & 1u];
        int m = drumAny ? (n < drumLive ? n : (int)drumLive) : 0;
        if (dlNew) {
            const djob_t *P = &DJ[djRun & 1u];
            uint32_t wm = 0u;
            for (k = 0; k < DAB_NDRUM; k++) wm |= 1u << (P->tr[k] & 7u);
            for (k = 0; k < DAB_NTRK; k++) if (wm >> k & 1u) for (i = 0; i < n; i++) bus[k][i] += dl[k][i];
            for (k = 0; k < DAB_NTRK; k++)
                if (P->mix >> k & 1u) {
                    float *x = bus[k], lp = dlpT[k];
                    busOn |= 1u << k;
                    if (K.tone < 1.0f) {
                        for (i = 0; i < n; i++) { lp += K.tone * (x[i] - lp) + DN; x[i] = lp; }
                        dlpT[k] = lp;
                    }
                }
            dlNew = 0;
        }
        J->m = m;
        if (m) {
            for (k = 0; k < DAB_NDRUM; k++) { J->d[k] = K.d[k]; J->dt[k] = K.dt[k]; J->tr[k] = dtr[k]; }
            J->kclick = K.kclick;
            J->cb[0] = fClapS.b0; J->cb[1] = fClapS.b1; J->cb[2] = fClapS.b2; J->cb[3] = fClapS.a1; J->cb[4] = fClapS.a2;
            J->sd = seed;
            for (i = 0; i < m; i++) (void)noise();
            drumLive -= m;
            J->mix = 0;
            for (k = 0; k < DAB_NTRK; k++) if (partLive[k] > 0 && SF_DRUM(tfam[k])) J->mix |= (uint8_t)(1u << k);
        }
        djRun = djF & 1u;
        djF = (uint8_t)(djRun ^ 1u);
        DJ[djF].qm = 0;
        DJ[djF].m = 0;
    } else if (drumAny) {
        int m = n < drumLive ? n : (int)drumLive;
        PLAT_FAR(drums_blk)(bus, m, K.dt, K.d, K.kclick, dtr, &seed);   /* (0.40: 0.39's drums(i), the block's
                                         * samples; its code in RAM, the job's) */
        drumLive -= m;
        for (k = 0; k < DAB_NTRK; k++)   /* (each drum track: the kit's tone; the drums' volume: with its own, below) */
            if (partLive[k] > 0 && SF_DRUM(tfam[k])) {
                float *x = bus[k], lp = dlpT[k];
                busOn |= 1u << k;
                if (K.tone < 1.0f) {
                    for (i = 0; i < n; i++) { lp += K.tone * (x[i] - lp) + DN; x[i] = lp; }
                    dlpT[k] = lp;
                }
            }
    }
    /* each track: a bass sound's tone, its LOW, HIGH, DRIVE and filter, its volume and share of the effects; where it
     * joins the mix by its family (the lead's and the drone's through the chorus and drive, the left hand's through its
     * ensemble, the bass and the drums after them) */
    for (k = 0; k < DAB_NTRK; k++) {
        int f = tfam[k];
        vol[k] = muteM >> k & 1u ? 0.0f : par[PART_VOL[k]] * (f == SF_BASS ? fadeG : f == SF_DRONE && k == PART_DRONE ? droneLvl
                                                              : SF_DRUM(f) ? gd : 1.0f);
        if ((mv & MV_CHOPS) && chopG[k] != 1.0f)   /* (0.27: its CHOP, in its volume: its sends and CHORUS dip with it) */
            vol[k] *= chopG[k];
        snd[k] = vol[k] * par[P_SEND + k] * (f == SF_LEFT ? 1.1f : 1.0f);
        rsnd[k] = vol[k] * par[P_RSEND + k] * (f == SF_LEFT ? 1.1f : 1.0f);
        cho[k] = SF_DRUM(f) ? 0.0f : choT[k];   /* (its CHORUS: a note sound's) */
        if (fxOff >> k & 1u) snd[k] = rsnd[k] = cho[k] = 0.0f;   /* (the MIXER's FX out: no sends, no chorus, each kept
                                         * as set) */
        if (!(busOn >> k & 1u)) {       /* (silent: its next sound begins at its volume as it is then) */
            if (f == SF_BASS && fBassT[k].z1 != 0.0f) fBassT[k].z1 = fBassT[k].z2 = 0.0f;
            if (ins_on(&INS[k], ins_ht(k), ins_dt(k)) || INS[k].dc != 0.0f) ins_quiet(&INS[k], ins_ht(k), ins_dt(k));
            if (midDb[k] != mid_db(k) || midF[k].z1 != 0.0f) mid_quiet(k);
            volS[k] = vol[k]; sndS[k] = snd[k]; rsndS[k] = rsnd[k]; choS[k] = cho[k];
            if (mv & MV_PANS) { panMm[k] = panMt[k]; panSs[k] = panSt[k]; }   /* (0.27: its PAN too) */
            st.tlevel[k] *= 0.995f;
            if (st.tlevel[k] < 1e-5f) st.tlevel[k] = 0.0f;
            continue;
        }
        if (f == SF_BASS) for (i = 0; i < n; i++) bus[k][i] = bq_run(&fBassT[k], bus[k][i] * 0.6f);
        if (on[k]) strip_low(&sp[k], bus[k], n);
        if (midDb[k] != 0.0f || mid_db(k) != 0.0f) mid_block(k, bus[k], n);   /* (its MID, 0.25) */
        ins_block(&INS[k], ins_ht(k), ins_dt(k), SF_DRUM(f) ? INS_REF_DRUM : INS_REF_NOTE, bus[k], n);
        if (on[k]) strip_filt(&sp[k], bus[k], n);
        grp[k] = (uint8_t)(f == SF_LEFT ? 1 : f == SF_BASS || SF_DRUM(f) ? 2 : 0);
        act[nact2++] = (uint8_t)k;
    }
    for (i = 0; i < n; i++) gm[0][i] = gm[1][i] = gm[2][i] = gm[3][i] = gm[4][i] = gm[5][i] = gm[6][i] = 0.0f;
    if (mv & MV_PANS)                    /* (0.27: the pan's side lines, the lead's and the left hand's, the bass's and the
                                          * drums') */
        for (i = 0; i < n; i++) gm[7][i] = gm[8][i] = 0.0f;
    for (k = 0; k < nact2; k++) {        /* the tracks into their places in the mix, and the effects' shares */
        int t = act[k];
        const float *x = bus[t];
        float *o = gm[grp[t]], *e = gm[3], *r = gm[4], v = vol[t], e2 = snd[t], r2 = rsnd[t], v0 = volS[t], e0 = sndS[t];
        float *cb = gm[grp[t] == 2 ? 6 : 5], r0 = rsndS[t], c2 = cho[t], c0 = choS[t], pk = 0.0f;
        if (!(busWas >> t & 1u)) { v0 = v; e0 = e2; r0 = r2; c0 = c2; }
        if (c0 > 0.0f || c2 > 0.0f) {    /* (its CHORUS: that much into a chorus of its own, a quarter of it out of its dry
                                          * sound, as the CHORUS pedal does) */
            if (grp[t] == 2) choInB = 1;
            else choInP = 1;
        }
        if ((mv & MV_PANS) && (panMt[t] != 1.0f || panSt[t] != 0.0f || panMm[t] != 1.0f || panSs[t] != 0.0f)) {
            /* (0.27) its PAN at work: its dry sound into its place by the middle gain and into the side line by the side
             * gain (the left hand's at half, as its dry sound joins the mix: its ensemble's balance below), its own
             * CHORUS by the middle (that line's balance below), its sends as ever; each gain along a line through the
             * block, its volume and shares half the way as below when they moved */
            float m0 = panMm[t], s0 = panSs[t], m1 = panMt[t], s1 = panSt[t], dm, ds, sk = grp[t] == 1 ? 0.5f : 1.0f;
            float *sd = gm[grp[t] == 2 ? 8 : 7], v1 = v, e1 = e2, r1 = r2, c1 = c2, dv, de, dr, dc;
            if (!(busWas >> t & 1u)) { m0 = m1; s0 = s1; }
            if (v0 == v && e0 == e2 && r0 == r2 && c0 == c2 && m0 == m1 && s0 == s1) {   /* (nothing moving: as the
                                          * still case below, the side line one more: the PAN's cost a line a sample) */
                float vd = v * (1.0f - 0.25f * c2), vm = vd * m1, vs = vd * s1 * sk;
                if (tfam[t] == SF_LEAD)
                    for (i = 0; i < n; i++) { float q = x[i] * v; o[i] += x[i] * vm; sd[i] += x[i] * vs; lsum += q * q; }
                else
                    for (i = 0; i < n; i++) { o[i] += x[i] * vm; sd[i] += x[i] * vs; }
                if (c2 > 0.0f) {
                    float vc = v * c2 * m1;
                    for (i = 0; i < n; i++) cb[i] += x[i] * vc;
                }
                if (e2 != 0.0f)
                    for (i = 0; i < n; i++) e[i] += x[i] * e2;
                if (r2 != 0.0f)
                    for (i = 0; i < n; i++) r[i] += x[i] * r2;
            } else {                     /* (something moving: each along a line) */
                if (v0 != v || e0 != e2 || r0 != r2 || c0 != c2) {
                    v1 = v0 + (v - v0) * 0.5f; e1 = e0 + (e2 - e0) * 0.5f; r1 = r0 + (r2 - r0) * 0.5f;
                    c1 = c0 + (c2 - c0) * 0.5f;
                    if (v1 - v < 0.002f && v - v1 < 0.002f) v1 = v;
                    if (e1 - e2 < 0.002f && e2 - e1 < 0.002f) e1 = e2;
                    if (r1 - r2 < 0.002f && r2 - r1 < 0.002f) r1 = r2;
                    if (c1 - c2 < 0.002f && c2 - c1 < 0.002f) c1 = c2;
                }
                dv = (v1 - v0) / (float)n; de = (e1 - e0) / (float)n; dr = (r1 - r0) / (float)n; dc = (c1 - c0) / (float)n;
                dm = (m1 - m0) / (float)n; ds = (s1 - s0) / (float)n;
                for (i = 0; i < n; i++) {
                    float q = x[i] * v0, d = q * (1.0f - 0.25f * c0);
                    o[i] += d * m0; sd[i] += d * s0 * sk; cb[i] += q * c0 * m0; e[i] += x[i] * e0; r[i] += x[i] * r0;
                    if (tfam[t] == SF_LEAD) lsum += q * q;
                    v0 += dv; e0 += de; r0 += dr; c0 += dc; m0 += dm; s0 += ds;
                }
                v = v1; e2 = e1; r2 = r1; c2 = c1;
            }
        } else if (v0 == v && e0 == e2 && r0 == r2 && c0 == c2) {
            float vd = c2 > 0.0f ? v * (1.0f - 0.25f * c2) : v;
            if (tfam[t] == SF_LEAD)      /* (the lead's level: for the singer's mouth) */
                for (i = 0; i < n; i++) { float q = x[i] * v; o[i] += x[i] * vd; lsum += q * q; }
            else
                for (i = 0; i < n; i++) o[i] += x[i] * vd;
            if (c2 > 0.0f) {
                float vc = v * c2;
                for (i = 0; i < n; i++) cb[i] += x[i] * vc;
            }
            if (e2 != 0.0f)
                for (i = 0; i < n; i++) e[i] += x[i] * e2;
            if (r2 != 0.0f)
                for (i = 0; i < n; i++) r[i] += x[i] * r2;
        } else {                         /* its volume, a share or its chorus moved (a fader, a mute, a lock, a knob) while
                                          * it sounds: half the way in this block, along a line, so nothing clicks */
            float v1 = v0 + (v - v0) * 0.5f, e1 = e0 + (e2 - e0) * 0.5f, r1 = r0 + (r2 - r0) * 0.5f, dv, de, dr;
            float c1 = c0 + (c2 - c0) * 0.5f, dc;
            if (v1 - v < 0.002f && v - v1 < 0.002f) v1 = v;
            if (e1 - e2 < 0.002f && e2 - e1 < 0.002f) e1 = e2;
            if (r1 - r2 < 0.002f && r2 - r1 < 0.002f) r1 = r2;
            if (c1 - c2 < 0.002f && c2 - c1 < 0.002f) c1 = c2;
            dv = (v1 - v0) / (float)n; de = (e1 - e0) / (float)n; dr = (r1 - r0) / (float)n; dc = (c1 - c0) / (float)n;
            for (i = 0; i < n; i++) {
                float q = x[i] * v0;
                o[i] += q * (1.0f - 0.25f * c0); cb[i] += q * c0; e[i] += x[i] * e0; r[i] += x[i] * r0;
                if (tfam[t] == SF_LEAD) lsum += q * q;
                v0 += dv; e0 += de; r0 += dr; c0 += dc;
            }
            v = v1; e2 = e1; r2 = r1; c2 = c1;
        }
        volS[t] = v; sndS[t] = e2; rsndS[t] = r2; choS[t] = c2;
        if (mv & MV_PANS) {              /* (0.27: its PAN as mixed; its share of the spread sounds' balances: the left
                                          * hand's ensemble, the two CHORUS lines, each fed the middles of the tracks in it) */
            float m = panMt[t], s = panSt[t];
            if (grp[t] == 1) { wE += v * m; wES += v * s; }
            if (c2 > 0.0f) {
                if (grp[t] == 2) { wB += v * c2 * m; wBS += v * c2 * s; }
                else { wP += v * c2 * m; wPS += v * c2 * s; }
            }
            panMm[t] = m; panSs[t] = s;
        }
#ifdef PLAT_HOST
        for (i = 0; i < n; i++) hostTE[t] += (double)(x[i] * v) * (double)(x[i] * v);   /* (0.28, the tests: each track's
                                          * sound as it joins the mix, its energy: ANSWER never makes it quieter) */
#endif
        for (i = 0; i < n; i += 4) { float a = x[i] < 0.0f ? -x[i] : x[i]; if (a > pk) pk = a; }   /* (how loud it is now:
                                          * the MIXER's live bar) */
        pk *= v;
        st.tlevel[t] = pk > st.tlevel[t] ? pk : st.tlevel[t] * 0.995f;
    }
    if (AN.n) {                          /* (0.28) ANSWER's cloud (its notes' lines, each in its place in the field): its
                                          * dry sound after the effects, where the bass's and the drums' join (its middle
                                          * there, its sides as a PAN's side line: the mix out's MV_PAN), its own send into
                                          * the reverb (REVERB AMT). No cloud: nothing of this */
        float ra = AN.amt * 0.5f;
        if (!(mv & MV_PANS))
            for (i = 0; i < n; i++) gm[7][i] = gm[8][i] = 0.0f;
        for (i = 0; i < n; i++) {
            float l = anL[0][i], r = anR[0][i];
            gm[2][i] += (l + r) * 0.5f;
            gm[8][i] += (l - r) * 0.5f;
            gm[4][i] += (l + r) * ra;
        }
    }
    eq_block();
    {                                    /* the MIDImix's master: a quarter of the way each block, along a line through it */
        float to = mgS + (mgT - mgS) * 0.25f;
        if (to - mgT < 0.0005f && mgT - to < 0.0005f) to = mgT;
        dmg = (to - mgS) / (float)n;
        mg = mgS;
        mgS = to;
    }
    busWas = busOn;
    ensOn = ensLive > 0 && !lite;
    choTailP = choInP ? 1024 : choTailP > n ? choTailP - n : 0;   /* (the tracks' own chorus: while a track has some,
                                          * and until what went in has come out; left out with the CHORUS pedal when out
                                          * of time) */
    choTailB = choInB ? 1024 : choTailB > n ? choTailB - n : 0;
    choRunP = choTailP > 0 && !lite;
    choRunB = choTailB > 0 && !lite;
    if (!choRunP) choStaleP = 1;
    else if (choStaleP) { for (i = 0; i < 1024; i++) choBufP[i] = 0.0f; choStaleP = 0; }
    if (!choRunB) choStaleB = 1;
    else if (choStaleB) { for (i = 0; i < 1024; i++) choBufB[i] = 0.0f; choStaleB = 0; }
    if (!echoOn) echoStale = 1;
    else if (echoStale) { for (i = 0; i < ECHO_N; i++) echoBuf[i] = 0; echoLp = 0.0f; echoStale = 0; }
    if (!revOn) revStale = 1;
    else if (revStale) {
        reverb_clear();
        revStale = 0;
    }
    if (revOn)
        reverb_ctl();
    if (!paOn) slapStale = 1;
    else if (slapStale) { for (i = 0; i < SLAP_N; i++) slapBuf[i] = 0; paH = paL = paB = paLp = 0.0f; slapStale = 0; }
    if (mv & MV_PANS) {                  /* (0.27) the spread sounds' balances this block: each the middle-weighted side
                                          * over the middle of the tracks in it now (one track: its own PAN exactly; none:
                                          * as it was while its tail rings, then the centre), gliding (some 3 ms) */
        bE = balE0; bP = balP0; bB = balB0;
        balE0 = bal_glide(balE0, wE > 1e-9f ? wES / wE : ensLive > 0 ? balE0 : 0.0f);
        balP0 = bal_glide(balP0, wP > 1e-9f ? wPS / wP : choTailP > 0 ? balP0 : 0.0f);
        balB0 = bal_glide(balB0, wB > 1e-9f ? wBS / wB : choTailB > 0 ? balB0 : 0.0f);
        dbE = (balE0 - bE) / (float)n; dbP = (balP0 - bP) / (float)n; dbB = (balB0 - bB) / (float)n;
    }

    if ((mv & MV_PANS) || AN.n) {        /* (0.27) a PAN at work: the mix out with its side lines and the spread sounds'
                                          * balances (dabke_out.h); (0.28) ANSWER's cloud: its side line (no PAN at work:
                                          * the balances 0, the tracks' side line empty) */
#define MV_PAN 1
#include "dabke_out.h"
#undef MV_PAN
    } else {                             /* (as ever) */
#define MV_PAN 0
#include "dabke_out.h"
#undef MV_PAN
    }
    for (k = 0; k < nact2; k++)          /* the buses used, empty again for the next block */
        for (i = 0; i < n; i++) bus[act[k]][i] = 0.0f;
    for (k = 0; k < DAB_NTRK; k++)       /* (and any written to but not mixed: a track's tail as its sound changed) */
        if (!(busOn >> k & 1u) && bus[k][0] != 0.0f) for (i = 0; i < BS; i++) bus[k][i] = 0.0f;
    lvl = fm_sqrtf(sq_sum / (float)n) * 4.0f;
    if (lvl > 1.0f) lvl = 1.0f;
    st.level += (lvl - st.level) * (lvl > st.level ? 0.5f : 0.1f);
    if (st.level < 1e-6f) st.level = 0.0f;
    lvl = fm_sqrtf(dq_sum / (float)n) * 4.0f;   /* (the same without the hiss: HISS never lets the save find silence) */
    if (lvl > 1.0f) lvl = 1.0f;
    st.music += (lvl - st.music) * (lvl > st.music ? 0.5f : 0.1f);
    if (st.music < 1e-6f) st.music = 0.0f;
    lvl = fm_sqrtf(lsum / (float)n) * 5.0f;
    if (lvl > 1.0f) lvl = 1.0f;
    st.lead += (lvl - st.lead) * (lvl > st.lead ? 0.5f : 0.08f);
    if (st.lead < 1e-6f) st.lead = 0.0f;
}

/* (0.25) The notes split between the FM-1's two cores, each block (one-feel-plan-1201.md B6; COMBO 0.24 to 0.33's
 * voices_all and voices_job, DRIFT's): the second renders its share into its own lines (bus2), the first its own into
 * the mix's, then adds the second's. The split by weight (each note's units, render_units'), the lighter core taking the
 * next. Some FM-1s' second core now and then reads a 0 in RAM as something else, more under load: the platform checks
 * each job's function and argument (a misread there and it is given up, the job dropped); here the notes it takes and
 * the block's length come in the argument with their own sum, the notes again apart and inverted; every index it reads
 * from a note is bounded (render_voice); it reads guard words that must be 0 before and after its work; what it made
 * must be numbers, none past 64. Dropped, or read wrong (nothing made): its notes made here. A doubt after its work: the
 * lines that are numbers kept, its notes checked (a state not a number: it ends). Either way the second core is done
 * with until the next power-on (one core, as up to 0.24) */
static volatile uint32_t c2Guard[16] __attribute__((aligned(32)));
static volatile uint32_t c2Msh, c2Mshn; /* (the notes handed over, and inverted: COMBO's c2Vsh, c2Vshn) */
static uint8_t twoCores, c2Quit;        /* (dabke_cores; given up this start) */
static volatile uint8_t c2Bad;          /* (the job's own doubt: 1 a guard word or a note read wrong, 2 the job read wrong) */
static float c2VibS;                    /* (the block's vibrato, for the job) */
static uint32_t c2Jobs, c2Here, c2Trips, c2DrumJobs;   /* (0.40: c2DrumJobs, the jobs with the drums in them) */
static volatile uint32_t c2Took;        /* (the job's own time, as the second core timed it, in ticks) */
static uint32_t c2BusyT, c1WaitT, c2Q12, c1WQ12;   /* (the second core's busy time and the first's wait at the join,
                                         * summed over a render; their shares of its time, smoothed as the platform's
                                         * load, 4096 all of it: COMBO 0.31's) */
#ifdef PLAT_HOST
static uint8_t c2Inject;                /* (the simulator's checks: the next job's 1 guard word set, 2 argument read wrong,
                                         * 3 number not a number in what it made, 4 dropped as a late one is) */
#endif
static inline __attribute__((always_inline)) uint32_t arg_sum(uint32_t a) { return ((a & 0x0FFFFFFFu) * 0x9E3779B1u) >> 28; }
static int v_units(const voice_t *v) { return v->m == R_ANS ? AN_U[v->model % MD_COUNT] : v->fam == SF_BASS ? 11 : v->fam == SF_LEFT ? 28 : 26; }
                                        /* (a note's work, as render_units counts it; 0.28: ANSWER's, its note's and its
                                         * place in the cloud's lines) */
static C1_CODE void voices_job(uint32_t arg)   /* the second core's: the notes in arg's low 16 bits, the block's length in
                                         * bits 16..21, (0.40) the drums in bit 22, 23..27 none, their sum in 28..31; the
                                         * notes again in c2Msh (and inverted in c2Mshn); (0.40) the drums' record + 1 in
                                         * c2Dsh (and inverted in c2Dshn): the block before's drums first, into dl */
{
    const uint32_t m = arg & 0xFFFFu, len = (arg >> 16) & 63u, ms = c2Msh, mn = c2Mshn, dj = arg >> 22 & 1u, ds = c2Dsh,
                   dsn = c2Dshn;
    uint32_t j, g = 0u, k, t0 = PLAT_FAR(plat_ticks24)();
    c2Bad = 0;
    for (j = 0; j < 16u; j++) g |= c2Guard[j];
    if (!len || len > BS || (arg >> 23 & 31u) || arg_sum(arg) != arg >> 28 || ms != ~mn || ms != m || ds != ~dsn ||
        (ds != 0u) != (dj != 0u) || ds > 2u) {
        c2Bad = 2;                      /* (nothing made) */
        c2Took = PLAT_FAR(plat_ticks24)() - t0;
        return;
    }
    if (ds && !drums_job(&DJ[(ds - 1u) & 1u])) c2Bad = 1;   /* (0.40) the drums: a doubt, a drum's track or the block's
                                         * length read wrong (bounded) */
    for (k = 0; k < DAB_NTRK; k++) for (j = 0; j < len; j++) bus2[k][j] = 0.0f;
    for (j = 0; j < NV; j++)            /* (0.28) ANSWER's notes among them: the cloud's lines here, empty first */
        if ((m >> j & 1u) && vo[j].m == R_ANS) {
            for (k = 0; k < len; k++) anL[1][k] = anR[1][k] = 0.0f;
            break;
        }
    for (j = 0; j < NV; j++)
        if (m >> j & 1u) {
            voice_t *v = &vo[j];
            if (!v->used || v->tr >= DAB_NTRK) { c2Bad = 1; continue; }   /* (a misread: bounded) */
            if (!render_voice(v, (int)len, c2VibS, 1)) v->used = 0;
        }
    for (j = 0; j < 16u; j++) g |= c2Guard[j];
    if (g) c2Bad = 1;
    c2Took = PLAT_FAR(plat_ticks24)() - t0;
}
static int line_sane(const float *x, int n)   /* a line: numbers, none past 64 (a blown-up sum is no music) */
{
    int i;
    for (i = 0; i < n; i++) if (!(fm_fabsf(x[i]) <= 64.0f)) return 0;
    return 1;
}
static int v_sane(const voice_t *v)     /* a note's state after a doubt: every number of it a number, in range (else it
                                         * ends: a note not a number would sound so for good) */
{
    int i;
    if (!(fm_fabsf(v->vel) < 4.0f && fm_fabsf(v->g) < 4.0f && fm_fabsf(v->pp) < 4.0f && fm_fabsf(v->dg) <= 1.0f &&
          fm_fabsf(v->gl) < 48.0f && fm_fabsf(v->oo) < 48.0f && fm_fabsf(v->ot) < 48.0f && fm_fabsf(v->okk) < 2.0f &&
          fm_fabsf(v->up) < 48.0f && fm_fabsf(v->down) < 48.0f && fm_fabsf(v->vamt) < 4.0f && fm_fabsf(v->age) < 1e7f &&
          fm_fabsf(v->shake) < 1e7f && fm_fabsf(v->oph) < 2.0f && fm_fabsf(v->base) < 256.0f && fm_fabsf(v->s1) < 1e4f &&
          fm_fabsf(v->s2) < 1e4f && fm_fabsf(v->s3) < 1e4f && fm_fabsf(v->s4) < 1e4f && fm_fabsf(v->kprev) < 64.0f &&
          fm_fabsf(v->kexl) < 64.0f && fm_fabsf(v->kloss) < 2.0f && fm_fabsf(v->klen) < (float)KSN &&
          fm_fabsf(v->kexa) < 4.0f && v->slot < NV && (v->m != R_ANS || (v->an >= 1 && v->an <= AN_MAX))))
        return 0;
    if (MD_PLUCKED(v->model) && v->fam != SF_BASS)
        for (i = 0; i < KSN; i++) if (!(fm_fabsf(ksbuf[v->slot][i]) < 64.0f)) return 0;
    return 1;
}
#define U_JOB 12                        /* (a job's own work: handing it over, its lines emptied, added back) */
static int d_sane(void)                 /* (0.40) the drums' own state after a doubt: every number of it a number, in range */
{
    const float *f = &D.dum;
    int i, nf = (int)((const float *)&D.clapN - f);
    for (i = 0; i < nf; i++) if (!(fm_fabsf(f[i]) < 1e6f)) return 0;
    if (!(fm_fabsf(hp1) < 64.0f && fm_fabsf(hp2) < 64.0f && fm_fabsf(mhp) < 64.0f)) return 0;
    for (i = 0; i < 4; i++) if (!(fm_fabsf(mph[i]) < 2.0f)) return 0;
    if (!(fm_fabsf(fTek.z1) + fm_fabsf(fTek.z2) + fm_fabsf(fKa.z1) + fm_fabsf(fKa.z2) + fm_fabsf(fClap.z1) +
          fm_fabsf(fClap.z2) + fm_fabsf(fSn.z1) + fm_fabsf(fSn.z2) + fm_fabsf(fRiq.z1) + fm_fabsf(fRiq.z2) < 1e4f))
        return 0;
    return 1;
}
static void d_rest(void)                /* (0.40) the drums silent, their filters empty (a state not a number would sound so
                                         * for good) */
{
    float *f = &D.dum;
    int i, nf = (int)((float *)&D.clapN - f);
    for (i = 0; i < nf; i++) f[i] = 0.0f;
    D.clapN = 0;
    hp1 = hp2 = mhp = 0.0f;
    for (i = 0; i < 4; i++) mph[i] = 0.0f;
    fTek.z1 = fTek.z2 = fKa.z1 = fKa.z2 = fClap.z1 = fClap.z2 = fSn.z1 = fSn.z2 = fRiq.z1 = fRiq.z2 = 0.0f;
}
static int dl_sane(const djob_t *P, int n)   /* (0.40) the drums' lines it made: numbers, none past 64; else silent */
{
    int k, ok = 1;
    for (k = 0; k < DAB_NTRK; k++)
        if (!line_sane(dl[k], n)) {
            int i;
            for (i = 0; i < BS; i++) dl[k][i] = 0.0f;
            ok = 0;
        }
    (void)P;
    return ok;
}
static int dj_units(void)               /* (0.40) the drums the next block's job makes (the block before's: a block late) */
{
    return dLate && DJ[djRun & 1u].m > 0 ? U_DRUMS : 0;
}
static void voices_run(int n, float vibS, uint32_t *busOn)   /* the block's notes, on one core or two; (0.40) the block
                                         * before's drums, late, on the second (or here, one core with drums late still
                                         * ringing) */
{
    uint32_t m0 = 0u, m1 = 0u, i;
    int two = twoCores && !c2Quit, dJ = dj_units() > 0, w0 = 0, w1 = two && dJ ? U_DRUMS : 0, pass;
    for (pass = 0; pass < (AN.n ? 2 : 1); pass++)   /* (0.28: his notes first, split as without ANSWER's; then its) */
        for (i = 0; i < NV; i++)
            if (vo[i].used && (vo[i].m == R_ANS) == pass) {
                int w = v_units(&vo[i]);
                if (two && w1 + U_JOB < w0) { m1 |= 1u << i; w1 += w; }   /* (the lighter core takes it; 0.40: the
                                         * second's drums in its share) */
                else { m0 |= 1u << i; w0 += w; }
            }
    if (m1 || (two && dJ)) {            /* the second core's share, handed over first */
        uint32_t arg = m1 | (uint32_t)n << 16 | (dJ ? 1u << 22 : 0u), got;
        int sent, w = 0, k;
        arg |= arg_sum(arg) << 28;
        got = arg;
        c2Msh = m1; c2Mshn = ~m1;
        c2Dsh = dJ ? (djRun & 1u) + 1u : 0u; c2Dshn = ~c2Dsh;
        c2VibS = vibS;
#ifdef PLAT_HOST
        if (c2Inject == 1) c2Guard[5] = 0x00200000u;   /* (as a misreading core reads a guard word) */
        if (c2Inject == 2) got ^= 1u << 3;   /* (the argument as a misreading core reads it) */
#endif
        sent = plat_cpu2_run(voices_job, got);
        for (i = 0; i < NV; i++)
            if (m0 >> i & 1u) {
                if (vo[i].m != R_ANS) *busOn |= 1u << (vo[i].tr & 7);   /* (0.28: ANSWER's in the cloud's lines) */
                if (!PLAT_FAR(render_voice)(&vo[i], n, vibS, 0)) vo[i].used = 0;
            }
        if (sent) {                     /* (the first core's wait at the join, timed: the readout's WAIT) */
            uint32_t t0 = plat_ticks24();
            w = plat_cpu2_wait();
            c1WaitT += plat_ticks24() - t0;
        }
#ifdef PLAT_HOST
        c2Guard[5] = 0u;
        if (c2Inject == 4 && sent) w = -1;
        if (c2Inject == 3) {
            for (i = 0; i < NV; i++) if (m1 >> i & 1u) { bus2[vo[i].tr & 7][1] = 1e30f; break; }
            if (dJ) dl[DJ[djRun & 1u].tr[D_RIQ] & 7u][1] = 1e30f;   /* (0.40: the drums' lines too) */
        }
        c2Inject = 0;
#endif
        if (!sent || w != 0 || c2Bad == 2) {   /* (it took no job, dropped it, or read it wrong: nothing made, its notes
                                         * here; COMBO's "made here again"; 0.40: and the drums) */
            if (!sent) {
                c2Here++;
                if (!plat_cpu2_on()) c2Quit = 1;   /* (the platform gave it up: one core from now) */
            } else {
                c2Trips++;
                c2Quit = 1;
            }
            PLAT_FAR(voices_job)(arg);  /* (on this core: the second's lines and scratch, its notes as it would) */
        } else {
            c2Jobs++;
            c2BusyT += c2Took;
            if (dJ) c2DrumJobs++;
        }
        for (k = 0; k < DAB_NTRK; k++) {   /* its tracks' lines into the mix's: numbers, or silent this block */
            int any = 0;
            for (i = 0; i < NV; i++) if ((m1 >> i & 1u) && vo[i].m != R_ANS && (vo[i].tr & 7) == (uint32_t)k) any = 1;
            if (!any) continue;
            if (!line_sane(bus2[k], n)) {   /* (silent this block: COMBO's) */
                for (i = 0; i < (uint32_t)n; i++) bus2[k][i] = 0.0f;
                c2Bad = 1;
                continue;
            }
            *busOn |= 1u << k;
            for (i = 0; i < (uint32_t)n; i++) bus[k][i] += bus2[k][i];
        }
        {                               /* (0.28) ANSWER's notes made there: the cloud's lines into the first core's,
                                         * numbers, or silent this block */
            int an2 = 0;
            for (i = 0; i < NV; i++) if ((m1 >> i & 1u) && vo[i].m == R_ANS) an2 = 1;
            if (an2 && line_sane(anL[1], n) && line_sane(anR[1], n))
                for (i = 0; i < (uint32_t)n; i++) { anL[0][i] += anL[1][i]; anR[0][i] += anR[1][i]; }
            else if (an2)
                c2Bad = 1;
        }
        if (dJ) {                       /* (0.40) the drums it made: numbers, or silent this block; post_chain mixes them */
            if (!dl_sane(&DJ[djRun & 1u], BS)) c2Bad = 1;
            dlNew = 1;
        }
        if (c2Bad) {                    /* a doubt: its notes checked (a state not a number: it ends), one core from now;
                                         * (0.40) the drums' state checked too (not numbers: silent) */
            for (i = 0; i < NV; i++) if ((m1 >> i & 1u) && vo[i].used && !v_sane(&vo[i])) vo[i].used = 0;
            if (dJ && !d_sane()) d_rest();
            c2Trips++;
            c2Quit = 1;
            c2Bad = 0;
        }
        st.cores = (uint8_t)(c2Quit ? 1 : 2);
        return;
    }
    if (dJ) {                           /* (0.40) one core, drums late still ringing (the second given up): made here */
        (void)PLAT_FAR(drums_job)(&DJ[djRun & 1u]);
        dlNew = 1;
    }
    for (i = 0; i < NV; i++)            /* (one core: every note here, as up to 0.24) */
        if (m0 >> i & 1u) {
            if (vo[i].m != R_ANS) *busOn |= 1u << (vo[i].tr & 7);   /* (0.28: ANSWER's in the cloud's lines) */
            if (!PLAT_FAR(render_voice)(&vo[i], n, vibS, 0)) vo[i].used = 0;
        }
    st.cores = (uint8_t)(twoCores && !c2Quit ? 2 : 1);
}
/* (0.41) The keys' lean, a block's: block() calls it only while the lean is on a key or eases back (pressOn, PRESSURE),
 * so with no lean a block does none of it. Each track's lean eases toward the keys' (RAGA MEOW 0.47's: meend.c trk_ctl),
 * none off the tracks it is on: the track it leaves eases off. Then the bend it makes there, by the whole instrument's
 * range and by the track's lead sound's own, eased as RAGA MEOW's bend (0.15 a 16-sample block); the tracks it moves */
static inline __attribute__((always_inline)) float abs41(float x)   /* (fastmath.h's fm_fabsf, written into press_block:
                                         * placed elsewhere than it, the compiler would call it, a function among 0.40's) */
{
    fm_bits_t b;
    b.f = x;
    b.u &= 0x7FFFFFFFu;
    return b.f;
}
static DAB41_CODE void press_block(void)
{
    float pb = 0.0f, pl = 0.0f, b;
    uint32_t on = 0u;
    int k;
    for (k = 0; k < DAB_NTRK; k++) {
        const float *p = tpar[k];
        float to = pressTr >> k & 1u ? par[P_PRESSURE] : 0.0f;
        pressT[k] += (to - pressT[k]) * PRESS_EASE;
        if (pressT[k] < 0.0005f && to == 0.0f) pressT[k] = 0.0f;
        b = (int)par[P_PRESS] == 1 ? pressT[k] * par[P_BENDRANGE] : (int)par[P_PRESS] == 2 ? -pressT[k] * par[P_BENDRANGE] : 0.0f;
        pbendGT[k] += (b - pbendGT[k]) * PBEND_EASE;
        if (pbendGT[k] < 0.0005f && pbendGT[k] > -0.0005f) pbendGT[k] = 0.0f;
        if (abs41(pbendGT[k]) > abs41(pb)) pb = pbendGT[k];
        if (pressT[k] > pl) pl = pressT[k];
        b = (int)par[P_PRESS] == 1 ? pressT[k] * p[S_BENDRANGE] : (int)par[P_PRESS] == 2 ? -pressT[k] * p[S_BENDRANGE] : 0.0f;
        pbendST[k] += (b - pbendST[k]) * PBEND_EASE;
        if (pbendST[k] < 0.0005f && pbendST[k] > -0.0005f) pbendST[k] = 0.0f;
        if (pressT[k] != 0.0f || pbendGT[k] != 0.0f || pbendST[k] != 0.0f) on |= 1u << k;
    }
    pbendS = pb;                         /* (the singer leans with the most bent track's: st.bend) */
    pressLean = pl;                      /* (the LEAN picture's: the most leant track's) */
    pressOn = on;
}
static void block(int32_t *lr, int n, float gain)
{
    float vibS, bendT;
    int i, k, leadOn = 0, lowAny = 0;
    uint32_t busOn = 0;
    if (glN) glide_block();
    if (running) {
        uint32_t whole;
        beatAcc += par[P_TEMPO] / 60.0f / SR * (float)n * (float)BEAT;
        whole = (uint32_t)beatAcc; beatFix += whole; beatAcc -= (float)whole;
        for (i = 0; i < nact; i++) if ((int32_t)(beatFix - nextt[i]) >= 0) fire(i);
        trk_run();
        if (recTrk >= 0 && !recWait && !recOver && !SF_DRUM(tfam[recTrk])) {   /* (a first take: the step it is at) */
            int32_t rel = (int32_t)(beatFix - recAnchor) * DAB_TPB / (int32_t)BEAT, sx = rel < 0 ? 0 : rel / step_ticks();
            st.tstep[recTrk] = (uint8_t)(sx > 127 ? 127 : sx);
        }
        if (dirty) { dirty = 0; derive(); }   /* (a lock moved a knob at this step: before the step's notes sound) */
    }
    {                                   /* each track's arpeggio (0.25), on the rhythm's clock or their own */
        uint32_t clock;
        int any = 0;
        for (k = 0; k < DAB_NTRK; k++) any |= AR[k].n || AR[k].nSnd;
        if (any || (AN.on == DAB_ANS_ARP && an_clock())) {   /* (0.28: ANSWER's arpeggios on the same clock) */
            if (!running) { uint32_t whole; uaAcc += par[P_TEMPO] / 60.0f / SR * (float)n * (float)BEAT; whole = (uint32_t)uaAcc; uaClock += whole; uaAcc -= (float)whole; }
            clock = running ? beatFix : uaClock;
            for (k = 0; k < DAB_NTRK; k++) if (AR[k].n || AR[k].nSnd) arp_step(k, clock, n);
        }
    }
    /* vibrato, the bend, the keys' pressure */
    vibPh += par[P_VIBRATE] * (float)n / SR; WRAP(vibPh);
    if (pressOn || par[P_PRESSURE] != 0.0f)   /* (0.41) the keys' lean: only while it is on a key or eases back */
        press_block();
    {
        float depth = K.vib + par[P_MOD] * 0.4f, turn = sin_turn(vibPh);
        vibS = turn * depth;
        vibP = (int)par[P_PRESS] == 3 ? turn * 0.5f : 0.0f;   /* (0.41: one whole lean's, times each track's) */
    }
    bendT = par[P_BEND] * par[P_BENDRANGE];
    bendS += (bendT - bendS) * 0.08f;
    if (bendS < 0.0005f && bendS > -0.0005f) bendS = 0.0f;
    st.bend = bendS + pbendS;            /* (the singer leans with the most bent track's: press_block) */
    for (k = 0; k < DAB_NTRK; k++) {     /* each track's own sound's vibrato and bend (track 1's: the same as the whole
                                         * instrument's above, which the sounds without their own follow) */
        const float *p = tpar[k];
        float turn;
        vibPhT[k] += p[S_VIBRATE] * (float)n / SR; WRAP(vibPhT[k]);
        turn = sin_turn(vibPhT[k]);
        vibST[k] = turn * (KT[k].vib + par[P_MOD] * 0.4f);
        vibPT[k] = (int)par[P_PRESS] == 3 ? turn * pressT[k] * 0.5f : 0.0f;   /* (0.41: by the track's own lean) */
        pressG[k] = pbendGT[k] + vibP * pressT[k];   /* (0.41) */
        bendT = par[P_BEND] * p[S_BENDRANGE];
        bendST[k] += (bendT - bendST[k]) * 0.08f;
        if (bendST[k] < 0.0005f && bendST[k] > -0.0005f) bendST[k] = 0.0f;
    }
    droneLvl = 1.0f;
    for (k = 0; k < DAB_NTRK; k++) {     /* each track's pitch: its knob turned while it sounds, a slide (pgGl, above); else
                                         * moved at once on what sounds, eased so it does not click */
        float to = par[P_PITCH + k];
        if (pgGl >> k & 1u) {
            float u;
            pgT[k] += (float)BS / SR;
            u = pgT[k] / pgDur[k];
            if (u < 1.0f) {                  /* (RAGA MEOW's meend_curve) */
                float sm = u * u * u * (u * (u * 6.0f - 15.0f) + 10.0f);
                pitchS[k] = pgFrom[k] + (pgTo[k] - pgFrom[k]) * ((1.0f - PG_SHAPE) * u + PG_SHAPE * sm);
            } else {
                pitchS[k] = pgTo[k];
                pgGl &= (uint8_t)~(1u << k);
            }
        } else {
            float d = to - pitchS[k];
            pitchS[k] = d > 0.002f || d < -0.002f ? pitchS[k] + d * 0.3f : to;
        }
    }
    (void)k;                             /* (the buses: left empty by the last block's mix) */
    if (AN.on || AN.n || AN.nq)          /* (0.28) ANSWER: its notes ending, its answers due, ARP's steps, its gains */
        an_block(n);
    voices_run(n, vibS, &busOn);        /* (0.25: on one core or two) */
    for (i = 0; i < NV; i++) {
        const voice_t *v = &vo[i];
        if (!v->used) continue;
        if (v->fam == SF_LEAD && v->m == R_KEY && v->gate) leadOn = 1;
        if (v->fam == SF_LEFT) lowAny = 1;
    }
    st.lead_on = (uint8_t)leadOn;
    leadIdle = leadOn ? 0u : leadIdle + (uint32_t)n;
    if (leadIdle > 0x40000000u) leadIdle = 0x40000000u;
    drone_block(n, vibS);
    if (droneG > 0.0f) busOn |= 1u << PART_DRONE;
    post_chain(lr, n, gain, lowAny, busOn);
#ifdef DAB_TRACE
    trace_t += (uint64_t)n;
#endif
}

/* ---------------------------------------------------------------- the API --- */
/* The load's guard. What a render costs is worked out before it from what will sound, in units (a thousand of the
 * host's instructions in a render of 256 frames, as measured there): the effects that are on, the drums while they
 * ring, the drone, and each note (the bass's 11, the others' 26 to 28). A unit's time on the FM-1 is learned: each
 * render is timed, and the slowest a unit has been lately is kept (it falls back slowly, it rises at once). It starts
 * at 134 ticks of the 24 MHz clock, as if the FM-1 ran 1.04 million of those instructions in a render's 5.8 ms (half
 * an instruction a cycle at 360 MHz). The notes that may sound at once are then as many as fit in three quarters of a
 * render's time; a note beyond them takes the oldest one's place (a released one first), so a render is never late. */
#define VOICE_FLOOR 4
#define CPU_R0 134.0f
static float cpuR = CPU_R0;
#ifdef PLAT_HOST
static int cpuScale = 100;              /* (the tests: the FM-1 as if this % as slow as first assumed; not learned) */
static int hostLoad = -1;               /* (0.28, the tests: the platform's load as if this %; -1 as it reads; 0.29: -2 as
                                         * the FM-1 would read it, AN.hq, the guard's and ANSWER's) */
static int hostOver;                    /* (0.29, the tests: the FM-1's reading this many points over the plan's time:
                                         * its other work in each half, the USB audio's, the interrupts') */
#endif
static int move_units(void)             /* (0.27) what MOVE adds to a render, as measured on the host (app/tests/move_check.c
                                         * prints it): each sounding track its CHOP moves (its volume along a line in each
                                         * block, as a fader's), each sounding track its PAN moves (its middle and side),
                                         * and while any PAN is at work the mix out's side lines and balances */
{
    int k, u = 0, pan = 0;
    for (k = 0; k < DAB_NTRK; k++) {
        if (panS[k] != 0.0f || mvPan[k] != 0.0f)
            pan = 1;
        if (partLive[k] > 0)
            u += (chopG[k] != 1.0f || mvDep[k] > 0.0f ? MV_U_CHOP : 0) + (panS[k] != 0.0f || mvPan[k] != 0.0f ? MV_U_PAN : 0);
    }
    return u + (pan ? MV_U_OUT : 0);
}
static int base_units(void)             /* what the render costs before its notes (0.40: the first core's: the drums on the
                                         * second are in its job, plan_units) */
{
    int u = 67 + (dLate ? (!(twoCores && !c2Quit) && DJ[djRun & 1u].m > 0 ? U_DRUMS : 0) : drumLive > 0 ? U_DRUMS : 0) +
            (droneG > 0.0f ? 20 : 0), k;    /* (0.40: the drums here while they are made here: at once, as up to 0.39, or
                                         * late on one core; on the second core: its job's, plan_units) */
    u += 16 * ((par[P_CHORUS] > 0.001f) + (par[P_DRIVE] > 0.001f) + (par[P_PA] > 0.001f) + (par[P_WOW] > 0.001f) +
               (par[P_AGE] > 0.001f) + (par[P_HISS] > 0.001f) + (par[P_ECHO] > 0.001f) + (par[P_BRIGHT] < 0.999f) +
               (choTailP > 0) + (choTailB > 0));   /* (the tracks' own chorus: each as the CHORUS pedal costs) */
    if (par[P_REVERB] > 0.001f && (RV.er[0] > 0.0f || RV.er[1] > 0.0f))   /* (the reverb, 0.23: RAGA MEOW's at the half
                                         * rate, about the old hall's work, in the 67; ROOM's and TEMPLE's walls a little
                                         * more) */
        u += 3;
    u += 6 * ((eqT[0] != 0.0f || (eqOn & 1u)) + (eqT[1] != 0.0f || (eqOn >> 1 & 1u)) + (eqT[2] != 0.0f || (eqOn >> 2 & 1u)));
                                        /* (the MASTER EQ: two biquads a frame for each band not flat) */
    for (k = 0; k < DAB_NTRK; k++)      /* (each sounding part's DRIVE and HIGH, 0.23, as measured beside the CHORUS
                                         * pedal: a drive about as much as it, a HIGH a third of that) */
        if (partLive[k] > 0)
            u += (INS[k].drv > 0.0f || ins_dt(k) > 0.0f ? 14 : 0) + (INS[k].gh != 0.0f || ins_ht(k) != 0.0f ? 5 : 0) +
                 (midDb[k] != 0.0f || mid_db(k) != 0.0f ? 6 : 0);   /* (its MID, 0.25: a biquad a sample, as a MASTER EQ
                                         * band's on one side) */
    if (mvOn)                           /* (0.27) MOVE at work (none: nothing) */
        u += move_units();
    return u;
}
static int plan_units(int ans, int extra, int *pw0, int *pw1)   /* (render_units') what the render costs, its notes in, as
                                         * voices_run splits them (his first, 0.28); ans 0: ANSWER's notes fading out left
                                         * out, and one of extra units more of its own (the gate's plan); -1 (0.29): his
                                         * notes alone */
{
    int i, pass, b = base_units(), w0 = 0, two = twoCores && !c2Quit, w1 = two ? dj_units() : 0;   /* (0.40: the second
                                         * core's share begins with the block before's drums, as voices_run's) */
    for (pass = 0; pass < (ans >= 0 && (AN.n || extra) ? 2 : 1); pass++) {
        for (i = 0; i < NV; i++)
            if (vo[i].used && (vo[i].m == R_ANS) == pass && (ans || !vo[i].die || vo[i].m != R_ANS)) {
                int w = v_units(&vo[i]);
                if (two && w1 + U_JOB < w0) w1 += w;
                else w0 += w;
            }
        if (pass && extra) {
            if (two && w1 + U_JOB < w0) w1 += extra;
            else w0 += extra;
        }
    }
    *pw0 = w0;
    *pw1 = w1;
    return w1 ? b + (w0 > w1 + U_JOB ? w0 : w1 + U_JOB) : b + w0;
}
static int render_units(void)           /* what the render costs, its notes in (0.25: on two cores, the longer of the two
                                         * shares and the job's own work: the notes split as voices_run splits them) */
{
    int b = base_units(), u, w0, w1;
    u = plan_units(1, 0, &w0, &w1);
    st.cost = (uint16_t)u;              /* (the readout: the plan's cost; the first core's share; the second's job) */
    st.cost1 = (uint16_t)(b + w0);
    st.cost2 = (uint16_t)(w1 ? w1 + U_JOB : 0);
    return u;
}
static int fit_notes(float room)        /* the notes that fit in room units: on one core, or split over two (0.40: the
                                         * second's room less its drums) */
{
    int one = (int)(room / (float)U_NOTE), two = (int)((2.0f * (room - (float)U_JOB) - (float)dj_units()) / (float)U_NOTE);
    if (twoCores && !c2Quit && two > one) one = two;
    return one < 0 ? 0 : one > NV ? NV : one;
}
static void guard(uint32_t n)           /* before a render of n frames: the notes that fit; any beyond go now, in the shed
                                         * order (0.25: COMBO's, shed_one; a part's notes only past their own line) */
{
    float budget = (float)n * (24000000.0f / SR) * 0.75f, per = cpuR * (float)n * (1.0f / 256.0f);
#ifdef PLAT_HOST
    per = CPU_R0 * (float)cpuScale * 0.01f * (float)n * (1.0f / 256.0f);
#endif
    guard_cap = fit_notes(budget / per - (float)base_units());
    guard_parts = fit_notes(budget * PARTS_OVER / per - (float)base_units());
    st.budget = (uint16_t)clampf(budget / per, 0.0f, 65535.0f);   /* (the readout's BUDGET) */
    while (voices_his() > guard_cap) {  /* (0.36: his notes, the kept voice past his cap) */
        if (shed_one(-1, 3)) continue;  /* (a note that is not a part's goes first) */
        if (voices_his() <= guard_parts || !shed_one(-1, 4)) break;
    }
    if (AN.n) {                         /* (0.28) ANSWER's notes, each counted by its own units (its instrument's): the
                                         * plan with them past the budget, they go, before any of his, each fading out in
                                         * 5 ms. (0.36) The kept voice only with all that sounds past the parts' line */
        int w0, w1;
        while ((float)plan_units(0, 0, &w0, &w1) > budget / per && an_shed1())
            ;
        an_kept_room(0);
    }
    st.voice_cap = (uint8_t)guard_cap;
}
static void shed_to(int cap)            /* notes go until cap are left, in the shed order (0.25; 0.36: his, the kept voice
                                         * past his cap) */
{
    while (voices_his() > cap)
        if (!shed_one(-1, 4)) break;
}
static float an_cost(int units)         /* (0.29) the time of units, % of a render's: a unit's time as the guard learned it
                                         * on this FM-1 (its slowest of late; on the host the tests' speed) */
{
#ifdef PLAT_HOST
    float r = CPU_R0 * (float)cpuScale * 0.01f;
#else
    float r = cpuR;
#endif
    return (float)units * r * (100.0f * SR / (256.0f * 24000000.0f));
}
static float an_meas(void)              /* (0.29) the load as measured, %: the platform's reading (the readout's LOAD); on
                                         * the host the tests' (dabke_host_load), else as the FM-1 would read it (AN.hq) */
{
#ifdef PLAT_HOST
    if (hostLoad >= 0) return (float)load_pct;
    return AN.hq;
#else
    return (float)load_pct;
#endif
}
static DAB42_CODE void take42(const msg_t *m);
static DAB42_CODE void block42(int32_t *lr, int n, float gain);
static DAB43E_CODE void block43(int32_t *lr, int n, float gain);
static DAB45E_CODE void take45(const msg_t *m);
static DAB45E_CODE void block45(int32_t *lr, int n, float gain);
static DAB47_CODE void block47(int32_t *lr, int n, float gain);
void dabke_render(int32_t *lr, uint32_t n, float gain)
{
    uint32_t off, t0;
    float hl;
    int anGone, had;
    took = 0;
    if (!dLate) {                       /* (0.40) two cores, the drums silent: from now they are made a block late on the
                                         * second (whole blocks: always on the FM-1) */
        if (twoCores && !c2Quit && drumLive <= 0 && !(n % BS) && !HOST_DRUMS_NOW) {
            dLate = 1; djF = 0; djRun = 1; dlNew = 0;
            DJ[0].m = DJ[1].m = 0; DJ[0].qm = DJ[1].qm = 0;
        }
    } else if ((!(twoCores && !c2Quit) || (n % BS) || HOST_DRUMS_NOW) && drumLive <= 0 && !DJ[djRun & 1u].m &&
               !DJ[djF & 1u].qm) {
        dLate = 0;                      /* (one core, the late drums all made: from now at once, as up to 0.39) */
        fClap.b0 = fClapS.b0; fClap.b1 = fClapS.b1; fClap.b2 = fClapS.b2; fClap.a1 = fClapS.a1; fClap.a2 = fClapS.a2;
    }
    AN.ovr = (uint8_t)(overloads != overloads_seen ? (AN.ovr < 2u ? AN.ovr + 1u : 2u) : 0u);   /* (0.36) nothing kept:
                                         * two renders in a row over 90 % of their time (one is the FM-1's every now and
                                         * then; COMBO 0.51's kept voice ignores it), or the load read at AN_KEEP_CRIT
                                         * (RAGA MEOW 0.39's "two renders running past 95 %"): before the guard, which
                                         * then lets it go as any of the cloud's */
    AN.crit = (uint8_t)(AN.ovr >= 2u || an_meas() >= AN_KEEP_CRIT);
    guard(n);                           /* (before the keys come in, and again before each block) */
    while (q_r != q_w) { take45(&q[q_r]); q_r = (q_r + 1u) % QN; took++; }   /* (0.42: take42, 0.41's take41 for all
                                         * but 0.42's messages; 0.45: take45, take42 and what it left) */
    if (dirty) { dirty = 0; derive(); }
    t0 = plat_ticks24();                /* (the notes' and effects' time, not the messages') */
    shed_wait = shed_wait > n ? shed_wait - n : 0u;
    had = AN.n != 0;
    {                                   /* (0.29) the load as ANSWER reads it: its peak of late (falling back AN_FALL points
                                         * a second); its notes started lately going into the reading as the platform's
                                         * smoothing takes them in (some 16 renders; here twice as slowly: the reading
                                         * comes from the main loop, now and then late). The guard reads his load: the
                                         * reading less the cloud's share of it (AN.rec, at the render's end; with none,
                                         * the reading as ever) */
        float m = an_meas(), f = AN.pk - AN_FALL * (float)n * (1.0f / SR);
        AN.pk = f > m ? f : m;
        AN.pend *= fm_exp2f(-0.0931094f * (float)n * (1.0f / 512.0f));   /* ((15/16) a 512 frames) */
        if (AN.pend < 0.01f) AN.pend = 0.0f;
        hl = (float)load_pct - AN.rec;  /* (an integer reading less a share: the guard lets his notes go only when his
                                         * load alone surely is past its line, never before it would without the cloud) */
    }
    anGone = 0;
    if ((AN.on || AN.n) && an_meas() >= (float)AN_LOAD) {   /* (0.28) ANSWER: the load up to the line where its notes go
                                         * (AN_LOAD, under the guard's 80): its notes let go, all of them, none new for
                                         * half a second (0.36: the kept voice sounds on, its points on it, an_kept) */
        anGone = an_shed_all();
        AN.hold = (uint32_t)(SR * 0.5f);
    } else if (overloads != overloads_seen && AN.n)   /* (0.33, RAGA MEOW 0.37's: the owner's 12-02 "it plays the sitar
                                         * answer and then it cuts") a render over 90 % of its time (the FM-1 reads each
                                         * so, not only a late one): its newest note alone goes and nothing rests: its next
                                         * answer or point finds room again (up to 0.32 all of them, and none new for half a
                                         * second; 0.36: never the kept voice, but two in a row: AN.crit) */
        anGone = an_shed_newest();
    if (overloads != overloads_seen) {      /* a render ran out of time: three fewer notes at once, now (0.28: ANSWER's
                                         * notes were sounding: they went, his cap as it was; 0.29: or sounded in it) */
        overloads_seen = overloads; calm = 0;
        if (!anGone && !AN.was) {
            voice_cap = voice_cap > VOICE_FLOOR + 3 ? voice_cap - 3 : VOICE_FLOOR;
            shed_to(voice_cap);
        }
    } else if (hl >= 80.0f) {               /* nearly out of time, by the platform's reading: two fewer, before it is heard
                                         * (0.29: his load, the reading without ANSWER's share) */
        calm = 0;
        if (!shed_wait && anGone)           /* (0.28) ANSWER's notes were sounding: they went first; his cap as it was,
                                         * the load read again after the guard's wait */
            shed_wait = 4410u;
        if (!shed_wait) {
            int used = voices_used() - (an_kept() >= 0);   /* (0.36: his, the kept voice past his cap) */
            if (used < voice_cap) voice_cap = used;
            voice_cap = voice_cap > VOICE_FLOOR + 2 ? voice_cap - 2 : VOICE_FLOOR;
            shed_to(voice_cap);
            shed_wait = 4410u;
            if (voice_cap == VOICE_FLOOR && hl >= 88.0f) lite = 1;
        }
    } else if (hl <= 50.0f) {               /* room again: one note back every five seconds (0.29: his load) */
        lite = 0;
        if (voice_cap < NV && (calm += n) > 44100u * 5u) { calm = 0; voice_cap++; }
    } else calm = 0;
    if (fadeDir) {
        fadeG += (float)fadeDir * (float)n / (4.0f * SR);
        if (fadeG >= 1.0f) { fadeG = 1.0f; fadeDir = 0; }
        else if (fadeG <= 0.0f) { fadeDir = 0; set_run(0); fadeG = 1.0f; }
    }
    for (off = 0; off < n; off += BS) {
        int m = (int)(n - off < BS ? n - off : BS);
        if (off) guard(n);
        ((void)block45, block47)(lr + 2u * off, m, gain);   /* (0.42: block42, 0.41's block with the loops' beats and
                                         * speeds; 0.43: block43, block42 with POLY GLIDE's slides; 0.45: block45, the
                                         * arpeggios' notes over a start or a stop, then block43; 0.47: block47, the frozen
                                         * strings that have rung out, then block45) */
    }
    {                                   /* the time it took: what a unit costs on this FM-1 now */
        uint32_t ticks = plat_ticks24() - t0;
        float units = (float)render_units() * (float)n * (1.0f / 256.0f), r;
        st.voices = (uint8_t)voices_used();
        AN.was = (uint8_t)(had || AN.n);    /* (0.29) */
        if (AN.was || AN.rec > 0.0f) {      /* (0.29) the cloud's share of the reading: what its notes add to the plan,
                                         * smoothed as the platform smooths (15/16 a 256 frames) */
            int w0, w1, mu = plan_units(1, 0, &w0, &w1) - plan_units(-1, 0, &w0, &w1);
            float a = fm_exp2f(-0.0931094f * (float)n * (1.0f / 256.0f));
            AN.rec = AN.rec * a + an_cost(mu) * (1.0f - a);
            if (AN.rec < 1e-4f) AN.rec = 0.0f;   /* (gone from the reading: a ten-thousandth of a point) */
        }
        if ((float)ticks > (float)n * (24000000.0f / SR)) st.late++;
#ifdef PLAT_HOST
        (void)ticks; (void)r;
        if (units * CPU_R0 * (float)cpuScale * 0.01f > (float)n * (24000000.0f / SR)) st.late++;
        {                               /* (0.29) the load as the FM-1 would read it: this render's plan at the tests'
                                         * speed, smoothed as the platform smooths its reading (15/16 a 256 frames) */
            float now = units * CPU_R0 * (float)cpuScale * 0.01f * 100.0f / ((float)n * (24000000.0f / SR)) +
                        (float)hostOver,
                  a = fm_exp2f(-0.0931094f * (float)n * (1.0f / 256.0f));
            AN.hq = AN.hq * a + now * (1.0f - a);
        }
#else
        r = units > 1.0f ? (float)ticks / units : cpuR;
        cpuR = r > cpuR ? r : cpuR * 0.998f + r * 0.002f;
        if (cpuR < 20.0f) cpuR = 20.0f;
#endif
    }
    {                                   /* (0.25, COMBO 0.31's) the second core's busy time (its jobs, as it timed them)
                                         * and the first's wait at the joins, shares of the render's time, smoothed as the
                                         * platform's load is (about 16 renders): the readout's LOAD2 and WAIT */
        uint32_t per = (uint32_t)((float)n * ((float)PLAT_TICKS_PER_US * 1000000.0f / SR)), b, w;
        if (per) {
            b = c2BusyT > 4u * per ? 4u * per : c2BusyT;
            w = c1WaitT > 4u * per ? 4u * per : c1WaitT;
            c2Q12 = (c2Q12 * 15u + b * 4096u / per + 8u) / 16u;
            c1WQ12 = (c1WQ12 * 15u + w * 4096u / per + 8u) / 16u;
        }
        c2BusyT = c1WaitT = 0u;
        b = (c2Q12 * 100u + 2048u) >> 12; st.load2 = (uint8_t)(b > 255u ? 255u : b);
        w = (c1WQ12 * 100u + 2048u) >> 12; st.wait1 = (uint8_t)(w > 255u ? 255u : w);
        st.load = load_pct;
    }
}
void dabke_key_audio(int manual, int note, int vel) { if (vel) key_on(manual, note, vel, 0); else key_off(manual, note); }
void dabke_bend_audio(float bend) { par[P_BEND] = clampf(bend, -1.0f, 1.0f); }
void dabke_mod_audio(float mod) { par[P_MOD] = clampf(mod, 0.0f, 1.0f); }
void dabke_overload(void) { if (took < 16u) overloads++; }
void dabke_cores(int two) { twoCores = (uint8_t)(two != 0); }   /* (given up this start: stays so, c2Quit) */
int dabke_cpu2_quit(void) { return c2Quit; }
void dabke_cpu2_said(uint32_t *jobs, uint32_t *here, uint32_t *trips) { *jobs = c2Jobs; *here = c2Here; *trips = c2Trips; }
uint32_t dabke_drums_late(void) { return c2DrumJobs; }
#ifdef PLAT_HOST
void dabke_host_c2(int what) { if (what < 0) c2Quit = 0; else c2Inject = (uint8_t)what; }   /* (-1: as after a power-off) */
int dabke_host_move(int t, int what)    /* (0.27, dabke.h) */
{
    float v;
    t &= 7;
    switch (what) {
    case 0: v = panS[t]; break;
    case 1: v = mvPan[t]; break;
    case 2: v = chopG[t]; break;
    case 3: v = mvDep[t]; break;
    case 4: return mvSpd[t];
    case 5: return (int)(chopT & (BEAT - 1u));
    default: return mvOn;
    }
    return (int)(v * 1000.0f + (v < 0.0f ? -0.5f : 0.5f));
}
#endif
#ifdef PLAT_HOST
void dabke_host_load(int pct) { hostLoad = pct; }
int dabke_host_answer(int i, int what)  /* (0.28) ANSWER's, for the tests: voice i's notes (0), its last's onset after his
                                         * note (1, ms; -1 an arpeggio's), its key (2), its velocity (3), its place in the
                                         * field as set (4, x 100), its newest sounding: its level (5, x 1000), an echo's
                                         * (6), its side (7, x 100: left -, right +; 0 none), its last arpeggio note's
                                         * place in its 8th (8, %), his key it answered (9); and the cloud's
                                         * (i any): echoes (20), notes outside the maqam (21), answers not played (22),
                                         * echoes started on a voice sounding (23), its notes now (24), its voices
                                         * sounding (25, a bit each), the notes ARP holds (26), not played or let go (27),
                                         * played (28), paused by the load (29), his let go with one of its own sounding
                                         * (30), ARP's clock now (31, % of a beat); (0.29) answers not played: paused by
                                         * the load (32), past its line (33), past the guard's budget (34), no spare voice
                                         * (35); the load as it reads it, at its peak (36, %), now (37, %), its notes on
                                         * their way (38, tenths of a %); (0.36) the kept voice's notes started past the
                                         * cloud's own gates (41), the kept voice let go (42), a voice kept now (43) */
{
    int k, best = -1;
    uint8_t c[8];
    i = i < 0 ? 0 : i % DAB_NANS;
    switch (what) {
    case 0: return (int)AN.cnt[i];
    case 1: return AN.lms[i];
    case 2: return AN.lnote[i];
    case 3: return AN.lvel[i];
    case 4: return (int)(AN_PAN[i] * 100.0f + (AN_PAN[i] < 0.0f ? -0.5f : 0.5f));
    case 5:
    case 6:
    case 7:
        for (k = 0; k < AN_MAX; k++)        /* (its newest sounding answer, or echo) */
            if (cn[k].live && cn[k].vi == i && cn[k].rv == (what != 5) && vo[cn[k].slot].used && !vo[cn[k].slot].die &&
                (best < 0 || (int32_t)(cn[k].at - cn[best].at) > 0))
                best = k;
        if (best < 0) return what == 7 ? 0 : -1;
        if (what == 7) return cn[best].gl1 > cn[best].gr1 ? -100 : cn[best].gr1 > cn[best].gl1 ? 100 : 0;
        return (int)(fm_sqrtf((cn[best].gl1 * cn[best].gl1 + cn[best].gr1 * cn[best].gr1) * 0.5f) * 1000.0f + 0.5f);
    case 10:                            /* (0.35) its newest answer sounding: its level as its ATTACK has it now (the
                                         * envelope; a plucked one's fade in), x 1000; -1 none */
        for (k = 0; k < AN_MAX; k++)
            if (cn[k].live && cn[k].vi == i && !cn[k].rv && vo[cn[k].slot].used && !vo[cn[k].slot].die && vo[cn[k].slot].gate &&
                (best < 0 || (int32_t)(cn[k].at - cn[best].at) > 0))
                best = k;
        if (best < 0) return -1;
        {
            const voice_t *v = &vo[cn[best].slot];
            const tone_t *t = &TA[i];
            float a = MD_PLUCKED(v->model) ? 1.0f - t->atkW + t->atkW * v->ag : v->g;
            return (int)(a * 1000.0f + 0.5f);
        }
    case 8: return (int)((AN.lph[i] % (BEAT / 2u)) * 100u / (BEAT / 2u));   /* (its place in its 8th, %) */
    case 9: return AN.lkey[i];
    case 20: return (int)AN.echoes;
    case 21: return (int)AN.outside;
    case 22: return (int)AN.adrop;
    case 23: return (int)AN.eover;
    case 24: return AN.n;
    case 25: return st.cloud;
    case 26: return an_held(c, &k);
    case 27: return (int)st.an_drop;
    case 28: return (int)st.answers;
    case 29: return AN.hold != 0;
    case 30: return (int)AN.hisfirst;
    case 31: return (int)(((running ? beatFix : uaClock) % BEAT) * 100u / BEAT);
    case 32: case 33: case 34: case 35: return (int)AN.why[what - 32];
    case 36: return (int)(AN.pk + 0.5f);
    case 37: return (int)(an_meas() + 0.5f);
    case 38: return (int)(AN.pend * 10.0f + 0.5f);
    case 39: return (int)AN.varied;     /* (0.30: its notes not his key, an echo not its answer's) */
    case 40: return (int)AN.hooked;     /* (0.33: its notes an overload read let go) */
    case 41: return (int)AN.kstart;     /* (0.36: the kept voice's notes started past the cloud's own gates) */
    case 42: return (int)AN.kgone;      /* (0.36: the kept voice let go) */
    case 43: return an_kept() >= 0;     /* (0.36: a voice kept now) */
    default: return 0;
    }
}
#endif
void dabke_load(int pct)
{
#ifdef PLAT_HOST
    if (hostLoad >= 0) pct = hostLoad;
    else if (hostLoad == -2) pct = (int)(AN.hq + 0.5f);
#endif
    load_pct = (uint8_t)(pct < 0 ? 0 : pct > 255 ? 255 : pct);
}

void dabke_key(int manual, int note, int vel) { post(M_KEY, ((manual & 31) << 8) | (note & 255), vel < 0 ? 0 : vel > 127 ? 127 : vel, 0, 0, 0); }
void dabke_arp(int track, int what, float v) { post(M_ARP, track & 7, what, v, 0, 0); }
void dabke_move(int track, float pan, int speed, float depth) { post(M_MOVE, track & 7, speed, pan, depth, 0); }
void dabke_answer(int core, int mode, int npb, int chance, int rev, int amt, int cloud)   /* (0.28) */
{
    chance = chance < 0 ? 0 : chance > 100 ? 100 : chance;
    rev = rev < 0 ? 0 : rev > 100 ? 100 : rev;
    post(M_ANS, (core & 7) | (mode & 3) << 4 | (npb & 15) << 8, chance | rev << 7, (float)amt * 0.01f, (float)cloud * 0.01f, 0);
}
void dabke_answer_delay(int delay) { post(M_ANSD, delay & 3, 0, 0, 0, 0); }   /* (0.32) */
void dabke_answer_voice(int i, int model, float gain, const float *kn)   /* (0.28) */
{
    int j;
    if (i < 0 || i >= DAB_NANS) return;
    for (j = 0; j < 7; j++) sh_an[i][j] = kn ? kn[j] : 0.0f;
    post(M_ANSV, i, (model & 255) | (kn ? 256 : 0), gain, 0, 0);
}
void dabke_moves(const float *pan, const uint8_t *speed, const float *depth)
{
    int i;
    for (i = 0; i < DAB_NTRK; i++) {
        sh_mvp[i] = pan[i];
        sh_mvs[i] = speed[i];
        sh_mvd[i] = depth[i];
    }
    post(M_MOVE, -1, 0, 0.0f, 0.0f, 0.0f);
}
void dabke_press_debug(int32_t o[4])   /* (0.41) the lean as it eases, % (the most leant track's, the LEAN picture's), the
                                         * bend it makes, cents (the most bent track's by the whole instrument's range, as
                                         * up to 0.40 the whole instrument's); the tracks leant on; PRESSURE. Up to 0.40
                                         * the lean sent (of 127) */
{
    o[0] = (int32_t)(pressLean * 100.0f + 0.5f); o[1] = (int32_t)(pbendS * 100.0f); o[2] = pressTr; o[3] = (int32_t)par[P_PRESS];
}
void dabke_pressure(int tracks, float v) { post(M_PAR, P_PRESSURE, tracks & 255, v, 0, 0); }
void dabke_tpar(int track, int id, float v) { post(M_TPAR, id, track, v, 0, 0); }
void dabke_par(int id, float v) { post(M_PAR, id, 0, v, 0, 0); }   /* (a track's filter and its bass: -1 .. 1, worked
                                                                     * out on the audio side as they move) */
void dabke_ntune(int pc, int cents) { post(M_NTUNE, pc, cents, 0, 0, 0); }
void dabke_rhythms(const uint8_t *list, int n)
{
    int i;
    if (n > 4) n = 4;
    for (i = 0; i < n; i++) sh_rhy[i] = list[i];
    sh_nrhy = (uint8_t)(n < 0 ? 0 : n);
    post(M_RHY, 0, 0, 0, 0, 0);
}
void dabke_run(int go) { post(M_RUN, go, 0, 0, 0, 0); }
void dabke_sync(int go) { post(M_SYNC, go, 0, 0, 0, 0); }
void dabke_acc(int go) { post(M_ACC, go, 0, 0, 0, 0); }
void dabke_style(int backing, int bass) { post(M_STYLE, backing, bass, 0, 0, 0); }
void dabke_fill(int type) { post(M_FILL, type, 0, 0, 0, 0); }
void dabke_fade(int dir) { post(M_FADE, dir, 0, 0, 0, 0); }
void dabke_drum(int k, float level, float tune, float length) { post(M_DRUM, k, 0, level, tune, length); }
void dabke_own(int slot, const uint8_t *g, int len, int div, int bpm)
{
    int i;
    (void)bpm;
    for (i = 0; i < DAB_NDRUM * DAB_RMAX; i++) sh_own[i] = g[i];
    post(M_OWN, slot, (len & 255) | (div << 8), 0, 0, 0);
}
void dabke_track_rec(int track) { post(M_TRKREC, track, 0, 0, 0, 0); }
void dabke_take_undo(int track) { post(M_UNDO, track, 0, 0, 0, 0); }
void dabke_clear_all(void) { post(M_CLEARALL, 0, 0, 0, 0, 0); }
void dabke_loop_set(int track, const uint32_t *ev, int n, int len, int bars, const uint8_t *takes, int ntakes, int played)
{
    int i;
    if (track < 0 || track >= DAB_NTRK) return;
    if (n > DAB_LOOP_N) n = DAB_LOOP_N;
    if (n < 0) n = 0;
    for (i = 0; i < n; i++) sh_ev[track][i] = ev[i];
    for (i = 0; i < DAB_TAKES; i++) sh_takes[track][i] = takes ? takes[i] : 0;
    sh_n[track] = (uint16_t)n; sh_len[track] = (uint16_t)(len < 0 ? 0 : len); sh_bars[track] = (uint8_t)bars;
    sh_ntakes[track] = (uint8_t)ntakes;
    sh_flen[track] = (uint16_t)(played < 0 ? 0 : played);
    post(M_LOOPSET, track, 0, 0, 0, 0);
}
void dabke_step(int track, int step, int lane, int how) { post(M_STEP, track, ((step & 127) << 8) | ((how & 3) << 4) | (lane & 15), 0, 0, 0); }
void dabke_note_add(int track, int pos, int len, int note, int newlen, int alone)
{
    post(M_NADD, (track & 7) | ((note & 127) << 4) | (alone ? 1 << 11 : 0), pos, (float)len, (float)newlen, 0);
}
int dabke_sound_drum(int f, int lane) { return f >= SF_KICK && f < SF_N ? GDR[f - SF_KICK][(lane < 0 ? 0 : lane) % GN[f - SF_KICK]] : 0; }
void dabke_note_del(int track, int from, int to) { post(M_NDEL, track, from, (float)to, 0, 0); }
void dabke_track_len(int track, int two, int ticks) { post(M_TLEN, track, two, (float)ticks, 0, 0); }
void dabke_lock(int place, uint32_t lock, float unit) { post(M_LOCK, (int16_t)(lock & 0xFFFFu), (int16_t)(lock >> 16), (float)place, unit, 0); }
void dabke_lock_clear(int track, int take) { post(M_LKCLEAR, track, take, 0, 0, 0); }
void dabke_mute(int mask) { post(M_MUTE, mask & 255, 0, 0, 0, 0); }
void dabke_freeze(int track, int on) { post(M_FREEZE, track, on ? 1 : 0, 0, 0, 0); }
void dabke_freeze_kept(int track, int back) { post(M_FREEZE, track, back ? 3 : 2, 0, 0, 0); }   /* (0.38) */
void dabke_freeze_drop(int track) { post(M_FREEZE, track, 4, 0, 0, 0); }   /* (0.39) */
void dabke_loop_off(int track, int off) { post(M_LOOPOFF, track, off ? 1 : 0, 0, 0, 0); }
void dabke_track_clear(int track) { post(M_TCLEAR, track, 0, 0, 0, 0); }
void dabke_fx_off(int mask) { post(M_FXOFF, mask & 255, 0, 0, 0, 0); }
void dabke_chorus(int track, float amount) { post(M_CHO, track, 0, amount, 0, 0); }
void dabke_master_eq(float low, float mid, float high) { post(M_MEQ, 0, 0, low, mid, high); }
void dabke_reverb(int type, float size, float damp, int pre_ms) { post(M_RVB, type, pre_ms, size, damp, 0); }
void dabke_master(float level) { post(M_MASTER, 0, 0, level, 0, 0); }
void dabke_track_hit(int track, int lane, int record) { post(M_DHIT, track, (lane & 255) | (record ? 256 : 0), 0, 0, 0); }
void dabke_track_hit_audio(int track, int lane, int record) { dhit(track, lane, record); }
void dabke_track_sound(int track, int family, int index) { post(M_TSND, track, ((family & 255) << 8) | (index & 255), 0, 0, 0); }
int dabke_family_size(int f)
{
    return f == SF_LEAD || f == SF_LEFT ? MD_COUNT : f == SF_DRONE ? DAB_NDRONE : f == SF_BASS ? DAB_BASSV
           : f >= SF_KICK && f < SF_N ? DAB_DRUMV : 0;
}
int dabke_sound_drums(int f) { return f >= SF_KICK && f < SF_N ? GN[f - SF_KICK] : 0; }
static uint32_t shedK[8];               /* (0.39, the owner's "make sure no drop") DROPPED (st.shed) split by what each note
                                         * was: 0 a released note's tail, fading; 1 a key held (its finger down); 2 an
                                         * arpeggio's note (its keys down); 3 a latched arpeggio's; 4 a note REC holds; 5 a
                                         * loop's; 6 the backing's, the bass line's or the drone line's; 7 a note that
                                         * never started (no room: it gave way) */
static void shed_count(int m, int tr, int note, int gate, int started)
{
    int t = tr & 7;
    shedK[!started ? 7 : !gate ? 0 : m == R_LOOP ? 5 : m != R_KEY ? 6 : held_on(t, note) ? 4 : arp_lat(t) ? 3
          : AR[t].on ? 2 : 1]++;
}
void dabke_shed_split(uint32_t o[8])    /* (0.40) the split, since the start, for the screen reader's SHED line (app.c),
                                         * read when it asks */
{
    int k;
    for (k = 0; k < 8; k++) o[k] = shedK[k];
}
#ifdef PLAT_HOST
int dabke_host_shed(int kind) { return kind >= 0 && kind < 8 ? (int)shedK[kind] : 0; }
int dabke_host_voices(int t)            /* (the tests: the voices of track t sounding with their key or hold) */
{
    int i, c = 0;
    for (i = 0; i < NV; i++) if (vo[i].used && vo[i].tr == t && vo[i].gate && vo[i].m != R_ANS) c++;
    return c;
}
int dabke_host_drone(void) { return (int)(droneG * 1000.0f); }   /* (the drone's level now, x 1000) */
int dabke_host_cpu(int pct) { if (pct > 0) cpuScale = pct; return guard_cap; }
void dabke_host_over(int pts) { hostOver = pts; }   /* (0.29) */
int dabke_host_orn(void)                /* (the lead's sounding voices with a trill or a shake going on) */
{
    int i, c = 0;
    for (i = 0; i < NV; i++)
        if (vo[i].used && vo[i].fam == SF_LEAD && vo[i].gate && (vo[i].orn == ORN_TRILL || vo[i].shake >= 0.0f)) c++;
    return c;
}
int dabke_host_drone_note(void) { return droneNote; }
uint32_t dabke_host_lock(int i) { return i >= 0 && i < DAB_NLOCK ? lk[i] : 0; }   /* (the lock in place i, as the audio side has it) */
int dabke_host_dsound(int k) { return k >= 0 && k < DAB_NDRUM ? dtr[k] * 100 + dvar[k] : -1; }   /* (the track drum k was
                                         * last hit from x 100 + the number of the sound that played it) */
int dabke_host_lock_sums(void)          /* (its counts in step with its table: 0; else which is off) */
{
    int n[DAB_NTRK] = {0}, h[DAB_NTRK] = {0}, i, bad = 0;
    for (i = 0; i < DAB_NLOCK; i++) if (lk[i]) n[DAB_LK_TRK(lk[i])]++;
    for (i = 0; i < DAB_NLKS; i++) if (lkAt[i]) { if (!lk[lkAt[i] - 1] || lk_knob(lk[lkAt[i] - 1]) != i) bad |= 4; else h[DAB_LK_TRK(lk[lkAt[i] - 1])]++; }
    for (i = 0; i < DAB_NTRK; i++) { if (n[i] != lkN[i]) bad |= 1; if (h[i] != lkHeld[i]) bad |= 2; }
    return bad;
}
int dabke_host_par(int id) { return id >= 0 && id < P_COUNT ? (int)(par[id] * 1000.0f + (par[id] < 0.0f ? -0.5f : 0.5f)) : 0; }   /* (a knob as it sounds now, x 1000) */
int dabke_host_tpar(int t, int id)      /* (a knob or choice of track t's own sound as it sounds now, x 1000; DAB_PLAIN) */
{
    int s = sp_of(id);
    float v;
    if (t < 0 || t >= DAB_NTRK) return 0;
    if (id == DAB_PLAIN) return tplain[t];
    if (s < 0) return 0;
    v = tpar[t][s];
    return (int)(v * 1000.0f + (v < 0.0f ? -0.5f : 0.5f));
}
int dabke_host_ins(int t, int what) { float v = (what == 2 ? midDb[t & 7] : what ? INS[t & 7].drv : INS[t & 7].gh) * 1000.0f; return (int)(v + (v < 0.0f ? -0.5f : 0.5f)); }
int dabke_host_vfam(int t)              /* (the family of a note sounding on track t: -1 none) */
{
    int i;
    for (i = 0; i < NV; i++) if (vo[i].used && vo[i].tr == t && vo[i].gate && vo[i].m != R_ANS) return vo[i].fam;
    return -1;
}
#endif
void dabke_steps_set(const uint8_t *lo, const uint8_t *hi, int edited, const uint8_t *steps, int two)
{
    int t, i, k;
    for (t = 0; t < DAB_NTRK; t++) {
        for (i = 0; i < DAB_TLANE; i++)
            for (k = 0; k < DAB_TPAT / 2; k++) {
                sh_pat[t][i][k] = lo ? lo[(t * DAB_TLANE + i) * (DAB_TPAT / 2) + k] : 0;
                sh_pat[t][i][k + DAB_TPAT / 2] = hi ? hi[(t * DAB_TLANE + i) * (DAB_TPAT / 2) + k] : 0;
            }
        sh_dn[t] = steps ? steps[t] : 0;
    }
    sh_edit = (uint8_t)edited; sh_two = (uint8_t)two;
    post(M_STEPSSET, 0, 0, 0, 0, 0);
}
void dabke_hold(int on) { post(M_HOLD, on, 0, 0, 0, 0); }
void dabke_hold_off(int manual, int note) { post(M_HOLDOFF, manual, note, 0, 0, 0); }
void dabke_hold_move(int manual, int from, int to, int last)
{
    post(M_HOLDMV, ((manual & 15) << 8) | (from & 255), to, last ? 1.0f : 0.0f, 0, 0);
}
int dabke_held(int manual, int note)    /* (read from the main loop: a bit the audio side sets and clears) */
{
    return manual >= 0 && manual < NMAN && note >= 0 && note < 128 ? (int)BGET(heldK[manual], note) : 0;
}
void dabke_panic(void) { post(M_PANIC, 0, 0, 0, 0, 0); }
int dabke_idle(void) { return q_r == q_w; }

const dabke_status_t *dabke_status(void) { return &st; }
DAB41_CODE float dabke_lean(void) { return pressLean; }
const int16_t *dabke_scope(void)
{
    uint32_t w = scopeW, i;
    for (i = 0; i < DAB_SCOPE; i++) scopeOut[i] = scopeRing[(w + i) % DAB_SCOPE];
    return scopeOut;
}
int dabke_rhythm_count(void) { return DAB_NRHYTHM; }
const char *dabke_rhythm_name(int i) { return i >= 0 && i < DAB_NRHYTHM ? RHYTHMS[i].name : ""; }
const char *dabke_rhythm_group(int i) { return i >= 0 && i < DAB_NRHYTHM ? RHYTHMS[i].group : ""; }
int dabke_rhythm_bpm(int i) { return i >= 0 && i < DAB_NRHYTHM ? RHYTHMS[i].bpm : 120; }
int dabke_rhythm_grid(int i, uint8_t g[DAB_NLANE][DAB_RMAX], int *len, int *div)
{
    const rhythm_t *p;
    int k, s;
    if (i < 0 || i >= DAB_NRHYTHM) i = 0;
    p = &RHYTHMS[i];
    *len = p->len > DAB_RMAX ? DAB_RMAX : p->len;
    *div = p->div;
    for (k = 0; k < DAB_NLANE; k++)
        for (s = 0; s < DAB_RMAX; s++) {
            char c = p->lane[k] && s < *len ? p->lane[k][s] : '.';
            uint8_t v = 0;
            if (k < DAB_NDRUM) v = (uint8_t)(c == 'X' ? 3 : c == 'x' ? 2 : c == 'o' ? 1 : 0);
            else if (k == DAB_LBASS) v = (uint8_t)(c == 'r' ? 1 : c == 'f' ? 2 : c == 'o' ? 3 : c == 't' ? 4 : c == '4' ? 5 : c == '7' ? 6 : 0);
            else v = (uint8_t)(c == 'x' ? 1 : c == '_' ? 2 : 0);
            g[k][s] = v;
        }
    return *len;
}

void dabke_init(void)
{
    int i;
    for (i = 0; i <= 2048; i++) SINE[i] = fm_sinf((float)i * (TWO_PI / 2048.0f));
    mq_ready();
    for (i = 0; i < 12; i++) ntune[i] = 0;
    for (i = 0; i < 4; i++) {           /* (nothing held, no key down: a start) */
        int m;
        for (m = 0; m < NMAN; m++) { keyDn[m][i] = 0; heldK[m][i] = 0; eatK[m][i] = 0; }
    }
    for (i = 0; i < DAB_NTRK; i++) nOrd[i] = 0;
    st.hold = 0; st.held_n = 0; droneIdle = 0x7FFFFFFFu;
    /* a start: nothing waits, nothing sounds, nothing runs, nothing records, no track has anything yet. (The FM-1's
     * memory is empty at power-on; the simulator's reboot keeps it, so it is said here) */
    q_r = q_w;
    for (i = 0; i < NV; i++) vo[i].used = 0;
    {                                   /* (0.28) ANSWER as it starts: OFF, nothing waits, nothing of it sounds; ARP RATE
                                         * 8THS, CHANCE 30 %, REVERSES OFF, REVERB AMT 30 %, CLOUD 70; QANUN, OUD, ORGAN */
        uint8_t *z = (uint8_t *)&AN;
        uint32_t b;
        for (b = 0; b < sizeof AN; b++) z[b] = 0;
        z = (uint8_t *)cn;
        for (b = 0; b < sizeof cn; b++) z[b] = 0;
        AN.npb = 2; AN.chance = 0.3f; AN.amt = 0.3f; AN.cloud = 0.7f; AN.rs = 0x2545F491u;
        AN.model[0] = MD_QANUN; AN.model[1] = MD_OUD; AN.model[2] = MD_ORGAN;
        for (b = 0; b < DAB_NANS; b++) { AN.vg[b] = 1.0f; AN.plain[b] = 1; an_tone((int)b); }
        seedA[0] = 0x6C078965u; seedA[1] = 0x5D588B65u;
        st.cloud = 0; st.an_voices = 0;
    }
    for (i = 0; i < 128; i++) { lowerHeld[i] = 0; recOpen[i] = 0; }
    nLower = 0; nAcc = 0; bassNote = -1; holding = 0; chordRoot = -1; accId = -1;
    droneNote = -1; drnV[0] = drnV[1] = -1;
    one_reset(&leadO);
    for (i = 0; i < DAB_NTRK; i++) one_reset(&othO[i]);
    for (i = 0; i < DAB_NTRK; i++) {    /* (each track's arpeggio, 0.25: off, as the one arpeggio started) */
        arp_t *a = &AR[i];
        int k;
        a->on = 0; a->latch = 0; a->mode = ARP_UP; a->oct = 0; a->pat = 0; a->rep = 1; a->rate = 4;
        a->gate = 0.6f; a->swing = -1.0f;
        for (k = 0; k < 4; k++) a->down[k] = a->held[k] = a->plain[k] = 0u;
        a->n = a->nDown = a->nSnd = 0; a->nkept = 0; a->played = 0; a->sync = 1;
        st.tarp_count[i] = 0; st.tarp_step[i] = 0;
    }
    st.tarp_lat = st.tarp_kept = 0; st.arp_trk = 0; st.arp_n = 0;
    for (i = 0; i < DAB_NTRK; i++) arp_tell(i);
    running = 0; st.running = 0; fadeDir = 0; fadeG = 1.0f; droneG = 0.0f; drumLive = 0; fill = 0; inFill = 0; st.in_fill = 0;
    recTrk = -1; recWait = 0; recOver = 0; dedit = 0;
    for (i = 0; i < DAB_NTRK; i++) {
        int k;
        kt[i].n = 0; kt[i].len = 0; kt[i].bars = 0; kt[i].takes = 0; kt[i].flen = 0; kt[i].wait = 0;
        for (k = 0; k < DAB_LOOP_N / 8; k++) kt[i].snd[k] = 0;
        partLive[i] = 0; st.tstep[i] = 0;
    }
    for (i = 0; i < DAB_NLOCK; i++) lk[i] = 0;
    for (i = 0; i < DAB_NLKS; i++) { lkAt[i] = 0; st.lk_at[i] = 0; }
    for (i = 0; i < DAB_NLK; i++) lkU[i] = 0.0f;
    for (i = 0; i < DAB_NTRK; i++) { lkN[i] = 0; lkHeld[i] = 0; sndLk[i] = 0; dn[i] = 0; volS[i] = sndS[i] = 0.0f; }
    glN = 0; tl2 = 0; muteM = 0; busWas = 0; nSnap = 0; drumTake = 0; snapArm = -1;
    frz = 0; loopOff = 0; dJoin = 0; fxOff = 0; eqOn = 0; eqSet = 0; mgT = mgS = 1.0f;   /* (the one logic's: a start) */
    st.frozen = 0; st.holds = 0; st.loop_off = 0;
    for (i = 0; i < 3; i++) eqDb[i] = eqT[i] = 0.0f;
    for (i = 0; i < DAB_NTRK; i++) { st.fz_n[i] = 0; st.tlevel[i] = 0.0f; rsndS[i] = 0.0f; }
    for (i = 0; i < DAB_NTRK; i++) { st.tfam[i] = tfam[i]; st.tidx[i] = tidx[i]; pitchS[i] = 0.0f; }
    for (i = 0; i < DAB_NTRK; i++) choT[i] = choS[i] = 0.0f;
    for (i = 0; i < DAB_NTRK; i++) { INS[i].gh = INS[i].hi = INS[i].drv = 0.0f; INS[i].dka = -1.0f; ins_rest(&INS[i]); }
    for (i = 0; i < DAB_NTRK; i++) {    /* (0.27: MOVE at rest, every track's PAN at the centre, no CHOP, its SPEED 1/16) */
        mvPan[i] = mvDep[i] = panS[i] = panSs[i] = panSt[i] = 0.0f;
        panMm[i] = panMt[i] = chopG[i] = 1.0f;
        mvSpd[i] = 3;
    }
    chopT = chopBar = 0u; chopAcc = 0.0f; balE0 = balP0 = balB0 = 0.0f; mvOn = 0;
    pgGl = 0; choTailP = choTailB = 0; choStaleP = choStaleB = 1;
    for (i = 0; i < P_COUNT; i++) par[i] = 0.0f;
    par[P_LEAD] = 0.8f; par[P_LEFT] = 0.55f; par[P_BASS] = 0.75f; par[P_DRUMS] = 0.8f; par[P_DRONE] = 0.35f;
    par[P_TEMPO] = 140.0f;
    par[P_TONE] = 0.7f; par[P_BUZZ] = 0.45f; par[P_DETUNE] = 14.0f; par[P_BREATH] = 0.15f; par[P_BODY] = 0.55f;
    par[P_ATTACK] = 0.01f; par[P_RELEASE] = 0.05f; par[P_GLIDE] = 0.03f;
    par[P_VIBRATE] = 5.5f; par[P_VIBDEPTH] = 0.2f; par[P_VIBDELAY] = 0.25f; par[P_ORNSPEED] = 12.0f; par[P_ORNAMOUNT] = 0.4f;
    RV.size = rvT[1]; RV.ty = rvT[0]; RV.pre = rvT[3] * RSR; RV.key[3] = 0.0f;   /* (the reverb as set, from its
                                         * start: nothing glides in) */
    par[P_ECHOTIME] = 0.3f; par[P_ECHOFB] = 0.45f; par[P_REVERB] = 0.6f; par[P_BRIGHT] = 1.0f;   /* (the REVERB MIX
                                         * at 60: 0.22) */
    par[P_VELAMT] = 0.5f; par[P_BASSTONE] = 600.0f; par[P_BASSDECAY] = 1.0f; par[P_ACCENT] = 0.5f;
    par[P_KITTUNE] = 1.0f; par[P_KITDECAY] = 1.0f; par[P_KITTONE] = 1.0f;
    par[P_GDRUM] = par[P_GKICK] = par[P_GCLAP] = par[P_GMETAL] = 1.0f;
    for (i = 0; i < DAB_NPART; i++) {   /* (every track out of the delay as it starts; the note tracks' REVERB SEND at
                                         * 40, the bass line's 0, the drums' 12: 0.22) */
        par[P_SEND + i] = 0.0f;
        par[P_RSEND + i] = i < PART_KICK ? (i == PART_BASS ? 0.0f : 0.4f) : 0.12f;
    }
    par[P_ECHO] = 0.3f;
    clapV = -1;
    for (i = 0; i < DAB_NTRK; i++) st.trk_ev[i] = kt[i].ev;
    st.rec_track = -1;
    par[P_ARPRATE] = 4.0f; par[P_ARPOCT] = 0.0f; par[P_ARPGATE] = 0.6f; par[P_ARPREP] = 1.0f; par[P_ARPSWING] = -1.0f;
    par[P_LEFTMODEL] = (float)MD_STRINGS; par[P_BENDRANGE] = 1.0f; par[P_SCALE] = (float)0xAB5;
    for (i = 0; i < DAB_NDRUM; i++) { dlv[i] = 1.0f; dtune[i] = 1.0f; ddec[i] = 1.0f; }
    active[0] = 0; nact = 1;
    compile(0, 0);
    bq_set(&fTek, BP, 3400.0f, 2.2f); bq_set(&fKa, BP, 2600.0f, 1.8f); bq_set(&fClap, BP, 1250.0f, 1.4f);
    fClapS = fClap;
    dLate = 0; djF = 0; djRun = 1; dlNew = 0;   /* (0.40: nothing late, no job) */
    DJ[0].m = DJ[1].m = 0; DJ[0].qm = DJ[1].qm = 0;
    bq_set(&fSn, BP, 3200.0f, 0.8f); bq_set(&fRiq, BP, 900.0f, 1.0f);
    paF = svf_f(2500.0f); paHk = 1.0f - fm_expf(-TWO_PI * 170.0f / SR); paLk = 1.0f - fm_expf(-TWO_PI * 5200.0f / SR);
    st.left_root = -1; st.beats = 2; st.steps = glen[0];
    leadIdle = 0x40000000u;
    for (i = 0; i < DAB_NTRK; i++) {    /* each track's own sound as it starts: the whole instrument's (its vibrato's
                                         * phase with the whole instrument's) */
        int k;
        for (k = 0; k < NSP; k++) tpar[i][k] = par[sp_id(k)];
        tplain[i] = 0;
        vibPhT[i] = vibPh; bendST[i] = pbendST[i] = vibST[i] = vibPT[i] = 0.0f;
    }
    for (i = 0; i < DAB_NLK; i++) parN[i] = par[i];   /* (each knob's normal value: as it starts) */
    for (i = DAB_NLK; i < DAB_NLKS; i++) parN[i] = tpar[(i - DAB_NLK) / DAB_NSK][(i - DAB_NLK) % DAB_NSK];
    dsteps_tell();
    trk_tell(1);
    derive();
}

/* ===================================================================================================================
 * (0.42) THE LOOPS ON THE BEAT, LAYERS ON TOP, HALF AND DOUBLE (the owner's 12-06). All of it placed after all of 0.41's
 * (dabke.h DAB42_CODE): dabke_render calls take42 and block42 instead of take41 and block, which call those as ever;
 * trk_stop and trk_key keep 0.41's addresses, each calling its body here (trk_stop42, trk_key42: 0.41's, with 0.42's).
 *
 * A FIRST TAKE (a track with a note sound and no loop) is whole beats of the rhythm (its clock's: BEAT, what TEMPO
 * counts): from B0, the beat nearest the press that starts it (recAnchor), to B1, the beat nearest the press that ends it
 * (one beat at least, its longest at most: as many whole beats as 0.41's whole bars came to). Each note where it was
 * played against the drums (recQ, as 0.41); one played before B0 is the loop's end's (its place kept as EV42_PICK and
 * up until B1 is known); the notes sounding as it starts go in from B0. The end pressed before B1: closed at once, the
 * loop playing from B1 (its first tick there), and what is played until B1 still goes in, the keys held going on (its
 * tail: c42Tail, c42At); pressed after: it plays at once from where B1 puts it, what was played after B1 (its second
 * round, heard as he played it) not kept (c42Beat: its notes at the last beat). The rhythm stopped: the first key starts
 * the rhythm and the take, B0 the rhythm's start (0.41's trk_first_key). Its notes are turned as they go in, so that its
 * first tick is the bar line before B0 (c42Rot: B0 that many ticks after it, round the loop): 0.41's restarts put a
 * loop's first tick on a bar line (SEQ again, PLAY, a load), and so it comes back where it was played against the bar.
 *
 * A LAYER (dabke_layer: EDIT + SEQ) records on top of a loop as 0.41's REC on a loop did (recOver: the loop plays on,
 * each note where it was played), a loop stopped playing at once where it would be; the notes sounding go in from the
 * press. Ended (dabke_track_rec): kept at once, a take of the loop's. dabke_layer_off: the last take gone, the loop
 * playing on, never its first.
 *
 * SPEED (dabke_loop_speed): a loop at HALF or DOUBLE plays its own ticks half or twice as fast, the drums as they are,
 * always where (the time since its start on the grid, anc42) x (its speed) puts it, round its length; a change from the
 * next beat (there: its notes sounding let go, on from its place). 0.41's trk_run plays it, its base and next set each
 * block so that the ticks it reckons at NORMAL are those due (sched42). Kept with the jam in its first note's spare
 * bits (29, 30: SPD42_BITS, which every 0.41 load clears: a jam of 0.42's loads into 0.41 as at NORMAL) */
#define DAB42_INL __attribute__((always_inline))
#define M_LAYER42 200                   /* (0.42 messages, after all of 0.41's) a layer on track a's loop */
#define M_UNLAYER42 201                 /* its last layer gone */
#define M_SPEED42 202                   /* its speed, b (0 NORMAL, 1 HALF, 2 DOUBLE) */
#define EV42_PICK 2036u                 /* a first take's note played before B0: its place 2048 less the ticks before (a
                                         * first take's own places: under 2016) */
#define SPD42_BITS 0x60000000u          /* a loop's speed in its first note's word (DAB_EV: 29 bits) */
static DAB42_BSS uint32_t anc42[DAB_NTRK];   /* each loop's start on the grid (its place 0 then), for its speed */
static DAB42_BSS uint8_t spd42[DAB_NTRK];    /* each loop's speed (bits 0-1: 0 NORMAL, 1 HALF, 2 DOUBLE); asked for (bits
                                              * 2-3, bit 4: from the next beat) */
static DAB42_BSS uint32_t c42At;        /* a first take's B1, its end pressed before it: its tail's end */
static DAB42_BSS uint32_t c42Last;      /* the clock as the last block left it (the rhythm's stop zeroes it) */
static DAB42_BSS uint16_t c42Max;       /* a first take's longest, ticks (whole beats) */
static DAB42_BSS uint16_t c42Beat;      /* its notes as the last beat began */
static DAB42_BSS uint8_t c42On;         /* 1 + the track whose first take this is (0.42's: on the beat), recording or in
                                         * its tail */
static DAB42_BSS uint8_t c42Tail;       /* its end pressed before B1: closed, what is played until B1 going in */
static DAB42_BSS uint16_t c42Rot;       /* its B0 against the bar: the ticks from the bar line before it, round its loop.
                                         * Its notes are turned by that much as they go in (final42), so its first tick
                                         * is a bar line, where 0.41's restarts put a loop's first tick (trk_join at a
                                         * bar, trk_runs at the rhythm's start, trk_align after a load): it comes back
                                         * where it was played against the bar */
static DAB42_BSS uint8_t busy42;        /* the tracks block42 has work for, a bit each: a speed other than NORMAL or one
                                         * asked for, a loop waiting for the bar (its start on the grid when it joins);
                                         * none, and no first take on the beat (c42On): 0.41's block alone */

/* (helpers 0.41 has written into its code: written into 0.42's too, dabke.h DAB41_INL's reason) */
static DAB42_INL int32_t fdiv42(int32_t a, int32_t b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }   /* (rounded down) */
static DAB42_INL int loop_total42(void) { int t, c = 0; for (t = 0; t < DAB_NTRK; t++) c += kt[t].n; return c; }
static DAB42_INL int arp_keys42(int m)
{
    return m >= 0 && m < DAB_NTRK && m != PART_DRONE && !SF_DRUM(tfam[m]) && AR[m].on;
}
static DAB42_INL int bars_of42(int ticks)
{
    int bt = glen[0] * (DAB_TPB / (gdiv[0] ? gdiv[0] : 4)), b;
    if (bt < 1) bt = 1;
    b = (ticks + bt - 1) / bt;
    return b < 1 ? 1 : b > DAB_LOOP_BARS ? DAB_LOOP_BARS : b;
}
static DAB42_INL void release42(int m, int tr, int note)
{
    int i;
    for (i = 0; i < NV; i++) if (vo[i].used && vo[i].m == m && vo[i].tr == tr && vo[i].n == note && vo[i].gate) vo[i].gate = 0;
}
static DAB42_INL void auto_hush42(int t)
{
    if (t == PART_LEFT) { int i; for (i = 0; i < nAcc; i++) release42(R_BACK, PART_LEFT, accNotes[i]); nAcc = 0; }
    else if (t == PART_BASS && bassNote >= 0) { release42(R_BASS, PART_BASS, bassNote); bassNote = -1; }
}
static DAB42_INL void post42(int t, int a, int b)
{
    uint32_t w = q_w, nx = (w + 1u) % QN;
    if (nx == q_r) return;
    q[w].t = (uint8_t)t; q[w].a = (int16_t)a; q[w].b = (int16_t)b; q[w].f = 0.0f; q[w].g = 0.0f; q[w].h = 0.0f;
    q_w = nx;
}
static DAB42_CODE void notes_off42(int t, int from)   /* track t's notes from from on that sound: let go (0.41's trk_off,
                                                       * from 0: every one) */
{
    ktrack_t *k = &kt[t];
    int i;
    for (i = from; i < k->n; i++)
        if (k->snd[i >> 3] >> (i & 7) & 1u) { k->snd[i >> 3] &= (uint8_t)~(1u << (i & 7)); trk_note(t, (int)DAB_EV_NOTE(k->ev[i]), 0); }
    if (!from && t == PART_DRONE) droneNote = -1;
}

/* where things are */
static DAB42_CODE uint32_t place42(int t, uint32_t T, int s)   /* track t's loop at clock T at speed s: (T less its start
                                         * on the grid) x its speed, round its length; in thirds of the clock's units (a
                                         * tick: 512 of them) */
{
    uint32_t L = kt[t].len, P = L * 1024u, v;   /* (P: a whole number of its rounds at every speed, in clock units) */
    int32_t d = (int32_t)(T - anc42[t]) % (int32_t)P;
    if (d < 0) d += (int32_t)P;
    v = (uint32_t)d * 3u;
    v = s == 1 ? v / 2u : s == 2 ? v * 2u : v;
    return v % (L * 512u);
}
static DAB42_CODE int rec_at42(int t, int q)   /* where a key now goes in track t's recording, ticks; q: on the nearest
                                         * step (recQ), else as it is. As 0.41's trk_key and trk_stop reckon it; a 0.42
                                         * first take's before B0: below 0; a layer on a loop at HALF or DOUBLE: the
                                         * drums' time since the loop's start, then the loop's own (so it plays back where
                                         * it was heard) */
{
    ktrack_t *k = &kt[t];
    int s = spd42[t] & 3;
    int32_t rel;
    if (!recOver && c42On == t + 1) {
        rel = fdiv42((int32_t)(beatFix - recAnchor) * DAB_TPB, (int32_t)BEAT);
        return (int)(q ? fdiv42(rel + recQ / 2, recQ) * recQ : rel);
    }
    if (recOver && s && k->len) {
        uint32_t L = k->len, P = L * 1024u;
        int32_t d = (int32_t)(beatFix - anc42[t]) % (int32_t)P;
        if (d < 0) d += (int32_t)P;
        rel = d * DAB_TPB / (int32_t)BEAT;
        if (q) rel = (rel + recQ / 2) / recQ * recQ;
        return (int)(s == 1 ? (uint32_t)rel / 2u % L : (uint32_t)rel * 2u % L);
    }
    rel = (int32_t)(beatFix - (recOver ? k->base : recAnchor)) * DAB_TPB / (int32_t)BEAT;
    if (!q) return (int)rel;
    if (rel < 0) rel = 0;
    rel = (rel + recQ / 2) / recQ * recQ;
    if (recOver) rel %= k->len;
    return (int)rel;
}
static DAB42_CODE int playing42(int t)  /* track t's loop plays now (trk_run's ticks) */
{
    return kt[t].len && !kt[t].wait && !(recTrk == t && !recOver) && !(loopOff >> t & 1u);
}
static DAB42_CODE void pos42(int t, uint32_t T)   /* track t's loop on from T where its place puts it, at its speed: its
                                         * first tick from there (one just there plays) */
{
    ktrack_t *k = &kt[t];
    uint32_t p = place42(t, T, spd42[t] & 3), tk = (p + 511u) / 512u;
    if (spd42[t] & 3) { k->tk = (uint16_t)(tk >= k->len ? 0u : tk); return; }   /* (its base and next: sched42) */
    k->base = T - p / 3u;
    if (tk >= k->len) { tk = 0; k->base += (uint32_t)k->len * BEAT / DAB_TPB; }
    k->tk = (uint16_t)tk;
    k->next = k->base + tk * BEAT / DAB_TPB;
}
static DAB42_CODE void sched42(int t, uint32_t T)   /* a loop at HALF or DOUBLE, before each block: its base and next, so
                                         * that 0.41's trk_run, reckoning its ticks as at NORMAL, plays by T those its
                                         * place has reached, from the one it is at (its last round's end first) */
{
    ktrack_t *k = &kt[t];
    uint32_t L = k->len, due = place42(t, T, spd42[t] & 3) / 512u, tk = k->tk, b = T - due * BEAT / DAB_TPB;
    if (tk <= due + 1u) {
        if (due + 1u - tk > L / 2u + 1u) b += L * BEAT / DAB_TPB;   /* (this round played: the next one's waits) */
    } else if (due + 1u + L - tk <= L / 2u + 1u)
        b = T - (L + due) * BEAT / DAB_TPB;   /* (the end of its last round, then this one's) */
    k->base = b;
    k->next = b + tk * BEAT / DAB_TPB;
}

/* a first take on the beat */
static DAB42_CODE void held_in42(int t, int at)   /* the notes sounding on track t as its take starts, in from at, each
                                         * open until its key (or HOLD) lets it go: its keys down (not an arpeggio's:
                                         * what it plays goes in as it plays), HOLD's (not REC's, frozen, nor an
                                         * arpeggio's set) */
{
    ktrack_t *k = &kt[t];
    int m, n;
    for (m = 0; m < NMAN; m++) {
        if (KTRK(m) != t) continue;
        for (n = 0; n < 128; n++) {
            int down = BGET(keyDn[m], n) && (!arp_keys42(m) || (m < DAB_NTRK && BGET(AR[m].plain, n)));
            int held = BGET(heldK[m], n) && !(frz >> FZTRK(m) & 1u) && !(arp_keys42(m) && BGET(AR[m].held, n));
            if ((!down && !held) || recOpen[n]) continue;
            if (k->n >= DAB_LOOP_N || loop_total42() >= LOOP_POOL) { st.full++; return; }
            k->ev[k->n] = DAB_EV(at < 0 ? 2048 + at : at, 0, n);
            k->snd[k->n >> 3] &= (uint8_t)~(1u << (k->n & 7));
            recOpen[n] = (int16_t)(++k->n);
        }
    }
}
static DAB42_CODE uint32_t beat42(uint32_t now)   /* a first take's B1 for a press at now: the beat nearest it, one beat
                                         * after B0 at least, its longest at most */
{
    uint32_t b = now + BEAT / 2u - (now + BEAT / 2u) % BEAT, lo = recAnchor + BEAT;
    uint32_t hi = recAnchor + (uint32_t)c42Max / DAB_TPB * BEAT;
    if ((int32_t)(b - lo) < 0) b = lo;
    if ((int32_t)(b - hi) > 0) b = hi;
    return b;
}
static DAB42_CODE void rec_start42(int t)   /* a first take began on track t (0.41's trk_rec set it up, from the bar):
                                         * from B0 now, the notes sounding in from it */
{
    int32_t m = (int32_t)recMax * (int32_t)recBarT;   /* (0.41's longest: its whole bars) */
    c42On = (uint8_t)(t + 1); c42Tail = 0;
    spd42[t] = 0;                       /* (a new loop: NORMAL) */
    c42Max = (uint16_t)(m / DAB_TPB * DAB_TPB);
    if (c42Max > 2016u) c42Max = 2016u;
    if (c42Max < DAB_TPB) c42Max = DAB_TPB;
    recMax = 255;                       /* (0.41's trk_bar ends a first take at its bars' longest: never now; block42 at
                                         * its beat) */
    c42Beat = kt[t].n;
    if (!running) return;               /* (the first key starts the rhythm and the take, B0 the rhythm's start) */
    recAnchor = beatFix + BEAT / 2u - (beatFix + BEAT / 2u) % BEAT;
    held_in42(t, 0);
    c42Beat = kt[t].n;
    trk_tell(0);
}
static DAB42_CODE uint32_t held42(uint32_t e, int32_t upto)   /* a first take's note open until now: ending at upto
                                         * (ticks from B0), as 0.41's trk_stop ends one (recQ at least) */
{
    int32_t p = (int32_t)DAB_EV_POS(e), ln;
    if (p >= (int32_t)EV42_PICK) p -= 2048;
    ln = upto - p;
    if (ln < recQ) ln = recQ;
    return DAB_EV(DAB_EV_POS(e), ln > 2047 ? 2047 : ln, DAB_EV_NOTE(e));
}
static DAB42_CODE uint32_t final42(uint32_t e, int len)   /* a first take's note where its loop of len ticks has it:
                                         * as 0.41's trk_stop puts it (round the loop, cut at its end); one played before
                                         * B0 at the loop's end, going on round into its start. Then turned by c42Rot, so
                                         * that B0 is c42Rot ticks after the loop's first tick, a bar line */
{
    uint32_t pos = DAB_EV_POS(e), ln = DAB_EV_LEN(e), L = (uint32_t)len;
    if (pos >= EV42_PICK) { pos = L + pos - 2048u; if (ln > L) ln = L; }
    else { pos %= L; if (pos + ln > L) ln = L - pos; }
    return DAB_EV((pos + c42Rot) % L, ln, DAB_EV_NOTE(e));
}
static DAB42_CODE void rec_end42(uint32_t b1, int late, int32_t upto, int tail)   /* the first take ends: B0 to b1. late
                                         * (b1 behind now): what began after b1 not kept, and it plays from now; else from
                                         * b1. The keys held end at upto (ticks from B0); tail: they go on, and what is
                                         * played until b1 goes in (tail_key42) */
{
    int t = recTrk, i, d = gdiv[0] ? gdiv[0] : 4, g = glen[0] < 1 ? 1 : glen[0];
    ktrack_t *k = &kt[t];
    int len = (int)((b1 - recAnchor) / BEAT) * DAB_TPB;
    if (late && c42Beat < k->n) {       /* (his second round: heard, not kept) */
        k->n = c42Beat;
        for (i = 0; i < 128; i++) if (recOpen[i] > (int)k->n) recOpen[i] = 0;
    }
    if (!k->n) tail = 0;                /* (nothing played: no loop, as 0.41) */
    if (!tail)
        for (i = 0; i < 128; i++) if (recOpen[i]) {   /* the keys still held end here */
            k->ev[recOpen[i] - 1] = held42(k->ev[recOpen[i] - 1], upto);
            recOpen[i] = 0;
        }
    recTrk = -1; recWait = 0; snapArm = -1;
    c42On = (uint8_t)(tail ? t + 1 : 0); c42Tail = (uint8_t)tail; c42At = b1;
    k->len = (uint16_t)len;
    c42Rot = (uint16_t)(k->n ? (int)(recAnchor / BEAT * (uint32_t)d % (uint32_t)g) * (DAB_TPB / d) % len : 0);   /* (B0
                                         * against the bar: the leading rhythm's steps from its start to B0, as fire
                                         * counts them, step s at s / div beats, less its whole bars; round the loop) */
    for (i = 0; i < k->n; i++)          /* B0 to b1 (0.41's trk_stop: the bars begun); a key still held in the tail:
                                         * when it ends */
        if (!(tail && recOpen[DAB_EV_NOTE(k->ev[i])] == i + 1)) k->ev[i] = final42(k->ev[i], len);
    if (!k->n) k->len = 0;
    k->bars = (uint8_t)(k->len ? bars_of42(k->len) : 0);
    k->flen = k->len;
    st.tstep[t] = 0;
    if (k->len) auto_hush42(t);
    if (k->n > recFrom) {               /* something played: a take (0.41's) */
        if (k->takes >= DAB_TAKES) {
            for (i = 1; i < DAB_TAKES - 1; i++) k->take[i] = k->take[i + 1];
            takeHand[t] = (uint16_t)((takeHand[t] & 1u) | (takeHand[t] >> 1 & 0x7FFEu));
            k->takes = DAB_TAKES - 1;
        }
        takeHand[t] &= (uint16_t)~(1u << k->takes);
        k->take[k->takes++] = (uint8_t)recFrom;
    }
    recOver = 0;
    k->wait = 0; k->tk = c42Rot;         /* (at b1 its place is B0's, c42Rot) */
    k->base = b1 - (uint32_t)c42Rot * BEAT / DAB_TPB;
    anc42[t] = k->base;                 /* (its start on the grid: its place 0, a bar line, c42Rot ticks before b1) */
    for (i = k->len; i > 0 && (int32_t)(beatFix - (k->base + (uint32_t)k->tk * BEAT / DAB_TPB)) > 0; i--)   /* (late:
                                         * from now, as trk_join, round its end) */
        if (++k->tk >= k->len) { k->tk = 0; k->base += (uint32_t)k->len * BEAT / DAB_TPB; }
    k->next = k->base + (uint32_t)k->tk * BEAT / DAB_TPB;
    trk_tell(1);
}
static DAB42_CODE void tail_end42(uint32_t now)   /* a first take's tail over (at B1, or something else came): its keys
                                         * still held end at now */
{
    int t = c42On - 1, i;
    ktrack_t *k;
    int32_t upto = fdiv42((int32_t)(now - recAnchor) * DAB_TPB, (int32_t)BEAT);
    c42Tail = 0;
    if (t < 0) return;                  /* (never: c42On is set with c42Tail and kept through it) */
    k = &kt[t];
    if (upto > (int32_t)k->len) upto = k->len;
    for (i = 0; i < 128; i++) if (recOpen[i]) {
        k->ev[recOpen[i] - 1] = final42(held42(k->ev[recOpen[i] - 1], upto), k->len);
        recOpen[i] = 0;
    }
    c42On = 0;
    trk_tell(1);
}
static DAB42_CODE void tail_key42(int t, int note, int vel)   /* a key of track t in its first take's tail (closed, B1 to
                                         * come): it goes in as one before the press did, where it was played (on B1:
                                         * B0's place, where the loop plays from; before B0, an early end pressed before
                                         * B0 itself: at the loop's end, as trk_key42 keeps it) */
{
    ktrack_t *k = &kt[t];
    int at = rec_at42(t, 1);
    if (vel) {
        if (recOpen[note]) { k->ev[recOpen[note] - 1] = final42(k->ev[recOpen[note] - 1], k->len); recOpen[note] = 0; }   /* (as
                                         * 0.41: the same key again before its letting go, the one before kept unheard) */
        if (at < (int)EV42_PICK - 2048) return;   /* (more than half a beat before B0: never, as trk_key42) */
        if (k->n >= DAB_LOOP_N || loop_total42() >= LOOP_POOL) { st.full++; return; }
        k->ev[k->n] = DAB_EV(at < 0 ? 2048 + at : at, 0, note);   /* (before B0: EV42_PICK and up, final42's) */
        recOpen[note] = (int16_t)(++k->n);
        trk_tell(0);
    } else if (recOpen[note]) {
        k->ev[recOpen[note] - 1] = final42(held42(k->ev[recOpen[note] - 1], at), k->len);
        recOpen[note] = 0;
    }
}
static DAB42_CODE void rec_force42(void)   /* a first take ended by something else than its own press (the rhythm's
                                         * stop, another take, its sound a drum's now, a layer): at the beat nearest now,
                                         * the keys held ending now */
{
    uint32_t now = running ? beatFix : c42Last, b1 = beat42(now);
    if ((int32_t)(b1 - now) > 0) rec_end42(b1, 0, fdiv42((int32_t)(now - recAnchor) * DAB_TPB, (int32_t)BEAT), 0);
    else rec_end42(b1, 1, (int32_t)((b1 - recAnchor) / BEAT) * DAB_TPB, 0);
}
static DAB42_CODE void rec_press42(void)   /* the press that ends a first take: at B1, the beat nearest it */
{
    uint32_t b1 = beat42(beatFix);
    if ((int32_t)(b1 - beatFix) > 0) rec_end42(b1, 0, 0, 1);   /* (before B1: closed now, its tail until B1) */
    else rec_end42(b1, 1, (int32_t)((b1 - recAnchor) / BEAT) * DAB_TPB, 0);
}

/* trk_stop's and trk_key's bodies (0.41's, as they were, with 0.42's) */
static DAB42_CODE void trk_stop42(void)   /* the recording stops at once; what was played stays */
{
    int t = recTrk, i;
    ktrack_t *k;
    if (t < 0) return;
    if (c42On == t + 1 && !recOver && !recWait && !SF_DRUM(tfam[t])) { rec_force42(); return; }   /* (0.42) */
    recTrk = -1; recWait = 0; snapArm = -1;
    if (SF_DRUM(tfam[t])) { trk_tell(0); return; }
    k = &kt[t];
    for (i = 0; i < 128; i++) if (recOpen[i]) {   /* the keys still held end here */
        uint32_t *e = &k->ev[recOpen[i] - 1];
        int32_t rel = (int32_t)rec_at42(t, 0);   /* (0.42: a layer at HALF or DOUBLE in its own time; else 0.41's) */
        int32_t ln = rel - (int32_t)DAB_EV_POS(*e);
        if (recOver && k->len) ln = ((ln % (int32_t)k->len) + (int32_t)k->len) % (int32_t)k->len;
        if (ln < recQ) ln = recQ;
        *e = DAB_EV(DAB_EV_POS(*e), ln > 2047 ? 2047 : ln, DAB_EV_NOTE(*e));
        recOpen[i] = 0;
    }
    if (!recOver) {                     /* the first take: the bars begun, whole (0.42: one with nothing played, its
                                         * first key not come) */
        k->bars = (uint8_t)(recBars < 1 ? 1 : recBars);
        k->len = (uint16_t)(k->bars * recBarT);
        for (i = 0; i < k->n; i++) {
            uint32_t e = k->ev[i], pos = DAB_EV_POS(e) % k->len, ln = DAB_EV_LEN(e);
            if (pos + ln > k->len) ln = k->len - pos;
            k->ev[i] = DAB_EV(pos, ln, DAB_EV_NOTE(e));
        }
        if (!k->n) k->len = 0, k->bars = 0;
        k->wait = k->len > 0;
        k->flen = k->len;
        st.tstep[t] = 0;
        if (k->len) auto_hush42(t);
    }
    if (k->n > recFrom) {               /* something played: a take */
        if (k->takes >= DAB_TAKES) {    /* (too many: the oldest two become one) */
            for (i = 1; i < DAB_TAKES - 1; i++) k->take[i] = k->take[i + 1];
            takeHand[t] = (uint16_t)((takeHand[t] & 1u) | (takeHand[t] >> 1 & 0x7FFEu));
            k->takes = DAB_TAKES - 1;
        }
        takeHand[t] &= (uint16_t)~(1u << k->takes);
        k->take[k->takes++] = (uint8_t)recFrom;
    }
    recOver = 0;
    trk_tell(1);
}
static DAB42_CODE void trk_key42(int t, int note, int vel)   /* a key of track t while it records: a note opened (vel)
                                         * or closed (0.42: rec_at42's place; a first take's before B0 kept apart) */
{
    int at, c42;
    ktrack_t *k;
    if (recTrk < 0 && c42Tail && c42On == t + 1) { tail_key42(t, note, vel); return; }   /* (0.42: a first take's tail) */
    if (recTrk != t || recWait || t < 0 || t >= DAB_NTRK || SF_DRUM(tfam[t])) return;
    k = &kt[t];
    c42 = !recOver && c42On == t + 1;
    at = rec_at42(t, 1);
    if (vel) {
        if (recOpen[note]) recOpen[note] = 0;
        if (k->n >= DAB_LOOP_N || loop_total42() >= LOOP_POOL || at > 2047 ||
            (!recOver && (c42 ? at >= (int)c42Max || at < (int)EV42_PICK - 2048 : at >= recMax * recBarT))) {
            if (k->n >= DAB_LOOP_N || loop_total42() >= LOOP_POOL) st.full++;
            return;
        }
        k->ev[k->n] = DAB_EV(at < 0 ? 2048 + at : at, 0, note);
        recOpen[note] = (int16_t)(++k->n);
        trk_tell(0);
    } else if (recOpen[note]) {
        uint32_t *e = &k->ev[recOpen[note] - 1];
        int p = (int)DAB_EV_POS(*e), ln;
        if (c42 && p >= (int)EV42_PICK) p -= 2048;
        ln = recOver ? (at - p + k->len) % k->len : at - p;
        if (ln < recQ) ln = recQ;
        *e = DAB_EV(DAB_EV_POS(*e), ln > 2047 ? 2047 : ln, note);
        recOpen[note] = 0;
    }
}

/* layers */
static DAB42_CODE void layer42(int t)   /* EDIT + SEQ: a layer recording on top of track t's loop, now */
{
    ktrack_t *k;
    uint8_t b;
    int i, d0, d, r;
    if (t < 0 || t >= DAB_NTRK || SF_DRUM(tfam[t]) || !kt[t].len || recTrk == t) return;
    trk_stop();                         /* (a take on another track ends, as REC ends it) */
    if (!running) {                     /* (the rhythm starts with it: every loop from its start) */
        set_run(1);
        for (i = 0; i < DAB_NTRK; i++) anc42[i] = kt[i].base;
    }
    k = &kt[t]; b = (uint8_t)(1u << t);
    if ((loopOff & b) || k->wait) pos42(t, beatFix);   /* (stopped: on at once, where it would be) */
    k->wait = 0;
    loopOff &= (uint8_t)~b; dJoin &= (uint8_t)~b; st.loop_off = loopOff;
    d0 = gdiv[0] ? gdiv[0] : 4; d = d0; r = AR[t].rate < 1 ? 4 : AR[t].rate > 8 ? 8 : AR[t].rate;
    if (arp_keys42(t) && r > d0 && r % d0 == 0) d = r;   /* (its steps: as a first take's, 0.41's trk_grid) */
    recQ = (uint8_t)(DAB_TPB / d);
    recTrk = (int8_t)t; recWait = 0; recOver = 1; recFrom = k->n;
    for (i = 0; i < 128; i++) recOpen[i] = 0;
    held_in42(t, rec_at42(t, 1));       /* (the notes sounding: in from now) */
    trk_tell(0);
}
static DAB42_CODE void unlayer42(int t)   /* its last layer gone (one recording: that one first), the loop playing on */
{
    ktrack_t *k;
    int i;
    if (t < 0 || t >= DAB_NTRK || SF_DRUM(tfam[t])) return;
    k = &kt[t];
    if (recTrk == t && recOver) {       /* (the layer the press began: nothing of it kept) */
        for (i = 0; i < 128; i++) recOpen[i] = 0;
        recTrk = -1; recWait = 0; recOver = 0;
        notes_off42(t, recFrom);
        k->n = recFrom;
    }
    if (recTrk != t && k->takes > 1) {
        notes_off42(t, k->take[k->takes - 1]);
        k->n = k->take[--k->takes];
    }
    trk_tell(1);
}

/* speed */
static DAB42_CODE void speed_now42(int t, uint32_t Tb)   /* track t's loop at the speed asked for, from Tb (a beat):
                                         * its notes sounding let go, on from where its place there puts it */
{
    spd42[t] = (uint8_t)(spd42[t] >> 2 & 3);
    notes_off42(t, 0);
    pos42(t, Tb);
}

/* each message, each block */
static DAB42_INL uint8_t busy_of42(void)   /* the tracks block42 has work for (busy42) */
{
    uint8_t b = 0;
    int t;
    for (t = 0; t < DAB_NTRK; t++) if (spd42[t] || kt[t].wait) b |= (uint8_t)(1u << t);
    return b;
}
static DAB42_CODE void take42(const msg_t *m)   /* a message: 0.42's here, the rest as 0.41's take41 takes it */
{
    uint32_t b[DAB_NTRK], T = beatFix;
    int t, was = recTrk, run = running;
    if (c42Tail && m->t != M_KEY && m->t != M_PAR && m->t != M_TPAR)   /* (a first take's tail: over with anything else
                                         * than a key or a knob) */
        tail_end42(running ? beatFix : c42Last);
    if (m->t == M_LAYER42) { layer42(m->a); return; }
    if (m->t == M_UNLAYER42) { unlayer42(m->a); return; }
    if (m->t == M_SPEED42) {
        if (m->a >= 0 && m->a < DAB_NTRK && m->b >= 0 && m->b <= 2 && kt[m->a].len && !SF_DRUM(tfam[m->a])) {
            spd42[m->a] = (uint8_t)((spd42[m->a] & 3) | m->b << 2 | 16);
            busy42 |= (uint8_t)(1u << m->a);
        }
        return;
    }
    if (m->t == M_TRKREC && c42On && recTrk + 1 == c42On && !recOver && !recWait && (m->a < 0 || m->a == recTrk)) {
        rec_press42();                  /* (a first take's end: on its beat) */
        return;
    }
    for (t = 0; t < DAB_NTRK; t++) b[t] = kt[t].base;
    take41(m);
    if (c42On && !c42Tail && (recTrk + 1 != c42On || recOver)) c42On = 0;   /* (it ended another way: undone, cleared;
                                         * not its tail's: a key, a knob) */
    if (m->t == M_TRKREC && recTrk >= 0 && recTrk != was && !recOver && !SF_DRUM(tfam[recTrk])) rec_start42(recTrk);
    if (m->t == M_LOOPSET && m->a >= 0 && m->a < DAB_NTRK) {   /* (a kept loop: its speed, from its first note's word) */
        ktrack_t *kk = &kt[m->a];
        uint32_t s = sh_ev[m->a][0] >> 29 & 3u;
        if (s > 2u || !kk->n) s = 0;
        spd42[m->a] = (uint8_t)s;
        if (kk->n) kk->ev[0] = (kk->ev[0] & ~SPD42_BITS) | s << 29;
    }
    if (running && (!run || (int32_t)(beatFix - T) < 0)) {   /* (the rhythm started: every loop from its start) */
        for (t = 0; t < DAB_NTRK; t++) anc42[t] = kt[t].base;
    } else
        for (t = 0; t < DAB_NTRK; t++)
            if (kt[t].base != b[t]) {   /* (0.41's code put it on again: its start there) */
                anc42[t] = kt[t].base;
                if ((spd42[t] & 3) && running && playing42(t)) pos42(t, beatFix);
            }
    busy42 = busy_of42();               /* (a loop waiting for the bar now, a kept loop's speed; the messages above
                                         * only end such things, M_SPEED42 begins one) */
}
static DAB42_CODE void block42(int32_t *lr, int n, float gain)   /* a block: 0.41's, the loops' beats and speeds round
                                         * it. Nothing of 0.42's at work (no first take on the beat, busy42 none): 0.41's
                                         * block alone, the clock kept (c42Last) */
{
    uint32_t T = beatFix, Ta = T, Tb;
    int t, cross = 0;
    uint8_t waiting = 0;
    if (!c42On && !busy42) {            /* (every speed NORMAL, none asked for: the first note's bits clear already) */
        block(lr, n, gain);
        c42Last = beatFix;
        return;
    }
    if (running) {                      /* (the clock as block will leave it: its own sum) */
        float a = beatAcc + par[P_TEMPO] / 60.0f / SR * (float)n * (float)BEAT;
        Ta = T + (uint32_t)a;
        cross = Ta / BEAT != T / BEAT;
    }
    Tb = Ta - Ta % BEAT;                /* (the beat it crosses) */
    if (c42Tail && (!running || (int32_t)(Ta - c42At) >= 0))   /* a first take's tail: over at B1 (the loop's first tick,
                                         * in this block) */
        tail_end42(running ? c42At : c42Last);
    if (running && c42On && recTrk + 1 == c42On && !recOver && !recWait) {   /* a first take on the beat: at its longest,
                                         * it ends there */
        uint32_t end = recAnchor + (uint32_t)c42Max / DAB_TPB * BEAT;
        if (cross) c42Beat = kt[recTrk].n;
        if ((int32_t)(Ta - end) >= 0) rec_end42(end, 0, (int32_t)((end - recAnchor) / BEAT) * DAB_TPB, 0);
    }
    for (t = 0; t < DAB_NTRK; t++) {
        ktrack_t *k = &kt[t];
        uint32_t want;
        if (!k->len) spd42[t] = 0;      /* (no loop: a new one starts NORMAL) */
        if (spd42[t] & 16) {            /* (asked for: from the next beat while it plays) */
            if (!running || !playing42(t)) spd42[t] = (uint8_t)(spd42[t] >> 2 & 3);
            else if (cross) speed_now42(t, Tb);
        }
        want = (uint32_t)(spd42[t] & 16 ? spd42[t] >> 2 & 3 : spd42[t] & 3) << 29;
        if (k->n && (recTrk != t || recOver) && (k->ev[0] & SPD42_BITS) != want) {   /* (kept with the jam) */
            k->ev[0] = (k->ev[0] & ~SPD42_BITS) | want;
            st.loop_ver++;
        }
        if (running && (spd42[t] & 3) && playing42(t)) sched42(t, Ta);
        if (k->wait) waiting |= (uint8_t)(1u << t);
    }
    block(lr, n, gain);
    c42Last = beatFix;
    for (t = 0; t < DAB_NTRK; t++)      /* (a loop that waited for the bar and plays from it: its start there) */
        if ((waiting >> t & 1u) && !kt[t].wait && kt[t].len) anc42[t] = kt[t].base;
    busy42 = busy_of42();
}

/* the main loop's */
DAB42_CODE void dabke_layer(int track) { post42(M_LAYER42, track, 0); }
DAB42_CODE void dabke_layer_off(int track) { post42(M_UNLAYER42, track, 0); }
DAB42_CODE void dabke_loop_speed(int track, int speed) { post42(M_SPEED42, track, speed); }
DAB42_CODE int dabke_loop_speed_of(int track)
{
    uint8_t s = spd42[track & 7];
    return s & 16 ? s >> 2 & 3 : s & 3;
}
DAB42_CODE int dabke_loop_beats(int track)   /* track's loop: whole beats, not whole bars (0.42's takes): its beats (said
                                              * so); else 0 (said in bars, as 0.41) */
{
    int L = kt[track & 7].len, bt = glen[0] * (DAB_TPB / (gdiv[0] ? gdiv[0] : 4));
    return L && L % DAB_TPB == 0 && (bt < 1 || L % bt) ? L / DAB_TPB : 0;
}

/* ---- (0.43) POLY GLIDE (the owner's 12-09: "I set PLAY to POLY and turned GLIDE up on track 5 with LEFT HAND VIOLIN,
 * and nothing slid": up to 0.42 only a lead sound's notes glide, from the last lead note, the voice's own glide easing
 * it out). RAGA MEOW 0.47's GLIDE (ONLY IN POLY), copied (fm1-meend app/meend.c pv_start, pv_from, pv_note, sound,
 * meend_slide_time, meend_curve): on, on a track whose PLAY is POLY, a new note of its keys, its arpeggio or its loop
 * slides in from the note of its track sounding nearest it (where that note is now, a slide's where the slide is), else
 * from the track's last note, when that began or its key went up under 1.5 s before; never one started under 40 ms after
 * the track's last (the notes of a chord, pressed together), nor one within half a cent of where it would come from.
 * Over RAGA MEOW's time, the track's GLIDE as its SLIDE TIME: a fourth in GLIDE's time, a distance d in GLIDE x
 * (d / a fourth)^0.9, 35 ms at least; on RAGA MEOW's curve at its SHAPE as it starts, 75 (PG_SHAPE). DABKE's own: GLIDE
 * at 0 slides nothing (RAGA MEOW's SLIDE TIME has no 0); a slide over two octaves is none (0.42's glide's bound); a
 * DOUBLE's octave slides with its note; the track's last note and its moments are kept while POLY GLIDE is on (RAGA
 * MEOW keeps them always: a note just after turning it on slides from none). Off, or PLAY not POLY: 0.42's glide, to the
 * bit (glide43: start()'s lead glide as 0.42 wrote it), and block43 0.42's block, its frames counted. The slide is carried
 * by the voice's own glide (render_voice eases gl by its GLIDE each block, then sounds it): before each block block43
 * sets gl so that, eased, it is where the curve is at the block's end, on the slide's own time (RAGA MEOW's t, counted
 * after each block: the voice's age starts again on a LEGATO move). The panel's switch, a bit a track, kept with the
 * jam: dabke_poly_glide, given with each track's sound ---- */
#define PV43_CURVE(u) ((1.0f - PG_SHAPE) * (u) + PG_SHAPE * (u) * (u) * (u) * ((u) * ((u) * 6.0f - 15.0f) + 10.0f))
                                        /* (RAGA MEOW's meend_curve at SHAPE 75) */
static DAB43E_BSS volatile uint8_t pvOn43;   /* the tracks with POLY GLIDE on, a bit each (the panel's, dabke_poly_glide) */
static DAB43E_BSS uint8_t pvHas43;       /* the tracks with a last note (pvLast43) */
static DAB43E_BSS uint16_t pvSl43;       /* the voices sliding, a bit each */
static DAB43E_BSS uint16_t pvWt43;       /* the voices of a POLY GLIDE track's keys (or loop) whose key is down, a bit each:
                                         * its going up is the track's last moment (RAGA MEOW's last_at at a key's up) */
static DAB43E_BSS uint32_t pvClk43;      /* the frames made, a block at a time (RAGA MEOW's clk) */
static DAB43E_BSS float pvSec43;         /* the block's length, s */
static DAB43E_BSS float pvOff43[NV];     /* each voice's slide: where it starts against its note (semitones), */
static DAB43E_BSS float pvDur43[NV];     /* its time (s), */
static DAB43E_BSS float pvT43[NV];       /* the time it has sounded (s: RAGA MEOW's t), */
static DAB43E_BSS float pvNow43[NV];     /* where it is now (semitones against the note) */
static DAB43E_BSS uint32_t pvAge43[NV];  /* the note on the voice (its vage) as its slide or its key's watch began */
static DAB43E_BSS uint8_t pvN43[NV];     /* its key */
static DAB43E_BSS uint8_t pvTr43[NV];    /* its track */
static DAB43E_BSS float pvLast43[DAB_NTRK];   /* each track's last note's pitch (RAGA MEOW's lastc) */
static DAB43E_BSS uint32_t pvLastAt43[DAB_NTRK];   /* when it began or its key went up (last_at) */
static DAB43E_BSS uint32_t pvLastOn43[DAB_NTRK];   /* when the track's last note began (last_on) */
static DAB43E_CODE void glide43(int slot, int lead, float last)   /* start()'s: the note just started on voice slot (and
                                         * its octave's layer, the voice started after it, vo_age): its glide. lead:
                                         * start()'s (a lead sound's note of the keys or the loop), last: lastPitch */
{
    voice_t *v = &vo[slot], *d = 0;
    int t = v->tr & 7, i, keyed = v->m == R_KEY || v->m == R_LOOP;
    if (vo_age != v->vage)              /* (its DOUBLE's octave: the voice started next) */
        for (i = 0; i < NV; i++)
            if (vo[i].used && vo[i].vage == vo_age) d = &vo[i];
    if (keyed && (pvOn43 >> t & 1u) && (int)tpar[t][S_PLAY] == 2) {   /* POLY GLIDE on a POLY track's note: RAGA MEOW's
                                         * pv_start */
        float c = v->base, from = 0.0f, k1 = 1.0f - KT[t].glideK;
        int has = 0;
        if (pvClk43 - pvLastOn43[t] >= (uint32_t)(0.04f * SR)) {   /* (not within a chord) pv_from: the track's note
                                         * sounding nearest it, else its last within 1.5 s */
            float bd = 1e9f;
            for (i = 0; i < NV; i++) {
                voice_t *x = &vo[i];
                float p;
                if (x == v || x == d || !x->used || x->die || (x->tr & 7) != t || x->oct || (x->m != R_KEY && x->m != R_LOOP))
                    continue;
                /* (where its slide is only while the note on it is the one that slid, as block43 asks: in the messages
                 * of one render, before block43 has looked, its voice may be freed and taken again by a note 0.42's
                 * way, or moved to another key by a loop's LEGATO, its mark still on: the code review's, 12-09) */
                p = x->base + ((pvSl43 >> i & 1u) && x->vage == pvAge43[i] && x->n == pvN43[i] ? pvNow43[i] : x->gl);
                if (fm_fabsf(p - c) < bd) {
                    bd = fm_fabsf(p - c);
                    from = p;
                    has = 1;
                }
            }
            if (!has && (pvHas43 >> t & 1u) && pvClk43 - pvLastAt43[t] < (uint32_t)(1.5f * SR)) {
                from = pvLast43[t];
                has = 1;
            }
        }
        pvLastOn43[t] = pvClk43;
        for (i = 0; i < 2; i++) {       /* (its voice and its octave's: a note watched there, gone now: its track's last
                                         * moment; no slide of another note) */
            voice_t *x = i ? d : v;
            int s;
            if (!x) continue;
            s = (int)(x - vo);
            if ((pvWt43 >> s & 1u) && pvAge43[s] != x->vage) pvLastAt43[pvTr43[s] & 7] = pvClk43;
            pvWt43 &= (uint16_t)~(1u << s);
            pvSl43 &= (uint16_t)~(1u << s);
        }
        pvWt43 |= (uint16_t)(1u << slot);   /* (its key's going up: the track's last moment) */
        pvAge43[slot] = v->vage; pvN43[slot] = v->n; pvTr43[slot] = (uint8_t)t;
        if (has && fm_fabsf(from - c) > 0.005f && fm_fabsf(from - c) <= 24.0f && k1 > 0.0f) {   /* pv_note: fresh at
                                         * from, sliding to it (meend_slide_time) */
            float off = from - c, dur = tpar[t][S_GLIDE] * fm_powf(fm_fabsf(off) * (100.0f / 498.045f), 0.9f), u, g;
            if (dur < 0.035f) dur = 0.035f;
            u = (pvSec43 > 0.0f ? pvSec43 : (float)BS / SR) / dur;   /* (its first block's place on the curve) */
            g = off * (1.0f - PV43_CURVE(u < 1.0f ? u : 1.0f));
            for (i = 0; i < 2; i++) {
                voice_t *x = i ? d : v;
                int s;
                if (!x) continue;
                s = (int)(x - vo);
                pvOff43[s] = off; pvDur43[s] = dur; pvT43[s] = 0.0f; pvNow43[s] = g;
                pvAge43[s] = x->vage; pvN43[s] = x->n; pvTr43[s] = (uint8_t)t;
                pvSl43 |= (uint16_t)(1u << s);
                x->gl = g / k1;         /* (eased by render_voice: there) */
            }
        }
        pvLast43[t] = c;
        pvLastAt43[t] = pvClk43;
        pvHas43 |= (uint8_t)(1u << t);
        if (lead) lastPitch = v->base;  /* (where 0.42's lead glide goes from next, as 0.42 keeps it) */
        return;
    }
    if (lead) {                         /* 0.42's (start()'s up to 0.42, to the bit): from the last lead note */
        float from = last;
        if (KT[t].glideK < 1.0f) v->gl = from - v->base;
        if (v->gl > 24.0f || v->gl < -24.0f) v->gl = 0.0f;
        lastPitch = v->base;
        if (d) d->gl = v->gl;
    }
}
static DAB43E_CODE void block43(int32_t *lr, int n, float gain)   /* a block: 0.42's, each slide where its curve is
                                         * first (the keys gone up: their tracks' last moment). POLY GLIDE off on every
                                         * track: 0.42's block, its frames counted */
{
    float sec = (float)n / SR;
    int i;
    pvSec43 = sec;
    if (pvSl43 | pvWt43)
        for (i = 0; i < NV; i++) {
            voice_t *x = &vo[i];
            uint16_t b = (uint16_t)(1u << i);
            int same = x->used && x->vage == pvAge43[i] && x->n == pvN43[i];   /* (the note as it began: not another on
                                         * its voice, nor moved to another key: 0.42's LEGATO, a held note's octave) */
            if ((pvWt43 & b) && !(same && x->gate)) {
                pvLastAt43[pvTr43[i] & 7] = pvClk43;
                pvWt43 &= (uint16_t)~b;
            }
            if (pvSl43 & b) {
                float k1 = 1.0f - KT[x->tr & 7].glideK, u, g;
                if (!same) {
                    pvSl43 &= (uint16_t)~b;
                    continue;
                }
                u = (pvT43[i] + sec) / pvDur43[i];   /* (at the end of the block it sounds now) */
                if (u >= 1.0f || k1 <= 0.0f) {   /* (there; or GLIDE turned to 0 on the way: there at once) */
                    x->gl = 0.0f;
                    pvNow43[i] = 0.0f;
                    pvSl43 &= (uint16_t)~b;
                    continue;
                }
                pvNow43[i] = pvOff43[i] * (1.0f - PV43_CURVE(u));
                g = pvNow43[i] / k1;
                if (!(g < 47.0f && g > -47.0f)) {   /* (a note's state stays in range: v_sane) */
                    x->gl = 0.0f;
                    pvSl43 &= (uint16_t)~b;
                    continue;
                }
                x->gl = g;
            }
        }
    block42(lr, n, gain);
    pvClk43 += (uint32_t)n;
    if (pvSl43)                         /* (each slide's time: the block it sounded, a note started in it too) */
        for (i = 0; i < NV; i++)
            if (pvSl43 >> i & 1u) pvT43[i] += sec;
}
DAB43E_CODE void dabke_poly_glide(int track, int on)
{
    uint8_t b;
    if (track < 0 || track >= DAB_NTRK) return;
    b = (uint8_t)(1u << track);
    pvOn43 = (uint8_t)(on ? pvOn43 | b : pvOn43 & ~b);
}
#ifdef PLAT_HOST
int dabke_host_pglide(int track, int what)
{
    int t = track & 7, i, best = -1, n = 0;
    if (what == 0) return pvOn43 >> t & 1u;
    for (i = 0; i < NV; i++) {
        const voice_t *x = &vo[i];
        if (!x->used || (x->tr & 7) != t || (x->m != R_KEY && x->m != R_LOOP)) continue;
        if (pvSl43 >> i & 1u) n++;      /* (its notes sliding: a DOUBLE's octave too) */
        if (!x->oct && (best < 0 || (int32_t)(x->vage - vo[best].vage) > 0)) best = i;
    }
    if (what == 4) return n;
    if (best < 0) return what == 1 ? 0 : -1;
    if (what == 1) {
        float o = (pvSl43 >> best & 1u) ? pvNow43[best] : vo[best].gl;
        return (int)(o * 100.0f + (o < 0.0f ? -0.5f : 0.5f));
    }
    if (what == 2) return pvSl43 >> best & 1u;
    return (pvSl43 >> best & 1u) ? (int)(pvDur43[best] * 1000.0f + 0.5f) : 0;
}
#endif

/* ---- (0.44) ARP ORDER MAQAM (the owner's 12-16: the arpeggio's order as the maqam's scale; one key held, the maqam up
 * and down). The maqam the MAQAM page has chosen, on its root, as the engine has it (P_SCALE: its keys, a bit each
 * from C; none: the major scale, as scale_mask reads it). From the lowest key of the arpeggio's set (that key itself, or
 * when it is none of the maqam's, the maqam's nearest key under it) the maqam's keys up over OVER's octaves to the same
 * key at the top, then down, the top and the bottom once each (UP DOWN's shape): on one octave D Eh F G A Bb C D' C Bb A
 * G F Eh, then D again. OVER as every order has it: 2 UP two octaves up from the key; 2 DOWN from the octave under it
 * to the one over it; 2 BOTH WAYS from the octave under it to two over it. Each note is its key, so its quarter tone is
 * the key's (key_pitch, ntune), as his hand plays it. Read at each note: another maqam or root while it plays, and the
 * notes after are the new maqam's. arp_tick works out the tick as for UP (its pattern, rest, accent, REPEAT, LENGTH,
 * SWING, PLAY's one note at a time; MAQAM is none of its cases) and calls this where 0.43 called arp_sound; any other
 * order's note goes on to arp_sound as it came. The place in the run: the set's notes played (a->played, counted in
 * arp_tick before it calls this, REPEAT times each, as UP counts them). Integers only, no table, no static: its code
 * alone, in .dab44_text (dabke.h DAB44E_CODE) ---- */
static DAB44E_CODE void arp_sound44(int t, int note, int vel, uint32_t off, int one)
{
    const arp_t *a = &AR[t & 7];
    if (a->mode == ARP_MAQAM && a->n > 0) {
        uint32_t m = (uint32_t)par[P_SCALE] & 0xFFFu, o = a->oct, rep = a->rep < 1 ? 1u : a->rep, down, noct, cnt = 0,
                 per, q, i, d, k;
        int key = a->notes[0], pc;
        if (!m) m = 0xAB5u;
        if (o >= (uint32_t)ARPO_N) o = 0;
        down = 0x1900u >> (2u * o) & 3u;                /* (OVER's octaves under the key: arp_tick's OLO, negated) */
        noct = (0x10E4u >> (2u * o) & 3u) + down + 1u;  /* (its octaves in all: OHI - OLO + 1) */
        for (k = 0; k < 12u; k++) cnt += m >> k & 1u;
        pc = key % 12;
        while (!(m >> pc & 1u)) {                      /* (a key not the maqam's: its nearest key under it) */
            key--;
            pc = pc ? pc - 1 : 11;
        }
        per = 2u * cnt * noct;                          /* (cnt x noct steps up to the top, as many down) */
        q = (a->played - 1u) / rep % per;
        i = q <= per / 2u ? q : per - q;                /* (the maqam's i-th key from the bottom) */
        for (d = 0, k = 0;; d++)                        /* (its place in its octave: d keys over the bottom's) */
            if (m >> ((uint32_t)pc + d) % 12u & 1u) {
                if (k == i % cnt) break;
                k++;
            }
        note = key + 12 * ((int)(i / cnt) - (int)down) + (int)d;
    }
    arp_sound45(t, note, vel, off, one);   /* (0.45; up to 0.44 arp_sound) */
}

/* ---- (0.45) FIXES (two readings of 0.44's code, 12-18 and 12-19, each fault first shown in the simulator:
 * checks/t45). Each is here, called where 0.44 called the function it goes on to, so 0.44's own code stays as it was,
 * where it was (dabke.h DAB45E_CODE). The small helpers are written into it, so none of 0.44's gets a copy ---- */

/* A block, with the arpeggios' notes over the rhythm's start or stop. Each of them ends when a clock passes the time
 * written with it: the rhythm's while it runs, another (uaClock) while it is stopped. Up to 0.44 the times stayed the old
 * clock's: after PLAY's stop one note of an arpeggio sounded on, about as long as the rhythm had played (a frozen
 * arpeggio without LATCH, keys lifted as the song ends, a fade's end). a->wasRun is the clock its notes are on (arp_step
 * sets it before any note of a set): another now, and each note's time left is counted on the new one, so it ends when it
 * would have (the rhythm stopped and the set gone: now, PLAY stops everything). c42Last: the rhythm's clock as the last
 * block left it (a start or a stop puts it to 0). No note is ever longer than a beat and an eighth (arp_tick, the
 * slowest SPEED). kr 0: arp_step finds its grid again, as the other clock alone makes it do */
static DAB45E_CODE void block45(int32_t *lr, int n, float gain)
{
    int t, i;
    for (t = 0; t < DAB_NTRK; t++) {
        arp_t *a = &AR[t];
        uint32_t was, now;
        if (a->nSnd <= 0 || a->wasRun == running) continue;
        was = running ? uaClock : c42Last;
        now = running ? beatFix : uaClock;
        for (i = 0; i < a->nSnd; i++) {
            int32_t left = (int32_t)(a->snd[i].off - was);
            if (left < 0 || (!running && !a->n)) left = 0;
            if (left > (int32_t)(BEAT + BEAT / 8u)) left = (int32_t)(BEAT + BEAT / 8u);
            a->snd[i].off = now + (uint32_t)left;
        }
        a->wasRun = running;
        a->kr = 0;
    }
    block43(lr, n, gain);
}

/* An arpeggio's note about to sound (arp_tick's CHORD, arp_sound44).
 * - On a track that plays many notes at once (POLY, or ORDER CHORD) the same key may come again before its last note's
 *   end: LENGTH on TIED, or a long LENGTH after a step ARP SWING pushed late. Up to 0.44 that end, still written, then let
 *   the new note go: an eighth of a step after it began. Struck again, the old end is void (start() has let the old note
 *   go; a loop being recorded: it ends here)
 * - His own key played on top of a frozen arpeggio (plain), that key sounding by his hand: the run passes it, his note
 *   sounds on until he lets it go. Up to 0.44 the arpeggio's note took his and ended it (ORDER MAQAM walks every key of
 *   the maqam; OVER its octaves). A key of his that is down but not sounding (MONO, LEGATO: under a newer one) is played as
 *   ever, and a plucked string is struck again, as ever. (Of two notes on one key, the arpeggio's is the one with its
 *   end written) */
static DAB45E_CODE void arp_sound45(int t, int note, int vel, uint32_t off, int one)
{
    arp_t *a = &AR[t & 7];
    int i, its = 0;
    for (i = 0; i < a->nSnd; i++)
        if (a->snd[i].note == note) {
            its = 1;
            if (!one) {
                trk_key(t & 7, note, 0);
                a->snd[i] = a->snd[--a->nSnd];
                i--;
            }
        }
    if (!its && note >= 0 && note <= 127 && BGET(a->plain, note))
        for (i = 0; i < NV; i++)
            if (vo[i].used && vo[i].m == R_KEY && vo[i].tr == (t & 7) && vo[i].n == note && vo[i].gate &&
                (vo[i].fam == SF_BASS || !MD_PLUCKED(vo[i].model)))
                return;
    arp_sound(t, note, vel, off, one);
}

/* A message, as take42 takes it, then what 0.44 left behind:
 * - A key of the left hand's (LEFT KEYS on SPLIT) down, or held by REC, as LEFT KEYS goes to BASS: its note sounds on
 *   until that key, or the hold, is let go, as on SPLIT. Up to 0.44 it never ended: key_off and held_end only see the
 *   chord's key then. Not a note of track 3's own keys, or of its arpeggio, on the same key
 * - A note REC holds is in no one-note list (one_forget's rule, 0.25), also after its track's sound changed
 *   (held_again put it back) and for the left keys frozen with track 1 (freeze left them in). Up to 0.44 a key played on
 *   top of a LEGATO or MONO hold then went back to the held note when it was let go, one more voice on it each time
 * - A key on top of a frozen arpeggio, as it starts to sound (pressed; or come back to, LEGATO and MONO): a note of the
 *   arpeggio's on that same key is his from here, its end void. Up to 0.44 that end let his note go, his key still down */
static DAB45E_CODE void take45(const msg_t *m)
{
    uint32_t gone[4], any = 0;
    int i, k, n, t = m->t == M_KEY ? m->a >> 8 & 15 : DAB_NTRK, was = -1;
    const one_t *ol = t >= DAB_NTRK ? 0 : tfam[t] != SF_LEAD ? &othO[t] : &leadO;
    if (ol) was = ol->mono;
    for (i = 0; i < 4; i++) gone[i] = keyDn[DAB_NTRK][i] | heldK[DAB_NTRK][i];
    take42(m);
    if (ol && AR[t].nSnd > 0) {
        arp_t *a = &AR[t];
        int now = m->b ? m->a & 255 : ol->mono != was ? ol->mono : -1;
        if (m->b && (int)tpar[t][S_PLAY] != 2 && ol->mono != now) now = -1;
        for (i = 0; now >= 0 && now < 128 && i < a->nSnd; i++)
            if (a->snd[i].note == now && BGET(a->plain, now)) { a->snd[i] = a->snd[--a->nSnd]; i--; }
    }
    if (accOn)
        for (i = 0; i < 4; i++) {
            gone[i] &= ~(keyDn[DAB_NTRK][i] | heldK[DAB_NTRK][i] | keyDn[PART_LEFT][i] | heldK[PART_LEFT][i]);
            any |= gone[i];
        }
    if (any) {
        const arp_t *a = &AR[PART_LEFT];
        one_t *o = &othO[PART_LEFT];
        for (i = 0; i < a->nSnd; i++) BCLR(gone, a->snd[i].note);
        for (i = 0; i < NV; i++)
            if (vo[i].used && vo[i].m == R_KEY && vo[i].tr == PART_LEFT && vo[i].gate && BGET(gone, vo[i].n)) vo[i].gate = 0;
        for (i = 0; i < o->n; i++)
            if (BGET(gone, o->st[i])) {
                if (o->mono == o->st[i]) o->mono = -1;
                for (n = i--, o->n--; n < o->n; n++) o->st[n] = o->st[n + 1];
            }
    }
    if (m->t == M_TSND || m->t == M_FREEZE)
        for (k = 0; k < NMAN; k++) {
            int tk = KTRK(k);
            one_t *o = tfam[tk] != SF_LEAD ? &othO[tk] : k < DAB_NTRK && tk == leadTr ? &leadO : 0;
            for (i = 0; o && i < o->n; i++)
                if (BGET(heldK[k], o->st[i])) {
                    if (o->mono == o->st[i]) o->mono = -1;
                    for (n = i--, o->n--; n < o->n; n++) o->st[n] = o->st[n + 1];
                }
        }
}

/* The room in the queue of messages, for a jam's load (app.c push_all45) */
DAB45E_CODE int dabke_room45(void) { return (int)((q_r - q_w - 1u) % QN); }

/* ---- (0.47) A FROZEN STRING THAT HAS RUNG OUT GIVES ITS VOICE BACK (the owner's 12-19 review: four notes of an oud held by
 * REC, silent after their ring, went on holding four of the sixteen voices and as much of the guard's room, and the guard
 * then let notes go that he could hear). Two seconds after a held string has gone silent its voice is put aside, here, and
 * counts no more: not in the guard's plan, not in the voices in use, not in ANSWER's room.
 * Silent, exactly: a string's level (g) is 1 at its pluck and only falls, 60 dB in its ring; from 0.0003 (-70 dB) on
 * render_voice adds nothing at all for it, whatever its LEVEL, key, tuning, octave or RELEASE. Only PICKING on TREMOLO can
 * make it sound again. So nothing he can hear ends sooner: the voice put aside had added nothing for two seconds.
 * What REC means is not touched. The note stays held (heldK), its track frozen, drawn so, kept with the jam; its key or REC
 * lets it go; PLAY's return, a jam or another sound start it anew: all of that reads the held keys, never the voice. What
 * did read the silent voice up to 0.46 finds it as it was:
 * - PICKING on TREMOLO: the voice comes back before the block that strikes it, the note's own loudness, pitch and age
 * - POLY GLIDE slides a new note from the nearest of its track's, a silent held one too: no voice is put aside on a track
 *   with it on, and those put aside before it was turned on come back while voices are free
 * - the drone goes on 0.6 s after the last lead note let go: a held one put aside is not let go yet
 * - PITCH turned slides on a track that sounds, one with a held string too, silent or not
 * A note let go, or started anew on its key by anything (PLAY, a jam, a sound, the arpeggio), is forgotten here: its voice
 * ended there up to 0.46.
 * Never put aside: a sound that holds (pipes, organ, strings), the bass line's, a loop's, ANSWER's, the arpeggio's notes, a
 * key still down, a string on TREMOLO. The one old call that comes here: dabke_render's of block45. With nothing held it
 * does nothing but that. Its code after everything 0.46 has, its room after all of the pool's (dabke.h DAB47_CODE,
 * DAB47_POOL) ---- */
#define REST47_LOOK 64                  /* blocks from one look to the next (46 ms) */
#define REST47_LOOKS 44                 /* the looks a voice has to be silent at, one after another: two seconds */
static DAB47_POOL struct {
    voice_t v[NV];                      /* the voices put aside, the first to go first */
    uint32_t age[NV];                   /* each voice in use: its note as last looked at (its vage), */
    uint8_t quiet[NV];                  /* the looks it has been silent at since */
    uint8_t n, look;                    /* how many are aside; blocks since the last look */
} rest47;
#define KEYS47(k, t, n) (BGET(k[t], n) || ((t) == PART_LEFT && BGET(k[DAB_NTRK], n)))   /* (a note of track t's held, or
                                         * down: its own keys', and for track 3 the left keys' as set) */
static inline __attribute__((always_inline)) int struck47(const voice_t *v)   /* PICKING on TREMOLO strikes it */
{
    return v->fam == SF_LEAD && tpar[v->tr & 7][S_PICKING] != 0.0f;
}
static inline __attribute__((always_inline)) int wanted47(const voice_t *v)   /* a silent held string that something may
                                         * use: PICKING strikes it, POLY GLIDE slides from it */
{
    return struck47(v) || (pvOn43 >> (v->tr & 7) & 1u);
}
static inline __attribute__((always_inline)) int room47(int cap)   /* fewer notes sounding than cap (and than VOICES) */
{
    int i, c = 0;
    for (i = 0; i < NV; i++) c += vo[i].used && !vo[i].die;
    return c < cap && c < voice_cap;
}
static DAB47_CODE void block47(int32_t *lr, int n, float gain)
{
    int i, k, w = 0;
    for (k = 0; k < rest47.n; k++) {    /* those put aside: let go or started anew, forgotten; wanted, back in a voice */
        voice_t *p = &rest47.v[k];
        int t = p->tr & 7, gone = !KEYS47(heldK, t, p->n), s;
        for (i = 0; i < NV && !gone; i++) {
            const voice_t *x = &vo[i];
            int32_t since = (int32_t)(x->vage - p->vage);
            gone = x->used && x->m == R_KEY && x->tr == p->tr && x->n == p->n && since > 0 && (!x->oct || since > 1);
                                        /* (a later note on its key: not its own DOUBLE's octave, the voice right after) */
        }
        if (gone) continue;
        if (!wanted47(p)) {
            if (w != k) rest47.v[w] = *p;
            w++;
            continue;
        }
        if (struck47(p)) {              /* (it sounds again: tails and keys' notes give way to it, as they did up to 0.46,
                                         * when it had kept its voice; no part does: with only theirs in use up to the
                                         * parts' own line, and past that it stays silent, as a note the guard let go) */
            s = free_slot(-1, 0);
            if (s < 0 && room47(guard_parts)) s = free_slot(-1, 1);
        } else                          /* (slid from at most: into a voice nothing uses, nothing gives way) */
            for (s = room47(guard_cap) ? 0 : NV; s < NV && vo[s].used; s++)
                ;
        if (s < 0 || s >= NV) continue;
        vo[s] = *p;
        vo[s].slot = (uint8_t)s;
        for (i = 0; i < KSN; i++) ksbuf[s][i] = 0.0f;
    }
    rest47.n = (uint8_t)w;
    if (st.held_n && ++rest47.look >= REST47_LOOK) {
        rest47.look = 0;
        for (i = 0; i < NV; i++) {
            const voice_t *v = &vo[i];
            int t = v->tr & 7;
            if (v->used != 1 || v->m != R_KEY || !v->gate || v->fam == SF_BASS || !MD_PLUCKED(v->model) || v->g > 0.0003f ||
                v->gl != 0.0f || !KEYS47(heldK, t, v->n) || KEYS47(keyDn, t, v->n) || BGET(AR[t].held, v->n) || wanted47(v) ||
                ((pvWt43 | pvSl43) >> i & 1u) || rest47.age[i] != v->vage) {
                rest47.age[i] = v->vage;
                rest47.quiet[i] = 0;
                continue;
            }
            if (++rest47.quiet[i] < REST47_LOOKS) continue;
            rest47.quiet[i] = 0;
            if (rest47.n >= NV) continue;   /* (no room: it stays, as up to 0.46) */
            rest47.v[rest47.n++] = *v;
            vo[i].used = 0;
        }
    }
    block45(lr, n, gain);
    for (k = 0; k < rest47.n; k++) {    /* (what block and the mix worked out from the voices: with those put aside) */
        const voice_t *p = &rest47.v[k];
        busWas |= 1u << (p->tr & 7);
        if (p->fam == SF_LEAD) { st.lead_on = 1; leadIdle = 0u; }
    }
}
