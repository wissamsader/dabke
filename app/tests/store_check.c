/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.25) DABKE's move into the pool, on the FM-1's own storage (fm1-base device/storage.c, with DABKE's app.h: its
 * six sectors 0x99000 .. 0x9EFFF one pool) against a simulated NOR flash laid out as 0.24 left it: the settings (type
 * 0, two copies, or one), the kept sounds and the sequencer's part, each its A/B pair, an older copy beside some. The
 * move is app/store_move.h, as app.c runs it at every start until it is done:
 *   - after it, the settings load from OBJ_LIVE as they were (the newest copy), the sequencer's part with the kept
 *     sounds after it from OBJ_SEQ, OBJ_KEPT gone
 *   - a power cut after any one flash step of it, then the next start: the same, nothing lost
 *   - then the pool's room: the session's two objects, L and four jams of 3840 bytes (0.26), saved again and again, and
 *     a power cut in any save: every object loads as before it or as saved, never neither; never "full"
 *   - (0.26) his FM-1 as 0.25 leaves it (app/tests/store25.c: 0.25's own store, its six-sector pool, its move from 0.24,
 *     then his kind of saves: the settings, the sequencer's part with the MY SOUNDs, L, places 1 and 2), started with
 *     0.26's eight sectors (0x99000 .. 0xA0FFF, one run): everything loads as 0.25 left it, nothing written at the
 *     start; then the four places and the rest saved again and again with a power cut in any save, as above; not one
 *     byte outside DABKE's eight sectors ever written (0xDB000 is RAGA MEOW's)
 * From the repository's root (run_tests.sh builds and runs it; BASE: fm1-base, base/ or where it is):
 *   cc -O2 -std=c99 -I BASE/include -I BASE -I app -o OUT/store_check app/tests/store_check.c app/tests/store25.c
 *   OUT/store_check */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

uint8_t nor[0x100000];
static uint8_t nor_was[0x100000];      /* (0.26: the flash before 0.26 ran, for the bytes outside DABKE's sectors) */
static int fail_after = -1;            /* power-cut injection: every program and erase after N fails */
static uint32_t ops;
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
int nor_cut(void)
{
    ops++;
    if (fail_after == 0)
        return 1;
    if (fail_after > 0)
        fail_after--;
    return 0;
}
void nor_wrap(uint32_t off, uint32_t n)
{
    if ((off & 0xFFu) + n > 256u) {
        printf("page wrap at %#x\n", (unsigned)off);
        exit(1);
    }
}
static int st_erase(uint32_t off)
{
    if (nor_cut())
        return -9;
    memset(nor + off, 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if (nor_cut())
        return -9;
    nor_wrap(off, n);
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
int s25_save(uint32_t obj, const void *src, uint32_t len);   /* (0.25's store: store25.c) */
int s25_load(uint32_t obj, void *dst, uint32_t max);
int s25_size(uint32_t obj);
int s25_boot(void);
int s25_move(uint8_t *buf, uint8_t *buf2);
#include "app.h"
uint8_t jam_buf[PLAT_STORE_MAX];
#include "device/storage.c"              /* (fm1-base's: -I its root) */
int plat_store_load(uint32_t obj, void *dst, uint32_t max) { return st_load(obj, dst, max); }
int plat_store_size(uint32_t obj) { return st_size(obj); }
int plat_store_save(uint32_t obj, const void *src, uint32_t len) { return st_save(obj, src, len); }
#define STORE_SEQ_SIZE 1216              /* (app.c's seq_t, DKS1, as 0.9 to 0.24 kept it) */
#include "../store_move.h"

static int dabke_sector(uint32_t off)  /* (0.26) one of DABKE's eight: 0x99000 .. 0xA0FFF */
{
    return off >= 0x99000u && off < 0xA1000u;
}
static int outside_same(void)          /* not one byte outside DABKE's eight sectors changed since nor_was */
{
    uint32_t i;
    for (i = 0; i < sizeof nor; i++)
        if (!dabke_sector(i) && nor[i] != nor_was[i]) {
            printf("  a byte outside DABKE's eight sectors changed: %05X\n", (unsigned)i);
            return 0;
        }
    return 1;
}
static int bad;
static void check(const char *what, int ok)
{
    printf("%-100s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static const uint32_t MAP[OBJ_NOBJ] = APP_STORE_MAP;
static void old_copy(uint32_t obj, uint32_t copy, uint32_t seq, const uint8_t *p, uint32_t len)   /* as 0.24's A/B
                                                                                               * store wrote it */
{
    st_hdr_t h;
    uint32_t base = MAP[obj] + copy * ST_SECTOR;
    memset(nor + base, 0xFF, ST_SECTOR);
    memcpy(nor + base + ST_PAYLOAD_OFF, p, len);
    memset(&h, 0, sizeof h);
    h.magic = ST_MAGIC, h.type = (uint16_t)obj, h.slot = (uint16_t)copy, h.seq = seq, h.len = len;
    h.crc = st_crc32(p, len);
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    memcpy(nor + base, &h, sizeof h);
}
static void fill(uint8_t *p, uint32_t len, uint32_t salt)
{
    for (uint32_t i = 0; i < len; i++)
        p[i] = (uint8_t)(salt * 131u + i * 7u + (i >> 8));
}
static uint8_t set_new[ST_PAYLOAD_MAX], set_old[ST_PAYLOAD_MAX], seq_new[ST_PAYLOAD_MAX], seq_old[ST_PAYLOAD_MAX];
static uint8_t kept_new[ST_PAYLOAD_MAX], kept_old[ST_PAYLOAD_MAX], seqk[ST_PAYLOAD_MAX];
#define SET_LEN 3772u                    /* (DKB9, 0.20 to 0.24) */
#define KEPT_LEN 720u                    /* (DKK2) */
/* 0.24's flash: variant 0 every object two copies (the newer in A for the settings: the move's hard case), 1 the
 * settings and the kept sounds one copy each (B erased), 2 the newer settings in B, 3 no kept sounds at all */
static void old_layout(int v)
{
    memset(nor, 0xFF, sizeof nor);
    st_pool_scan = APP_STORE_POOL_OLD;
    fill(set_new, SET_LEN, 1); fill(set_old, SET_LEN, 2);
    fill(seq_new, STORE_SEQ_SIZE, 3); fill(seq_old, STORE_SEQ_SIZE, 4);
    fill(kept_new, KEPT_LEN, 5); fill(kept_old, KEPT_LEN, 6);
    if (v == 1) {
        old_copy(OBJ_SETTINGS, 0, 1, set_new, SET_LEN);
        old_copy(OBJ_KEPT, 0, 1, kept_new, KEPT_LEN);
    } else {
        old_copy(OBJ_SETTINGS, v == 2, 9, set_new, SET_LEN);
        old_copy(OBJ_SETTINGS, v != 2, 8, set_old, SET_LEN);
        if (v != 3) {
            old_copy(OBJ_KEPT, 1, 4, kept_new, KEPT_LEN);
            old_copy(OBJ_KEPT, 0, 3, kept_old, KEPT_LEN);
        }
    }
    old_copy(OBJ_SEQ, 0, 7, seq_new, STORE_SEQ_SIZE);
    old_copy(OBJ_SEQ, 1, 6, seq_old, STORE_SEQ_SIZE);
    memcpy(seqk, seq_new, STORE_SEQ_SIZE);
    memcpy(seqk + STORE_SEQ_SIZE, kept_new, KEPT_LEN);
}
static int loads_as(uint32_t obj, const uint8_t *p, int len)
{
    static uint8_t got[ST_PAYLOAD_MAX];
    int n = st_load(obj, got, sizeof got);
    return len <= 0 ? n < 0 : n == len && !memcmp(got, p, (size_t)len);
}
static int moved(int v)                  /* what the move must leave */
{
    return loads_as(OBJ_LIVE, set_new, SET_LEN) && st_size(OBJ_KEPT) < 0 &&
           (v == 3 ? loads_as(OBJ_SEQ, seq_new, STORE_SEQ_SIZE) : loads_as(OBJ_SEQ, seqk, STORE_SEQ_SIZE + KEPT_LEN));
}
static int saves_held(int v)             /* a cut start: every save still where some copy has it (the settings, the kept
                                          * sounds, the part: newest) */
{
    static uint8_t got[ST_PAYLOAD_MAX];
    int n, ok;
    ok = loads_as(OBJ_LIVE, set_new, SET_LEN) || loads_as(OBJ_SETTINGS, set_new, SET_LEN);
    n = st_load(OBJ_SEQ, got, sizeof got);
    ok &= n >= STORE_SEQ_SIZE && !memcmp(got, seq_new, STORE_SEQ_SIZE);
    if (v != 3)
        ok &= (n == STORE_SEQ_SIZE + (int)KEPT_LEN && !memcmp(got + STORE_SEQ_SIZE, kept_new, KEPT_LEN)) ||
              loads_as(OBJ_KEPT, kept_new, KEPT_LEN);
    return ok;
}

int main(void)
{
    static uint8_t a[ST_PAYLOAD_MAX], b[ST_PAYLOAD_MAX];
    int v;
    for (v = 0; v < 4; v++) {
        uint32_t total, c;
        int ok = 1;
        char what[120];
        old_layout(v);
        snprintf(what, sizeof what, "0.24's flash (%d): it loads as 0.24 kept it, before the move", v);
        check(what, loads_as(OBJ_SETTINGS, set_new, SET_LEN) && loads_as(OBJ_SEQ, seq_new, STORE_SEQ_SIZE) &&
                        (v == 3 || loads_as(OBJ_KEPT, kept_new, KEPT_LEN)));
        st_pool_boot();
        fail_after = -1, ops = 0;
        snprintf(what, sizeof what, "0.24's flash (%d): the move done at once", v);
        check(what, store_move(jam_buf, a) == 0 && moved(v));
        total = ops;
        snprintf(what, sizeof what, "0.24's flash (%d): the move again: nothing more written", v);
        ops = 0;
        check(what, store_move(jam_buf, a) == 0 && ops == 0 && moved(v));
        for (c = 0; c < total; c++) {    /* a power cut after every step, then the next start's move */
            old_layout(v);
            st_pool_boot();
            fail_after = (int)c;
            store_move(jam_buf, a);
            fail_after = -1;
            st_pool_scan = APP_STORE_POOL_OLD;   /* (the next start) */
            st_pool_boot();
            ok &= saves_held(v);
            ok &= store_move(jam_buf, a) == 0 && moved(v);
        }
        snprintf(what, sizeof what, "0.24's flash (%d): a power cut after any of the move's %u steps loses nothing", v,
                 (unsigned)total);
        check(what, ok);
    }
    {   /* the pool's room: the session, L and four jams whole, saved again and again, cuts anywhere */
        static const uint32_t OB[7] = {OBJ_LIVE, OBJ_SEQ, OBJ_LAST, OBJ_JAM0, OBJ_JAM1, OBJ_JAM2, OBJ_JAM3};
        static uint8_t cur[7][ST_PAYLOAD_MAX];
        uint32_t len[7] = {3840u, 1972u, 3840u, 3840u, 3840u, 3840u, 3840u}, k, r = 7u;   /* (0.27: the sequencer's
                                          * object 1972 bytes, MOVE after the MY SOUNDs; up to 0.26 1936) */
        int ok = 1, full = 0, i;
        old_layout(0);
        memcpy(nor_was, nor, sizeof nor);
        st_pool_boot();
        store_move(jam_buf, a);
        for (k = 0; k < 7; k++) {
            fill(cur[k], len[k], 100u + k);
            ok &= st_save(OB[k], cur[k], len[k]) == 0;
        }
        check("the session (two objects), L and four jams: all in DABKE's eight sectors", ok);
        check("one sector free for the next save (the pool's room)", st_pool_room() >= 1);
        for (i = 0; i < 3000; i++) {     /* random saves, a cut now and then; each object as before it or as saved */
            uint32_t o, cutat;
            int rc;
            r = r * 1103515245u + 12345u;
            o = (r >> 8) % 7u;
            fill(b, len[o], r);
            cutat = (r >> 20) % 7u;
            fail_after = cutat < 3 ? (int)((r >> 4) % 6u) : -1;
            rc = st_save(OB[o], b, len[o]);
            fail_after = -1;
            st_pool_scan = APP_STORE_POOL_N;
            if (rc == -8)
                full++;
            if (rc == 0)
                memcpy(cur[o], b, len[o]);
            else if (!loads_as(OB[o], cur[o], (int)len[o]) && !loads_as(OB[o], b, (int)len[o]))
                ok = 0;
            else if (loads_as(OB[o], b, (int)len[o]))
                memcpy(cur[o], b, len[o]);   /* (cut after its commit: saved) */
            for (k = 0; k < 7; k++)
                ok &= loads_as(OB[k], cur[k], (int)len[k]);
        }
        check("3000 saves of the seven, a power cut in a third of them: each loads as before or as saved", ok);
        check("never \"no room\" (-8)", full == 0);
        check("not one byte outside DABKE's eight sectors written", outside_same());
        check("the settings' old copies outside it: none left that the move would read", st_size(OBJ_SETTINGS) < 0 ||
                                                                                       st_size(OBJ_LIVE) > 0);
    }
    {   /* (0.26) his FM-1 as 0.25 leaves it, taken over by 0.26: nothing lost, nothing moved, cuts anywhere after */
        static const uint32_t OB[7] = {OBJ_LIVE, OBJ_SEQ, OBJ_LAST, OBJ_JAM0, OBJ_JAM1, OBJ_JAM2, OBJ_JAM3};
        static uint8_t cur[7][ST_PAYLOAD_MAX];
        uint32_t len[7] = {3840u, 2656u, 2100u, 1800u, 2400u, 0u, 0u}, k, r = 11u, total;
        int ok = 1, full = 0, i;
        old_layout(0);                   /* (0.24's flash: his settings, MY SOUNDs, the sequencer's part) */
        memset(nor + 0xA1000u, 0x5A, 0x3F000u);   /* (the sectors past DABKE's eight to 0xDFFFF, 0xDB000 too: other
                                                   * firmwares' data, never to be touched) */
        memset(nor + 0x9F000u, 0xFF, 0x2000u);    /* (0x9F000 and 0xA0000 erased, as in his flash) */
        ok &= s25_boot() == 0 && s25_move(jam_buf, a) == 0;   /* (0.25's first start: the move) */
        for (k = 0; k < 5; k++) {        /* (0.25's saves: each object a few times, as he played) */
            uint32_t j;
            for (j = 0; j < 3u; j++) {
                fill(cur[k], len[k], 300u + k * 7u + j);
                ok &= s25_save(OB[k], cur[k], len[k]) == 0;
            }
        }
        for (k = 0; k < 5; k++)
            ok &= s25_size(OB[k]) == (int)len[k];
        check("0.25: its move, then the session, L and two places saved (its six sectors)", ok);
        memcpy(nor_was, nor, sizeof nor);
        st_pool_scan = APP_STORE_POOL_OLD;   /* (0.26's first start) */
        ops = 0;
        ok = st_pool_boot() == 0 && store_move(jam_buf, a) == 0;
        total = ops;
        for (k = 0; k < 5; k++)
            ok &= loads_as(OB[k], cur[k], (int)len[k]);
        for (k = 5; k < 7; k++)
            ok &= st_size(OB[k]) < 0;
        check("0.26's first start: every object as 0.25 left it, places 3 and 4 free", ok);
        check("0.26's first start writes nothing", total == 0 && !memcmp(nor, nor_was, sizeof nor));
        for (k = 5; k < 7; k++) {        /* (places 3 and 4: kept, a cut in any of their saves) */
            uint32_t c;
            fill(cur[k], 3000u, 500u + k);
            len[k] = 3000u;
            for (c = 0; c < 64u; c++) {
                int rc;
                fail_after = (int)c;
                rc = st_save(OB[k], cur[k], len[k]);
                fail_after = -1;
                if (rc == 0)
                    break;
                ok &= st_size(OB[k]) < 0 || loads_as(OB[k], cur[k], (int)len[k]);   /* (none, or whole) */
                for (i = 0; i < 5; i++)
                    ok &= loads_as(OB[i], cur[i], (int)len[i]);
            }
            ok &= loads_as(OB[k], cur[k], (int)len[k]);
        }
        check("places 3 and 4 kept, a power cut after any step of each: the rest as they were", ok);
        for (i = 0; i < 3000; i++) {     /* then all seven saved again and again, cuts now and then */
            uint32_t o, cutat;
            int rc;
            static uint8_t b2[ST_PAYLOAD_MAX];
            r = r * 1103515245u + 12345u;
            o = (r >> 8) % 7u;
            fill(b2, len[o], r);
            cutat = (r >> 20) % 7u;
            fail_after = cutat < 3 ? (int)((r >> 4) % 6u) : -1;
            rc = st_save(OB[o], b2, len[o]);
            fail_after = -1;
            st_pool_scan = APP_STORE_POOL_N;
            if (rc == -8)
                full++;
            if (rc == 0)
                memcpy(cur[o], b2, len[o]);
            else if (!loads_as(OB[o], cur[o], (int)len[o]) && !loads_as(OB[o], b2, (int)len[o]))
                ok = 0;
            else if (loads_as(OB[o], b2, (int)len[o]))
                memcpy(cur[o], b2, len[o]);
            for (k = 0; k < 7; k++)
                ok &= loads_as(OB[k], cur[k], (int)len[k]);
        }
        check("then 3000 saves of the seven, a power cut in a third: each loads as before or as saved", ok);
        check("never \"no room\" (-8) with seven objects in eight sectors", full == 0);
        check("not one byte outside DABKE's eight sectors written (0xA1000 on, 0xDB000 too, as they were)",
              outside_same());
    }
    printf(bad ? "store_check: %d FAILED\n" : "store_check: all ok\n", bad);
    return bad ? 1 : 0;
}
