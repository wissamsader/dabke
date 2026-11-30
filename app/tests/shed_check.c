/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.25) DABKE's shed order (dabke.c shed_rank, shed_one, free_slot, guard; one-feel-plan-1201.md B6, COMBO 0.28 to
 * 0.29.1's): when the processor has no room, which note goes first: a released note's tail; then the notes of the track
 * being played (its oldest); then the other tracks'; a part that plays on by itself last (a note REC holds, a latched
 * arpeggio's, the backing's chords, the bass line's, the drone line's); within each, the heaviest sound's note first,
 * then the oldest. A note that is not a part's never takes the room of one (with none left but theirs it does not
 * start); the guard lets the parts' notes past the others' line up to their own. The note let go fades out in some 5 ms,
 * never cut (up to 0.24: the oldest went, a released one first, cut at once). dabke.c is included whole (one core: the
 * order is the same on two). run_tests.sh builds and runs it (BASE: fm1-base):
 *   cc -O1 -std=c99 -w -DPLAT_HOST -I app -I BASE/include app/tests/shed_check.c -o OUT/shed_check -lm */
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
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg) { (void)fn; (void)arg; return 0; }
int plat_cpu2_wait(void) { return 0; }
int plat_cpu2_on(void) { return 0; }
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
#define GAIN 8300000.0f
/* tracks 1, 2 and 5 to 8: a lead sound (MIJWIZ, 26 units a note); track 3: the left hand's ORGAN (28); track 4: a
 * bass (11) */
static void setup(void)
{
    int t;
    dabke_init();
    for (t = 0; t < DAB_NTRK; t++)
        dabke_track_sound(t, t == 2 ? SF_LEFT : t == 3 ? SF_BASS : SF_LEAD, t == 2 ? MD_ORGAN : t == 3 ? 0 : MD_MIJWIZ);
    dabke_par(P_REVERB, 0.0f); dabke_par(P_ECHO, 0.0f); dabke_par(P_CHORUS, 0.0f); dabke_par(P_HISS, 0.0f);
    dabke_par(P_WOW, 0.0f); dabke_par(P_AGE, 0.0f); dabke_par(P_PA, 0.0f); dabke_par(P_DRIVE, 0.0f);
    for (t = 0; t < DAB_NTRK; t++) dabke_chorus(t, 0.0f);
    dabke_render(out, 256, GAIN);
}
static void clear(int cap)               /* no note sounding, nothing held, cap notes at once */
{
    int i;
    for (i = 0; i < NV; i++) vo[i].used = 0;
    memset(heldK, 0, sizeof heldK);
    for (i = 0; i < DAB_NTRK; i++) AR[i].on = AR[i].latch = 0, AR[i].n = 0, AR[i].nDown = 0;
    voice_cap = cap;
    guard_cap = guard_parts = NV;
}
static int key(int t, int n) { return start(R_KEY, t, n, 100); }   /* (a key's note on track t) */
static int held(int t, int n) { BSET(heldK[t], n); return start(R_KEY, t, n, 100); }   /* (one REC holds) */
static int on(int s) { return s >= 0 && vo[s].used && vo[s].gate && !vo[s].die; }   /* sounding, not let go */
static int going(int s) { return s >= 0 && vo[s].used && vo[s].die; }               /* let go: fading out */
int main(void)
{
    int a, b, c, d, e, f, g, i;
    setup();

    /* 1. a released note's tail goes first (as up to 0.24 too) */
    clear(4);
    a = key(0, 60); b = key(0, 62); c = key(0, 64); d = key(0, 65);
    release(R_KEY, 0, 62);
    e = key(0, 67);
    check(going(b) && on(a) && on(c) && on(d) && on(e), "full: a released note's tail goes first, the oldest stays", going(b), 1);

    /* 2. then the track being played: its own oldest, before an older note of another track */
    clear(4);
    a = key(1, 60); b = key(1, 62); c = key(0, 64); d = key(0, 65);
    e = key(0, 67);
    check(going(c) && on(a) && on(b) && on(d) && on(e), "then the track played: its own oldest goes, the other track's stay",
          going(c), 1);

    /* 3. then the other tracks', the heaviest sound's note first: a part playing on by itself last */
    clear(4);
    a = held(1, 60);                     /* (REC holds it, the oldest) */
    b = key(4, 62);                      /* (a lead, 26) */
    c = key(2, 64);                      /* (the left hand's ORGAN, 28: the heaviest) */
    d = key(3, 40);                      /* (a bass, 11) */
    e = key(0, 67);
    check(on(a), "others before parts: the held note (the oldest) plays on", on(a), 1);
    check(going(c) && on(b) && on(d), "the heaviest sound's note goes first (the ORGAN's, before the lead's and the bass's)",
          going(c), 1);
    f = key(5, 69);                      /* (b and e: a lead each, the same weight: the older goes) */
    check(going(b) && on(e) && on(d) && on(a), "the same weight: the oldest", going(b), 1);
    clear(4);
    AR[6].on = 1; AR[6].latch = 1; AR[6].n = 2;   /* (track 7's arpeggio latched, no key of it down) */
    a = key(6, 60);                      /* (its note: a part, the oldest) */
    b = start(R_BACK, 2, 50, 90);        /* (the backing's chord: a part) */
    c = start(R_BASS, 3, 38, 100);       /* (the bass line: a part) */
    d = key(4, 64);
    e = key(0, 67);
    check(going(d) && on(a) && on(b) && on(c) && on(e), "a latched arpeggio's, the backing's and the bass line's notes: parts",
          going(d), 1);

    /* 4. a note that is not a part's never takes a part's room; a part's note does (the oldest part goes) */
    clear(4);
    a = held(1, 60); b = held(1, 62); c = held(1, 64); d = held(1, 65);
    e = key(0, 67);
    check(e < 0 && on(a) && on(b) && on(c) && on(d), "only parts sounding: a key's note gives way, the four play on", e, -1);
    f = held(0, 69);
    check(f >= 0 && on(f) && going(a) && on(b), "a part's note: the oldest part goes for it", going(a), 1);
    g = start(R_BASS, 3, 40, 100);
    check(g >= 0 && on(g) && going(b), "the bass line's note too", going(b), 1);

    /* 5. the guard at a render (the processor slower than its room): the others' notes go first; the parts' past the
     * others' line, up to their own */
    {
        float budget = 256.0f * (24000000.0f / SR) * 0.75f;
        int s, cap = 0, parts = 0;
        clear(NV);
        for (s = 100; s < 3000; s++) {
            float per = CPU_R0 * (float)s * 0.01f;
            cap = fit_notes(budget / per - (float)base_units());
            parts = fit_notes(budget * PARTS_OVER / per - (float)base_units());
            if (cap == 2 && parts == 3) break;
        }
        check(cap == 2 && parts == 3, "(a speed where two notes fit, three of the parts')", cap, 2);
        cpuScale = s;
        a = held(1, 60); b = held(1, 62);    /* (the oldest two: held) */
        c = key(0, 64); d = key(4, 65); e = key(5, 67);
        guard(256);
        check(on(a) && on(b) && going(c) && going(d) && going(e), "the guard: the three keys' notes go, the two held (oldest) stay",
              on(a) + on(b), 2);
        clear(NV);
        a = held(1, 60); b = held(1, 62); c = held(1, 64); d = held(1, 65); e = key(0, 67);
        guard(256);
        for (i = 0, f = 0; i < NV; i++) f += vo[i].used && !vo[i].die && vo[i].gate;
        check(going(e) && f == 3 && going(a), "four held and a key's: the key's goes, then the oldest held: three play on",
              f, 3);
        cpuScale = 100;
    }

    /* 6. the note let go fades out in some 5 ms: never cut at once. A copy of this process renders on without letting
     * it go: what it would have sounded */
    clear(NV);
    a = key(0, 60);                      /* (a lead: no ensemble after it, as the left hand's has, to hold it on) */
    for (i = 0; i < 20; i++) dabke_render(out, 256, GAIN);
    {
        int32_t *ref = mmap(NULL, sizeof out, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
        double xr = 0.0, rr = 0.0, top = 0.0, tail = 0.0;
        int j;
        pid_t pid;
        fflush(stdout);
        pid = fork();
        if (pid == 0) { dabke_render(out, 256, GAIN); memcpy(ref, out, sizeof out); _exit(0); }
        waitpid(pid, &j, 0);
        check(shed_one(-1, 4) && going(a), "let go by the guard: fading", going(a), 1);
        dabke_render(out, 256, GAIN);
        for (j = 0; j < 32; j++) { xr += (double)out[2 * j] * ref[2 * j]; rr += (double)ref[2 * j] * ref[2 * j]; }
        for (j = 0; j < 512; j++) if (fabs((double)ref[j]) > top) top = fabs((double)ref[j]);
        for (j = 384; j < 512; j++) if (fabs((double)out[j]) > tail) tail = fabs((double)out[j]);
        check(rr > 0.0 && xr / rr > 0.5 && xr / rr < 0.9, "its first 0.7 ms: the note as it was, going down (no cut)",
              rr > 0.0 ? xr / rr : 0.0, 0.7);
        check(top > 1e5 && tail < 0.01 * top, "faded out within some 5 ms", tail / (top + 1.0), 0.01);
        dabke_render(out, 128, GAIN);
        check(!vo[a].used, "then it ends", vo[a].used, 0);
    }
    printf(fails ? "shed_check: %d FAILED (%d checks)\n" : "shed_check: all ok (%d checks)\n", fails ? fails : checks, checks);
    return fails ? 1 : 0;
}
