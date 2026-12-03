/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.27) MOVE in the engine (fm1-organ/docs/midimix-move-1201.md, dabke.h): each track's PAN and CHOP where its line
 * joins the mix. Checked here, on the engine alone (dabke.c included whole, the simulator's second core: a job runs at
 * once):
 *   - at rest (every PAN at the centre, every DEPTH 0, sent or not) nothing of it runs and the sound is the same to the
 *     bit as with none of it ever sent, a busy jam on two cores
 *   - PAN: equal power (left and right together as loud as at the centre, wherever it is), the law's own balance at
 *     half way, the far side silent at an end; on the lead (before the pedals), the bass and the drums (after the
 *     effects), the left hand (its ensemble's balance) and a track's own CHORUS (its balance); a jump glides
 *   - CHOP: on the rhythm's beat, each of its six speeds (up on each pulse's first half, down by DEPTH on its second);
 *     counted from the bar in a bar of three and a half beats (Laz 7/8); the rhythm stopped, at the tempo on from where
 *     it was; DEPTH 0.5 halfway down; its edges soft (a block's gain moves a quarter at most, the output's no step); the
 *     rhythm's own drums chopped on their track
 *   - on two cores as on one (the second core's notes chopped and panned with the first's)
 *   - its cost: units (base_units) and time, at rest and at work (printed)
 * run_tests.sh builds and runs it (BASE: fm1-base):
 *   cc -O1 -std=c99 -w -DPLAT_HOST -I app -I BASE/include app/tests/move_check.c -o OUT/move_check -lm */
#define PLAT_HOST 1
#define _DARWIN_C_SOURCE 1               /* (mmap's MAP_ANON, fork, clock_gettime) */
#define _DEFAULT_SOURCE 1
#define _POSIX_C_SOURCE 200809L
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
static int jobs_run;
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg) { jobs_run++; fn(arg); return 1; }
int plat_cpu2_wait(void) { return 0; }
int plat_cpu2_on(void) { return 1; }
uint32_t plat_ticks24(void) { return 0; }
#include "dabke.c"

static int32_t out[2 * 256];
static int fails, checks;
static void check(int ok, const char *what, double got, double want)
{
    checks++;
    printf("%-96s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) { fails++; printf("      got %.6g, want %.6g\n", got, want); }
}
#define GAIN 8300000.0f                  /* (app.c's full scale) */
static void quiet(int cores)             /* a start, every effect of the song's out (none spreads the sound: the sides are
                                          * the tracks' own), the dice as at a power-on */
{
    int t;
    dabke_init();
    seed = 22222u; seed2 = 0x1B873593u; seedOrn = 777u;
    ensPh = ensPh2 = choPh = chPh = vibPh = 0.0f;   /* (the ensemble's, the CHORUS lines' and the vibrato's sweeps from
                                          * the same place each time: a sound the same run after run) */
    for (t = 0; t < DAB_NTRK; t++) vibPhT[t] = 0.0f;
    ensW = choW = chW = 0u;
    memset(ensBuf, 0, sizeof ensBuf); memset(choBufP, 0, sizeof choBufP); memset(choBufB, 0, sizeof choBufB);
    c2Quit = 0;
    dabke_cores(cores == 2);
    dabke_par(P_REVERB, 0.0f); dabke_par(P_ECHO, 0.0f); dabke_par(P_CHORUS, 0.0f); dabke_par(P_HISS, 0.0f);
    dabke_par(P_WOW, 0.0f); dabke_par(P_AGE, 0.0f); dabke_par(P_PA, 0.0f); dabke_par(P_DRIVE, 0.0f);
    for (t = 0; t < DAB_NTRK; t++) dabke_track_sound(t, t, t == PART_LEAD || t == PART_LEFT ? MD_ORGAN : 0);
    dabke_render(out, 256, GAIN);
}
static double eL, eR;                    /* (the energy of each side over the renders run) */
static void run(int renders)
{
    int i, j;
    eL = eR = 0.0;
    for (i = 0; i < renders; i++) {
        dabke_render(out, 256, GAIN);
        for (j = 0; j < 256; j++) { eL += (double)out[2 * j] * out[2 * j]; eR += (double)out[2 * j + 1] * out[2 * j + 1]; }
    }
}
static double db(double a, double b) { return 10.0 * log10((a + 1e-9) / (b + 1e-9)); }
static void moves_all(float pan, int spd, float dep)
{
    float p[DAB_NTRK], d[DAB_NTRK];
    uint8_t s[DAB_NTRK];
    int t;
    for (t = 0; t < DAB_NTRK; t++) { p[t] = pan; s[t] = (uint8_t)spd; d[t] = dep; }
    dabke_moves(p, s, d);
}
static void busy(void)                   /* a jam: the rhythm, the lead's chord, the left hand, the bass, a drone, each
                                          * track's own CHORUS on the lead and the left hand, the song's effects on */
{
    dabke_par(P_REVERB, 0.6f); dabke_par(P_ECHO, 0.3f); dabke_par(P_CHORUS, 0.3f);
    dabke_par(P_SEND + 0, 0.5f); dabke_par(P_RSEND + 2, 0.5f);
    dabke_chorus(0, 0.6f); dabke_chorus(2, 0.4f);
    dabke_par(P_DRONEMODE, 1.0f);
    dabke_run(1);
    dabke_key(0, 62, 100); dabke_key(0, 65, 100); dabke_key(0, 69, 100);
    dabke_key(2, 50, 100); dabke_key(2, 57, 100);
    dabke_key(3, 38, 100);
}

static void pan_case(int t, int key, const char *who, float chorus)   /* track t's sound alone (its key), PAN at the
                                          * centre, half left, all left, all right. A sound with no spread (the lead,
                                          * the bass): equal power, the law's own balance half way (7.66 dB), the far side
                                          * silent at an end. A spread one (the left hand through its ensemble, a track
                                          * with its own CHORUS): its balance, each side as its centre's times the law's
                                          * gain (sqrt 2 cos, sqrt 2 sin), the far side silent at an end */
{
    static const float P[4] = {0.0f, -0.5f, -1.0f, 1.0f};
    double e[4][2], pw0, gl, gr;
    int k, spread = chorus > 0.0f || t == PART_LEFT;
    char b[160];
    for (k = 0; k < 4; k++) {
        quiet(2);
        dabke_par(PART_VOL[t], 0.06f);   /* (well under the output's soft limit) */
        dabke_mute(~(1 << t) & 255);
        if (chorus > 0.0f) dabke_chorus(t, chorus);
        dabke_move(t, P[k], 3, 0.0f);
        run(4);                          /* (the pan there before the note) */
        dabke_key(t, key, 100);
        run(60);
        run(40);
        e[k][0] = eL; e[k][1] = eR;
    }
    pw0 = e[0][0] + e[0][1];
    if (!spread) {
        snprintf(b, sizeof b, "PAN, %s: at the centre both sides alike (%.3f dB apart)", who, db(e[0][0], e[0][1]));
        check(fabs(db(e[0][0], e[0][1])) < 0.001, b, db(e[0][0], e[0][1]), 0);
        snprintf(b, sizeof b, "PAN, %s: half left as loud in all (%.3f dB), left over right %.3f dB (the law: 7.66)", who,
                 db(e[1][0] + e[1][1], pw0), db(e[1][0], e[1][1]));
        check(fabs(db(e[1][0] + e[1][1], pw0)) < 0.01 && fabs(db(e[1][0], e[1][1]) - 7.657) < 0.01, b, db(e[1][0], e[1][1]),
              7.657);
        snprintf(b, sizeof b, "PAN, %s: all left as loud in all (%.3f dB), the right silent (%.0f dB under)", who,
                 db(e[2][0] + e[2][1], pw0), db(e[2][0], e[2][1]));
        check(fabs(db(e[2][0] + e[2][1], pw0)) < 0.01 && db(e[2][0], e[2][1]) > 80.0, b, db(e[2][0], e[2][1]), 80);
    } else {
        gl = (cos(0.125 * M_PI) + sin(0.125 * M_PI)) * (cos(0.125 * M_PI) + sin(0.125 * M_PI));   /* (half left: the
                                          * middle cos(pi/8), the side sin(pi/8): each side's power by its gain squared) */
        gr = (cos(0.125 * M_PI) - sin(0.125 * M_PI)) * (cos(0.125 * M_PI) - sin(0.125 * M_PI));
        snprintf(b, sizeof b, "PAN, %s: half left, each side its centre's times the law (%.3f and %.3f dB off)", who,
                 db(e[1][0], e[0][0] * gl), db(e[1][1], e[0][1] * gr));
        check(fabs(db(e[1][0], e[0][0] * gl)) < 0.05 && fabs(db(e[1][1], e[0][1] * gr)) < 0.05, b, db(e[1][0], e[0][0] * gl), 0);
        snprintf(b, sizeof b, "PAN, %s: all left, the left its centre's 3 dB up (%.3f dB off), the right silent (%.0f dB under)",
                 who, db(e[2][0], e[0][0] * 2.0), db(e[2][0], e[2][1]));
        check(fabs(db(e[2][0], e[0][0] * 2.0)) < 0.05 && db(e[2][0], e[2][1]) > 80.0, b, db(e[2][0], e[0][0] * 2.0), 0);
    }
    snprintf(b, sizeof b, "PAN, %s: all right, the left silent (%.0f dB under)", who, db(e[3][1], e[3][0]));
    check(db(e[3][1], e[3][0]) > 80.0, b, db(e[3][1], e[3][0]), 80);
}

int main(void)
{
    int32_t (*one)[512] = mmap(NULL, 400 * 512 * sizeof(int32_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    int i, j, k, t, bad;
    pid_t pid;
    double worst;
    if (one == MAP_FAILED) { printf("move_check: no shared memory\n"); return 1; }

    /* 1. at rest: a busy jam on two cores, its MOVE messages sent at their starts (every track's PAN at the centre, DEPTH
     * 0, SPEED any) or none sent: the same samples to the bit, and nothing of MOVE runs */
    quiet(2);
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        busy();
        for (i = 0; i < 400; i++) { dabke_render(out, 256, GAIN); memcpy(one[i], out, sizeof out); }
        _exit(0);
    }
    waitpid(pid, &k, 0);
    moves_all(0.0f, 3, 0.0f);
    for (t = 0; t < DAB_NTRK; t++) dabke_move(t, 0.0f, t % DAB_CHOPS, 0.0f);
    busy();
    bad = 0;
    j = 0;
    worst = 0.0;
    for (i = 0; i < 400; i++) {
        dabke_render(out, 256, GAIN);
        if (memcmp(one[i], out, sizeof out)) bad++;
        if (mvOn) j++;
        for (k = 0; k < 512; k++) if (fabs((double)out[k]) > worst) worst = fabs((double)out[k]);
    }
    check(worst > 1e5, "(that jam heard)", worst, 1e5);
    check(bad == 0, "at rest: a busy jam (rhythm, chords, left hand, bass, drone, CHORUS, delay, reverb), MOVE sent at its "
          "starts or never: the same samples to the bit", bad, 0);
    check(j == 0, "at rest: MOVE never at work", j, 0);
    check(st.cores == 2 && jobs_run > 0, "(that jam on two cores)", st.cores, 2);

    /* 2. PAN: each family's place in the mix */
    pan_case(PART_LEAD, 62, "the lead (before the pedals)", 0.0f);
    pan_case(PART_BASS, 38, "the bass line (after the effects)", 0.0f);
    pan_case(PART_LEFT, 57, "the left hand (its ensemble's balance)", 0.0f);
    pan_case(PART_LEAD, 62, "the lead with its own CHORUS 0.8 (that line's balance)", 0.8f);
    {                                    /* the drums: the rhythm's kick on its track (5), alone, all left: the right silent */
        quiet(2);
        dabke_mute(~(1 << PART_KICK) & 255);
        dabke_move(PART_KICK, -1.0f, 3, 0.0f);
        run(4);
        dabke_run(1);
        run(200);
        check(eL > 1e10 && db(eL, eR) > 80.0, "PAN, the rhythm's own kick on its track, all left: heard, the right silent",
              db(eL, eR), 80);
    }
    {                                    /* a jump all left to all right glides: no output step, the middle passed through */
        int32_t prevL = 0, prevR = 0;
        double big = 0.0, steady = 0.0;
        quiet(2);
        dabke_mute(~(1 << PART_LEFT) & 255);
        dabke_move(PART_LEFT, -1.0f, 3, 0.0f);
        dabke_key(PART_LEFT, 45, 100);
        for (i = 0; i < 40; i++) {
            dabke_render(out, 256, GAIN);
            for (j = 0; j < 256; j++) {
                double d = fabs((double)out[2 * j] - prevL);
                if (i > 20 && d > steady) steady = d;
                prevL = out[2 * j]; prevR = out[2 * j + 1];
            }
        }
        dabke_move(PART_LEFT, 1.0f, 3, 0.0f);
        for (i = 0; i < 20; i++) {
            dabke_render(out, 256, GAIN);
            for (j = 0; j < 256; j++) {
                double d = fabs((double)out[2 * j] - prevL), e = fabs((double)out[2 * j + 1] - prevR);
                if (d > big) big = d;
                if (e > big) big = e;
                prevL = out[2 * j]; prevR = out[2 * j + 1];
            }
        }
        check(big < steady * 1.5, "PAN all left to all right at once: it glides, no sample moves further than the note's "
              "own do (x 1.5)", big / (steady + 1e-9), 1.5);
        check(panS[PART_LEFT] == 1.0f, "and it lands there", panS[PART_LEFT], 1);
    }

    /* 3. CHOP on the rhythm's beat: Dabke Syria at 120, the left hand's chord held (ORGAN, steady), DEPTH 1: at each of
     * the six speeds, the gain up through each pulse's first half and down through its second (away from the edges:
     * within 10 % of them a ramp may run), the beat's start a pulse's start */
    for (k = 0; k < DAB_CHOPS; k++) {
        static const char *const N[DAB_CHOPS] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
        int up = 0, dn = 0, wrong = 0, pulses = 0, was = -1;
        char b[128];
        quiet(2);
        dabke_par(P_TEMPO, 120.0f);
        dabke_key(PART_LEFT, 57, 100);
        dabke_move(PART_LEFT, 0.0f, k, 1.0f);
        dabke_run(1);
        for (i = 0; i < 2000; i++) {     /* (a block a render: the gain each block) */
            float ph;
            int r = CHOP_RATE[k], q;
            dabke_render(out, BS, GAIN);
            if (i < 200) continue;       /* (the rhythm and the note under way) */
            ph = (float)((beatFix - chopBar) * (uint32_t)r & (BEAT - 1u)) / (float)BEAT;   /* (where this block ends) */
            if (ph > 0.12f && ph < 0.4f) { up++; if (chopG[PART_LEFT] != 1.0f) wrong++; }
            else if (ph > 0.62f && ph < 0.9f) { dn++; if (chopG[PART_LEFT] != 0.0f) wrong++; }
            q = chopG[PART_LEFT] > 0.5f;
            if (q && was == 0) pulses++;
            was = q;
        }
        snprintf(b, sizeof b, "CHOP %s at 120: up on each pulse's first half, down on its second (%d and %d blocks, %d not)",
                 N[k], up, dn, wrong);
        check(up > 100 && dn > 100 && !wrong, b, wrong, 0);
        snprintf(b, sizeof b, "CHOP %s: %d pulses in 1800 blocks (1.31 s, 2.6 beats: %.1f expected)", N[k], pulses,
                 1800.0 * BS / SR * 2.0 * CHOP_RATE[k]);
        check(fabs(pulses - 1800.0 * BS / SR * 2.0 * CHOP_RATE[k]) <= 1.01, b, pulses, 1800.0 * BS / SR * 2.0 * CHOP_RATE[k]);
    }
    {                                    /* a pulse up as its beat comes: the chop's lookahead (CHOP_LA blocks) */
        float at = -1.0f;
        quiet(2);
        dabke_par(P_TEMPO, 120.0f);
        dabke_key(PART_LEFT, 57, 100);
        dabke_move(PART_LEFT, 0.0f, 0, 1.0f);
        dabke_run(1);
        for (i = 0; i < 3000; i++) {
            uint32_t p0 = (beatFix - chopBar) & (BEAT - 1u), p1;
            dabke_render(out, BS, GAIN);
            p1 = (beatFix - chopBar) & (BEAT - 1u);
            if (i > 200 && p1 < p0) { at = chopG[PART_LEFT]; break; }   /* (the block in which a beat began) */
        }
        check(at == 1.0f, "CHOP: a pulse fully up by the block its beat begins in (its edge started before)", at, 1);
    }
    {                                    /* DEPTH 0.5: down to half, never lower */
        float lo = 1.0f;
        quiet(2);
        dabke_par(P_TEMPO, 120.0f);
        dabke_key(PART_LEFT, 57, 100);
        dabke_move(PART_LEFT, 0.0f, 3, 0.5f);
        dabke_run(1);
        for (i = 0; i < 1500; i++) {
            dabke_render(out, BS, GAIN);
            if (i > 200 && chopG[PART_LEFT] < lo) lo = chopG[PART_LEFT];
        }
        check(lo == 0.5f, "CHOP DEPTH 0.5: the gain down to half on each pulse's second half", lo, 0.5);
    }
    {                                    /* soft edges: a block's gain moves a quarter at most; the output: no step past
                                          * what the note's own sound makes (the chord unchopped, the same) */
        float prev = 1.0f, most = 0.0f;
        int32_t pl = 0;
        double step0 = 0.0, step1 = 0.0;
        for (k = 0; k < 2; k++) {
            quiet(2);
            dabke_par(P_TEMPO, 120.0f);
            dabke_key(PART_LEFT, 45, 100);
            dabke_move(PART_LEFT, 0.0f, 5, k ? 1.0f : 0.0f);
            dabke_run(1);
            for (i = 0; i < 3000; i++) {
                dabke_render(out, BS, GAIN);
                if (k && fabsf(chopG[PART_LEFT] - prev) > most) most = fabsf(chopG[PART_LEFT] - prev);
                prev = chopG[PART_LEFT];
                for (j = 0; j < BS; j++) {
                    double d = fabs((double)out[2 * j] - pl);
                    if (i > 200) { if (k) { if (d > step1) step1 = d; } else if (d > step0) step0 = d; }
                    pl = out[2 * j];
                }
            }
        }
        check(most <= CHOP_RAMP + 1e-6f, "CHOP's edges: its gain moves a quarter a block (32 samples) at most, so an edge "
              "takes 3 ms", most, CHOP_RAMP);
        check(step1 <= step0 * 1.1, "CHOP 1/32 DEPTH 1 on a low note: no sample to sample step past the unchopped note's "
              "own (x 1.1: no click)", step1 / (step0 + 1e-9), 1.1);
    }
    {                                    /* counted from the bar: Laz 7/8 (a bar of three and a half beats), 1/4: each bar's
                                          * start a pulse's start, not the beat's clock's */
        int ok = 1, bars = 0, dips = 0, seen = 0;
        uint32_t lastBar = 0xFFFFFFFFu;
        uint8_t r[1] = {0};
        for (k = 0; k < dabke_rhythm_count(); k++)
            if (!strcmp(dabke_rhythm_name(k), "Laz 7/8")) r[0] = (uint8_t)k;
        quiet(2);
        dabke_rhythms(r, 1);
        dabke_par(P_TEMPO, 100.0f);
        dabke_key(PART_LEFT, 57, 100);
        dabke_move(PART_LEFT, 0.0f, 0, 1.0f);
        dabke_run(1);
        for (i = 0; i < 16000; i++) {
            uint32_t pos;
            dabke_render(out, BS, GAIN);
            if (chopBar != lastBar && i > 10) {
                bars++;
                if (((beatFix - chopBar) & (BEAT - 1u)) > BEAT / 8u) ok = 0;   /* (the chop's place: the bar's own) */
                if (lastBar != 0xFFFFFFFFu && ((chopBar - lastBar) % BEAT) != BEAT / 2u) ok = 0;   /* (bars 3.5 beats) */
            }
            lastBar = chopBar;
            pos = beatFix - chopBar;
            if (bars >= 1 && ((pos & (BEAT - 1u)) > BEAT / 10u && (pos & (BEAT - 1u)) < 4u * BEAT / 10u) && chopG[PART_LEFT] != 1.0f)
                ok = 0;                  /* (each of the bar's beats: up through its first half) */
            if (bars >= 1 && (pos > 3u * BEAT + BEAT / 10u || pos < 4u * BEAT / 10u)) {   /* (the bar's last half pulse and
                                          * the next bar's first: up all through, no dip between) */
                seen++;
                if (chopG[PART_LEFT] != 1.0f) dips++;
            }
        }
        check(glen[0] == 7 && gdiv[0] == 2, "(Laz 7/8: seven eighths a bar)", glen[0], 7);
        check(bars >= 4 && ok, "CHOP counted from the bar: Laz 7/8, a bar of 3.5 beats, each bar's start a pulse's, each beat "
              "from it up first", bars, 4);
        check(seen > 300 && !dips, "and from the bar's last half pulse into the next bar's first: up all through, no dip",
              dips, 0);
    }
    {                                    /* the rhythm stopped: its own clock at the tempo, from where it was */
        int pulses = 0, was = -1;
        uint32_t t0;
        quiet(2);
        dabke_par(P_TEMPO, 120.0f);
        dabke_key(PART_LEFT, 57, 100);
        dabke_move(PART_LEFT, 0.0f, 0, 1.0f);
        dabke_run(1);
        for (i = 0; i < 700; i++) dabke_render(out, BS, GAIN);
        dabke_run(0);
        dabke_render(out, BS, GAIN);
        t0 = chopT;
        check(!running, "(the rhythm stopped)", running, 0);
        for (i = 0; i < 2756; i++) {     /* (2 s at 32 samples a block) */
            int q;
            dabke_render(out, BS, GAIN);
            q = chopG[PART_LEFT] > 0.5f;
            if (q && was == 0) pulses++;
            was = q;
        }
        check(pulses >= 3 && pulses <= 5, "CHOP with the rhythm stopped: on at the tempo (120, 1/4: four pulses in 2 s)",
              pulses, 4);
        check(chopT - t0 > 7u * BEAT / 2u && chopT - t0 < 9u * BEAT / 2u, "and its clock on from where the rhythm left it",
              (double)(chopT - t0) / BEAT, 4);
    }
    {                                    /* the rhythm's own drums chopped on their track: the darbuka's (6), 1/16, DEPTH 1,
                                          * alone: silent through every pulse's second half */
        double on = 0.0, off = 0.0;
        quiet(2);
        dabke_par(P_TEMPO, 120.0f);
        dabke_mute(~(1 << PART_DRUMS) & 255);
        dabke_move(PART_DRUMS, 0.0f, 3, 1.0f);
        dabke_run(1);
        for (i = 0; i < 4000; i++) {
            float ph;
            dabke_render(out, BS, GAIN);
            ph = (float)((beatFix - chopBar) * 4u & (BEAT - 1u)) / (float)BEAT;
            for (j = 0; j < BS; j++) {
                double e = (double)out[2 * j] * out[2 * j];
                if (i > 100 && ph > 0.15f && ph < 0.4f) on += e;
                if (i > 100 && ph > 0.65f && ph < 0.9f) off += e;
            }
        }
        check(on > 1e12 && off < on * 1e-8, "CHOP on the rhythm's darbuka (its track 6, 1/16): heard on the pulses, silent "
              "between", db(on, off), 80);
    }

    /* 4. two cores as one: eight ORGAN notes on four tracks (the left hand's sound: no noise in it), each track its own
     * PAN and CHOP, on one core (a copy of this process) and on two: the same to the rounding. (0.40) The drums made at
     * once on the first core on two cores too (hostDrumsNow): on two cores 0.40 makes them a block late on the second,
     * which cores_check.c checks; here the notes' split */
    quiet(2);
    fflush(stdout);
    for (t = 0; t < 4; t++) dabke_track_sound(t, SF_LEFT, MD_ORGAN);
    dabke_render(out, 256, GAIN);
    pid = fork();
    if (pid == 0) {
        dabke_cores(0);
        for (t = 0; t < 4; t++) dabke_move(t, -0.8f + 0.5f * (float)t, t, 0.3f * (float)t);
        dabke_run(1);
        for (t = 0; t < 4; t++) { dabke_key(t, 48 + 5 * t, 100); dabke_key(t, 55 + 5 * t, 100); }
        for (i = 0; i < 200; i++) { dabke_render(out, 256, GAIN); memcpy(one[i], out, sizeof out); }
        _exit(0);
    }
    waitpid(pid, &k, 0);
    dabke_cores(1);
    hostDrumsNow = 1;
    for (t = 0; t < 4; t++) dabke_move(t, -0.8f + 0.5f * (float)t, t, 0.3f * (float)t);
    dabke_run(1);
    for (t = 0; t < 4; t++) { dabke_key(t, 48 + 5 * t, 100); dabke_key(t, 55 + 5 * t, 100); }
    worst = 0.0;
    jobs_run = 0;
    for (i = 0; i < 200; i++) {
        dabke_render(out, 256, GAIN);
        for (j = 0; j < 512; j++) { double d = fabs((double)out[j] - one[i][j]); if (d > worst) worst = d; }
    }
    check(jobs_run > 100 && st.cores == 2, "(the second core made some of the notes)", jobs_run, 100);
    check(worst <= 4.0, "PAN and CHOP on two cores as on one (4 steps of 24 bits apart at most)", worst, 4.0);
    hostDrumsNow = 0;

    /* 5. the cost: units as the load's guard plans them, and the time on this machine (printed) */
    {
        struct timespec a, b;
        double ns[3];
        int u[3];
        for (k = 0; k < 3; k++) {
            quiet(1);
            busy();
            if (k == 1) moves_all(0.0f, 3, 0.0f);
            if (k == 2) {
                float p[DAB_NTRK], d[DAB_NTRK];
                uint8_t s[DAB_NTRK];
                for (t = 0; t < DAB_NTRK; t++) { p[t] = t & 1 ? 0.6f : -0.6f; s[t] = (uint8_t)(t % DAB_CHOPS); d[t] = 0.7f; }
                dabke_moves(p, s, d);
            }
            run(40);
            u[k] = render_units();
            clock_gettime(CLOCK_MONOTONIC, &a);
            run(3000);
            clock_gettime(CLOCK_MONOTONIC, &b);
            ns[k] = ((double)(b.tv_sec - a.tv_sec) * 1e9 + (double)(b.tv_nsec - a.tv_nsec)) / 3000.0;
        }
        printf("      cost, a busy jam on one core: no MOVE %d units, %.1f us a render; MOVE sent at rest %d units, %.1f us;"
               "\n      every track panned and chopped %d units (+%d), %.1f us (%+.1f %%)\n", u[0], ns[0] / 1000.0, u[1],
               ns[1] / 1000.0, u[2], u[2] - u[0], ns[2] / 1000.0, 100.0 * (ns[2] - ns[0]) / ns[0]);
        check(u[1] == u[0], "cost at rest: the same units as with no MOVE at all", u[1], u[0]);
        check(u[2] > u[0], "cost at work: counted by the load's guard", u[2] - u[0], 1);
    }

    printf(fails ? "move_check: %d FAILED (%d checks)\n" : "move_check: all ok (%d checks)\n", fails ? fails : checks, checks);
    return fails ? 1 : 0;
}
