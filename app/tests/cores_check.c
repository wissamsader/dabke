/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.25) DABKE's notes on the FM-1's two cores (dabke.c voices_run and voices_job; one-feel-plan-1201.md B6, as COMBO's
 * and DRIFT's): the same sound as on one core (a sound with no noise in it: to the rounding), more notes at once where
 * one core ran out, and the second core's work never trusted when it should not be: a guard word read wrong, a line not
 * a number, a job the platform dropped or never took, the job's argument read wrong, a note's index read wrong. Its
 * notes made on the first core or checked, never all cut; one core from then. dabke.c is included whole, with this
 * file's own second core (a job runs at once, as the simulator's; it can drop one, or be off). run_tests.sh builds and
 * runs it (BASE: fm1-base):
 *   cc -O1 -std=c99 -w -DPLAT_HOST -I app -I BASE/include app/tests/cores_check.c -o OUT/cores_check -lm */
#define PLAT_HOST 1
#define _DARWIN_C_SOURCE 1               /* (mmap's MAP_ANON, fork) */
#define _DEFAULT_SOURCE 1
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
static int drop_next;                    /* the next wait: the platform gave the core up during the job */
static int core_off;                     /* the platform gave the core up while idle: run takes no job */
static int jobs_run;                     /* the jobs it ran */
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg)
{
    if (core_off) return 0;
    jobs_run++;
    fn(arg);
    return 1;
}
int plat_cpu2_wait(void) { if (drop_next) { drop_next = 0; return -1; } return 0; }
int plat_cpu2_on(void) { return !core_off; }
uint32_t plat_ticks24(void) { return 0; }
#include "dabke.c"

static int32_t out[2 * 256];
static int fails, checks;
static void check(int ok, const char *what, double got, double want)
{
    checks++;
    printf("%-88s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) { fails++; printf("      got %.6g, want %.6g\n", got, want); }
}
#define GAIN 8300000.0f                  /* (app.c's full scale) */
static void setup(int fam, int idx, int cores)   /* every track this sound, no effect, no rhythm */
{
    int t;
    dabke_init();
    seed = 22222u; seed2 = 0x1B873593u; seedOrn = 777u;   /* (the dice as at a power-on: each run the same notes) */
    c2Quit = 0;
    dabke_cores(cores == 2);
    for (t = 0; t < DAB_NTRK; t++) dabke_track_sound(t, fam, idx);
    dabke_par(P_REVERB, 0.0f); dabke_par(P_ECHO, 0.0f); dabke_par(P_CHORUS, 0.0f); dabke_par(P_HISS, 0.0f);
    dabke_par(P_WOW, 0.0f); dabke_par(P_AGE, 0.0f); dabke_par(P_PA, 0.0f); dabke_par(P_DRIVE, 0.0f);
    dabke_render(out, 256, GAIN);
}
static void notes8(void)                 /* eight notes, two on each of four tracks */
{
    int t;
    for (t = 0; t < 4; t++) { start(R_KEY, t, 48 + 5 * t, 100); start(R_KEY, t, 55 + 5 * t, 100); }
}
static void drums_start(void)            /* (0.40) a start on two cores, each track its sound as at a first start (the
                                          * rhythm's drum sounds on theirs), no effect, the dice as at a power-on */
{
    int t;
    dabke_init();
    seed = 22222u; seed2 = 0x1B873593u; seedOrn = 777u;
    c2Quit = 0;
    dabke_cores(1);
    dabke_par(P_REVERB, 0.0f); dabke_par(P_ECHO, 0.0f); dabke_par(P_CHORUS, 0.0f); dabke_par(P_HISS, 0.0f);
    dabke_par(P_WOW, 0.0f); dabke_par(P_AGE, 0.0f); dabke_par(P_PA, 0.0f); dabke_par(P_DRIVE, 0.0f);
    for (t = 0; t < DAB_NTRK; t++) dabke_track_sound(t, t, t == PART_LEAD || t == PART_LEFT ? MD_ORGAN : 0);
    dabke_render(out, 256, GAIN);
}
static int sounding(void) { int i, n = 0; for (i = 0; i < NV; i++) n += vo[i].used && vo[i].gate; return n; }
static double peak_of(void) { double p = 0.0; int j; for (j = 0; j < 512; j++) if (fabs((double)out[j]) > p) p = fabs((double)out[j]); return p; }
static int heard(int blocks)             /* the next renders: heard, every one */
{
    int i;
    for (i = 0; i < blocks; i++) {
        dabke_render(out, 256, GAIN);
        if (peak_of() < 1000.0) return 0;
    }
    return 1;
}
int main(void)
{
    int32_t (*one)[512] = mmap(NULL, 40 * 512 * sizeof(int32_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    double worst = 0.0, peak = 0.0;
    int i, k, before;
    uint32_t jb, hr, tr;
    pid_t pid;

    /* 1. the same sound: eight ORGAN notes (the left hand's: no noise in it) on one core, then on two, from the same
     * state (a copy of this process makes the one-core run: some of the engine's state outlives dabke_init) */
    if (one == MAP_FAILED) { printf("cores_check: no shared memory\n"); return 1; }
    setup(SF_LEFT, MD_ORGAN, 1);
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        dabke_cores(0);
        notes8();
        for (i = 0; i < 40; i++) { dabke_render(out, 256, GAIN); memcpy(one[i], out, sizeof out); }
        _exit(0);
    }
    waitpid(pid, &k, 0);
    dabke_cores(1);
    notes8();
    for (i = 0; i < 40; i++) {
        int j;
        dabke_render(out, 256, GAIN);
        for (j = 0; j < 512; j++) {
            double d = fabs((double)out[j] - one[i][j]);
            if (d > worst) worst = d;
            if (fabs((double)one[i][j]) > peak) peak = fabs((double)one[i][j]);
        }
    }
    dabke_cpu2_said(&jb, &hr, &tr);
    check(jb > 0 && jobs_run > 0, "two cores: the second core made notes, every block", jb, 1);
    check(peak > 1e5, "the eight notes heard", peak, 1e5);
    check(worst <= 4.0, "two cores sound as one (4 steps of 24 bits apart at most)", worst, 4.0);
    check(!c2Quit && st.cores == 2, "the second core kept", c2Quit, 0);
    {   /* how the notes split: the second core's about half */
        int n1 = 0;
        uint32_t w0 = 0, w1 = 0;
        for (i = 0; i < NV; i++) if (vo[i].used) { if (twoCores && w1 + U_JOB < w0) { w1 += 26; n1++; } else w0 += 26; }
        check(n1 >= 3 && n1 <= 4, "the second core takes three or four of the eight", n1, 4);
    }

    /* 2. the load: what a render costs (units), one core and two, and the notes the guard lets sound at once on an FM-1
     * 2.2 times as slow as first assumed */
    {
        int c1, c2, cap1, cap2;
        setup(SF_LEFT, MD_ORGAN, 1);
        notes8();
        dabke_render(out, 256, GAIN);
        c1 = render_units();
        dabke_cores(1);
        dabke_render(out, 256, GAIN);
        c2 = render_units();
        printf("      load: eight notes, %d units a render on one core, %d on two (%d%%)\n", c1, c2, 100 * c2 / c1);
        check(c2 < c1 * 3 / 4, "two cores: the render's cost a quarter less or more", c2, c1 * 3 / 4);
        dabke_host_cpu(220);
        dabke_cores(0);
        dabke_render(out, 256, GAIN);
        cap1 = guard_cap;
        dabke_cores(1);
        dabke_render(out, 256, GAIN);
        cap2 = guard_cap;
        printf("      notes at once on an FM-1 2.2 times as slow: %d on one core, %d on two\n", cap1, cap2);
        check(cap2 >= cap1 + 3, "two cores: more notes at once", cap2, cap1 + 3);
        dabke_host_cpu(100);
    }

    /* 3. a guard word read wrong: what it made that is numbers kept, its notes checked (sound: kept), one core */
    setup(SF_LEFT, MD_ORGAN, 2);
    notes8();
    dabke_render(out, 256, GAIN);
    dabke_cpu2_said(&jb, &hr, &tr);
    before = (int)tr;
    c2Guard[5] = 0x00200000u;            /* (as the faulty units read a 0) */
    dabke_render(out, 256, GAIN);
    c2Guard[5] = 0u;
    dabke_cpu2_said(&jb, &hr, &tr);
    check((int)tr > before, "a guard word read wrong: counted", tr, before + 1);
    check(c2Quit && st.cores == 1, "the second core given up", c2Quit, 1);
    check(sounding() == 8, "no note cut (their states are numbers)", sounding(), 8);
    before = jobs_run;
    check(heard(10), "heard after, block by block", 0, 1);
    check(jobs_run == before, "no job handed over after", jobs_run, before);

    /* 4. a note of the second core's not a number: its line silent this block, that note ends, the others play on */
    setup(SF_LEFT, MD_ORGAN, 2);
    notes8();
    dabke_render(out, 256, GAIN);
    for (i = 1; i < NV; i += 2) if (vo[i].used) { vo[i].vel = NAN; break; }   /* (the second core takes the odd ones here) */
    k = i;
    dabke_render(out, 256, GAIN);
    check(c2Quit, "a line not a number: the second core given up", c2Quit, 1);
    check(!vo[k].used, "that note ended", vo[k].used, 0);
    check(sounding() == 7, "the seven others play on", sounding(), 7);
    check(heard(6), "heard after", 0, 1);
    {
        int ok = 1, t;
        for (t = 0; t < DAB_NTRK; t++) for (i = 0; i < BS; i++) if (!isfinite(bus[t][i]) || !isfinite(bus2[t][i])) ok = 0;
        check(ok, "every line numbers", ok, 1);
    }

    /* 5. the platform dropped a job (gave the core up during it): its notes made on the first core, one core from then */
    setup(SF_LEFT, MD_ORGAN, 2);
    notes8();
    dabke_render(out, 256, GAIN);
    dabke_cpu2_said(&jb, &hr, &tr);
    before = (int)tr;
    drop_next = 1;
    dabke_render(out, 256, GAIN);
    dabke_cpu2_said(&jb, &hr, &tr);
    check((int)tr > before && c2Quit, "a dropped job: counted, one core", tr, before + 1);
    check(sounding() == 8, "every note made, none cut", sounding(), 8);
    check(heard(4), "heard after", 0, 1);

    /* 6. the platform gave the core up while idle (no job taken): the share made here, one core from then */
    setup(SF_LEFT, MD_ORGAN, 2);
    notes8();
    dabke_render(out, 256, GAIN);
    dabke_cpu2_said(&jb, &hr, &tr);
    before = (int)hr;
    core_off = 1;
    dabke_render(out, 256, GAIN);
    core_off = 0;
    dabke_cpu2_said(&jb, &hr, &tr);
    check((int)hr > before && c2Quit, "no job taken: made here, the engine sees it gave up", hr, before + 1);
    check(sounding() == 8, "every note made", sounding(), 8);
    before = jobs_run;
    check(heard(4) && jobs_run == before, "heard after, on one core", jobs_run, before);

    /* 7. the job's argument read wrong (a bit of its notes): nothing touched, its notes made on the first core */
    setup(SF_LEFT, MD_ORGAN, 2);
    notes8();
    dabke_render(out, 256, GAIN);
    {
        uint32_t ph[NV], m1 = 0u, arg;
        for (i = 0; i < NV; i++) { ph[i] = vo[i].ph1; if (vo[i].used && (i & 1)) m1 |= 1u << i; }
        c2Msh = m1; c2Mshn = ~m1;
        arg = m1 | (uint32_t)BS << 16;
        arg |= arg_sum(arg) << 28;
        voices_job(arg ^ (1u << 2));     /* (bit 2 flipped: a note it was not given) */
        check(c2Bad == 2, "the argument read wrong: caught", c2Bad, 2);
        for (i = 0; i < NV; i++) if (vo[i].ph1 != ph[i]) break;
        check(i == NV, "no note touched by it", i, NV);
        voices_job(arg ^ (1u << 20));    /* (the block's length read wrong) */
        check(c2Bad == 2, "its length read wrong: caught", c2Bad, 2);
        c2Mshn = m1;                     /* (the notes' inverted copy read wrong) */
        voices_job(arg);
        check(c2Bad == 2, "the notes' copy read wrong: caught", c2Bad, 2);
        c2Msh = m1; c2Mshn = ~m1;
        voices_job(arg);
        check(c2Bad == 0, "read right: made", c2Bad, 0);
    }

    /* 8. a note's own fields read wrong on the second core: bounded, nothing written out of place */
    setup(SF_LEFT, MD_OUD, 2);           /* (a plucked string: its loop's place, an index) */
    notes8();
    dabke_render(out, 256, GAIN);
    for (i = 1; i < NV; i += 2) if (vo[i].used) break;
    vo[i].kw = 0xFFFFFFF0u;
    {
        uint32_t m1 = 1u << i, arg = m1 | (uint32_t)BS << 16;
        arg |= arg_sum(arg) << 28;
        c2Msh = m1; c2Mshn = ~m1;
        voices_job(arg);
        check(vo[i].kw < KSN, "a string's place read wrong: kept in its loop", vo[i].kw, KSN);
        vo[i].tr = 200;
        voices_job(arg);
        check(c2Bad == 1, "a note's track read wrong: not made, a doubt", c2Bad, 1);
        vo[i].tr = 0;
    }

    /* 10. (0.40) THE DRUMS ON THE SECOND CORE, A BLOCK LATE (dabke.c djob_t): the rhythm alone, no effect, on one core
     * (a copy of this process) and on two: on two every sample is the one core's 32 frames (a block, 0.73 ms) later, to
     * the bit, the same noise in them; the second core made them, block after block */
    {
        int32_t (*d1)[512] = mmap(NULL, 300 * 512 * sizeof(int32_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
        static int32_t d2[300][512];
        long g, bad = 0, first = -1;
        double dpk = 0.0;
        uint32_t dj0;
        drums_start();
        for (i = 0; i < 40; i++) dabke_render(out, 256, GAIN);
        fflush(stdout);
        pid = fork();
        if (pid == 0) {
            dabke_cores(0);
            dabke_run(1);
            for (i = 0; i < 300; i++) { dabke_render(out, 256, GAIN); memcpy(d1[i], out, sizeof out); }
            _exit(0);
        }
        waitpid(pid, &k, 0);
        dj0 = c2DrumJobs;
        dabke_run(1);
        for (i = 0; i < 300; i++) { dabke_render(out, 256, GAIN); memcpy(d2[i], out, sizeof out); }
        for (g = 0; g < 300L * 256L; g++) {
            int c;
            for (c = 0; c < 2; c++) {
                int32_t b2 = d2[g / 256][2 * (g % 256) + c], b1 = g >= BS ? d1[(g - BS) / 256][2 * ((g - BS) % 256) + c] : 0;
                if (fabs((double)b1) > dpk) dpk = fabs((double)b1);
                if (g >= BS && b2 != b1) { bad++; if (first < 0) first = g; }
            }
        }
        check(dpk > 1e5, "the rhythm alone, no effect: heard", dpk, 1e5);
        check(c2DrumJobs - dj0 >= 290u, "two cores: the second made the drums, every block", (double)(c2DrumJobs - dj0), 290);
        check(bad == 0, "two cores: the one core's sound a block later (32 frames), every sample to the bit", (double)bad, 0);
        munmap(d1, 300 * 512 * sizeof(int32_t));
    }

    /* 11. (0.40) the drums' job doubted as the notes' are: a guard word read wrong (made, one core from then, the drums
     * on: late on the first till they are silent), a line not a number (that block's drums silent, their state checked),
     * the record read wrong (nothing made, made on the first core), a drum's track read wrong (bounded, a doubt) */
    {
        double pk;
        int nan = 0;
        drums_start();
        for (i = 0; i < 4; i++) dabke_render(out, 256, GAIN);
        dabke_run(1);
        for (i = 0; i < 20; i++) dabke_render(out, 256, GAIN);
        check(dLate && !c2Quit, "the rhythm on two cores: its drums a block late", dLate, 1);
        before = (int)c2Trips;
        c2Inject = 1;                    /* (a guard word read wrong) */
        dabke_render(out, 256, GAIN);
        check((int)c2Trips > before && c2Quit, "the drums' job, a guard word read wrong: counted, one core", c2Trips, before + 1);
        for (i = 0, pk = 0.0; i < 40; i++) { dabke_render(out, 256, GAIN); if (peak_of() > pk) pk = peak_of(); }
        check(pk > 1e5 && dLate, "the drums heard after, made on the first (a block late still, as they ring)", pk, 1e5);
        dabke_run(0);
        for (i = 0; i < 400 && dLate; i++) dabke_render(out, 256, GAIN);
        check(!dLate, "the rhythm stopped, its drums silent: made at once again on the first core, as up to 0.39", dLate, 0);
        dabke_cores(1);
        c2Quit = 0;
        dabke_run(1);
        for (i = 0; i < 20; i++) dabke_render(out, 256, GAIN);
        c2Inject = 3;                    /* (a number that is no number in what it made: the drums' lines too) */
        dabke_render(out, 256, GAIN);
        for (k = 0; k < 512; k++) if (out[k] != out[k] || fabs((double)out[k]) > 2.2e9) nan = 1;
        check(c2Quit && !nan, "the drums' lines not numbers: silent that block, one core", c2Quit, 1);
        check(d_sane(), "the drums' state numbers after", d_sane(), 1);
        dabke_cores(1);
        c2Quit = 0;
        for (i = 0; i < 4; i++) dabke_render(out, 256, GAIN);
        {
            uint32_t arg = (uint32_t)BS << 16 | 1u << 22;
            arg |= arg_sum(arg) << 28;
            c2Msh = 0u; c2Mshn = ~0u;
            for (k = 0; k < DAB_NTRK; k++) for (i = 0; i < BS; i++) dl[k][i] = 0.5f;
            c2Dsh = 3u; c2Dshn = ~3u;    /* (a record that is none) */
            voices_job(arg);
            check(c2Bad == 2 && dl[0][0] == 0.5f, "the drums' record read wrong: caught, nothing made", c2Bad, 2);
            c2Dsh = 1u; c2Dshn = 1u;     /* (its inverted copy read wrong) */
            voices_job(arg);
            check(c2Bad == 2, "its inverted copy read wrong: caught", c2Bad, 2);
            c2Dsh = 0u; c2Dshn = ~0u;    /* (the drums' bit, no record) */
            voices_job(arg);
            check(c2Bad == 2, "the drums' bit with no record: caught", c2Bad, 2);
            c2Dsh = (djRun & 1u) + 1u; c2Dshn = ~c2Dsh;
            DJ[djRun & 1u].m = BS;
            DJ[djRun & 1u].tr[D_DUM] = 200;   /* (a drum's track read wrong) */
            voices_job(arg);
            check(c2Bad == 1, "a drum's track read wrong: bounded, a doubt", c2Bad, 1);
            DJ[djRun & 1u].tr[D_DUM] = 0;
            voices_job(arg);
            check(c2Bad == 0, "read right: made", c2Bad, 0);
            c2Dsh = 0u; c2Dshn = ~0u;
        }
    }

    /* 9. one core (the second never started, as up to 0.24): every note on the first, no job */
    setup(SF_LEFT, MD_ORGAN, 1);
    notes8();
    before = jobs_run;
    check(heard(4) && jobs_run == before && st.cores == 1, "one core: no job, all here", jobs_run, before);

    printf(fails ? "cores_check: %d FAILED (%d checks)\n" : "cores_check: all ok (%d checks)\n", fails ? fails : checks, checks);
    return fails ? 1 : 0;
}
