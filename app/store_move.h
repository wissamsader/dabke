/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.25) DABKE's saves from its three A/B pairs into the pool (app.h APP_STORE_POOL), at the first start of 0.25 and
 * again at any start until it is done. Its records' bytes move as they are, whatever version (app.c reads each as
 * ever, after): the settings (OBJ_SETTINGS, type 0: not a pooled number) into OBJ_LIVE; the kept sounds (OBJ_KEPT)
 * after the sequencer's part in OBJ_SEQ; then OBJ_KEPT dropped. Included by app.c and by tests/store_check.c, which runs
 * it on storage.c's own pool against a 0.24 flash with a power cut at every step.
 *
 * Why it cannot lose a save: the pool never writes over a pooled object's current copy, but the settings' two copies
 * (type 0) are not pooled objects to it: a free sector to write. So the settings are first saved again as they are, to
 * their pair (A/B as ever: the copy that is not current), the two copies then the same bytes; a pooled write over
 * either leaves the other. A cut in OBJ_LIVE's write leaves the settings where they were; once it is written, the next
 * start finds it and goes on from there (a cut there: the sequencer's part and the kept sounds still where they were).
 * buf, buf2: PLAT_STORE_MAX bytes each. Returns 0 when it is all in the pool (or nothing was there: a new FM-1) */
static int store_move(uint8_t *buf, uint8_t *buf2)
{
    int n, k, s;
    if (plat_store_size(OBJ_LIVE) <= 0) {        /* (the settings not moved yet) */
        n = plat_store_load(OBJ_SETTINGS, buf, PLAT_STORE_MAX);
        if (n > 0) {
            if (plat_store_save(OBJ_SETTINGS, buf, (uint32_t)n) != 0)   /* (its two copies the same bytes) */
                return -1;
            if (plat_store_save(OBJ_LIVE, buf, (uint32_t)n) != 0)
                return -2;
        }
    }
    k = plat_store_size(OBJ_KEPT);
    if (k > 0) {                                 /* (the kept sounds still apart: after the sequencer's part) */
        s = plat_store_load(OBJ_SEQ, buf, PLAT_STORE_MAX);
        if (s < 0)
            s = 0;                               /* (no sequencer's part yet: a 0.8 flash) */
        if (s == STORE_SEQ_SIZE) {               /* (the part alone, as up to 0.24 kept it: the kept sounds go after it) */
            if (plat_store_load(OBJ_KEPT, buf2, PLAT_STORE_MAX) != k || s + k > (int)PLAT_STORE_MAX)
                return -3;
            for (n = 0; n < k; n++)
                buf[s + n] = buf2[n];
            if (plat_store_save(OBJ_SEQ, buf, (uint32_t)(s + k)) != 0)
                return -4;
        } else if (s <= 0) {                     /* (none: the kept sounds alone, after an empty part, app.c's seq_load) */
            for (n = 0; n < STORE_SEQ_SIZE; n++)
                buf[n] = 0;
            if (plat_store_load(OBJ_KEPT, buf2, PLAT_STORE_MAX) != k || STORE_SEQ_SIZE + k > (int)PLAT_STORE_MAX)
                return -3;
            for (n = 0; n < k; n++)
                buf[STORE_SEQ_SIZE + n] = buf2[n];
            if (plat_store_save(OBJ_SEQ, buf, (uint32_t)(STORE_SEQ_SIZE + k)) != 0)
                return -4;
        }                                        /* (else: moved already, and a cut kept OBJ_KEPT: dropped below) */
        if (plat_store_size(OBJ_SEQ) != STORE_SEQ_SIZE + k)   /* (only once they are there: else they stay apart, and
                                                         * app.c reads them from OBJ_KEPT as before) */
            return -6;
        if (plat_store_save(OBJ_KEPT, buf, 0) != 0)   /* (an empty object: its copies erased, storage.c st_pool_drop) */
            return -5;
    }
    return 0;
}
