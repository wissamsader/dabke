/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.44) ARP ORDER MAQAM in the engine (dabke.c arp_sound44): the maqam the MAQAM page has chosen, on its root, up from
 * the lowest key held over OVER's octaves and back down (UP DOWN's shape: the top and the bottom once each), each note
 * its own key with that key's quarter tone. Checked here on the engine alone (dabke.c included whole, one core), track
 * 1, its sound as DABKE starts, the arpeggio at 16THS, PATTERN ALL, REPEAT ONCE, the maqam put on as the panel puts it
 * (app.c maqam_apply, maqam_send: QUARTER 50 cents, DABKE's own). Each note the arpeggio plays is printed with its
 * cents (the voice's pitch less its key), two cycles each:
 *   1. Bayati on D, Hijaz on D, Rast on C, Saba on D; one key held (the tonic), OVER 1 OCT and 2 UP
 *   2. a key held that is none of the maqam's (Bayati on D, F#4; Hijaz on D, E4): from the maqam's nearest key under it
 *   3. two keys held (Bayati on D, A3 and D4): from the lower
 *   4. Plain (its root D): the major scale on its root, no quarter tones
 *   5. Bayati on D, then Hijaz on D while it plays: the notes after are Hijaz's
 *   6. every OVER, 1 OCT to 2 BOTH WAYS, Rast on C: its span
 * Every note is checked against the order worked out here on its own (the maqam's keys listed, then up and down that
 * list), and each note's pitch against the same key played by hand (the arpeggio off), to the bit. run_tests.sh builds
 * and runs it (BASE: fm1-base):
 *   cc -O1 -std=c99 -w -DPLAT_HOST -I app -I BASE/include app/tests/maqam_arp_check.c -o OUT/maqam_arp_check -lm */
#define PLAT_HOST 1
#define _DEFAULT_SOURCE 1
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
static void check(int ok, const char *what)
{
    checks++;
    printf("%-100s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) fails++;
}
#define GAIN 8300000.0f
#define T 0                              /* track 1 */
#define QDEPTH 50                        /* QUARTER: DABKE's own (app.c, a fresh start) */
static const char *const NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static const char *const OVER[ARPO_N] = {"1 OCT", "2 UP", "3 UP", "4 UP", "2 DOWN", "3 DOWN", "2 BOTH WAYS"};
static void run_ms(int ms)
{
    int n;
    for (n = 0; n < 44100 * ms / 1000; n += BS) dabke_render(out, BS, GAIN);
}
static int mq(const char *name)
{
    int m;
    for (m = 0; m < dabke_maqam_count(); m++) if (!strcmp(dabke_maqam_name(m), name)) return m;
    printf("no maqam %s\n", name);
    exit(2);
}
static uint32_t maqam_on(int m, int root)   /* as app.c maqam_apply and maqam_send: every key's tuning, root, keys */
{
    int pc;
    for (pc = 0; pc < 12; pc++) dabke_ntune(pc, dabke_maqam_detune(m, root, pc, QDEPTH));
    dabke_par(P_ROOT, (float)root);
    dabke_par(P_SCALE, (float)dabke_maqam_scale(m, root));
    return dabke_maqam_scale(m, root);
}
static int voice_of(int note)            /* track 1's newest voice of that key (its own, no DOUBLE layer); -1 none */
{
    int i, best = -1;
    for (i = 0; i < NV; i++)
        if (vo[i].used && !vo[i].die && vo[i].m == R_KEY && vo[i].tr == T && vo[i].n == note && vo[i].oct == 0 &&
            (best < 0 || vo[i].vage > vo[best].vage))
            best = i;
    return best;
}
static float hand(int note)              /* that key played by hand, the arpeggio off: its voice's pitch */
{
    int v;
    float b;
    dabke_key(T, note, 100);
    run_ms(20);
    v = voice_of(note);
    b = v >= 0 ? vo[v].base : -1000.0f;
    dabke_key(T, note, 0);
    run_ms(400);
    return b;
}
/* the order worked out on its own: the maqam's keys from the start key (the lowest held, or the maqam's nearest under
 * it) over OVER's octaves to the same key at the top, listed; then up the list and back down, the ends once */
static int expect_list(uint32_t mask, int low, int o, int *list)
{
    static const int LO[ARPO_N] = {0, 0, 0, 0, -1, -2, -1}, HI[ARPO_N] = {0, 1, 2, 3, 0, 0, 1};
    int s = low, n = 0, k;
    while (!(mask >> (s % 12) & 1u)) s--;
    for (k = s + 12 * LO[o]; k <= s + 12 * (HI[o] + 1); k++) if (mask >> (k % 12) & 1u) list[n++] = k;
    return n;
}
static int expect_at(const int *list, int L, uint32_t pos)
{
    uint32_t per = 2u * (uint32_t)L - 2u, q = pos % per;
    return list[q < (uint32_t)L ? q : per - q];
}
typedef struct { int note; float base; } heard_t;
static heard_t H[512];
static int listen(int want)              /* the arpeggio's next notes: each as it starts, its voice's pitch */
{
    uint32_t plays = st.arp_plays;
    int n = 0, guard = 0;
    while (n < want && guard++ < 400000) {
        dabke_render(out, BS, GAIN);
        if (st.arp_plays != plays) {
            int v;
            if (st.arp_plays - plays != 1u) { printf("two notes in a block\n"); exit(2); }
            plays = st.arp_plays;
            v = voice_of(st.arp_last);
            H[n].note = st.arp_last;
            H[n].base = v >= 0 ? vo[v].base : -1000.0f;
            n++;
        }
    }
    return n;
}
static void arp_go(int o, const int *keys, int nk)   /* its set: these keys held, OVER o, ORDER MAQAM */
{
    int i;
    dabke_arp(T, DAB_ARPX_ON, 1.0f);
    dabke_arp(T, DAB_ARPX_MODE, (float)ARP_MAQAM);
    dabke_arp(T, DAB_ARPX_OCT, (float)o);
    dabke_arp(T, DAB_ARPX_RATE, 4.0f);
    dabke_arp(T, DAB_ARPX_PAT, 0.0f);
    dabke_arp(T, DAB_ARPX_REP, 1.0f);
    for (i = 0; i < nk; i++) dabke_key(T, keys[i], 100);
}
static void arp_end(const int *keys, int nk)
{
    int i;
    for (i = 0; i < nk; i++) dabke_key(T, keys[i], 0);
    run_ms(50);
    dabke_arp(T, DAB_ARPX_ON, 0.0f);
    run_ms(600);
}
static void print_notes(const char *title, int from, int n, int L)
{
    int i;
    printf("  %s:", title);
    for (i = from; i < from + n; i++) {
        float c = (H[i].base - (float)H[i].note) * 100.0f;
        if ((i - from) % (2 * L - 2) == 0) printf("\n   ");
        printf(" %s%d", NAME[H[i].note % 12], H[i].note / 12 - 1);
        if (c < -0.5f || c > 0.5f) printf("(%+.0f)", c);
    }
    printf("\n");
}
/* one run: keys held, OVER o, two cycles printed; each note against the order worked out here and its key by hand */
static void one(const char *title, int m, int root, int o, const int *keys, int nk, int show)
{
    int list[64], L, i, n, low = 127, okn = 1, okp = 1, firstok;
    uint32_t mask = maqam_on(m, root);
    char what[200];
    for (i = 0; i < nk; i++) if (keys[i] < low) low = keys[i];
    L = expect_list(mask, low, o, list);
    run_ms(20);
    arp_go(o, keys, nk);
    n = listen(2 * (2 * L - 2));
    arp_end(keys, nk);
    for (i = 0; i < n; i++) if (H[i].note != expect_at(list, L, (uint32_t)i)) okn = 0;
    firstok = n > 0 && H[0].note == list[0];
    for (i = 0; i < n; i++) {             /* each note's pitch: the same key's, played by hand */
        float h = hand(H[i].note);
        if (h != H[i].base) okp = 0;
    }
    if (show) print_notes(title, 0, n, L);
    snprintf(what, sizeof what, "%s, OVER %s: %d notes (2 cycles of %d), up then down, as worked out here", title,
             OVER[o], n, 2 * L - 2);
    check(n == 2 * (2 * L - 2) && okn, what);
    snprintf(what, sizeof what, "%s, OVER %s: it starts on %s%d", title, OVER[o], NAME[list[0] % 12], list[0] / 12 - 1);
    check(firstok, what);
    snprintf(what, sizeof what, "%s, OVER %s: every note's pitch its key's played by hand (quarter tones too)", title,
             OVER[o]);
    check(okp, what);
}
int main(void)
{
    static const int D4[1] = {62}, C4[1] = {60}, FS4[1] = {66}, E4[1] = {64}, A3D4[2] = {57, 62};
    int bayati = mq("Bayati"), hijaz = mq("Hijaz"), rast = mq("Rast"), saba = mq("Saba"), plain = mq("Plain"), o, i;

    dabke_init();
    dabke_cores(0);
    dabke_par(P_REVERB, 0.0f); dabke_par(P_ECHO, 0.0f);
    run_ms(500);
    printf("track 1: %s sound, PLAY %d, DOUBLE %d, TUNE %.2f; QUARTER %d cents; each note as it starts, its cents from its "
           "key in brackets (none: 0)\n", tfam[T] == SF_LEAD ? "a lead" : "another", (int)tpar[T][S_PLAY],
           (int)tpar[T][S_DOUBLE], KT[T].tune, QDEPTH);

    /* 1. the four maqamat, the tonic held, OVER 1 OCT and 2 UP */
    for (o = ARPO_1; o <= ARPO_2UP; o++) {
        one("1. Bayati on D, D4 held", bayati, 2, o, D4, 1, 1);
        one("1. Hijaz on D, D4 held", hijaz, 2, o, D4, 1, 1);
        one("1. Rast on C, C4 held", rast, 0, o, C4, 1, 1);
        one("1. Saba on D, D4 held", saba, 2, o, D4, 1, 1);
    }
    /* 2. a key none of the maqam's */
    one("2. Bayati on D, F#4 held (not Bayati's)", bayati, 2, ARPO_1, FS4, 1, 1);
    one("2. Hijaz on D, E4 held (not Hijaz's)", hijaz, 2, ARPO_1, E4, 1, 1);
    /* 3. two keys */
    one("3. Bayati on D, A3 and D4 held", bayati, 2, ARPO_1, A3D4, 2, 1);
    /* 4. Plain */
    one("4. Plain on D, D4 held", plain, 2, ARPO_1, D4, 1, 1);
    /* 5. the maqam changed while it plays */
    {
        int lb[64], lh[64], Lb, Lh, n1, n2, ok = 1;
        uint32_t mb = maqam_on(bayati, 2), mh = dabke_maqam_scale(hijaz, 2);
        Lb = expect_list(mb, 62, ARPO_1, lb);
        Lh = expect_list(mh, 62, ARPO_1, lh);
        run_ms(20);
        arp_go(ARPO_1, D4, 1);
        n1 = listen(5);                  /* D Eh F G A of Bayati */
        maqam_on(hijaz, 2);
        n2 = listen(14);                 /* (H[0..13] now: the next 14, Hijaz's from the sixth place on) */
        arp_end(D4, 1);
        printf("  5. Bayati on D, D4 held; after 5 notes the MAQAM page to Hijaz on D:\n    (Bayati's first 5 as in 1.)");
        for (i = 0; i < n2; i++) {
            float c = (H[i].base - (float)H[i].note) * 100.0f;
            printf(" %s%d", NAME[H[i].note % 12], H[i].note / 12 - 1);
            if (c < -0.5f || c > 0.5f) printf("(%+.0f)", c);
            if (H[i].note != expect_at(lh, Lh, (uint32_t)(5 + i))) ok = 0;
            if (fabsf(H[i].base - (float)H[i].note) > 1e-4f) ok = 0;   /* (Hijaz: no quarter tones) */
        }
        printf("\n");
        check(n1 == 5 && n2 == 14 && ok && Lb == 8 && Lh == 8,
              "5. Hijaz chosen while it plays: the notes after are Hijaz's, from the same place, none a quarter flat");
    }
    /* 6. every OVER, Rast on C, C4 held: its span (checked, not printed) */
    for (o = 0; o < ARPO_N; o++) one("6. Rast on C, C4 held", rast, 0, o, C4, 1, 0);

    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
