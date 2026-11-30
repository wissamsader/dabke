/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK
 * Copyright (C) 2026 Charles Vestal (the parts from fm1-base's template) */
/* DABKE: an Arabic wedding keyboard with quarter tones and a darbuka rhythm box, on fm1-base. This header is the app's
 * half of the contract with the platform (device/unity.c, host/plat_host.c), as fm1-base's template has it. The sound
 * is dabke.h's engine. Built from COMBO's app (same panel layout, same safety rules). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "DABKE"
#define APP_SPLASH_RGB RGB(232, 64, 52)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */

/* the store: the settings (what is set now), the panel calibration (the platform's) and the kept sounds, and their
 * flash offsets (two 4 KiB sectors each). The same places as COMBO's: its records there are not read (another magic).
 * DABKE's settings and kept sounds have sectors of their own (0x9B000, 0x99000: two each), not COMBO's (0xFC000,
 * 0x97000), so the owner can switch between the two firmwares and each finds what it saved. The panel's calibration
 * (0xDC000) is the platform's and the same for both. The sequencer's part (each track's length, its steps past the
 * first bar, the locks) has the next two sectors after the settings (0x9D000), a new object: the first three are where
 * and what they were.
 * (0.25) KEEP THE JAM (one-feel-plan-1201.md B1, B3): DABKE's six sectors 0x99000 .. 0x9EFFF, and no other, are one
 * pool (storage.c APP_STORE_POOL: a sector a copy, the objects sharing them) instead of three A/B pairs: the session
 * as it plays (OBJ_LIVE, the settings; OBJ_SEQ, the sequencer's part with the kept sounds after it), L (OBJ_LAST, the
 * jam before the last load or NEW) and two places (OBJ_JAM0, OBJ_JAM1), each jam packed into one object; five copies
 * at most, one sector always free for the next save (no copy is ever written over). A whole jam unpacked is some 5 KB:
 * more places than two would need sectors DABKE does not have. The move from the pairs (app.c store_move, at the first
 * start of 0.25): the settings (OBJ_SETTINGS, type 0, outside the pool's numbers: the OBJ_PANEL between) into OBJ_LIVE,
 * the kept sounds (OBJ_KEPT) after the sequencer's part, OBJ_KEPT then dropped. The map's offsets of the pooled objects
 * are the simulator's only (its flash image); the FM-1 keeps them in the pool.
 * (0.26) Four places (the owner, 12-01: "five or four"): two sectors more for DABKE, 0x9F000 and 0xA0000, right after
 * its six (erased in his flash, fm1-switch vault-mac/ours-13-before-dabke-0.25-1201.vault): the pool one run of eight,
 * 0x99000 .. 0xA0FFF. Seven copies at most, one sector always free. 0.25's six-sector pool is the first six of these
 * as it is: nothing moves, the two new ones are free. The new places' objects (OBJ_JAM2, OBJ_JAM3) take the numbers
 * after the ones before (a copy's number is in it). (A fifth place would need a sector not in this run: fm1-base's
 * pool is one run; tools/fm1-base-pool-at.patch, not applied, is what it would take) */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_KEPT, OBJ_SEQ, OBJ_LIVE, OBJ_LAST, OBJ_JAM0, OBJ_JAM1, OBJ_JAM2, OBJ_JAM3, OBJ_NOBJ };
#define APP_STORE_MAP {0x9B000u, 0xDC000u, 0x99000u, 0x9D000u, 0xA1000u, 0xA3000u, 0xA5000u, 0xA7000u, 0xA9000u, \
                       0xAB000u}
#define APP_STORE_POOL
#define APP_STORE_POOL_BASE 0x99000u     /* (DABKE's eight sectors, 0x99000 .. 0xA0FFF) */
#define APP_STORE_POOL_N 8u
#define APP_STORE_POOL_OLD 8u            /* (0.24's three pairs were the first six sectors: their copies are pool copies as
                                          * they are; 0.25's pool those six) */
#define APP_STORE_POOL_OBJ0 OBJ_KEPT     /* OBJ_KEPT .. OBJ_JAM3 */
#define APP_STORE_POOL_OBJN 8u
#define DAB_NJAM 4                       /* KEEP THE JAM's places (the pool's room: seven copies, three of them the
                                          * session's two and L) */

/* backup and restore over USB (fm1.toml backup = true; base/tools/fm1_backup.py --magic DKBK, one-feel-plan-1201.md
 * B7, as DRIFT has it): the session, L and the places (not the panel's calibration: the unit's) */
#define APP_BACKUP_OBJS {OBJ_LIVE, OBJ_SEQ, OBJ_LAST, OBJ_JAM0, OBJ_JAM1, OBJ_JAM2, OBJ_JAM3}
#define APP_BACKUP_MAGIC 0x4B424B44u     /* "DKBK" */
#define APP_BACKUP_VERSION 2u            /* (0.26: four places; 0.25's file, two, is another version: refused whole) */
#define APP_BACKUP_WHAT "REPLACES ALL JAMS"
#define APP_BACKUP_BUF jam_buf
extern uint8_t jam_buf[];
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

/* velocity and pressure from the keys (fm1-base lib/touch): KEY TOUCH is the velocity, PRESSURE the pressure: the keys are sensed for either */
#define APP_TOUCH

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, then the saved settings (or the starting sound) */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
void app_ui_init(void);                  /* the first screen, after the splash */
void app_frame(void);                    /* the UI: input and a redraw, about 60 times a second */
void app_input_only(void);               /* between frames: input only */
void app_say(const char *a, const char *b);   /* a short message on the screen and to a screen reader */
#define APP_OVERLOAD                     /* the render took over 90 % of its time: fewer notes at once */
void app_overload(void);
#define APP_SYSEX                        /* (for plat_usb_session: is a computer on the port; no SysEx of our own) */
int app_sysex(const uint8_t *p, uint32_t n);
#define APP_UPDATE_SAVE                  /* an update starts: what is not saved yet, saved now, whatever plays (the firmware
                                          * put on may be another; DABKE's work is there when it comes back) */
void app_update_save(void);
#define APP_LOG                          /* the keys' pressure in the development readout over USB (fm1_remote.py log) */
void app_log(void (*line)(const char *t));

/* the host simulator's checks (host/plat_host.c "expect"): page (0 home, 1 maqam, 2 fx, 3 sound, 4 ornament, 5
 * rhythm), save, row, cur (the maqam page's note), octave, sound (0.. a ready sound, 100 + N kept place N, -1 none),
 * rhythm, rhythm2 (-1 none), running, arp, sync, left (0 same, 1 lower, 2 bass), tempo, scene, dirty, kept, mixleds,
 * maqam, root, qdepth, centsN (note N's tuning), parN (knob N in its own steps), chN (choice N), keysdim, drum, own
 * (the rhythms of your own, a bit each), left_root, dlevel, dtune, dlen, pressure, mute (the tracks muted, a bit
 * each), track (the picked one: 0 all), the tracks' loops (rec_track, rec_waiting, overdub, trk_nT, trk_lenT,
 * trk_barsT, trk_takesT, trk_keyT_I, trk_posT_I, trk_durT_I, playedT, kept_nT, loop_plays, loop_last_trk), their steps
 * (dedit, hisT, tpatT_L_S, tnT, two, trigT_S, drum_take), the sequencer (seq, spage, sstep, pages, nsteps, page_steps,
 * tstepT, tapnT, tapT_I), the locks (locks, locksT, lockT_S_ID, lk_atID, eparID), the keys' lights (lit_keys,
 * lit_keyN, dim_keys, dim_keyN, mid_keys, mid_keyN), pitch_x10 (what sounds now), and more: app.c app_expect */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_REBOOT                  /* a reboot forgets what RAM would: the settings come from the flash again */
void app_host_reboot(void);
#define APP_HOST_CMD                     /* the script's "scene N", "held TEXT" (the held step's line on the screen) */
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
#define APP_HOST_FAILS                   /* the checks those commands made themselves that failed */
int app_host_fails(void);
