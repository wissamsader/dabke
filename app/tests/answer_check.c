/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.28) ANSWER in the engine (dabke.h; fm1-organ/docs/answer-1201.md, RAGA MEOW 0.29's): a note cloud answering what he
 * plays on the picked track. Checked here, on the engine alone (dabke.c included whole; the simulator's second core: a
 * job runs at once):
 *   - OFF: a busy jam (the rhythm, chords held by REC, a melody on top, the left hand, the bass line, the drone, a track's
 *     arpeggio, a loop, the effects) on two cores renders the same samples to the bit as 0.27's engine (REF027, below),
 *     ANSWER's messages sent (OFF) or never
 *   - HIS NOTES ARE NEVER CUT (the owner, 12-01): that jam with ANSWER at CHANCE 100 % and ARP 32NDS against OFF, on two
 *     cores, the processor as fast as assumed and as if three times as slow (the cap then his own notes'): every one of
 *     his notes starts, is let go and ends at the same sample, none dropped or let go early, the shed order's count of his
 *     the same, none of his ever let go while one of the cloud's sounded; the cloud's notes many, and some not played
 *     (it found no spare voice). The load's guard: at its line (70 %) the cloud's notes go and none start, his untouched;
 *     at the guard's (80 %) and at a late render the cloud's go first, his no earlier than without it
 *   - the onsets (a quarter, a half, three quarters of a beat), the places in the field (left, a little right of the
 *     centre, right; equal power), in the maqam always (its quarter tones: the maqam's tuning), a little softer, CHANCE,
 *     ARP's points (8THS: voice 2 on the 8ths, 1 and 3 on the 16ths between) and orders, REVERSES' echo (the other side,
 *     rising to its end, cut), the voices' instruments, each as loud as the others (DAB_AN_DB), the cloud's lines on two
 *     cores as on one
 *   - its cost: units and time (printed), its memory (printed)
 *   - (0.29) THE GATE ON WHAT IS REAL (the FM-1, 12-01: with the rhythm running the cloud barely played, its gate the
 *     plan's 70 % of the budget): his kind of jam (Dabke Syria at 140, a chord REC holds, a melody on top) at the FM-1's
 *     speed (BUDGET 426) and its load as the FM-1 would read it: ON 30 %, ON 100 % and ARP 8THS play four in five of
 *     the notes they chose and more, ARP on every point, his notes as without the cloud, none late. The guard reads his
 *     load (the reading less the cloud's share of it): the FM-1's reading over its plan by its other work, his chords
 *     taking it past the guard's line just after the cloud gave way: none of his let go earlier than without the cloud.
 *     The cloud's own share of the plan at most a quarter of the budget: his notes taking the budget at once while the
 *     cloud's fade, the render in its time. The busy jam's proofs (above) with the load as the FM-1 would read it, the
 *     guard's and the cloud's, as fast as assumed and two, three and four and a half times as slow
 *   - (0.36) THE KEPT VOICE (the owner's 12-03: "the answer cut when i play multiple notes on track 7 while the others
 *     tracks are playing"): ARP spelling, the cloud's last note sounding is kept, past his cap, never past the parts'
 *     line (2b: the busy jam; 2h: his jam of that night, the budget dipping, renders over 90 %, his notes on top): the
 *     cloud plays its points, his notes no fewer and none earlier than without it, none late
 * run_tests.sh builds and runs it (BASE: fm1-base):
 *   cc -O1 -std=c99 -w -DPLAT_HOST -I app -I BASE/include app/tests/answer_check.c -o OUT/answer_check -lm
 * The reference (0.27's engine, backups/release-0.27-before-answer-1201/dabke.c), printed by:
 *   cc -O1 -std=c99 -w -DPLAT_HOST -DREF027='"../../backups/release-0.27-before-answer-1201/dabke.c"' -I app -I BASE/include \
 *      app/tests/answer_check.c -o OUT/ref027 -lm && OUT/ref027 */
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
#ifdef REF027
#include REF027
#else
#include "dabke.c"
#endif

#define GAIN 8300000.0f                  /* (app.c's full scale) */
#define REF027_HASH 0x4294b2b759a75ee8ull   /* (0.27's engine: the busy jam's samples, FNV-1a 64; printed by REF027) */
static int32_t out[2 * 256];
static int fails, checks;
static void check(int ok, const char *what, double got, double want)
{
    checks++;
    printf("%-100s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) { fails++; printf("      got %.6g, want %.6g\n", got, want); }
}

/* ---- the busy jam: a script of what he does, by render (256 frames, 5.8 ms; or by block in the traces) ---- */
static const uint32_t LOOP_EV[] = {DAB_EV(0, 20, 67), DAB_EV(24, 20, 70), DAB_EV(48, 20, 72), DAB_EV(72, 20, 70)};
static void jam_start(int cores)         /* a start: every track's sound as it starts, the song's effects on */
{
    int t;
    uint8_t tk[1] = {0};
    dabke_init();
    dabke_answer_delay(3);               /* (0.32: DELAY WIDE, the onsets these checks were made with) */
    seed = 22222u; seed2 = 0x1B873593u; seedOrn = 777u;
    ensPh = ensPh2 = choPh = chPh = vibPh = 0.0f;
    for (t = 0; t < DAB_NTRK; t++) vibPhT[t] = 0.0f;
    ensW = choW = chW = 0u;
    memset(ensBuf, 0, sizeof ensBuf); memset(choBufP, 0, sizeof choBufP); memset(choBufB, 0, sizeof choBufB);
    c2Quit = 0;
    dabke_cores(cores == 2);
    st.shed = 0; st.late = 0; st.answers = 0; st.an_drop = 0;   /* (the counts from here) */
    for (t = 0; t < DAB_NDRUM; t++) st.hits[t] = 0;
    voice_cap = NV; overloads_seen = overloads; calm = 0; shed_wait = 0; lite = 0;
    dabke_track_sound(5, SF_LEAD, MD_QANUN);   /* (track 6: a lead sound, its own arpeggio) */
    dabke_track_sound(6, SF_LEAD, MD_NEY);     /* (track 7: a loop of his) */
    dabke_par(P_REVERB, 0.6f); dabke_par(P_ECHO, 0.3f); dabke_par(P_CHORUS, 0.3f);
    dabke_par(P_SEND + 0, 0.5f); dabke_par(P_RSEND + 2, 0.5f);
    dabke_chorus(0, 0.4f);
    dabke_par(P_DRONEMODE, 1.0f);
    dabke_par(P_TEMPO, 120.0f);
    dabke_loop_set(6, LOOP_EV, 4, 96, 1, tk, 1, 96);
    dabke_render(out, 256, GAIN);
}
static void jam_at(int r)                /* what he does at render r (256 frames) */
{
    static const uint8_t MEL[] = {74, 76, 77, 79, 77, 76, 74, 72, 74, 69, 70, 72, 74, 76, 74, 72};
    if (r == 1) dabke_run(1);
    if (r == 6) { dabke_key(0, 62, 100); dabke_key(0, 65, 96); dabke_key(0, 69, 92); }   /* (a chord on the core) */
    if (r == 30) dabke_freeze(0, 1);     /* (REC: held) */
    if (r == 40) { dabke_key(0, 62, 0); dabke_key(0, 65, 0); dabke_key(0, 69, 0); }
    if (r == 12) { dabke_key(2, 50, 90); dabke_key(2, 57, 90); dabke_key(2, 60, 90); }   /* (the left hand) */
    if (r == 260) { dabke_key(2, 50, 0); dabke_key(2, 57, 0); dabke_key(2, 60, 0); }
    if (r == 20) dabke_key(3, 38, 110);  /* (the bass line's note) */
    if (r == 300) dabke_key(3, 38, 0);
    if (r == 50) { dabke_arp(5, DAB_ARPX_RATE, 4.0f); dabke_arp(5, DAB_ARPX_ON, 1.0f); }   /* (track 6's arpeggio) */
    if (r == 60) { dabke_key(5, 60, 100); dabke_key(5, 64, 100); dabke_key(5, 67, 100); }
    if (r == 340) { dabke_key(5, 60, 0); dabke_key(5, 64, 0); dabke_key(5, 67, 0); }
    if (r >= 70 && r < 70 + 16 * 22 && (r - 70) % 22 == 0) dabke_key(0, MEL[(r - 70) / 22], 80 + (r % 3) * 15);   /* (a
                                          * melody on top, on the core) */
    if (r >= 70 && r < 70 + 16 * 22 && (r - 70) % 22 == 16) dabke_key(0, MEL[(r - 70) / 22], 0);
    if (r == 450) dabke_freeze(0, 0);
    if (r >= 460 && r < 700 && (r - 460) % 9 == 0) dabke_key(0, 60 + (r % 13), 100);   /* (fast notes) */
    if (r >= 460 && r < 700 && (r - 460) % 9 == 5) dabke_key(0, 60 + ((r - 5) % 13), 0);
}
#define JAM_R 760

static uint64_t fnv;
static void fnv_out(int n) { int i; for (i = 0; i < 2 * n; i++) { uint32_t x = (uint32_t)out[i]; int b; for (b = 0; b < 4; b++) { fnv ^= (x >> (8 * b)) & 255u; fnv *= 1099511628211ull; } } }
static uint64_t jam_hash(int answer_msgs)   /* the jam on two cores, its samples' hash */
{
    int r;
    fnv = 14695981039346656037ull;
    jam_start(2);
#ifndef REF027
    if (answer_msgs) {                   /* (ANSWER's messages as the app sends them, OFF) */
        dabke_answer(0, DAB_ANS_OFF, 2, 30, 0, 30, 70);
        dabke_answer_voice(0, MD_QANUN, 0.9f, 0); dabke_answer_voice(1, MD_OUD, 1.0f, 0); dabke_answer_voice(2, MD_ORGAN, 0.8f, 0);
    }
#else
    (void)answer_msgs;
#endif
    for (r = 0; r < JAM_R; r++) {
        jam_at(r);
        dabke_render(out, 256, GAIN);
        fnv_out(256);
    }
    return fnv;
}

static uint64_t jam_hash_clean(int answer_msgs)   /* (jam_hash in a copy of this process as it started: nothing left of
                                          * a run before, its reverb's lines and the rest) */
{
    uint64_t *h = mmap(NULL, sizeof(uint64_t) * 2, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0), r;
    pid_t pid;
    int st2;
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        h[0] = jam_hash(answer_msgs);
        h[1] = (uint64_t)jobs_run;
        _exit(0);
    }
    waitpid(pid, &st2, 0);
    r = h[0];
    jobs_run = (int)h[1];
    munmap(h, sizeof(uint64_t) * 2);
    return r;
}
#ifdef REF027
int main(void)
{
    printf("0.27's engine, the busy jam: %016llx (%d jobs on the second core)\n", (unsigned long long)jam_hash_clean(0),
           jobs_run);
    return 0;
}
#else
/* ---- his notes, traced: each note of his (not the cloud's) as it starts, is let go, is let go by the guard (die), ends,
 * by block (renders of BS frames) ---- */
typedef struct { int start, tr, n, m, oct, gateoff, die, end; uint32_t vage; } note_t;
#define NMAX 6000
static note_t *nt;
static int nn, cur[NV];
static void trace(int b)                 /* (after block b) */
{
    int i;
    for (i = 0; i < NV; i++) {
        const voice_t *v = &vo[i];
        if (cur[i] >= 0 && (!v->used || v->vage != nt[cur[i]].vage)) {   /* (its note ended, or another in its slot) */
            if (nt[cur[i]].end < 0) nt[cur[i]].end = b;
            cur[i] = -1;
        }
        if (v->used && v->m != R_ANS && cur[i] < 0 && nn < NMAX) {
            note_t *x = &nt[nn];
            x->start = b; x->tr = v->tr; x->n = v->n; x->m = v->m; x->oct = v->oct; x->vage = v->vage;
            x->gateoff = v->gate ? -1 : b; x->die = v->die ? b : -1; x->end = -1;
            cur[i] = nn++;
        }
        if (cur[i] >= 0) {
            note_t *x = &nt[cur[i]];
            if (!v->gate && x->gateoff < 0) x->gateoff = b;
            if (v->die && x->die < 0) x->die = b;
        }
    }
}
static int cmp_note(const void *a, const void *b)
{
    const note_t *x = a, *y = b;
    return x->start != y->start ? x->start - y->start : x->tr != y->tr ? x->tr - y->tr : x->n != y->n ? x->n - y->n
           : x->m != y->m ? x->m - y->m : x->oct - y->oct;
}
typedef struct {
    int n, shed, maxcloud, late, over, starved, kover, kpast;   /* (0.36: the kept voice sounding past the parts' line, past
                                          * the budget: blocks) */
    uint32_t answers, drop, hisfirst, hits, cut;
    double te[DAB_NTRK], drone, plan_max, plan_cloud_max;   /* (each track's energy into the mix; the drone's level summed;
                                          * the plan at its most, and while the cloud's notes sounded: of the budget) */
} run_t;
static int load_at(int b, int mode)      /* (the platform's load as forced in a run: 0 as it reads (the host's, low); 1 75 %
                                          * from block 400 to 3000, the jam at its busiest; 2 85 % there; 3 a late render
                                          * every 300 blocks there) */
{
    if (mode == 1) return b >= 400 && b < 3000 ? 75 : -1;
    if (mode == 2) return b >= 400 && b < 3000 ? 85 : -1;
    if (mode == 4) return -2;            /* (0.29: as the FM-1 would read it, the guard's and the cloud's) */
    return -1;
}
static run_t jam_trace_in(int answer, int cores, int scale, int lmode, int heavy, note_t *buf)   /* the jam, block by
                                          * block, his notes traced into buf; heavy: the heaviest answer sound on all three */
{
    run_t s;
    int b, i, cl, w0, w1;
    memset(&s, 0, sizeof s);
    nt = buf; nn = 0;
    for (i = 0; i < NV; i++) cur[i] = -1;
    jam_start(cores);
    for (i = 0; i < DAB_NTRK; i++) hostTE[i] = 0.0;
    cpuScale = scale;
    dabke_answer(0, answer ? DAB_ANS_ARP : DAB_ANS_OFF, 8, 100, 0, 30, 70);   /* (ARP 32NDS, CHANCE 100 %) */
    if (heavy) {                         /* (the heaviest answer sound on all three: the ACCORDION, its BUZZ and BREATH up) */
        static const float HK[7] = {0.9f, 0.8f, 30.0f, 0.6f, 0.9f, 0.005f, 0.6f};
        for (i = 0; i < 3; i++) dabke_answer_voice(i, MD_ACCORDION, 1.0f, HK);
    } else {
        dabke_answer_voice(0, MD_QANUN, 0.9f, 0); dabke_answer_voice(1, MD_OUD, 1.0f, 0); dabke_answer_voice(2, MD_ORGAN, 0.8f, 0);
    }
    for (b = 0; b < JAM_R * 8; b++) {    /* (a block a render: BS frames) */
        int pl, live;
        if (!(b & 7)) jam_at(b >> 3);
        if (answer == 2 && !(b & 7) && (b >> 3) % 40 == 20)   /* (ON too, REVERSES 100 %: echoes) */
            dabke_answer(0, (b >> 3) % 80 == 20 ? DAB_ANS_ON : DAB_ANS_ARP, 8, 100, 100, 30, 70);
        dabke_host_load(load_at(b, lmode));
        dabke_load(0);                   /* (as the app's frame reads the platform's, the override in) */
        if (lmode == 3 && b >= 400 && b < 3000 && b % 300 == 150) dabke_overload();
        dabke_render(out, BS, GAIN);
        trace(b);
        for (i = 0, cl = 0, live = 0; i < NV; i++) {
            cl += vo[i].used && vo[i].m == R_ANS;
            live += vo[i].used && vo[i].m == R_ANS && !vo[i].die;
        }
        if (cl > s.maxcloud) s.maxcloud = cl;
        pl = plan_units(1, 0, &w0, &w1);  /* (the plan as the render ran it, every note in: of the budget) */
        if ((double)pl / st.budget > s.plan_max) s.plan_max = (double)pl / st.budget;
        if (live && (double)pl / st.budget > s.plan_cloud_max) s.plan_cloud_max = (double)pl / st.budget;
        {                                /* (0.29: the plan as the guard has it, the cloud's notes fading out for his left
                                          * out: they are going. 0.36: the kept voice apart, past his budget up to the
                                          * parts' line) */
            int kk = an_kept(), others = live - (kk >= 0), p0 = plan_units(0, 0, &w0, &w1);
            if (others && p0 > st.budget) s.over++;
            if (kk >= 0 && p0 > st.budget) s.kpast++;
            if (kk >= 0 && (float)p0 > (float)st.budget * PARTS_OVER) s.kover++;
        }
        if (AN.on && AN.hold) s.starved++;
        s.drone += droneG;
    }
    for (b = 0; b < 4000; b++) {         /* (everything let go, ringing out) */
        if (b == 0) { dabke_run(0); dabke_freeze(0, 0); }
        dabke_render(out, BS, GAIN);
        trace(JAM_R * 8 + b);
    }
    dabke_host_load(-1);
    cpuScale = 100;
    s.n = nn; s.shed = (int)st.shed; s.answers = st.answers; s.drop = st.an_drop; s.hisfirst = AN.hisfirst; s.cut = AN.cut;
    s.late = (int)st.late;
    for (i = 0; i < DAB_NDRUM; i++) s.hits += st.hits[i];
    for (i = 0; i < DAB_NTRK; i++) s.te[i] = hostTE[i];
    qsort(buf, (size_t)nn, sizeof *buf, cmp_note);
    return s;
}
static run_t jam_trace(int answer, int cores, int scale, int lmode, int heavy, note_t *buf)   /* (jam_trace_in in a copy of
                                          * this process as it started: each run from the same state, OFF's and ON's) */
{
    run_t *r = mmap(NULL, sizeof(run_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0), x;
    pid_t pid;
    int st2;
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        *r = jam_trace_in(answer, cores, scale, lmode, heavy, buf);
        _exit(0);
    }
    waitpid(pid, &st2, 0);
    x = *r;
    munmap(r, sizeof(run_t));
    return x;
}
static double te_db(const run_t *a, const run_t *b, int *worst)   /* (his tracks: the most any one's energy moved, dB) */
{
    double m = 0.0;
    int t;
    *worst = -1;
    for (t = 0; t < DAB_NTRK; t++)
        if (a->te[t] > 1e-9) {
            double d = fabs(10.0 * log10((b->te[t] + 1e-30) / a->te[t]));
            if (d > m) { m = d; *worst = t; }
        }
    return m;
}
static int same_notes(const note_t *a, int na, const note_t *b, int nb, int no_earlier, int *first)   /* (his notes the
                                          * same: each starts, is let go and ends at the same block; no_earlier: each ends
                                          * no earlier in b than in a, none of a's missing) */
{
    int i;
    *first = -1;
    if (na != nb && !no_earlier) { *first = na < nb ? na : nb; return 0; }
    for (i = 0; i < na && i < nb; i++) {
        const note_t *x = &a[i], *y = &b[i];
        if (x->start != y->start || x->tr != y->tr || x->n != y->n || x->m != y->m || x->oct != y->oct) { *first = i; return 0; }
        if (no_earlier) {
            if ((x->end >= 0 && y->end >= 0 && y->end < x->end) || (x->die < 0 && y->die >= 0)) { *first = i; return 0; }
        } else if (x->gateoff != y->gateoff || x->die != y->die || x->end != y->end) { *first = i; return 0; }
    }
    return na == nb || no_earlier ? 1 : 0;
}

static int no_less(const note_t *a, int na, const note_t *b, int nb, int *bad)   /* (0.29: every note of a's in b, each
                                          * let go and ending no earlier, let go by the guard only if a's was, and no
                                          * earlier; b may have more of his: notes that found no room in a) */
{
    int i, j;
    *bad = 0;
    for (i = 0; i < na; i++) {
        const note_t *x = &a[i], *y = 0;
        for (j = 0; j < nb && !y; j++)
            if (b[j].start == x->start && b[j].tr == x->tr && b[j].n == x->n && b[j].m == x->m && b[j].oct == x->oct)
                y = &b[j];
        if (!y || (x->end >= 0 && y->end >= 0 && y->end < x->end) ||
            (x->die < 0 && y->die >= 0) || (x->die >= 0 && y->die >= 0 && y->die < x->die) ||
            (x->gateoff >= 0 && y->gateoff >= 0 && y->gateoff < x->gateoff))
            (*bad)++;
    }
    return *bad == 0;
}

/* ---- the cloud's own: one note answered, by block ---- */
static void quiet(int cores)             /* a start, the song's effects out (none spreads the sound), the core track 1's MIJWIZ */
{
    jam_start(cores);
    dabke_par(P_REVERB, 0.0f); dabke_par(P_ECHO, 0.0f); dabke_par(P_CHORUS, 0.0f);
    dabke_par(P_DRONEMODE, 0.0f);
    dabke_chorus(0, 0.0f);
    dabke_par(P_TEMPO, 90.0f);
    dabke_loop_set(6, LOOP_EV, 0, 0, 0, 0, 0, 0);
    dabke_render(out, 256, GAIN);
}
static void ans(int mode, int npb, int chance, int rev, int amt, int cloud)
{
    dabke_answer(0, mode, npb, chance, rev, amt, cloud);
    dabke_answer_delay(3);               /* (0.32: DELAY WIDE) */
    dabke_answer_voice(0, MD_QANUN, 1.0f, 0); dabke_answer_voice(1, MD_OUD, 1.0f, 0); dabke_answer_voice(2, MD_ORGAN, 1.0f, 0);
}
static int blocks(int n) { int i; for (i = 0; i < n; i++) dabke_render(out, BS, GAIN); return n; }
static double ms_of(uint32_t samples) { return (double)samples * 1000.0 / 44100.0; }

/* ---- (0.29) his kind of jam, as on the FM-1 (12-01): Dabke Syria at 140 (its bass and backing), track 1 POLY, a chord
 * REC holds, a melody of quarter notes on top; the processor as the FM-1's (BUDGET 426: as if 183 % as slow as first
 * assumed), the load as the FM-1 would read it (the plan's time), the guard's and the cloud's. By block ---- */
#define GJ_MEL 21                        /* (his melody: nine seconds of quarter notes at 140) */
typedef struct { run_t r; uint32_t played, drop, why[4], arp[3]; int pk_max, load_max; } gate_t;
static gate_t gate_jam_in(int mode, int chance, int scale, note_t *buf)
{
    static const uint8_t MEL[12] = {74, 72, 70, 72, 74, 76, 74, 72, 70, 67, 70, 72};
    const uint32_t q = 18900u;           /* (a quarter at 140, samples) */
    gate_t g;
    uint32_t t, m0 = 0;
    int b, i, n = 0;
    memset(&g, 0, sizeof g);
    nt = buf; nn = 0;
    for (i = 0; i < NV; i++) cur[i] = -1;
    jam_start(2);
    dabke_loop_set(6, LOOP_EV, 0, 0, 0, 0, 0, 0);   /* (no loop of his: his kind of jam) */
    dabke_par(P_TEMPO, 140.0f);
    dabke_tpar(0, P_PLAY, 2.0f);
    cpuScale = scale;
    dabke_answer(0, mode, 2, chance, 0, 30, 70);
    dabke_answer_voice(0, MD_QANUN, 0.9f, 0); dabke_answer_voice(1, MD_OUD, 1.0f, 0); dabke_answer_voice(2, MD_ORGAN, 0.8f, 0);
    dabke_host_load(-2);
    for (b = 0; b < 18000; b++) {
        t = (uint32_t)b * BS;
        if (b == 8) dabke_run(1);
        if (b == 1400) { dabke_key(0, 62, 100); dabke_key(0, 65, 100); dabke_key(0, 69, 100); }   /* (D F A) */
        if (b == 1440) dabke_freeze(0, 1);   /* (REC: held) */
        if (b == 1480) { dabke_key(0, 62, 0); dabke_key(0, 65, 0); dabke_key(0, 69, 0); }
        if (b == 2400) {                 /* (the melody from here: the counts from here) */
            m0 = t;
            st.answers = 0; st.an_drop = 0; st.shed = 0; st.late = 0;
            for (i = 0; i < 4; i++) AN.why[i] = 0;
            for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        }
        if (m0 && n < GJ_MEL && t >= m0 + (uint32_t)n * q) { dabke_key(0, MEL[n % 12], 90 + (n % 3) * 10); n++; }
        if (m0 && n > 0 && t >= m0 + (uint32_t)(n - 1) * q + q * 7u / 10u && t < m0 + (uint32_t)(n - 1) * q + q * 7u / 10u + BS)
            dabke_key(0, MEL[(n - 1) % 12], 0);
        if (m0 && n == GJ_MEL && t >= m0 + (uint32_t)GJ_MEL * q && !g.played) {   /* (nine seconds: the counts) */
            g.played = st.answers; g.drop = st.an_drop;
            for (i = 0; i < 4; i++) g.why[i] = AN.why[i];
            for (i = 0; i < 3; i++) g.arp[i] = AN.cnt[i];
            g.r.shed = (int)st.shed; g.r.late = (int)st.late;
        }
        dabke_load(0);
        dabke_render(out, BS, GAIN);
        trace(b);
        if (m0 && !g.played) {
            if ((int)AN.pk > g.pk_max) g.pk_max = (int)AN.pk;
            if (load_pct > g.load_max) g.load_max = load_pct;
        }
    }
    dabke_freeze(0, 0);
    dabke_run(0);
    for (b = 0; b < 4000; b++) { dabke_render(out, BS, GAIN); trace(18000 + b); }
    dabke_host_load(-1);
    cpuScale = 100;
    g.r.n = nn;
    qsort(buf, (size_t)nn, sizeof *buf, cmp_note);
    return g;
}
static gate_t gate_jam(int mode, int chance, int scale, note_t *buf)   /* (in a copy of this process as it started) */
{
    gate_t *r = mmap(NULL, sizeof(gate_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0), x;
    pid_t pid;
    int st2;
    fflush(stdout);
    pid = fork();
    if (pid == 0) { *r = gate_jam_in(mode, chance, scale, buf); _exit(0); }
    waitpid(pid, &st2, 0);
    x = *r;
    munmap(r, sizeof(gate_t));
    return x;
}
/* (0.29) his chords over the guard's line: the FM-1's reading over its plan by its other work (over: points), two keys
 * of his held and the cloud's arpeggios on them near its line; then four chords of nc notes (track 6's ORGAN, POLY),
 * taking his load past the guard's line (80 %) just after the cloud gave way. By block */
static run_t chords_in(int answer, int scale, int over, int nc, note_t *buf)
{
    run_t s;
    int b, i, k;
    memset(&s, 0, sizeof s);
    nt = buf; nn = 0;
    for (i = 0; i < NV; i++) cur[i] = -1;
    jam_start(2);
    dabke_loop_set(6, LOOP_EV, 0, 0, 0, 0, 0, 0);
    dabke_track_sound(5, SF_LEAD, MD_ORGAN);
    dabke_tpar(5, P_PLAY, 2.0f);
    dabke_tpar(0, P_PLAY, 2.0f);
    cpuScale = scale;
    hostOver = over;
    dabke_answer(0, answer ? DAB_ANS_ARP : DAB_ANS_OFF, 4, 100, 0, 30, 70);
    dabke_answer_voice(0, MD_QANUN, 0.9f, 0); dabke_answer_voice(1, MD_OUD, 1.0f, 0); dabke_answer_voice(2, MD_ORGAN, 0.8f, 0);
    dabke_host_load(-2);
    dabke_run(1);
    for (b = 0; b < 8000; b++) {
        if (b == 40) { dabke_key(0, 62, 100); dabke_key(0, 65, 100); }
        for (k = 0; k < 4; k++) if (b == 3000 + 300 * k) for (i = 0; i < nc; i++) dabke_key(5, 48 + 3 * i + k, 100);
        for (k = 0; k < 4; k++) if (b == 3200 + 300 * k) for (i = 0; i < nc; i++) dabke_key(5, 48 + 3 * i + k, 0);
        dabke_load(0);
        dabke_render(out, BS, GAIN);
        trace(b);
        if (load_pct > s.maxcloud) s.maxcloud = load_pct;   /* (here: the reading at its highest) */
    }
    dabke_key(0, 62, 0); dabke_key(0, 65, 0);
    dabke_run(0);
    for (b = 0; b < 4000; b++) { dabke_render(out, BS, GAIN); trace(8000 + b); }
    dabke_host_load(-1);
    cpuScale = 100;
    hostOver = 0;
    s.n = nn; s.shed = (int)st.shed; s.answers = st.answers; s.drop = st.an_drop; s.late = (int)st.late;
    qsort(buf, (size_t)nn, sizeof *buf, cmp_note);
    return s;
}
static run_t chords(int answer, int scale, int over, int nc, note_t *buf)
{
    run_t *r = mmap(NULL, sizeof(run_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0), x;
    pid_t pid;
    int st2;
    fflush(stdout);
    pid = fork();
    if (pid == 0) { *r = chords_in(answer, scale, over, nc, buf); _exit(0); }
    waitpid(pid, &st2, 0);
    x = *r;
    munmap(r, sizeof(run_t));
    return x;
}

/* (0.36) THE KEPT VOICE: his jam of 12-03 on his FM-1 (DABKE 0.35: LOAD 62 to 70 %, BUDGET 410 to 436, COST 383 to 419):
 * a rhythm at 102, a chord REC holds on track 3, a loop of his on track 1, a chord of his held on track 7 (LEFT HAND NEY:
 * F, G#, B), ANSWER ARP 16THS on it, VOICE 1 QANUN alone; the processor as the FM-1's (BUDGET 426: as if 183 % as slow as
 * first assumed; 215 %: the plan near the budget, as his COST was), the load as the FM-1 would read it. Nine seconds of
 * the chord held; ten more with the budget dipping and coming back as the FM-1 learns it (a render slow: the unit's time
 * up at once, back down slowly) and a render over 90 % read now and then; ten more with thirty notes of his on top
 * (single and two at once, as his chords). By block; the counts by phase. The kept voice past the parts' line: blocks,
 * and blocks so two in a row (a note of his starting in a render, its track's effects with it: the guard sees it before
 * the next block) ---- */
typedef struct { run_t r; uint32_t played[3], drop[3], kstart, kgone; int shed[3], kover2; } kept_t;
static kept_t kept_jam_in(int answer, int cores, int scale, note_t *buf)
{
    static const uint8_t TOP[10][2] = {{74, 0}, {76, 0}, {74, 72}, {76, 79}, {74, 0}, {72, 0}, {76, 0}, {74, 0}, {76, 79},
                                       {72, 0}};
    const int DIP[6] = {scale * 197 / 183, scale * 194 / 183, scale * 191 / 183, scale * 188 / 183, scale * 185 / 183, scale};
    kept_t k;
    uint8_t tk[1] = {0};
    int b, i, ph = -1, w0, w1, was = 0;
    uint32_t a0 = 0, d0 = 0;
    int s0 = 0;
    memset(&k, 0, sizeof k);
    nt = buf; nn = 0;
    for (i = 0; i < NV; i++) cur[i] = -1;
    jam_start(cores);
    dabke_loop_set(6, LOOP_EV, 0, 0, 0, 0, 0, 0);
    dabke_loop_set(0, LOOP_EV, 4, 96, 1, tk, 1, 96);   /* (a loop of his on track 1) */
    dabke_track_sound(6, SF_LEFT, 4);    /* (track 7: LEFT HAND NEY) */
    dabke_par(P_TEMPO, 102.0f);
    cpuScale = scale;
    dabke_answer(6, answer ? DAB_ANS_ARP : DAB_ANS_OFF, 4, 100, 0, 30, 70);   /* (ARP 16THS on track 7) */
    dabke_answer_voice(0, MD_QANUN, 0.9f, 0); dabke_answer_voice(1, DAB_AN_OFF, 1.0f, 0);
    dabke_answer_voice(2, DAB_AN_OFF, 1.0f, 0);
    dabke_host_load(-2);
    for (b = 0; b < 44000; b++) {
        int p = b < 3000 ? -1 : b < 15000 ? 0 : b < 29000 ? 1 : b < 43000 ? 2 : -1, kk;
        if (b == 8) dabke_run(1);
        if (b == 400) { dabke_key(2, 50, 90); dabke_key(2, 57, 90); dabke_key(2, 62, 90); }   /* (track 3's chord) */
        if (b == 440) dabke_freeze(2, 1);   /* (REC: held) */
        if (b == 480) { dabke_key(2, 50, 0); dabke_key(2, 57, 0); dabke_key(2, 62, 0); }
        if (b == 1400) { dabke_key(6, 65, 100); dabke_key(6, 68, 100); dabke_key(6, 71, 100); }   /* (his chord) */
        if (p == 1) {                    /* (the budget dipping and back, every two seconds; a render over 90 % read every
                                          * second) */
            int t = (b - 15000) % 2756, d = t < 55 ? 0 : t < 330 ? 1 : t < 606 ? 2 : t < 1019 ? 3 : t < 1432 ? 4 : 5;
            cpuScale = DIP[d];
            if ((b - 15000) % 1378 == 700) dabke_overload();
        } else
            cpuScale = scale;
        if (p == 2) {                    /* (thirty notes of his on top, 200 ms each, 133 ms apart) */
            int t = b - 29000, n = t / 459, at = t % 459;
            if (n < 30 && (at == 0 || at == 275))
                for (i = 0; i < 2; i++)
                    if (TOP[n % 10][i]) dabke_key(6, TOP[n % 10][i], at ? 0 : 100);
        }
        if (p != ph) {                   /* (a phase's counts) */
            if (ph >= 0) { k.played[ph] = st.answers - a0; k.drop[ph] = st.an_drop - d0; k.shed[ph] = (int)st.shed - s0; }
            a0 = st.answers; d0 = st.an_drop; s0 = (int)st.shed;
            ph = p;
        }
        dabke_load(0);
        dabke_render(out, BS, GAIN);
        trace(b);
        kk = an_kept();
        {
            int over = kk >= 0 && (float)plan_units(0, 0, &w0, &w1) > (float)st.budget * PARTS_OVER;
            k.r.kover += over;
            k.kover2 += over && was;
            was = over;
        }
        if (kk >= 0 && plan_units(0, 0, &w0, &w1) > st.budget) k.r.kpast++;
    }
    dabke_key(6, 65, 0); dabke_key(6, 68, 0); dabke_key(6, 71, 0);
    dabke_freeze(2, 0);
    dabke_run(0);
    for (b = 0; b < 4000; b++) { dabke_render(out, BS, GAIN); trace(44000 + b); }
    dabke_host_load(-1);
    cpuScale = 100;
    k.r.n = nn; k.r.shed = (int)st.shed; k.r.late = (int)st.late; k.kstart = AN.kstart; k.kgone = AN.kgone;
    qsort(buf, (size_t)nn, sizeof *buf, cmp_note);
    return k;
}
static kept_t kept_jam(int answer, int cores, int scale, note_t *buf)   /* (in a copy of this process as it started) */
{
    kept_t *r = mmap(NULL, sizeof(kept_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0), x;
    pid_t pid;
    int st2;
    fflush(stdout);
    pid = fork();
    if (pid == 0) { *r = kept_jam_in(answer, cores, scale, buf); _exit(0); }
    waitpid(pid, &st2, 0);
    x = *r;
    munmap(r, sizeof(kept_t));
    return x;
}

int main(void)
{
    note_t *A = mmap(NULL, sizeof(note_t) * NMAX, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    note_t *B = mmap(NULL, sizeof(note_t) * NMAX, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    int i, k, first;
    char w[200];
    run_t ro, ra;

    hostDrumsNow = 1;                   /* (0.40) the drums made at once on the first core on two cores too, as up to 0.39:
                                         * these checks hold 0.27's sound to the bit and the cloud's gates at loads
                                         * measured with the drums there (on two cores 0.40 makes them a block late on the
                                         * second: cores_check.c, and the jams of app/tests/*.txt run so) */

    /* 1. OFF: the busy jam as 0.27's engine renders it, to the bit; ANSWER's messages sent (OFF) or never */
    {
        uint64_t h0 = jam_hash_clean(0), h1 = jam_hash_clean(1);
        snprintf(w, sizeof w, "OFF: the busy jam on two cores, never sent: the same samples as 0.27's engine (%016llx)",
                 (unsigned long long)h0);
        check(h0 == REF027_HASH, w, (double)(h0 != REF027_HASH), 0);
        check(h1 == REF027_HASH, "OFF: ANSWER's messages sent (OFF, its voices): the same samples to the bit", (double)(h1 != h0), 0);
        check(jobs_run > 1000, "(that jam on two cores)", jobs_run, 1000);
    }

    /* 2. HIS NOTES ARE NEVER CUT, NOTHING OF HIS QUIETER (the owner, 12-01: "without risking ... sounds disappearing"):
     * the jam OFF against ON (ARP 32NDS, CHANCE 100 %), on two cores and one, traced block by block: his notes (keys,
     * REC's holds, the left hand, the bass line, the arpeggio's, the loop's), each its start, its letting go, its end the
     * same block; the shed order's count of his the same; each of his tracks as loud into the mix; the drone and the
     * rhythm's hits the same. (0.29) The cloud reads the load as the FM-1 would (the plan's time at that speed); the
     * guard the host's (as 0.28's checks), then the FM-1's too */
    {
        static const int SC[4] = {100, 200, 300, 450};
        int s, c, wt, lm;
        double dmax;
        for (lm = 0; lm <= 4; lm += 4)
        for (c = 2; c >= 1; c--)
            for (s = 0; s < 4; s++) {
                ro = jam_trace(0, c, SC[s], lm, 0, A);
                ra = jam_trace(1, c, SC[s], lm, 0, B);
                dmax = te_db(&ro, &ra, &wt);
                snprintf(w, sizeof w, "%s, as if %d %% as slow%s: his %d notes (%d let go by the cap) as without the cloud: "
                         "each starts, is let go, ends at the same block", c == 2 ? "two cores" : "one core", SC[s],
                         lm ? ", the guard reading the load as the FM-1 would" : "", ro.n, ro.shed);
                check(same_notes(A, ro.n, B, ra.n, 0, &first), w, first, -1);
                snprintf(w, sizeof w, "  the cloud's %u notes (%u not played or let go, %d at once at most), none of his let go "
                         "while one of its own sounded, never every voice in use (%u cut)", ra.answers, ra.drop, ra.maxcloud,
                         ra.cut);
                check(ra.shed == ro.shed && ra.hisfirst == 0 && (s > 0 || ra.answers > 100) && ra.maxcloud <= AN_MAX &&
                      ra.cut == 0, w, ra.hisfirst + ra.cut, 0);
                snprintf(w, sizeof w, "  each of his tracks as loud into the mix (%.4f dB at most), the drone (%.4f dB), the "
                         "rhythm's %u hits", dmax, 10.0 * log10((ra.drone + 1e-30) / (ro.drone + 1e-30)), ra.hits);
                check(dmax < 0.05 && fabs(ra.drone - ro.drone) <= 1e-9 * ro.drone && ra.hits == ro.hits && ra.hits > 20, w,
                      dmax, 0.05);
            }
        check(ra.drop > 0, "  squeezed (one core, as if 450 % as slow): some of the cloud's not played, never one of his",
              ra.drop, 1);
        ro = jam_trace(0, 2, 300, 0, 0, A);   /* (ON and ARP in turns, REVERSES 100 %: echoes too) */
        ra = jam_trace(2, 2, 300, 0, 0, B);
        check(same_notes(A, ro.n, B, ra.n, 0, &first) && ra.hisfirst == 0 && te_db(&ro, &ra, &wt) < 0.05,
              "ON and ARP in turns, REVERSES 100 %, three times as slow: his notes and tracks as without the cloud", first, -1);
        /* the load's guard: at the line where the cloud's notes go (75 %) his as without it, the cloud's let go, none new;
         * at the guard's (85 %) and at late renders the cloud's first, his no earlier than without it */
        ro = jam_trace(0, 2, 100, 1, 0, A);
        ra = jam_trace(1, 2, 100, 1, 0, B);
        snprintf(w, sizeof w, "the load at 75 %% (where the cloud's notes go): his notes as without the cloud, the cloud's let "
                 "go, none started (%d blocks paused)", ra.starved);
        check(same_notes(A, ro.n, B, ra.n, 0, &first) && ra.hisfirst == 0 && ra.starved > 2000, w, first, -1);
        ro = jam_trace(0, 2, 100, 2, 0, A);
        ra = jam_trace(1, 2, 100, 2, 0, B);
        snprintf(w, sizeof w, "the load at 85 %% (the guard's): his notes no earlier than without the cloud (%d let go, %d "
                 "with it)", ro.shed, ra.shed);
        check(same_notes(A, ro.n, B, ra.n, 1, &first) && ra.shed <= ro.shed && ra.hisfirst == 0, w, first, -1);
        ro = jam_trace(0, 2, 100, 3, 0, A);
        ra = jam_trace(1, 2, 100, 3, 0, B);
        snprintf(w, sizeof w, "late renders: the cloud's notes first, his no earlier than without it (%d let go, %d with it)",
                 ro.shed, ra.shed);
        check(same_notes(A, ro.n, B, ra.n, 1, &first) && ra.shed <= ro.shed && ra.hisfirst == 0, w, first, -1);
    }

    /* 2a. a full house: twelve notes of his held (two tracks of six, POLY), a note of his coming and going on a third, the
     * cloud at ARP 32NDS with REVERSES 100 %: it starts only while two voices stay free, so his notes always find one
     * and none of the cloud's is ever cut short for them (all sixteen in use); his notes as without it */
    {
        int pass, b, k2;
        run_t r[2];
        for (pass = 0; pass < 2; pass++) {
            int w0, w1, over = 0;
            nt = pass ? B : A; nn = 0;
            for (i = 0; i < NV; i++) cur[i] = -1;
            quiet(2);
            dabke_track_sound(5, SF_LEAD, MD_QANUN);
            dabke_track_sound(7, SF_LEAD, MD_NEY);
            dabke_tpar(0, P_PLAY, 2.0f); dabke_tpar(5, P_PLAY, 2.0f); dabke_tpar(7, P_PLAY, 2.0f);
            dabke_answer(0, pass ? DAB_ANS_ARP : DAB_ANS_OFF, 8, 100, 100, 30, 70);
            for (k2 = 0; k2 < 3; k2++) dabke_answer_voice(k2, k2 == 0 ? MD_QANUN : k2 == 1 ? MD_OUD : MD_ORGAN, 1.0f, 0);
            blocks(2);
            AN.cut = 0; st.shed = 0;
            for (k2 = 0; k2 < 6; k2++) { dabke_key(0, 60 + 2 * k2, 100); dabke_key(5, 48 + 2 * k2, 90); }
            for (b = 0; b < 6000; b++) {
                if (b % 150 == 20) dabke_key(7, 72 + (b / 150) % 5, 100);
                if (b % 150 == 120) dabke_key(7, 72 + (b / 150) % 5, 0);
                dabke_render(out, BS, GAIN);
                trace(b);
                (void)plan_units(1, 0, &w0, &w1);
                if (voices_used() > NV) over++;
            }
            for (k2 = 0; k2 < 6; k2++) { dabke_key(0, 60 + 2 * k2, 0); dabke_key(5, 48 + 2 * k2, 0); }
            for (b = 0; b < 4000; b++) { dabke_render(out, BS, GAIN); trace(6000 + b); }
            r[pass].n = nn; r[pass].shed = (int)st.shed; r[pass].cut = AN.cut; r[pass].answers = st.answers;
            r[pass].hisfirst = AN.hisfirst;
            qsort(pass ? B : A, (size_t)nn, sizeof(note_t), cmp_note);
        }
        snprintf(w, sizeof w, "a full house (twelve of his held, one coming and going): his %d notes as without the cloud, "
                 "the cloud's %u notes, none cut short for his (%u)", r[0].n, r[1].answers, r[1].cut);
        check(same_notes(A, r[0].n, B, r[1].n, 0, &first) && r[1].cut == 0 && r[1].shed == r[0].shed && r[1].hisfirst == 0 &&
              r[1].answers > 10, w, first, -1);
    }

    /* 2b. NO CRACKLE (the owner, 12-01: "without risking cracking sound"): his busiest jam with ANSWER ARP 32NDS, CHANCE
     * 100 %, the heaviest answer sound on all three (the ACCORDION, BUZZ and BREATH up: 36 units a note), two cores and
     * one, the processor as fast as assumed and as if two, three, four and a half times as slow, the load as the FM-1
     * would read it (0.29, the guard's and the cloud's): no late render (the plan never past a render's time), the
     * cloud's notes started under its line and never sounding past the budget; the plan past the budget only while
     * the cloud's notes fade out for his (5 ms), by no more than its share (a quarter of the budget); his notes as
     * without it. (0.36) The kept voice (ARP's last note sounding, an_kept) lives past his budget, never past the
     * parts' line */
    {
        static const int SC[4] = {100, 200, 300, 450};
        int s, c, wt;
        for (c = 2; c >= 1; c--)
            for (s = 0; s < 4; s++) {
                ro = jam_trace(0, c, SC[s], 4, 1, A);
                ra = jam_trace(1, c, SC[s], 4, 1, B);
                snprintf(w, sizeof w, "the heaviest answer sound, %s, as if %d %% as slow: no late render of its own (%d; %d "
                         "without the cloud), the plan at most %.0f %% of the budget (%.0f %% without)", c == 2 ? "two cores" :
                         "one core", SC[s], ra.late, ro.late, 100.0 * ra.plan_max, 100.0 * ro.plan_max);
                check(ra.late <= ro.late && (s > 1 || ra.late == 0) &&
                      ra.plan_max <= (ro.plan_max > 1.0 ? ro.plan_max : 1.0) + AN_SHARE + 1e-9, w, ra.late, ro.late);
                snprintf(w, sizeof w, "  its %u notes started under its line, never sounding past the budget (%d blocks), his "
                         "notes and tracks as without it (%.4f dB)", ra.answers, ra.over, te_db(&ro, &ra, &wt));
                check(ra.over == 0 && same_notes(A, ro.n, B, ra.n, 0, &first) && ra.hisfirst == 0 &&
                      te_db(&ro, &ra, &wt) < 0.05 && (s > 0 || ra.answers > 100), w, ra.over, 0);
                snprintf(w, sizeof w, "  its kept voice past the budget %d blocks, never past the parts' line (%d)", ra.kpast,
                         ra.kover);
                check(ra.kover == 0, w, ra.kover, 0);
            }
    }

    /* 2c. (0.29) THE GATE ON WHAT IS REAL (the FM-1, 12-01: with the rhythm running the cloud barely played; CLOUD
     * DROPPED 496 to 810 in two takes of nine seconds, LOAD 44 % measured, BUDGET 425, COST 261): his kind of jam at the
     * FM-1's speed, its load as the FM-1 would read it; nine seconds of his melody each: ANSWER ON at CHANCE 30 %, ON at
     * 100 %, ARP at 8THS and 100 %: the cloud plays four in five of the notes it chose to answer and more (played against
     * not played or let go), ARP each voice on its points (42 in nine seconds); his notes as without the cloud, none let
     * go, none late */
    {
        static const int MODE[3] = {DAB_ANS_ON, DAB_ANS_ON, DAB_ANS_ARP}, CH[3] = {30, 100, 100};
        static const char *const NAME[3] = {"ON, CHANCE 30 %", "ON, CHANCE 100 %", "ARP 8THS, CHANCE 100 %"};
        gate_t go = gate_jam(DAB_ANS_OFF, 30, 183, A), ga;
        int m;
        snprintf(w, sizeof w, "his kind of jam at the FM-1's speed (BUDGET 426), OFF: the load as the FM-1 would read it "
                 "%d %% at most, none of his %d notes let go, none late", go.load_max, go.r.n);
        check(go.r.shed == 0 && go.r.late == 0 && go.load_max > 50, w, go.r.shed, 0);
        for (m = 0; m < 3; m++) {
            double share;
            ga = gate_jam(MODE[m], CH[m], 183, B);
            share = (double)ga.played / (double)(ga.played + ga.drop > 0 ? ga.played + ga.drop : 1);
            snprintf(w, sizeof w, "  %s: the cloud played %u, %u not played or let go (%.0f %% played; not played: %u paused, "
                     "%u past its line, %u past the budget, %u no voice), its line's reading at most %d %%", NAME[m],
                     ga.played, ga.drop, 100.0 * share, ga.why[0], ga.why[1], ga.why[2], ga.why[3], ga.pk_max);
            check(share >= 0.8 && ga.played > (m ? 50u : 12u), w, 100.0 * share, 80);
            if (m == 2) {
                snprintf(w, sizeof w, "    ARP's voices on their points: %u, %u, %u of 42", ga.arp[0], ga.arp[1], ga.arp[2]);
                check(ga.arp[0] >= 40 && ga.arp[1] >= 40 && ga.arp[2] >= 40, w, ga.arp[0], 42);
            }
            snprintf(w, sizeof w, "    his %d notes as without the cloud (each starts, is let go, ends at the same block), none "
                     "let go (%d), none late (%d)", ga.r.n, ga.r.shed, ga.r.late);
            check(same_notes(A, go.r.n, B, ga.r.n, 0, &first) && ga.r.shed == 0 && ga.r.late == 0, w, first, -1);
        }
        /* heavier (as if 200 % as slow: his alone 69 %): the notes the cloud started play on, the reading with them
         * between its line (70: no new one) and the one where they go (75): ARP, two voices on every point of theirs */
        go = gate_jam(DAB_ANS_OFF, 30, 200, A);
        ga = gate_jam(DAB_ANS_ARP, 100, 200, B);
        snprintf(w, sizeof w, "  heavier (his alone %d %%), ARP 8THS at 100 %%: the reading with the cloud's %d %% at most, its "
                 "notes playing on (%u, %u, %u of 42; %u past its line, %u paused)", go.load_max, ga.pk_max, ga.arp[0],
                 ga.arp[1], ga.arp[2], ga.why[1], ga.why[0]);
        check(go.load_max >= 68 && ga.pk_max > 70 && ga.pk_max < 75 && ga.why[0] == 0 && ga.played >= 80 &&
              same_notes(A, go.r.n, B, ga.r.n, 0, &first) && ga.r.shed == 0 && ga.r.late == 0, w, ga.played, 84);
    }

    /* 2d. (0.29) the guard reads his load: the reading less the cloud's share of it (what its notes add to the plan,
     * smoothed as the platform smooths its reading), never more than his own. The FM-1's reading 20 points over its
     * plan (its other work), the cloud's arpeggios near its line, then four chords of twelve taking his load past the
     * guard's line (80 %) just after the cloud gave way: none of his let go earlier than without the cloud, none let go
     * that was not (the reading whole, as 0.28 read it: some of his let go earlier) */
    {
        int bad;
        ro = chords(0, 140, 20, 12, A);
        ra = chords(1, 140, 20, 12, B);
        no_less(A, ro.n, B, ra.n, &bad);
        snprintf(w, sizeof w, "his chords past the guard's line just after the cloud (the reading at most %d %%): his notes "
                 "no earlier than without it (%d let go, %d with it; %d of his not so)", ra.maxcloud, ro.shed, ra.shed, bad);
        check(bad == 0 && ra.shed <= ro.shed && ro.shed > 0 && ra.answers > 30 && ra.maxcloud >= 80, w, bad, 0);
        ro = chords(0, 200, 6, 4, A);    /* (his load rising slowly to the line, long after the cloud gave way: its share
                                          * in the reading followed to its last ten-thousandth of a point) */
        ra = chords(1, 200, 6, 4, B);
        no_less(A, ro.n, B, ra.n, &bad);
        snprintf(w, sizeof w, "  his load creeping to the guard's line long after the cloud gave way: no earlier (%d let go, "
                 "%d with it; %d of his not so)", ro.shed, ra.shed, bad);
        check(bad == 0 && ra.shed <= ro.shed && ro.shed > 0 && ra.answers > 30, w, bad, 0);
    }

    /* 2e. (0.29) the cloud's own share of the plan at most a quarter of the budget (its notes and their echoes, the
     * heaviest sound, a quiet song, one core, as if 150 % as slow: the line would let it take more): his twelve notes
     * at once taking the budget while the cloud's fade out (5 ms), the plan at most the budget and that quarter, no
     * render late */
    {
        static const float HK[7] = {0.9f, 0.8f, 30.0f, 0.6f, 0.9f, 0.005f, 0.6f};
        double sh = 0.0, pmax = 0.0, pmax_his = 0.0;
        int b, w0, w1, k2, late0, played, over = 0;
        quiet(1);
        cpuScale = 150;
        dabke_host_load(-2);
        dabke_track_sound(5, SF_LEAD, MD_QANUN);
        dabke_track_sound(7, SF_LEAD, MD_NEY);
        dabke_tpar(5, P_PLAY, 2.0f); dabke_tpar(7, P_PLAY, 2.0f);
        dabke_answer(0, DAB_ANS_ARP, 8, 100, 100, 30, 70);
        for (k2 = 0; k2 < 3; k2++) dabke_answer_voice(k2, MD_ACCORDION, 1.0f, HK);
        blocks(2);
        late0 = (int)st.late;
        st.answers = 0;
        dabke_key(0, 62, 100); dabke_key(0, 65, 100); dabke_key(0, 69, 100);
        for (b = 0; b < 3000; b++) {
            int all, his;
            if (b == 2000) for (k2 = 0; k2 < 6; k2++) { dabke_key(5, 48 + 2 * k2, 100); dabke_key(7, 72 + 2 * k2, 100); }
            dabke_load(0);
            dabke_render(out, BS, GAIN);
            all = plan_units(1, 0, &w0, &w1);
            his = plan_units(-1, 0, &w0, &w1);
            for (k2 = 0; k2 < NV; k2++)  /* (one of the cloud's sounding, not fading out, the plan past the budget) */
                if (vo[k2].used && vo[k2].m == R_ANS && !vo[k2].die && plan_units(0, 0, &w0, &w1) > st.budget) { over++; break; }
            if ((double)(all - his) / st.budget > sh) sh = (double)(all - his) / st.budget;
            if ((double)all / st.budget > pmax) pmax = (double)all / st.budget;
            if ((double)his / st.budget > pmax_his) pmax_his = (double)his / st.budget;
        }
        played = (int)st.answers;
        snprintf(w, sizeof w, "the cloud's share of the plan at most a quarter of the budget (%.0f %% at most; %d notes and "
                 "echoes of the heaviest sound)", 100.0 * sh, played);
        check(sh <= AN_SHARE + 1e-9 && sh > 0.15 && played > 20, w, sh, AN_SHARE);
        snprintf(w, sizeof w, "  his twelve at once, the cloud's going at once (5 ms; %d blocks sounding past the budget): the "
                 "plan at most %.0f %% of the budget (his alone %.0f %%), no render late (%d)", over, 100.0 * pmax,
                 100.0 * pmax_his, (int)st.late - late0);
        check(over == 0 && pmax <= (pmax_his > 1.0 ? pmax_his : 1.0) + AN_SHARE + 1e-9 && (int)st.late == late0, w, pmax,
              1.25);
        for (k2 = 0; k2 < 6; k2++) { dabke_key(5, 48 + 2 * k2, 0); dabke_key(7, 72 + 2 * k2, 0); }
        dabke_key(0, 62, 0); dabke_key(0, 65, 0); dabke_key(0, 69, 0);
        dabke_host_load(-1);
        cpuScale = 100;
        blocks(3000);
    }

    /* 2f. (0.29) renders out of time with the cloud's notes in them (they went at the load's line, fading out in
     * those renders): his voice cap as it was, his notes as without the cloud (where, with no cloud, none ran out of
     * time). Ten of his held (two tracks, POLY), the cloud's arpeggios, the load at its line one block, then three
     * renders out of time */
    {
        int pass, b, k2;
        run_t r[2];
        for (pass = 0; pass < 2; pass++) {
            nt = pass ? B : A; nn = 0;
            for (i = 0; i < NV; i++) cur[i] = -1;
            quiet(2);
            dabke_track_sound(5, SF_LEAD, MD_ORGAN);
            dabke_tpar(0, P_PLAY, 2.0f); dabke_tpar(5, P_PLAY, 2.0f);
            dabke_answer(0, pass ? DAB_ANS_ARP : DAB_ANS_OFF, 4, 100, 0, 30, 70);
            for (k2 = 0; k2 < 3; k2++) dabke_answer_voice(k2, k2 == 0 ? MD_QANUN : k2 == 1 ? MD_OUD : MD_ORGAN, 1.0f, 0);
            blocks(2);
            st.shed = 0;
            for (k2 = 0; k2 < 5; k2++) { dabke_key(0, 60 + 2 * k2, 100); dabke_key(5, 48 + 2 * k2, 90); }
            for (b = 0; b < 4000; b++) {
                dabke_host_load(b == 2000 ? 76 : -1);   /* (one block at the line where the cloud's notes go) */
                dabke_load(0);
                if (pass && b >= 2001 && b <= 2003) dabke_overload();   /* (its renders out of time: the cloud's alone) */
                dabke_render(out, BS, GAIN);
                trace(b);
            }
            for (k2 = 0; k2 < 5; k2++) { dabke_key(0, 60 + 2 * k2, 0); dabke_key(5, 48 + 2 * k2, 0); }
            for (b = 0; b < 3000; b++) { dabke_render(out, BS, GAIN); trace(4000 + b); }
            dabke_host_load(-1);
            r[pass].n = nn; r[pass].shed = (int)st.shed; r[pass].answers = st.answers;
            r[pass].maxcloud = voice_cap;
            qsort(pass ? B : A, (size_t)nn, sizeof(note_t), cmp_note);
        }
        snprintf(w, sizeof w, "three renders out of time with the cloud's notes fading in them: his %d notes as without the "
                 "cloud (%d let go; his cap %d)", r[0].n, r[1].shed, r[1].maxcloud);
        check(same_notes(A, r[0].n, B, r[1].n, 0, &first) && r[1].shed == r[0].shed && r[1].maxcloud == NV &&
              r[1].answers > 10, w, first, -1);
    }

    /* 2g. (0.29) the load's peak of late: the load at the line where the cloud's notes go (75 %), then back down: its
     * peak falls back ten points a second, the cloud's notes start again once that peak with them is under its line
     * (70 %): the pause over (half a second), an answer 0.57 s on not played yet (the peak 69, the note 2); a second
     * later all three played */
    {
        uint32_t why1;
        int c1;
        quiet(2);
        ans(DAB_ANS_ON, 2, 100, 0, 30, 70);
        blocks(4);
        dabke_host_load(75);
        dabke_load(0);
        blocks(400);
        dabke_host_load(-1);
        dabke_load(0);
        for (i = 0; i < 4; i++) AN.why[i] = 0;
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        blocks(551);                     /* (0.4 s) */
        dabke_key(0, 62, 100);
        blocks(260);                     /* (0.19 s: the first onset) */
        why1 = AN.why[1];
        c1 = (int)AN.cnt[0];
        dabke_key(0, 62, 0);
        blocks(1000);                    /* (1.6 s from the load's fall) */
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        dabke_key(0, 62, 100);
        blocks(827);
        snprintf(w, sizeof w, "the load's peak of late: after the load at 75 %%, the pause over, an answer 0.57 s on not played "
                 "(%u past its line); at 1.6 s, all three (%u, %u, %u)", why1, AN.cnt[0], AN.cnt[1], AN.cnt[2]);
        check(why1 == 1 && c1 == 0 && AN.why[0] == 0 && AN.cnt[0] == 1 && AN.cnt[1] == 1 && AN.cnt[2] == 1, w, why1, 1);
        dabke_key(0, 62, 0);
        blocks(3000);
    }

    /* 2h. (0.36) THE KEPT VOICE (the owner's 12-03: "the answer cut when i play multiple notes on track 7 while the
     * others tracks are playing"; 0.35 on his FM-1: four in ten of the cloud's points not played, with his chords most of
     * them): his jam of that night (kept_jam), OFF against ARP 16THS, two cores at the FM-1's speed and with the plan
     * near the budget as his was, one core: the cloud plays its points (one in fifty not played at most), its kept voice
     * past the parts' line never two blocks in a row, none late; his notes no fewer and none let go or ending earlier
     * than without the cloud, none more let go. (0.35's engine on the same: two cores, 10 of the 80 points with the
     * budget dipping not played, and every one of them with the plan near the budget; one core, 56 of 81) */
    {
        static const char *const PH[3] = {"his chord held", "the budget dipping, renders over 90 %", "his notes on top"};
        static const int KC[3][2] = {{2, 183}, {2, 215}, {1, 183}};
        int c, bad, p;
        for (c = 0; c < 3; c++) {
            kept_t ko = kept_jam(0, KC[c][0], KC[c][1], A), ka = kept_jam(1, KC[c][0], KC[c][1], B);
            for (p = 0; p < 3; p++) {
                snprintf(w, sizeof w, "%s%s, as if %d %% as slow, %s: the cloud played %u of its points, %u not played or let "
                         "go (his let go: %d, %d without it)", p ? "  " : "his jam of 12-03, ", KC[c][0] == 2 ? "two cores" :
                         "one core", KC[c][1], PH[p], ka.played[p], ka.drop[p], ka.shed[p], ko.shed[p]);
                check(ka.played[p] >= 55 && ka.drop[p] <= ka.played[p] / 50 && ka.shed[p] <= ko.shed[p], w, ka.drop[p], 0);
            }
            no_less(A, ko.r.n, B, ka.r.n, &bad);
            snprintf(w, sizeof w, "  his %d notes no fewer, none let go or ending earlier than without the cloud (%d not so), "
                     "none late (%d; %d without)", ka.r.n, bad, ka.r.late, ko.r.late);
            check(bad == 0 && ka.r.shed <= ko.r.shed && ka.r.late == 0 && ko.r.late == 0, w, bad, 0);
            snprintf(w, sizeof w, "  its kept voice past the budget %d blocks, past the parts' line %d (two in a row %d); "
                     "started anew %u, let go %u", ka.r.kpast, ka.r.kover, ka.kover2, ka.kstart, ka.kgone);
            check(ka.kover2 == 0, w, ka.kover2, 0);
        }
    }

    /* 3. ON: one note answered by each voice, a quarter, a half, three quarters of a beat on (90: 167, 333, 500 ms), each
     * in its place, a little softer */
    {
        int on1 = -1, on2 = -1, on3 = -1, b;
        quiet(2);
        ans(DAB_ANS_ON, 2, 100, 0, 30, 70);
        blocks(4);
        dabke_key(0, 62, 100);
        for (b = 0; b < 1400 && on3 < 0; b++) {
            dabke_render(out, BS, GAIN);
            if (on1 < 0 && AN.cnt[0]) on1 = b;
            if (on2 < 0 && AN.cnt[1]) on2 = b;
            if (on3 < 0 && AN.cnt[2]) on3 = b;
        }
        snprintf(w, sizeof w, "ON: voice 1 a quarter of a beat on (%.0f ms), voice 2 half (%.0f), voice 3 three quarters (%.0f) "
                 "at 90", ms_of((uint32_t)on1 * BS), ms_of((uint32_t)on2 * BS), ms_of((uint32_t)on3 * BS));
        check(fabs(ms_of((uint32_t)on1 * BS) - 166.7) < 1.5 && fabs(ms_of((uint32_t)on2 * BS) - 333.3) < 1.5 &&
              fabs(ms_of((uint32_t)on3 * BS) - 500.0) < 1.5, w, on1, 230);
        check(AN.lvel[0] >= 72 && AN.lvel[0] <= 86 && AN.lvel[1] >= 72 && AN.lvel[2] <= 86, "  each a little softer (72 to 86 % "
              "of his velocity)", AN.lvel[0], 79);
        k = 1;
        for (i = 0; i < AN_MAX; i++)
            if (cn[i].live) {
                float l = cn[i].gl1, r = cn[i].gr1, p = AN_PAN[cn[i].vi], u = (p + 1.0f) * 0.125f;
                double g = AN.cloud * AN_TRIM * AN.vg[cn[i].vi];
                if (fabs(l * l + r * r - 2.0 * g * g) > 1e-4 * g * g ||
                    fabs(atan2(r, l) - 2.0 * M_PI * u) > 1e-3) k = 0;
            }
        check(k && AN.n == 3, "  each in its place: voice 1 left, 2 a little right of the centre, 3 right (equal power)", AN.n, 3);
        dabke_key(0, 62, 0);
        blocks(3000);
        check(AN.n == 0 && st.cloud == 0, "  rung out: nothing of the cloud left", AN.n, 0);
        dabke_par(P_TEMPO, 140.0f);
        blocks(2);
        AN.cnt[0] = 0;
        dabke_key(0, 62, 100);
        for (b = 0; b < 400 && !AN.cnt[0]; b++) dabke_render(out, BS, GAIN);
        snprintf(w, sizeof w, "  at 140: a quarter of a beat (%.0f ms)", ms_of((uint32_t)b * BS));
        check(fabs(ms_of((uint32_t)b * BS) - 107.1) < 1.5, w, b, 148);
        dabke_key(0, 62, 0);
        blocks(3000);
    }

    /* 4. (0.30) his key, always (the owner's 12-02 "I want them the same note I'm playing, not varied"): Bayati on D
     * (D Eh F G A Bb C), every key of three octaves, CHANCE 100 %: each answer his key exactly (one outside the maqam
     * too, as he plays it), sounding in its tuning (Eh a quarter tone flat). Up to 0.29: in the maqam, his note most of
     * the time, the next up or down or the octave up now and then */
    {
        static const int BAY[12] = {1, -1, 1, -1, 1, 1, -1, 1, -1, 1, 1, -1};   /* (C .. B, Bayati on D: 1 in it, -1 out) */
        int same = 0, other = 0, out = 0, tuned = 1, total = 0, n;
        quiet(1);
        for (i = 0; i < 12; i++) dabke_ntune(i, i == 4 ? -50 : 0);   /* (E a quarter tone flat) */
        dabke_par(P_SCALE, (float)(1 << 0 | 1 << 2 | 1 << 4 | 1 << 5 | 1 << 7 | 1 << 9 | 1 << 10));
        ans(DAB_ANS_ON, 2, 100, 0, 30, 70);
        blocks(4);
        AN.outside = 0;
        for (n = 48; n < 84; n++) {
            int j;
            for (j = 0; j < 3; j++) AN.lnote[j] = -1;
            dabke_key(0, n, 100);
            blocks(8);
            dabke_key(0, n, 0);
            blocks(700);
            for (j = 0; j < 3; j++) {
                total++;
                if (AN.lnote[j] == n) same++;
                else other++;
                if (BAY[n % 12] < 0) out++;
            }
            for (i = 0; i < NV; i++)     /* (any sounding: its pitch in the maqam's tuning) */
                if (vo[i].used && vo[i].m == R_ANS && fabsf(vo[i].base - (key_pitch(vo[i].n) + K.tune)) > 1e-4f) tuned = 0;
        }
        snprintf(w, sizeof w, "his key, always: %d answers to 36 keys, each his key (%d another)", total, other);
        check(same == total && total == 108, w, other, 0);
        snprintf(w, sizeof w, "  his keys outside BAYATI ON D answered as he plays them (%d answers)", out);
        check(AN.outside == (uint32_t)out && out == 45, w, (int)AN.outside, out);
        check(fabsf(key_pitch(64) - 63.5f) < 1e-5f, "  Eh a quarter tone flat, in the maqam's tuning", (int)(key_pitch(64) * 10.0f),
              635);
        check(tuned, "  each sounding in the maqam's tuning (its key's, as every note of DABKE's)", tuned, 1);
    }

    /* 5. CHANCE: at 30 %, about three in ten; at 0, none */
    {
        int b, n;
        quiet(2);
        ans(DAB_ANS_ON, 2, 30, 0, 30, 70);
        blocks(4);
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        for (n = 0; n < 200; n++) {
            dabke_key(0, 62 + (n % 7), 100);
            blocks(4);
            dabke_key(0, 62 + (n % 7), 0);
            for (b = 0; b < 600 && AN.nq; b++) dabke_render(out, BS, GAIN);
        }
        k = (int)(AN.cnt[0] + AN.cnt[1] + AN.cnt[2]);
        snprintf(w, sizeof w, "CHANCE 30 %%: %d of 600 possible answers (%u, %u, %u)", k, AN.cnt[0], AN.cnt[1], AN.cnt[2]);
        check(k > 140 && k < 220 && AN.cnt[0] > 40 && AN.cnt[1] > 40 && AN.cnt[2] > 40, w, k, 180);
        ans(DAB_ANS_ON, 2, 0, 0, 30, 70);
        blocks(1);
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        for (n = 0; n < 20; n++) { dabke_key(0, 62, 100); blocks(40); dabke_key(0, 62, 0); blocks(40); }
        check(AN.cnt[0] + AN.cnt[1] + AN.cnt[2] == 0, "CHANCE 0: none", AN.cnt[0] + AN.cnt[1] + AN.cnt[2], 0);
        blocks(3000);
    }

    /* 6. ARP: notes held (keys, then REC's hold), each voice on its points (8THS: voice 2 on the 8ths, 1 and 3 on the 16ths
     * between; 16THS all on the 16ths), its own order; let go: none more */
    {
        int b, phase_ok = 1, c8 = 0, n1, up = 1, down = 1, prev1 = -1, prev2 = 999;
        uint32_t last[3] = {0, 0, 0};
        quiet(2);
        ans(DAB_ANS_ARP, 2, 100, 0, 30, 70);
        blocks(4);
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        dabke_key(0, 62, 100); dabke_key(0, 65, 100); dabke_key(0, 69, 100);
        for (b = 0; b < 2756; b++) {     /* (two seconds: three beats at 90) */
            dabke_render(out, BS, GAIN);
            for (i = 0; i < 3; i++)
                if (AN.cnt[i] != last[i]) {
                    uint32_t ph = AN.lph[i] % BEAT, want = i == 1 ? 0u : BEAT / 4u;
                    last[i] = AN.cnt[i];
                    ph = ph % (BEAT / 2u);   /* (its place in its 8th) */
                    if (!(ph >= want && ph < want + 80u)) phase_ok = 0;
                    if (i == 0) { if (prev1 >= 0 && !(AN.lkey[0] > prev1 || (prev1 == 69 && AN.lkey[0] == 62))) up = 0; prev1 = AN.lkey[0]; }
                    if (i == 1) { if (prev2 < 999 && !(AN.lkey[1] < prev2 || (prev2 == 62 && AN.lkey[1] == 69))) down = 0; prev2 = AN.lkey[1]; }
                    c8++;
                }
        }
        n1 = (int)AN.cnt[0];
        snprintf(w, sizeof w, "ARP 8THS, three keys held two seconds at 90: %u, %u, %u notes (six a voice, give or take one)",
                 AN.cnt[0], AN.cnt[1], AN.cnt[2]);
        check(n1 >= 5 && n1 <= 7 && AN.cnt[1] >= 5 && AN.cnt[1] <= 7 && AN.cnt[2] >= 5 && AN.cnt[2] <= 7, w, n1, 6);
        check(phase_ok && c8 > 12, "  on its points: voice 2 on the 8ths, voices 1 and 3 on the 16ths between", phase_ok, 1);
        check(up && down, "  voice 1 up the keys held, voice 2 down (his keys they answer)", up + down, 2);
        dabke_key(0, 62, 0); dabke_key(0, 65, 0); dabke_key(0, 69, 0);
        blocks(2);
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        blocks(1400);
        check(AN.cnt[0] + AN.cnt[1] + AN.cnt[2] == 0, "  let go: the arpeggios end (their tails ring)", AN.cnt[0] + AN.cnt[1], 0);
        ans(DAB_ANS_ARP, 4, 100, 0, 30, 70);
        blocks(2);
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        dabke_key(0, 62, 100); dabke_key(0, 65, 100); dabke_key(0, 69, 100);
        blocks(2756);
        snprintf(w, sizeof w, "  16THS: twice as many (%u, %u, %u)", AN.cnt[0], AN.cnt[1], AN.cnt[2]);
        check(AN.cnt[0] >= 11 && AN.cnt[0] <= 13 && AN.cnt[1] >= 11 && AN.cnt[2] >= 11, w, AN.cnt[0], 12);
        dabke_freeze(0, 1);              /* (REC holds them: the arpeggios play on with no key down) */
        dabke_key(0, 62, 0); dabke_key(0, 65, 0); dabke_key(0, 69, 0);
        blocks(4);
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        blocks(1378);
        check(AN.cnt[0] >= 5 && AN.cnt[1] >= 5, "  REC's hold, no key down: they play on", AN.cnt[0], 6);
        dabke_freeze(0, 0);
        blocks(3000);
        ans(DAB_ANS_ARP, 8, 100, 0, 30, 70);   /* (32NDS, the rhythm running: on its clock) */
        dabke_run(1);
        blocks(100);
        for (i = 0; i < 3; i++) AN.cnt[i] = 0;
        dabke_key(0, 62, 100); dabke_key(0, 65, 100);
        blocks(1378);
        snprintf(w, sizeof w, "  32NDS, the rhythm running (one second at 90: about twelve a voice): %u, %u, %u", AN.cnt[0],
                 AN.cnt[1], AN.cnt[2]);
        check(AN.cnt[0] >= 10 && AN.cnt[0] <= 13 && AN.cnt[2] >= 10, w, AN.cnt[0], 12);
        dabke_key(0, 62, 0); dabke_key(0, 65, 0);
        dabke_run(0);
        blocks(3000);
    }

    /* 7. (0.35) the answer's ATTACK, where REVERSES was (the owner's 12-02 "remove the reverses and put attack there
     * instead"): no echo any more; at 100 the answer (voice 1, the QANUN, plucked) fades in: a few % 30 ms in, more 400
     * ms in; at 0 its pluck whole at once, as ever */
    {
        int b, a;
        for (a = 0; a <= 100; a += 100) {
            float g30 = -1.0f, g400 = -1.0f;
            int b0 = -1;
            quiet(2);
            ans(DAB_ANS_ON, 2, 100, a, 30, 70);
            blocks(4);
            AN.echoes = 0;
            dabke_key(0, 62, 100);
            for (b = 0; b < 1600; b++) {
                int k;
                dabke_render(out, BS, GAIN);
                for (k = 0; k < AN_MAX; k++)
                    if (cn[k].live && !cn[k].rv && cn[k].vi == 0 && vo[cn[k].slot].used) {
                        const voice_t *v = &vo[cn[k].slot];
                        float lv = 1.0f - TA[0].atkW + TA[0].atkW * v->ag;
                        if (b0 < 0) b0 = b;      /* (its onset: the first block it sounds) */
                        if (b == b0 + (int)(30 * SR / 1000 / BS) && g30 < 0.0f) g30 = lv;
                        if (b == b0 + (int)(300 * SR / 1000 / BS) && g400 < 0.0f) g400 = lv;
                    }
            }
            dabke_key(0, 62, 0);
            blocks(2000);
            snprintf(w, sizeof w, "ATTACK %d: its level 30 ms in %.3f, 300 ms in %.3f; %u echoes", a, g30, g400, AN.echoes);
            if (a == 0)
                check(g30 > 0.99f && AN.echoes == 0, w, g30, 1);
            else
                check(g30 >= 0.0f && g30 < 0.1f && g400 > g30 + 0.1f && AN.echoes == 0, w, g30, 0);
        }
        ans(DAB_ANS_ON, 2, 100, 0, 30, 70);
        blocks(4);
    }

    /* 8. the voices' instruments, each answering as loud as the others (DAB_AN_DB: K-weighted, against the core's notes) */
    {
        static const int8_t DB[MD_COUNT] = DAB_AN_DB;
        double lo = 1e9, hi = -1e9;
        int m;
        for (m = 0; m < MD_COUNT; m++) {
            double e = 0.0;
            int n, b, j;
            quiet(1);
            dabke_mute(1);
            dabke_answer(0, DAB_ANS_ON, 2, 100, 0, 0, 70);
            for (j = 0; j < 3; j++) dabke_answer_voice(j, m, (float)pow(10.0, DB[m] / 200.0), 0);
            blocks(2);
            for (n = 0; n < 12; n++) {
                dabke_key(0, 60 + 2 * (n % 6), 100);
                for (b = 0; b < 640; b++) {
                    dabke_render(out, BS, GAIN);
                    if (b == 560) dabke_key(0, 60 + 2 * (n % 6), 0);
                    for (j = 0; j < 2 * BS; j++) e += (double)out[j] * out[j];
                }
            }
            e = 10.0 * log10(e + 1.0);
            if (e < lo) lo = e;
            if (e > hi) hi = e;
        }
        snprintf(w, sizeof w, "the thirteen instruments' answers within %.1f dB of each other (plain power)", hi - lo);
        check(hi - lo < 4.0, w, hi - lo, 4.0);
    }

    /* 9. the cloud on two cores as on one (the ORGAN on all three and the core: no noise in it) */
    {
        int32_t (*one)[2 * BS] = mmap(NULL, 3000 * 2 * BS * sizeof(int32_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
        double worst = 0.0, peak = 0.0;
        pid_t pid;
        int st2;
        fflush(stdout);
        pid = fork();
        if (pid == 0) {
            quiet(1);
            dabke_track_sound(0, SF_LEFT, MD_ORGAN);
            dabke_answer(0, DAB_ANS_ARP, 4, 100, 0, 0, 70);
            for (i = 0; i < 3; i++) dabke_answer_voice(i, MD_ORGAN, 1.0f, 0);
            blocks(2);
            dabke_key(0, 62, 100); dabke_key(0, 65, 100); dabke_key(0, 69, 100);
            for (i = 0; i < 3000; i++) { dabke_render(out, BS, GAIN); memcpy(one[i], out, sizeof(int32_t) * 2 * BS); }
            _exit(0);
        }
        waitpid(pid, &st2, 0);
        quiet(2);
        dabke_track_sound(0, SF_LEFT, MD_ORGAN);
        dabke_answer(0, DAB_ANS_ARP, 4, 100, 0, 0, 70);
        for (i = 0; i < 3; i++) dabke_answer_voice(i, MD_ORGAN, 1.0f, 0);
        blocks(2);
        k = jobs_run;
        dabke_key(0, 62, 100); dabke_key(0, 65, 100); dabke_key(0, 69, 100);
        for (i = 0; i < 3000; i++) {
            int j;
            dabke_render(out, BS, GAIN);
            for (j = 0; j < 2 * BS; j++) {
                double d = fabs((double)out[j] - one[i][j]);
                if (d > worst) worst = d;
                if (fabs((double)one[i][j]) > peak) peak = fabs((double)one[i][j]);
            }
        }
        snprintf(w, sizeof w, "two cores: the cloud and the core as on one (%.0f steps of 24 bits apart at most, %d jobs)", worst,
                 jobs_run - k);
        check(peak > 1e5 && worst <= 8.0 && jobs_run - k > 1000, w, worst, 8.0);
    }

    /* 10. any of DABKE's sounds on a voice (the owner, 12-01: "with the instrument that I want"): a ready sound's or a MY
     * SOUND's knobs make its sound (SAZ: the BUZUQ, TONE 90, BUZZ 55, its 2 s ring), its start at most 60 ms, a sustained
     * one ringing 0.25 to 1.5 s; the instrument alone as it starts */
    {
        static const float SAZ[7] = {0.9f, 0.55f, 0.0f, 0.2f, 0.5f, 0.005f, 2.0f}, PAD[7] = {0.5f, 0.0f, 10.0f, 0.0f, 0.4f, 0.4f, 3.0f};
        tone_t want;
        quiet(1);
        dabke_answer(0, DAB_ANS_ON, 2, 100, 0, 30, 70);
        dabke_answer_voice(0, MD_BUZUQ, 1.0f, SAZ);
        dabke_answer_voice(1, MD_STRINGS, 1.0f, PAD);
        dabke_answer_voice(2, MD_ORGAN, 1.0f, 0);
        blocks(1);
        make_tone(&want, MD_BUZUQ, 0.9f, 0.55f, 0.0f, 0.2f, 0.5f, 0.005f, 2.0f);
        buzz_heard(&want, MD_BUZUQ, 0.9f, 0.55f);
        check(TA[0].model == MD_BUZUQ && fabsf(TA[0].rings - 2.0f) < 1e-6f && fabsf(TA[0].lpF - want.lpF) < 1e-6f &&
              fabsf(TA[0].bright - want.bright) < 1e-6f && fabsf(TA[0].drive - want.drive) < 1e-6f,
              "any sound: a ready sound's knobs on voice 1 (SAZ: the BUZUQ, its TONE, BUZZ and its 2 s ring)", TA[0].rings, 2.0);
        make_tone(&want, MD_STRINGS, 0.5f, 0.0f, 10.0f, 0.0f, 0.4f, 0.06f, 1.5f);
        check(TA[1].model == MD_STRINGS && fabsf(TA[1].atkN - want.atkN) < 1e-6f && fabsf(TA[1].relN - want.relN) < 1e-6f,
              "  a slow one answering: its start at most 60 ms, its ring at most 1.5 s", TA[1].atkN, want.atkN);
        make_tone(&want, MD_ORGAN, MD_DEF[MD_ORGAN][0], 0.0f, MD_DEF[MD_ORGAN][2], MD_DEF[MD_ORGAN][3], MD_DEF[MD_ORGAN][4],
                  0.005f, 0.6f);
        check(TA[2].model == MD_ORGAN && fabsf(TA[2].drive - 1.0f) < 1e-6f && fabsf(TA[2].relN - want.relN) < 1e-6f,
              "  the instrument alone: the ORGAN plain (no buzz), a quick start, a soft 0.6 s ring", TA[2].drive, 1.0);
        dabke_key(0, 62, 100);
        blocks(900);
        check(AN.cnt[0] + AN.cnt[1] + AN.cnt[2] >= 3 && AN.outside == 0, "  each answers", AN.cnt[0], 1);
        dabke_key(0, 62, 0);
        blocks(3000);
    }

    /* 11. its cost: each instrument's notes as the cloud's, at its own knobs and at its heaviest (BUZZ, BREATH up), against
     * his MIJWIZ note's 26 units, on this machine (printed); its units (AN_U, what the gate and the guard count) no less;
     * and its memory (printed) */
    {
        static const char *const NM[MD_COUNT] = {"MIJWIZ", "ZURNA", "KEY LEAD", "VIOLIN", "NEY", "ACCORDION", "STRINGS",
                                                 "ORGAN", "BUZUQ", "OUD", "QANUN", "BRASS", "SQUARE"};
        static const float HK[7] = {0.9f, 0.8f, 30.0f, 0.6f, 0.9f, 0.005f, 0.6f};
        double base = 0.0, ref = 0.0;
        int m, under = 0;
        for (m = -2; m < MD_COUNT; m++) {
            double best[2] = {1e30, 1e30};
            int heavy;
            for (heavy = 0; heavy < (m >= 0 ? 2 : 1); heavy++) {
                int rep;
                for (rep = 0; rep < 9; rep++) {
                    struct timespec t0, t1;
                    double ns;
                    int b, j;
                    quiet(1);
                    dabke_track_sound(0, SF_LEAD, MD_MIJWIZ);
                    dabke_tpar(0, P_PLAY, 2.0f);
                    dabke_tpar(0, P_ORNAMOUNT, 0.0f);
                    dabke_tpar(0, P_ORNAMENT, 0.0f);
                    dabke_par(P_ORNAMOUNT, 0.0f);
                    blocks(1);
                    if (m == -1)             /* (his six MIJWIZ notes: the reference) */
                        for (j = 0; j < 6; j++) dabke_key(0, 60 + 2 * j, 100);
                    if (m >= 0) {            /* (six of the cloud's, held) */
                        AN.on = DAB_ANS_ON;
                        for (j = 0; j < 3; j++) dabke_answer_voice(j, m, 1.0f, heavy ? HK : 0);
                        blocks(1);
                        for (j = 0; j < 6; j++) {
                            int ci = 0, sl = an_take(0, j % 3, 0, &ci);
                            cn_t *c;
                            if (sl < 0) break;
                            c = &cn[ci]; c->slot = (uint8_t)sl; c->vi = (uint8_t)(j % 3); c->rv = 0; c->live = 1; c->g = 1.0f;
                            c->at = AN.clk; c->len = 100000000u; c->off = AN.clk + 100000000u;
                            an_start(sl, ci, 60 + 2 * j, 100);
                            an_target(c, AN.clk, &c->gl, &c->gr); c->gl1 = c->gl; c->gr1 = c->gr;
                            AN.n++;
                        }
                    }
                    for (b = 0; b < 3; b++) dabke_render(out, 256, GAIN);
                    clock_gettime(CLOCK_MONOTONIC, &t0);
                    for (b = 0; b < 100; b++) dabke_render(out, 256, GAIN);
                    clock_gettime(CLOCK_MONOTONIC, &t1);
                    ns = ((double)(t1.tv_sec - t0.tv_sec) * 1e9 + (double)(t1.tv_nsec - t0.tv_nsec)) / 100.0;
                    if (ns < best[heavy]) best[heavy] = ns;
                }
            }
            if (m == -2) base = best[0];
            else if (m == -1) {
                ref = (best[0] - base) / 6.0;
                printf("  (cost: a render of 256 frames, nothing sounding: %.0f ns; his MIJWIZ note %.0f ns: 26 units)\n", base, ref);
            } else {
                double u0 = (best[0] - base) / 6.0 / ref * 26.0, u1 = (best[1] - base) / 6.0 / ref * 26.0, mx = u0 > u1 ? u0 : u1;
                printf("  (cost: %-10s a cloud note %4.1f units, its heaviest knobs %4.1f; counted %d)\n", NM[m], u0, u1, AN_U[m]);
                if ((double)AN_U[m] < 0.8 * mx) under++;
            }
        }
        check(!under, "  each instrument's cloud notes counted at their cost at least (its heaviest knobs; a fifth for this "
              "machine's timing)", under, 0);
        printf("  (memory: the cloud's list %u B, its sounds %u B, its lines %u B, its state %u B, all in the pool; the voice %u "
               "B as 0.27's)\n", (unsigned)sizeof cn, (unsigned)sizeof TA, (unsigned)(sizeof anL + sizeof anR),
               (unsigned)sizeof AN, (unsigned)sizeof(voice_t));
    }

    printf("answer_check: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
#endif
