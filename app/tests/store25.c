/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.26) DABKE 0.25's store, for app/tests/store_check.c: fm1-base's device/storage.c with 0.25's pool (its six
 * sectors 0x99000 .. 0x9EFFF, one run, the objects OBJ_KEPT .. OBJ_JAM1) and 0.25's move from 0.24's pairs
 * (app/store_move.h), on store_check.c's simulated NOR flash (its power cuts too): his FM-1 as 0.25 leaves it, for 0.26
 * to take over. Built with store_check.c (run_tests.sh). */
#include <stdint.h>
#include <string.h>

extern uint8_t nor[];
int nor_cut(void);
void nor_wrap(uint32_t off, uint32_t n);
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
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
#include "app.h"
#undef APP_STORE_POOL_N                  /* (0.25's pool: six sectors in one run, six objects) */
#define APP_STORE_POOL_N 6u
#undef APP_STORE_POOL_OLD
#define APP_STORE_POOL_OLD 6u
#undef APP_STORE_POOL_OBJN
#define APP_STORE_POOL_OBJN 6u
#undef APP_STORE_POOL_AT
#include "device/storage.c"              /* (fm1-base's: -I its root) */
#define plat_store_load(o, d, m) st_load(o, d, m)   /* (0.25's own store for its move) */
#define plat_store_size(o) st_size(o)
#define plat_store_save(o, s, l) st_save(o, s, l)
#define STORE_SEQ_SIZE 1216              /* (app.c's seq_t, DKS1) */
#include "../store_move.h"

int s25_save(uint32_t obj, const void *src, uint32_t len) { return st_save(obj, src, len); }
int s25_load(uint32_t obj, void *dst, uint32_t max) { return st_load(obj, dst, max); }
int s25_size(uint32_t obj) { return st_size(obj); }
int s25_boot(void) { st_pool_scan = APP_STORE_POOL_OLD; return st_pool_boot(); }   /* (a power-on: the scan as it starts) */
int s25_move(uint8_t *buf, uint8_t *buf2) { return store_move(buf, buf2); }
int s25_room(void) { return st_pool_room(); }
