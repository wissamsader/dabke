/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.43) POLY GLIDE in the engine (dabke.c glide43, block43): a new note slides from where the track's notes sound now,
 * never from a slide their voice no longer has. A sliding voice keeps its mark (pvSl43) until block43, before the next
 * block, sees that the note on it is not the one that slid; the messages of a render all come before that block. Checked
 * here on the engine alone (dabke.c included whole, one core), each voice changed by the engine's own code, the next
 * notes in one render's messages (the code review's, 12-09):
 *   1. a sliding note's voice freed (its release over in a render's last block) and taken again by a key's note 0.42's
 *      way (PLAY MONO); PLAY POLY and a key: the new note slides from that note where it sounds
 *   2. a loop's sliding note moved to another key on its voice (PLAY LEGATO, the loop's next note in a render's last
 *      block: loop_one, the voice's age kept); PLAY POLY and a key: the new note slides from where that note sounds
 * Track 5, LEFT HAND VIOLIN, GLIDE 2 S, RELEASE 20 MS. Up to the review the mark was taken as it was: 1 slid from F3
 * (MONO's G4 had ended it), 2 from the old slide's place against C5. The voice's age alone (the review's words) passes 1,
 * not 2: a LEGATO move keeps the age, so the key is asked too, as block43 asks. run_tests.sh builds and runs it (BASE:
 * fm1-base):
 *   cc -O1 -std=c99 -w -DPLAT_HOST -I app -I BASE/include app/tests/poly_glide_check.c -o OUT/poly_glide_check -lm */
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
static void check(int ok, const char *what, double got, double want)
{
    checks++;
    printf("%-100s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) { fails++; printf("      got %.6g, want %.6g\n", got, want); }
}
#define GAIN 8300000.0f
#define T 4                              /* track 5 */
static void run_ms(int ms)               /* ms on, a block (32 frames) a render: each render's block its last */
{
    int n;
    for (n = 0; n < 44100 * ms / 1000; n += BS) dabke_render(out, BS, GAIN);
}
static void fresh(void)                  /* a start; track 5 LEFT HAND VIOLIN, PLAY POLY, GLIDE 2 S, RELEASE 20 MS, POLY
                                          * GLIDE ON; 2 s on (nothing left of a note before, its 1.5 s past) */
{
    dabke_init();
    dabke_cores(0);
    dabke_par(P_REVERB, 0.0f); dabke_par(P_ECHO, 0.0f);
    dabke_track_sound(T, SF_LEFT, MD_VIOLIN);
    dabke_tpar(T, P_PLAY, 2.0f);
    dabke_tpar(T, P_GLIDE, 2.0f);
    dabke_tpar(T, P_RELEASE, 0.02f);
    dabke_poly_glide(T, 1);
    run_ms(2000);
}
static int voice_of(int m, int note)     /* track 5's voice of that role and key, sounding or let go; -1 none */
{
    int i;
    for (i = 0; i < NV; i++) if (vo[i].used && !vo[i].die && vo[i].tr == T && vo[i].m == m && vo[i].n == note) return i;
    return -1;
}
int main(void)
{
    int a, b, c, i;
    float want;

    /* 1. its voice freed, taken again 0.42's way */
    fresh();
    check(tfam[T] == SF_LEFT && TT[T].model == MD_VIOLIN && !MD_PLUCKED(TT[T].model) && (int)tpar[T][S_PLAY] == 2 &&
          fabsf(tpar[T][S_GLIDE] - 2.0f) < 1e-3f && (pvOn43 >> T & 1u),
          "track 5: LEFT HAND VIOLIN, PLAY POLY, GLIDE 2 S, POLY GLIDE ON", tpar[T][S_GLIDE], 2.0);
    dabke_key(T, 53, 100);               /* F3, held */
    run_ms(100);
    dabke_key(T, 72, 100);               /* C5: up from F3, 19 semitones, some 6.7 s */
    run_ms(100);
    a = voice_of(R_KEY, 72);
    check(a >= 0 && (pvSl43 >> a & 1u) && pvOff43[a] < -18.0f, "1. C5 with F3 held: it slides up from F3",
          a >= 0 ? pvOff43[a] : 0.0, -19.0);
    if (a < 0) return 1;
    dabke_key(T, 72, 0);                 /* let go: its release over long before its slide */
    for (i = 0; i < 3 * 44100 && vo[a].used; i += BS) dabke_render(out, BS, GAIN);
    check(!vo[a].used && (pvSl43 >> a & 1u), "   C5 let go: its voice free (a render's last block), its slide's mark on it",
          vo[a].used, 0.0);
    dabke_tpar(T, P_PLAY, 1.0f);         /* one render's messages: PLAY MONO; G4 (0.42's way, on the lowest voice free:
                                          * C5's); PLAY POLY; A4 */
    dabke_key(T, 67, 100);
    dabke_tpar(T, P_PLAY, 2.0f);
    dabke_key(T, 69, 100);
    dabke_render(out, BS, GAIN);
    b = voice_of(R_KEY, 67);
    c = voice_of(R_KEY, 69);
    check(b == a, "   G4, PLAY MONO: on C5's voice", b, a);
    want = b >= 0 && c >= 0 ? vo[b].base + vo[b].gl - vo[c].base : 0.0f;
    check(b >= 0 && c >= 0 && (pvSl43 >> c & 1u) && fabsf(pvOff43[c] - want) < 1e-3f,
          "   PLAY POLY, A4: it slides from G4 where G4 sounds (not from the slide C5 had on that voice)",
          c >= 0 ? pvOff43[c] : 0.0, want);
    dabke_key(T, 53, 0); dabke_key(T, 67, 0); dabke_key(T, 69, 0);

    /* 2. a loop's note moved on its voice, its age kept */
    fresh();
    trk_note(T, 53, 1);                  /* the loop's F3 (PLAY POLY: a note of its own) */
    run_ms(100);
    trk_note(T, 53, 0);
    run_ms(100);
    trk_note(T, 72, 1);                  /* its C5, 100 ms after F3 ended: up from F3 */
    run_ms(100);
    a = voice_of(R_LOOP, 72);
    check(a >= 0 && (pvSl43 >> a & 1u) && pvOff43[a] < -18.0f && voice_of(R_LOOP, 53) < 0,
          "2. the loop's C5 after its F3: it slides up from F3, F3 gone", a >= 0 ? pvOff43[a] : 0.0, -19.0);
    if (a < 0) return 1;
    dabke_tpar(T, P_PLAY, 0.0f);         /* PLAY LEGATO */
    dabke_render(out, BS, GAIN);
    trk_note(T, 67, 1);                  /* the loop's next note, G4, C5 still on (as in a render's last block): LEGATO,
                                          * C5's voice moves to it */
    check(vo[a].used && vo[a].m == R_LOOP && vo[a].n == 67 && vo[a].vage == pvAge43[a] && (pvSl43 >> a & 1u),
          "   PLAY LEGATO, its G4: C5's voice moved to G4, its age kept, its slide's mark on it", vo[a].n, 67);
    want = vo[a].base + vo[a].gl;        /* (where it sounds: where C5's slide was) */
    dabke_tpar(T, P_PLAY, 2.0f);         /* one render's messages: PLAY POLY; A4 */
    dabke_key(T, 69, 100);
    dabke_render(out, BS, GAIN);
    c = voice_of(R_KEY, 69);
    want = c >= 0 ? want - vo[c].base : 0.0f;
    check(c >= 0 && (pvSl43 >> c & 1u) && fabsf(pvOff43[c] - want) < 1e-3f,
          "   PLAY POLY, A4: it slides from where the loop's G4 sounds (not from its old slide against C5)",
          c >= 0 ? pvOff43[c] : 0.0, want);
    printf(fails ? "poly_glide_check: %d FAILED (%d checks)\n" : "poly_glide_check: all ok (%d checks)\n",
           fails ? fails : checks, checks);
    return fails ? 1 : 0;
}
