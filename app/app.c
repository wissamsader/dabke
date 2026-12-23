/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK
 * Copyright (C) 2026 Charles Vestal (the parts from fm1-base's template) */
/* DABKE's UI: the Arabic wedding keyboard behind the FM-1's panel. COMBO's frame (its pages, knob rows, saving, the USB
 * port's turns, the MIDImix ring and lights), with DABKE's own pages: the maqam, the sound, the ornaments, the rhythm,
 * and the singer over the eight tracks' list on the home page (scene.c, panel.c). The sound is dabke.h's engine: every
 * change the UI makes goes through its calls. Part of the unity build (device/unity.c, host/plat_host.c), after the
 * platform: gfx.c, announce.c and lib/touch.c are in scope.
 *
 * One logic, RAGA MEOW's (fm1-organ/LOGIC.md version 2): every button, gesture and MIDImix control does the job it does
 * there, DABKE keeping its own sounds, maqamat, rhythms, step sequencer and singer. Eight tracks, each a sound, what it
 * plays and its mix, and one picked track (SEL held and a white key): what the keys play, what SELECT changes on the
 * home page, what REC freezes and SEQ loops, what the sequencer shows and what a held step locks. The background is the
 * rhythm (its drums). REC freezes the picked track. SEQ is its loop: tapped, records, closes, stops, plays again; held a
 * second, cleared. PLAY stops everything (remembered), brings it back, or starts the rhythm; held, a fill-in. EDIT
 * tapped opens the EDIT page (its last row the MIXER), held a second is step mode, the white keys the steps of the
 * picked track. FX held a second puts the row shown back to its starts. A step held while a knob turns: that knob
 * locked on that step. What he recorded or wrote is his until he clears it; the rhythm drives only the tracks he has
 * not touched. The main loop decides and queues; the audio side (dabke.c) plays the steps and holds the locks in time. */
#include "fastmath.h"
#include "dabke.h"

/* ------------------------------------------------------------- the MIDImix --- */
/* Akai MIDImix on channel 1: per strip i three knobs (top, middle, bottom) as CC MIX_BASE[i] + 0, 1, 2 and a fader as
 * + 3; the master fader CC 62; MUTE buttons notes 1 + 3 i, REC ARM notes 3 + 3 i, BANK LEFT 25, BANK RIGHT 26, SOLO
 * 27. Its LEDs: note on (127) / on at velocity 0 on channel 1 for the same notes. The eight strips are the eight
 * tracks (dabke.h PART_*), RAGA MEOW's map (fm1-organ/LOGIC.md version 2): the fader its LEVEL, the top knob its PITCH
 * (a note sound sliding there, 0.21), the middle its CUTOFF (the filter), the bottom its DRIVE (0.27, the owner,
 * 12-01: the CHORUS was on two knobs, it stays on SENDS'; 0.21 to 0.26 its CHORUS, up to 0.20 its SPACE, both sends
 * together); SOLO tapped steps the knobs through four layers (0.27, fm1-organ/docs/midimix-move-1201.md; 0.25 and 0.26
 * three, the four firmwares' one MIDImix, fm1-organ/docs/one-feel-plan-1201.md A): SOUND (as above, no BANK light),
 * SENDS (BANK LEFT lit: top its DELAY SEND, middle its REVERB SEND, bottom its CHORUS, a note sound's), MOVE (0.27,
 * BANK RIGHT lit: top its PAN, middle its CHOP SPEED, bottom its CHOP DEPTH), EQ (both lit; 0.25 and 0.26 BANK RIGHT
 * alone: top its HIGH, middle its MID, bottom its LOW, next to the fader), back to SOUND; each strip its own track's
 * (0.24's layer, the song's DELAY MIX, TIME and REVERB MIX from any strip, is gone: those stay on the EFFECTS page).
 * SOLO held and a MUTE (the MIDImix sends that MUTE's note + 1 while SOLO is held): that track alone sounds, the same
 * again all back (one at a time, never kept; the silenced tracks' MUTE lit); then SOLO let go steps nothing. MUTE
 * mutes it, REC ARM freezes it or lets it go (as REC) at once; held a second, its track cleared as SEQ held a second
 * clears it (what the press did taken back; only once the MIDImix has been seen to send a button's letting go: until
 * then a REC ARM is a tap). Nothing waits for a release: SOLO steps on its press, a MUTE with it puts the layer back.
 * Nothing on a strip picks its track: it moves its own strip's track whatever the keys play, and what moved is said.
 * BANK LEFT and RIGHT: the sound, before and after, of the track whose strip was touched last (a knob, its fader,
 * MUTE, REC ARM), or of the picked track when it was picked after that: the keys stay on it. The master fader: the
 * whole level, live, never kept. */
static const uint8_t MIX_BASE[8] = {16, 20, 24, 28, 46, 50, 54, 58};
#define MIX_MASTER_CC 62
static const uint8_t PART_PAR[DAB_NPART] = {P_LEAD, P_DRONE, P_LEFT, P_BASS, P_GKICK, P_GDRUM, P_GCLAP, P_GMETAL};
static const char *const PART_NAME[DAB_NPART] = {"LEAD", "DRONE", "LEFT HAND", "BASS LINE", "KICK", "DARBUKA, TABL",
                                                 "CLAPS", "RIQ, SAGAT"};
#define MIX_FADER PART_PAR

#define MIX_MUTE_NOTE(i) (1u + 3u * (i))
#define MIX_RECARM_NOTE(i) (3u + 3u * (i))
#define MIX_BANK_LEFT 25u                             /* the picked track's sound before */
#define MIX_BANK_RIGHT 26u                            /* and after */
#define MIX_SOLO 27u                                  /* the knobs' layers; held, with a MUTE: that track's SOLO */
#define MIX_SOLO_NOTE(i) (2u + 3u * (i))              /* (a MUTE while SOLO is held: its note + 1) */

/* ---------------------------------------------------------------- colours --- */
#define K_BLACK 0x0000u
#define K_WH RGB(244, 238, 226)
#define K_AMB RGB(255, 186, 64)
#define K_GR RGB(150, 140, 128)
#define K_DIM RGB(48, 40, 38)
#define K_BOX RGB(32, 26, 26)
#define K_KBG RGB(22, 18, 18)
#define K_RED RGB(232, 64, 52)
#define K_GREEN RGB(80, 190, 120)
#define K_LK RGB(96, 196, 255)           /* a lock: its mark on a step and on a knob, its value while it holds (as COMBO) */

/* ------------------------------------------------------------------ knobs --- */
/* kept as whole steps (value = steps x step); step in hundredths of the unit; the engine gets value x 0.01 (scale 0),
 * x 1 (1) or x 0.001 (2) */
enum { U_NONE, U_HZ, U_S, U_PCT, U_MS, U_ST, U_CT, U_QT };   /* (U_QT: a track's pitch, in quarter tones) */
static const char *const UNIT[] = {"", " HZ", " S", " %", " MS", " ST", " CT", ""};
typedef struct {
    const char *word;                    /* the knob page's name */
    int16_t lo, hi, start;               /* in steps */
    uint16_t step;                       /* hundredths of the unit, a step (0: not a knob) */
    uint8_t scale, unit, keep;           /* keep: a sound does not change it */
} par_t;
static const par_t PAR[P_COUNT] = {
    [P_LEAD] = {"LEAD", 0, 100, 80, 100, 0, U_NONE, 1},
    [P_LEFT] = {"LEFT", 0, 100, 55, 100, 0, U_NONE, 1},
    [P_BASS] = {"BASS LINE", 0, 100, 75, 100, 0, U_NONE, 1},
    [P_DRUMS] = {"DRUMS", 0, 100, 80, 100, 0, U_NONE, 1},
    [P_DRONE] = {"DRONE VOL", 0, 100, 35, 100, 0, U_NONE, 0},
    [P_TEMPO] = {"TEMPO", 40, 240, 140, 100, 1, U_NONE, 1},
    [P_TONE] = {"TONE", 0, 100, 70, 100, 0, U_NONE, 0},
    [P_BUZZ] = {"BUZZ", 0, 100, 45, 100, 0, U_NONE, 0},
    [P_DETUNE] = {"PIPES APART", 0, 40, 14, 100, 1, U_CT, 0},
    [P_BREATH] = {"BREATH", 0, 100, 15, 100, 0, U_NONE, 0},
    [P_BODY] = {"BODY", 0, 100, 55, 100, 0, U_NONE, 0},
    [P_ATTACK] = {"ATTACK", 1, 400, 2, 500, 2, U_MS, 0},
    [P_RELEASE] = {"RELEASE", 1, 400, 5, 1000, 2, U_MS, 0},
    [P_GLIDE] = {"GLIDE", 0, 100, 6, 500, 2, U_MS, 0},
    [P_VIBRATE] = {"VIB SPEED", 20, 90, 55, 10, 1, U_HZ, 0},
    [P_VIBDEPTH] = {"VIB DEPTH", 0, 100, 20, 100, 0, U_NONE, 0},
    [P_VIBDELAY] = {"VIB DELAY", 0, 150, 25, 1000, 2, U_MS, 0},
    [P_ORNSPEED] = {"ORN SPEED", 40, 240, 120, 10, 1, U_HZ, 0},
    [P_ORNAMOUNT] = {"HOW OFTEN", 0, 100, 40, 100, 0, U_PCT, 0},
    [P_ECHO] = {"DELAY MIX", 0, 100, 30, 100, 0, U_NONE, 0},   /* (0.22: RAGA MEOW's name, the whole delay's level, not
                                                                * a track's; up to 0.21 "DELAY") */
    [P_ECHOTIME] = {"DELAY TIME", 6, 70, 30, 1000, 2, U_MS, 0},
    [P_ECHOFB] = {"REPEATS", 0, 90, 45, 100, 0, U_NONE, 0},
    [P_REVERB] = {"REVERB MIX", 0, 100, 60, 100, 0, U_NONE, 0},   /* (0.22: as RAGA MEOW's; up to 0.21 "REVERB", at 25,
                                                                   * every note track's REVERB SEND at 100) */
    [P_DRIVE] = {"DRIVE", 0, 100, 0, 100, 0, U_NONE, 0},
    [P_CHORUS] = {"CHORUS", 0, 100, 0, 100, 0, U_NONE, 0},
    [P_PA] = {"WEDDING PA", 0, 100, 0, 100, 0, U_NONE, 0},
    [P_BRIGHT] = {"BRIGHTNESS", 0, 100, 100, 100, 0, U_NONE, 0},
    [P_WOW] = {"WOBBLE", 0, 100, 0, 100, 0, U_NONE, 0},
    [P_AGE] = {"TAPE AGE", 0, 100, 0, 100, 0, U_NONE, 0},
    [P_HISS] = {"HISS", 0, 100, 0, 100, 0, U_NONE, 0},
    [P_TRANSPOSE] = {"TRANSPOSE", -12, 12, 0, 100, 1, U_ST, 0},
    [P_TUNE] = {"TUNE", -50, 50, 0, 100, 1, U_CT, 0},
    [P_VELAMT] = {"VEL AMOUNT", 0, 100, 50, 100, 0, U_NONE, 1},
    [P_BASSTONE] = {"BASS TONE", 6, 250, 60, 1000, 1, U_HZ, 1},
    [P_BASSDECAY] = {"BASS DECAY", 6, 60, 20, 500, 0, U_PCT, 1},
    [P_SWING] = {"SWING", 0, 100, 0, 100, 0, U_NONE, 1},
    [P_ACCENT] = {"ACCENT", 0, 100, 50, 100, 0, U_NONE, 1},
    [P_LOOSE] = {"LOOSENESS", 0, 100, 20, 100, 0, U_NONE, 1},
    [P_BALANCE] = {"LOW / HIGH", -20, 20, 0, 500, 0, U_NONE, 1},
    [P_KITTUNE] = {"KIT TUNE", 50, 200, 100, 100, 0, U_PCT, 1},
    [P_KITDECAY] = {"KIT LENGTH", 8, 50, 20, 500, 0, U_PCT, 1},
    [P_KITTONE] = {"KIT TONE", 0, 100, 100, 100, 0, U_NONE, 1},
    [P_GDRUM] = {"DARBUKA", 0, 100, 100, 100, 0, U_NONE, 1},   /* (with the tabl, the daf, the stick: the part's name) */
    [P_GKICK] = {"KICK", 0, 100, 100, 100, 0, U_NONE, 1},
    [P_GCLAP] = {"CLAPS", 0, 100, 100, 100, 0, U_NONE, 1},
    [P_GMETAL] = {"RIQ, SAGAT", 0, 100, 100, 100, 0, U_NONE, 1},
    [P_ARPGATE] = {"ARP LENGTH", 2, 20, 12, 500, 0, U_PCT, 1},
#define MIXK(k) [P_FILTER + (k)] = {"CUTOFF", -50, 50, 0, 200, 0, U_NONE, 1}, [P_LOWEQ + (k)] = {"LOW", -50, 50, 0, 200, 0, U_NONE, 1}, \
                [P_HIGHEQ + (k)] = {"HIGH", -50, 50, 0, 200, 0, U_NONE, 1}, [P_TDRIVE + (k)] = {"DRIVE", 0, 100, 0, 100, 0, U_NONE, 1}, \
                [P_MIDEQ + (k)] = {"MID", -50, 50, 0, 200, 0, U_NONE, 1}
    MIXK(0), MIXK(1), MIXK(2), MIXK(3), MIXK(4), MIXK(5), MIXK(6), MIXK(7),   /* the mixer: each part's filter (its CUTOFF;
                                         * up to 0.22 "FILTER"), its LOW (up to 0.22 "BASS"), and its own HIGH and DRIVE
                                         * (0.23, RAGA MEOW's: both start at 0, as every record before them keeps them),
                                         * its MID (0.25: at 0, flat, as every record before keeps it) */
#define TRKK(k, d0, s0) [P_SEND + (k)] = {"DELAY SEND", 0, 100, d0, 100, 0, U_NONE, 1}, \
                    [P_RSEND + (k)] = {"REVERB SEND", 0, 100, s0, 100, 0, U_NONE, 1}, \
                    [P_PITCH + (k)] = {"PITCH", -48, 48, 0, 25, 1, U_QT, 1}
    TRKK(0, 0, 40), TRKK(1, 0, 40), TRKK(2, 0, 40), TRKK(3, 0, 0), TRKK(4, 0, 12), TRKK(5, 0, 12),
    TRKK(6, 0, 12), TRKK(7, 0, 12),     /* (0.22: every track starts out of the delay, its DELAY SEND its own delay, the
                                         * EFFECTS page's DELAY how loud the delay is, 30 as it starts, as RAGA MEOW's
                                         * DELAY MIX; the owner, 11-25: "if I put on track 1 delay 100 the track 2 and
                                         * others shouldn't be affected". Up to 0.21 every note track's started at 100,
                                         * the drums' at 30, the DELAY at 0: the DELAY turned them all at once. The
                                         * reverb the same way: the note tracks' REVERB SEND starts at 40, the drums' at
                                         * 12, the REVERB MIX at 60, so a track's own send counts and a new song's
                                         * reverb is about as it was, 40 x 60 against 100 x 25; up to 0.21 100 and 30,
                                         * the REVERB 25) each track into the delay, into the reverb (up to 0.19 one
                                         * send, EFFECT, fed both: each took its value), and its pitch */
};
#define IS_KNOB(id) ((id) < P_COUNT && PAR[id].step)

/* ---------------------------------------------------------------- choices --- */
/* each kept in set.ch[]; the first NSCH are part of a sound */
enum { C_MODEL, C_PLAY, C_DOUBLE, C_ORN, C_TRILLTO, C_PICK, C_DRONE, C_DRONESND, C_DRONEOCT, C_BEND, C_DSYNC,
       C_PRESS, C_TOUCH, C_LEFTMODEL, C_BASSMODEL, C_CHORD, C_VAR, C_ADDCLAP, C_ADDRIQ, C_ADDSAGAT, C_ADDKICK,
       C_AUTOFILL, C_FILL, C_SYNC, C_LEFT, C_BACKING, C_BASSPLAY, C_ARPMODE, C_ARPRATE, C_ARPOCT, C_SCENE, C_USB,
       C_MAQAM, C_ROOT, C_PANEL, C_ARPPAT, C_ARPREP, C_ARPSWING, C_ARPLATCH, C_KICKV, C_DARBV, C_CLAPV, C_RIQV, C_HOLD,
       C_PSTEPS, NCH };
#define NCH6 C_PSTEPS                    /* (the choices in the settings before PITCH STEPS) */
#define NSCH (C_DSYNC + 1)
#define NOENG 255
static const char *const MODEL_NAME[MD_COUNT] = {"MIJWIZ", "ZURNA", "KEY LEAD", "VIOLIN", "NEY", "ACCORDION", "STRINGS",
                                                 "ORGAN", "BUZUQ", "OUD", "QANUN", "BRASS", "SQUARE"};
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static const char *const OFF_ON[2] = {"OFF", "ON"};
static const char *const N_PLAY[3] = {"LEGATO", "MONO", "POLY"};
static const char *const N_DOUBLE[3] = {"OFF", "OCT DOWN", "OCT UP"};
static const char *const N_ORN[ORN_COUNT] = {"OFF", "MORDENT", "TURN", "SCOOP", "TRILL", "SHAKE", "AUTO"};
static const char *const N_TRILL[3] = {"NEXT NOTE", "1/2 TONE", "1/4 TONE"};
static const char *const N_PICK[2] = {"SINGLE", "TREMOLO"};
static const char *const N_DRONE[4] = {"OFF", "TONIC", "TONIC + 5TH", "LEFT KEY"};
static const char *const N_DSND[DAB_NDRONE] = {"MIJWIZ", "ORGAN", "STRINGS", "ACCORDION", "NEY", "VIOLIN", "BRASS"};
static const uint8_t DSND_MODEL[DAB_NDRONE] = {MD_MIJWIZ, MD_ORGAN, MD_STRINGS, MD_ACCORDION, MD_NEY, MD_VIOLIN, MD_BRASS};
static const char *const N_DOCT[2] = {"LOW", "MIDDLE"};
static const char *const N_BEND[4] = {"1/4 TONE", "1/2 TONE", "1 TONE", "1 1/2 TONE"};
static const char *const N_DSYNC[4] = {"OWN TIME", "1/8", "3/16", "1/4"};
static const char *const N_PRESS[5] = {"NOTHING", "BEND UP", "BEND DOWN", "VIBRATO", "BRIGHTER"};
static const char *const N_TOUCH[2] = {"PLAIN", "VELOCITY"};   /* (how hard a note lands, only: what a lean does is
                                         * PRESSURE's, whatever this says. Up to 0.14 a third choice, VEL+PRESS, had to
                                         * be on for PRESSURE to do anything: a record that kept it reads VELOCITY) */
static const char *const N_BASSM[DAB_BASSV] = {"ROUND", "SYNTH", "BUZZ", "WOODY", "PICKED"};
static const char *const N_KICKV[DAB_DRUMV] = {"MACHINE", "BOOM", "TIGHT", "THUMP"};   /* each drum track's sounds */
static const char *const N_DARBV[DAB_DRUMV] = {"CLAY", "DEEP", "BRIGHT", "METAL"};
static const char *const N_CLAPV[DAB_DRUMV] = {"HANDS", "CROWD", "SNAPS", "ROOM"};
static const char *const N_RIQV[DAB_DRUMV] = {"BRASS", "BRIGHT", "DARK", "LONG"};
static const char *const N_PSTEPS[2] = {"FULL", "MICRO"};
static const char *const N_CHORD[2] = {"FIFTHS", "MAQAM"};
static const char *const N_VAR[4] = {"PLAIN", "BUSY", "HEAVY", "BY ITSELF"};
static const char *const N_AUTOFILL[5] = {"NEVER", "2 BARS", "4 BARS", "8 BARS", "16 BARS"};
static const char *const N_FILL[3] = {"ROLL", "BREAK", "STOPS"};
static const char *const N_LEFT[3] = {"SAME", "SPLIT", "BASS"};
static const char *const N_BACKING[4] = {"STABS", "HELD", "ARPEGGIO", "NONE"};
static const char *const N_BASSPLAY[5] = {"PATTERN", "ROOT", "OCTAVES", "WALKING", "NONE"};
static const char *const N_ARPM[ARP_NORDER] __attribute__((used)) = {"UP", "DOWN", "UP DOWN", "DOWN UP", "AS PLAYED",
                                                                     "ANY", "CHORD", "IN OUT", "THUMB"};
                                         /* (0.44: no longer read, ARP ORDER's names are N_ARPM44; kept (used), so
                                          * every constant after it keeps 0.43's address) */
static const char *const N_ARPM44[ARP_NORDER44] DAB44_RO = {"UP", "DOWN", "UP DOWN", "DOWN UP", "AS PLAYED", "ANY",
                                                            "CHORD", "IN OUT", "THUMB", "MAQAM"};
                                         /* (0.44) ARP ORDER's ten names: 0.43's nine, then MAQAM (in .dab44_ro, after
                                          * all of 0.43's: dabke.h DAB44_RO; the texts are 0.43's own) */
static const char *const N_ARPR[6] = {"QUARTERS", "8THS", "TRIPLETS", "16THS", "SEXTUPLETS", "32NDS"};
static const uint8_t ARP_RATE[6] = {1, 2, 3, 4, 6, 8};   /* (notes a beat) */
static const char *const N_ARPO[ARPO_N] = {"1 OCT", "2 UP", "3 UP", "4 UP", "2 DOWN", "3 DOWN", "2 BOTH WAYS"};
static const char *const N_ARPPAT[DAB_ARP_NPAT] = {"ALL", "3-3-2", "MAQSUM", "SAIDI", "GALLOP", "OFFBEATS", "PAIRS",
                                                   "ACCENTS"};
static const char *const ARP_PAT_STEPS[DAB_ARP_NPAT] = DAB_ARP_PATTERNS;
static const char *const N_ARPREP[4] = {"ONCE", "TWICE", "3 TIMES", "4 TIMES"};
static const char *const N_ARPSW[6] = {"AS RHYTHM", "NONE", "LIGHT", "MEDIUM", "HEAVY", "FULL"};
static const char *const N_SCENE[4] = {"PORTRAIT", "STAGE", "DANCERS", "CASSETTE"};
static const char *const N_PANEL[4] = {"DIALS", "STEPS", "NOTES", "MIX"};
static const char *const N_USB[2] = {"AUTO", "COMPUTER"};
typedef struct {
    const char *label;
    uint8_t n, eng, start;
    const char *const *names;            /* 0: the maqamat's, from the engine */
} choice_t;
static const choice_t CHOICE[NCH] = {
    [C_MODEL] = {"INSTRUMENT", MD_COUNT, P_MODEL, MD_MIJWIZ, MODEL_NAME},
    [C_PLAY] = {"PLAY", 3, P_PLAY, 0, N_PLAY},
    [C_DOUBLE] = {"DOUBLE", 3, P_DOUBLE, 0, N_DOUBLE},
    [C_ORN] = {"ORNAMENT", ORN_COUNT, P_ORNAMENT, ORN_AUTO, N_ORN},
    [C_TRILLTO] = {"TRILL TO", 3, P_TRILLTO, 0, N_TRILL},
    [C_PICK] = {"PICKING", 2, P_PICKING, 0, N_PICK},
    [C_DRONE] = {"DRONE", 4, P_DRONEMODE, 1, N_DRONE},
    [C_DRONESND] = {"SOUND", DAB_NDRONE, P_DRONESND, 0, N_DSND},   /* (the drone's: beside DRONE on both its rows) */
    [C_DRONEOCT] = {"DRONE PITCH", 2, P_DRONEOCT, 0, N_DOCT},
    [C_BEND] = {"BEND RANGE", 4, P_BENDRANGE, 1, N_BEND},
    [C_DSYNC] = {"DELAY SYNC", 4, P_DELAYSYNC, 0, N_DSYNC},
    [C_PRESS] = {"PRESSURE", 5, P_PRESS, 1, N_PRESS},
    [C_TOUCH] = {"KEY TOUCH", 2, NOENG, 1, N_TOUCH},
    [C_LEFTMODEL] = {"LEFT SOUND", MD_COUNT, P_LEFTMODEL, MD_STRINGS, MODEL_NAME},
    [C_BASSMODEL] = {"BASS SOUND", DAB_BASSV, P_BASSMODEL, 0, N_BASSM},
    [C_CHORD] = {"CHORD TYPE", 2, P_CHORDTYPE, 0, N_CHORD},
    [C_VAR] = {"VARIATION", 4, P_VARIATION, 0, N_VAR},
    [C_ADDCLAP] = {"ADD CLAPS", 2, P_ADDCLAP, 0, OFF_ON},
    [C_ADDRIQ] = {"ADD RIQ", 2, P_ADDRIQ, 0, OFF_ON},
    [C_ADDSAGAT] = {"ADD SAGAT", 2, P_ADDSAGAT, 0, OFF_ON},
    [C_ADDKICK] = {"ADD KICK", 2, P_ADDKICK, 0, OFF_ON},
    [C_AUTOFILL] = {"AUTO FILL", 5, P_AUTOFILL, 0, N_AUTOFILL},
    [C_FILL] = {"FILL IS", 3, P_FILLTYPE, 0, N_FILL},
    [C_SYNC] = {"SYNC START", 2, NOENG, 0, OFF_ON},
    [C_LEFT] = {"LEFT KEYS", 3, NOENG, 0, N_LEFT},
    [C_BACKING] = {"BACKING", 4, NOENG, 0, N_BACKING},
    [C_BASSPLAY] = {"BASS PLAYS", 5, NOENG, 0, N_BASSPLAY},
    [C_ARPMODE] = {"ARP ORDER", ARP_NORDER44, P_ARPMODE, 0, N_ARPM44},   /* (0.44: MAQAM after THUMB) */
    [C_ARPRATE] = {"ARP SPEED", 6, P_ARPRATE, 3, N_ARPR},
    [C_ARPOCT] = {"ARP OVER", ARPO_N, P_ARPOCT, 0, N_ARPO},
    [C_SCENE] = {"HOME SCENE", 4, NOENG, 1, N_SCENE},     /* (as he chose: the STAGE, over the DIALS panel) */
    [C_USB] = {"USB PORT", 2, NOENG, 1, N_USB},
    [C_MAQAM] = {"MAQAM", 0, NOENG, 2, 0},
    [C_ROOT] = {"ROOT", 12, NOENG, 2, NOTE_NAME},
    [C_PANEL] = {"HOME PANEL", 4, NOENG, 0, N_PANEL},   /* (no longer used: the home page is the tracks' list, up to
                                                          * 0.36 their lanes; kept so the settings stay as they were) */
    [C_ARPPAT] = {"ARP PATTERN", DAB_ARP_NPAT, P_ARPPAT, 0, N_ARPPAT},
    [C_ARPREP] = {"ARP REPEAT", 4, P_ARPREP, 0, N_ARPREP},
    [C_ARPSWING] = {"ARP SWING", 6, P_ARPSWING, 0, N_ARPSW},
    [C_ARPLATCH] = {"ARP LATCH", 2, P_ARPLATCH, 0, OFF_ON},
    [C_KICKV] = {"KICK SOUND", DAB_DRUMV, P_DRUMV, 0, N_KICKV},
    [C_DARBV] = {"DRUMS SOUND", DAB_DRUMV, P_DRUMV + 1, 0, N_DARBV},
    [C_CLAPV] = {"CLAPS SOUND", DAB_DRUMV, P_DRUMV + 2, 0, N_CLAPV},
    [C_RIQV] = {"RIQ SOUND", DAB_DRUMV, P_DRUMV + 3, 0, N_RIQV},
    [C_HOLD] = {"HOLD", 2, NOENG, 0, OFF_ON},   /* (no longer used: kept so the settings stay as they were) */
    [C_PSTEPS] = {"PITCH STEPS", 2, NOENG, 0, N_PSTEPS},
};
static int ch_count(int c) { return c == C_MAQAM ? dabke_maqam_count() : CHOICE[c].n; }
static float ch_engine(int c, int v)    /* a choice as the engine takes it */
{
    static const float FILLS[5] = {0, 2, 4, 8, 16}, BENDS[4] = {0.5f, 1.0f, 2.0f, 3.0f};
    switch (c) {
    case C_AUTOFILL: return FILLS[v % 5];
    case C_BEND: return BENDS[v & 3];
    case C_ARPRATE: return (float)ARP_RATE[v % 6];
    case C_ARPREP: return (float)(v + 1);
    case C_ARPSWING: return v ? (float)(v - 1) * 0.25f : -1.0f;   /* (0: as the rhythm) */
    default: return (float)v;
    }
}

/* knob ids beyond the knobs (P_*): a choice (K_CH + C_*), and the pages' own */
#define K_CH 152                         /* (0.25: 144 up to 0.24, 128 up to 0.22; the engine has more knobs now) */
#define CH(c) (K_CH + (c))
enum { K_SECOND = 200, K_QDEPTH, K_CENTS, K_DRUM, K_DLEVEL, K_DTUNE, K_DLEN, K_MUTE,
       K_TRACK = K_MUTE + 8, K_TSEND, K_TPITCH, K_TDRUM, K_FADE, K_TOPCLR, K_TLEN, K_TFILT, K_TVOL,
       K_TRSEND, K_TSPACE, K_TBASS, K_TFX, K_TMUTE, K_TSOLO, K_EQLOW, K_EQMID, K_EQHIGH, K_TSOUND, K_BDSEND, K_BRSEND,
       K_BSPACE, K_BFX, K_BMUTE, K_BSOLO, K_NOTE, K_MIXLVL, K_TCHORUS, K_TDRIVE, K_THIGH, K_BDRIVE, K_BLOW, K_BHIGH,
       K_BCHORUS, K_RTYPE, K_RSIZE, K_RDAMP, K_RPRE, K_TMID, K_BMID, K_NONE = 255 };
enum { K_TPAN = K_SECOND - 3, K_TCSPD, K_TCDEP };   /* (0.27) the picked track's MOVE, the EFFECTS page's MOVE row (the
                                          * background's while it is picked: its drum tracks', mv_bg): the three ids left
                                          * between the choices' and the pages' own (every one above is taken) */
enum { K_ANSWER = 256, K_ARATE, K_ACHANCE, K_AREV, K_ADECAY, K_AAMT, K_ACLOUD, K_AMAIN, K_AV1, K_AV2, K_AV3, K_ADLY };
enum { K_SENS = 280 };                   /* (0.41) PRESSURE SENS, RAGA MEOW 0.47's (its C_SENS): how far a key leans for
                                          * all of the lean, -5 .. +5, +2 as it starts (set.x.rsv[0], sens_get) */
enum { K_LSPD = 281 };                   /* (0.42) LOOP SPEED: the picked track's loop at HALF, NORMAL or DOUBLE speed (the
                                          * engine's, dabke_loop_speed; kept with the loop, never in the settings) */
enum { K_PGL = K_LSPD };                 /* (0.43) POLY GLIDE: the picked track's, OFF or ON (set.x.rsv[1], a bit a track;
                                          * the engine's dabke_poly_glide). On the SOUND page's VOICES row (K2) with the id
                                          * LOOP SPEED has on the EDIT page's SCENE row (K3): 0.42's code calls 0.43's where
                                          * it called its own (turn step43, page_frame glasses43, speak knob_value43), as it
                                          * called it, and 0.43's tells the two apart by the page and the row (pgl_row43) */
enum { PGL_ROW43 = 6 };                  /* (0.43) the SOUND page's VOICES row */
static DAB43_CODE void step43(int n);    /* (0.43: LOOP SPEED's or POLY GLIDE's, turned; turn's) */
static DAB43_CODE void glasses43(const uint16_t *ids);   /* (0.43: glasses42's, POLY GLIDE's glass; page_frame's) */
static DAB43_CODE void knob_value43(int id, char *b, const char **label);   /* (0.43: knob_value42's; speak's) */
static DAB43_CODE void tpar43(int t, int id, float v);   /* (0.43: dabke_tpar, then POLY GLIDE; ts_send's last) */
                                         /* (0.28) ANSWER's (the EDIT page's rows after the MIXER): past a byte, the
                                          * rows' ids 16 bits since (every byte's id was taken). REVERB DECAY: the reverb's
                                          * SIZE (K_RSIZE's), MAIN: the picked track's LEVEL (K_TVOL's), each said as its
                                          * own; the rest kept in MOVE's spare room (an_get) */
/* (K_MUTE + part: that part plays or is muted; the picked track's own: which it is, its DELAY SEND, its pitch, the drum
 * a tapped step gets, its LENGTH, its filter (its CUTOFF), its LEVEL, its REVERB SEND, its SPACE (both sends together;
 * on no page since 0.23, as RAGA MEOW's), its LOW (up to 0.22 its BASS), the MIXER's FX, MUTE and SOLO, its sound;
 * FADE: the scene fader's place; TOP: its top sound cleared; the MASTER EQ's three; the background's (the rhythm's
 * drums, SEL held and the ninth white key): its sends, its SPACE (on no page since 0.23), its FX, MUTE and SOLO; NOTE: the note the maqam page tunes; the picked track's CHORUS, 0.21: the MIDImix's bottom knob; 0.23 its
 * DRIVE and HIGH, and the background's DRIVE, LOW, HIGH (its drum tracks', as its sends) and CHORUS (none: "--"); 0.25
 * the picked track's MID and the background's) */
static const char *const DRUM_NAME[DAB_NDRUM] = {"DUM", "TEK", "KA", "SLAP", "TABL", "STICK", "RIQ", "DAF", "SAGAT",
                                                 "KICK", "CLAP", "SNARE", "SHAKER"};
static const char *const DRUM_SHORT[DAB_NDRUM] = {"DUM", "TEK", "KA", "SLP", "TBL", "TIK", "RIQ", "DAF", "SAG", "KCK",
                                                  "CLP", "SNR", "SHK"};
static const char *const HIT_NAME[4] = {"NONE", "SOFT", "HIT", "ACCENT"};

/* ------------------------------------------------------------------ pages --- */
#define PART_PAR_0 P_LEAD                /* (the parts' volumes, for the mixer's rows) */
#define PART_PAR_1 P_DRONE
#define PART_PAR_2 P_LEFT
#define PART_PAR_3 P_BASS
#define PART_PAR_4 P_GKICK
#define PART_PAR_5 P_GDRUM
#define PART_PAR_6 P_GCLAP
#define PART_PAR_7 P_GMETAL
enum { PG_HOME, PG_SEL, PG_FX, PG_ENV, PG_LFO, PG_GLO, PG_EDIT, NPG };
static const char *const PAGE_TITLE[NPG] = {"HOME", "MAQAM", "EFFECTS", "SOUND", "ORNAMENTS", "RHYTHM", "EDIT"};
/* (0.25: the EFFECTS page's TONE row LOW, MID, HIGH, CUTOFF, each track's MID new beside its LOW and HIGH, as the
 * MIDImix's EQ layer has them; up to 0.24 LOW, HIGH, CUTOFF, LEVEL: its LEVEL is the home page's and the MIXER's)
 * (0.27: a third track row after TONE, MOVE: PAN, CHOP SPEED, CHOP DEPTH, as the MIDImix's MOVE layer; the song's rows
 * one further down) Every page has rows of four knobs (RAGA MEOW's way, fm1-organ/LOGIC.md version 2): its button
 * again shows the next row, K1 to K4 turn the row shown. The home page's rows are the picked track's (its strip as the
 * MIDImix had it first up to 0.26: PITCH, CUTOFF, CHORUS, LEVEL; 0.27's MIDImix has its DRIVE at the bottom of its
 * SOUND layer, this row keeps the CHORUS, not asked to change). The EFFECTS page, as RAGA MEOW's (0.23; the owner,
 * 11-25: "it should be the same like RAGA MEOW, RAGA MEOW already has it"): the picked track's two first, its SENDS
 * (DELAY SEND, REVERB SEND, CHORUS, DRIVE) and its TONE (LOW, HIGH, CUTOFF, LEVEL), every knob on them its own (the
 * background's when SEL held and the ninth white key picked it); then the song's three, every track's; its last the
 * MASTER EQ. Up to 0.22 the song's came first; up to this the track's had SPACE and PITCH, and no DRIVE or HIGH of its
 * own. The EDIT page: the steps, the scene, its last the MIXER */
#define MAXROWS 8
#define FX_TRK_ROW 0                     /* the EFFECTS page's rows from here: the picked track's SENDS, TONE and MOVE */
#define FX_TRK_N 3                       /* (0.27: MOVE the third, PAN, CHOP SPEED, CHOP DEPTH; up to 0.26 two) */
#define FX_MOVE_ROW 2
#define FX_DELAY_ROW 3                   /* then the song's: the delay and the reverb, */
#define FX_RVB_ROW 4                     /* the reverb's kind, SIZE, DAMP and PRE (0.23, RAGA MEOW's), */
#define FX_PA_ROW 5                      /* the wedding PA, */
#define FX_TAPE_ROW 6                    /* the tape */
#define FX_EQ_ROW 7                      /* its last: the MASTER EQ */
#define MIX_ROW 2                        /* the EDIT page's MIXER (its last up to 0.27) */
#define ANS_ROW 3                        /* (0.28) its ANSWER rows after the MIXER: ANSWER, ANSWER MIX, ANSWER VOICES */
static const uint8_t PAGE_ROWS[NPG] = {3, 2, 8, 7, 4, 8, 6};   /* (0.43: SOUND's seventh, VOICES) */
static const uint16_t ROWS[NPG][MAXROWS][4] = {
    [PG_HOME] = {{K_TPITCH, K_TFILT, K_TCHORUS, K_TVOL}, {K_TSEND, K_TRSEND, K_TBASS, K_TSOUND},
                 {P_ORNAMOUNT, P_VIBDEPTH, P_GLIDE, CH(C_ORN)}},
    [PG_SEL] = {{CH(C_MAQAM), CH(C_ROOT), K_QDEPTH, CH(C_PSTEPS)}, {K_NOTE, K_CENTS, CH(C_TOUCH), CH(C_USB)}},
    [PG_FX] = {{K_TSEND, K_TRSEND, K_TCHORUS, K_TDRIVE}, {K_TBASS, K_TMID, K_THIGH, K_TFILT}, {K_TPAN, K_TCSPD, K_TCDEP, K_NONE},
               {P_ECHOTIME, P_ECHOFB, P_ECHO, P_REVERB}, {K_RTYPE, K_RSIZE, K_RDAMP, K_RPRE}, {P_DRIVE, P_CHORUS, P_PA, P_BRIGHT}, {P_WOW, P_AGE, P_HISS, CH(C_DSYNC)},
               {K_EQLOW, K_EQMID, K_EQHIGH, K_NONE}},
    [PG_ENV] = {{CH(C_MODEL), CH(C_PLAY), P_TONE, P_BUZZ}, {P_DETUNE, P_BREATH, P_BODY, CH(C_DOUBLE)},
                {P_ATTACK, P_RELEASE, P_GLIDE, P_TRANSPOSE}, {P_TUNE, P_VELAMT, CH(C_BEND), CH(C_PICK)},
                {CH(C_ARPMODE), CH(C_ARPRATE), CH(C_ARPOCT), P_ARPGATE}, {CH(C_ARPPAT), CH(C_ARPREP), CH(C_ARPSWING), CH(C_ARPLATCH)},
                {CH(C_PLAY), K_PGL, K_NONE, K_NONE}},
                /* (0.43: VOICES, RAGA MEOW 0.47's VOICES row, its VOICES and GLIDE: PLAY and POLY GLIDE. Up to 0.42 six
                 * rows, none with a knob free near PLAY and GLIDE) */
    [PG_LFO] = {{P_VIBRATE, P_VIBDEPTH, P_VIBDELAY, CH(C_ORN)}, {P_ORNSPEED, P_ORNAMOUNT, CH(C_TRILLTO), CH(C_PRESS)},
                {CH(C_DRONE), CH(C_DRONESND), P_DRONE, CH(C_DRONEOCT)}, {CH(C_SCENE), K_SENS, CH(C_USB), CH(C_TOUCH)}},
                /* (0.41: PRESSURE SENS on SETTINGS' K2, up to 0.40 none there) */
    [PG_GLO] = {{P_SWING, P_ACCENT, CH(C_VAR), P_LOOSE}, {CH(C_ADDCLAP), CH(C_ADDRIQ), CH(C_ADDSAGAT), CH(C_ADDKICK)},
                {CH(C_AUTOFILL), CH(C_FILL), K_SECOND, CH(C_SYNC)}, {CH(C_LEFT), CH(C_BASSPLAY), CH(C_BACKING), CH(C_CHORD)},
                {CH(C_LEFTMODEL), CH(C_BASSMODEL), P_BASSTONE, P_BASSDECAY}, {K_DRUM, K_DLEVEL, K_DTUNE, K_DLEN},
                {P_KITTUNE, P_KITDECAY, P_KITTONE, P_BALANCE}, {P_GKICK, P_GDRUM, P_GCLAP, P_GMETAL}},
    [PG_EDIT] = {{K_TRACK, K_TLEN, K_TDRUM, CH(C_PSTEPS)}, {K_FADE, K_TOPCLR, K_LSPD, K_NONE}, {K_TVOL, K_TFX, K_TMUTE, K_TSOLO},
                 {K_ANSWER, K_ARATE, K_ACHANCE, K_AREV}, {K_ADECAY, K_AAMT, K_ACLOUD, K_AMAIN}, {K_AV1, K_AV2, K_AV3, K_ADLY}},
                 /* (0.28: ANSWER, the note cloud, as Joe C.S.'s rack's panel and RAGA MEOW 0.29's rows: its eight, then its
                  * three voices' instruments. 0.42: LOOP SPEED on SCENE's K3, up to 0.41 none there: LENGTH's row, the
                  * one above, has no knob free) */
};
static const char S43_VOICES[] DAB43_RO = "VOICES";   /* (0.43: the SOUND page's seventh row's name) */
static const char *const ROW_NAME[NPG][MAXROWS] = {
    [PG_HOME] = {"TRACK", "MIX", "PLAYING"},
    [PG_SEL] = {"MAQAM", "TUNING"},
    [PG_FX] = {"SENDS", "TONE", "MOVE", "ALL TRACKS DELAY AND REVERB", "ALL TRACKS REVERB", "ALL TRACKS WEDDING PA", "ALL TRACKS TAPE",
               "MASTER EQ"},
    [PG_ENV] = {"INSTRUMENT", "PIPES", "SHAPE", "TUNE AND TOUCH", "ARP", "ARP RHYTHM", S43_VOICES},
    [PG_LFO] = {"VIBRATO", "ORNAMENTS", "DRONE", "SETTINGS"},
    [PG_GLO] = {"FEEL", "ADD", "FILLS", "LEFT HAND", "SOUNDS", "ONE DRUM", "KIT", "DRUM LEVELS"},
    [PG_EDIT] = {"STEPS", "SCENE", "MIXER", "ANSWER", "ANSWER MIX", "ANSWER VOICES"},
};
#define STRIP_ROW (ROWS[PG_HOME][ui.row[PG_HOME] % 3])   /* K1 to K4 on the home page and in the step view: the home
                                          * page's row shown (its first: the picked track's strip, as the MIDImix had
                                          * it up to 0.26: top knob, middle, bottom, fader; 0.27's bottom knob is the
                                          * DRIVE, this row's K3 still the CHORUS) */

/* ------------------------------------------------------------ ready sounds --- */
/* each instrument's own knobs when it is chosen: tone, buzz, pipes apart (cents), breath, body, attack (5 ms steps),
 * release (10 ms steps), glide (5 ms steps), and how it is played */
static const int16_t MODEL_DEF[MD_COUNT][9] = {
    {70, 45, 14, 15, 55, 2, 5, 6, 0},    {85, 60, 6, 10, 75, 3, 6, 8, 0},    {65, 15, 10, 0, 40, 1, 12, 12, 0},
    {60, 10, 4, 15, 50, 12, 15, 14, 0},  {40, 0, 0, 55, 50, 16, 20, 10, 0},  {60, 20, 12, 5, 50, 3, 8, 0, 2},
    {55, 0, 10, 0, 40, 40, 60, 0, 2},    {60, 10, 0, 0, 50, 1, 6, 0, 2},     {75, 35, 0, 20, 50, 1, 150, 0, 2},
    {45, 5, 0, 15, 35, 1, 110, 0, 2},    {85, 10, 0, 10, 60, 1, 90, 0, 2},   {55, 30, 12, 0, 50, 6, 10, 4, 2},
    {70, 20, 8, 0, 50, 1, 8, 10, 0},
};
typedef struct {
    uint8_t id;
    int16_t v;                           /* in the knob's steps */
} pv_t;
typedef struct {                         /* (no drone: the drone is the player's part, kept when the sound changes) */
    const char *name;
    uint8_t model, orn, dbl, pick;
    pv_t par[7];                         /* (the song's effects here, a reverb, a PA, the tape, are kept as the sound was
                                          * made, no longer given: since 0.22 a track's sound never changes them) */
} preset_t;
static const preset_t PRESETS[] = {
    {"MIJWIZ", MD_MIJWIZ, ORN_AUTO, 0, 0, {{P_ORNAMOUNT, 45}, {P_REVERB, 25}}},
    {"MIJWIZ BUZZ", MD_MIJWIZ, ORN_AUTO, 0, 0, {{P_ORNAMOUNT, 60}, {P_BUZZ, 60}, {P_DETUNE, 18}, {P_REVERB, 30}}},
    {"ZURNA", MD_ZURNA, ORN_AUTO, 0, 0, {{P_VIBDEPTH, 30}, {P_ORNAMOUNT, 35}, {P_REVERB, 30}}},
    {"KEY LEAD", MD_LEAD, ORN_AUTO, 0, 0, {{P_ORNAMOUNT, 30}, {P_ECHO, 20}, {P_REVERB, 30}}},
    {"FAST LEAD", MD_LEAD, ORN_AUTO, 0, 0, {{P_ORNAMOUNT, 85}, {P_ORNSPEED, 160}, {P_GLIDE, 4}, {P_TONE, 75}, {P_REVERB, 20}}},
    {"WHISTLE LEAD", MD_NEY, ORN_SCOOP, 0, 0, {{P_BREATH, 5}, {P_VIBDEPTH, 45}, {P_VIBRATE, 62}, {P_GLIDE, 14}, {P_TONE, 55}, {P_REVERB, 35}}},
    {"SQUARE LEAD", MD_SQUARE, ORN_AUTO, 0, 0, {{P_ORNAMOUNT, 40}, {P_ECHO, 25}, {P_REVERB, 20}}},
    {"VIOLIN", MD_VIOLIN, ORN_AUTO, 0, 0, {{P_VIBDEPTH, 40}, {P_ORNAMOUNT, 30}, {P_REVERB, 35}}},
    {"STRINGS", MD_STRINGS, ORN_OFF, 0, 0, {{P_REVERB, 40}, {P_CHORUS, 25}}},
    {"NEY", MD_NEY, ORN_SCOOP, 0, 0, {{P_REVERB, 45}, {P_VIBDEPTH, 15}}},
    {"ACCORDION", MD_ACCORDION, ORN_MORDENT, 0, 0, {{P_VIBDEPTH, 0}, {P_REVERB, 25}}},
    {"ORGAN", MD_ORGAN, ORN_OFF, 0, 0, {{P_VIBDEPTH, 15}, {P_CHORUS, 20}, {P_REVERB, 30}}},
    {"BUZUQ", MD_BUZUQ, ORN_AUTO, 0, 0, {{P_ORNAMOUNT, 25}, {P_REVERB, 25}}},
    {"BUZUQ TREMOLO", MD_BUZUQ, ORN_OFF, 0, 1, {{P_ORNSPEED, 140}, {P_REVERB, 30}}},
    {"SAZ", MD_BUZUQ, ORN_AUTO, 0, 0, {{P_TONE, 90}, {P_BUZZ, 55}, {P_RELEASE, 200}, {P_ORNAMOUNT, 30}, {P_REVERB, 30}}},
    {"OUD", MD_OUD, ORN_AUTO, 0, 0, {{P_ORNAMOUNT, 20}, {P_REVERB, 30}}},
    {"QANUN", MD_QANUN, ORN_OFF, 1, 0, {{P_REVERB, 35}}},
    {"QANUN TREMOLO", MD_QANUN, ORN_OFF, 0, 1, {{P_ORNSPEED, 150}, {P_REVERB, 35}}},
    {"BRASS", MD_BRASS, ORN_OFF, 0, 0, {{P_REVERB, 30}}},
    {"WEDDING ZURNA", MD_ZURNA, ORN_AUTO, 0, 0, {{P_PA, 60}, {P_DRIVE, 25}, {P_REVERB, 40}, {P_ORNAMOUNT, 50}}},
    {"CASSETTE MIJWIZ", MD_MIJWIZ, ORN_AUTO, 0, 0, {{P_WOW, 40}, {P_AGE, 50}, {P_HISS, 25}, {P_ORNAMOUNT, 55}}},
    {"SHAABI LEAD", MD_LEAD, ORN_AUTO, 0, 0, {{P_ECHO, 30}, {P_CHORUS, 30}, {P_PA, 25}, {P_ORNAMOUNT, 50}, {P_BUZZ, 35}}},
};
#define NPRESET ((int)(sizeof PRESETS / sizeof PRESETS[0]))
#define NKEPT 8
#define SOUND_OWN 100                    /* set.sound: 0.. a ready sound, SOUND_OWN + i the kept place i, -1 none */

/* -------------------------------------------------------------- settings --- */
#define SET_MAGIC 0x41424B44u            /* "DKBA" (0.25): DKB9 as it was, then each track's own arpeggio (tarp, ta); a DKB9
                                          * record (0.20 to 0.24) is read whole, the picked track's arpeggio as its one
                                          * arpeggio was, the others off with its settings */
#define SET_MAGIC9 0x39424B44u           /* "DKB9": DABKE's settings record (0.20, the one logic): DKB8 as it was, then the
                                          * one logic's block (xset_t). DKB8 (0.17 to 0.19, each track with a sound of its
                                          * own) is read whole, the block at its starts and each track's REVERB SEND its
                                          * old EFFECT's (it fed the delay and the reverb). DKB7: one sound, its tracks'
                                          * instruments: read and turned into DKB8, each track given the sound it played;
                                          * DKB6: four loops and the drum tracks' steps by drum, read and turned into DKB7
                                          * first; DKB5 had one loop; DKB4 the small arpeggio; DKB3 a step sequence; DKB2
                                          * no mixer, DKB1 no HOME PANEL); another magic loads the starting sound */
#define SET_MAGIC8 0x38424B44u
#define SET_MAGIC7 0x37424B44u
#define SET_MAGIC6 0x36424B44u
#define KEPT_MAGIC 0x324B4B44u           /* "DKK2": DABKE's kept sounds, each with its tracks' sounds (DKK1: without
                                          * them, read and given the sounds the tracks start with) */
#define KEPT_MAGIC1 0x314B4B44u
#define NSK 30                           /* the knobs a sound changes (27 now), packed in P_* order */
typedef struct {                         /* a MY SOUND: a track's sound and the effects as they were (picked on any track:
                                          * the sound alone; the effects kept in it are no longer given back, 0.22; up to
                                          * 0.21 track 1's brought them, as ALL's had). The tracks' sounds then are kept
                                          * too, as 0.16 kept and gave them back: no longer given back */
    int16_t par[NSK];                    /* those knobs, in their own steps */
    uint8_t ch[NSCH];                    /* its choices */
    uint8_t tsnd[DAB_NTRK][2];           /* each track's sound */
} sound_t;
/* Each track's own sound: what a ready sound or a MY SOUND gives a track (a lead sound's: its instrument and its knobs,
 * its vibrato and ornaments, glide, TRANSPOSE, TUNE, PLAY, DOUBLE, PICKING, TRILL TO and BEND RANGE). The effects
 * (the EFFECTS page) are the whole instrument's, as are the tempo, the maqam, the rhythm, the mixer and KEY TOUCH */
#define NTSC 7
static const uint8_t TSC[NTSC] = {C_MODEL, C_PLAY, C_DOUBLE, C_ORN, C_TRILLTO, C_PICK, C_BEND};   /* its choices */
#define NONAME 255
typedef struct {
    int16_t par[DAB_NSK];                /* its knobs, in their own steps (dabke.h DAB_SK's order) */
    uint8_t ch[NTSC];                    /* its choices (TSC's order) */
    uint8_t name;                        /* 0.. a ready sound's, SOUND_OWN + i MY SOUND i + 1; NONAME: its instrument's */
    uint8_t plain;                       /* 1: its tone is its instrument's own, as an instrument alone plays it (a track
                                          * that played a lead instrument beside the sound in 0.16), until a tone knob
                                          * of it turns */
} tsound_t;
typedef struct {
    int16_t par[NSK];
    uint8_t ch[NSCH];
} sound1_t;
typedef struct {
    uint32_t magic;
    uint16_t size;
    uint8_t used[NKEPT];
    sound1_t s[NKEPT];
} kept1_t;
typedef struct {
    uint32_t magic;
    uint16_t size;
    uint8_t used[NKEPT];
    sound_t s[NKEPT];
} kept_t;
#define OWN_BYTES (DAB_RMAX / 4)          /* a lane of your own rhythm: 2 bits a step */
#define SET_NPAR 118                     /* the knobs' places in the record: the engine's P_* as 0.8 to 0.19 had them (118:
                                          * every knob's id is below it; the reverb sends of 0.20 in places the choices
                                          * left empty, and each track's DRIVE and HIGH of 0.23 after them: every record
                                          * before kept 0 there, their start, so a song from before sounds as it did and
                                          * the record's form is the same) */
/* The one logic's block (DKB9, after what DKB8 had): the MIXER's and the MASTER EQ's, what REC froze (for PLAY to bring
 * back, after a power-off too), each track's CHORUS. Its tag is its version: a later one adds from its spare room, and
 * the one before it loads whole */
#define X_TAG 0x32584B44u                /* "DKX2" (0.21): each track's CHORUS, from the spare room */
#define X_TAG1 0x31584B44u               /* "DKX1" (0.20): no CHORUS yet, its spare room nothing: it loads whole, each
                                          * track's CHORUS none */
typedef struct {
    uint32_t tag;
    int8_t eq[3];                        /* the MASTER EQ: LOW, MID, HIGH, dB -24 (OFF) .. +12 */
    uint8_t tfx;                         /* the tracks whose effects are out (the MIXER's FX), a bit each */
    uint8_t bfx, bmute;                  /* the background's (the rhythm's drums): its effects out, its MUTE */
    uint8_t frz;                         /* the tracks REC froze that PLAY brings back, a bit each */
    uint8_t frz_n[DAB_NTRK];             /* their notes (bit 7: the left keys as set, with track 1) */
    uint8_t frz_note[DAB_NTRK][4];
    uint8_t chor[DAB_NTRK];              /* (DKX2, 0.21) each track's CHORUS, percent: the MIDImix's bottom knob */
    uint8_t play23;                      /* (0.23, from the spare room, the tag as it was: 0.22 loads it whole) 1: each
                                          * track's PLAY is its own, whatever its sound; 0, a record from before: the
                                          * tracks without a lead sound go on POLY as it loads, as they played */
    uint8_t rv23;                        /* (0.23, from the spare room: 0.22 loads it whole) 1: the reverb's four below are
                                          * the song's; 0, a record from before: HALL, SIZE 35, DAMP 50, PRE 20 as it loads */
    uint8_t rv[4];                       /* the reverb (RAGA MEOW's): its kind (DAB_RVB_*), SIZE, DAMP (0..100), PRE (ms,
                                          * 0..90) */
    uint8_t rsv[2];                      /* (room for more) */
} xset_t;
typedef struct {
    uint32_t magic;
    uint16_t size;
    int16_t par[SET_NPAR];               /* the knobs, in their own steps */
    uint8_t ch[NCH];                     /* every choice */
    int8_t ntune[12];                    /* each key's tuning, cents */
    uint8_t qdepth, arp;                 /* how flat a quarter flat is (cents); the arpeggio on */
    uint8_t dlv[DAB_NDRUM];              /* each drum: level % */
    uint16_t dtune[DAB_NDRUM], dlen[DAB_NDRUM];   /* tune %, length % */
    char rhy[2][24];                     /* the rhythms by name (the second "": none) */
    uint8_t own_used, own_len[DAB_NOWN], own_div[DAB_NOWN], own_bpm[DAB_NOWN];
    uint8_t own[DAB_NOWN][DAB_NDRUM][OWN_BYTES];
    int8_t oct, sound;
    uint8_t mute;                        /* the mixer's parts muted, a bit each (PART_*) */
    uint8_t track;                       /* the picked track: 0 all, 1 + PART_* */
    uint8_t loop_on;                     /* the loops play with the rhythm */
    uint8_t dedit;                       /* the tracks with steps of their own, a bit each */
    uint8_t tp[DAB_NTRK][DAB_TLANE][DAB_STEPS / 4];   /* their steps, lane by lane, 2 bits a step */
    uint32_t top_mask;                   /* the scene's top: the controls that have one, a bit each (4 a track: effect,
                                          * filter, pitch, volume) */
    int16_t top[4 * DAB_NPART];          /* and their values there */
    uint8_t tsnd[DAB_NTRK][2];           /* each track's sound: its family (SF_*), its number there */
    struct {                             /* each track's loop: its notes are in the pool, track after track */
        uint16_t n, len;
        uint8_t bars, takes, take[DAB_TAKES];
    } lp[DAB_NTRK];
    uint32_t pool[DAB_LOOP_N * 4];
    tsound_t ts[DAB_NTRK];               /* each track's own sound (DKB8; DKB7 ended before it) */
    xset_t x;                            /* the one logic's (DKB9; DKB8 ended before it) */
    /* (DKBA, 0.25; DKB9 ended before it) EACH TRACK ITS OWN ARPEGGIO (one-feel-plan-1201.md B5, as COMBO 0.22): on, a bit
     * each; its ORDER, SPEED, OVER, LENGTH, PATTERN, REPEAT, SWING and LATCH (TA_*, each as its ARP panel's choice or
     * knob has it). set.arp, set.ch's ARP choices and set.par[P_ARPGATE] show the picked track's (arp_view) */
    uint8_t tarp;
    uint8_t ta[DAB_NTRK][8];
} settings_t;
enum { TA_MODE, TA_RATE, TA_OCT, TA_GATE, TA_PAT, TA_REP, TA_SWING, TA_LATCH };
#define SET7_SIZE 3384u                  /* DKB7, as 0.16 kept it: this record without each track's sound */
#define SET8_SIZE ((uint16_t)__builtin_offsetof(settings_t, x))   /* DKB8, as 0.17 to 0.19 kept it */
#define SET9_SIZE ((uint16_t)__builtin_offsetof(settings_t, tarp))   /* DKB9, as 0.20 to 0.24 kept it */
typedef struct {                         /* DKB6, read once and turned into DKB7 */
    uint32_t magic;
    uint16_t size;
    int16_t par[SET_NPAR];
    uint8_t ch[NCH6];
    int8_t ntune[12];
    uint8_t qdepth, arp;
    uint8_t dlv[DAB_NDRUM];
    uint16_t dtune[DAB_NDRUM], dlen[DAB_NDRUM];
    char rhy[2][24];
    uint8_t own_used, own_len[DAB_NOWN], own_div[DAB_NOWN], own_bpm[DAB_NOWN];
    uint8_t own[DAB_NOWN][DAB_NDRUM][OWN_BYTES];
    int8_t oct, sound;
    uint8_t mute, track, loop_on, dedit;
    uint8_t dpat[DAB_NDRUM][DAB_STEPS];
    uint32_t top_mask;
    int16_t top[4 * DAB_NPART];
    struct {
        uint16_t n, len;
        uint8_t bars, takes, take[DAB_TAKES];
        uint32_t ev[DAB_LOOP_N];
    } trk[DAB_NKT];
} settings6_t;
_Static_assert(sizeof(settings_t) <= PLAT_STORE_MAX, "the settings: one store object");
_Static_assert(SET8_SIZE == SET7_SIZE + DAB_NTRK * sizeof(tsound_t), "DKB8: DKB7 as it was, then the tracks' sounds");
_Static_assert(SET8_SIZE == 3704u, "DKB8 as 0.17 to 0.19 kept it");
_Static_assert(SET9_SIZE == SET8_SIZE + sizeof(xset_t), "DKB9: DKB8 as it was, then the one logic's block");
_Static_assert(SET9_SIZE == 3772u, "DKB9 as 0.20 to 0.24 kept it");
_Static_assert(sizeof(settings_t) == PLAT_STORE_MAX, "DKBA: DKB9 as it was, then each track's arpeggio, in one object");
_Static_assert(sizeof(xset_t) == 68u, "the one logic's block as 0.20 kept it (DKX1): DKX2 in the same room");
_Static_assert(P_RSEND_LAST < SET_NPAR && P_ARPGATE < SET_NPAR && P_LOWEQ_LAST < SET_NPAR && P_HIGHEQ_LAST < SET_NPAR &&
               P_MIDEQ_LAST < SET_NPAR,
               "every knob has its place");
_Static_assert(P_COUNT <= K_CH, "the engine's knobs and choices: below the pages' own ids");
_Static_assert(K_CH + NCH <= K_SECOND, "the choices' ids: below the pages' own");
_Static_assert(K_CH + NCH <= K_TPAN, "(0.27) the choices' ids: below MOVE's");
_Static_assert(sizeof(kept_t) <= PLAT_STORE_MAX, "the kept sounds: one store object");
_Static_assert(sizeof(settings6_t) == 3272u, "DKB6 as 0.8 kept it");
_Static_assert(sizeof(kept1_t) == 592u, "DKK1 as 0.8 kept it");
/* What the sequencer added, in a store object of its own beside the settings (which stay DKB7, as 0.9 kept them): each
 * track's LENGTH, its steps 17 to 32, a loop's length as it was played, and the locks */
#define SEQ_MAGIC 0x31534B44u            /* "DKS1" */
typedef struct {
    uint32_t magic;
    uint16_t size;
    uint8_t two;                         /* LENGTH two bars, a bit a track */
    uint8_t dn[DAB_NTRK];                /* his tracks' own steps: how many (0: a bar, as 0.9 had them) */
    uint16_t played[DAB_NTRK];           /* a loop's length as it was played, ticks (0: written step by step) */
    uint8_t tp2[DAB_NTRK][DAB_TLANE][DAB_STEPS / 4];   /* the tracks' steps 17 to 32, lane by lane, 2 bits a step */
    uint32_t lock[DAB_NLOCK];            /* the locks (dabke.h DAB_LK), each in its place; 0: none there */
} seq_t;
_Static_assert(sizeof(seq_t) <= PLAT_STORE_MAX, "the sequencer's part: one store object");
static settings_t set;
static int picked(void);                 /* the picked track (ALL: track 1) */
static int sc_of(int c)                  /* a choice's place in a track's own sound, -1: not one of its */
{
    int k;
    for (k = 0; k < NTSC; k++)
        if (TSC[k] == c)
            return k;
    return -1;
}
static int ed_trk(void)                  /* whose sound the SOUND and ORNAMENTS pages show and change: the picked track's,
                                          * whatever sound is on it (0.23; the owner, 11-25: "If I select track two and
                                          * go to the envelope or LFO it should show track two". Up to 0.22 a track with
                                          * a drum, drone, left hand or bass sound picked showed and changed track 1's) */
{
    return picked();
}
static int lead_trk(void)                /* the lead sound KEEP THE SOUND keeps and the home scene's singer trills with:
                                          * the picked track's when it has one, else track 1's (the pages' up to 0.22) */
{
    int t = picked();
    return set.tsnd[t][0] == SF_LEAD ? t : PART_LEAD;
}
/* (0.27) MOVE (fm1-organ/docs/midimix-move-1201.md, dabke.h): each track's PAN, CHOP SPEED and CHOP DEPTH, kept with
 * the track as its LOW and HIGH are: after the MY SOUNDs in the sequencer's object (OBJ_SEQ: 1936 bytes up to 0.26, 1972
 * now; the settings' object is full, 3840 of its 3840) and as a fourth part of every jam (its head's mv_size; a jam from
 * before has none). Its tag is its version. Not there (a session or a jam from before 0.27), or not readable: every
 * track's PAN at the centre, CHOP DEPTH 0 (off), CHOP SPEED 1/16, so a song from before sounds as it did. Saved as the
 * sequencer's part is (sq_changed); 0.26 put back reads the rest of that object as ever and leaves this out */
#define MV_TAG 0x314D4B44u               /* "DKM1" */
#define MV_SPD0 3                        /* (CHOP SPEED as it starts: 1/16) */
typedef struct {
    uint32_t tag;
    int8_t pan[DAB_NTRK];                /* PAN: -50 (left) .. 0 (the centre) .. 50 (right) */
    uint8_t spd[DAB_NTRK];               /* CHOP SPEED: 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32 */
    uint8_t dep[DAB_NTRK];               /* CHOP DEPTH: 0 (off) .. 100 (silent between the pulses) */
    uint8_t rsv[8];                      /* (room for more: since 0.28 ANSWER's values, their version first: an_get) */
} mv_t;
/* (0.25) the sequencer's part with the kept sounds after it: one object (OBJ_SEQ), so the pool (app.h) has a sector for
 * each jam. The kept sounds no longer change (SAVE keeps the jam now, as COMBO 0.25's KEEP THE JAM: the MY SOUNDs kept
 * before stay, on every track's list) */
typedef struct {
    seq_t s;
    kept_t k;
    mv_t m;                              /* (0.27) */
} seqk_t;
static seqk_t sqk PLAT_POOL;
#define sq (sqk.s)
#define kept (sqk.k)
#define mvs (sqk.m)
#define STORE_SEQ_SIZE ((int)sizeof(seq_t))
_Static_assert(__builtin_offsetof(seqk_t, k) == sizeof(seq_t), "the kept sounds right after the sequencer's part");
_Static_assert(__builtin_offsetof(seqk_t, m) == sizeof(seq_t) + sizeof(kept_t), "(0.27) MOVE right after the kept sounds");
_Static_assert(sizeof(mv_t) == 36u && sizeof(seqk_t) == 1972u && sizeof(seqk_t) <= PLAT_STORE_MAX,
               "(0.27) the sequencer's object: 0.26's 1936 bytes, then MOVE's 36");
_Static_assert(sizeof(seq_t) == 1216u, "the sequencer's part as 0.9 to 0.24 kept it");
#include "store_move.h"
uint8_t jam_buf[PLAT_STORE_MAX] __attribute__((aligned(4)));   /* (0.25) a jam packed (KEEP THE JAM), the store's move,
                                          * and a USB restore's buffer (app.h APP_BACKUP_BUF): filled and used within a
                                          * call, never by the audio side */
static uint8_t jam_buf2[PLAT_STORE_MAX] PLAT_POOL __attribute__((aligned(4)));   /* (L's swap: the other jam) */
static uint8_t store_hold;               /* the move into the pool failed (a flash that refuses): nothing saved this start,
                                          * so nothing can be written over what was not moved */
static uint8_t backup_hold;              /* a USB backup streams: no saving meanwhile (app_backup_hold) */
static int live_obj(void) { return plat_store_size(OBJ_LIVE) > 0 ? OBJ_LIVE : OBJ_SETTINGS; }   /* (where the settings
                                          * are: in the pool, or, the move not done, where 0.24 kept them) */
static uint8_t set_dirty, sq_dirty;      /* changed since the last save (the settings; the sequencer's part) */
static uint32_t set_changed_at;
#define LAZY_SAVE_MS 3000u
#define QUIET_LVL 0.0005f                /* the output silent enough to write the flash (RAGA MEOW's) */

/* ---------------------------------------------------------------- the UI --- */
static struct {
    uint8_t page, save, slot, cur, drum, step;
    uint8_t fresh;                       /* the START FRESH page: SAVE was held as the FM-1 was switched on */
    uint8_t row[NPG];                    /* each page's row shown */
    uint8_t keep_ask, keep_from;         /* KEEP: SAVE on a place in use asked first; the page it was opened from */
    uint16_t solo;                       /* the MIXER's SOLOs: tracks 1..8 (bits 0..7), the background (bit 8); never kept */
    uint8_t fx_bg;                       /* the EFFECTS page's track rows and the MIXER are the background's (SEL held and the
                                          * ninth white key; a track's key: that track's again) */
    uint8_t fx_down, fx_done;            /* FX pressed on its own page: a tap, its next row when let go; held a second, the
                                          * row shown back to its start values */
    uint32_t fx_at;
    uint8_t kept_frozen, run_kept;       /* what PLAY stopped and brings back: the frozen tracks, the rhythm */
    uint8_t seq_trk, seq_was, seq_say;   /* SEQ: its track, its loop then, its tap to be said when let go */
    uint8_t seq_ran;                     /* (its press started the rhythm) */
    uint8_t loop_seen[DAB_NTRK];         /* each track's loop as last said */
    uint8_t mix_layer;                   /* the MIDImix's knobs' layer (SOLO tapped): 0 SOUND, 1 SENDS (BANK LEFT lit), 2
                                          * MOVE (BANK RIGHT lit, 0.27), 3 EQ (both lit); never kept (0.25 and 0.26: 2 EQ
                                          * with BANK RIGHT; up to 0.24 one other layer, EFFECTS) */
    uint8_t solo_was, solo_fresh;        /* the knobs' layer before SOLO's last press; that press not yet followed by a
                                          * MUTE (whose SOLO puts the layer back where it was) */
    uint8_t mix_rel;                     /* a MIDImix button's letting go seen since power-on (note off, or on at velocity
                                          * 0): only then is a REC ARM held a second a clear (one-feel-plan-1201.md A:
                                          * his MIDImix's releases are not known to come) */
    uint8_t ra_down, ra_done;            /* its REC ARMs held, a bit a strip; held a second, their clear done */
    uint8_t ra_slp;                      /* (0.39) the REC ARMs whose press lets a frozen track go with the clear still to
                                          * come: the cloud's lock on it asleep till then (held a second: back with the
                                          * notes; let go before: it ends), a bit a strip */
    uint8_t ra_frz[8], ra_n[8], ra_note[8][4];   /* each one's track before its press: frozen (2: PLAY's stop kept it), its
                                          * held notes (to take the press back when the clear comes) */
    uint32_t ra_at[8];
    uint8_t strip_trk;                   /* the MIDImix's strip touched last (its track), for BANK */
    uint32_t strip_seq, pick_seq, touch_seq;   /* (which came later: that strip, or a track picked on the FM-1) */
    uint8_t mix_lvl;                     /* the MIDImix's master fader, 0..100 (live, never kept) */
    uint8_t frz_seen;                    /* the frozen tracks as last seen */
    uint8_t kept_arp;                    /* the tracks whose latched arpeggio PLAY stopped (their sets kept in the engine,
                                          * DAB_ARPX_STOP), a bit each (0.25: each track its own) */
    int8_t r0, r1;                       /* the rhythms by index (r1 -1: none) */
    uint32_t keys, btn;
    uint16_t keynote[NKEYS];             /* a held key's manual and note (0x8000 | manual << 7 | note), 0 none (0x1000 |
                                          * manual << 7 | note: its press let that held note go, nothing to let go) */
    uint8_t vel[NKEYS];
    char msg[48];                        /* (44 letters at most) */
    uint32_t msg_until;
    uint32_t ver, drawn_ver, anim_at;    /* what is shown changed: a redraw */
    uint32_t sig;                        /* the engine's state as last shown */
    uint32_t loop_ver, steps_ver;        /* the loops and the tracks' steps as last kept */

    uint8_t arp_held, arp_used, arp_row, arp_shown;   /* ARP held (used as a shift: no on/off), its row, its panel up */
    uint32_t arp_at;
#define ARP_LOOK_MS 400u                 /* ARP held this long: its panel, and let go after that no on or off (RAGA
                                          * MEOW's 0.4 s; LOGIC.md "Held: its page") */
    uint8_t master, master_was;          /* the scene fader: the MIDImix's master fader or FADE, 0..127 (as last moved) */
    uint8_t fade, fade_own;              /* FADE, 0..100 (fade_own: it moved last, not the MIDImix's) */
    uint8_t scene_dirty;                 /* the scene's controls to send again */
    /* a MIDImix strip's control moved: said ("TRACK 6: VOLUME 70") once it is plain that it moved alone (a SEND ALL
     * moves them all: nothing said), then its value as it goes on moving. cc_ctl: the control last moved (its CC + 1),
     * cc_n: how many different ones since cc_win_at, cc_live: this one is being said, its track, knob and value */
    uint8_t cc_ctl, cc_n, cc_live, cc_strip, cc_pid;
    int32_t cc_val;
    uint32_t cc_win_at, cc_at, spage_until;   /* (spage_until: when OCT+ asked for a second bar; 0: not waiting) */
    uint8_t sel_down, sel_used;          /* SEL held on the home page (a white key picked a track with it: no tap) */
    uint32_t top_said, seq_at, rec_at, mrec_at, play_at, edit_at, mix_resend;   /* (said, pressed, held, all lights
                                                                                 * again at) */
    uint8_t seq_down, seq_done;
    uint8_t play_down, play_done, edit_done;   /* (PLAY held: a fill, not a stop; EDIT held in step mode: the locks) */
    int8_t rec_was;                      /* the track recording as last seen */
    uint32_t lit_keys, dim_keys, mid_keys;   /* (the FM-1's key lights as last sent) */
    uint8_t tdrum[DAB_NTRK];             /* each track's lane the keys played last (a drum sound on it) */
    uint8_t edit_held, edit_used;        /* EDIT held; it did something while it was (no HOLD when let go) */
    /* the sequencer: step mode, the page of steps shown, the track picked last (1 + it; 0: none yet); the white keys
     * down as steps (a bit each, by white key), those a key or a knob was used with (no tap when let go), each one's
     * step and when it went down; the step held now (its white key, -1 none; its step), the notes given to it in this
     * hold, "cannot be locked" said in it */
    uint8_t seq, spage, last_trk, sstep, snotes, lock_said, lk_feed;
    uint8_t an_feed;                     /* (0.28) ANSWER to the engine once it has taken push_all's (app_frame): the queue
                                          * has little room at a start */
    int8_t skey;
    uint16_t wdown, wused, m_trig, m_lock;   /* (the page's steps where something begins, where a lock is: for the
                                              * keys' lights, worked out once a frame) */
    uint8_t wstep[16];
    uint32_t wat[16], lock_full_at, full_seen, lk_sig, seq_sig, pick_at;
    /* the note or chord last played on each track (the keys pressed since none of its keys was down) */
    uint8_t lastn[DAB_NTRK][4], nlast[DAB_NTRK];
    uint8_t press_sent, press_trk;       /* the keys' pressure as sent last, and the tracks it was on */
    uint8_t raw_peak, cnt_peak;          /* (the readout: the most any key read, and the most counted, since it was read) */
    uint8_t last_drone, last_orn, last_dbl;
    uint32_t beat_count, beat_at, notes_seen, bar_seen, fill_at;
    uint32_t hits_seen[DAB_NDRUM], hit_at[DAB_NDRUM];
    float level, lead;
    uint32_t last_draw;
    uint32_t mix_leds, mix_sent, mix_force;   /* the MIDImix's LEDs: MUTE bits 0..7, REC ARM 8..15, BANK 16, 17, SOLO 18 */
    uint8_t mix_seen, mix_all;
    uint8_t usb_host, usb_nomidi;
    uint32_t usb_since, touched_at, full_at;
    uint32_t head_sig, list_sig[4];      /* the home panel's moving parts as last drawn: the metronome, the list's lines */
    uint32_t list_at;                    /* (0.37) the list's lines drawn alone last */
    uint8_t loop_off_seen, frz_drawn;    /* the loops SEQ stopped, the frozen tracks, as last drawn */
} ui;
static float t_now;                      /* (seconds and milliseconds now, a frame's) */
static uint32_t ms_now;


/* MIDI in, from the render: the keys straight to the engine, the rest through a ring to the main loop */
static volatile int8_t midi_pick = -1;    /* the picked track, for the notes in (-1: all) */
static volatile uint16_t midi_held[128];  /* a note in: 0x8000 | manual << 7 (4 bits) | the note it sounds, bit 14 from
                                           * TRS */
#define MIX_RING 256u                    /* a power of two: a two-handed sweep while the screen is being sent */
static volatile uint32_t mix_ring[MIX_RING];
static volatile uint32_t mix_w, mix_r;
static volatile uint8_t usb_lost_req;
static uint8_t boot_ui;                  /* app_init ran: the next first screen is a start's (SAVE held: START FRESH) */
static volatile uint8_t hush;            /* starting fresh: the render gives silence and leaves the engine alone */

/* ----------------------------------------------------------------- helpers --- */
/* (0.41) The helpers 0.41's own code calls (dabke.h DAB41_CODE: placed after all of 0.40's), written into it as 0.40's
 * code has them written in already. The FM-1's compiler never writes a function into one placed in another section
 * unless told to: called instead, each would be made a function of its own among 0.40's, and move all after it */
#define DAB41_INL __attribute__((always_inline))
static void text_cat(char *d, const char *s) DAB41_INL;
static void changed(void) DAB41_INL;
static int lk_ok(int id) DAB41_INL;
static int lk_has(int t, int id) DAB41_INL;
static int picked(void) DAB41_INL;
static int step_held(void) DAB41_INL;
static void clip_set(int32_t x, int32_t y, int32_t w, int32_t h) DAB41_INL;
static void clip_all(void) DAB41_INL;
static int in_strip(int32_t y0, int32_t y1) DAB41_INL;
static int32_t ri(float v) DAB41_INL;
static void glass(float cx, float y, float fill, float h) DAB41_INL;
static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static int up_char(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

static int name_same(const char *a, const char *b)   /* letters' case aside */
{
    while (*a && up_char((uint8_t)*a) == up_char((uint8_t)*b))
        a++, b++;
    return up_char((uint8_t)*a) == up_char((uint8_t)*b);
}

static void changed(void)                /* a setting: shown again, saved a moment later */
{
    set_dirty = 1;
    set_changed_at = plat_ms();
    ui.ver++;
}
static void sq_changed(void)             /* the sequencer's part (a LENGTH, a step beyond the first bar, a lock): the same */
{
    if (!sq_dirty)
        sq_dirty = 1;
    set_changed_at = plat_ms();
    ui.ver++;
}

static int left_is_lower(void) { return set.ch[C_LEFT] != 0; }

static float par_value(int id)           /* in the knob's own unit */
{
    return (float)(set.par[id] * (int32_t)PAR[id].step) * 0.01f;
}

static float par_norm(int id)
{
    const par_t *p = &PAR[id];
    return p->hi > p->lo ? (float)(set.par[id] - p->lo) / (float)(p->hi - p->lo) : 0.0f;
}

/* the scene: the 32 controls of the MIDImix's strips (4 a strip: the top knob's effect, the middle knob's filter, the
 * bottom knob's own, the fader's volume) each have a value as set and, once moved with the scene fader at its top, a
 * top value; the scene fader (the MIDImix's master, or FADE on the effects page) goes between them */
#define MASTER_TOP 124u                  /* the scene fader from here up: its top (its last 3 %: FADE 97 and up) */
static int ctl_id(int c)
{
    int t = (c >> 2) & 7, k = c & 3;
    return k == 0 ? P_SEND + t : k == 1 ? P_FILTER + t : k == 2 ? P_PITCH + t : PART_PAR[t];
}
static int ctl_of(int id)                /* the scene's control a knob is, -1 none (the maqam and its root: none) */
{
    int c;
    if (id >= K_CH)
        return -1;
    for (c = 0; c < 4 * DAB_NPART; c++)
        if (ctl_id(c) == id)
            return c;
    return -1;
}
static int32_t par_eff(int id)           /* a knob as it sounds: as set, or towards its top as the scene fader goes up */
{
    int c = ctl_of(id);
    int32_t v = set.par[id];
    if (c >= 0 && (set.top_mask >> c & 1u) && ui.master) {
        int32_t d = (int32_t)set.top[c] - v;
        v += (d * (int32_t)ui.master + (d >= 0 ? 63 : -63)) / 127;
    }
    return v;
}
static const float PAR_SC[3] = {0.01f, 1.0f, 0.001f};
static float par_eng(int id, int32_t steps) { return (float)(steps * (int32_t)PAR[id].step) * 0.01f * PAR_SC[PAR[id].scale]; }
static int picked(void);
static void par_send(int id)             /* a knob's normal value (a track muted: dabke_mute, its volume left as it is). One
                                          * of a sound's: the sound the pages show (ed_trk). ARP LENGTH: the picked track's
                                          * arpeggio's (0.25) */
{
    if (id == P_ARPGATE) {
        set.ta[picked()][TA_GATE] = (uint8_t)set.par[id];
        dabke_arp(picked(), DAB_ARPX_GATE, par_eng(id, set.par[id]));
    } else if (DAB_SK(id) >= 0)
        dabke_tpar(ed_trk(), id, par_eng(id, set.par[id]));
    else
        dabke_par(id, par_eng(id, par_eff(id)));
}

static void set_par(int id, int32_t steps)   /* (one of a sound's knobs: the sound the pages show, ed_trk's) */
{
    int k = DAB_SK(id);
    if (!IS_KNOB(id))
        return;
    steps = clamp(steps, PAR[id].lo, PAR[id].hi);
    if (steps == set.par[id])
        return;
    set.par[id] = (int16_t)steps;
    par_send(id);
    if (k >= 0) {
        tsound_t *o = &set.ts[ed_trk()];
        o->par[k] = (int16_t)steps;
        if (o->plain && k <= DAB_SK(P_RELEASE)) {   /* (a tone knob turned: its tone is its knobs' from now) */
            o->plain = 0;
            dabke_tpar(ed_trk(), DAB_PLAIN, 0.0f);
        }
    }
    changed();
}

static void par_text_at(int id, int32_t steps, char *b)   /* a knob at a value: "6.1 HZ", "320 MS", "1.5 S", "45"; a
                                                            * track's pitch "+1 1/4" */
{
    int32_t v = steps * (int32_t)PAR[id].step, a = v < 0 ? -v : v;
    char t[12];
    b[0] = 0;
    if (PAR[id].unit == U_QT) {
        static const char *const FR[4] = {"", " 1/4", " 1/2", " 3/4"};
        int q = (int)steps, aq = q < 0 ? -q : q;
        if (!q) {
            text_cat(b, "0");
            return;
        }
        text_cat(b, q > 0 ? "+" : "-");
        if (aq >= 4) {
            int_text(aq / 4, t);
            text_cat(b, t);
            text_cat(b, FR[aq % 4]);
        } else
            text_cat(b, FR[aq % 4] + 1);
        return;
    }
    if (v < 0)
        text_cat(b, "-");
    if (PAR[id].unit == U_MS && a >= 100000) {   /* a second or more: in seconds */
        int_text(a / 100000, t);
        text_cat(b, t);
        t[0] = '.';
        t[1] = (char)('0' + (a / 10000) % 10);
        t[2] = 0;
        text_cat(b, t);
        text_cat(b, " S");
        return;
    }
    int_text(a / 100, t);
    text_cat(b, t);
    if (PAR[id].step < 100u) {
        int dec = PAR[id].step < 10u ? 2 : 1;
        int32_t f = a % 100;
        t[0] = '.';
        t[1] = (char)('0' + f / 10);
        t[2] = dec == 2 ? (char)('0' + f % 10) : 0;
        t[3] = 0;
        text_cat(b, t);
    }
    text_cat(b, UNIT[PAR[id].unit]);
}

/* ------------------------------------------------------------------- locks --- */
/* A lock (dabke.h DAB_LK): a step of a track holds a knob at a value. Each has a place in the table, the same place on
 * the audio side (dabke_lock), so the engine's "the lock that holds this knob now" (its place) is one of these. A
 * step's sound (DAB_LK_SOUND, no knob) is a lock like the others: on a drum sound's track, that step's hits play
 * another drum sound. It is marked, named, taken back and kept as they are. */
static float lk_unit(int id)             /* a step of a knob, in the engine's units (a step's sound: none) */
{
    return id == DAB_LK_SOUND ? 0.0f : (float)PAR[id].step * 0.01f * PAR_SC[PAR[id].scale];
}
static int lk_ok(int id) { return id >= 0 && id < DAB_NLK && IS_KNOB(id) && id != P_TEMPO; }   /* a knob a lock can hold */
static int lk_find(int t, int step, int id)   /* the place of that lock, -1: none */
{
    int i;
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = sq.lock[i];
        if (l && DAB_LK_STEP(l) == step && DAB_LK_TRK(l) == t && DAB_LK_ID(l) == id)
            return i;
    }
    return -1;
}
static int lk_count(int t, int step)     /* the locks on a step of a track (step < 0: on the whole track) */
{
    int i, n = 0;
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = sq.lock[i];
        if (l && DAB_LK_TRK(l) == t && (step < 0 || DAB_LK_STEP(l) == step))
            n++;
    }
    return n;
}
static int lk_has(int t, int id)         /* track t has a lock of that knob somewhere */
{
    int i;
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = sq.lock[i];
        if (l && DAB_LK_TRK(l) == t && DAB_LK_ID(l) == id)
            return 1;
    }
    return 0;
}
static void lk_put(int i, uint32_t l)    /* a lock in its place, here and on the audio side */
{
    sq.lock[i] = l;
    dabke_lock(i, l, l ? lk_unit(DAB_LK_ID(l)) : 0.0f);
    sq_changed();
}
static int lk_set(int t, int step, int id, int32_t v, int take)   /* a lock made, or its value changed. 0: no room */
{
    int i = lk_find(t, step, id);
    if ((!lk_ok(id) && id != DAB_LK_SOUND) || step < 0 || step > 127)
        return 1;
    v = id == DAB_LK_SOUND ? clamp(v, 0, 63) : clamp(v, PAR[id].lo, PAR[id].hi);
    if (i < 0) {
        for (i = 0; i < DAB_NLOCK && sq.lock[i]; i++)
            ;
        if (i == DAB_NLOCK)
            return 0;
    } else {
        if (DAB_LK_VAL(sq.lock[i]) == v)
            return 1;
        take = DAB_LK_TAKE(sq.lock[i]);      /* (it stays its take's) */
    }
    lk_put(i, DAB_LK(t, step, id, v, take));
    return 1;
}
static int lk_clear(int t, int step, int take)   /* locks gone: a step's (step >= 0), or a track's (take > 0: those
                                                  * recorded in that take or after; t < 0: every track's). How many */
{
    int i, n = 0;
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = sq.lock[i];
        if (l && (t < 0 || DAB_LK_TRK(l) == t) && (step < 0 || DAB_LK_STEP(l) == step) && (take <= 0 || DAB_LK_TAKE(l) >= take)) {
            sq.lock[i] = 0;
            if (step >= 0)
                dabke_lock(i, 0, 0.0f);
            n++;
        }
    }
    if (n) {
        if (step < 0)
            dabke_lock_clear(t, take);   /* (a whole track's: one message, the same places) */
        sq_changed();
    }
    return n;
}
static void lk_sounds_drop(int t)        /* track t's sound locks gone (a note sound on it now: a step's sound is a drum's) */
{
    int i;
    for (i = 0; i < DAB_NLOCK; i++)
        if (sq.lock[i] && DAB_LK_TRK(sq.lock[i]) == t && DAB_LK_ID(sq.lock[i]) == DAB_LK_SOUND)
            lk_put(i, 0);
}
static int32_t lk_now(int id, int *held) /* a knob as it sounds now: a lock's value while one holds it, else its own */
{
    int i = id >= 0 && id < DAB_NLK ? dabke_status()->lk_at[DAB_LKK(ed_trk(), id)] : 0;   /* (a sound's knob: the
                                              * one the pages show) */
    uint32_t l = i ? sq.lock[(i - 1) % DAB_NLOCK] : 0;
    if (held)
        *held = l && DAB_LK_ID(l) == id;
    return l && DAB_LK_ID(l) == id ? DAB_LK_VAL(l) : par_eff(id);
}

static void drum_send(int k)
{
    dabke_drum(k, (float)set.dlv[k] * 0.01f, (float)set.dtune[k] * 0.01f, (float)set.dlen[k] * 0.01f);
}

/* ------------------------------------------------------------------- maqam --- */
static void maqam_send(void)             /* every key's tuning, the maqam's tonic and keys, to the engine */
{
    int pc;
    for (pc = 0; pc < 12; pc++)
        dabke_ntune(pc, set.ntune[pc]);
    dabke_par(P_ROOT, (float)set.ch[C_ROOT]);
    dabke_par(P_SCALE, (float)dabke_maqam_scale(set.ch[C_MAQAM], set.ch[C_ROOT]));
}

static void maqam_apply(void)            /* the maqam on its root: each key a quarter flat or as it is */
{
    int pc;
    for (pc = 0; pc < 12; pc++)
        set.ntune[pc] = (int8_t)dabke_maqam_detune(set.ch[C_MAQAM], set.ch[C_ROOT], pc, set.qdepth);
    maqam_send();
    changed();
}

static int maqam_as_set(void)            /* 1: the keys are tuned as the maqam has them */
{
    int pc;
    for (pc = 0; pc < 12; pc++)
        if (set.ntune[pc] != dabke_maqam_detune(set.ch[C_MAQAM], set.ch[C_ROOT], pc, set.qdepth))
            return 0;
    return 1;
}

static void note_cents(int pc, int32_t cents)
{
    pc = ((pc % 12) + 12) % 12;
    set.ntune[pc] = (int8_t)clamp(cents, -100, 100);
    dabke_ntune(pc, set.ntune[pc]);
    changed();
}

static void say_note_tuning(int pc);
static void note_flip(int pc)            /* a key a quarter tone flat, or back */
{
    pc = ((pc % 12) + 12) % 12;
    note_cents(pc, set.ntune[pc] ? 0 : -(int)set.qdepth);
    say_note_tuning(pc);
}

static void maqam_name(char *b, int with_root)   /* "BAYATI ON D" */
{
    const char *n = dabke_maqam_name(set.ch[C_MAQAM]);
    int i = 0;
    for (; *n && i < 20; n++)
        b[i++] = (char)up_char((uint8_t)*n);
    b[i] = 0;
    if (with_root) {
        text_cat(b, " ON ");
        text_cat(b, NOTE_NAME[set.ch[C_ROOT] % 12]);
        if (with_root == 2 && set.ntune[set.ch[C_ROOT] % 12] < 0)   /* (Sikah, Huzam, Iraq: in words) */
            text_cat(b, " HALF FLAT");
    }
}

/* --------------------------------------------------------------- choices --- */
static void left_send(void)
{
    dabke_acc(set.ch[C_LEFT] == 2);
    dabke_style(set.ch[C_BACKING], set.ch[C_BASSPLAY]);
}

static int same_text(const char *a, const char *b)   /* (the device has no strcmp) */
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
#define TOUCH_ON() (set.ch[C_TOUCH] != 0 || set.ch[C_PRESS] != 0)   /* the keys are sensed for the velocity or for the pressure */
static inline __attribute__((always_inline)) int sens_get(void)   /* (0.41) PRESSURE SENS, -5 .. +5: kept as its step
                                          * from +2 in set.x.rsv[0], 0 in every record before, so a song or a jam from
                                          * before has RAGA MEOW's +2 */
{
    int v = 2 + (int8_t)set.x.rsv[0];
    return v < -5 ? -5 : v > 5 ? 5 : v;
}
static int ta_of(int c)                 /* (0.25) an ARP choice's place in a track's arpeggio (TA_*), -1: not one */
{
    return c == C_ARPMODE ? TA_MODE : c == C_ARPRATE ? TA_RATE : c == C_ARPOCT ? TA_OCT : c == C_ARPPAT ? TA_PAT
           : c == C_ARPREP ? TA_REP : c == C_ARPSWING ? TA_SWING : c == C_ARPLATCH ? TA_LATCH : -1;
}
static float ch_engine(int c, int v);
static void arp_send_one(int t, int k)   /* (0.25) one of track t's arpeggio's settings (TA_*) to the engine */
{
    static const uint8_t TC[8] = {C_ARPMODE, C_ARPRATE, C_ARPOCT, 0, C_ARPPAT, C_ARPREP, C_ARPSWING, C_ARPLATCH};
    static const uint8_t TX_[8] = {DAB_ARPX_MODE, DAB_ARPX_RATE, DAB_ARPX_OCT, DAB_ARPX_GATE, DAB_ARPX_PAT, DAB_ARPX_REP,
                                   DAB_ARPX_SWING, DAB_ARPX_LATCH};
    const uint8_t *a = set.ta[t & 7];
    k &= 7;
    dabke_arp(t, TX_[k], k == TA_GATE ? (float)a[TA_GATE] * 0.05f : ch_engine(TC[k], a[k]));
}
static void arp_send(int t)              /* (0.25) track t's arpeggio, all of it, to the engine: its settings, then on */
{
    int k;
    for (k = 0; k < 8; k++)
        arp_send_one(t, k);
    dabke_arp(t, DAB_ARPX_ON, (float)(set.tarp >> (t & 7) & 1u));
}
static void arp_view(int t)              /* (0.25) the ARP panel's choices and LENGTH, and set.arp: track t's arpeggio's.
                                          * Nothing is sent */
{
    const uint8_t *a = set.ta[t & 7];
    set.ch[C_ARPMODE] = a[TA_MODE]; set.ch[C_ARPRATE] = a[TA_RATE]; set.ch[C_ARPOCT] = a[TA_OCT];
    set.par[P_ARPGATE] = a[TA_GATE]; set.ch[C_ARPPAT] = a[TA_PAT]; set.ch[C_ARPREP] = a[TA_REP];
    set.ch[C_ARPSWING] = a[TA_SWING]; set.ch[C_ARPLATCH] = a[TA_LATCH];
    set.arp = (uint8_t)(set.tarp >> (t & 7) & 1u);
}
static DAB41_CODE void touch_on41(int on)   /* (0.41) the keys sensed or not (touch_on), and PRESSURE SENS with them, as
                                          * RAGA MEOW's touch_set: choice_send's, TOUCH or PRESSURE set */
{
    touch_on(on);
    touch_sens(sens_get());
}
static void choice_send(int c)          /* (one of a sound's: the sound the pages show, ed_trk's; one of the ARP panel's:
                                          * the picked track's arpeggio's, 0.25) */
{
    if (ta_of(c) >= 0) {
        set.ta[picked()][ta_of(c)] = set.ch[c];
        arp_send_one(picked(), ta_of(c));
    } else if (sc_of(c) >= 0)
        dabke_tpar(ed_trk(), CHOICE[c].eng, ch_engine(c, set.ch[c]));
    else if (CHOICE[c].eng != NOENG)
        dabke_par(CHOICE[c].eng, ch_engine(c, set.ch[c]));
    else if (c == C_SYNC)
        dabke_sync(set.ch[c]);
    else if (c == C_LEFT || c == C_BACKING || c == C_BASSPLAY)
        left_send();
    else if (c == C_TOUCH)
        touch_on41(TOUCH_ON());
    if (c == C_PRESS)
        touch_on41(TOUCH_ON());
}

static void model_defaults(int m)        /* an instrument chosen (the pages' sound's): its own knobs */
{
    static const uint8_t ID[8] = {P_TONE, P_BUZZ, P_DETUNE, P_BREATH, P_BODY, P_ATTACK, P_RELEASE, P_GLIDE};
    tsound_t *o = &set.ts[ed_trk()];
    int i;
    for (i = 0; i < 8; i++)
        set_par(ID[i], MODEL_DEF[m][i]);
    set.ch[C_PLAY] = o->ch[sc_of(C_PLAY)] = (uint8_t)MODEL_DEF[m][8];
    choice_send(C_PLAY);
    if (o->plain) {                      /* (its knobs' tone, as 0.16 gave the sound's instrument) */
        o->plain = 0;
        dabke_tpar(ed_trk(), DAB_PLAIN, 0.0f);
    }
}

/* ---- each track's sound: a family's (SF_*) and its number there; the family a track starts with is its own ---- */
static const uint8_t HOME_CH[DAB_NTRK] = {C_MODEL, C_DRONESND, C_LEFTMODEL, C_BASSMODEL, C_KICKV, C_DARBV, C_CLAPV, C_RIQV};
static const char *const FAM_NAME[SF_N] = {"LEAD", "DRONE", "LEFT HAND", "BASS", "KICK", "DARBUKA", "CLAPS", "RIQ"};
static const char *const *const FAM_LIST[SF_N] = {MODEL_NAME, N_DSND, MODEL_NAME, N_BASSM, N_KICKV, N_DARBV, N_CLAPV, N_RIQV};
static int fam_size(int f) { return dabke_family_size(f); }
static int trk_drum(int t) { return SF_DRUM(set.tsnd[t & 7][0]); }   /* a drum sound on track t */
static int name_shared(int f, int x)     /* another family has a sound of that name */
{
    const char *a = FAM_LIST[f][x];
    int g, y;
    for (g = 0; g < SF_N; g++)
        if (g != f && FAM_LIST[g] != FAM_LIST[f])
            for (y = 0; y < fam_size(g); y++)
                if (same_text(a, FAM_LIST[g][y]))
                    return 1;
    return f == SF_LEAD || f == SF_LEFT;  /* (the lead's and the left hand's share all their names) */
}
static void sound_label(int f, int x, char *b)   /* its own name, its family in front where two share it */
{
    b[0] = 0;
    if (f < 0 || f >= SF_N)
        return;
    x = x < 0 || x >= fam_size(f) ? 0 : x;
    if (name_shared(f, x)) {
        text_cat(b, FAM_NAME[f]);
        text_cat(b, " ");
    }
    text_cat(b, FAM_LIST[f][x]);
}
static void tsnd_send(int t) { dabke_track_sound(t, set.tsnd[t][0], set.tsnd[t][1]); }
static void move_send(int t)             /* (0.27) track t's MOVE to the engine (dabke.h) */
{
    t &= 7;
    dabke_move(t, (float)mvs.pan[t] * 0.02f, mvs.spd[t], (float)mvs.dep[t] * 0.01f);
}
static void move_send_all(void)          /* (0.27) every track's, in one message */
{
    float p[DAB_NTRK], d[DAB_NTRK];
    int t;
    for (t = 0; t < DAB_NTRK; t++) {
        p[t] = (float)mvs.pan[t] * 0.02f;
        d[t] = (float)mvs.dep[t] * 0.01f;
    }
    dabke_moves(p, mvs.spd, d);
}
static void chorus_send(int t) { dabke_chorus(t & 7, (float)set.x.chor[t & 7] * 0.01f); }   /* (its CHORUS: a drum sound's
                                          * and one whose effects are out, the engine leaves out) */
static void ts_send(int t);
static void view_load(void);
static void solo_send(void);
static void eq_send(void);
static void play_poly(int t) { set.ts[t & 7].ch[sc_of(C_PLAY)] = 2; }   /* track t's PLAY: POLY (not sent) */
static void tsnd_put(int t, int f, int x)   /* track t's sound now (its own family's number kept as its choice too). A
                                             * lead instrument other than its own sound's: that instrument's own tone
                                             * in it, its name the instrument's (the rest of its sound as it is). A
                                             * drone, left hand or bass sound coming on it from another family: its
                                             * PLAY on POLY, as those sounds played up to 0.22 (0.23) */
{
    int was = set.tsnd[t][0];
    x = clamp(x, 0, fam_size(f) - 1);
    set.tsnd[t][0] = (uint8_t)f;
    set.tsnd[t][1] = (uint8_t)x;
    if (f != SF_LEAD && !SF_DRUM(f) && f != was) {   /* (sent before the sound: its held notes come back as POLY) */
        play_poly(t);
        dabke_tpar(t, P_PLAY, ch_engine(C_PLAY, 2));
    }
    if (f == SF_LEAD && set.ts[t].ch[0] != x) {
        static const uint8_t ID[7] = {P_TONE, P_BUZZ, P_DETUNE, P_BREATH, P_BODY, P_ATTACK, P_RELEASE};
        tsound_t *o = &set.ts[t];
        int i;
        for (i = 0; i < 7; i++)
            o->par[DAB_SK(ID[i])] = MODEL_DEF[x][i];
        o->ch[0] = (uint8_t)x;
        o->plain = 1;
        o->name = NONAME;
        ts_send(t);
    }
    tsnd_send(t);
    solo_send();                             /* (a drum sound or not: the background's MUTE, SOLO and FX are its or not) */
    view_load();                             /* (the pages: the sound they show now, ed_trk's) */
    if (!SF_DRUM(f))
        lk_sounds_drop(t);
    changed();
}

static void set_choice(int c, int v)     /* (one of a sound's choices: the sound the pages show, ed_trk's) */
{
    int n = ch_count(c), t;
    v = clamp(v, 0, n - 1);
    if (c == C_MODEL) {                  /* INSTRUMENT: the instrument of the picked track's lead sound (ed_trk), its own
                                          * knobs with it; its name is the instrument's. (A drum, drone, left hand or bass
                                          * sound picked: its own family's sounds, instr_step) */
        int was;
        t = ed_trk();
        was = set.ts[t].ch[0];
        if (set.tsnd[t][0] != SF_LEAD || set.tsnd[t][1] != v)
            tsnd_put(t, SF_LEAD, v);
        if (was == v)
            return;
        set.ch[c] = set.ts[t].ch[0] = (uint8_t)v;
        set.ts[t].name = NONAME;
        choice_send(c);
        model_defaults(v);
        changed();
        return;
    }
    for (t = 0; t < DAB_NTRK; t++)       /* a track's own family's choice (its page knob): that sound on its track */
        if (HOME_CH[t] == c && (set.tsnd[t][0] != t || set.tsnd[t][1] != v))
            tsnd_put(t, t, v);
    if (set.ch[c] == v)
        return;
    set.ch[c] = (uint8_t)v;
    if (sc_of(c) >= 0)
        set.ts[ed_trk()].ch[sc_of(c)] = (uint8_t)v;
    choice_send(c);
    if (c == C_MAQAM) {
        set.ch[C_ROOT] = (uint8_t)dabke_maqam_root(v);
        maqam_apply();
    } else if (c == C_ROOT)
        maqam_apply();
    changed();
}

/* --------------------------------------------------------------- rhythms --- */
static int rhythm_total(void) { return dabke_rhythm_count() + DAB_NOWN; }
static int rhythm_valid(int i)
{
    int n = dabke_rhythm_count();
    return i >= 0 && (i < n || (i < n + DAB_NOWN && (set.own_used >> (i - n) & 1u)));
}
static void rhythm_name_copy(char *d, int i)
{
    int n = dabke_rhythm_count(), k;
    if (i >= n && i < n + DAB_NOWN) {
        d[0] = 0;
        text_cat(d, "MINE ");
        d[5] = (char)('1' + i - n);
        d[6] = 0;
        return;
    }
    {
        const char *s = i >= 0 ? dabke_rhythm_name(i) : "";
        for (k = 0; k < 23 && s[k]; k++)
            d[k] = s[k];
        d[k] = 0;
    }
}
static int rhythm_find(const char *name)
{
    int i, n = rhythm_total();
    char t[24];
    for (i = 0; name[0] && i < n; i++) {
        if (!rhythm_valid(i))
            continue;
        rhythm_name_copy(t, i);
        if (name_same(t, name))
            return i;
    }
    return -1;
}
static int rhythm_bpm(int i)
{
    int n = dabke_rhythm_count();
    return i < n ? dabke_rhythm_bpm(i) : set.own_bpm[(i - n) % DAB_NOWN] ? set.own_bpm[(i - n) % DAB_NOWN] + 40 : 120;
}

/* the leading and the added rhythm; the tempo goes to the leader's unless the rhythm runs */
static void set_rhythms(int r0, int r1, int retempo)
{
    uint8_t list[2];
    if (!rhythm_valid(r0))
        r0 = 0;
    if (r1 == r0 || !rhythm_valid(r1))
        r1 = -1;
    ui.r0 = (int8_t)r0;
    ui.r1 = (int8_t)r1;
    rhythm_name_copy(set.rhy[0], r0);
    if (r1 >= 0)
        rhythm_name_copy(set.rhy[1], r1);
    else
        set.rhy[1][0] = 0;
    list[0] = (uint8_t)r0;
    list[1] = (uint8_t)(r1 < 0 ? 0 : r1);
    dabke_rhythms(list, r1 < 0 ? 1 : 2);
    if (retempo && !dabke_status()->running)
        set_par(P_TEMPO, rhythm_bpm(r0));
    changed();
}

/* your own rhythms: 2 bits a step */
static int own_get(int s, int lane, int step)
{
    return set.own[s][lane][step >> 2] >> ((step & 3) * 2) & 3;
}
static void own_send(int s)
{
    static uint8_t g[DAB_NDRUM * DAB_RMAX];
    int k, i;
    for (k = 0; k < DAB_NDRUM; k++)
        for (i = 0; i < DAB_RMAX; i++)
            g[k * DAB_RMAX + i] = (uint8_t)own_get(s, k, i);
    dabke_own(s, g, set.own_len[s] ? set.own_len[s] : 16, set.own_div[s] ? set.own_div[s] : 4, 120);
}

/* what the steps page shows: the leading rhythm, step by step */
static uint8_t gview[DAB_NLANE][DAB_RMAX];
static int gview_len = 16, gview_div = 4, gview_of = -2;
static void grid_view(void)
{
    int n = dabke_rhythm_count(), k, i;
    if (ui.r0 < n)
        dabke_rhythm_grid(ui.r0, gview, &gview_len, &gview_div);
    else {
        int s = ui.r0 - n;
        gview_len = set.own_len[s];
        gview_div = set.own_div[s];
        for (k = 0; k < DAB_NDRUM; k++)
            for (i = 0; i < DAB_RMAX; i++)
                gview[k][i] = (uint8_t)own_get(s, k, i);
    }
    gview_of = ui.r0;
}

static void say(const char *s);

/* ------------------------------------------------------------ the sequencer --- */
/* What a track plays, as the screens, the keys' lights and the taps see it. A step is the leading rhythm's step. A note
 * sound with a loop: its notes by the step they begin in, as many steps as its loop is long. A drum sound: his steps,
 * or the rhythm's own for its track (tracks 5 to 8). The automatic bass line and backing (tracks 4 and 3, the left
 * keys on BASS): the rhythm's, until he writes something there. */
static const uint8_t HOME_DRUM[DAB_NDRUM] = {5, 5, 5, 5, 5, 5, 7, 5, 7, 4, 6, 6, 7};   /* each drum's own track */
static int step_q(void)                  /* a step, in a loop's ticks */
{
    if (gview_of != ui.r0)
        grid_view();
    return DAB_TPB / (gview_div >= 2 && gview_div <= 4 ? gview_div : 4);
}
static int trk_loop(int t) { return !trk_drum(t) && dabke_status()->trk_len[t & 7] != 0; }   /* a note sound playing its loop */
static int trk_his(int t)                /* track t is his: something he played or wrote is on it */
{
    const dabke_status_t *s = dabke_status();
    return trk_drum(t) ? s->dedit >> t & 1 : s->trk_len[t & 7] != 0;
}
static int trk_rhythm(int t)             /* the rhythm drives track t while it is not his */
{
    if (trk_drum(t))
        return t >= PART_KICK;
    return set.ch[C_LEFT] == 2 && (t == PART_LEFT || t == PART_BASS);
}
static int trk_nsteps(int t)             /* its steps: its loop's, or its own on the rhythm's clock (a bar's or two) */
{
    const dabke_status_t *s = dabke_status();
    int q = step_q(), n = trk_loop(t) ? (s->trk_len[t] + q - 1) / q : s->tn[t];
    return n < 1 ? 1 : n;
}
static int page_steps(void)              /* the steps a page shows: a bar's, sixteen at most */
{
    int p = dabke_status()->page;
    return p < 1 ? 16 : p > 16 ? 16 : p;
}
static int trk_pages(int t) { return (trk_nsteps(t) + page_steps() - 1) / page_steps(); }
static int step_trig(int t, int st)      /* something of track t begins on its step st: 0 nothing, 1 his, 2 the rhythm's */
{
    const dabke_status_t *s = dabke_status();
    int i, r;
    if (trk_loop(t)) {
        int q = step_q(), p0 = st * q;
        for (i = 0; i < s->trk_n[t] && i < DAB_LOOP_N; i++) {
            int p = (int)DAB_EV_POS(s->trk_ev[t][i]);
            if (p >= p0 && p < p0 + q && p < s->trk_len[t])
                return 1;
        }
        return 0;
    }
    if (gview_of != ui.r0)
        grid_view();
    r = st % (gview_len < 1 ? 1 : gview_len);
    if (trk_drum(t)) {
        if (s->dedit >> t & 1u) {
            if (st >= DAB_TSTEPS)
                return 0;
            for (i = 0; i < DAB_TLANE; i++)
                if (s->tpat[t][i][st >> 2] >> ((st & 3) * 2) & 3u)
                    return 1;
            return 0;
        }
        for (i = 0; i < DAB_NDRUM; i++)
            if (HOME_DRUM[i] == t && gview[i][r])
                return 2;
        return 0;
    }
    if (set.ch[C_LEFT] != 2)
        return 0;
    if (t == PART_BASS)
        return set.ch[C_BASSPLAY] <= 2 ? (gview[DAB_LBASS][r] ? 2 : 0) : set.ch[C_BASSPLAY] == 3 && r % gview_div == 0 ? 2 : 0;
    if (t == PART_LEFT)
        return set.ch[C_BACKING] == 0 ? (gview[DAB_LCHORD][r] == 1 ? 2 : 0) : set.ch[C_BACKING] == 2 && (gview_div != 4 || !(r & 1)) ? 2 : 0;
    return 0;
}
static int step_lane(int t, int st, int lane)   /* a drum sound's step, one lane: 0 none, 1 soft, 2 a hit, 3 accented */
{
    const dabke_status_t *s = dabke_status();
    int g = set.tsnd[t & 7][0] - SF_KICK, k = 0, i;
    if (s->dedit >> t & 1u)
        return st < DAB_TSTEPS ? s->tpat[t][lane][st >> 2] >> ((st & 3) * 2) & 3 : 0;
    if (t < PART_KICK || g < 0)
        return 0;
    if (gview_of != ui.r0)
        grid_view();
    for (i = 0; i < DAB_NDRUM; i++)      /* (the rhythm's own: its track's drums in their order, a lane each) */
        if (HOME_DRUM[i] == t && k++ == lane)
            return gview[i][st % (gview_len < 1 ? 1 : gview_len)];
    return 0;
}

/* ------------------------------------------------------------------ sounds --- */
/* A whole sound (sound_t: a MY SOUND, a ready sound, 0.16's one sound) is a track's sound and the effects. Each track
 * has its own sound (set.ts): the SOUND and ORNAMENTS pages show the picked track's, whatever sound is on it (ed_trk,
 * 0.23; up to 0.22 track 1's with a track without a lead sound picked), in set.par and set.ch as every page reads them,
 * and what they change goes to that track alone. A ready sound or a MY SOUND picked is that track's sound alone, on
 * track 1 too: the song's effects never change with it (0.22, as RAGA MEOW's instrument; up to 0.21 track 1's brought
 * its delay, reverb, drive, chorus, PA, brightness and tape with it, as ALL's had). Every other track keeps its own
 * sound */
#define SOUND_KNOB(i) (IS_KNOB(i) && !PAR[i].keep)
static int16_t *sk_slot(sound_t *o, int id)  /* where knob id is in a sound (0: not one of its knobs) */
{
    int i, k = 0;
    for (i = 0; i < P_COUNT && k < NSK; i++)
        if (SOUND_KNOB(i)) {
            if (i == id)
                return &o->par[k];
            k++;
        }
    return 0;
}
static int sk_id(int k)                  /* a track's sound's knob k (dabke.h DAB_SK's order): which knob */
{
    return k <= DAB_SK(P_ORNAMOUNT) ? P_TONE + k : k == DAB_SK(P_TRANSPOSE) ? P_TRANSPOSE : P_TUNE;
}
static void whole_take(sound_t *o)       /* the sound as the pages have it (the picked track's) and the effects */
{
    int i, k = 0;
    memset(o, 0, sizeof *o);
    for (i = 0; i < P_COUNT && k < NSK; i++)
        if (SOUND_KNOB(i))
            o->par[k++] = set.par[i];
    for (i = 0; i < NSCH; i++)
        o->ch[i] = set.ch[i];
    memcpy(o->tsnd, set.tsnd, sizeof o->tsnd);
}
static void ts_from(tsound_t *d, sound_t *o)   /* a track's own sound: a whole sound's */
{
    int k;
    for (k = 0; k < DAB_NSK; k++)
        d->par[k] = (int16_t)clamp(*sk_slot(o, sk_id(k)), PAR[sk_id(k)].lo, PAR[sk_id(k)].hi);
    for (k = 0; k < NTSC; k++)
        d->ch[k] = (uint8_t)clamp(o->ch[TSC[k]], 0, CHOICE[TSC[k]].n - 1);
    d->plain = 0;
}
static void ts_send(int t)               /* track t's own sound, all of it, to the engine */
{
    const tsound_t *o = &set.ts[t];
    int k;
    for (k = 0; k < DAB_NSK; k++)
        dabke_tpar(t, sk_id(k), par_eng(sk_id(k), o->par[k]));
    for (k = 0; k < NTSC; k++)
        dabke_tpar(t, CHOICE[TSC[k]].eng, ch_engine(TSC[k], o->ch[k]));
    tpar43(t, DAB_PLAIN, (float)o->plain);   /* (0.43: tpar43, its POLY GLIDE after it) */
}
static void view_of(int t)               /* the pages' sound knobs and choices (set.par, set.ch): track t's own sound.
                                          * Nothing is sent */
{
    const tsound_t *o = &set.ts[t & 7];
    int k;
    for (k = 0; k < DAB_NSK; k++)
        set.par[sk_id(k)] = o->par[k];
    for (k = 0; k < NTSC; k++)
        set.ch[TSC[k]] = o->ch[k];
}
static void arp_view(int t);
static void view_load(void)              /* the pages: the picked track's sound (ed_trk), and its arpeggio (0.25) */
{
    view_of(ed_trk());
    arp_view(picked());
}

/* a whole sound given to track t: its own sound that sound's (and its instrument on it), named. The effects kept in it
 * stay where they are, as every other track's sound does */
static void sound_put(int t, sound_t *o, int name)
{
    ts_from(&set.ts[t], o);
    set.ts[t].name = (uint8_t)name;
    ts_send(t);
    if (set.tsnd[t][0] != SF_LEAD || set.tsnd[t][1] != set.ts[t].ch[0])
        tsnd_put(t, SF_LEAD, set.ts[t].ch[0]);
    else                                 /* (a track's sound changed: what it played stops, as for any other sound) */
        dabke_track_sound(t, SF_LEAD, set.ts[t].ch[0] + DAB_AGAIN);
    view_load();
    changed();
}

static void preset_make(int k, sound_t *o)   /* ready sound k, whole */
{
    const preset_t *p = &PRESETS[k % NPRESET];
    static const uint8_t ID[8] = {P_TONE, P_BUZZ, P_DETUNE, P_BREATH, P_BODY, P_ATTACK, P_RELEASE, P_GLIDE};
    int i, n = 0;
    for (i = 0; i < P_COUNT && n < NSK; i++)
        if (SOUND_KNOB(i))
            o->par[n++] = PAR[i].start;
    for (i = 0; i < NSCH; i++)
        o->ch[i] = CHOICE[i].start;
    for (i = 0; i < 8; i++)
        *sk_slot(o, ID[i]) = MODEL_DEF[p->model][i];
    o->ch[C_MODEL] = p->model;
    memcpy(o->tsnd, set.tsnd, sizeof o->tsnd);   /* (the tracks as they are; the first: the lead, this instrument) */
    o->tsnd[PART_LEAD][0] = SF_LEAD;
    o->tsnd[PART_LEAD][1] = p->model;
    o->ch[C_PLAY] = (uint8_t)MODEL_DEF[p->model][8];
    o->ch[C_ORN] = p->orn;
    o->ch[C_DOUBLE] = p->dbl;
    o->ch[C_PICK] = p->pick;
    for (i = 0; i < 7 && p->par[i].id; i++) {
        int16_t *q = sk_slot(o, p->par[i].id);
        if (q)
            *q = p->par[i].v;
    }
}
static void preset_give(int k)           /* ready sound k on track 1 (the first start) */
{
    static sound_t o;
    preset_make(k, &o);
    sound_put(PART_LEAD, &o, k);
}

static int sound_count(void)             /* the sounds a lead sound can be: the ready ones, then the MY SOUNDs kept */
{
    int i, n = NPRESET;
    for (i = 0; i < NKEPT; i++)
        n += kept.used[i] != 0;
    return n;
}
static int lead_pos(int t)               /* track t's own sound among them (no name: its instrument's first ready one) */
{
    int nm = set.ts[t].name, i, n = NPRESET;
    if (nm < NPRESET)
        return nm;
    if (nm >= SOUND_OWN && nm < SOUND_OWN + NKEPT && kept.used[nm - SOUND_OWN]) {
        for (i = 0; i < nm - SOUND_OWN; i++)
            n += kept.used[i] != 0;
        return n;
    }
    for (i = 0; i < NPRESET; i++)
        if (PRESETS[i].model == set.ts[t].ch[0])
            return i;
    return 0;
}
static void lead_give(int t, int pos)    /* the pos-th of them on track t */
{
    static sound_t o;
    int i;
    if (pos < NPRESET) {
        preset_make(pos, &o);
        sound_put(t, &o, pos);
        return;
    }
    pos -= NPRESET;
    for (i = 0; i < NKEPT; i++)
        if (kept.used[i] && pos-- == 0) {
            sound_put(t, &kept.s[i], SOUND_OWN + i);
            return;
        }
}
static int tname(int t)                  /* track t's own sound's name: 0.. a ready sound, SOUND_OWN + i, -1 none */
{
    int nm = set.ts[t & 7].name;
    return nm < NPRESET || (nm >= SOUND_OWN && nm < SOUND_OWN + NKEPT) ? nm : -1;
}
static void lead_name(int t, char *b)    /* its name: a ready sound's, "MY SOUND 2", or its instrument's */
{
    int nm = tname(t);
    b[0] = 0;
    if (nm >= 0 && nm < NPRESET)
        text_cat(b, PRESETS[nm].name);
    else if (nm >= SOUND_OWN) {
        char d[4] = {(char)('1' + nm - SOUND_OWN), 0};
        text_cat(b, "MY SOUND ");
        text_cat(b, d);
    } else
        text_cat(b, MODEL_NAME[set.ts[t & 7].ch[0] % MD_COUNT]);
}
static void sound_name(char *b) { lead_name(PART_LEAD, b); }   /* (track 1's: what the home page names with ALL) */

/* 0.16's one sound (DKB7, DKB6 read: in set.par and set.ch, its name in set.sound) to each track, so that every track
 * sounds as it did: a lead instrument beside the sound's own its instrument's own tone, with the sound's vibrato,
 * ornaments, glide and the rest (as 0.16 played it); every other track the sound itself (track 1's: what the drone, the
 * left hand and the bass line follow) */
static void ts_from16(void)
{
    static sound_t o;
    static const uint8_t ID[7] = {P_TONE, P_BUZZ, P_DETUNE, P_BREATH, P_BODY, P_ATTACK, P_RELEASE};
    int t, i, nm = set.sound;
    whole_take(&o);
    for (t = 0; t < DAB_NTRK; t++) {
        tsound_t *d = &set.ts[t];
        ts_from(d, &o);
        d->name = (uint8_t)(nm >= 0 && (nm < NPRESET || (nm >= SOUND_OWN && nm < SOUND_OWN + NKEPT)) ? nm : NONAME);
        if (set.tsnd[t][0] == SF_LEAD && set.tsnd[t][1] != d->ch[0]) {
            int m = set.tsnd[t][1] % MD_COUNT;
            for (i = 0; i < 7; i++)
                d->par[DAB_SK(ID[i])] = MODEL_DEF[m][i];
            d->ch[0] = (uint8_t)m;
            d->plain = 1;
            d->name = NONAME;
        }
    }
}

/* ------------------------------------------------------------------- saving --- */
static void rv_own(void);
static void rv_send(void);
static void ta_start(int t)              /* (0.25) track t's arpeggio as a new song's: off, its settings as the ARP panel's
                                          * choices and LENGTH start */
{
    uint8_t *a = set.ta[t & 7];
    a[TA_MODE] = CHOICE[C_ARPMODE].start; a[TA_RATE] = CHOICE[C_ARPRATE].start; a[TA_OCT] = CHOICE[C_ARPOCT].start;
    a[TA_GATE] = (uint8_t)PAR[P_ARPGATE].start; a[TA_PAT] = CHOICE[C_ARPPAT].start; a[TA_REP] = CHOICE[C_ARPREP].start;
    a[TA_SWING] = CHOICE[C_ARPSWING].start; a[TA_LATCH] = CHOICE[C_ARPLATCH].start;
    set.tarp &= (uint8_t)~(1u << (t & 7));
}
static int picked(void);
static void ta_from_globals(void)        /* (a record from before 0.25: its one arpeggio) every track's settings its, the
                                          * picked track's on as it was (the keys it played), the others off */
{
    int t;
    for (t = 0; t < DAB_NTRK; t++) {
        uint8_t *a = set.ta[t];
        a[TA_MODE] = set.ch[C_ARPMODE]; a[TA_RATE] = set.ch[C_ARPRATE]; a[TA_OCT] = set.ch[C_ARPOCT];
        a[TA_GATE] = (uint8_t)clamp(set.par[P_ARPGATE], PAR[P_ARPGATE].lo, PAR[P_ARPGATE].hi);
        a[TA_PAT] = set.ch[C_ARPPAT]; a[TA_REP] = set.ch[C_ARPREP]; a[TA_SWING] = set.ch[C_ARPSWING];
        a[TA_LATCH] = set.ch[C_ARPLATCH];
    }
    set.tarp = set.arp ? (uint8_t)(1u << picked()) : 0u;
}
static void ta_sane(void)                /* (a value out of its range: that track's arpeggio at its start) */
{
    int t;
    for (t = 0; t < DAB_NTRK; t++) {
        const uint8_t *a = set.ta[t];
        if (a[TA_MODE] >= CHOICE[C_ARPMODE].n || a[TA_RATE] >= CHOICE[C_ARPRATE].n || a[TA_OCT] >= CHOICE[C_ARPOCT].n ||
            a[TA_GATE] < PAR[P_ARPGATE].lo || a[TA_GATE] > PAR[P_ARPGATE].hi || a[TA_PAT] >= CHOICE[C_ARPPAT].n ||
            a[TA_REP] >= CHOICE[C_ARPREP].n || a[TA_SWING] >= CHOICE[C_ARPSWING].n || a[TA_LATCH] > 1u)
            ta_start(t);
    }
}
static void settings_defaults(void)
{
    int i;
    memset(&set, 0, sizeof set);
    set.magic = SET_MAGIC;
    set.size = (uint16_t)sizeof set;
    set.x.tag = X_TAG;
    rv_own();
    set.track = 1;
    for (i = 0; i < SET_NPAR; i++)
        set.par[i] = IS_KNOB(i) ? PAR[i].start : 0;
    for (i = 0; i < NCH; i++)
        set.ch[i] = CHOICE[i].start;
    set.qdepth = 50;
    for (i = 0; i < 12; i++)
        set.ntune[i] = (int8_t)dabke_maqam_detune(set.ch[C_MAQAM], set.ch[C_ROOT], i, set.qdepth);
    for (i = 0; i < DAB_NDRUM; i++) {
        set.dlv[i] = 100;
        set.dtune[i] = 100;
        set.dlen[i] = 100;
    }
    for (i = 0; i < DAB_NOWN; i++) {
        set.own_len[i] = 16;
        set.own_div[i] = 4;
    }
    rhythm_name_copy(set.rhy[0], 0);         /* Dabke Syria */
    set.sound = 0;
    set.loop_on = 1;                         /* (no longer used: the loops play whenever the rhythm runs) */
    for (i = 0; i < DAB_NTRK; i++) {         /* each track its own family's sound; its own lead sound the first ready one
                                              * (a track without a lead sound on POLY, as up to 0.22: 0.23) */
        static sound_t o;
        set.tsnd[i][0] = (uint8_t)i;
        set.tsnd[i][1] = set.ch[HOME_CH[i]];
        preset_make(0, &o);
        ts_from(&set.ts[i], &o);
        set.ts[i].name = 0;
        if (set.tsnd[i][0] != SF_LEAD)
            play_poly(i);
    }
    set.x.play23 = 1;
    for (i = 0; i < DAB_NTRK; i++)           /* (each track's arpeggio, off: 0.25) */
        ta_start(i);
}
static void tp_put(int t, int j, int s, int v)   /* a step of a track's lane, 2 bits */
{
    uint8_t *b = &set.tp[t][j][s >> 2];
    int sh = (s & 3) * 2;
    *b = (uint8_t)((*b & ~(3 << sh)) | (v & 3) << sh);
}
static int tp_get(int t, int j, int s) { return set.tp[t][j][s >> 2] >> ((s & 3) * 2) & 3; }
static int loop_from(int t)              /* where track t's notes begin in the pool */
{
    int i, a = 0;
    for (i = 0; i < t; i++)
        a += set.lp[i].n;
    return a;
}
/* DKB6 read: its four loops into the pool, its drum tracks' steps (by drum) into lanes, its bottom knobs' tops gone (they
 * were the instrument's, now each track's pitch), its pitches (semitones) into quarter tones */
static int settings_from6(void)
{
    static settings6_t o;
    int i, t, j, k, a = 0;
    if (plat_store_load((uint32_t)live_obj(), &o, sizeof o) != (int)sizeof o || o.magic != SET_MAGIC6 || o.size != sizeof o)
        return 0;
    settings_defaults();
    memcpy(set.par, o.par, sizeof set.par);
    memcpy(set.ch, o.ch, sizeof o.ch);
    memcpy(set.ntune, o.ntune, sizeof set.ntune);
    set.qdepth = o.qdepth; set.arp = o.arp;
    memcpy(set.dlv, o.dlv, sizeof set.dlv);
    memcpy(set.dtune, o.dtune, sizeof set.dtune);
    memcpy(set.dlen, o.dlen, sizeof set.dlen);
    memcpy(set.rhy, o.rhy, sizeof set.rhy);
    set.own_used = o.own_used;
    memcpy(set.own_len, o.own_len, sizeof set.own_len);
    memcpy(set.own_div, o.own_div, sizeof set.own_div);
    memcpy(set.own_bpm, o.own_bpm, sizeof set.own_bpm);
    memcpy(set.own, o.own, sizeof set.own);
    set.oct = o.oct; set.sound = o.sound; set.mute = o.mute; set.track = o.track; set.loop_on = o.loop_on;
    for (i = 0; i < DAB_NPART; i++)
        set.par[P_PITCH + i] = (int16_t)clamp(o.par[P_PITCH + i] * 4, -48, 48);
    set.top_mask = o.top_mask & ~0x44444444u;
    memcpy(set.top, o.top, sizeof set.top);
    for (i = 0; i < DAB_NTRK; i++) {
        set.tsnd[i][0] = (uint8_t)i;
        set.tsnd[i][1] = set.ch[HOME_CH[i]];
    }
    for (t = 0; t < DAB_NKT; t++) {      /* the loops, in the pool */
        int n = o.trk[t].n > DAB_LOOP_N ? DAB_LOOP_N : o.trk[t].n;
        set.lp[t].n = (uint16_t)n; set.lp[t].len = o.trk[t].len; set.lp[t].bars = o.trk[t].bars;
        set.lp[t].takes = o.trk[t].takes > DAB_TAKES ? DAB_TAKES : o.trk[t].takes;
        memcpy(set.lp[t].take, o.trk[t].take, sizeof set.lp[t].take);
        memcpy(&set.pool[a], o.trk[t].ev, (uint32_t)n * 4u);
        a += n;
    }
    for (t = PART_KICK; t < DAB_NTRK; t++)   /* the drum tracks' steps, by lane */
        if (o.dedit >> (t - PART_KICK) & 1u) {
            set.dedit |= (uint8_t)(1u << t);
            for (k = 0, j = 0; k < DAB_NDRUM; k++) {
                static const uint8_t DRP[DAB_NDRUM] = {5, 5, 5, 5, 5, 5, 7, 5, 7, 4, 6, 6, 7};
                static const int8_t LANE[DAB_NDRUM] = {0, 1, 2, 3, 4, 5, 0, 6, 1, 0, 0, 1, 2};
                int s2;
                if (DRP[k] != t)
                    continue;
                for (s2 = 0; s2 < DAB_STEPS; s2++)
                    tp_put(t, LANE[k], s2, o.dpat[k][s2]);
                j++;
            }
        }
    set.ch[C_PSTEPS] = 0;
    return 1;
}

static void play_own(void)               /* a record from before 0.23 (play23 0): the tracks without a lead sound on POLY,
                                          * as they played up to 0.22 (their PLAY was no one's: the pages changed track
                                          * 1's), their own from now. Nothing written for it */
{
    int t;
    if (set.x.play23)
        return;
    for (t = 0; t < DAB_NTRK; t++)
        if (set.tsnd[t][0] != SF_LEAD)
            play_poly(t);
    set.x.play23 = 1;
}
static const uint8_t RV_START[4] = {DAB_RVB_HALL, 35, 50, 20};   /* the reverb as it starts: RAGA MEOW's HALL, its SIZE
                                          * 35 (RAGA MEOW's 55 rings 2.9 s): DABKE's hall up to 0.22, as long and as
                                          * loud within half a dB on a lead note at its MIX 60, so a song from before
                                          * sounds as it did */
static const uint8_t RV_MAX[4] = {DAB_NRVB - 1, 100, 100, 90};
static void rv_own(void)                 /* a record from before 0.23 (rv23 0), or a value out of its range: the reverb
                                          * at its start. Nothing written for it */
{
    int i;
    for (i = 0; i < 4; i++)
        if (!set.x.rv23 || set.x.rv[i] > RV_MAX[i])
            set.x.rv[i] = RV_START[i];
    set.x.rv23 = 1;
}
static void x_start(void)                /* a record from before the one logic (DKB8 or older): its block at its starts,
                                          * each track's REVERB SEND its EFFECT's (that one send fed the delay and the
                                          * reverb), ALL picked: track 1 (it plays the keys as ALL did), each track's
                                          * DRIVE and HIGH none. Nothing else moves */
{
    int t;
    memset(&set.x, 0, sizeof set.x);
    set.x.tag = X_TAG;
    for (t = 0; t < DAB_NPART; t++) {
        set.par[P_RSEND + t] = set.par[P_SEND + t];
        set.par[P_TDRIVE + t] = set.par[P_HIGHEQ + t] = 0;   /* (each track's DRIVE and HIGH, 0.23: none, as it played) */
    }
    if (!set.track)
        set.track = 1;
    play_own();
    rv_own();
}
static void ts_sane(void)                /* each track's own sound, as it can be (a value out of its range: in it) */
{
    int t, k;
    for (t = 0; t < DAB_NTRK; t++) {
        tsound_t *o = &set.ts[t];
        for (k = 0; k < DAB_NSK; k++)
            o->par[k] = (int16_t)clamp(o->par[k], PAR[sk_id(k)].lo, PAR[sk_id(k)].hi);
        for (k = 0; k < NTSC; k++)
            o->ch[k] = (uint8_t)clamp(o->ch[k], 0, CHOICE[TSC[k]].n - 1);
        if (set.tsnd[t][0] == SF_LEAD)       /* (a lead sound: its instrument the track's) */
            o->ch[0] = set.tsnd[t][1];
        if (tname(t) < 0)
            o->name = NONAME;
        o->plain = o->plain ? 1 : 0;
    }
}
static int settings_sane(void)
{
    int i, total = 0;
    if (set.magic != SET_MAGIC || set.size != sizeof set || set.oct < -3 || set.oct > 3 || set.track > DAB_NPART ||
        set.loop_on > 1u || set.qdepth < 20 || set.qdepth > 80 || set.arp > 1)
        return 0;
    if (set.ch[C_TOUCH] > 1)                 /* (a record from 0.14 or before, KEY TOUCH on its third choice, VEL+PRESS:
                                              * it reads VELOCITY, and the pressure is PRESSURE's alone) */
        set.ch[C_TOUCH] = 1;
    if (set.x.tag == X_TAG1) {               /* (0.20's block, DKX1: whole as it was, each track's CHORUS none; the record
                                              * is DKX2 once something changes) */
        memset(set.x.chor, 0, sizeof set.x.chor);
        set.x.tag = X_TAG;
    }
    if (set.x.tag != X_TAG)                  /* (the one logic's block: a value out of its range, at its start) */
        x_start();
    play_own();
    rv_own();
    for (i = 0; i < 3; i++)
        if (set.x.eq[i] < -24 || set.x.eq[i] > 12)
            set.x.eq[i] = 0;
    set.x.bfx = set.x.bfx ? 1 : 0;
    set.x.bmute = set.x.bmute ? 1 : 0;
    for (i = 0; i < DAB_NTRK; i++) {
        if (set.x.frz_n[i] > 4) {
            set.x.frz_n[i] = 0;
            set.x.frz &= (uint8_t)~(1u << i);
        }
        if (set.x.chor[i] > 100u)
            set.x.chor[i] = 0;
    }
    if (!set.track)                          /* (ALL, before the one logic: track 1, which plays the keys as ALL did) */
        set.track = 1;
    for (i = 0; i < DAB_NTRK; i++) {
        int j;
        if (set.lp[i].n > DAB_LOOP_N || set.lp[i].bars > DAB_LOOP_BARS || set.lp[i].takes > DAB_TAKES ||
            set.lp[i].len > 2047u || set.tsnd[i][0] >= SF_N || set.tsnd[i][1] >= fam_size(set.tsnd[i][0]))
            return 0;
        for (j = 0; j < set.lp[i].takes; j++)
            if (set.lp[i].take[j] > set.lp[i].n)
                return 0;
        total += set.lp[i].n;
    }
    if (total > DAB_LOOP_N * 4)
        return 0;
    for (i = 0; i < 4 * DAB_NPART; i++)
        if ((set.top_mask >> i & 1u) && IS_KNOB(ctl_id(i)) && (set.top[i] < PAR[ctl_id(i)].lo || set.top[i] > PAR[ctl_id(i)].hi))
            return 0;
    for (i = 0; i < SET_NPAR; i++)
        if (IS_KNOB(i) && (set.par[i] < PAR[i].lo || set.par[i] > PAR[i].hi))
            return 0;
    for (i = 0; i < NCH; i++)
        if (set.ch[i] >= ch_count(i))
            return 0;
    for (i = 0; i < 12; i++)
        if (set.ntune[i] < -100 || set.ntune[i] > 100)
            return 0;
    for (i = 0; i < DAB_NDRUM; i++)
        if (set.dlv[i] > 100u || set.dtune[i] < 25u || set.dtune[i] > 400u || set.dlen[i] < 20u || set.dlen[i] > 500u)
            return 0;
    for (i = 0; i < DAB_NOWN; i++)
        if (set.own_len[i] < 2u || set.own_len[i] > DAB_RMAX || set.own_div[i] < 2u || set.own_div[i] > 4u)
            return 0;
    ts_sane();
    ta_sane();
    return 1;
}

static int save_settings(void)           /* the settings, and the sequencer's part if it changed: each its own object (0.25:
                                          * the settings in OBJ_LIVE, the sequencer's part with the kept sounds after it) */
{
    int bad = 0;
    if (store_hold || backup_hold)           /* (the move failed, or a backup streams: not now) */
        return -1;
    if (sq_dirty) {
        if (plat_store_save(OBJ_SEQ, &sqk, sizeof sqk) == 0)
            sq_dirty = 0;
        else
            bad = 1;
    }
    if (set_dirty) {
        if (plat_store_save(OBJ_LIVE, &set, sizeof set) == 0)
            set_dirty = 0;
        else
            bad = 1;
    }
    if (bad) {
        set_changed_at = plat_ms();          /* not saved: tried again a minute later */
        if (set_dirty)
            set_dirty = 2;
        if (sq_dirty)
            sq_dirty = 2;
        return -1;
    }
    return 0;
}
static int seq_got;                      /* (the sequencer's object's length as loaded: the kept sounds after its part) */
static void seq_sane(void);
static void an_defaults(void);
static void an_sane(void);
static void mv_defaults(void)            /* (0.27) MOVE at its start: every track's PAN at the centre, no CHOP (DEPTH 0), its
                                          * SPEED 1/16; (0.28) ANSWER, in its spare room, at its starts (OFF) */
{
    int t;
    memset(&mvs, 0, sizeof mvs);
    mvs.tag = MV_TAG;
    for (t = 0; t < DAB_NTRK; t++)
        mvs.spd[t] = MV_SPD0;
    an_defaults();
}
static void mv_sane(void)                /* (0.27) MOVE as loaded (or a jam's): another tag, at its start; a value out of its
                                          * range, at its start; (0.28) ANSWER's in its spare room the same (an_sane) */
{
    int t;
    if (mvs.tag != MV_TAG) {
        mv_defaults();
        return;
    }
    for (t = 0; t < DAB_NTRK; t++) {
        if (mvs.pan[t] < -50 || mvs.pan[t] > 50)
            mvs.pan[t] = 0;
        if (mvs.spd[t] >= DAB_CHOPS)
            mvs.spd[t] = MV_SPD0;
        if (mvs.dep[t] > 100u)
            mvs.dep[t] = 0;
    }
    an_sane();
}
static void seq_load(void)               /* the sequencer's part from the flash; none there (a 0.9 flash): nothing yet, each
                                          * track a bar long. A lock that makes no sense is dropped, the rest kept. (0.25)
                                          * The kept sounds after it (moved there from OBJ_KEPT, store_move); not there
                                          * yet: from OBJ_KEPT, as up to 0.24. (0.27) MOVE after them: not there (an
                                          * object from before), at its start */
{
    int got = plat_store_load(OBJ_SEQ, &sqk, sizeof sqk);
    seq_got = got;
    if (got < STORE_SEQ_SIZE || sq.magic != SEQ_MAGIC || sq.size != sizeof sq) {
        memset(&sq, 0, sizeof sq);
        sq.magic = SEQ_MAGIC;
        sq.size = (uint16_t)sizeof sq;
    }
    if (got < (int)sizeof sqk)           /* (0.27: no MOVE in it) */
        mv_defaults();
    mv_sane();
    seq_sane();
}
static void seq_sane(void)               /* (the sequencer's part as loaded, or a jam's: what makes no sense dropped) */
{
    int i;
    for (i = 0; i < DAB_NTRK; i++) {
        if (sq.dn[i] > DAB_TSTEPS)
            sq.dn[i] = 0;
        if (sq.played[i] > 2047u)
            sq.played[i] = 0;
    }
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = sq.lock[i];
        int id = DAB_LK_ID(l), v = DAB_LK_VAL(l);
        if (!l)
            continue;
        if (!(l >> 31))
            sq.lock[i] = 0;
        else if (id == DAB_LK_SOUND) {       /* (a step's sound: a drum family's sound that there is) */
            if (v < 0 || (v >> 4) >= SF_N - SF_KICK || (v & 15) >= fam_size(SF_KICK + (v >> 4)))
                sq.lock[i] = 0;
        } else if (!lk_ok(id) || v < PAR[id].lo || v > PAR[id].hi)
            sq.lock[i] = 0;
    }
    sq_dirty = 0;
}

/* everything set, to the engine: at the start */
DAB45_CODE void master45(float v);       /* (0.45: the file's end) */
static void push_all(void)
{
    int i, r0, r1;
    for (i = 0; i < P_COUNT; i++)
        if (IS_KNOB(i))
            par_send(i);
    for (i = 0; i < NCH; i++)
        choice_send(i);
    for (i = 0; i < DAB_NTRK; i++)           /* (each track's arpeggio, 0.25) */
        arp_send(i);
    dabke_par(P_BEND, 0.0f);
    solo_send();                             /* (the mutes, the background's, the effects out: SOLO is never kept) */
    eq_send();
    rv_send();
    for (i = 0; i < DAB_NTRK; i++)           /* (each track's CHORUS) */
        chorus_send(i);
    ((void)dabke_master, master45)(1.0f);    /* (0.45: the MIDImix's master fader's, where it stands) */
    maqam_send();
    for (i = 0; i < DAB_NDRUM; i++)
        drum_send(i);
    for (i = 0; i < DAB_NOWN; i++)
        if (set.own_used >> i & 1u)
            own_send(i);
    r0 = rhythm_find(set.rhy[0]);
    r1 = rhythm_find(set.rhy[1]);
    set_rhythms(r0 >= 0 ? r0 : 0, r1, 0);
    for (i = 0; i < DAB_NTRK; i++) {         /* each track's sound (its own lead sound), its loop kept, its own steps and
                                              * its length */
        tsnd_send(i);
        ts_send(i);
    }
    for (i = 0; i < DAB_NTRK; i++)
        dabke_loop_set(i, &set.pool[loop_from(i)], set.lp[i].n, set.lp[i].len, set.lp[i].bars, set.lp[i].take,
                       set.lp[i].takes, sq.played[i]);
    dabke_steps_set(&set.tp[0][0][0], &sq.tp2[0][0][0], set.dedit, sq.dn, sq.two);
    move_send_all();                         /* (0.27: every track's MOVE, one message: the queue is nearly full by now) */
    ui.lk_feed = 0;                          /* (the locks: a few a frame, once the audio side runs: app_frame) */
    ui.an_feed = 1;                          /* (0.28: ANSWER, once the audio side has taken all this: app_frame) */
}

static int kept_take(int n);
static void jam_scan(void);
void app_init(void)
{
    static int8_t cores = -1;            /* (the second core: asked once, at the power-on; a START FRESH or a restore runs
                                          * this again, too late to start it) */
    int got;
    dabke_init();
    if (cores < 0)
        cores = (int8_t)(plat_cpu2_set(1) == 0);   /* (0.25) the second core, its one moment (before the audio): the notes
                                              * split between the two (dabke.c voices_run), else all on the first */
    dabke_cores(cores > 0 && !dabke_cpu2_quit());
    store_hold = (uint8_t)(store_move(jam_buf, jam_buf2) != 0);   /* (0.25: into the pool, once; failed: nothing saved
                                              * this start, app.h) */
    seq_load();
    got = plat_store_load((uint32_t)live_obj(), &set, sizeof set);
    if (got == (int)SET7_SIZE && set.magic == SET_MAGIC7 && set.size == SET7_SIZE) {   /* DKB7 (0.16): each track given
                                              * the sound it played. Nothing written now: the record is DKB9 once
                                              * something changes */
        set.magic = SET_MAGIC;
        set.size = (uint16_t)sizeof set;
        got = (int)sizeof set;
        ts_from16();
        x_start();
        ta_from_globals();
    } else if (got == (int)SET8_SIZE && set.magic == SET_MAGIC8 && set.size == SET8_SIZE) {   /* DKB8 (0.17 to 0.19):
                                              * whole, the one logic's block at its starts. Nothing written now */
        set.magic = SET_MAGIC;
        set.size = (uint16_t)sizeof set;
        got = (int)sizeof set;
        x_start();
        ta_from_globals();
    } else if (got == (int)SET9_SIZE && set.magic == SET_MAGIC9 && set.size == SET9_SIZE) {   /* DKB9 (0.20 to 0.24):
                                              * whole, each track's arpeggio from its one (0.25). Nothing written now: the
                                              * record is DKBA once something changes */
        set.magic = SET_MAGIC;
        set.size = (uint16_t)sizeof set;
        got = (int)sizeof set;
        ta_from_globals();
    }
    if ((got != (int)sizeof set || !settings_sane()) && settings_from6()) {
        set.rhy[0][23] = set.rhy[1][23] = 0;     /* (DKB6: turned into this record, saved a moment later) */
        ts_from16();
        x_start();
        ta_from_globals();
        ts_sane();
        view_load();
        push_all();
        changed();
    } else if (!settings_sane()) {
        settings_defaults();
        set.rhy[0][23] = set.rhy[1][23] = 0;
        view_load();
        push_all();
        preset_give(0);                      /* the first ready sound */
        set.sound = 0;
    } else {
        set.rhy[0][23] = set.rhy[1][23] = 0;
        view_load();
        push_all();
    }
    jam_scan();                              /* (0.25) which of KEEP THE JAM's places (and L) hold a jam */
    if (!kept_take(seq_got - STORE_SEQ_SIZE > (int)sizeof kept ? (int)sizeof kept : seq_got - STORE_SEQ_SIZE))
        kept_take(-1);                   /* (0.25: the kept sounds after the sequencer's part, MOVE after them since 0.27;
                                          * before the move into the pool, their own object, as up to 0.24) */
    set.ch[C_HOLD] = 0;                      /* (nothing held at the start) */
    set.loop_on = 1;
    ui.rec_was = -1;                         /* (no track recording) */
    ui.kept_frozen = set.x.frz;              /* (what REC froze before the power-off: PLAY brings it back) */
    ui.mix_lvl = 100;                        /* (the MIDImix's master: live, never kept) */
    ui.skey = -1;                            /* (no step held; the track picked last: the one kept) */
    ui.last_trk = set.track;
    ui.last_drone = 1;
    ui.last_orn = ORN_AUTO;
    ui.last_dbl = 1;
    set_dirty = 0;
    ui.loop_ver = dabke_status()->loop_ver;  /* (0.25: what the audio side shows is the session before this start until it
    ui.steps_ver = dabke_status()->steps_ver;  * takes push_all's: START FRESH, a USB restore. Not copied back: dirty
                                              * nothing; the new session's comes with its own count) */
    boot_ui = 1;
}

static int kept_take(int n)              /* the kept sounds: n bytes of them loaded in their place after the sequencer's part
                                          * (n < 0: from their own object, OBJ_KEPT, as up to 0.24): DKK2 as it is, DKK1
                                          * turned into it (each given the tracks' sounds as they start). 1: taken; 0: none
                                          * there, the places empty */
{
    static kept1_t k1;
    int i, t, ok;
    if (n < 0)
        n = plat_store_load(OBJ_KEPT, &kept, sizeof kept);
    if (n == (int)sizeof kept && kept.magic == KEPT_MAGIC && kept.size == sizeof kept)
        return 1;
    memcpy(&k1, &kept, sizeof k1);           /* (DKK1 at its start) */
    ok = n == (int)sizeof k1 && k1.magic == KEPT_MAGIC1 && k1.size == sizeof k1;
    memset(&kept, 0, sizeof kept);
    kept.magic = KEPT_MAGIC;
    kept.size = (uint16_t)sizeof kept;
    if (!ok)
        return 0;
    for (i = 0; i < NKEPT; i++) {
        kept.used[i] = k1.used[i];
        memcpy(kept.s[i].par, k1.s[i].par, sizeof kept.s[i].par);
        memcpy(kept.s[i].ch, k1.s[i].ch, sizeof kept.s[i].ch);
        for (t = 0; t < DAB_NTRK; t++) {
            kept.s[i].tsnd[t][0] = (uint8_t)t;
            kept.s[i].tsnd[t][1] = t == PART_LEAD ? k1.s[i].ch[C_MODEL] : t == PART_DRONE ? k1.s[i].ch[C_DRONESND]
                                                                          : set.ch[HOME_CH[t]];
        }
    }
    return 1;
}
static void ram_forget(void)             /* what a power-off forgets (the simulator's reboot; starting fresh) */
{
    memset(&set, 0, sizeof set);
    memset(&kept, 0, sizeof kept);
    memset(&sq, 0, sizeof sq);
    memset(&mvs, 0, sizeof mvs);
    memset(&ui, 0, sizeof ui);
    memset((void *)midi_held, 0, sizeof midi_held);
    set_dirty = sq_dirty = 0;
    mix_w = mix_r = 0;
    gview_of = -2;
}
#ifdef PLAT_HOST
void app_host_reboot(void) { ram_forget(); }
#endif

/* ----------------------------------------------------------------- audio --- */
static void midi_key(uint32_t note, int vel, int port)
{
    uint16_t h = midi_held[note];
    if (h) {                                 /* (a note on again, or its off) */
        dabke_key_audio(h >> 7 & 15u, h & 0x7Fu, 0);
        midi_held[note] = 0;
    }
    if (vel) {                               /* (as the FM-1's keys: the picked track; track 1's as set, LEFT KEYS) */
        int rt = dabke_status()->rec_track, pk = midi_pick < 0 ? PART_LEAD : midi_pick, m, t, f;
        int32_t s;
        if (pk != PART_LEAD || note >= 60u || !left_is_lower() || ui.seq)   /* (step mode: every note the picked track's) */
            t = m = pk;
        else {
            t = PART_LEFT;
            m = set.ch[C_LEFT] == 1 && SF_DRUM(set.tsnd[PART_LEFT][0]) ? PART_LEFT : DAB_NTRK;
        }
        f = set.tsnd[t][0];
        if (m < DAB_NTRK && SF_DRUM(f)) {    /* a drum sound: its drums up the keys (recording: on its steps too) */
            dabke_track_hit_audio(t, (int)note, rt == t);
            return;
        }
        s = m == DAB_NTRK ? (int32_t)note : (int32_t)note + 12 * set.oct - (f == SF_BASS ? 24 : 0);
        if (s < 0 || s > 127)
            return;
        dabke_key_audio(m, s, vel);
        midi_held[note] = (uint16_t)(0x8000u | (uint32_t)m << 7 | (uint32_t)s | (port == PORT_TRS ? 0x4000u : 0u));
    }
}

static void midi_in(void)                /* audio interrupt: what came in */
{
    uint32_t pkt, i;
    int port;
    if (usb_lost_req) {                      /* the USB device went: its notes off (the TRS jack's stay) */
        usb_lost_req = 0;
        for (i = 0; i < 128u; i++)
            if (midi_held[i] && !(midi_held[i] & 0x4000u))
                midi_key(i, 0, PORT_USB);
    }
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, ty = st & 0xF0u;
        if ((ty == 0x90u || ty == 0x80u) && d1 >= 28u)
            midi_key(d1, ty == 0x90u ? (int)d2 : 0, port);
        else if (ty == 0xE0u)                /* a pitch wheel */
            dabke_bend_audio((float)((int32_t)(d1 | d2 << 7) - 8192) * (1.0f / 8192.0f));
        else if (ty == 0xB0u && d1 == 1u)    /* a mod wheel: vibrato */
            dabke_mod_audio((float)d2 * (1.0f / 127.0f));
        else if ((ty == 0x90u || ty == 0x80u || ty == 0xB0u) && mix_w - mix_r < MIX_RING) {
            mix_ring[mix_w % MIX_RING] = pkt;      /* the MIDImix: the main loop acts on it */
            mix_w++;
        }
    }
}

#ifdef PLAT_HOST
static float host_out[8192];             /* (the simulator's checks: the output's last samples, for "pitch"; their sides,
                                          * left less right, for "side_mid") */
static float host_side[8192];
static uint32_t host_out_w;
#endif
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    if (hush) {                          /* (starting fresh: the engine is the main loop's for that moment) */
        memset(lr, 0, 2u * n * sizeof *lr);
        return;
    }
    midi_in();
    dabke_render(lr, n, (float)master_q12 * (8300000.0f / 4096.0f));   /* MASTER: full scale x the gain */
#ifdef PLAT_HOST
    {
        uint32_t i;
        for (i = 0; i < n; i++) {
            host_side[host_out_w & 8191u] = (float)(lr[2 * i] - lr[2 * i + 1]) * 0.5f;
            host_out[host_out_w++ & 8191u] = (float)(lr[2 * i] + lr[2 * i + 1]) * 0.5f;
        }
    }
#endif
}

void app_panic(void) { dabke_panic(); }

/* ------------------------------------------------------------- messages --- */
static char cap_at(const char *s, const char *p)   /* capitals, but a note's flat ("Eb") stays a small b */
{
    if (*p == 'b' && p > s && p[-1] >= 'A' && p[-1] <= 'G' && (p[1] < 'a' || p[1] > 'z'))
        return 'b';
    return (char)up_char((uint8_t)*p);
}

void app_say(const char *a, const char *b)
{
    uint32_t i = 0;
    const char *p;
    for (p = a; p && *p && i < 44u; p++)
        ui.msg[i++] = cap_at(a, p);
    if (b && *b && i < 43u)
        ui.msg[i++] = ' ';
    for (p = b; p && *p && i < 44u; p++)
        ui.msg[i++] = cap_at(b, p);
    ui.msg[i] = 0;
    ui.msg_until = plat_ms() + 1400u;
    ui.ver++;
    if (ann_on())
        ann_say(ui.msg, 0, ANN_NOW);
}

static void say(const char *s) { app_say(s, 0); }

static void say_note_tuning(int pc)          /* "E: QUARTER FLAT", "E: AS IT IS", "E: -30 CT" */
{
    char t[24] = "";
    text_cat(t, NOTE_NAME[pc]);
    text_cat(t, ":");
    if (set.ntune[pc] == 0)
        app_say(t, "AS IT IS");
    else if (set.ntune[pc] == -(int)set.qdepth)
        app_say(t, "QUARTER FLAT");
    else {
        char b[12];
        int_text(set.ntune[pc], b);
        text_cat(b, " CT");
        app_say(t, b);
    }
}

/* ---------------------------------------------------------------- actions --- */
static void set_oct(int32_t v)
{
    char t[8] = "", n[8];
    set.oct = (int8_t)clamp(v, -3, 3);
    if (set.oct > 0)
        text_cat(t, "+");
    int_text(set.oct, n);
    text_cat(t, n);
    app_say("OCTAVE", t);
    changed();
}

/* ---- the tracks: the one picked, its sound; the loops; the scene's top ---- */
static int picked(void) { return set.track ? set.track - 1 : PART_LEAD; }   /* the picked track (a record from before
                                          * the one logic with ALL picked: track 1, which plays the keys as ALL did) */
static void track_sound(int t, char *b)  /* a track's sound by name ("SAZ", "MY SOUND 2", "LEAD ORGAN", "ROUND") */
{
    if (set.tsnd[t & 7][0] == SF_LEAD && tname(t) >= 0)
        lead_name(t, b);
    else
        sound_label(set.tsnd[t & 7][0], set.tsnd[t & 7][1], b);
}
static void trk_name(int t, char *b)     /* "TRACK 3" */
{
    char n[4] = {'0', 0, 0, 0};
    n[0] = (char)('1' + (t & 7));
    b[0] = 0;
    text_cat(b, "TRACK ");
    text_cat(b, n);
}
static void trk_words(int t, const char *what)   /* "TRACK 3: ..." said */
{
    char b[48];
    trk_name(t, b);
    text_cat(b, what);
    say(b);
}
static void pick_say(void)               /* "TRACK 3: LEAD ORGAN" */
{
    char b[48] = "", n[32];
    trk_name(picked(), b);
    text_cat(b, ": ");
    track_sound(picked(), n);
    text_cat(b, n);
    say(b);
}
/* SELECT on a picked track: its own family's sounds first, in their order, then every other family's, LEAD, DRONE,
 * LEFT HAND, BASS, KICK, DARBUKA, CLAPS, RIQ (its own left out), round and round. LEAD's: the ready sounds, then the
 * MY SOUNDs kept, each the track's own sound as that sound has it (its effects: the whole instrument's, left as they
 * are) */
static int sel_size(int f) { return f == SF_LEAD ? sound_count() : fam_size(f); }
static int sel_total(void)
{
    int f, n = 0;
    for (f = 0; f < SF_N; f++)
        n += sel_size(f);
    return n;
}
static void sel_at(int t, int pos, int *f, int *x)   /* the pos-th sound in track t's order */
{
    int k;
    for (k = -1; k < SF_N; k++) {
        int g = k < 0 ? t : k;
        if (k >= 0 && k == t)
            continue;
        if (pos < sel_size(g)) {
            *f = g;
            *x = pos;
            return;
        }
        pos -= sel_size(g);
    }
    *f = t;
    *x = 0;
}
static int sel_pos(int t, int f, int x)
{
    int k, pos = 0;
    for (k = -1; k < SF_N; k++) {
        int g = k < 0 ? t : k;
        if (k >= 0 && k == t)
            continue;
        if (g == f)
            return pos + x;
        pos += sel_size(g);
    }
    return 0;
}
static void fam_put(int t, int f, int x)  /* track t's sound now family f's sound x (not a lead sound) */
{
    if (f == t)
        set_choice(HOME_CH[t], x);           /* (its own family: as its page knob does, the lead's settings with it) */
    else
        tsnd_put(t, f, x);
    if (set.tsnd[t][0] != f || set.tsnd[t][1] != x)
        tsnd_put(t, f, x);
}
static void trk_sound_step(int t, int n) /* track t's sound, n on in its order */
{
    int tot = sel_total(), f = set.tsnd[t][0], pos = sel_pos(t, f, f == SF_LEAD ? lead_pos(t) : set.tsnd[t][1]), x;
    pos = ((pos + n) % tot + tot) % tot;
    sel_at(t, pos, &f, &x);
    if (f == SF_LEAD) {                      /* (a lead sound: that sound on it, on track 1 as on any other: the effects
                                              * as they are, 0.22) */
        lead_give(t, x);
        return;
    }
    fam_put(t, f, x);
}
static int instr_other(void)             /* the SOUND page's INSTRUMENT shows and turns the picked track's sound in its own
                                          * family (it plays no lead sound: 0.23); its number there, -1: a lead sound */
{
    int t = picked();
    return set.tsnd[t][0] == SF_LEAD ? -1 : set.tsnd[t][1] % fam_size(set.tsnd[t][0]);
}
static void an_send(void);
static void track_pick(int trk)          /* the picked track: 1 + a track (SEL held and a white key; the EDIT page's TRACK).
                                          * The steps held are no longer taps, the first page shown */
{
    trk = clamp(trk, 1, DAB_NPART);
    set.track = (uint8_t)trk;
    view_load();                             /* (the SOUND and ORNAMENTS pages: its own sound) */
    an_send();                               /* (0.28: ANSWER's core, the picked track) */
    midi_pick = (int8_t)(trk - 1);
    ui.pick_at = plat_ms() | 1u;             /* (it is "the track picked last" once it has stayed picked a moment) */
    ui.pick_seq = ++ui.touch_seq;            /* (BANK: this track's sound now, until a strip is touched) */
    if (ui.seq)
        ui.last_trk = (uint8_t)trk;
    ui.spage = 0;
    ui.wused = 0xFFFFu;
    ui.skey = -1;
    changed();
    pick_say();
}
static void knob_step(int id, int n);
static void say_choice(int c);
static void track_sound_step(int n)      /* SELECT on the home page, BANK LEFT and RIGHT: the picked track's sound */
{
    trk_sound_step(picked(), n);
    pick_say();
}
static uint32_t loops_mask(void)         /* the tracks with a loop, a bit each */
{
    const dabke_status_t *s = dabke_status();
    uint32_t m = 0;
    int t;
    for (t = 0; t < DAB_NTRK; t++)
        if (s->trk_len[t])
            m |= 1u << t;
    return m;
}
/* ---- the one logic (fm1-organ/LOGIC.md version 2: RAGA MEOW's jobs) ---- */
/* The MIXER: each track's MUTE, the background's (the rhythm's drums: every track with a drum sound), the SOLOs (never
 * kept), each track's effects in or out and the background's; to the engine as one mask each */
static int mute_eff(int t)               /* a track silent: its MUTE, the background's (a drum sound), or another's SOLO and
                                          * not its own (nor the background's, for a drum sound) */
{
    int bg = trk_drum(t);
    t &= 7;
    if ((set.mute >> t & 1u) || (bg && set.x.bmute))
        return 1;
    return ui.solo && !(ui.solo >> t & 1u) && !(bg && (ui.solo >> 8 & 1u));
}
static int fx_out(int t) { return (set.x.tfx >> (t & 7) & 1u) || (trk_drum(t) && set.x.bfx); }
static void solo_send(void)              /* each track's silence and its effects in or out, after any of them changed */
{
    int t, m = 0, f = 0;
    for (t = 0; t < DAB_NTRK; t++) {
        m |= mute_eff(t) << t;
        f |= fx_out(t) << t;
    }
    dabke_mute(m);
    dabke_fx_off(f);
}
static void eq_send(void) { dabke_master_eq((float)set.x.eq[0], (float)set.x.eq[1], (float)set.x.eq[2]); }
static void rv_send(void) { dabke_reverb(set.x.rv[0], (float)set.x.rv[1] * 0.01f, (float)set.x.rv[2] * 0.01f, set.x.rv[3]); }
static int trk_fx_set(int t)             /* a track has effects set (its sends, its LOW, HIGH and DRIVE, a note sound's
                                          * CHORUS): the MIXER's "FX", else "-" */
{
    t &= 7;
    return set.par[P_SEND + t] || set.par[P_RSEND + t] || set.par[P_LOWEQ + t] || set.par[P_HIGHEQ + t] || set.par[P_MIDEQ + t] ||
           set.par[P_TDRIVE + t] || (set.x.chor[t] && !trk_drum(t));
}

/* REC (and a strip's REC ARM): the track frozen. Its keys down now sound on without them; none down: its note or chord,
 * the one played last there (dabke.c freeze). On a frozen track a key moves a one-note sound's held note there, adds
 * to a POLY or chord sound's; the key of a held note again lets it go; REC again lets it all go */
static int trk_frozen(int t) { return dabke_status()->frozen >> (t & 7) & 1u; }
static int track_keys_down(int t)        /* a key of track t down now: the FM-1's, or a note in from MIDI */
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++)
        if ((ui.keys >> k & 1u) && (ui.keynote[k] & 0x8000u)) {
            int m = ui.keynote[k] >> 7 & 15;
            if (m == t || (m == DAB_NTRK && t == PART_LEAD))
                return 1;
        }
    for (k = 0; k < 128u; k++)
        if (midi_held[k] & 0x8000u) {
            int m = midi_held[k] >> 7 & 15;
            if (m == t || (m == DAB_NTRK && t == PART_LEAD))
                return 1;
        }
    return 0;
}
static int chord_for(int t, uint8_t *out);
static void freeze_track(int t, int on)
{
    char b[48];
    int was;
    t &= 7;
    was = (int)(ui.kept_frozen >> t & 1u);
    ui.kept_frozen &= (uint8_t)~(1u << t);
    if (set.x.frz >> t & 1u) {
        set.x.frz &= (uint8_t)~(1u << t);
        changed();
    }
    if (on && trk_drum(t)) {
        if (was)                         /* (0.40, the code check's D1: a hold PLAY stopped there, a drum sound there now:
                                          * its notes never come back, nor the cloud's lock kept asleep with them, as
                                          * bring_back's drum check; up to 0.39 the lock slept on, blocked the cloud's
                                          * following and woke at the next REC there) */
            dabke_freeze_drop(t);
        trk_words(t, ": A DRUM SOUND HOLDS NO NOTE");
        return;
    }
    if (on && !track_keys_down(t)) {     /* (no key down: the note or chord played last there, heard, not recorded) */
        uint8_t nn[4];
        int i, n = chord_for(t, nn);
        for (i = 0; i < n; i++)
            dabke_key(t | DAB_KEY_TRY, nn[i], 100);
        dabke_freeze(t, 1);
        for (i = 0; i < n; i++)
            dabke_key(t | DAB_KEY_TRY, nn[i], 0);
    } else if (!on && (ui.ra_slp >> t & 1u))
        dabke_freeze_kept(t, 0);             /* (0.39, the owner's 12-03: a REC ARM's letting go, its clear still to come:
                                              * the cloud's lock on it kept asleep, recarm_hold) */
    else
        dabke_freeze(t, on);
    ui.frz_seen = (uint8_t)(on ? ui.frz_seen | 1u << t : ui.frz_seen & ~(1u << t));
    trk_name(t, b);
    text_cat(b, on ? " FROZEN" : " LET GO");
    say(b);
}
static void freeze_press(int t)          /* REC: frozen, or let go (a track PLAY stopped while frozen: frozen afresh). (0.25,
                                          * as COMBO 0.26) frozen, with keys of it down: their notes join what it holds
                                          * (keys played on top of a hold sound only while down; REC with them down keeps
                                          * them) */
{
    t &= 7;
    if (trk_frozen(t) && !(ui.kept_frozen >> t & 1u) && track_keys_down(t)) {
        dabke_freeze(t, 1);
        trk_words(t, ": ADDED TO THE HOLD");
        return;
    }
    freeze_track(t, !trk_frozen(t) || (ui.kept_frozen >> t & 1u));
}

/* PLAY: everything sounding stops, the frozen tracks and the rhythm remembered (a loop plays on the rhythm's clock: it
 * stops with it and comes back with it); with nothing sounding, or something it stopped still stopped: they come back;
 * with nothing to bring back: the rhythm starts. Held 0.4 s while the rhythm runs: a fill-in (input) */
static int arp_latched(void) { return dabke_status()->tarp_lat != 0; }   /* a latched arpeggio playing on, its keys let go
                                          * (0.25: any track's) */
static int anything_sounds(void)
{
    const dabke_status_t *s = dabke_status();
    return s->running || (s->rec_track >= 0 && !s->rec_waiting) || (s->frozen & (uint8_t)~ui.kept_frozen) != 0 ||
           arp_latched();                    /* (a take waiting for its first key: nothing sounds yet, PLAY starts it with
                                              * the rhythm) */
}
static int remembered(void)
{
    const dabke_status_t *s = dabke_status();
    return (ui.kept_frozen & (uint8_t)~s->frozen) != 0 || (ui.run_kept && !s->running) || (ui.kept_arp & s->tarp_kept) != 0;
}
static void frozen_back(int t)           /* a frozen track PLAY stopped (or kept from before a power-off): its notes again */
{
    int i, n = set.x.frz_n[t] > 4 ? 4 : set.x.frz_n[t];
    for (i = 0; i < n; i++) {
        int v = set.x.frz_note[t][i];
        dabke_key((v & 0x80 ? DAB_NTRK : t) | DAB_KEY_TRY, v & 0x7F, 100);
    }
    dabke_freeze_kept(t, 1);                 /* (0.38: the cloud's lock on it, if one, back with it) */
    for (i = 0; i < n; i++) {
        int v = set.x.frz_note[t][i];
        dabke_key((v & 0x80 ? DAB_NTRK : t) | DAB_KEY_TRY, v & 0x7F, 0);
    }
}
static int bring_back(int fresh)         /* what PLAY's stop (or a jam just loaded: fresh, the engine just reset) kept comes
                                          * back: the frozen tracks, the latched arpeggios, the rhythm. How many */
{
    const dabke_status_t *s = dabke_status();
    int t, n = 0;
    for (t = 0; t < DAB_NTRK; t++)
        if ((ui.kept_frozen >> t & 1u) && (fresh || !(s->frozen >> t & 1u)) && !trk_drum(t)) {
            frozen_back(t);
            ui.frz_seen |= (uint8_t)(1u << t);
            n++;
        } else if (!fresh && (ui.kept_frozen >> t & 1u) && trk_drum(t))
            dabke_freeze_drop(t);            /* (0.39, as RAGA MEOW's review's 2: a drum sound there now, its notes never
                                              * come back, nor the cloud's lock kept with them; up to 0.38 it stayed asleep
                                              * and a later REC ARM there woke it) */
    ui.kept_frozen = 0;
    if (set.x.frz) {
        set.x.frz = 0;
        changed();
    }
    for (t = 0; t < DAB_NTRK; t++)           /* (the latched arpeggios: their sets again) */
        if (ui.kept_arp >> t & 1u) {
            dabke_arp(t, DAB_ARPX_STOP, 0.0f);
            n++;
        }
    ui.kept_arp = 0;
    if (ui.run_kept && (fresh || !s->running)) {
        dabke_run(1);
        n++;
    }
    ui.run_kept = 0;
    return n;
}
static void play_press(void)
{
    const dabke_status_t *s = dabke_status();
    int t, n = 0;
    if (anything_sounds() && !remembered()) {
        for (t = 0; t < DAB_NTRK; t++)
            if (s->frozen >> t & 1u) {
                ui.kept_frozen |= (uint8_t)(1u << t);
                set.x.frz_n[t] = s->fz_n[t] > 4 ? 4 : s->fz_n[t];
                memcpy(set.x.frz_note[t], s->fz_note[t], 4);
                dabke_freeze_kept(t, 0);     /* (0.38: the cloud's lock on it kept for the return) */
            }
        if (set.x.frz != ui.kept_frozen) {   /* (the frozen tracks kept for a power-off: saved when quiet) */
            set.x.frz = ui.kept_frozen;
            changed();
        }
        ui.frz_seen = 0;
        for (t = 0; t < DAB_NTRK; t++)       /* (each latched arpeggio playing on: its set kept, silent, 0.25) */
            if (s->tarp_lat >> t & 1u) {
                ui.kept_arp |= (uint8_t)(1u << t);
                dabke_arp(t, DAB_ARPX_STOP, 1.0f);
            }
        if (s->running) {
            dabke_run(0);
            ui.run_kept = 1;
        } else if (s->rec_track >= 0)        /* (a take waiting for its first key: no take) */
            dabke_track_rec(-1);
        ui.rec_was = -1;                     /* (a take the stop ends: PLAY's words are what is said) */
        ui.ver++;
        say("ALL STOPPED");
        return;
    }
    n = bring_back(0);
    if (n)
        say("ALL BACK");
    else if (!s->running) {                  /* (nothing to bring back: the background, the rhythm, so PLAY always plays) */
        char b[32];
        dabke_run(1);
        rhythm_name_copy(b, ui.r0);
        app_say(b, "PLAYS");
    }
}

/* SEQ: the picked track's loop. Tapped (on the press, in time; said when let go): empty, it records what is played on
 * it (the rhythm stopped: the first key starts the rhythm and the take); recording, it closes, whole bars, and plays
 * from the next bar, round after round (0.42: a note sound's, whole beats, from the beat nearest: dabke.h); playing, it
 * stops (kept); stopped, it plays again (from the next bar; the rhythm stopped: the rhythm starts with it). Held a
 * second: that track's loop cleared. A track with a drum sound: its own steps are its loop (cleared: the rhythm's
 * again). (0.42: EDIT held, a layer: seq_press42) */
enum { LP_EMPTY, LP_REC, LP_PLAY, LP_STOP };
static int loop_state(int t)
{
    const dabke_status_t *s = dabke_status();
    t &= 7;
    if (s->rec_track == t)
        return LP_REC;
    if (!trk_his(t))
        return LP_EMPTY;
    return (s->loop_off >> t & 1u) || !s->running ? LP_STOP : LP_PLAY;
}
static void loop_say(int t, int st)      /* what a loop's tap did, said ("TRACK 2 LOOP PLAYING, 2 BARS") */
{
    const dabke_status_t *s = dabke_status();
    char a[64], n[8];
    trk_name(t, a);
    switch (st) {
    case LP_REC: text_cat(a, s->rec_waiting ? " LOOP RECORDING: A KEY STARTS IT" : " LOOP RECORDING"); break;
    case LP_PLAY:
        text_cat(a, " LOOP PLAYING");
        if (!trk_drum(t) && s->trk_bars[t & 7]) {
            text_cat(a, ", ");
            int_text(s->trk_bars[t & 7], n);
            text_cat(a, n);
            text_cat(a, s->trk_bars[t & 7] == 1 ? " BAR" : " BARS");
        }
        break;
    case LP_STOP: text_cat(a, " LOOP STOPPED"); break;
    default:
        text_cat(a, trk_drum(t) && s->trk_len[t & 7] ? " LOOP KEPT, SILENT WITH DRUMS" : ": NOTHING PLAYED, NO LOOP");
    }
    say(a);
    ui.loop_seen[t & 7] = (uint8_t)st;
}
static void seq_press(uint32_t now)      /* (0.42: now, press's clock, given: up to 0.41 read here, the same) */
{
    int t = picked(), st = loop_state(t);
    ui.seq_down = 1;
    ui.seq_done = 0;
    ui.seq_say = 0;
    ui.seq_at = now;
    ui.seq_trk = (uint8_t)t;
    ui.seq_was = (uint8_t)st;
    ui.seq_ran = 0;
    switch (st) {
    case LP_EMPTY:
        if (t == PART_DRONE && !trk_drum(t) && !set.ch[C_DRONE])   /* (a drone that is off cannot move: on, on the tonic) */
            set_choice(C_DRONE, 1);
        dabke_track_rec(t);
        break;
    case LP_REC: dabke_track_rec(-1); break;
    case LP_PLAY: dabke_loop_off(t, 1); break;
    default:
        dabke_loop_off(t, 0);
        if (!dabke_status()->running) {
            dabke_run(1);
            ui.seq_ran = 1;                  /* (held a second instead: the clear stops the rhythm this press started) */
        }
    }
}
static void track_clear_now(int t, int was, int ran);
static void seq_hold(uint32_t btn, uint32_t now)   /* SEQ let go: its tap said; held a second: the track's loop cleared
                                         * (said). (0.42: now, the clock, given: up to 0.41 read here, the same) */
{
    if (!ui.seq_down)
        return;
    if (!(btn >> B_SEQ & 1u)) {
        ui.seq_down = 0;
        ui.seq_say = (uint8_t)!ui.seq_done;
        ui.ver++;
    } else if (!ui.seq_done && now - ui.seq_at >= 1000u) {
        ui.seq_done = 1;
        track_clear_now(ui.seq_trk, ui.seq_was, ui.seq_ran);
        ui.seq_ran = 0;
    }
}
static void track_clear_now(int t, int was, int ran)   /* track t cleared: SEQ held a second, and (0.25) a MIDImix REC ARM
                                                         * held a second, the same (was: its loop as it was; ran: the
                                                         * press had started the rhythm) */
{
    char a[48];
    t &= 7;
    dabke_track_clear(t);
    if (ran)                                 /* (the press had started the rhythm to play the loop again: stopped again) */
        dabke_run(0);
    if (was != LP_EMPTY)                     /* (its locks go with it; an empty track's made by hand stay) */
        lk_clear(t, -1, 0);
    trk_name(t, a);
    text_cat(a, was == LP_EMPTY ? ": NO LOOP HERE" : " LOOP CLEARED");
    say(a);
    ui.loop_seen[t] = LP_EMPTY;
    ui.rec_was = -1;
    ui.ver++;
}

/* (0.42) LAYERS, the owner's 12-06, COMBO's gesture: EDIT held and SEQ, on the picked track's loop (a note sound's:
 * playing, stopped, or a layer of it recording), EDIT's own page and step mode not done (it was used). A loop playing
 * or stopped: a layer records on top of it while it plays on (stopped: playing at once, the rhythm with it;
 * dabke_layer); a layer recording: kept, playing at once (dabke_track_rec, as SEQ alone does it: 0.41's seq_press). EDIT
 * and SEQ held a second: the last layer off (the one the press began first, then the one before it: dabke_layer_off),
 * the loop playing on, never its first take; again, the next one. Said: "TRACK 2 LOOP: RECORDING ON TOP" (loop_say42),
 * "TRACK 2 LOOP: LAST LAYER OFF". However long EDIT was held: a hold of a second before SEQ turned step mode on or off
 * (0.41's), and the layer's press puts it back as it was. Everything else SEQ does is 0.41's (seq_press, seq_hold).
 * Placed after all of 0.41's: dabke.h DAB42_CODE, app/layout042.py (moved to its own unit, x42.c, after the engine's) */
static const char S42_ONTOP[] DAB42_RO = " LOOP: RECORDING ON TOP", S42_LOFF[] DAB42_RO = " LOOP: LAST LAYER OFF",
                  S42_NOLAY[] DAB42_RO = " LOOP: NO LAYER TO TAKE OFF";
static uint8_t lay42 DAB42_BSS;          /* (0.42) SEQ's press was a layer's (EDIT held) */
static DAB42_CODE void seq_press42(uint32_t now)   /* (0.42) SEQ pressed (press's): a layer's (EDIT held), else seq_press */
{
    int t = picked(), st = loop_state(t);
    lay42 = (uint8_t)(ui.edit_held && !trk_drum(t) &&
                      (st == LP_PLAY || st == LP_STOP || (st == LP_REC && dabke_status()->overdub)));
    if (!lay42) {
        seq_press(now);
        return;
    }
    ui.edit_used = 1;                    /* (EDIT's page and step mode not: it was used) */
    if (ui.edit_done) {                  /* (EDIT held a second before SEQ: its hold turned step mode on or off (input's
                                          * step_mode): back as it was, step_mode's other turn, unsaid (the layer's words
                                          * follow at once), the picked track and the page as the hold left them) */
        ui.wused = 0xFFFFu;
        ui.skey = -1;
        ui.spage = 0;
        ui.seq = (uint8_t)!ui.seq;
        if (ui.seq) {
            ui.page = PG_HOME;
            ui.save = 0;
        }
        ui.edit_done = 0;                /* (once: SEQ again with EDIT still held leaves it; EDIT used, edit_used, its
                                          * letting go and its hold do nothing more, input's) */
    }
    ui.seq_down = 1;
    ui.seq_done = 0;
    ui.seq_say = 0;
    ui.seq_at = now;
    ui.seq_trk = (uint8_t)t;
    ui.seq_was = (uint8_t)st;
    ui.seq_ran = 0;
    if (st == LP_REC)
        dabke_track_rec(-1);             /* (the layer kept, playing at once) */
    else
        dabke_layer(t);
}
static DAB42_CODE void seq_hold42(uint32_t btn, uint32_t now)   /* (0.42) SEQ let go, or held (input's): a layer's press
                                         * held a second, the last layer off (said); else seq_hold */
{
    char a[48];
    int t = ui.seq_trk & 7, n;
    if (!lay42 || !ui.seq_down || !(btn >> B_SEQ & 1u) || ui.seq_done || now - ui.seq_at < 1000u) {
        seq_hold(btn, now);
        return;
    }
    ui.seq_done = 1;
    n = dabke_status()->trk_takes[t];    /* (its takes, its first and its layers kept: the one recording not yet) */
    dabke_layer_off(t);
    lk_clear(t, -1, n > 1 ? n : n + 1);  /* (the locks recorded with what goes: the last layer's, the one recording's) */
    trk_name(t, a);
    text_cat(a, n > 1 ? S42_LOFF : S42_NOLAY);
    say(a);
    ui.rec_was = -1;                     /* (the layer the press began, gone: these are the words said) */
    ui.ver++;
}
static const char S42_PLAYING[] DAB42_RO = " LOOP PLAYING, ", S42_BEAT[] DAB42_RO = " BEAT", S42_BEATS[] DAB42_RO = " BEATS";
static DAB42_CODE void loop_say42(int t, int st)   /* (0.42) what a loop's tap did, said (app_frame's): a layer recording,
                                         * "TRACK 2 LOOP: RECORDING ON TOP"; a loop of whole beats that are not whole bars
                                         * (a first take's, dabke_loop_beats), its length in beats ("TRACK 2 LOOP
                                         * PLAYING, 5 BEATS"); else loop_say's words, 0.41's */
{
    char a[64], n[8];
    int b = dabke_loop_beats(t);
    if (st == LP_REC && dabke_status()->overdub) {
        trk_name(t, a);
        text_cat(a, S42_ONTOP);
    } else if (st == LP_PLAY && !trk_drum(t) && b) {
        trk_name(t, a);
        text_cat(a, S42_PLAYING);
        int_text(b, n);
        text_cat(a, n);
        text_cat(a, b == 1 ? S42_BEAT : S42_BEATS);
    } else {
        loop_say(t, st);
        return;
    }
    say(a);
    ui.loop_seen[t & 7] = (uint8_t)st;
}
static void master_set(int m)            /* the scene fader moved (the MIDImix's master fader, or FADE) */
{
    int was = ui.master >= MASTER_TOP;
    m = clamp(m, 0, 127);
    if (m == ui.master)
        return;
    ui.master = (uint8_t)m;
    if (set.top_mask)
        ui.scene_dirty = 1;
    ui.master_was = (uint8_t)m;
    if ((m >= (int)MASTER_TOP) != was)
        say(m >= (int)MASTER_TOP ? "FADER UP: THIS IS THE TOP SOUND" : "FADER DOWN: THE SOUND AS SET");
    ui.ver++;
}
static void top_clear(void)              /* both BANK buttons, or TOP on the effects page: no top sound */
{
    set.top_mask = 0;
    ui.scene_dirty = 1;
    changed();
    say("TOP SOUND CLEARED");
}
static void pitch_words(int q, char *b)  /* a pitch in quarter tones, in words: "UP 1 AND A QUARTER", "IN TUNE" */
{
    static const char *const FR[4] = {"", " AND A QUARTER", " AND A HALF", " AND THREE QUARTERS"};
    static const char *const FR0[4] = {"", "A QUARTER", "A HALF", "THREE QUARTERS"};
    int a = q < 0 ? -q : q;
    char t[8];
    b[0] = 0;
    if (!q) {
        text_cat(b, "IN TUNE");
        return;
    }
    text_cat(b, q > 0 ? "UP " : "DOWN ");
    if (a >= 4) {
        int_text(a / 4, t);
        text_cat(b, t);
        text_cat(b, FR[a % 4]);
    } else
        text_cat(b, FR0[a % 4]);
}
static int pitch_from_cc(int d2)         /* the bottom knob: its middle (60..67) in tune, an octave either way at its
                                          * ends; FULL: whole semitones, MICRO: quarter tones */
{
    int q, micro = set.ch[C_PSTEPS] != 0;
    if (d2 >= 60 && d2 <= 67)
        return 0;
    q = d2 < 60 ? -(((60 - d2) * 48 + 30) / 60) : ((d2 - 67) * 48 + 30) / 60;
    if (!micro)
        q = (q >= 0 ? (q + 2) / 4 : -((-q + 2) / 4)) * 4;
    if (!q)
        q = (d2 < 60 ? -1 : 1) * (micro ? 1 : 4);
    return clamp(q, -48, 48);
}
static int32_t ctl_base(int id)          /* where a control's turn starts: its top's value, with the fader at the top */
{
    int c = ctl_of(id);
    if (c >= 0 && ui.master >= MASTER_TOP && (set.top_mask >> c & 1u))
        return set.top[c];
    return set.par[id];
}
static void ctl_turn(int id, int32_t steps)   /* a control moved (the MIDImix's or the FM-1's): with the scene fader at
                                               * its top, its top value; anywhere else, the sound as it is */
{
    int c = ctl_of(id);
    if (c >= 0 && ui.master >= MASTER_TOP && IS_KNOB(id)) {
        steps = clamp(steps, PAR[id].lo, PAR[id].hi);
        if (!(set.top_mask >> c & 1u) || set.top[c] != steps) {
            set.top[c] = (int16_t)steps;
            set.top_mask |= 1u << c;
            par_send(id);
            changed();
        }
        if (ms_now - ui.top_said > 2000u) {
            ui.top_said = ms_now;
            say("FADER UP: THIS IS THE TOP SOUND");
        }
        return;
    }
    set_par(id, steps);
}

static void arp_toggle(void)            /* the picked track's own arpeggio on or off (0.25, each track its own; up to 0.24
                                          * one for every track, playing the picked track's keys), whatever note sound is on
                                          * it (0.23; up to 0.22 a lead sound's only). On a track whose keys it cannot play,
                                          * a drum sound's or the drone's (a key moves the drone), it says so */
{
    int t = picked();
    set.tarp ^= (uint8_t)(1u << t);
    set.arp = (uint8_t)(set.tarp >> t & 1u);
    dabke_arp(t, DAB_ARPX_ON, (float)set.arp);
    if (set.arp && (trk_drum(t) || t == PART_DRONE))
        app_say("ARPEGGIO ON:", trk_drum(t) ? "ONLY ON A NOTE SOUND" : "NOT ON THE DRONE'S TRACK");
    else
        say(set.arp ? "ARPEGGIO ON" : "ARPEGGIO OFF");
    changed();
}

static int home_lines(void) { return ui.page == PG_HOME && !ui.seq && !ui.save; }   /* the home page's top and bottom
                                              * lines are up: they show the tempo and the rhythm */
static void rhythm_step(int n)               /* PRESET, BANK: the leading rhythm (said, where the home page does not
                                              * show it) */
{
    int cnt = rhythm_total(), i = ui.r0, k;
    char b[24];
    for (k = 0; k < cnt; k++) {
        i = (i + n + cnt * 100) % cnt;
        if (rhythm_valid(i))
            break;
    }
    set_rhythms(i, ui.r1 != i ? ui.r1 : -1, 1);
    if (!home_lines()) {
        rhythm_name_copy(b, ui.r0);
        say(b);
    }
}

static void say_choice(int c)
{
    if (c == C_MAQAM || c == C_ROOT) {
        char b[40];
        maqam_name(b, 2);
        say(b);
    }
}

static void part_mute(int k, int on);        /* the mixer's part k muted or not (below) */
static void drone_up(int n)                  /* the drone's volume turned up while it is off: on, on the tonic */
{
    if (n > 0 && !set.ch[C_DRONE]) {
        set_choice(C_DRONE, 1);
        say("DRONE ON");
    }
}

/* ---- a knob with a step held: a lock. A recording track's effect, filter and pitch: locks on the steps it passes ---- */
static void knob_value(int id, char *b, const char **label);
static int step_held(void) { return ui.seq && ui.skey >= 0; }
static void lock_full_say(void)              /* (once in two seconds: a sweep asks many times) */
{
    uint32_t now = plat_ms();
    if (!ui.lock_full_at || now - ui.lock_full_at > 2000u) {
        ui.lock_full_at = now | 1u;
        say("NO ROOM FOR MORE LOCKS");
    }
}
static void lock_refuse(const char *what)    /* a control that cannot be locked, moved with a step held: said once, and
                                              * nothing else happens */
{
    char b[48] = "";
    ui.wused |= (uint16_t)(1u << ui.skey);
    if (ui.lock_said)
        return;
    ui.lock_said = 1;
    text_cat(b, what);
    text_cat(b, " CANNOT BE LOCKED TO A STEP");
    say(b);
}
static int trk_takes_n(int t)                /* track t's takes that can be taken back */
{
    const dabke_status_t *s = dabke_status();
    return trk_drum(t) ? s->dtakes[t & 7] : s->trk_takes[t & 7];
}
static int hand_take(int t)                  /* the take that what he makes by hand on track t now belongs to: the one he
                                              * is writing by hand, or the next one after a recording; before any take:
                                              * none (0: it goes when the track is emptied) */
{
    int n = trk_takes_n(t);
    if (!n)
        return 0;
    return clamp((dabke_status()->hand >> t & 1u) ? n : n + 1, 1, 31);
}
static void step_lock(int id, int32_t v)     /* the held step holds knob id at v */
{
    ui.wused |= (uint16_t)(1u << ui.skey);
    if (!lk_set(picked(), ui.sstep, id, v, hand_take(picked())))
        lock_full_say();
    ui.ver++;
}
/* A step held and SELECT turned: that step's hits play another drum sound (a sound lock, as on an Elektron). The drum
 * sounds in turn: the track's own family's first, then the other drum families' in their order, round and round. Back
 * on the track's own sound: the step's sound lock is gone. A note sound cannot: a note sounds on past its step with
 * its track's one sound: said once ("NOTE SOUNDS CANNOT BE LOCKED TO A STEP": a message holds 38 characters). */
static int dsnd_total(void)
{
    int f, n = 0;
    for (f = SF_KICK; f < SF_N; f++)
        n += fam_size(f);
    return n;
}
static void dsnd_at(int own, int pos, int *f, int *x)   /* the pos-th drum sound, for a track whose sound's family is own */
{
    int k;
    for (k = -1; k < SF_N - SF_KICK; k++) {
        int g = k < 0 ? own : SF_KICK + k;
        if (k >= 0 && g == own)
            continue;
        if (pos < fam_size(g)) {
            *f = g;
            *x = pos;
            return;
        }
        pos -= fam_size(g);
    }
    *f = own;
    *x = 0;
}
static int dsnd_pos(int own, int f, int x)
{
    int k, pos = 0;
    for (k = -1; k < SF_N - SF_KICK; k++) {
        int g = k < 0 ? own : SF_KICK + k;
        if (k >= 0 && g == own)
            continue;
        if (g == f)
            return pos + x;
        pos += fam_size(g);
    }
    return 0;
}
static void step_sound(int n)
{
    int t = picked(), own = set.tsnd[t][0], ownx = set.tsnd[t][1], tot = dsnd_total(), i, f, x, pos;
    if (!trk_drum(t)) {
        lock_refuse("NOTE SOUNDS");
        return;
    }
    ui.wused |= (uint16_t)(1u << ui.skey);
    i = lk_find(t, ui.sstep, DAB_LK_SOUND);
    f = i >= 0 ? SF_KICK + (DAB_LK_VAL(sq.lock[i]) >> 4 & 3) : own;
    x = i >= 0 ? DAB_LK_VAL(sq.lock[i]) & 15 : ownx;
    pos = ((dsnd_pos(own, f, x) + n) % tot + tot) % tot;
    dsnd_at(own, pos, &f, &x);
    if (f == own && x == ownx) {             /* (the track's own sound again: no lock) */
        if (i >= 0)
            lk_put(i, 0);
    } else if (!lk_set(t, ui.sstep, DAB_LK_SOUND, (f - SF_KICK) * 16 + x, hand_take(t)))
        lock_full_say();
    ui.ver++;
}
static int rec_strip(int id)                 /* the recording track's effect, filter or pitch (the fader is never kept) */
{
    const dabke_status_t *s = dabke_status();
    int rt = s->rec_track;
    return rt >= 0 && !s->rec_waiting && (id == P_SEND + rt || id == P_RSEND + rt || id == P_FILTER + rt || id == P_PITCH + rt);
}
static int32_t ctl_from(int id)              /* where a turn of a control starts: as it sounds while its track records
                                              * (a lock may hold it), else its own value */
{
    return rec_strip(id) ? lk_now(id, 0) : ctl_base(id);
}
static void ctl_move(int id, int32_t steps)  /* a control moved by hand. Its track recording: kept as a lock on the step
                                              * the recording is at, heard at once, its own value left as it was, so the
                                              * move comes back with the loop. Else: the control itself */
{
    const dabke_status_t *s = dabke_status();
    int rt = s->rec_track, take;
    if (!rec_strip(id)) {
        ctl_turn(id, steps);
        return;
    }
    take = trk_takes_n(rt) + 1;              /* (the take this recording becomes) */
    if (!lk_set(rt, s->tstep[rt], id, steps, take > 31 ? 31 : take))
        lock_full_say();
}
static int strip_id(int kid)                 /* the picked track's strip: the engine's knob a strip knob is (-1: not one) */
{
    int t = picked();
    return kid == K_TSEND ? P_SEND + t : kid == K_TRSEND ? P_RSEND + t : kid == K_TFILT ? P_FILTER + t
           : kid == K_TBASS ? P_LOWEQ + t : kid == K_TPITCH ? P_PITCH + t : kid == K_TVOL ? PART_PAR[t]
           : kid == K_TDRIVE ? P_TDRIVE + t : kid == K_THIGH ? P_HIGHEQ + t : kid == K_TMID ? P_MIDEQ + t : -1;
}
static int32_t knob_next(int id, int32_t from, int n)   /* a knob n clicks on from a value */
{
    int32_t range = PAR[id].hi - PAR[id].lo, st = (range + 25) / 50;
    if (id >= P_PITCH && id <= P_PITCH_LAST) {   /* a track's pitch: a step a click as PITCH STEPS says (FULL: from the
                                                  * nearest semitone) */
        if (!set.ch[C_PSTEPS])
            return (from >= 0 ? (from + 2) / 4 : -((-from + 2) / 4)) * 4 + n * 4;
        return from + n;
    }
    if (id == P_TEMPO || id == P_DETUNE || id == P_TUNE || id == P_TRANSPOSE || range <= 50)
        st = 1;
    return from + n * (st < 1 ? 1 : st);
}
static void value_words(int id, int32_t v, char *b)   /* a knob's value in words: "DARK 30", "UP 2", "45" (b: 32
                                                        * characters: "DOWN 11 AND THREE QUARTERS") */
{
    char t[12];
    b[0] = 0;
    if (id >= P_PITCH && id <= P_PITCH_LAST)
        pitch_words((int)v, b);
    else if ((id >= P_FILTER && id <= P_LOWEQ_LAST) || (id >= P_HIGHEQ && id <= P_MIDEQ_LAST)) {   /* (CUTOFF; LOW and
                                              * HIGH, 0.23; MID, 0.25) */
        if (!v)
            text_cat(b, id <= P_FILTER_LAST ? "OPEN" : "FLAT");
        else {
            text_cat(b, id <= P_FILTER_LAST ? (v < 0 ? "DARK " : "THIN ") : (v < 0 ? "LESS " : "MORE "));
            int_text((v < 0 ? -v : v) * 2, t);
            text_cat(b, t);
        }
    } else if (id >= P_TDRIVE && id <= P_TDRIVE_LAST && !v)   /* (0.27: a track's DRIVE at the left, as the MIDImix's
                                              * SOUND layer says it: "TRACK 3: DRIVE OFF") */
        text_cat(b, "OFF");
    else
        par_text_at(id, v, b);
}
static const char *strip_word(int id)        /* a strip's control, by name */
{
    return id >= P_SEND && id <= P_SEND_LAST ? "DELAY SEND" : id >= P_RSEND && id <= P_RSEND_LAST ? "REVERB SEND"
           : id >= P_FILTER && id <= P_FILTER_LAST ? "CUTOFF" : id >= P_LOWEQ && id <= P_LOWEQ_LAST ? "LOW"
           : id >= P_HIGHEQ && id <= P_HIGHEQ_LAST ? "HIGH" : id >= P_MIDEQ && id <= P_MIDEQ_LAST ? "MID"
           : id >= P_TDRIVE && id <= P_TDRIVE_LAST ? "DRIVE"
           : id >= P_PITCH && id <= P_PITCH_LAST ? "PITCH" : "LEVEL";
}
static void space_say(int t);
static void chorus_words(int t, char *b);
static void mv_words(int t, int what, char *b);
static void strip_say_at(int t, int id, int32_t val)   /* a track's control just moved: "TRACK 3: CUTOFF DARK 30" */
{
    char b[48] = ": ", v[32];
    if (id == K_MIXLVL) {                    /* (the MIDImix's master) */
        int_text(val, v);
        app_say("MIDIMIX MASTER", v);
        return;
    }
    if (id == K_TSPACE) {
        space_say(t);
        return;
    }
    if (id >= K_TPAN && id <= K_TCDEP) {     /* (0.27) its MOVE: "TRACK 3: PAN LEFT 40" */
        mv_words(t, id - K_TPAN, b);
        say(b);
        return;
    }
    if (id == K_TCHORUS) {                   /* (its CHORUS, the bottom knob; a drum sound's, swept: said once, while it
                                              * shows) */
        chorus_words(t, b);
        if (!trk_drum(t) || !ui.msg_until || !same_text(ui.msg, b))
            say(b);
        return;
    }
    if (id == P_ECHOTIME || id == P_ECHO || id == P_REVERB) {   /* (the song's DELAY TIME, DELAY MIX, REVERB MIX: any
                                              * strip's knob on the EFFECTS layer, no track named, 0.24) */
        par_text_at(id, val, v);
        app_say(PAR[id].word, v);
        return;
    }
    if (id >= P_PITCH && id <= P_PITCH_LAST) {
        value_words(id, val, b + 2);
    } else {
        text_cat(b, strip_word(id));
        text_cat(b, " ");
        value_words(id, val, v);
        text_cat(b, v);
        if (id == PART_PAR[t] && (set.mute >> t & 1u))
            text_cat(b, ", MUTED");
    }
    trk_words(t, b);
}
static void strip_say(int id, int32_t val) { strip_say_at(picked(), id, val); }   /* (the picked track's) */
static int space_of(int t)               /* a track's SPACE: its two sends' middle, as they sound */
{
    return (int)((par_eff(P_SEND + (t & 7)) + par_eff(P_RSEND + (t & 7)) + 1) / 2);
}
static void space_say(int t)             /* "TRACK 3: SPACE 40" */
{
    char b[48] = ": SPACE ", v[8];
    int_text(space_of(t), v);
    text_cat(b, v);
    trk_words(t, b);
}
/* Each track's CHORUS (0.21, the MIDImix's bottom knob, the home page's K3; the owner, 11-25, as COMBO 0.17's: "the
 * chorus instead of the space"), 0..100: its note sound through a chorus of its own (dabke_chorus). A drum sound has
 * none (said); a step held cannot lock it (said); the MIXER's FX takes it out with the sends */
static void chorus_words(int t, char *b) /* "TRACK 3: CHORUS 70"; a drum sound: "TRACK 5: CHORUS ONLY ON A NOTE SOUND"
                                          * (b: 48) */
{
    char v[8];
    trk_name(t, b);
    text_cat(b, ": CHORUS ");
    if (trk_drum(t))
        text_cat(b, "ONLY ON A NOTE SOUND");
    else {
        int_text(set.x.chor[t & 7], v);
        text_cat(b, v);
    }
}
static void chorus_set(int t, int32_t v) /* track t's CHORUS to v */
{
    t &= 7;
    v = clamp(v, 0, 100);
    if (set.x.chor[t] == v)
        return;
    set.x.chor[t] = (uint8_t)v;
    chorus_send(t);
    changed();
}
/* (0.27) MOVE (fm1-organ/docs/midimix-move-1201.md; mvs, dabke.h): each track's PAN, CHOP SPEED and CHOP DEPTH, on any
 * sound (a drum sound's track pans and chops its drums, the rhythm's own on it too, as its level, sends and EQ do). The
 * MIDImix's third layer (BANK RIGHT lit) and the EFFECTS page's MOVE row, after TONE; the background's there (picked:
 * SEL held and the ninth white key) its drum tracks', each moved by as much, their middle shown, as its sends. None can
 * be locked to a step (said, nothing changes, as the CHORUS); a recording track's move as when nothing records */
enum { MV_PAN, MV_SPEED, MV_DEPTH };
static const char *const N_CHOPS[DAB_CHOPS] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const uint8_t CHOP_PULSES[DAB_CHOPS] = {1, 2, 3, 4, 6, 8};   /* (a beat's pulses: dabke.c CHOP_RATE) */
static const char *const MV_WORD[3] = {"PAN", "CHOP SPEED", "CHOP DEPTH"};
static int mv_get(int t, int what) { t &= 7; return what == MV_PAN ? mvs.pan[t] : what == MV_SPEED ? mvs.spd[t] : mvs.dep[t]; }
static int mv_clamp(int what, int v) { return what == MV_PAN ? clamp(v, -50, 50) : what == MV_SPEED ? clamp(v, 0, DAB_CHOPS - 1) : clamp(v, 0, 100); }
static void mv_set(int t, int what, int v)   /* track t's PAN (-50..50), CHOP SPEED (0..5) or CHOP DEPTH (0..100) to v */
{
    t &= 7;
    v = mv_clamp(what, v);
    if (mv_get(t, what) == v)
        return;
    if (what == MV_PAN)
        mvs.pan[t] = (int8_t)v;
    else if (what == MV_SPEED)
        mvs.spd[t] = (uint8_t)v;
    else
        mvs.dep[t] = (uint8_t)v;
    move_send(t);
    sq_changed();                            /* (kept with the sequencer's part) */
}
static int mv_from_cc(int what, int d2)  /* a MIDImix knob (0..127) as PAN (its middle, 63 and 64, the centre), CHOP SPEED
                                          * (six steps, 1/4 at the left), CHOP DEPTH (OFF at the left) */
{
    return what == MV_PAN ? (d2 * 100 + 63) / 127 - 50 : what == MV_SPEED ? d2 * DAB_CHOPS / 128 : (d2 * 100 + 63) / 127;
}
static void mv_value_words(int what, int v, char *b)   /* "LEFT 40", "CENTRE", "RIGHT 100"; "1/16"; "OFF", "60" */
{
    char n[8];
    b[0] = 0;
    if (what == MV_PAN) {
        if (!v) {
            text_cat(b, "CENTRE");
            return;
        }
        text_cat(b, v < 0 ? "LEFT " : "RIGHT ");
        int_text((v < 0 ? -v : v) * 2, n);
        text_cat(b, n);
    } else if (what == MV_SPEED)
        text_cat(b, N_CHOPS[(v < 0 ? 0 : v) % DAB_CHOPS]);
    else if (!v)
        text_cat(b, "OFF");
    else {
        int_text(v, n);
        text_cat(b, n);
    }
}
static void mv_words(int t, int what, char *b)   /* "TRACK 3: PAN LEFT 40", "TRACK 5: CHOP SPEED 1/8T" (b: 48) */
{
    char v[16];
    trk_name(t, b);
    text_cat(b, ": ");
    text_cat(b, MV_WORD[what]);
    text_cat(b, " ");
    mv_value_words(what, mv_get(t, what), v);
    text_cat(b, v);
}
static int mv_bg(void) { return ui.fx_bg; }   /* the MOVE row's knobs are the background's (its drum tracks') */
static int mv_bg_value(int what)         /* the background's: its drum tracks', their middle (none: 0, knob_na says so) */
{
    int t, n = 0, sum = 0;
    for (t = 0; t < DAB_NTRK; t++)
        if (trk_drum(t)) {
            n++;
            sum += mv_get(t, what);
        }
    return !n ? (what == MV_SPEED ? MV_SPD0 : 0) : sum >= 0 ? (sum + n / 2) / n : -((-sum + n / 2) / n);
}
static void mv_turn(int what, int n)     /* the EFFECTS page's MOVE knob turned n clicks: the picked track's (PAN and DEPTH
                                          * two a click, SPEED one), or the background's: each drum track's by as much */
{
    int d = what == MV_SPEED ? n : n * 2, t;
    char b[48];
    if (mv_bg()) {
        char a[32] = "BACKGROUND ";
        int any = 0;
        for (t = 0; t < DAB_NTRK; t++)
            if (trk_drum(t)) {
                any = 1;
                mv_set(t, what, mv_get(t, what) + d);
            }
        if (!any) {
            say("NO TRACK HAS A DRUM SOUND");
            return;
        }
        text_cat(a, MV_WORD[what]);
        mv_value_words(what, mv_bg_value(what), b);
        app_say(a, b);
        return;
    }
    t = picked();
    mv_set(t, what, mv_get(t, what) + d);
    mv_words(t, what, b);
    say(b);
}
/* (0.28) ANSWER (dabke.h; fm1-organ/docs/answer-1201.md; RAGA MEOW 0.29's design and words): the EDIT page's three rows
 * after the MIXER (EDIT, then EDIT again: STEPS, SCENE, MIXER, then ANSWER, ANSWER MIX, ANSWER VOICES; or SELECT). ANSWER:
 * ANSWER (OFF, ON, ARP), ARP RATE (QUARTERS .. 32NDS, 8THS as it starts), CHANCE (30 %), ATTACK (0.35, where REVERSES
 * was: 5 MS). ANSWER MIX: REVERB
 * DECAY (the reverb's SIZE, the whole song's, said as its time), REVERB AMT (the cloud's own send into the reverb, 30 %),
 * CLOUD (its level, 70), MAIN (the picked track's LEVEL: the core's). ANSWER VOICES: each voice's sound, any of DABKE's
 * (the owner, 12-01: "whatever I'm playing it can answer with the instrument that I want"): the thirteen instruments
 * alone, then the ready sounds with a sound of their own (MIJWIZ BUZZ, FAST LEAD ...: the others are their instrument's),
 * then the MY SOUNDs kept; VOICE 1 QANUN, VOICE 2 OUD, VOICE 3 ORGAN as it starts. Kept with the jam: in MOVE's spare
 * room (mv_t rsv, zeros in 0.27's), so the sequencer's object and every jam stay as long as ever and a 0.27 put back keeps
 * its MOVE: rsv[1] ANSWER | ARP RATE << 2 | 0x80 (ANSWER's here: 0.28; without it, a session or a jam from before: ANSWER
 * OFF, the rest at its starts), rsv[2..5] CHANCE, ATTACK (REVERSES' up to 0.34), REVERB AMT, CLOUD, rsv[0], rsv[6],
 * rsv[7] the three voices' sounds (an instrument MD_*, AN_READY + a ready sound, AN_OWN + a MY SOUND's place) */
enum { A_ON, A_RATE, A_CHANCE, A_REV, A_AMT, A_CLOUD, A_V1, A_V2, A_V3, A_DLY, A_N };
#define AN_HERE 0x80u                    /* (rsv[1]: ANSWER's values are here) */
#define AN_READY 32                      /* (a voice's sound: AN_READY + a ready sound, AN_OWN + a MY SOUND's place) */
#define AN_OWN 100
#define AN_VOFF 255                      /* (0.30) a voice OFF, its knob's first place (left of the first instrument): above
                                          * every sound a voice had before, so every save before keeps its voices */
#define AN_V30 0x40u                     /* (0.30, rsv[1]) CHANCE starts at 100 %: a session or a jam of 0.28 or 0.29 without
                                          * it, ANSWER OFF and CHANCE at 30 % (its old start, never set): CHANCE 100 % */
static const uint8_t A_START[A_N] = {DAB_ANS_OFF, 1, 100, 0, 30, 70, MD_QANUN, MD_OUD, MD_ORGAN, 0};   /* (0.30: CHANCE 100 %,
                                          * the owner's 12-02 "I want them all to play the same note I play every time I
                                          * press the key"; 30 up to 0.29) */
static const uint8_t A_TOP[A_N] = {DAB_ANS_ARP, 5, 100, 100, 100, 100, 255, 255, 255, 3};
static const char *const N_ANSWER[3] = {"OFF", "ON", "ARP"};
static const char *const A_WORD[A_N] = {"ANSWER", "ANSWER ARP RATE", "CHANCE", "ANSWER ATTACK", "REVERB AMT", "CLOUD", "VOICE 1",
                                        "VOICE 2", "VOICE 3", "DELAY"};
static const uint8_t A_AT[A_N] = {1, 1, 2, 3, 4, 5, 0, 6, 7, 4};   /* (each one's byte in rsv; 0.32: DELAY in the top bits of
                                          * rsv[4] and rsv[5], REVERB AMT's and CLOUD's, 0 in every record before: TOGETHER) */
static int an_get(int k)                 /* one of ANSWER's values, as kept */
{
    const uint8_t *r = mvs.rsv;
    if (k == A_DLY)                      /* (0.32) DELAY: 0 TOGETHER .. 3 WIDE */
        return (r[4] >> 7 & 1) | (r[5] >> 7 & 1) << 1;
    if (k == A_AMT || k == A_CLOUD)
        return r[A_AT[k]] & 0x7F;
    return k == A_ON ? r[1] & 3 : k == A_RATE ? r[1] >> 2 & 7 : k > A_RATE && k < A_N ? r[A_AT[k]] : 0;
}
static void an_put(int k, int v)         /* (in its range) */
{
    uint8_t *r = mvs.rsv;
    v = clamp(v, 0, A_TOP[k]);
    if (k == A_ON)
        r[1] = (uint8_t)((r[1] & ~3u) | (uint32_t)v);
    else if (k == A_RATE)
        r[1] = (uint8_t)((r[1] & ~0x1Cu) | (uint32_t)v << 2);
    else if (k == A_DLY) {
        r[4] = (uint8_t)((r[4] & 0x7Fu) | ((uint32_t)v & 1u) << 7);
        r[5] = (uint8_t)((r[5] & 0x7Fu) | ((uint32_t)v >> 1 & 1u) << 7);
    } else if (k == A_AMT || k == A_CLOUD)
        r[A_AT[k]] = (uint8_t)((r[A_AT[k]] & 0x80u) | (uint32_t)v);
    else if (k > A_RATE && k < A_N)
        r[A_AT[k]] = (uint8_t)v;
}
static int an_ready_own(int k)           /* ready sound k has a sound of its own as a voice's (not its instrument's name:
                                          * MIJWIZ BUZZ, FAST LEAD, WHISTLE LEAD, SQUARE LEAD, BUZUQ TREMOLO, SAZ, QANUN
                                          * TREMOLO, WEDDING ZURNA, CASSETTE MIJWIZ, SHAABI LEAD) */
{
    int m;
    for (m = 0; m < MD_COUNT; m++)
        if (same_text(PRESETS[k].name, MODEL_NAME[m]))
            return 0;
    return 1;
}
static int an_sound_ok(int c)            /* a voice's sound that is there (a MY SOUND: kept) */
{
    return c < MD_COUNT || (c >= AN_READY && c < AN_READY + NPRESET && an_ready_own(c - AN_READY)) ||
           (c >= AN_OWN && c < AN_OWN + NKEPT && kept.used[c - AN_OWN]);
}
static int an_sound(int i)               /* voice i's sound as it plays (one no longer there: its start; 0.30: AN_VOFF, OFF) */
{
    int c = an_get(A_V1 + i);
    return c == AN_VOFF || an_sound_ok(c) ? c : A_START[A_V1 + i];
}
static int an_sound_pos(int c, int *n)   /* its place in the voices' list (0.30: OFF first; the instruments, the ready
                                          * sounds of their own, the MY SOUNDs kept); n: how many */
{
    int k, at = 1, pos = 0;
    for (k = 0; k < AN_OWN + NKEPT; k++) {
        if (!an_sound_ok(k))
            continue;
        if (k == c)
            pos = at;
        at++;
        if (k == MD_COUNT - 1) k = AN_READY - 1;   /* (then the ready sounds) */
        else if (k == AN_READY + NPRESET - 1) k = AN_OWN - 1;   /* (then the MY SOUNDs) */
    }
    *n = at;
    return pos;
}
static int an_sound_at(int pos)          /* the list's pos-th */
{
    int k, at = 1;
    if (pos <= 0)                            /* (0.30: OFF) */
        return AN_VOFF;
    for (k = 0; k < AN_OWN + NKEPT; k++) {
        if (an_sound_ok(k) && at++ == pos)
            return k;
        if (k == MD_COUNT - 1) k = AN_READY - 1;
        else if (k == AN_READY + NPRESET - 1) k = AN_OWN - 1;
    }
    return MD_QANUN;
}
static void an_sound_name(int c, char *b)   /* "QANUN", "MIJWIZ BUZZ", "MY SOUND 2"; (0.30) "OFF" */
{
    b[0] = 0;
    if (c == AN_VOFF)
        text_cat(b, "OFF");
    else if (c < MD_COUNT)
        text_cat(b, MODEL_NAME[c]);
    else if (c < AN_OWN)
        text_cat(b, PRESETS[(c - AN_READY) % NPRESET].name);
    else {
        char d[4] = {(char)('1' + (c - AN_OWN) % NKEPT), 0};
        text_cat(b, "MY SOUND ");
        text_cat(b, d);
    }
}
static void an_defaults(void)            /* ANSWER at its starts: OFF (as a session before it, the sound 0.27's) */
{
    int k;
    for (k = 0; k < 8; k++)
        mvs.rsv[k] = 0;
    mvs.rsv[1] = AN_HERE | AN_V30;
    for (k = 0; k < A_N; k++)
        an_put(k, A_START[k]);
}
static void an_sane(void)                /* (MOVE's as loaded, or a jam's) ANSWER's not there (0.27's zeros): at its starts; a
                                          * value out of its range: at its start (a voice's sound no longer there plays its
                                          * start: an_sound) */
{
    int k;
    if (!(mvs.rsv[1] & AN_HERE)) {
        an_defaults();
        return;
    }
    mvs.rsv[1] &= (uint8_t)(AN_HERE | AN_V30 | 0x1Fu);   /* (the bits no value has: none) */
    for (k = 0; k < A_N; k++)
        if (an_get(k) > A_TOP[k])
            an_put(k, A_START[k]);
    if (!(mvs.rsv[1] & AN_V30)) {            /* (0.30) one of 0.28 or 0.29: ANSWER OFF, CHANCE at its old start (never set):
                                              * at the new; moved, or ANSWER on: as kept */
        if (an_get(A_ON) == DAB_ANS_OFF && an_get(A_CHANCE) == 30)
            an_put(A_CHANCE, A_START[A_CHANCE]);
        mvs.rsv[1] |= AN_V30;
    }
}
static const int8_t AN_DB[MD_COUNT] = DAB_AN_DB;   /* each instrument's answers' gain, dB x 10 (dabke.h) */
static void an_voice_send(int i)         /* voice i's sound to the engine: an instrument alone (plain), or a ready sound's or
                                          * a MY SOUND's instrument and knobs; its instrument's gain */
{
    static const uint8_t ID[7] = {P_TONE, P_BUZZ, P_DETUNE, P_BREATH, P_BODY, P_ATTACK, P_RELEASE};
    sound_t o;                               /* (on the stack: the RAM's own room is small) */
    int c = an_sound(i), m, j;
    float kn[7];
    if (c == AN_VOFF) {                      /* (0.30: OFF, it never plays) */
        dabke_answer_voice(i, DAB_AN_OFF, 1.0f, 0);
        return;
    }
    if (c < MD_COUNT) {
        dabke_answer_voice(i, c, fm_exp2f((float)AN_DB[c] * (0.1660964f / 10.0f)), 0);
        return;
    }
    if (c >= AN_OWN)
        o = kept.s[(c - AN_OWN) % NKEPT];
    else
        preset_make((c - AN_READY) % NPRESET, &o);
    m = o.ch[C_MODEL] % MD_COUNT;
    for (j = 0; j < 7; j++) {
        const int16_t *q = sk_slot(&o, ID[j]);
        kn[j] = par_eng(ID[j], q ? *q : PAR[ID[j]].start);
    }
    dabke_answer_voice(i, m, fm_exp2f((float)AN_DB[m] * (0.1660964f / 10.0f)), kn);
}
static void an_send(void)                /* ANSWER to the engine: its settings with the core (the picked track), each voice's
                                          * sound and its gain */
{
    int i;
    dabke_answer(picked(), an_get(A_ON), ARP_RATE[an_get(A_RATE) % 6], an_get(A_CHANCE), an_get(A_REV), an_get(A_AMT),
                 an_get(A_CLOUD));
    dabke_answer_delay(an_get(A_DLY));       /* (0.32) */
    for (i = 0; i < DAB_NANS; i++)
        an_voice_send(i);
}
static void an_value_words(int k, int v, char *b)   /* "ON", "8THS", "30 %", "5 MS" (ATTACK), "70", "QANUN" */
{
    char n[8];
    b[0] = 0;
    switch (k) {
    case A_ON: text_cat(b, N_ANSWER[v % 3]); return;
    case A_RATE: text_cat(b, N_ARPR[v % 6]); return;
    case A_V1: case A_V2: case A_V3: an_sound_name(v == AN_VOFF || an_sound_ok(v) ? v : A_START[k], b); return;
    case A_DLY: {                        /* (0.32) */
        static const char *const W[4] = {"TOGETHER", "SMALL", "MEDIUM", "WIDE"};
        text_cat(b, W[v & 3]);
        return;
    }
    case A_REV: {                        /* (0.35) the answer's ATTACK: "5 MS" (its start as ever) .. "2.0 S"; (0.37) in
                                          * RAGA MEOW 0.44's format (its ATTACK's: from a second, to the nearest tenth;
                                          * up to 0.36 the tenth cut) */
        float ms = 5.0f * fm_exp2f(8.64386f * (float)v * 0.01f);
        int_text((int32_t)(ms < 1000.0f ? ms + 0.5f : ms / 100.0f + 0.5f), b);
        if (ms >= 1000.0f) {
            char *p = b;
            while (*p)
                p++;
            p[1] = 0;
            p[0] = p[-1];
            p[-1] = '.';
            text_cat(b, " S");
        } else
            text_cat(b, " MS");
        return;
    }
    case A_CHANCE:
    case A_AMT:
        int_text(v, n);
        text_cat(b, n);
        text_cat(b, " %");
        return;
    default:
        int_text(v, b);
        return;
    }
}
static void an_decay_words(char *b)      /* REVERB DECAY: the reverb's ring as its kind and SIZE make it, "1.6 S" (dabke.c
                                          * reverb_ctl's T60) */
{
    float sz = (float)set.x.rv[1] * 0.01f, t60 = 0.7f + 7.3f * sz * sz;
    int ty = set.x.rv[0], d;
    char n[8];
    if (ty == DAB_RVB_ROOM)
        t60 = 0.25f + 0.85f * sz * sz;
    else if (ty == DAB_RVB_TEMPLE)
        t60 = 3.0f + 9.0f * sz;
    d = (int)(t60 * 10.0f + 0.5f);
    b[0] = 0;
    int_text(d / 10, b);
    n[0] = '.';
    n[1] = (char)('0' + d % 10);
    n[2] = ' ';
    n[3] = 'S';
    n[4] = 0;
    text_cat(b, n);
}
static int an_k(int id) { return id == K_ANSWER ? A_ON : id == K_ARATE ? A_RATE : id == K_ACHANCE ? A_CHANCE : id == K_AREV
                                 ? A_REV : id == K_AAMT ? A_AMT : id == K_ACLOUD ? A_CLOUD : id >= K_AV1 && id <= K_AV3
                                 ? A_V1 + id - K_AV1 : id == K_ADLY ? A_DLY : -1; }   /* (an id's place among ANSWER's kept values; -1 none) */
static void an_turn(int id, int n)       /* one of ANSWER's knobs turned n clicks: ANSWER and ARP RATE a step a click (to
                                          * their ends), CHANCE, ATTACK, REVERB AMT and CLOUD two a click (as every knob
                                          * of a hundred of DABKE's), the voices' instruments round and round; REVERB
                                          * DECAY the reverb's SIZE (a click a step, as SIZE), MAIN the picked track's LEVEL
                                          * (as the MIXER's); said */
{
    int k = an_k(id), v;
    char b[48] = "", w[24];
    if (id == K_ADECAY) {
        v = clamp(set.x.rv[1] + n, 0, RV_MAX[1]);
        if (v != set.x.rv[1]) {
            set.x.rv[1] = (uint8_t)v;
            rv_send();
            changed();
        }
        an_decay_words(w);
        app_say("REVERB DECAY", w);
        return;
    }
    if (id == K_AMAIN) {
        int pid = PART_PAR[picked()];
        int32_t nv = clamp(knob_next(pid, ctl_from(pid), n), PAR[pid].lo, PAR[pid].hi);
        if (pid == P_DRONE)
            drone_up(n);
        ctl_move(pid, nv);
        int_text(par_eff(pid), w);
        app_say("MAIN", w);
        return;
    }
    if (k < 0)
        return;
    v = an_get(k);
    if (k >= A_V1 && k <= A_V3) {            /* (its sound: the next in the list; 0.31, the owner's 12-02 "it should turn
                                              * off when fully turned the knob and have to reverse the knob to be turned
                                              * on": no further than its ends, OFF fully left, the list's last fully right) */
        int cnt, pos = an_sound_pos(an_sound(k - A_V1), &cnt);
        v = an_sound_at(clamp(pos + n, 0, cnt - 1));
    } else
        v = clamp(v + (k >= A_CHANCE && k <= A_CLOUD ? 2 * n : n), 0, A_TOP[k]);   /* (0.32: DELAY a step a click) */
    if (v != an_get(k)) {
        an_put(k, v);
        an_send();
        sq_changed();                        /* (kept with the sequencer's part, as MOVE) */
    }
    text_cat(b, A_WORD[k]);
    text_cat(b, " ");
    an_value_words(k, k >= A_V1 && k <= A_V3 ? an_sound(k - A_V1) : an_get(k), w);
    text_cat(b, w);
    say(b);
}
/* The background's knobs on the EFFECTS page (SEL held and the ninth white key): its drum tracks' own, all of them
 * together. Its sends, its DRIVE, LOW and HIGH (0.23) show their middle and move each of them by as much; its CHORUS is
 * none (a drum sound has none: "--") */
static int bg_base(int id)               /* the drum tracks' knob a background knob moves (-1: not one of a track's) */
{
    return id == K_BDSEND ? P_SEND : id == K_BRSEND ? P_RSEND : id == K_BDRIVE ? P_TDRIVE : id == K_BLOW ? P_LOWEQ
           : id == K_BHIGH ? P_HIGHEQ : id == K_BMID ? P_MIDEQ : -1;
}
static const char *bg_word(int id)       /* its name */
{
    return id == K_BDSEND ? "DELAY SEND" : id == K_BRSEND ? "REVERB SEND" : id == K_BDRIVE ? "DRIVE" : id == K_BLOW ? "LOW"
           : id == K_BHIGH ? "HIGH" : id == K_BMID ? "MID" : id == K_BCHORUS ? "CHORUS" : "SPACE";
}
static int bg_send(int id)               /* a background knob's value: its drum tracks', their middle (none has a drum
                                          * sound: 0, knob_na says so) */
{
    int t, n = 0, sum = 0, b = bg_base(id);
    for (t = 0; t < DAB_NTRK; t++)
        if (trk_drum(t)) {
            n++;
            sum += b >= 0 ? set.par[b + t] : (set.par[P_SEND + t] + set.par[P_RSEND + t] + 1) / 2;
        }
    return !n ? 0 : sum >= 0 ? (sum + n / 2) / n : -((-sum + n / 2) / n);
}
static void bg_send_say(int id)          /* "BACKGROUND DELAY SEND 30", "BACKGROUND LOW MORE 20" */
{
    char a[32] = "BACKGROUND ", b[32];
    text_cat(a, bg_word(id));
    if (bg_base(id) >= 0)
        value_words(bg_base(id), bg_send(id), b);
    else
        int_text(bg_send(id), b);
    app_say(a, b);
}
static const char *const RV_NAME[DAB_NRVB] = {"ROOM", "HALL", "TEMPLE"};
static void rv_words(int i, int v, char *b, int brief)   /* the reverb's four in words: its kind, SIZE (SMALL, MEDIUM,
                                          * LARGE, HUGE, as RAGA MEOW's), DAMP, PRE in ms */
{
    char n[12];
    b[0] = 0;
    if (i == 0) {
        text_cat(b, RV_NAME[v % DAB_NRVB]);
        return;
    }
    if (i == 1) {
        text_cat(b, v < 25 ? "SMALL" : v < 55 ? "MEDIUM" : v < 80 ? "LARGE" : "HUGE");
        if (brief)
            return;
        text_cat(b, " ");
    }
    int_text(v, n);
    text_cat(b, n);
    if (i == 3)
        text_cat(b, " MS");
}
static void eq_words(int v, char *b)     /* "+3 DB", "-4 DB", "0 DB"; -24: "OFF" (that band out) */
{
    char t[8];
    b[0] = 0;
    if (v <= -24) {
        text_cat(b, "OFF");
        return;
    }
    if (v > 0)
        text_cat(b, "+");
    int_text(v, t);
    text_cat(b, t);
    text_cat(b, " DB");
}
static void strip_touch(int t);
static void cc_moved(int cc, int t, int id, int32_t val)   /* a MIDImix strip's control moved (its CC, its track, its knob,
                                              * its value as it sounds): said, but never a burst of them (above) */
{
    uint32_t now = plat_ms();
    if (ui.cc_live && ui.cc_ctl == cc + 1 && now - ui.cc_at < 1500u) {   /* (the one being said, moving on: its value now) */
        ui.cc_at = now;
        if (id != K_MIXLVL && ui.strip_seq <= ui.pick_seq)   /* (still that strip's: BANK's again after a pick) */
            strip_touch(t);
        strip_say_at(t, id, val);
        return;
    }
    ui.cc_live = 0;
    if (!ui.cc_win_at) {
        ui.cc_win_at = now | 1u;
        ui.cc_n = 0;
        ui.cc_ctl = 0;
    }
    if (ui.cc_ctl != cc + 1 && ui.cc_n < 255u)
        ui.cc_n++;
    ui.cc_ctl = (uint8_t)(cc + 1);
    ui.cc_strip = (uint8_t)t;
    ui.cc_pid = (uint8_t)id;
    ui.cc_val = val;
    ui.cc_at = now;
}
static int steps_free(int t, int from, int to)   /* nothing of his begins on track t's steps from .. to - 1 (playing or
                                                  * kept beyond its length), and no lock is there */
{
    const dabke_status_t *s = dabke_status();
    int i, j, st, q = step_q();
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = sq.lock[i];
        if (l && DAB_LK_TRK(l) == t && DAB_LK_STEP(l) >= from && DAB_LK_STEP(l) < to)
            return 0;
    }
    if (trk_drum(t)) {
        if (s->dedit >> t & 1u)
            for (st = from; st < to && st < DAB_TSTEPS; st++)
                for (j = 0; j < DAB_TLANE; j++)
                    if (s->tpat[t][j][st >> 2] >> ((st & 3) * 2) & 3u)
                        return 0;
        return 1;
    }
    for (i = 0; i < s->trk_n[t] && i < DAB_LOOP_N; i++) {
        int p = (int)DAB_EV_POS(s->trk_ev[t][i]);
        if (p >= from * q && p < to * q)
            return 0;
    }
    return 1;
}
static int length_set(int t, int steps, int played)   /* track t that many steps long (played: a loop as long as it
                                              * was played, in its ticks). 0: it is recording, said, nothing done */
{
    const dabke_status_t *s = dabke_status();
    int P = s->page < 1 ? 16 : s->page, q = step_q(), cur = trk_nsteps(t);
    if (s->rec_track == t) {
        trk_words(t, " IS RECORDING");
        return 0;
    }
    if (steps > cur && steps_free(t, cur, steps)) {   /* longer, into a part with nothing in it: the engine plays there
                                              * again what the track played; its locks the same, so nothing sounds
                                              * different */
        int k, m, full = 0;
        for (k = 0; k < DAB_NLOCK; k++) {
            uint32_t l = sq.lock[k];
            if (l && DAB_LK_TRK(l) == t && DAB_LK_STEP(l) < cur)
                for (m = cur; DAB_LK_STEP(l) + m < steps; m += cur)
                    if (!lk_set(t, DAB_LK_STEP(l) + m, DAB_LK_ID(l), DAB_LK_VAL(l), DAB_LK_TAKE(l)))
                        full = 1;
        }
        if (full)
            lock_full_say();
    }
    dabke_track_len(t, steps > P, trk_loop(t) ? (played ? played : steps * q) : 0);
    ui.wused = 0xFFFFu;
    if (ui.spage * page_steps() >= steps)
        ui.spage = 0;
    return 1;
}
static void length_turn(int n)               /* LENGTH: the picked track a bar long (left), or two (right); a loop played
                                              * live can also be as long as it was played */
{
    const dabke_status_t *s = dabke_status();
    int t = picked(), P = s->page < 1 ? 16 : s->page, q = step_q(), cur = trk_nsteps(t), opt[3], no = 0, i, at = 0, pl = 0;
    char b[40] = ": ", x[8];
    opt[no++] = P;
    if (2 * P <= DAB_TSTEPS)
        opt[no++] = 2 * P;
    if (trk_loop(t) && s->trk_played[t]) {
        pl = (s->trk_played[t] + q - 1) / q;
        for (i = 0; i < no && opt[i] != pl; i++)
            ;
        if (i == no) {                       /* (in its place among them, shortest first) */
            for (i = no; i > 0 && opt[i - 1] > pl; i--)
                opt[i] = opt[i - 1];
            opt[i] = pl;
            no++;
        }
    }
    for (i = 0; i < no; i++)
        if (opt[i] <= cur)
            at = i;
    i = clamp(cur < opt[0] && n > 0 ? n - 1 : at + n, 0, no - 1);
    if (opt[i] != cur && !length_set(t, opt[i], opt[i] == pl ? s->trk_played[t] : 0))
        return;
    int_text(opt[i], x);
    text_cat(b, x);
    text_cat(b, opt[i] == pl && pl != P && pl != 2 * P ? " STEPS, AS PLAYED" : " STEPS");
    trk_words(t, b);
}

/* One of a sound's knobs and choices (the SOUND page's rows 1 to 4, the ORNAMENTS page's 1 and 2, the home page's
 * PLAYING row) on the picked track's sound, when it does nothing there: why (0.23, as the home page's PLAYING row has
 * done since 0.22; RAGA MEOW's "--" with a reason); 0: it does. A lead sound: every one is its own; on the drone's track
 * (track 2, its keys move the drone's note and the drone plays it) its keys' own (PLAY, GLIDE, DOUBLE, PICKING, the
 * ornaments) say so. Any other sound: INSTRUMENT is its own sound in its family. PLAY is its own on every note sound
 * played from keys (dabke.c other_keys), GLIDE its LEGATO's slide there; the drone's track and a drum sound have
 * neither. TRANSPOSE, TUNE, VIB SPEED, VIB DEPTH and BEND RANGE are track 1's for every sound with none of its own
 * (dabke.c: the drone, the left hand and the bass line follow them): on track 1 they count whatever its sound,
 * elsewhere they say so (a bass sound has no vibrato; the drone's track's notes no bend; a drum sound none of them).
 * The rest is a lead sound's alone: the drone, the left hand and the bass line have fixed tones, no DOUBLE or PICKING,
 * no ornaments, no VIB DELAY */
static const char *snd_na(int id)
{
    int t = picked(), f = set.tsnd[t][0], c = id >= K_CH && id < K_CH + NCH ? id - K_CH : -1;
    if ((DAB_SK(id) < 0 && (c < 0 || sc_of(c) < 0)) || c == C_MODEL)
        return 0;
    if (f == SF_LEAD)
        return t == PART_DRONE && (c == C_PLAY || id == P_GLIDE || c == C_DOUBLE || c == C_PICK || c == C_ORN ||
                                   c == C_TRILLTO || id == P_ORNSPEED || id == P_ORNAMOUNT) ? "NOT ON THE DRONE'S TRACK" : 0;
    if (c == C_PLAY || id == P_GLIDE) {
        if (SF_DRUM(f))
            return "ONLY ON A NOTE SOUND";
        return t == PART_DRONE ? "NOT ON THE DRONE'S TRACK" : 0;
    }
    if (id == P_TRANSPOSE || id == P_TUNE || id == P_VIBRATE || id == P_VIBDEPTH || c == C_BEND) {
        if (t == PART_LEAD)
            return 0;
        if (SF_DRUM(f))
            return "ONLY ON A NOTE SOUND";
        if (c == C_BEND)
            return t == PART_DRONE ? "NOT ON THE DRONE'S TRACK" : "TRACK 1'S BEND RANGE MOVES IT";
        if (id == P_TRANSPOSE || id == P_TUNE)
            return id == P_TUNE ? "TRACK 1'S TUNE MOVES IT" : "TRACK 1'S TRANSPOSE MOVES IT";
        return f == SF_BASS ? "NOT ON A BASS SOUND" : "TRACK 1'S VIBRATO MOVES IT";
    }
    return "ONLY ON A LEAD SOUND";
}
static const char *knob_na(int id)       /* a knob that does nothing where it is now: why (RAGA MEOW's "--" with a reason,
                                          * said when it is turned); 0: it does something */
{
    if (snd_na(id))
        return snd_na(id);
    switch (id) {
    case P_ECHOTIME: return set.ch[C_DSYNC] ? "DELAY SYNC SETS THE TIME" : 0;
    case K_TCHORUS: return trk_drum(picked()) ? "ONLY ON A NOTE SOUND" : 0;
    case K_BCHORUS: return "ONLY ON A NOTE SOUND";   /* (the background's: drum sounds, none has a chorus) */
    case K_TPAN:                             /* (0.27) MOVE: any sound's; the background's, none with a drum sound: said */
    case K_TCSPD:
    case K_TCDEP: {
        int t;
        if (!mv_bg())
            return 0;
        for (t = 0; t < DAB_NTRK; t++)
            if (trk_drum(t))
                return 0;
        return "NO TRACK HAS A DRUM SOUND";
    }
    case K_BDSEND:
    case K_BRSEND:
    case K_BDRIVE:
    case K_BLOW:
    case K_BHIGH:
    case K_BMID:
    case K_BSPACE: {
        int t;
        for (t = 0; t < DAB_NTRK; t++)
            if (trk_drum(t))
                return 0;
        return "NO TRACK HAS A DRUM SOUND";
    }
    default: return 0;
    }
}
static void knob_step(int id, int n)
{
    int pid;
    if (id == K_NONE)
        return;
    if (id == K_TCHORUS) {                   /* the picked track's CHORUS: a drum sound has none, a step held cannot lock
                                              * it (both said, nothing changes; the hold is no tap) */
        int t = picked();
        char b[48];
        if (step_held())
            ui.wused |= (uint16_t)(1u << ui.skey);
        if (!trk_drum(t) && step_held()) {
            lock_refuse("CHORUS");
            return;
        }
        if (!trk_drum(t))
            chorus_set(t, set.x.chor[t] + n * 2);
        chorus_words(t, b);
        say(b);
        return;
    }
    if (knob_na(id) && (!step_held() || snd_na(id))) {   /* (it does nothing here: said why, nothing changes; one of a
                                              * sound's, a step held: no lock either, it would hold nothing heard) */
        if (step_held())
            ui.wused |= (uint16_t)(1u << ui.skey);
        say(knob_na(id));
        return;
    }
    pid = strip_id(id) >= 0 ? strip_id(id) : id;
    if (step_held() && id == K_TSPACE) {     /* (SPACE, a step held: both its sends locked there, each moved by as much) */
        int t = picked(), d = n * 2, a = P_SEND + t, b = P_RSEND + t, ia = lk_find(t, ui.sstep, a), ib = lk_find(t, ui.sstep, b);
        step_lock(a, clamp((ia >= 0 ? DAB_LK_VAL(sq.lock[ia]) : par_eff(a)) + d, 0, 100));
        step_lock(b, clamp((ib >= 0 ? DAB_LK_VAL(sq.lock[ib]) : par_eff(b)) + d, 0, 100));
        return;
    }
    if (step_held()) {                       /* a step held: this knob locked on it, from its value there (or as it
                                              * sounds), if it is one a lock can hold */
        if (lk_ok(pid)) {
            int i = lk_find(picked(), ui.sstep, pid);
            step_lock(pid, knob_next(pid, i >= 0 ? DAB_LK_VAL(sq.lock[i]) : par_eff(pid), n));
        } else {
            char b[24];
            const char *label = "";
            knob_value(id, b, &label);
            lock_refuse(id >= K_MUTE && id < K_MUTE + DAB_NPART ? "MUTE" : label);
        }
        return;
    }
    if (id >= K_CH && id < K_CH + NCH) {
        int c = id - K_CH, v = set.ch[c] + n;
        if (c == C_MODEL && instr_other() >= 0) {   /* (INSTRUMENT, the picked track playing no lead sound: its sound
                                              * in its own family, round and round, never a lead sound: 0.23) */
            int t = picked(), f = set.tsnd[t][0], m = fam_size(f);
            fam_put(t, f, ((instr_other() + n) % m + m) % m);
            return;
        }
        if (c == C_MAQAM || c == C_ROOT || c == C_MODEL || c == C_LEFTMODEL || c == C_DRONESND || c == C_BASSMODEL ||
            (c >= C_KICKV && c <= C_RIQV))
            v = (v % ch_count(c) + ch_count(c)) % ch_count(c);   /* (round and round) */
        set_choice(c, v);
        say_choice(c);
        return;
    }
    switch (id) {
    case K_SECOND: {
        int cnt = rhythm_total(), i = ui.r1, k;
        for (k = 0; k < cnt + 1; k++) {
            i += n > 0 ? 1 : -1;
            if (i < -1)
                i = cnt - 1;
            if (i >= cnt)
                i = -1;
            if (i == -1 || (rhythm_valid(i) && i != ui.r0))
                break;
        }
        set_rhythms(ui.r0, i, 0);
        return;
    }
    case K_QDEPTH: {
        int was = set.qdepth, pc;
        set.qdepth = (uint8_t)clamp(set.qdepth + n, 20, 80);
        for (pc = 0; pc < 12; pc++)          /* the keys that were a quarter flat follow */
            if (set.ntune[pc] == -was)
                note_cents(pc, -(int)set.qdepth);
        changed();
        return;
    }
    case K_CENTS:
        note_cents(ui.cur, set.ntune[ui.cur] + n);
        return;
    case K_DRUM:
        ui.drum = (uint8_t)((ui.drum + n + DAB_NDRUM * 100) % DAB_NDRUM);
        ui.ver++;
        return;
    case K_DLEVEL:
        set.dlv[ui.drum] = (uint8_t)clamp(set.dlv[ui.drum] + n * 5, 0, 100);
        drum_send(ui.drum);
        changed();
        return;
    case K_DTUNE:
        set.dtune[ui.drum] = (uint16_t)clamp(set.dtune[ui.drum] + n * 5, 25, 400);
        drum_send(ui.drum);
        changed();
        return;
    case K_DLEN:
        set.dlen[ui.drum] = (uint16_t)clamp(set.dlen[ui.drum] + n * 10, 20, 500);
        drum_send(ui.drum);
        changed();
        return;
    case K_MUTE: case K_MUTE + 1: case K_MUTE + 2: case K_MUTE + 3:
    case K_MUTE + 4: case K_MUTE + 5: case K_MUTE + 6: case K_MUTE + 7:
        part_mute(id - K_MUTE, n < 0);
        return;
    case K_TRACK:                            /* the EDIT page's STEPS row: the track picked */
        if (clamp(set.track + n, 1, DAB_NPART) != set.track)
            track_pick(clamp(set.track + n, 1, DAB_NPART));
        return;
    case K_TSPACE: {                         /* SPACE: the picked track's delay and reverb sends together, each moved by
                                              * as much (at an end, each stops at its own) */
        int t = picked(), d = n * 2, a = P_SEND + t, b = P_RSEND + t;
        ctl_move(a, clamp(ctl_from(a) + d, 0, 100));
        ctl_move(b, clamp(ctl_from(b) + d, 0, 100));
        space_say(t);
        return;
    }
    case K_TPAN:                             /* (0.27) the picked track's MOVE (the background's: each drum track's) */
    case K_TCSPD:
    case K_TCDEP:
        mv_turn(id - K_TPAN, n);
        return;
    case K_BDSEND:                           /* the background's sends: every drum track's, each moved by as much */
    case K_BRSEND:
    case K_BSPACE: {
        int t, any = 0;
        for (t = 0; t < DAB_NTRK; t++)
            if (trk_drum(t)) {
                any = 1;
                if (id != K_BRSEND)
                    set_par(P_SEND + t, set.par[P_SEND + t] + n * 2);
                if (id != K_BDSEND)
                    set_par(P_RSEND + t, set.par[P_RSEND + t] + n * 2);
            }
        if (!any)
            say("NO TRACK HAS A DRUM SOUND");
        else
            bg_send_say(id);
        return;
    }
    case K_BDRIVE:                           /* the background's DRIVE, LOW and HIGH (0.23), MID (0.25): every drum
                                              * track's, each moved by as much (none with a drum sound: said above,
                                              * knob_na) */
    case K_BLOW:
    case K_BHIGH:
    case K_BMID: {
        int t, b = bg_base(id);
        for (t = 0; t < DAB_NTRK; t++)
            if (trk_drum(t))
                set_par(b + t, knob_next(b + t, set.par[b + t], n));
        bg_send_say(id);
        return;
    }
    case K_TFX:                              /* the MIXER: the picked track's effects in (right) or out (left) */
    case K_BFX: {
        int t = picked(), bg = id == K_BFX, out = n < 0;
        if (bg ? set.x.bfx != out : (int)(set.x.tfx >> t & 1u) != out) {
            if (bg)
                set.x.bfx = (uint8_t)out;
            else
                set.x.tfx = (uint8_t)(out ? set.x.tfx | 1u << t : set.x.tfx & ~(1u << t));
            solo_send();
            changed();
        }
        if (bg)
            app_say("BACKGROUND EFFECTS", out ? "OFF" : "ON");
        else
            trk_words(t, out ? ": EFFECTS OFF" : ": EFFECTS ON");
        return;
    }
    case K_TMUTE:                            /* the MIXER: MUTE on (right) or off (left) */
        part_mute(picked(), n > 0);
        return;
    case K_BMUTE:
        if (set.x.bmute != (n > 0)) {
            set.x.bmute = (uint8_t)(n > 0);
            solo_send();
            changed();
        }
        app_say("BACKGROUND MUTE", set.x.bmute ? "ON" : "OFF");
        return;
    case K_TSOLO:                            /* the MIXER: SOLO on (right) or off (left); several: all of them heard */
    case K_BSOLO: {
        int b = id == K_BSOLO ? 8 : picked();
        uint16_t was = ui.solo;
        ui.solo = (uint16_t)(n > 0 ? ui.solo | 1u << b : ui.solo & ~(1u << b));
        if (ui.solo != was) {
            solo_send();
            ui.ver++;
        }
        if (id == K_BSOLO)
            app_say("BACKGROUND SOLO", n > 0 ? "ON" : "OFF");
        else
            trk_words(b, n > 0 ? ": SOLO ON" : ": SOLO OFF");
        return;
    }
    case K_EQLOW:                            /* the MASTER EQ: dB, -24 (OFF) .. +12 */
    case K_EQMID:
    case K_EQHIGH: {
        int i = id - K_EQLOW, v = clamp(set.x.eq[i] + n, -24, 12);
        char b[16];
        static const char *const W[3] = {"EQ LOW", "EQ MID", "EQ HIGH"};
        if (v != set.x.eq[i]) {
            set.x.eq[i] = (int8_t)v;
            eq_send();
            changed();
        }
        eq_words(v, b);
        app_say(W[i], b);
        return;
    }
    case K_RTYPE:                            /* the reverb (0.23, RAGA MEOW's): its kind, SIZE, DAMP, PRE; the song's */
    case K_RSIZE:
    case K_RDAMP:
    case K_RPRE: {
        int i = id - K_RTYPE, v = clamp(set.x.rv[i] + (i ? n : (n > 0) - (n < 0)), 0, RV_MAX[i]);
        char b[24];
        static const char *const W[4] = {"REVERB TYPE", "REVERB SIZE", "DAMP", "PRE DELAY"};
        if (v != set.x.rv[i]) {
            set.x.rv[i] = (uint8_t)v;
            rv_send();
            changed();
        }
        rv_words(i, v, b, 0);
        app_say(W[i], b);
        return;
    }
    case K_TSOUND:                           /* the picked track's sound, as SELECT on the home page */
        track_sound_step(n);
        return;
    case K_NOTE:                             /* the maqam page: the note its CENTS tune */
        ui.cur = (uint8_t)((ui.cur + n + 1200) % 12);
        say_note_tuning(ui.cur);
        ui.ver++;
        return;
    case K_TSEND:                            /* the picked track's strip: its sends, its CUTOFF, its LOW, its pitch, its
                                              * level, its DRIVE and HIGH (0.23) */
    case K_TRSEND:
    case K_TFILT:
    case K_TBASS:
    case K_TPITCH:
    case K_TVOL:
    case K_TDRIVE:
    case K_THIGH:
    case K_TMID:
    {
        int rec = rec_strip(pid);
        int32_t nv = clamp(knob_next(pid, ctl_from(pid), n), PAR[pid].lo, PAR[pid].hi);
        if (pid == P_DRONE)
            drone_up(n);
        ctl_move(pid, nv);
        strip_say(pid, rec ? nv : par_eff(pid));
        return;
    }
    case K_TDRUM: {                          /* the drum a tapped step gets (a drum sound's drums in turn; a note
                                              * sound: the keys' notes, nothing to choose) */
        int t = picked(), f = set.tsnd[t][0], nd = dabke_sound_drums(f);
        char b[40] = ": A TAP ADDS ";
        if (!trk_drum(t) || nd < 1) {
            trk_words(t, ": A TAP ADDS THE KEYS' NOTES");
            return;
        }
        ui.tdrum[t] = (uint8_t)(((ui.tdrum[t] % nd) + n % nd + nd) % nd);
        text_cat(b, DRUM_NAME[dabke_sound_drum(f, ui.tdrum[t])]);
        trk_words(t, b);
        dabke_track_hit(t, ui.tdrum[t], 0);  /* (0.23: the drum it lands on, heard once, as a drum machine's instrument
                                              * picked; in step mode the keys light its steps alone, seq_masks. The owner,
                                              * 11-25: "I choose the drum ... stick, dum, tek, nothing changed") */
        ui.ver++;
        return;
    }
    case K_TLEN:
        length_turn(n);
        return;
    case K_ANSWER: case K_ARATE: case K_ACHANCE: case K_AREV: case K_ADECAY: case K_AAMT: case K_ACLOUD: case K_AMAIN:
    case K_AV1: case K_AV2: case K_AV3: case K_ADLY:   /* (0.28) ANSWER's (0.32: its DELAY) */
        an_turn(id, n);
        return;
    case K_FADE:                             /* the scene fader, as the MIDImix's master: FADE 97 and up is its top */
        ui.fade = (uint8_t)clamp(ui.fade + n, 0, 100);
        master_set((ui.fade * 127 + 99) / 100);
        ui.fade_own = 1;
        return;
    case K_TOPCLR:
        top_clear();
        return;
    }
    if (id == P_DRONE)
        drone_up(n);
    if (IS_KNOB(id))                         /* (a control of the scene: with its fader at the top, its top value) */
        ctl_move(id, knob_next(id, ctl_from(id), n));
}
static DAB41_CODE void sens_value41(char *b, const char **label);
static DAB41_CODE void sens_step41(int n)   /* (0.41) PRESSURE SENS turned: -5 .. +5, the keys' lean read at once. A step
                                          * held: no lock can hold it, said as knob_step says it of any such knob */
{
    if (step_held()) {
        char b[24];
        const char *label;
        sens_value41(b, &label);
        lock_refuse(label);
        return;
    }
    n += sens_get();                         /* (plat.h's clamp, written in: see DAB41_INL) */
    set.x.rsv[0] = (uint8_t)(int8_t)((n < -5 ? -5 : n > 5 ? 5 : n) - 2);
    touch_sens(sens_get());
    changed();
}
static DAB41_CODE void knob_step41(int id, int n)   /* (0.41) a knob turned: knob_step's, PRESSURE SENS's here */
{
    if (id != K_SENS) {
        knob_step(id, n);
        return;
    }
    sens_step41(n);
}

/* (0.42) LOOP SPEED (K_LSPD: the EDIT page's SCENE row, K3): the picked track's loop at HALF, NORMAL or DOUBLE speed, the
 * same notes at the same pitch half or twice as fast, the drums as they are (the engine's, from the next beat:
 * dabke_loop_speed). Turned: left slower, right faster, said "TRACK 2 LOOP SPEED DOUBLE"; on a drum sound, or a note
 * sound with no loop: nothing changes, said why; a step held: no lock can hold it (said, as knob_step says it of such
 * a knob). Its glass "SPEED", its value under it ("--": no loop, it does nothing there) */
static const char S42_LSPD[] DAB42_RO = "LOOP SPEED", S42_SPD[] DAB42_RO = " LOOP SPEED ", S42_HALF[] DAB42_RO = "HALF",
                  S42_NORMAL[] DAB42_RO = "NORMAL", S42_DOUBLE[] DAB42_RO = "DOUBLE", S42_NA[] DAB42_RO = "--",
                  S42_NOLOOP[] DAB42_RO = ": NO LOOP HERE", S42_NOTE[] DAB42_RO = "ONLY ON A NOTE SOUND";
static DAB42_CODE int speed_at42(void)   /* (0.42) LOOP SPEED's place, left to right: 0 HALF, 1 NORMAL, 2 DOUBLE (the
                                         * engine's 1, 0, 2); -1: no loop of a note sound on the picked track */
{
    int t = picked(), s = dabke_loop_speed_of(t);
    if (!trk_loop(t))
        return -1;
    return s == 2 ? 2 : 1 - s;
}
static DAB42_CODE void speed_value42(char *b, const char **label)   /* (0.42) LOOP SPEED's name and value, as knob_value
                                         * gives a knob's */
{
    int o = speed_at42();
    b[0] = 0;
    *label = S42_LSPD;
    text_cat(b, o < 0 ? S42_NA : o == 0 ? S42_HALF : o == 1 ? S42_NORMAL : S42_DOUBLE);
}
static DAB42_CODE void speed_step42(int n)   /* (0.42) LOOP SPEED turned */
{
    int t = picked(), o = speed_at42();
    char b[48];
    if (step_held()) {
        lock_refuse(S42_LSPD);
        return;
    }
    if (o < 0) {
        if (trk_drum(t))
            say(S42_NOTE);
        else {
            trk_name(t, b);
            text_cat(b, S42_NOLOOP);
            say(b);
        }
        return;
    }
    o = o + n < 0 ? 0 : o + n > 2 ? 2 : o + n;
    dabke_loop_speed(t, o == 2 ? 2 : 1 - o);
    trk_name(t, b);
    text_cat(b, S42_SPD);
    text_cat(b, o == 0 ? S42_HALF : o == 1 ? S42_NORMAL : S42_DOUBLE);
    say(b);
    ui.ver++;
}

/* ---- KEEP THE JAM (0.25, one-feel-plan-1201.md B1 and B3, as COMBO 0.25's): SAVE opens it; SELECT picks a place,
 * the DAB_NJAM places, L (the jam he left at the last load or NEW, so neither ever loses one) and NEW; SAVE keeps the
 * whole jam in the place he picked (in use: asked first), as it plays: every setting and track's sound, the maqam and
 * the rhythm, the loops, the steps and the locks, what REC holds, the latched arpeggios, the rhythm running; PLAY
 * loads it (L: that jam back, the one he is in now in L; NEW: a clean jam, the first start's, the one he is in now in
 * L). Loaded while the rhythm runs, or kept as it played: it all plays at once; else PLAY brings it all back. The
 * FM-1's own settings (USB PORT, KEY TOUCH, PRESSURE, PITCH STEPS, the home scene) stay as they are, as the MY SOUNDs
 * kept before do. Written when SAVE or PLAY is pressed there (a flash write stops the sound 14 ms: his moment, as
 * COMBO's). Each jam packed into one store object (app.h: the pool's room is for two places). Up to 0.24 SAVE kept a
 * MY SOUND (KEEP THE SOUND): those kept stay on every track's list ---- */
#define KEEP_L DAB_NJAM                  /* the page's places after the jams: L, NEW */
#define KEEP_NEW (DAB_NJAM + 1)
#define KEEP_N (DAB_NJAM + 2)
#define JAM_MAGIC 0x314A4B44u            /* "DKJ1" */
typedef struct {                         /* what plays, kept with a jam beside its settings and sequencer's part */
    uint8_t jplay;                       /* the rhythm ran as it was kept */
    uint8_t loop_off;                    /* the loops SEQ had stopped, a bit each */
    uint8_t arpn[DAB_NTRK];              /* each latched arpeggio's notes (or PLAY's stop kept them), for PLAY to bring back */
    uint8_t arp[DAB_NTRK][16];
    uint8_t rsv[6];
} jx_t;
typedef struct {                         /* a jam's head, before its bytes packed (two kinds of run: app.c jam_pack) */
    uint32_t magic;
    uint16_t set_size, seq_size, jx_size, packed;   /* its parts as kept (a later version's may be longer) */
    int16_t tempo;                       /* (the page's label, read without unpacking) */
    char rhy[24];
    uint16_t mv_size;                    /* (0.27) its fourth part, MOVE (mv_t), after the extras: 0 in a jam from before
                                          * (these two bytes were 0 there): it loads with every track's PAN at the centre and
                                          * no CHOP. (0.26 refuses a jam with it: the place stays in use, never written
                                          * over without asking) */
} jhead_t;
_Static_assert(sizeof(jhead_t) == 40u, "a jam's head");
static jx_t jx;
static uint8_t jam_used[KEEP_N];         /* (the places and L: a jam there) */
static char jam_rhy[KEEP_N][24];
static int16_t jam_tempo[KEEP_N];
static uint8_t jam_stats[2];             /* (the simulator's checks: a jam that did not fit, a load that did not read) */
static int keep_obj(int p) { return p == KEEP_L ? OBJ_LAST : OBJ_JAM0 + p; }
static int jam_total(void) { return (int)(sizeof set + sizeof sq + sizeof jx + sizeof mvs); }
static uint8_t *jam_at(int pos)          /* the jam's byte at pos: the settings, the sequencer's part, the extras, MOVE
                                          * (0.27) in a row */
{
    if (pos < (int)sizeof set)
        return (uint8_t *)&set + pos;
    pos -= (int)sizeof set;
    if (pos < (int)sizeof sq)
        return (uint8_t *)&sq + pos;
    pos -= (int)sizeof sq;
    if (pos < (int)sizeof jx)
        return (uint8_t *)&jx + pos;
    return (uint8_t *)&mvs + (pos - (int)sizeof jx);
}
static int jam_pack(uint8_t *out)        /* the jam as it is now (set, sq, jx) into out: a head, then runs of zeros (one
                                          * byte, 0x80 + n - 1) and of other bytes (0x00 + n - 1, then the bytes), n up
                                          * to 128. Its length; 0: more than an object holds (some 5 KB of notes and
                                          * locks: then nothing is kept, said) */
{
    jhead_t *h = (jhead_t *)out;
    int o = (int)sizeof *h, pos = 0, total = jam_total(), max = (int)PLAT_STORE_MAX, z, l, i;
    while (pos < total) {
        for (z = 0; pos + z < total && z < 128 && *jam_at(pos + z) == 0; z++)
            ;
        if (z) {
            if (o + 1 > max)
                return 0;
            out[o++] = (uint8_t)(0x7F + z);
            pos += z;
            continue;
        }
        for (l = 0; pos + l < total && l < 128 && !(*jam_at(pos + l) == 0 && (pos + l + 1 >= total || *jam_at(pos + l + 1) == 0));
             l++)
            ;
        if (o + 1 + l > max)
            return 0;
        out[o++] = (uint8_t)(l - 1);
        for (i = 0; i < l; i++)
            out[o++] = *jam_at(pos + i);
        pos += l;
    }
    h->magic = JAM_MAGIC;
    h->set_size = (uint16_t)sizeof set;
    h->seq_size = (uint16_t)sizeof sq;
    h->jx_size = (uint16_t)sizeof jx;
    h->packed = (uint16_t)(o - (int)sizeof *h);
    h->tempo = set.par[P_TEMPO];
    memcpy(h->rhy, set.rhy[0], sizeof h->rhy);
    h->rhy[23] = 0;
    h->mv_size = (uint16_t)sizeof mvs;
    return o;
}
static void mv_defaults(void);
static int jam_unpack(const uint8_t *in, int n, int write)   /* a jam of n bytes: 1 if it unpacks to exactly its parts
                                          * (write 0: only checked; 1: into set, sq, jx and MOVE; a jam from before 0.27,
                                          * with no MOVE part: MOVE at its start) */
{
    const jhead_t *h = (const jhead_t *)in;
    int total = jam_total(), pos = 0, i = (int)sizeof *h, k;
    if (n < (int)sizeof *h || h->magic != JAM_MAGIC || h->set_size != sizeof set || h->seq_size != sizeof sq ||
        h->jx_size != sizeof jx || (h->mv_size != sizeof mvs && h->mv_size != 0) || (int)h->packed != n - (int)sizeof *h)
        return 0;
    if (!h->mv_size) {                   /* (0.27: from before, no MOVE part) */
        total -= (int)sizeof mvs;
        if (write)
            mv_defaults();
    }
    while (i < n) {
        int c = in[i++];
        if (c >= 0x80) {
            k = c - 0x7F;
            if (pos + k > total)
                return 0;
            while (k--) {
                if (write)
                    *jam_at(pos) = 0;
                pos++;
            }
        } else {
            k = c + 1;
            if (i + k > n || pos + k > total)
                return 0;
            while (k--) {
                if (write)
                    *jam_at(pos) = in[i];
                pos++;
                i++;
            }
        }
    }
    return pos == total;
}
static void jam_info(int p, const jhead_t *h)   /* what the page says of place p (or L) */
{
    jam_used[p] = 1;
    memcpy(jam_rhy[p], h->rhy, 24);
    jam_rhy[p][23] = 0;
    jam_tempo[p] = h->tempo;
}
static void jam_scan(void)               /* which places (and L) hold a jam: their heads */
{
    int p;
    for (p = 0; p <= KEEP_L; p++) {
        jhead_t h;
        jam_used[p] = 0;
        if (plat_store_head((uint32_t)keep_obj(p), &h, sizeof h) == (int)sizeof h && h.magic == JAM_MAGIC)
            jam_info(p, &h);
    }
}
static void jam_label(int p, char *b)    /* "PLACE 1: DABKE SYRIA 140", "L: MAQSUM 120", "NEW: A CLEAN JAM" (b: 48) */
{
    char n[8];
    b[0] = 0;
    if (p == KEEP_NEW) {
        text_cat(b, "NEW: A CLEAN JAM");
        return;
    }
    if (p == KEEP_L)
        text_cat(b, "L: ");
    else {
        char d[4] = {(char)('1' + p), ':', ' ', 0};
        text_cat(b, "PLACE ");
        text_cat(b, d);
    }
    if (!jam_used[p]) {
        text_cat(b, p == KEEP_L ? "NOTHING IN IT YET" : "FREE");
        return;
    }
    text_cat(b, jam_rhy[p]);
    text_cat(b, " ");
    int_text(jam_tempo[p], n);
    text_cat(b, n);
}
static void jam_extras(void)             /* what plays now, into the extras and set.x's frozen tracks (as COMBO 0.34's
                                          * jam_keep): the rhythm running, the loops stopped, the frozen tracks' notes (or
                                          * PLAY's stop kept them), each latched arpeggio's set (or PLAY's stop kept it) */
{
    const dabke_status_t *s = dabke_status();
    int t, k;
    memset(&jx, 0, sizeof jx);
    jx.jplay = s->running;
    jx.loop_off = s->loop_off;
    set.x.frz = (uint8_t)(s->frozen | ui.kept_frozen);
    for (t = 0; t < DAB_NTRK; t++) {
        if (s->frozen >> t & 1u) {           /* (frozen now: its notes; PLAY's stop kept: set.x's as it kept them) */
            set.x.frz_n[t] = s->fz_n[t] > 4 ? 4 : s->fz_n[t];
            memcpy(set.x.frz_note[t], s->fz_note[t], 4);
        }
        if (((s->tarp_lat >> t & 1u) || (ui.kept_arp >> t & 1u)) && (set.tarp >> t & 1u)) {
            int n = s->tarp_n[t] ? s->tarp_n[t] : s->tarp_kn[t];
            jx.arpn[t] = (uint8_t)(n > 16 ? 16 : n);
            for (k = 0; k < 16; k++)
                jx.arp[t][k] = s->tarp_set[t][k];
        }
    }
}
static int dev_ch(int c)                 /* the FM-1's own settings: a jam loaded or a new one leaves them as they are */
{
    return c == C_USB || c == C_TOUCH || c == C_PRESS || c == C_PSTEPS || c == C_SCENE || c == C_PANEL;
}
static uint8_t dev_keep[NCH];
static void dev_take(void)
{
    int c;
    for (c = 0; c < NCH; c++)
        dev_keep[c] = set.ch[c];
}
static void dev_give(void)
{
    int c;
    for (c = 0; c < NCH; c++)
        if (dev_ch(c))
            set.ch[c] = dev_keep[c];
}
static uint8_t dev_sens DAB41_BSS;      /* (0.41) PRESSURE SENS's, kept with them as RAGA MEOW keeps its C_SENS: taken just
                                          * before dev_take (live_to_l41), given back just after dev_give (seq_sane41) */
static void seq_sane(void);
static DAB41_CODE void seq_sane41(void)  /* (0.41) jam_apply's: PRESSURE SENS given back (dev_give, just before, gave the
                                          * others), then seq_sane */
{
    set.x.rsv[0] = dev_sens;
    seq_sane();
}
static int bring_back(int fresh);
static void steps_let_go(void);
DAB45_CODE void push_all45(void);        /* (0.45: the file's end) */
DAB47_CODE void seq_sane47(void);        /* (0.47: keep47.h) */
DAB47_CODE void jam_label47(int p, char *b);
static void jam_apply(int ok, int was)   /* a jam just read into set, sq and jx (dev_take before; ok 0: none, the first
                                          * start's jam): to the engine and the pages, whatever played stopped first; was:
                                          * the rhythm ran (then, or kept as it played, it all plays at once; else PLAY
                                          * brings it all back) */
{
    int t, k;
    dabke_panic();                           /* (the notes, a recording, what REC held, the arpeggios, the rhythm: off) */
    dabke_lock_clear(-1, 0);                 /* (every lock on the audio side gone: the jam's fed again, app_frame) */
    for (t = 0; t < DAB_NTRK; t++)
        dabke_loop_off(t, 0);
    if (!ok || !settings_sane()) {           /* (none, or not readable: the first start's, as on a new FM-1) */
        settings_defaults();
        memset(&sq, 0, sizeof sq);
        sq.magic = SEQ_MAGIC;
        sq.size = (uint16_t)sizeof sq;
        memset(&jx, 0, sizeof jx);
        mv_defaults();                       /* (0.27: MOVE at its start) */
        ok = 0;
    }
    mv_sane();
    dev_give();
    set.rhy[0][23] = set.rhy[1][23] = 0;
    ((void)seq_sane41, seq_sane47)();        /* (0.47: the tempo that played last first: keep47.h) */
    view_load();
    push_all45();                            /* (0.45: push_all, then L's jam kept, and room for what follows) */
    if (!ok) {                               /* (the first ready sound on track 1, as a first start) */
        preset_give(0);
        set.sound = 0;
    }
    for (t = 0; t < DAB_NTRK; t++)
        if (jx.loop_off >> t & 1u)
            dabke_loop_off(t, 1);
    ui.kept_frozen = set.x.frz;
    ui.frz_seen = 0;
    ui.kept_arp = 0;
    for (t = 0; t < DAB_NTRK; t++)           /* (its latched arpeggios: kept in the engine, for PLAY to bring back) */
        if (jx.arpn[t] && (set.tarp >> t & 1u)) {
            for (k = 0; k < jx.arpn[t] && k < 16; k++)
                dabke_arp(t, DAB_ARPX_KEEP, (float)jx.arp[t][k]);
            ui.kept_arp |= (uint8_t)(1u << t);
        }
    ui.run_kept = 1;                         /* (a jam's PLAY starts its rhythm with the rest, as COMBO 0.34's) */
    steps_let_go();
    ui.save = 0;
    ui.keep_ask = 0;
    ui.rec_was = -1;
    memset(ui.loop_seen, 0, sizeof ui.loop_seen);
    set_dirty = sq_dirty = 1;                /* (the session it is now: saved in the next quiet moment) */
    set_changed_at = plat_ms();
    ui.ver++;
    if (was || jx.jplay) {
        dabke_answer(picked(), an_get(A_ON), ARP_RATE[an_get(A_RATE) % 6], an_get(A_CHANCE), an_get(A_REV), an_get(A_AMT),
                     an_get(A_CLOUD));       /* (0.39, the answer-lock review's 3: this jam's picked track and ANSWER before
                                              * its frozen tracks come back, so a lock forms on its picked track; up to 0.38
                                              * they came after, app_frame, and the track picked in the jam before locked) */
        bring_back(1);
    }
}
static int live_to_l(void)               /* the jam he is in packed into L, before a load or NEW: 1 done; 0: it could not
                                          * be (too big for an object, the flash refused: said), nothing changes */
{
    uint8_t frz = set.x.frz, frzn[DAB_NTRK], fn[DAB_NTRK][4];
    int n, ok;
    memcpy(frzn, set.x.frz_n, sizeof frzn);
    memcpy(fn, set.x.frz_note, sizeof fn);
    jam_extras();
    n = jam_pack(jam_buf);
    set.x.frz = frz;
    memcpy(set.x.frz_n, frzn, sizeof frzn);
    memcpy(set.x.frz_note, fn, sizeof fn);
    ok = n > 0 && !store_hold && plat_store_save(OBJ_LAST, jam_buf, (uint32_t)n) == 0;
    if (!ok) {
        jam_stats[0]++;
        app_say(n ? "COULD NOT KEEP IT" : "TOO MANY NOTES TO KEEP", "NOTHING CHANGED");
        return 0;
    }
    jam_info(KEEP_L, (const jhead_t *)jam_buf);
    return 1;
}
static DAB41_CODE int live_to_l41(void)   /* (0.41) live_to_l, then PRESSURE SENS taken with the FM-1's own settings
                                          * (jam_load's and jam_new's dev_take comes next) */
{
    int ok = live_to_l();
    dev_sens = set.x.rsv[0];
    return ok;
}
static void jam_keep(int p)              /* SAVE on a place (asked first if in use): the jam as it plays kept there */
{
    uint8_t frz = set.x.frz, frzn[DAB_NTRK], fn[DAB_NTRK][4];
    char b[48], a[56] = "KEPT IN ";
    int n, ok;
    memcpy(frzn, set.x.frz_n, sizeof frzn);
    memcpy(fn, set.x.frz_note, sizeof fn);
    jam_extras();
    n = jam_pack(jam_buf);
    set.x.frz = frz;
    memcpy(set.x.frz_n, frzn, sizeof frzn);
    memcpy(set.x.frz_note, fn, sizeof fn);
    ok = n > 0 && !store_hold && plat_store_save((uint32_t)keep_obj(p), jam_buf, (uint32_t)n) == 0;
    ui.save = 0;
    ui.keep_ask = 0;
    ui.ver++;
    if (!ok) {
        jam_stats[0]++;
        app_say(n ? "COULD NOT KEEP IT" : "TOO MANY NOTES TO KEEP", n ? "THE FLASH REFUSED" : "CLEAR A LOOP OR LOCKS");
        return;
    }
    jam_info(p, (const jhead_t *)jam_buf);
    jam_label(p, b);
    text_cat(a, b + 6);                      /* ("KEPT IN 1: DABKE SYRIA 140") */
    say(a);
}
static int jam_read(int p, int *n)       /* place p's jam (or L's) into jam_buf2, checked: 1 */
{
    *n = plat_store_load((uint32_t)keep_obj(p), jam_buf2, PLAT_STORE_MAX);
    return jam_unpack(jam_buf2, *n, 0);
}
static void jam_load(int p)              /* PLAY on a place (or SAVE twice on L): its jam; the one he is in, in L */
{
    char b[48];
    int n, was = dabke_status()->running;
    if (!jam_used[p]) {
        if (p == KEEP_L)
            app_say("NOTHING IN L YET", 0);
        else {
            jam_label(p, b);
            app_say(b, "NOTHING TO LOAD");
        }
        return;
    }
    if (!jam_read(p, &n)) {
        jam_stats[1]++;
        app_say("THAT JAM COULD NOT BE READ", "NOTHING CHANGED");
        return;
    }
    ((void)jam_label, jam_label47)(p, b);    /* (what it is: L's changes now; 0.47: at the tempo that plays, keep47.h) */
    if (!live_to_l41())                      /* (the one he is in, into L first: a load never loses a jam) */
        return;
    dev_take();
    jam_unpack(jam_buf2, n, 1);
    jam_apply(1, was);
    app_say("LOADED", p == KEEP_L ? b : b + 6);
}
static void jam_new(void)                /* PLAY on NEW (or SAVE twice there): a clean jam, as a first start's; the one he
                                          * is in, in L */
{
    if (!live_to_l41())
        return;
    dev_take();
    jam_apply(0, 0);
    app_say("NEW JAM", "THE ONE BEFORE IS IN L");
}
static void keep_save(void)              /* SAVE on KEEP THE JAM: keep it in the place (in use: asked first, SAVE again
                                          * replaces it); on L: asked, then L loaded; on NEW: asked, then a new jam */
{
    char b[48];
    if (ui.slot == KEEP_L || ui.slot == KEEP_NEW) {
        if (ui.slot == KEEP_L && !jam_used[KEEP_L])
            app_say("NOTHING IN L YET", 0);
        else if (!ui.keep_ask) {
            ui.keep_ask = 1;
            app_say(ui.slot == KEEP_L ? "LOAD L?" : "START A NEW JAM?", "SAVE AGAIN OR PLAY");
        } else if (ui.slot == KEEP_L)
            jam_load(KEEP_L);
        else
            jam_new();
        ui.ver++;
        return;
    }
    if (jam_used[ui.slot] && !ui.keep_ask) {
        char t[4] = {(char)('1' + ui.slot), 0};
        ui.keep_ask = 1;
        b[0] = 0;
        text_cat(b, "PLACE ");
        text_cat(b, t);
        text_cat(b, " IN USE");
        ui.ver++;
        app_say(b, "SAVE AGAIN REPLACES IT");
        return;
    }
    jam_keep(ui.slot);
}
static void keep_play(void)              /* PLAY on KEEP THE JAM: the place's jam loaded (L: that jam back; NEW: a clean
                                          * one), the one he is in, in L */
{
    if (ui.slot == KEEP_NEW)
        jam_new();
    else
        jam_load(ui.slot);
    ui.ver++;
}

/* ---------------------------------------------------------------- the panel --- */
static void set_row(int pg, int r);
static void row_say(void);
static int kctl(int k);
static const uint16_t ARP_ROW[2][4] = {{CH(C_ARPMODE), CH(C_ARPRATE), CH(C_ARPOCT), P_ARPGATE},
                                       {CH(C_ARPLATCH), CH(C_ARPPAT), CH(C_ARPREP), CH(C_ARPSWING)}};   /* (the ARP
                                          * panel's: its second row's K1 LATCH, as RAGA MEOW's, 0.22; up to 0.21 on K4) */
static void turn(int e, int n)
{
    if (ui.arp_held && e != EN_PRESET && e != EN_ALGO) {   /* ARP held: its controls (SELECT or SEL: the other row) */
        if (e == EN_SELECT)
            ui.arp_row ^= 1u;
        else
            knob_step(ARP_ROW[ui.arp_row & 1u][e - EN_K1], n);
        ui.arp_used = 1;
        ui.ver++;
        return;
    }
    if (ui.save) {                           /* KEEP THE JAM: SELECT picks the place (the jams, L, NEW) */
        if (e == EN_SELECT) {
            char b[48];
            ui.slot = (uint8_t)((ui.slot + n + KEEP_N * 100) % KEEP_N);
            ui.keep_ask = 0;
            ui.ver++;
            jam_label(ui.slot, b);
            say(b);
        }
        return;
    }
    if (e == EN_PRESET) {                    /* the rhythm; the tempo (a step held: neither can be locked) */
        if (step_held())
            lock_refuse("THE RHYTHM");
        else
            rhythm_step(n);
        return;
    }
    if (e == EN_ALGO) {
        if (step_held())
            lock_refuse("THE TEMPO");
        else {
            set_par(P_TEMPO, set.par[P_TEMPO] + n * 2);
            if (!home_lines()) {             /* (said, where the home page's top line does not show it) */
                char b[8];
                int_text(set.par[P_TEMPO], b);
                app_say("TEMPO", b);
            }
        }
        return;
    }
    if (e == EN_SELECT) {                    /* HOME: the picked track's sound (a step held: that step's); RHYTHM: the
                                              * rhythm; MAQAM: the maqam (on its TUNING row: the note to tune);
                                              * elsewhere the page's rows (a step held: still, to reach the knob to lock) */
        switch (ui.page) {
        case PG_HOME:
            if (step_held())
                step_sound(n);
            else
                track_sound_step(n);
            break;
        case PG_GLO:
            if (step_held())
                lock_refuse("THE RHYTHM");
            else
                rhythm_step(n);
            break;
        case PG_SEL:
            if (ui.row[PG_SEL] == 1) {
                ui.cur = (uint8_t)((ui.cur + n + 1200) % 12);
                say_note_tuning(ui.cur);
                ui.ver++;
            } else
                knob_step(CH(C_MAQAM), n);
            break;
        default:
            set_row(ui.page, ui.row[ui.page] + n);
            row_say();
        }
        return;
    }
    if (e >= EN_K1 && e <= EN_K4) {
        int id = kctl(e - EN_K1);
        if (id == K_LSPD)
            step43(n);                       /* (0.42) LOOP SPEED (0.43: or POLY GLIDE, step43); the rest knob_step41's,
                                              * called as 0.41 calls it */
        else
            knob_step41(id, n);
    }
}

/* The development readout (fm1_remote.py log): why a lean does or does not bend. The picked track and the two settings
 * (0.41: and PRESSURE SENS); the pressure as counted now, on which tracks, and the most since the last readout (counted,
 * and read from any key); what the engine has of it (0.41: "eng p" the lean as it eases, %, the LEAN picture's; "cents"
 * the most bent track's bend by the whole instrument's range; up to 0.40 the lean sent, of 127, and the whole
 * instrument's bend); then the keys that are down: the note, the manual, the pressure read, sensed or not. */
static void log_pair(char *b, const char *k, int32_t v)
{
    char n[12];
    text_cat(b, k);
    int_text(v, n);
    text_cat(b, n);
}
static const char S41_SENS_LOG[] DAB41_RO = " sens ";
static DAB41_CODE void log_pair41(char *b, const char *k, int32_t v)   /* (0.41) app_log's RANGE, then PRESSURE SENS */
{
    log_pair(b, k, v);
    log_pair(b, S41_SENS_LOG, sens_get());
}
void app_log(void (*line)(const char *t))
{
    char b[48];
    int32_t o[4];
    uint32_t k;
    int shown = 0;
    dabke_press_debug(o);
    b[0] = 0;
    log_pair(b, "trk ", set.track); log_pair(b, " touch ", set.ch[C_TOUCH]); log_pair(b, " mode ", set.ch[C_PRESS]);
    log_pair41(b, " range ", set.ch[C_BEND]);   /* (0.41: and PRESSURE SENS) */
    line(b);
    b[0] = 0;
    log_pair(b, "lean ", ui.press_sent); log_pair(b, " on ", ui.press_trk); log_pair(b, " peak ", ui.cnt_peak);
    log_pair(b, " raw ", ui.raw_peak);
    line(b);
    b[0] = 0;
    log_pair(b, "eng p ", o[0]); log_pair(b, " cents ", o[1]); log_pair(b, " tr ", o[2]); log_pair(b, " mode ", o[3]);
    line(b);
    b[0] = 0;
    log_pair(b, "vib ", set.par[P_VIBDEPTH]); log_pair(b, " dly ", set.par[P_VIBDELAY]); log_pair(b, " orn ", set.ch[C_ORN]);
    log_pair(b, " row ", ui.row[ui.page]);
    line(b);
    for (k = 0; k < NKEYS && shown < 4; k++)
        if (ui.keys >> k & 1u) {
            b[0] = 0;
            log_pair(b, "key ", (int32_t)k); log_pair(b, " n ", ui.keynote[k] & 0x7Fu); log_pair(b, " m ", ui.keynote[k] >> 7 & 15u);
            log_pair(b, " f ", ui.keynote[k] >> 12); log_pair(b, " p ", touch_pressure(k)); log_pair(b, " a ", touch_sensed(k));
            line(b);
            shown++;
        }
    ui.raw_peak = ui.cnt_peak = 0;
}

/* ---- step mode (SEQ): the white keys are the steps of the picked track ---- */
static void steps_let_go(void)               /* the white keys held as steps: no longer taps, none held */
{
    ui.wused = 0xFFFFu;
    ui.skey = -1;
}
static void step_mode(int on)
{
    if (!on == !ui.seq)
        return;
    steps_let_go();
    ui.spage = 0;
    if (on) {                                /* (ALL picked: the track picked last, track 1 the first time) */
        ui.seq = 1;
        if (!set.track)
            track_pick(ui.last_trk ? ui.last_trk : 1);
        ui.page = PG_HOME;
        ui.save = 0;
        say("STEP MODE: WHITE KEYS ARE STEPS");
    } else {
        ui.seq = 0;
        say("STEP MODE OFF");
    }
    ui.ver++;
}
static void page_say(void)                   /* "PAGE 2 OF 2": a page of the step view (sixteen steps at most), never
                                              * called a bar: a recording counts its bars by the rhythm's ("5 BARS") */
{
    char b[24] = "PAGE ", n[8];
    int_text(ui.spage + 1, n);
    text_cat(b, n);
    text_cat(b, " OF ");
    int_text(trk_pages(picked()), n);
    text_cat(b, n);
    say(b);
}
static int length_set(int t, int steps, int played);
static void page_step(int n)                 /* OCT- and OCT+ in step mode: the page of steps before, after. OCT+ on the
                                              * only bar of a track a bar long: it gets its second bar (as LENGTH gives
                                              * it: the first bar again there, if nothing is there) and that bar is shown.
                                              * LENGTH is the way back */
{
    int t = picked(), pages = trk_pages(t), P = page_steps();
    steps_let_go();
    ui.ver++;
    if (n > 0 && pages == 1 && trk_nsteps(t) <= P && 2 * P <= DAB_TSTEPS) {
        char b[24] = ": ", x[8];
        int to = trk_nsteps(t) < P ? P : 2 * P;   /* (a loop played shorter than a page of steps, as one bar of an
                                              * eight-step rhythm is: the page's sixteen first, all in sight; then
                                              * the second page) */
        if (!length_set(t, to, 0))
            return;
        if (to > P) {
            ui.spage = 1;
            ui.spage_until = plat_ms() | 1u; /* (the engine has it a moment later: the second bar shown meanwhile) */
        }
        int_text(to, x);
        text_cat(b, x);
        text_cat(b, " STEPS");
        trk_words(t, b);
        return;
    }
    if (clamp(ui.spage + n, 0, pages - 1) == ui.spage)   /* (no bar that way: nothing happens) */
        return;
    ui.spage = (uint8_t)clamp(ui.spage + n, 0, pages - 1);
    page_say();
}
static void step_name(int st, char *b)       /* "STEP 5" */
{
    char n[8];
    b[0] = 0;
    text_cat(b, "STEP ");
    int_text(st + 1, n);
    text_cat(b, n);
}
static void step_unlock(int st)              /* a step's locks removed (EDIT with the step held): the note stays */
{
    char b[40];
    step_name(st, b);
    text_cat(b, lk_clear(picked(), st, 0) ? ": LOCKS REMOVED" : ": NO LOCKS");
    say(b);
}
static int chord_for(int t, uint8_t *out)    /* what a tapped step takes on a note sound, what REC freezes with no key
                                              * down: the notes frozen on this track, else the note or chord last played
                                              * on it, else the maqam's tonic as the keys would play it */
{
    const dabke_status_t *s = dabke_status();
    int i, n = 0, note;
    for (i = 0; i < s->fz_n[t & 7] && i < 4; i++)
        if (!(s->fz_note[t & 7][i] & 0x80u))
            out[n++] = (uint8_t)(s->fz_note[t & 7][i] & 0x7Fu);
    if (n)
        return n;
    for (i = 0; i < ui.nlast[t] && i < 4; i++)
        out[n++] = ui.lastn[t][i];
    if (n)
        return n;
    note = 53 + (set.ch[C_ROOT] + 7) % 12 + 12 * set.oct - (set.tsnd[t][0] == SF_BASS ? 24 : 0);
    out[0] = (uint8_t)clamp(note, 0, 127);
    return 1;
}
static void step_tap(int t, int st)          /* a white key tapped. A step with something: what begins there is removed,
                                              * and its locks with it (a drum sound's: the drum the EDIT page's DRUM picked,
                                              * the others there staying, 0.23). A step with only locks: they go. An empty
                                              * one: a hit (that drum), or the note or chord played last, a step long */
{
    const dabke_status_t *s = dabke_status();
    int q = step_q(), tr = step_trig(t, st), i, n;
    uint8_t notes[4];
    if (st >= trk_nsteps(t))
        return;
    if (trk_drum(t)) {
        if (!tr && lk_count(t, st)) {        /* (a lock only step: it goes) */
            lk_clear(t, st, 0);
            return;
        }
        n = dabke_sound_drums(set.tsnd[t][0]);   /* (the picked drum there goes, or is added, 0.23: the others there
                                              * stay, as the keys show the picked drum's steps alone. The step's last
                                              * hit gone: its locks with it) */
        for (i = 0, tr = 0; i < (n ? n : 1); i++)
            tr += step_lane(t, st, i) != 0;
        if (tr == 1 && step_lane(t, st, ui.tdrum[t] % (n ? n : 1)))
            lk_clear(t, st, 0);
        dabke_step(t, st, ui.tdrum[t] % (n ? n : 1), DAB_STEP_FLIP);
        return;
    }
    if (tr == 1) {                           /* (its notes go, and its locks with them) */
        dabke_note_del(t, st * q, (st + 1) * q);
        lk_clear(t, st, 0);
        return;
    }
    if (lk_count(t, st)) {                   /* (a lock only step: it goes) */
        lk_clear(t, st, 0);
        return;
    }
    n = chord_for(t, notes);
    for (i = 0; i < n; i++)
        dabke_note_add(t, st * q, q, notes[i], s->tn[t] * q, 0);
    if (t == PART_DRONE)
        drone_up(1);                         /* (a drone that is off would not sound its step: on, on the tonic) */
}
static void step_give(int t, int note)       /* a key pressed while a step is held, a note sound: that key's note becomes
                                              * the step's (the first key: instead of what was there; four at most) */
{
    int q = step_q();
    ui.wused |= (uint16_t)(1u << ui.skey);
    if (ui.snotes >= 4)
        return;
    dabke_note_add(t, ui.sstep * q, q, note, dabke_status()->tn[t] * q, !ui.snotes);
    ui.snotes++;
    if (t == PART_DRONE)
        drone_up(1);
}
static void step_key_down(int t, int w, uint32_t k)   /* a white key in step mode: its step of the page held */
{
    int P = page_steps(), st = ui.spage * P + w;
    uint32_t now = plat_ms();
    ui.keynote[k] = 0x4000u;                 /* (nothing to let go) */
    if (w >= P || st >= trk_nsteps(t) || st > 127)
        return;                              /* (past the page's steps, or the track's: not a step) */
    ui.keynote[k] = (uint16_t)(0x2000u | (uint32_t)w);
    ui.wdown |= (uint16_t)(1u << w);
    ui.wused &= (uint16_t)~(1u << w);
    ui.wstep[w] = (uint8_t)st;
    ui.wat[w] = now;
    ui.skey = (int8_t)w;
    ui.sstep = (uint8_t)st;
    ui.snotes = 0;
    ui.lock_said = 0;
    ui.ver++;
}
static void step_key_up(int w)               /* let go: a tap if it was short and nothing was pressed or turned with it */
{
    int tap = (ui.wdown >> w & 1u) && !(ui.wused >> w & 1u) && plat_ms() - ui.wat[w] < 400u;
    ui.wdown &= (uint16_t)~(1u << w);
    if (ui.skey == w) {
        ui.skey = -1;
        ui.ver++;
    }
    if (tap && ui.seq && set.track)
        step_tap(picked(), ui.wstep[w]);
}

/* ---- the pages' rows: each button again shows its page's next row; SELECT turns them where it has no job of its own ---- */
static void set_row(int pg, int r)
{
    int n = PAGE_ROWS[pg];
    ui.row[pg] = (uint8_t)(((r % n) + n) % n);
    ui.ver++;
}
static const char *row_title(int pg, int r, char *b)   /* a row's name; the EFFECTS page's track rows and the MIXER: whose
                                          * ("TRACK 3 SENDS", "BACKGROUND MIXER"). b: 40 at least */
{
    int own = (pg == PG_FX && r >= FX_TRK_ROW && r < FX_TRK_ROW + FX_TRK_N) || (pg == PG_EDIT && r == MIX_ROW);
    if (own) {
        b[0] = 0;
        if (ui.fx_bg)
            text_cat(b, "BACKGROUND");
        else
            trk_name(picked(), b);
        text_cat(b, " ");
        text_cat(b, ROW_NAME[pg][r]);
        return b;
    }
    return ROW_NAME[pg][r];
}
static void row_say(void)                /* "EFFECTS: TRACK 3 SENDS" */
{
    char b[64] = "", t[48];
    text_cat(b, PAGE_TITLE[ui.page]);
    text_cat(b, ": ");
    text_cat(b, row_title(ui.page, ui.row[ui.page], t));
    say(b);
}
static int row_id(int pg, int r, int k)  /* a row's knob K (0..3): on the EFFECTS page's track rows and the MIXER with the
                                          * background picked for them (SEL held and the ninth white key), its own */
{
    int id = ROWS[pg][r % MAXROWS][k & 3];
    if (!ui.fx_bg || !((pg == PG_FX && r >= FX_TRK_ROW && r < FX_TRK_ROW + FX_TRK_N) || (pg == PG_EDIT && r == MIX_ROW)))
        return id;
    switch (id) {                        /* (0.23, the same shape as a track's, RAGA MEOW's: its SENDS, its drum tracks'
                                          * sends, CHORUS none, their DRIVE; its TONE, their LOW and HIGH, the kit's tone
                                          * as its CUTOFF, the DRUMS as its LEVEL. Up to this its TONE was the kit's
                                          * tone, LOW / HIGH, its tune and the DRUMS: those two are on the RHYTHM page) */
    case K_TSEND: return K_BDSEND;
    case K_TRSEND: return K_BRSEND;
    case K_TSPACE: return K_BSPACE;
    case K_TCHORUS: return K_BCHORUS;    /* (the drums: no chorus of their own, "--") */
    case K_TDRIVE: return K_BDRIVE;
    case K_TBASS: return K_BLOW;
    case K_THIGH: return K_BHIGH;
    case K_TMID: return K_BMID;
    case K_TFILT: return P_KITTONE;
    case K_TVOL: return P_DRUMS;
    case K_TFX: return K_BFX;
    case K_TMUTE: return K_BMUTE;
    case K_TSOLO: return K_BSOLO;
    default: return id;
    }
}
static int kctl(int k) { return row_id(ui.page, ui.row[ui.page], k); }   /* K1..K4 now */
static void page_open(int pg)            /* a page's button: its page; on it already, its next row */
{
    if (ui.page == pg) {
        set_row(pg, ui.row[pg] + 1);
        row_say();
    } else {
        ui.page = (uint8_t)pg;
        say(PAGE_TITLE[pg]);
    }
}
static int32_t knob_start(int id)        /* a knob's start, as FX held puts it back (the picked track's: its strip's) */
{
    int pid = strip_id(id);
    return pid >= 0 ? PAR[pid].start : IS_KNOB(id) ? PAR[id].start : 0;
}
static void fx_hold(uint32_t btn)        /* FX on the EFFECTS page: let go, its next row; held a second, the row shown back
                                          * to its start values ("DELAY AND REVERB RESET"), the row kept */
{
    if (!ui.fx_down)
        return;
    if (!(btn >> B_FX & 1u)) {
        ui.fx_down = 0;
        if (!ui.fx_done) {
            set_row(PG_FX, ui.row[PG_FX] + 1);
            row_say();
        }
        ui.ver++;
    } else if (!ui.fx_done && plat_ms() - ui.fx_at >= 1000u) {
        char a[64], rn[48];
        int k, r = ui.row[PG_FX], t;
        ui.fx_done = 1;
        for (k = 0; k < 4; k++) {
            int id = row_id(PG_FX, r, k), pid = strip_id(id);
            if (id == K_NONE || id == K_TSPACE || id == K_BSPACE || id == K_BCHORUS)
                continue;
            if (id >= K_TPAN && id <= K_TCDEP) {   /* (0.27) MOVE at its start: PAN centre, CHOP SPEED 1/16, DEPTH 0 (the
                                              * background's: every drum track's) */
                int w = id - K_TPAN, v = w == MV_SPEED ? MV_SPD0 : 0;
                for (t = 0; t < DAB_NTRK; t++)
                    if (mv_bg() ? trk_drum(t) : t == picked())
                        mv_set(t, w, v);
            } else if (id >= K_EQLOW && id <= K_EQHIGH) {
                set.x.eq[id - K_EQLOW] = 0;
                eq_send();
                changed();
            } else if (id >= K_RTYPE && id <= K_RPRE) {   /* (the reverb's four: RAGA MEOW's start) */
                set.x.rv[id - K_RTYPE] = RV_START[id - K_RTYPE];
                rv_send();
                changed();
            } else if (id == K_TCHORUS)      /* (the picked track's CHORUS: none) */
                chorus_set(picked(), 0);
            else if (bg_base(id) >= 0) {     /* (the background's sends, DRIVE, LOW, HIGH: each drum track's at its
                                              * start) */
                for (t = 0; t < DAB_NTRK; t++)
                    if (trk_drum(t))
                        set_par(bg_base(id) + t, PAR[bg_base(id) + t].start);
            } else if (id >= K_CH && id < K_CH + NCH)
                set_choice(id - K_CH, CHOICE[id - K_CH].start);
            else if (pid >= 0 || IS_KNOB(id))
                set_par(pid >= 0 ? pid : id, knob_start(id));
        }
        a[0] = 0;
        text_cat(a, row_title(PG_FX, r, rn));
        text_cat(a, " RESET");
        say(a);
        ui.ver++;
    }
}
static void keep_open(void)              /* SAVE: KEEP THE JAM (0.25), SELECT on the first free place from the one shown last
                                          * (never opened on L or NEW: SAVE twice keeps, never loads, by chance) */
{
    int i;
    ui.save = 1;
    ui.keep_ask = 0;
    ui.keep_from = ui.page;
    if (ui.slot >= DAB_NJAM)
        ui.slot = 0;
    for (i = 0; i < DAB_NJAM; i++)
        if (!jam_used[(ui.slot + i) % DAB_NJAM]) {
            ui.slot = (uint8_t)((ui.slot + i) % DAB_NJAM);
            break;
        }
    app_say("KEEP THE JAM", "SAVE KEEPS, PLAY LOADS");
}

static void press(int b)
{
    const dabke_status_t *s = dabke_status();
    uint32_t now = plat_ms();
    ui.ver++;
    if (ui.save && b == B_PLAY) {            /* (0.25) KEEP THE JAM: PLAY loads the place's jam (L: that jam back; NEW: a
                                              * clean one) */
        keep_play();
        return;
    }
    if (ui.save && b != B_SAVE) {            /* (KEEP up: another button leaves it and does its job; HOME opens the home
                                              * page, as RAGA MEOW's, its row as it was: 0.22, up to 0.21 HOME only
                                              * left KEEP for the page it was opened from) */
        ui.save = 0;
        ui.keep_ask = 0;
        if (b == B_HOME) {
            ui.page = PG_HOME;
            say(PAGE_TITLE[PG_HOME]);
            return;
        }
    }
    switch (b) {
    case B_HOME:                             /* the home page (in step mode: the step view); again, its next row */
        page_open(PG_HOME);
        break;
    case B_SEL:                              /* tapped (let go): the MAQAM page, on every page; on it, its next row. Held
                                              * with a white key: that track; the ninth white key: the background. ARP
                                              * held: its other four */
        if (ui.arp_held) {
            ui.arp_row ^= 1u;
            ui.arp_used = 1;
        } else {
            ui.sel_down = 1;
            ui.sel_used = 0;
        }
        break;
    case B_FX:                               /* the EFFECTS page; on it, its next row when let go, the row reset held a
                                              * second (fx_hold) */
        if (ui.page == PG_FX) {
            ui.fx_down = 1;
            ui.fx_done = 0;
            ui.fx_at = now;
        } else
            page_open(PG_FX);
        break;
    case B_ENV:
        page_open(PG_ENV);
        break;
    case B_LFO:
        page_open(PG_LFO);
        break;
    case B_GLO:
        page_open(PG_GLO);
        break;
    case B_EDIT:                             /* tapped (let go): the EDIT page, its next row. Held a second: step mode on or
                                              * off. Held, a key: that key a quarter flat; in step mode a step held: its
                                              * locks removed, now */
        ui.edit_held = 1;
        ui.edit_used = 0;
        ui.edit_done = 0;
        ui.edit_at = now;
        if (step_held()) {
            ui.wused |= (uint16_t)(1u << ui.skey);
            step_unlock(ui.sstep);
            ui.edit_used = 1;
        }
        break;
    case B_SAVE:                             /* KEEP THE JAM (0.25; up to 0.24 KEEP THE SOUND); there, SAVE keeps it (a
                                              * place in use: asked first) */
        if (!ui.save)
            keep_open();
        else
            keep_save();
        break;
    case B_ARP:                              /* tapped: on or off (when let go); held: its panel, the knobs its controls,
                                              * and let go nothing more */
        ui.arp_held = 1;
        ui.arp_used = 0;
        ui.arp_at = now;
        break;
    case B_SEQ:                              /* the picked track's loop, on the press; held a second: cleared */
        seq_press42(now);                    /* (0.42: EDIT held, a layer; else seq_press, 0.41's) */
        break;
    case B_PLAY:                             /* stops everything, brings it back, starts the rhythm; the rhythm running, on
                                              * its letting go, held 0.4 s: a fill-in instead */
        if (s->running) {
            ui.play_down = 1;
            ui.play_done = 0;
            ui.play_at = now;
        } else
            play_press();
        break;
    case B_REC:                              /* the picked track frozen, or let go */
        freeze_press(picked());
        break;
    case B_OCTDN:
    case B_OCTUP:                            /* the octave; in step mode: the page of steps before, after */
        if (ui.seq)
            page_step(b == B_OCTUP ? 1 : -1);
        else
            set_oct(set.oct + (b == B_OCTUP ? 1 : -1));
        break;
    }
}

static const int8_t WHITE_IX[NKEYS] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1,
                                       13, 14, -1, 15};   /* F3 upward: the white keys, the steps of a page */
static const int8_t BLACK_IX[NKEYS] = {-1, 0, -1, 1, -1, 2, -1, -1, 3, -1, 4, -1, -1, 5, -1, 6, -1, 7, -1, -1, 8, -1, 9,
                                       -1, -1, 10, -1};   /* and the black ones: in step mode, a drum sound's drums */
/* The keys play the picked track, all of them, the rhythm running or not, by the sound on it: a note sound's notes (the
 * drone's track: its line's note), a drum sound's drums repeating up the keys. ALL picked: the keys as they are set
 * (the left keys' mode); a track recording: it. In step mode the white keys are the steps of the page shown: tapped, a
 * step gets something or loses it; held, the keys pressed with it are given to it (a note sound: their notes; a drum
 * sound: a black key's drum), and a knob turned locks; the black keys go on playing the track's sound. */
static int key_track(int lower, int *m)  /* the track a key plays; its manual (dabke_key) in m: 8, the left keys as set */
{
    int pk = picked();
    if (pk != PART_LEAD || !lower || !left_is_lower() || ui.seq) {   /* (the picked track's; track 1's: the keys as they are
                                              * set, as ALL was before the one logic: LEFT KEYS split them; in step mode
                                              * every key the picked track's) */
        *m = pk;
        return pk;
    }
    if (set.ch[C_LEFT] == 1 && trk_drum(PART_LEFT)) {   /* (split, a drum sound on the left hand's track: its drums) */
        *m = PART_LEFT;
        return PART_LEFT;
    }
    *m = DAB_NTRK;
    return PART_LEFT;
}
static void chord_note(int t, int note, uint32_t k)   /* a note played on track t: the note or chord played last there
                                                        * (the keys pressed since none of its keys was down) */
{
    uint32_t i;
    int n;
    for (i = 0; i < NKEYS; i++)              /* (a key down has its note: this pass's keys too) */
        if (i != k && (ui.keynote[i] & 0x8000u) &&
            ((ui.keynote[i] >> 7 & 15) < DAB_NTRK ? (ui.keynote[i] >> 7 & 15) : PART_LEFT) == t)
            break;
    if (i == NKEYS)
        ui.nlast[t] = 0;
    for (n = 0; n < ui.nlast[t]; n++)
        if (ui.lastn[t][n] == note)
            return;
    if (ui.nlast[t] < 4)
        ui.lastn[t][ui.nlast[t]++] = (uint8_t)note;
}
static void key_down(uint32_t k, int vel)
{
    int rt = dabke_status()->rec_track, m, t, given = 0;
    int32_t note;
    (void)rt;
    if (ui.edit_held) {                      /* EDIT held: the key a quarter flat, or back; in step mode a white key:
                                              * its step's locks removed */
        ui.edit_used = 1;
        ui.keynote[k] = 0x4000u;
        if (ui.seq && WHITE_IX[k] >= 0) {
            int st = ui.spage * page_steps() + WHITE_IX[k];
            if (WHITE_IX[k] < page_steps() && st < trk_nsteps(picked()))
                step_unlock(st);
        } else
            note_flip((int)(53 + k) % 12);
        return;
    }
    if (ui.sel_down && !ui.save) {           /* SEL held, on every page: one of the first eight white keys picks its track,
                                              * at once; the ninth (or any above it) the background, for the EFFECTS
                                              * page's track rows and the MIXER. No key plays or is a step meanwhile, and
                                              * SEL let go is no tap */
        ui.sel_used = 1;
        ui.keynote[k] = 0x4000u;
        if (WHITE_IX[k] >= 0 && WHITE_IX[k] < DAB_NPART) {
            ui.fx_bg = 0;
            if (set.track != WHITE_IX[k] + 1)
                track_pick(WHITE_IX[k] + 1);
            else {
                ui.pick_seq = ++ui.touch_seq;   /* (picked again: BANK's, 0.25) */
                pick_say();
            }
        } else if (WHITE_IX[k] >= DAB_NPART && !ui.fx_bg) {
            ui.fx_bg = 1;
            ui.ver++;
            app_say("BACKGROUND", "PICKED: ON FX AND THE MIXER");
        }
        return;
    }
    t = key_track(k < 12u, &m);
    if (ui.seq && set.track && !ui.save) {
        int dr = trk_drum(t), n = dabke_sound_drums(set.tsnd[t][0]);
        if (WHITE_IX[k] >= 0 && (dr || ui.skey < 0 || plat_ms() - ui.wat[ui.skey] < 180u)) {   /* a white key: a step. (A
                                              * note sound with a step held already for 180 ms: a note for that step,
                                              * below; sooner: a second step tapped) */
            step_key_down(t, WHITE_IX[k], k);
            return;
        }
        if (dr) {                            /* a black key, a drum sound: its drum (a step held: that step's drum) */
            int lane = BLACK_IX[k] % (n ? n : 1);
            ui.keynote[k] = 0x4000u;
            ui.tdrum[t] = (uint8_t)lane;
            if (ui.skey >= 0) {
                ui.wused |= (uint16_t)(1u << ui.skey);
                dabke_step(t, ui.sstep, lane, DAB_STEP_ONE);
                dabke_track_hit(t, lane, 0);
            } else
                dabke_track_hit(t, lane, rt == t);
            return;
        }
        given = ui.skey >= 0;                /* (a note sound, a step held: this key's note is the step's) */
    }
    if (m < DAB_NTRK && trk_drum(t)) {       /* a drum sound: its drums up the keys (recording: on its steps too) */
        int n = dabke_sound_drums(set.tsnd[t][0]);
        ui.keynote[k] = 0x4000u;             /* (nothing to let go) */
        ui.tdrum[t] = (uint8_t)(k % (uint32_t)(n ? n : 1));
        dabke_track_hit(t, (int)k, rt == t && !ui.save);
        return;
    }
    note = 53 + (int32_t)k + (m == DAB_NTRK ? 0 : 12 * set.oct) - (set.tsnd[t][0] == SF_BASS ? 24 : 0);
    if (note < 0 || note > 127)
        return;
    ui.keynote[k] = (uint16_t)(0x8000u | (uint32_t)m << 7 | (uint32_t)note);
    ui.vel[k] = (uint8_t)vel;
    if (given)
        step_give(t, (int)note);
    else
        chord_note(t, (int)note, k);
    dabke_key(given ? m | DAB_KEY_TRY : m, note, vel);
    if (note >= 28)                          /* (below: the MIDImix's buttons and lights, never sent as a key) */
        plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | (uint32_t)vel << 24, TO_USB);
}

static void key_up(uint32_t k)
{
    uint16_t h = ui.keynote[k];
    if (!h)
        return;
    ui.keynote[k] = 0;
    if (h & 0x2000u) {                       /* (a step) */
        step_key_up(h & 15);
        return;
    }
    if (!(h & 0x8000u))
        return;
    dabke_key(h >> 7 & 15u, h & 0x7Fu, 0);
    if ((h & 0x7Fu) >= 28u)
        plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)(h & 0x7Fu) << 16, TO_USB);
}

/* the mixer's parts: muted or not (the engine keeps a muted track silent, whatever its volume and its locks say) */
static void part_mute(int k, int on)
{
    char t[24] = "";
    k &= 7;
    if (!(set.mute >> k & 1u) == !on)
        return;
    set.mute = (uint8_t)(on ? set.mute | 1u << k : set.mute & ~(1u << k));
    solo_send();
    changed();
    trk_name(k, t);
    text_cat(t, ":");
    app_say(t, on ? "MUTE ON" : "MUTE OFF");
}

/* the MIDImix: what the main loop takes from the ring. RAGA MEOW's map (fm1-organ/LOGIC.md version 2): strip i is
 * track i. Fader: its LEVEL. The knobs by their layer, SOLO tapped stepping them (0.25, one-feel-plan-1201.md A; 0.27
 * four, midimix-move-1201.md): SOUND, top its PITCH, middle its CUTOFF, bottom its DRIVE (0.27; 0.21 to 0.26 its
 * CHORUS, up to 0.20 its SPACE); SENDS, its DELAY SEND, REVERB SEND, CHORUS; MOVE (0.27), its PAN, CHOP SPEED, CHOP
 * DEPTH; EQ, its HIGH, MID, LOW; up to 0.24 the one other layer was EFFECTS, the song's DELAY MIX, TIME and REVERB MIX
 * from any strip. SOLO held and a MUTE: that track's SOLO. MUTE: its MUTE. REC ARM: freezes it or lets it go; held a
 * second, its track cleared. None picks its track. BANK LEFT and RIGHT: the sound of the track whose strip was touched
 * last (or the picked one, picked after it) before and after. The master fader: the whole level, live, never kept. In
 * step mode with a step held, a strip's knob or fader is locked on it (its CHORUS and its MOVE cannot be: said; its
 * DRIVE, sends, HIGH, MID and LOW as the EFFECTS page's knobs lock them) */
static void mix_master(int v)            /* the MIDImix's master fader, 0..100: the whole level (live; 100 again at power-on
                                          * and when the controller goes) */
{
    v = clamp(v, 0, 100);
    if (v == ui.mix_lvl)
        return;
    ui.mix_lvl = (uint8_t)v;
    dabke_master((float)v * 0.01f);
    ui.ver++;
}
static void strip_touch(int t)           /* (BANK's track: this strip's, touched now) */
{
    ui.strip_trk = (uint8_t)(t & 7);
    ui.strip_seq = ++ui.touch_seq;
}
static int bank_trk(void)                /* the track BANK changes: the strip touched last, or the picked track if it was
                                          * picked after that (0.25; up to 0.24 always the picked track) */
{
    return ui.strip_seq > ui.pick_seq ? ui.strip_trk & 7 : picked();
}
static void bank_step(int n)             /* BANK LEFT and RIGHT: that track's sound before and after, playing on ("TRACK
                                          * 6: CLAPS CROWD"); the keys stay on the track he plays */
{
    int t = bank_trk();
    char b[48] = "", d[32];
    trk_sound_step(t, n);
    trk_name(t, b);
    text_cat(b, ": ");
    track_sound(t, d);
    text_cat(b, d);
    say(b);
}
static int solo_silent(int t)            /* a track the SOLOs silence (the MIXER's and the MIDImix's, one mask) */
{
    return ui.solo && !(ui.solo >> (t & 7) & 1u) && !(trk_drum(t) && (ui.solo >> 8 & 1u));
}
static void mix_solo(int t)              /* SOLO held and strip t's MUTE: that track alone (another's SOLO moves to it), the
                                          * same again: every track back. One at a time, never kept: the MIXER's SOLOs, so
                                          * its SOLO row shows it (several there: this one alone) */
{
    t &= 7;
    if (ui.solo == (uint16_t)(1u << t)) {
        ui.solo = 0;
        trk_words(t, ": SOLO OFF, ALL BACK");
    } else {
        ui.solo = (uint16_t)(1u << t);
        trk_words(t, ": SOLO ON");
    }
    solo_send();
    ui.ver++;
}
static void layer_step(void)             /* SOLO pressed: the knobs' next layer, said as their names (0.27: four, MOVE the
                                          * third; SOUND's bottom knob DRIVE) */
{
    static const char *const A[4] = {"KNOBS: SOUND", "KNOBS: SENDS", "KNOBS: MOVE", "KNOBS: EQ"};
    static const char *const B[4] = {"PITCH, CUTOFF, DRIVE", "DELAY, REVERB, CHORUS", "PAN, CHOP SPEED, CHOP DEPTH",
                                     "HIGH, MID, LOW"};
    ui.mix_layer = (uint8_t)((ui.mix_layer + 1u) % 4u);
    ui.ver++;
    app_say(A[ui.mix_layer], B[ui.mix_layer]);
}
static void frozen_back(int t);
static void recarm_press(int i)          /* REC ARM: as REC, for its track, at once; what it had kept first, so a clear (held
                                          * a second) can take the press back */
{
    const dabke_status_t *s = dabke_status();
    int k;
    if (ui.ra_slp >> i & 1u) {               /* (0.39) its last press never let go: that press's letting go stands, the
                                              * lock it kept asleep ends */
        ui.ra_slp &= (uint8_t)~(1u << i);
        dabke_freeze_drop(i);
    }
    ui.ra_frz[i] = (uint8_t)((ui.kept_frozen >> i & 1u) ? 2 : trk_frozen(i));
    ui.ra_n[i] = (uint8_t)(s->fz_n[i] > 4 ? 4 : s->fz_n[i]);
    for (k = 0; k < 4; k++)
        ui.ra_note[i][k] = s->fz_note[i][k];
    if (ui.mix_rel) {                        /* (its letting go will come: held a second, a clear) */
        ui.ra_down |= (uint8_t)(1u << i);
        ui.ra_done &= (uint8_t)~(1u << i);
        ui.ra_at[i] = plat_ms();
        if (ui.ra_frz[i] == 1)               /* (0.39, the owner's 12-03: a clear keeps the lock of the notes it gives
                                              * back: frozen, its press lets the hold go with the cloud's lock on it
                                              * asleep, freeze_track) */
            ui.ra_slp |= (uint8_t)(1u << i);
    }
    freeze_press(i);
}
static void track_clear_now(int t, int was, int ran);
static void recarm_hold(void)            /* (every frame) a REC ARM held a second: its track cleared as SEQ held a second
                                          * clears it, the press's freeze or letting go taken back (the hold as it was) */
{
    int i;
    for (i = 0; i < 8; i++) {
        int t = i, was;
        if ((ui.ra_slp >> i & 1u) && !(ui.ra_down >> i & 1u)) {   /* (0.39) let go before a second (or the MIDImix
                                              * gone): a tap, its letting go stands, the lock it kept asleep ends */
            ui.ra_slp &= (uint8_t)~(1u << i);
            dabke_freeze_drop(t);
        }
        if (!(ui.ra_down >> i & 1u) || (ui.ra_done >> i & 1u) || plat_ms() - ui.ra_at[i] < 1000u)
            continue;
        ui.ra_done |= (uint8_t)(1u << i);
        ui.ra_slp &= (uint8_t)~(1u << i);    /* (0.39: the lock asleep wakes with the notes, frozen_back below) */
        if (ui.ra_frz[i] == 2) {             /* (PLAY's stop had it kept: kept again, silent, as it was) */
            if (trk_frozen(t))
                dabke_freeze_kept(t, 0);     /* (0.38: the cloud's lock on it, if one, kept too) */
            ui.kept_frozen |= (uint8_t)(1u << t);
            if (!(set.x.frz >> t & 1u)) {
                set.x.frz |= (uint8_t)(1u << t);
                changed();
            }
        } else if (!ui.ra_frz[i]) {          /* (it froze it: let go) */
            if (trk_frozen(t))
                dabke_freeze(t, 0);
            if (set.x.frz >> t & 1u) {
                set.x.frz &= (uint8_t)~(1u << t);
                changed();
            }
        } else {                             /* (it let the hold go, or added to it: its held notes again, as they were) */
            int k;
            if (trk_frozen(t))
                dabke_freeze_kept(t, 0);     /* (0.39: the cloud's lock on it, if one, kept for frozen_back: in its
                                              * place again; 0.38 let it go) */
            set.x.frz_n[t] = ui.ra_n[i];
            for (k = 0; k < 4; k++)
                set.x.frz_note[t][k] = ui.ra_note[i][k];
            frozen_back(t);
        }
        ui.frz_seen = (uint8_t)(ui.ra_frz[i] == 1 ? ui.frz_seen | 1u << t : ui.frz_seen & ~(1u << t));   /* (0.26) the
                                              * hold as it will be once the engine has it: no "LET GO" said after the
                                              * clear, its words last on the screen (up to 0.25 the engine's state then,
                                              * not yet changed: "LET GO" a moment after) */
        was = loop_state(t);
        track_clear_now(t, was, 0);
    }
}
static void mix_take(uint32_t pkt)
{
    uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, i;
    int on = (st & 0xF0u) == 0x90u && d2;
    if ((st & 0x0Fu) != 0u)                  /* channel 1 only */
        return;
    if (!ui.mix_seen)
        ui.mix_all = 1;
    ui.mix_seen = 1;
    if ((st & 0xF0u) == 0xB0u) {
        if (d1 == MIX_MASTER_CC) {           /* the whole level (said as a strip's control is: one moved alone) */
            mix_master(((int)d2 * 100 + 63) / 127);
            cc_moved((int)d1, picked(), K_MIXLVL, ui.mix_lvl);
            return;
        }
        for (i = 0; i < 8u; i++) {
            int t = (int)i, id, k = (int)(d1 - MIX_BASE[i]);
            int32_t v;
            if (d1 < MIX_BASE[i] || d1 > MIX_BASE[i] + 3u)
                continue;
            if (k == 3)
                id = PART_PAR[t];
            else if (ui.mix_layer == 3)      /* EQ (0.27: the fourth layer, both BANK lights; up to 0.26 the third): its
                                              * HIGH, its MID, its LOW (next to the fader: his note) */
                id = k == 0 ? P_HIGHEQ + t : k == 1 ? P_MIDEQ + t : P_LOWEQ + t;
            else if (ui.mix_layer == 2) {    /* (0.27) MOVE (BANK RIGHT lit): its PAN, CHOP SPEED, CHOP DEPTH, any sound. A
                                              * step held cannot lock them: said, nothing changes (the hold is no tap) */
                if (step_held()) {
                    lock_refuse(MV_WORD[k]);
                    return;
                }
                mv_set(t, k, mv_from_cc(k, (int)d2));
                cc_moved((int)d1, t, K_TPAN + k, mv_get(t, k));
                return;
            } else if (k == 0)               /* SOUND: its PITCH; SENDS: its DELAY SEND */
                id = ui.mix_layer ? P_SEND + t : P_PITCH + t;
            else if (k == 1)                 /* SOUND: its CUTOFF; SENDS: its REVERB SEND */
                id = ui.mix_layer ? P_RSEND + t : P_FILTER + t;
            else if (!ui.mix_layer)          /* (0.27) SOUND's bottom knob: its DRIVE (the owner, 12-01: the CHORUS was on
                                              * two knobs, it stays on SENDS'; 0.21 to 0.26 its CHORUS here), as the EFFECTS
                                              * page's DRIVE: OFF at the left, any sound (a drum sound's drums driven too),
                                              * a step held locks it there */
                id = P_TDRIVE + t;
            else {                           /* the bottom knob, SENDS: its CHORUS (0.21; up to 0.20 its SPACE, both sends
                                              * together, now the EFFECTS page's). A drum sound has none, a step held cannot
                                              * lock it: said, nothing changes (the hold is no tap) */
                if (step_held())
                    ui.wused |= (uint16_t)(1u << ui.skey);
                if (!trk_drum(t) && step_held()) {
                    lock_refuse("CHORUS");
                    return;
                }
                if (!trk_drum(t))
                    chorus_set(t, ((int32_t)d2 * 100 + 63) / 127);
                cc_moved((int)d1, t, K_TCHORUS, set.x.chor[t]);
                return;
            }
            v = id == P_PITCH + t ? pitch_from_cc((int)d2)   /* (the top knob: its steps as PITCH STEPS says) */
                                  : PAR[id].lo + ((int32_t)d2 * (PAR[id].hi - PAR[id].lo) + 63) / 127;
            if (step_held()) {               /* a step held: this control's value locked on it */
                step_lock(id, v);
                return;
            }
            {                                /* its own track's control, whatever track is picked: the keys stay where
                                              * they are while he rides another track's fader or filter. Said, once it is
                                              * plain that it moved alone */
                int rec = rec_strip(id);
                int32_t was = rec ? lk_now(id, 0) : par_eff(id);
                if (id == P_DRONE && ui.master < MASTER_TOP)
                    drone_up(v - set.par[id]);
                ctl_move(id, v);
                if (id != P_PITCH + (int)i || (rec ? v != was : (par_eff(id) != was || ui.master >= MASTER_TOP)))
                    cc_moved((int)d1, (int)i, id, rec ? v : par_eff(id));
            }
            return;
        }
        return;
    }
    if ((st & 0xF0u) != 0x90u && (st & 0xF0u) != 0x80u)
        return;
    if (!on) {                               /* a button let go (a note off, or on at velocity 0): from now a REC ARM held
                                              * a second clears; a REC ARM's own: its hold over. Nothing else waits for one */
        ui.mix_rel = 1;
        for (i = 0; i < 8u; i++)
            if (d1 == MIX_RECARM_NOTE(i))
                ui.ra_down &= (uint8_t)~(1u << i);
        return;
    }
    if (d1 == MIX_SOLO) {                    /* SOLO pressed: the knobs' next layer at once (BANK LEFT lit on SENDS, RIGHT on
                                              * MOVE, both on EQ: 0.27); a MUTE with it is that track's SOLO, and puts the
                                              * layer back */
        ui.solo_was = ui.mix_layer;
        ui.solo_fresh = 1;
        layer_step();
        return;
    }
    if (d1 == MIX_BANK_LEFT || d1 == MIX_BANK_RIGHT) {   /* the strip's (or the picked) track's sound, playing on */
        bank_step(d1 == MIX_BANK_RIGHT ? 1 : -1);
        return;
    }
    for (i = 0; i < 8u; i++) {
        if (d1 == MIX_SOLO_NOTE(i)) {        /* a MUTE with SOLO held: that track's SOLO; the layer SOLO's press stepped
                                              * back where it was */
            if (ui.solo_fresh) {
                ui.mix_layer = ui.solo_was;
                ui.solo_fresh = 0;
            }
            strip_touch((int)i);
            mix_solo((int)i);
            return;
        }
        if (d1 == MIX_MUTE_NOTE(i)) {        /* its MUTE (its track is not picked) */
            strip_touch((int)i);
            part_mute((int)i, !(set.mute >> i & 1u));
            return;
        }
        if (d1 == MIX_RECARM_NOTE(i)) {      /* as REC, for its track (not picked): frozen, or let go; held a second, its
                                              * track cleared */
            strip_touch((int)i);
            recarm_press((int)i);
            return;
        }
    }
}

/* the MIDImix's lights say what their labels say, steadily: none blinks. MUTE: lit while its track is muted (or a SOLO
 * silences it). REC ARM: lit while its track holds anything (frozen). BANK LEFT: lit on the SENDS layer, BANK RIGHT on
 * the MOVE layer, both on the EQ layer (0.27; 0.25 and 0.26 RIGHT on EQ) (the MIDImix lights SOLO only itself, while
 * it is held). Every light again at once when a MIDImix first speaks or comes back, after any change and every 2 s: a
 * few a frame, only while the way out has room. */
static uint32_t mix_led_bits(void)
{
    const dabke_status_t *s = dabke_status();
    uint32_t b = set.mute;               /* MUTE: lit while its track is muted, or a SOLO silences it (0.25) */
    int t;
    for (t = 0; t < DAB_NTRK; t++)
        if (solo_silent(t))
            b |= 1u << t;
    b |= (uint32_t)s->frozen << 8;       /* REC ARM: lit while its track is frozen */
    if (ui.mix_layer == 1 || ui.mix_layer == 3)   /* BANK LEFT: the SENDS layer; RIGHT: MOVE (0.27); both: EQ (0.27; 0.25
                                          * and 0.26 EQ RIGHT alone, up to 0.24 both the EFFECTS layer) */
        b |= 1u << 16;
    if (ui.mix_layer == 2 || ui.mix_layer == 3)
        b |= 1u << 17;
    return b;
}
static void mix_leds(void)               /* the main loop, once a frame */
{
    uint32_t b = mix_led_bits(), diff, i, sent = 0;
    ui.mix_leds = b;
    if (!ui.mix_seen)
        return;
    if (ui.mix_all || ms_now - ui.mix_resend >= 2000u) {   /* (at first, and every 2 s: every light again) */
        ui.mix_force = 0x7FFFFu;
        ui.mix_all = 0;
        ui.mix_resend = ms_now;
    }
    if ((b ^ ui.mix_sent) & ~(3u << 16))     /* a change (but the beat's tick): every light again */
        ui.mix_force = 0x7FFFFu;
    diff = (b ^ ui.mix_sent) | ui.mix_force;
    for (i = 0; i < 38u && diff && sent < 6u; i++) {   /* (the lights that changed first, then the rest) */
        uint32_t j = i % 19u, note = j < 8u ? MIX_MUTE_NOTE(j) : j < 16u ? MIX_RECARM_NOTE(j - 8u) : j == 16u ? MIX_BANK_LEFT
                                     : j == 17u ? MIX_BANK_RIGHT : MIX_SOLO;
        if (!(diff >> j & 1u) || (i < 19u && !((b ^ ui.mix_sent) >> j & 1u)))
            continue;
        if (plat_midi_out_room(TO_USB) < 4u)
            break;
        if (b >> j & 1u)
            plat_midi_send(0x09u | 0x90u << 8 | note << 16 | 127u << 24, TO_USB);
        else
            plat_midi_send(0x09u | 0x90u << 8 | note << 16, TO_USB);   /* dark: a note on at velocity 0 (the MIDImix
                                                                         * ignores a note off for its lights) */
        ui.mix_sent = (ui.mix_sent & ~(1u << j)) | (b & 1u << j);
        ui.mix_force &= ~(1u << j);
        diff &= ~(1u << j);
        sent++;
    }
}

static void seq_masks(void)              /* step mode, once a frame: the shown page's steps where something of the picked
                                          * track begins, and where a lock is, a bit each by white key */
{
    int t = picked(), P = page_steps(), n = trk_nsteps(t), from, w, i;
    ui.m_trig = ui.m_lock = 0;
    if (!ui.seq || !set.track)
        return;
    if (ui.spage_until && plat_ms() - ui.spage_until >= 400u)
        ui.spage_until = 0;
    if (ui.spage >= trk_pages(t) && !ui.spage_until)   /* (the track got shorter: its last page; not in the 0.4 s after a
                                              * second bar was asked for, while it is on its way) */
        ui.spage = (uint8_t)(trk_pages(t) - 1);
    from = ui.spage * P;
    if (trk_drum(t)) {                       /* (a drum sound: the steps of the drum the EDIT page's DRUM picked, the one
                                              * a tap adds or takes away, 0.23; up to 0.22 every drum's together) */
        int nd = dabke_sound_drums(set.tsnd[t][0]), lane = ui.tdrum[t] % (nd ? nd : 1);
        for (w = 0; w < P && from + w < n; w++)
            if (step_lane(t, from + w, lane))
                ui.m_trig |= (uint16_t)(1u << w);
    } else
        for (w = 0; w < P && from + w < n; w++)
            if (step_trig(t, from + w))
                ui.m_trig |= (uint16_t)(1u << w);
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = sq.lock[i];
        if (l && DAB_LK_TRK(l) == t && DAB_LK_STEP(l) >= from && DAB_LK_STEP(l) < from + P && DAB_LK_STEP(l) < n)
            ui.m_lock |= (uint16_t)(1u << (DAB_LK_STEP(l) - from));
    }
}
static uint32_t hold_lights(void)          /* the keys of the picked track's frozen notes, lit bright (RAGA MEOW's: the key
                                            * of a held note found again, to move it or let it go) */
{
    const dabke_status_t *s = dabke_status();
    int t = picked(), i;
    uint32_t k, out = 0;
    if (!(s->frozen >> t & 1u) || ui.seq)
        return 0;
    for (k = 0; k < NKEYS; k++) {
        int m, note = 53 + (int)k + 12 * set.oct - (set.tsnd[t][0] == SF_BASS ? 24 : 0);
        (void)key_track(k < 12u, &m);
        if (m == DAB_NTRK)
            note = 53 + (int)k;
        for (i = 0; i < s->fz_n[t] && i < 4; i++)
            if ((s->fz_note[t][i] & 0x7Fu) == (uint32_t)note && !(s->fz_note[t][i] & 0x80u) == (m != DAB_NTRK))
                out |= 1u << k;
    }
    return out;
}
static void lights(void)
{
    const dabke_status_t *s = dabke_status();
    static const uint8_t PAGE_BTN[NPG] = {B_HOME, B_SEL, B_FX, B_ENV, B_LFO, B_GLO, B_EDIT};
    static const uint8_t WK[16] = PLAT_WHITE_KEYS;
    int lp = loop_state(picked());
    uint32_t b = ui.btn | 1u << (ui.save ? B_SAVE : PAGE_BTN[ui.page]), dk = 0, lit = ui.keys | hold_lights(), mid = 0, mb = 0;
    if (anything_sounds())                   /* PLAY: green while anything sounds */
        b |= LED_PLAY_GREEN;
    if (set.arp)
        b |= 1u << B_ARP;
    if (trk_frozen(picked()))                /* REC: lit while the picked track holds anything (frozen) */
        b |= 1u << B_REC;
    if (lp == LP_REC)                        /* SEQ: lit while the picked track's take records, at the second level while its
                                              * loop plays: steady, never blinking */
        b |= 1u << B_SEQ;
    else if (lp == LP_PLAY)
        mb |= 1u << B_SEQ;
    if (ui.edit_held)
        b |= 1u << B_EDIT;
    else if (ui.seq)                         /* (step mode: EDIT at the second level) */
        mb |= 1u << B_EDIT;
    if (ui.seq && set.track) {               /* step mode: the white keys are the page's steps. Lit: something begins
                                              * there. The second level, steadily: a lock there. Dim: the step playing.
                                              * The black keys: lit while played */
        int t = picked(), P = page_steps(), w, play = s->running ? (int)s->tstep[t] - ui.spage * P : -1;
        for (w = 0; w < 16; w++) {
            uint32_t bit = 1u << WK[w];
            lit &= ~bit;
            if (ui.m_lock >> w & 1u)
                mid |= bit;
            else if (ui.m_trig >> w & 1u)
                lit |= bit;
            if (w == play && w < P)
                dk |= bit;
        }
        lit &= ~dk;
        mid &= ~dk;
    } else if (ui.edit_held) {               /* EDIT held: the keys a quarter flat are lit dim */
        uint32_t k;
        for (k = 0; k < NKEYS; k++)
            if (set.ntune[(53 + k) % 12])
                dk |= 1u << k;
    } else if (picked() == PART_LEAD && left_is_lower())
        dk = 0xFFFu & ~lit;
    if (ui.sel_down && !ui.save) {           /* SEL held: the first eight white keys are the tracks, lit at the second
                                              * level, the picked one fully; the ninth the background (fully: picked for the
                                              * EFFECTS page and the MIXER); the other white keys dark */
        int w;
        for (w = 0; w < 16; w++) {
            uint32_t bit = 1u << WK[w];
            lit &= ~bit;
            mid &= ~bit;
            dk &= ~bit;
            if (w < DAB_NPART) {
                if (set.track == w + 1)
                    lit |= bit;
                else
                    mid |= bit;
            } else if (w == DAB_NPART) {
                if (ui.fx_bg)
                    lit |= bit;
                else
                    mid |= bit;
            }
        }
    }
    ui.lit_keys = lit;
    ui.dim_keys = dk;
    ui.mid_keys = mid;
    plat_lights(b, lit, 0, dk, 1);
    plat_lights_mid(mb & ~b, mid);
}

/* The USB port, as COMBO has it. With USB PORT set to COMPUTER (as it starts) it is a computer's or a phone's device
 * and nothing more. With AUTO it takes turns: a device for USB_DEVICE_MS; if no computer has it by then, a host looking
 * for a MIDImix (or any USB MIDI controller) for USB_HOST_MS; finding none, a device again, and so on. A switch stops
 * the main loop for a moment, so a turn begins and ends only in a quiet moment, never under the fingers; and none
 * begins in the first USB_BOOT_MS, while a fault would still count as a failed start. */
#define USB_DEVICE_MS 5000u
#define USB_HOST_MS 7000u
#define USB_NOMIDI_MS 60000u
#define USB_QUIET_MS 1500u
#define USB_BOOT_MS 30000u
static void usb_watch(void)
{
    uint32_t now = plat_ms();
    int m, quiet = now - ui.touched_at >= USB_QUIET_MS;
    if (set.ch[C_USB] || (plat_usb_session() != 0 && plat_sysex_room() != 0)) {
        if (ui.usb_host) {
            plat_usb_host(0);
            ui.usb_host = 0;
        }
        ui.usb_since = now;
    } else if (!ui.usb_host) {
        if (now - ui.usb_since >= USB_DEVICE_MS && now >= USB_BOOT_MS && quiet) {
            plat_usb_host(1);
            ui.usb_host = 1;
            ui.usb_nomidi = 0;
            ui.usb_since = now;
        }
    } else if (plat_usb_host_state() == USBH_CONNECTED) {
        ui.usb_since = now;
    } else if (now - ui.usb_since >= (ui.usb_nomidi ? USB_NOMIDI_MS : USB_HOST_MS) && quiet) {
        plat_usb_host(0);
        ui.usb_host = 0;
        ui.usb_since = now;
    }
    m = plat_usb_host_msg();
    if (m == USBH_MSG_MIDI) {
        ui.mix_seen = ui.mix_all = 1;
        app_say("CONTROLLER", "READY");
    } else if (m == USBH_MSG_LOST) {
        ui.mix_seen = 0;                     /* (when it speaks again: every light again) */
        ui.ra_down = 0;                      /* (its buttons let go with it) */
        ui.solo_fresh = 0;
        mix_master(100);                     /* (its master fader: a live scale, the MIDImix's only) */
        app_say("CONTROLLER", "UNPLUGGED");
    } else if (m == USBH_MSG_NOMIDI) {
        ui.usb_nomidi = 1;
    }
    if (plat_usb_lost()) {
        usb_lost_req = 1;
        ui.mix_seen = 0;
        mix_master(100);
    }
}

/* START FRESH: SAVE held while the FM-1 is switched on brings this page up instead of the home page. SAVE pressed
 * there: DABKE as on its first start. Its own objects in the flash are emptied (the settings, the sequencer's part,
 * the kept sounds; never the panel's calibration, nor anything another firmware keeps), then the start runs again as
 * it does on an empty flash, the same code: the defaults, the first ready sound, no loops, steps, locks or MY SOUNDs.
 * The render gives silence meanwhile and leaves the engine alone. A save that fails: nothing changes, and what was
 * emptied is written again. Any other button leaves the page, changing nothing: the home page, as any start. The keys,
 * the knobs and the MIDImix do nothing there */
#define FRESH_WORDS "EVERY SETTING, EVERY TRACK'S SOUND, THE LOOPS, THE STEPS, THE LOCKS AND THE MY SOUNDS GO BACK TO HOW " \
                    APP_NAME " WAS ON ITS FIRST START"
static void fresh_start(void)
{
    static const uint8_t OBJ[3] = {OBJ_LIVE, OBJ_SEQ, OBJ_KEPT};
    static const uint32_t FRESH = 0x30464B44u;   /* ("DKF0": the settings' place in the pool held by a mark that is no
                                          * record, so the move from 0.24's pairs never runs again on what was there:
                                          * a first start's settings, app_init) */
    uint32_t btn = ui.btn, keys = ui.keys;
    int i;
    for (i = 0; i < 3; i++)                  /* (0.25: the session and the kept sounds; KEEP THE JAM's places and L are
                                              * his jams, kept) */
        if (plat_store_save(OBJ[i], &FRESH, i ? 0u : 4u) != 0) {   /* (an empty object: none there, as on a new FM-1) */
            changed();                   /* (the settings and the sequencer's part written again, as they are) */
            sq_changed();
            app_say("NOT STARTED FRESH", 0);
            return;
        }
    hush = 1;
    ram_forget();
    app_init();
    boot_ui = 0;
    ui.btn = btn;                        /* (SAVE still down: not a press) */
    ui.keys = keys;
    app_ui_init();
    hush = 0;
    app_say("STARTED FRESH", 0);
}
static void fresh_input(uint32_t btn)
{
    uint32_t down = btn & ~ui.btn, k;
    if (TOUCH_ON())
        touch_poll();
    ui.keys = touch_keys();              /* (a key held as the page goes: not a press) */
    for (k = 0; k < NE; k++)
        (void)plat_enc((int)k);
    mix_r = mix_w;
    if (btn != ui.btn)
        ui.ver++;
    ui.btn = btn;
    if (down >> B_SAVE & 1u) {
        fresh_start();
        return;
    }
    if (down) {
        ui.fresh = 0;
        app_ui_init();                   /* (the home page, as any start opens it) */
        app_say("EVERYTHING KEPT", 0);
        return;
    }
    plat_lights(btn | 1u << B_SAVE, 0, 0, 0, 1);
    plat_lights_mid(0, 0);
}

static inline __attribute__((always_inline)) float lean_of(uint32_t p)   /* (0.41) a key's pressure as read (0..127)
                                          * as the lean sent, 0..1: RAGA MEOW 0.47's (app.c input): from 8 up, all of it at
                                          * 108; up to 0.40 p / 127, from 10 (a step of 10/127 as a lean began) and all of
                                          * it only at 127 */
{
    float v = (float)(p > 8u ? p - 8u : 0u) * (1.0f / 100.0f);
    return v > 1.0f ? 1.0f : v;
}
static DAB41_CODE void dabke_pressure41(int tracks, float v)   /* (0.41) input's lean, sent as RAGA MEOW's (lean_of):
                                          * input works out p / 127 as up to 0.40, the pressure p taken back from it here
                                          * (exactly: checked for every p to 99,999) */
{
    dabke_pressure(tracks, lean_of((uint32_t)(v * 127.0f + 0.5f)));
}
static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, pmax = 0, ptrk = 0;
    int32_t e;
    int touch = TOUCH_ON();
    if (ui.fresh) {
        fresh_input(btn);
        return;
    }
    midi_pick = (int8_t)(set.track - 1);     /* (the notes in play the picked track too) */
    if (touch)
        touch_poll();                        /* the sensed keys' presses, velocities and pressure */
    keys = touch_keys();                     /* (plat_keys while the touch is off) */
    if (keys != ui.keys || btn != ui.btn)
        ui.touched_at = plat_ms();
    for (k = 0; k < NB; k++)                 /* buttons first: EDIT held before the keys it tunes */
        if ((btn >> k & 1u) && !(ui.btn >> k & 1u))
            press((int)k);
    if (ui.edit_held) {                      /* EDIT let go, nothing done with it: the EDIT page (its next row). Held a
                                              * second, nothing done with it: step mode on or off */
        if (!(btn >> B_EDIT & 1u)) {
            ui.edit_held = 0;
            if (!ui.edit_used && !ui.edit_done)
                page_open(PG_EDIT);
            ui.ver++;
        } else if (!ui.edit_used && !ui.edit_done && !ui.wdown && plat_ms() - ui.edit_at >= 1000u) {
            ui.edit_done = 1;
            step_mode(!ui.seq);
        }
    }
    if (ui.sel_down && !(btn >> B_SEL & 1u)) {   /* SEL let go alone: the MAQAM page at its first row, on every page; on
                                              * it, its next row */
        ui.sel_down = 0;
        if (!ui.sel_used) {
            if (ui.page == PG_SEL)
                page_open(PG_SEL);
            else {
                ui.page = PG_SEL;
                ui.row[PG_SEL] = 0;
                say(PAGE_TITLE[PG_SEL]);
            }
        }
        ui.ver++;
    }
    if (ui.arp_held && !(btn >> B_ARP & 1u)) {   /* ARP let go: on or off, unless it was used as a shift or held long
                                              * enough for its panel (only to look at it), as RAGA MEOW's */
        ui.arp_held = 0;
        if (!ui.arp_used && plat_ms() - ui.arp_at < ARP_LOOK_MS)
            arp_toggle();
        ui.ver++;
    }
    seq_hold42(btn, plat_ms());              /* (SEQ let go, or held a second. 0.42: a layer's, seq_hold42; else
                                              * seq_hold, 0.41's) */
    fx_hold(btn);                            /* (FX let go, or held a second) */
    if (ui.play_down) {                      /* PLAY while the rhythm runs: let go, everything stops (or comes back);
                                              * held 0.4 s, a fill-in */
        if (!(btn >> B_PLAY & 1u)) {
            ui.play_down = 0;
            if (!ui.play_done)
                play_press();
        } else if (!ui.play_done && plat_ms() - ui.play_at >= 400u) {
            ui.play_done = 1;
            dabke_fill(-1);
            say("FILL IN");
        }
    }
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit))
            key_down(k, set.ch[C_TOUCH] ? (int)touch_vel(k) : 100);
        else if (!(keys & bit) && (ui.keys & bit))
            key_up(k);
        else if ((keys & bit) && set.ch[C_PRESS] && (ui.keynote[k] & 0x8000u)) {   /* a key with a note, on any
                                              * track: its pressure is that track's */
            uint32_t p = touch_pressure(k), m = ui.keynote[k] >> 7 & 15u;
            if (p > pmax)
                pmax = p;
            if (p >= 8u)                     /* (0.41: RAGA MEOW's 8; up to 0.40 10) */
                ptrk |= 1u << (m < DAB_NTRK ? m : PART_LEFT);
        }
    }
    ui.keys = keys;
    if (pmax < 8u)                           /* (a key at rest reads a little: not a bend. 0.41: under 8, RAGA MEOW 0.47's
                                              * app.c input; up to 0.40 under 10, and 10 sent as 10/127 at once) */
        pmax = 0;
    if (touch)                               /* (the readout's peaks) */
        for (k = 0; k < NKEYS; k++)
            if ((keys >> k & 1u) && touch_pressure(k) > ui.raw_peak)
                ui.raw_peak = touch_pressure(k);
    if (pmax > ui.cnt_peak)
        ui.cnt_peak = (uint8_t)pmax;
    if (pmax && ptrk != ui.press_trk) {      /* (another track leant on: said even when the pressure is the same) */
        ui.press_trk = (uint8_t)ptrk;
        ui.press_sent = (uint8_t)pmax;
        dabke_pressure41((int)ptrk, (float)pmax * (1.0f / 127.0f));
    } else if ((uint8_t)pmax != ui.press_sent && (pmax == 0 || pmax > ui.press_sent + 1u || pmax + 1u < ui.press_sent)) {
        ui.press_sent = (uint8_t)pmax;
        dabke_pressure41(pmax ? (int)ptrk : 0, (float)pmax * (1.0f / 127.0f));
    }
    if (btn != ui.btn)
        ui.ver++;
    ui.btn = btn;
    for (k = 0; k < NE; k++)
        if ((e = plat_enc((int)k)) != 0) {
            ui.touched_at = plat_ms();
            turn((int)k, (int)e);
        }
    while (mix_r != mix_w) {
        uint32_t pkt = mix_ring[mix_r % MIX_RING];
        mix_r++;
        mix_take(pkt);
    }
    if (ui.cc_win_at && plat_ms() - ui.cc_win_at >= 120u) {   /* the MIDImix's controls moved in the last 120 ms: one alone,
                                              * said, and said on as it moves; more (a SEND ALL, even split over frames):
                                              * nothing said */
        ui.cc_win_at = 0;
        if (ui.cc_n == 1u) {
            ui.cc_live = 1;
            if (ui.cc_pid != K_MIXLVL)       /* (a strip's control alone: its track is BANK's; a SEND ALL touches none) */
                strip_touch(ui.cc_strip);
            strip_say_at(ui.cc_strip, ui.cc_pid, ui.cc_val);
        }
    }
    recarm_hold();                           /* (a MIDImix REC ARM held a second: its track cleared) */
    if (ui.scene_dirty) {                    /* the scene fader moved: its controls again, once */
        int c;
        ui.scene_dirty = 0;
        for (c = 0; c < 4 * DAB_NPART; c++)
            if (IS_KNOB(ctl_id(c)))
                par_send(ctl_id(c));
    }
    lights();
}

void app_overload(void) { dabke_overload(); }

int app_sysex(const uint8_t *p, uint32_t n)
{
    (void)p, (void)n;
    return 0;
}

void app_input_only(void) { input(); }

/* ================================================================ drawing ===== */
/* The screen is drawn in strips (the canvas is at most 240 x 144), each in screen coordinates: everything when
 * something shown changes, the moving parts (the scene, the tracks' list, a page's picture) 25 or 15 times a second.
 * Every page is RAGA MEOW's label (fm1-organ/LOGIC.md, 11-24): its paper, ink and red, its top line, its frame with the
 * page's name on a red ribbon and a dot a row, its picture, its four glasses; the shapes there have soft edges (each
 * pixel by how much of it the shape covers). The home page's scene (scene.c) keeps DABKE's own colours and pixels. */
static int32_t reg_y0, reg_y1;
static int32_t clip_x0, clip_y0, clip_x1 = 240, clip_y1 = 240;
static uint8_t paper_on;                 /* drawing on the paper: lines, discs and ellipses soft (the scene: 0, its own) */

static void clip_set(int32_t x, int32_t y, int32_t w, int32_t h)
{
    clip_x0 = x;
    clip_y0 = y;
    clip_x1 = x + w;
    clip_y1 = y + h;
}
static void clip_all(void) { clip_set(0, 0, 240, 240); }
static int in_strip(int32_t y0, int32_t y1) { return y1 > reg_y0 && y0 < reg_y1; }

static int32_t ri(float v) { return (int32_t)fm_floorf(v + 0.5f); }

static void px(int32_t x, int32_t y, uint16_t c)
{
    if (x < clip_x0 || x >= clip_x1 || y < clip_y0 || y >= clip_y1)
        return;
    cv_pset(x, y, c);
}

static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t x1 = x + w, y1 = y + h;
    if (x < clip_x0)
        x = clip_x0;
    if (y < clip_y0)
        y = clip_y0;
    if (x1 > clip_x1)
        x1 = clip_x1;
    if (y1 > clip_y1)
        y1 = clip_y1;
    if (x1 > x && y1 > y)
        cv_rect(x, y, x1 - x, y1 - y, c);
}

static void boxf(float x, float y, float w, float h, uint16_t c)
{
    int32_t x0 = ri(x), y0 = ri(y), x1 = ri(x + w), y1 = ri(y + h);
    if (w <= 0.05f || h <= 0.05f)
        return;
    if (x1 <= x0)
        x1 = x0 + 1;
    if (y1 <= y0)
        y1 = y0 + 1;
    box(x0, y0, x1 - x0, y1 - y0, c);
}

static uint16_t mixc(uint16_t a, uint16_t b, float f)
{
    int32_t ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    int32_t q = ri(f * 256.0f);
    q = clamp(q, 0, 256);
    return (uint16_t)(((ar + ((br - ar) * q >> 8)) << 11) | ((ag + ((bg - ag) * q >> 8)) << 5) |
                      (ab + ((bb - ab) * q >> 8)));
}

/* ---- RAGA MEOW's soft shapes: each pixel by how much of it the shape covers, inside the clip and the strip ---- */
static int32_t rows_from(float y)
{
    int32_t r = (int32_t)fm_floorf(y), lo = reg_y0 > clip_y0 ? reg_y0 : clip_y0;
    return r < lo ? lo : r;
}
static int32_t rows_to(float y)
{
    int32_t r = (int32_t)fm_floorf(y) + 1, hi = reg_y1 < clip_y1 ? reg_y1 : clip_y1;
    return r > hi ? hi : r;
}
static inline void a_blend(int32_t x, int32_t y, uint16_t c, float a)
{
    int32_t row = y + cv_oy;
    uint32_t i;
    if (a <= 0.004f || x < clip_x0 || x >= clip_x1 || y < clip_y0 || y >= clip_y1 || row < 0 || row >= (int32_t)cv_h)
        return;
    i = (uint32_t)row * 240u + (uint32_t)x;
    cv_px[i] = swap16(a >= 0.996f ? c : mixc(swap16(cv_px[i]), c, a));
}
static void a_span(int32_t y, float xl, float xr, uint16_t c, float a)   /* a row from xl to xr, its two ends soft; a:
                                          * how much of the row the shape covers (its top and bottom rows) */
{
    int32_t il, ir;
    if (xr <= xl || a <= 0.004f || y < clip_y0 || y >= clip_y1)
        return;
    il = (int32_t)fm_floorf(xl);
    ir = (int32_t)fm_floorf(xr);
    if (il == ir) {
        a_blend(il, y, c, (xr - xl) * a);
        return;
    }
    a_blend(il, y, c, ((float)(il + 1) - xl) * a);
    if (ir > il + 1) {
        if (a >= 0.996f) {
            int32_t x0 = il + 1 < clip_x0 ? clip_x0 : il + 1, x1 = ir > clip_x1 ? clip_x1 : ir, row = y + cv_oy;
            if (x1 > x0 && row >= 0 && row < (int32_t)cv_h) {
                uint16_t sc = swap16(c), *p = &cv_px[(uint32_t)row * 240u + (uint32_t)x0];
                int32_t k;
                for (k = x0; k < x1; k++)
                    *p++ = sc;
            }
        } else {
            int32_t k;
            for (k = il + 1; k < ir; k++)
                a_blend(k, y, c, a);
        }
    }
    a_blend(ir, y, c, (xr - (float)ir) * a);
}
static void a_ell(float cx, float cy, float rx, float ry, uint16_t c)   /* a filled ellipse, row by row */
{
    int32_t y, y1 = rows_to(cy + ry + 1.0f);
    float iry = 1.0f / ry;
    for (y = rows_from(cy - ry - 1.0f); y < y1; y++) {
        float top = (float)y, bot = top + 1.0f, a = 1.0f, yc, dy, w;
        if (top < cy - ry)                   /* (the shape's top and bottom rows: covered in part) */
            a = bot - (cy - ry);
        if (bot > cy + ry)
            a = fm_minf(a, (cy + ry) - top);
        if (a <= 0.0f)
            continue;
        yc = fm_clampf(top + 0.5f, cy - ry + 0.25f, cy + ry - 0.25f);
        dy = (yc - cy) * iry;
        w = 1.0f - dy * dy;
        if (w <= 0.0f)
            continue;
        w = rx * fm_sqrtf(w);
        a_span(y, cx - w, cx + w, c, fm_minf(a, 1.0f));
    }
}
static void a_poly(const float *p, int n, uint16_t c)   /* a filled convex polygon, row by row */
{
    float lo_y = 1e9f, hi_y = -1e9f;
    int i;
    int32_t y, ya, yb;
    for (i = 0; i < n; i++) {
        lo_y = fm_minf(lo_y, p[2 * i + 1]);
        hi_y = fm_maxf(hi_y, p[2 * i + 1]);
    }
    ya = rows_from(lo_y);
    yb = rows_to(hi_y);
    for (y = ya; y < yb; y++) {
        float top = (float)y, bot = top + 1.0f, a = 1.0f, yc, xl = 1e9f, xr = -1e9f;
        if (top < lo_y)
            a = bot - lo_y;
        if (bot > hi_y)
            a = fm_minf(a, hi_y - top);
        if (a <= 0.0f)
            continue;
        yc = fm_clampf(top + 0.5f, lo_y + 0.01f, hi_y - 0.01f);
        for (i = 0; i < n; i++) {            /* where the row crosses each edge */
            int j = (i + 1) % n;
            float y0 = p[2 * i + 1], y1 = p[2 * j + 1];
            if ((yc >= y0 && yc <= y1) || (yc >= y1 && yc <= y0)) {
                if (y1 == y0) {
                    xl = fm_minf(xl, fm_minf(p[2 * i], p[2 * j]));
                    xr = fm_maxf(xr, fm_maxf(p[2 * i], p[2 * j]));
                } else {
                    float x = p[2 * i] + (p[2 * j] - p[2 * i]) * (yc - y0) / (y1 - y0);
                    xl = fm_minf(xl, x);
                    xr = fm_maxf(xr, x);
                }
            }
        }
        if (xr > xl)
            a_span(y, xl, xr, c, fm_minf(a, 1.0f));
    }
}
static void a_quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, uint16_t c)
{
    float p[8] = {x0, y0, x1, y1, x2, y2, x3, y3};
    a_poly(p, 4, c);
}
static void a_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c)
{
    float p[6] = {x0, y0, x1, y1, x2, y2};
    a_poly(p, 3, c);
}
static void a_seg(float x0, float y0, float x1, float y1, float w, uint16_t c)   /* a line w wide, its ends round */
{
    float dx = x1 - x0, dy = y1 - y0, ll = dx * dx + dy * dy, il = ll > 0.0001f ? 1.0f / ll : 0.0f, r = w * 0.5f;
    int32_t y, x, ya = rows_from(fm_minf(y0, y1) - r - 1.0f), yb = rows_to(fm_maxf(y0, y1) + r + 1.0f);
    int32_t xa = (int32_t)fm_floorf(fm_minf(x0, x1) - r - 1.0f), xb = (int32_t)fm_floorf(fm_maxf(x0, x1) + r + 2.0f);
    if (xa < clip_x0)
        xa = clip_x0;
    if (xb > clip_x1)
        xb = clip_x1;
    for (y = ya; y < yb; y++)
        for (x = xa; x < xb; x++) {
            float px_ = (float)x + 0.5f - x0, py_ = (float)y + 0.5f - y0, t = (px_ * dx + py_ * dy) * il, ex, ey;
            t = fm_clampf(t, 0.0f, 1.0f);
            ex = px_ - t * dx;
            ey = py_ - t * dy;
            a_blend(x, y, c, r + 0.5f - fm_sqrtf(ex * ex + ey * ey));
        }
}
static void a_rim(float x, float y, float w, float h, float lw, uint16_t c)   /* a box's edges, lw wide, centred on them */
{
    float a = lw * 0.5f;
    a_quad(x - a, y - a, x + w + a, y - a, x + w + a, y + a, x - a, y + a, c);
    a_quad(x - a, y + h - a, x + w + a, y + h - a, x + w + a, y + h + a, x - a, y + h + a, c);
    a_quad(x - a, y - a, x + a, y - a, x + a, y + h + a, x - a, y + h + a, c);
    a_quad(x + w - a, y - a, x + w + a, y - a, x + w + a, y + h + a, x + w - a, y + h + a, c);
}
static void a_arc(float cx, float cy, float r, float a0, float a1, float w, uint16_t c)   /* (in turns) */
{
    int k, n = 14;
    float px_ = cx + r * fm_cosf(a0 * FM_TWO_PI), py_ = cy + r * fm_sinf(a0 * FM_TWO_PI);
    for (k = 1; k <= n; k++) {
        float a = (a0 + (a1 - a0) * (float)k / (float)n) * FM_TWO_PI, x = cx + r * fm_cosf(a), y = cy + r * fm_sinf(a);
        a_seg(px_, py_, x, y, w, c);
        px_ = x;
        py_ = y;
    }
}

/* ---- DABKE's own: hard pixels for its scene; on the paper the lines, discs and ellipses are the soft ones ---- */
static void seg(float fx0, float fy0, float fx1, float fy1, uint16_t c, int lw)
{
    int32_t x0, y0, x1, y1, dx, sx, dy, sy, err, guard = 1000, steep;
    if (paper_on) {                          /* (its pixels' middles: as the hard line lands; a little bolder, as RAGA
                                              * MEOW's ink) */
        a_seg(fx0 + 0.5f, fy0 + 0.5f, fx1 + 0.5f, fy1 + 0.5f, lw <= 1 ? 1.6f : (float)lw + 0.4f, c);
        return;
    }
    x0 = ri(fx0), y0 = ri(fy0), x1 = ri(fx1), y1 = ri(fy1);
    dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    err = dx + dy, steep = -dy > dx;
    while (guard--) {
        int32_t e2 = 2 * err;
        px(x0, y0, c);
        if (lw >= 2)
            steep ? px(x0 + 1, y0, c) : px(x0, y0 + 1, c);
        if (lw >= 3)
            steep ? px(x0 - 1, y0, c) : px(x0, y0 - 1, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static float pl_x, pl_y;
static int pl_n, pl_w;
static uint16_t pl_c;
static void pl_start(uint16_t c, int lw)
{
    pl_n = 0;
    pl_c = c;
    pl_w = lw;
}
static void pl_to(float x, float y)
{
    if (pl_n++)
        seg(pl_x, pl_y, x, y, pl_c, pl_w);
    pl_x = x;
    pl_y = y;
}

static void disc(float cx, float cy, float r, uint16_t c)
{
    int32_t y = ri(cy - r - 0.5f), y1 = ri(cy + r + 0.5f);
    if (r < 1.0f) {
        box(ri(cx - 0.5f), ri(cy - 0.5f), 1, 1, c);
        return;
    }
    if (paper_on) {
        a_ell(cx, cy, r, r, c);
        return;
    }
    for (; y <= y1; y++) {
        float dy = (float)y + 0.5f - cy, hw2 = r * r - dy * dy, hw;
        int32_t x0, x1;
        if (hw2 < 0.0f)
            continue;
        hw = fm_sqrtf(hw2);
        x0 = ri(cx - hw);
        x1 = ri(cx + hw);
        if (x1 <= x0)
            x1 = x0 + 1;
        box(x0, y, x1 - x0, 1, c);
    }
}

static void arc(float cx, float cy, float r, float a0, float a1, uint16_t c, int lw)
{
    int k, n = (int)(r * fm_fabsf(a1 - a0) * 0.6f) + 6;
    pl_start(c, lw);
    for (k = 0; k <= n; k++) {
        float a = a0 + (a1 - a0) * (float)k / (float)n;
        pl_to(cx + fm_cosf(a) * r, cy + fm_sinf(a) * r);
    }
}

static void circ(float cx, float cy, float r, uint16_t c, int lw) { arc(cx, cy, r, 0.0f, FM_TWO_PI, c, lw); }

static void ellipse(float cx, float cy, float rx, float ry, uint16_t c)   /* filled, upright: a row at a time */
{
    int32_t y = ri(cy - ry - 0.5f), y1 = ri(cy + ry + 0.5f);
    if (paper_on) {
        a_ell(cx, cy, rx, ry, c);
        return;
    }
    for (; y <= y1; y++) {
        float dy = ((float)y + 0.5f - cy) / ry, w2 = 1.0f - dy * dy, hw;
        int32_t x0, x1;
        if (w2 < 0.0f)
            continue;
        hw = rx * fm_sqrtf(w2);
        x0 = ri(cx - hw);
        x1 = ri(cx + hw);
        if (x1 <= x0)
            x1 = x0 + 1;
        box(x0, y, x1 - x0, 1, c);
    }
}

static void frame(float x, float y, float w, float h, uint16_t c)
{
    int32_t x0 = ri(x), y0 = ri(y), x1 = ri(x + w), y1 = ri(y + h);
    box(x0, y0, x1 - x0 + 1, 1, c);
    box(x0, y1, x1 - x0 + 1, 1, c);
    box(x0, y0, 1, y1 - y0 + 1, c);
    box(x1, y0, 1, y1 - y0 + 1, c);
}

static uint32_t rnd_s = 0x9E3779B9u;
static float rndf(void)
{
    rnd_s = rnd_s * 1664525u + 1013904223u;
    return (float)(rnd_s >> 8) * (1.0f / 16777216.0f);
}

/* text at a baseline, in capitals but a note's flat ("Bb") a small b. T: its pixel size picks the face (DABKE's own
 * drawings); TX: RAGA MEOW's, face 0 T, 1 XS, 2 B, 3 M, 4 L (M and L capitals only). align 0 left, 1 centre, 2 right;
 * max: the widest it may be (T and TXF: a smaller face, then cut; TX: cut) */
static const felucca_font_t *const FACE[5] = {&FONT_T, &FONT_XS, &FONT_B, &FONT_M, &FONT_L};
static const uint8_t ASC[5] = {10, 12, 13, 19, 26};
static int caps(const char *s, char *u, int f)   /* s in capitals into u (47 at most) as face f writes it; its length */
{
    int n = 0;
    while (s[n] && n < 47) {
        int flat = s[n] == 'b' && n > 0 && s[n - 1] >= 'A' && s[n - 1] <= 'G' && (s[n + 1] < 'a' || s[n + 1] > 'z');
        u[n] = flat && FACE[f]->last >= 'b' ? 'b' : (char)up_char((uint8_t)s[n]);
        n++;
    }
    u[n] = 0;
    return n;
}
static int32_t text_out(const char *u, int n, int32_t x, int32_t yb, int f, uint16_t c, int align, int32_t maxw)
{
    char v[48];
    int32_t w, top;
    int k;
    for (k = 0; k <= n; k++)
        v[k] = u[k];
    w = text_w(FACE[f], v);
    while (maxw && w > maxw && n > 1) {
        v[--n] = 0;
        w = text_w(FACE[f], v);
    }
    if (align == 1)
        x -= w / 2;
    else if (align == 2)
        x -= w;
    top = yb - ASC[f];
    if (!in_strip(top, top + FACE[f]->h))
        return x + w;
    return cv_text(x, top, FACE[f], v, c);
}
static int32_t T(const char *s, int32_t x, int32_t yb, int size, uint16_t c, int align, int32_t maxw)
{
    char u[48];
    int f = size <= 10 ? 0 : size <= 13 ? 1 : size <= 17 ? 2 : size <= 24 ? 3 : 4, n;
    n = caps(s, u, f);
    while (maxw && text_w(FACE[f], u) > maxw && f > 0)
        n = caps(s, u, --f);
    return text_out(u, n, x, yb, f, c, align, maxw);
}
static int32_t TX(const char *s, int32_t x, int32_t yb, int face, uint16_t c, int align, int32_t maxw)
{
    char u[48];
    int n = caps(s, u, face);
    return text_out(u, n, x, yb, face, c, align, maxw);
}
static int32_t text_wf(const char *s, int face)   /* its width in that face, as TX writes it */
{
    char u[48];
    caps(s, u, face);
    return text_w(FACE[face], u);
}
static int32_t TXF(const char *s, int32_t x, int32_t yb, int face, uint16_t c, int align, int32_t maxw)   /* TX, fitted:
                                          * a face smaller while the text is wider than maxw (L to M, M to B, B to XS, XS
                                          * to T), cut only past the smallest */
{
    while (maxw && face > 0 && text_wf(s, face) > maxw)
        face--;
    return TX(s, x, yb, face, c, align, maxw);
}

/* the half-flat sign (a flat with a stroke through its stem), as maqam music writes it */
static void halfflat(int32_t x, int32_t yb, int32_t h, uint16_t c)
{
    float top = (float)(yb - h), mid = (float)yb - (float)h * 0.38f;
    seg((float)x, top, (float)x, (float)yb, c, 2);
    arc((float)x + 1.0f, mid + (float)h * 0.18f, (float)h * 0.22f, -1.4f, 1.5f, c, 2);
    seg((float)x - 3.0f, top + (float)h * 0.38f, (float)x + 3.0f, top + (float)h * 0.22f, c, 1);
}

/* ---- the screens ---- */
static float fmodp(float a, float m) { return a - fm_floorf(a / m) * m; }   /* a % m, never below 0 */

static int arp_panel_up(void) { return ui.arp_held && (ui.arp_used || ms_now - ui.arp_at >= ARP_LOOK_MS); }
static void lock_name(int t, int id, char *b)   /* a locked knob by name, as seen from track t: its own strip's "CUTOFF",
                                                  * another track's "T2 CUTOFF", any other knob's own word */
{
    int k, own = -1;
    char n[4] = {'T', '1', ' ', 0};
    b[0] = 0;
    for (k = 0; k < DAB_NPART; k++)
        if (id == P_SEND + k || id == P_FILTER + k || id == P_PITCH + k || id == PART_PAR[k])
            own = k;
    if (own < 0 || (id >= P_LOWEQ && id <= P_LOWEQ_LAST)) {
        text_cat(b, PAR[id].word);
        return;
    }
    if (own != t) {
        n[1] = (char)('1' + own);
        text_cat(b, n);
    }
    text_cat(b, strip_word(id));
}
static int step_words(int t, int st, char *a, char *b2)   /* the held step: "STEP 5: CUTOFF DARK 30, PITCH UP 2" (a
                                                            * second line when the first is full; each 72 characters:
                                                            * a line takes no more once it is past 26). How many locks */
{
    char w[32], *o = a;
    int i, n = 0;
    step_name(st, a);
    b2[0] = 0;
    for (i = 0; i < DAB_NLOCK; i++) {
        uint32_t l = sq.lock[i];
        int len = 0;
        if (!l || DAB_LK_TRK(l) != t || DAB_LK_STEP(l) != st)
            continue;
        while (o[len])
            len++;
        if (o == a && len > 26) {            /* (the first line full: on to the second) */
            o = b2;
            len = 0;
        }
        if (len > 26)
            break;
        text_cat(o, o == a && !n ? ": " : len ? ", " : "");
        if (DAB_LK_ID(l) == DAB_LK_SOUND) {  /* (its sound: "SOUND CLAY") */
            text_cat(o, "SOUND ");
            sound_label(SF_KICK + (DAB_LK_VAL(l) >> 4 & 3), DAB_LK_VAL(l) & 15, w);
        } else {
            lock_name(t, DAB_LK_ID(l), w);
            text_cat(o, w);
            text_cat(o, " ");
            value_words(DAB_LK_ID(l), DAB_LK_VAL(l), w);
        }
        text_cat(o, w);
        n++;
    }
    if (!n)
        text_cat(a, ": NO LOCKS");
    return n;
}
#include "scene.c"

/* ---- the inks. The names DABKE's drawings use (K_WH their line, K_AMB what moves, K_GR and K_DIM fainter, K_BOX and
 * K_KBG their ground, K_BLACK, K_RED, K_LK a lock) are its dark screen's at the top of this file, and the scene (scene.c,
 * just above) keeps them. From here on they are the paper's: white is ink, black and the ground are the paper, amber
 * and red RAGA MEOW's red, a lock a blue that reads on the paper; inks() fades them toward the paper (the ARP panel's
 * other row) ---- */
#undef K_BLACK
#undef K_WH
#undef K_AMB
#undef K_GR
#undef K_DIM
#undef K_BOX
#undef K_KBG
#undef K_RED
#undef K_LK
#define K_PAPER RGB(239, 228, 200)       /* RAGA MEOW's (fm1-meend app.c): the label's paper, its grain, the ink, ... */
#define K_GRAIN RGB(225, 212, 178)
#define K_INK RGB(29, 27, 26)
#define K_CREAM RGB(243, 234, 210)
#define K_CREAM2 RGB(217, 205, 176)
#define K_TEAL RGB(42, 127, 134)
#define K_FOAM RGB(239, 138, 118)
#define K_GLASS RGB(252, 249, 240)
#define K_MOUTH RGB(122, 26, 18)
#define K_WOOD RGB(150, 84, 40)
#define K_WOOD2 RGB(108, 52, 21)
#define K_FLAME RGB(250, 196, 70)
#define K_SKIN RGB(196, 140, 98)         /* (the singer's, scene.c's) */
#define K_FAINT mixc(K_INK, K_PAPER, 0.4f)   /* (the names under the glasses) */
static const uint16_t INK_PAPER[9] = {K_PAPER, K_INK, RGB(210, 58, 42), RGB(113, 107, 96), RGB(150, 136, 112), K_CREAM2,
                                      K_PAPER, RGB(210, 58, 42), RGB(38, 104, 170)};
static uint16_t ink_now[9];
#define K_BLACK ink_now[0]
#define K_WH ink_now[1]
#define K_AMB ink_now[2]
#define K_GR ink_now[3]
#define K_DIM ink_now[4]
#define K_BOX ink_now[5]
#define K_KBG ink_now[6]
#define K_RED ink_now[7]
#define K_LK ink_now[8]
static void inks(float fade)             /* the paper's inks, faded that far toward the paper (0: as they are) */
{
    int i;
    for (i = 0; i < 9; i++)
        ink_now[i] = mixc(INK_PAPER[i], K_PAPER, fade);
}

/* ---- RAGA MEOW's label: the paper, the frame, the ribbon, the dots, the top line, the glasses ---- */
static void paper(void)                  /* the paper's grain (a strip starts as the paper): the same dots every time */
{
    uint32_t s = 9u, i;
    for (i = 0; i < 600u; i++) {
        int32_t x, y;
        s = s * 1664525u + 1013904223u;
        x = (int32_t)((s >> 16) * 240u >> 16);   /* (its top bits scaled to 0..239: no division) */
        s = s * 1664525u + 1013904223u;
        y = (int32_t)((s >> 16) * 240u >> 16);
        if (y >= reg_y0 && y < reg_y1)
            cv_pset(x, y, K_GRAIN);
    }
}
static void label_frame(float y, float h)
{
    a_rim(5.0f, y, 230.0f, h, 2.0f, K_INK);
    a_rim(9.0f, y + 4.0f, 222.0f, h - 8.0f, 1.0f, K_INK);
}
static void banner(const char *word, float cx, float y, float w, int face)   /* red, its ends notched, cream letters */
{
    float a = cx - w * 0.5f, b = cx + w * 0.5f;
    if (!in_strip((int32_t)y - 2, (int32_t)y + 22))
        return;
    a_quad(a, y, cx, y, cx, y + 10.0f, a + 8.0f, y + 10.0f, K_RED);
    a_quad(a + 8.0f, y + 10.0f, cx, y + 10.0f, cx, y + 20.0f, a, y + 20.0f, K_RED);
    a_quad(cx, y, b, y, b - 8.0f, y + 10.0f, cx, y + 10.0f, K_RED);
    a_quad(cx, y + 10.0f, b - 8.0f, y + 10.0f, b, y + 20.0f, cx, y + 20.0f, K_RED);
    TXF(word, (int32_t)cx, (int32_t)(y + 15.0f), face, K_CREAM, 1, (int32_t)w - 20);
}
static void row_dots(int n, int sel, float x, float y)   /* a dot a row, the one shown red */
{
    int i;
    float sp = n > 6 ? 6.5f : n > 3 ? 7.0f : 9.0f;
    for (i = 0; i < n && n > 1; i++)
        a_ell(x + (float)i * sp, y, n > 3 ? 2.6f : 3.0f, n > 3 ? 2.6f : 3.0f, i == sel ? K_RED : mixc(K_PAPER, K_INK, 0.25f));
}
static float dots_x(int n)               /* where a page's dots begin, at the right of its ribbon */
{
    return n > 6 ? 224.0f - 6.5f * (float)(n - 1) : n > 3 ? 214.0f - 7.0f * (float)(n - 1) : 194.0f;
}
static float ribbon_w(int n) { return n > 6 ? 100.0f : n > 3 ? 108.0f : 120.0f; }   /* (room for its dots) */
static void top_line(int home)           /* RAGA MEOW's: at the left the picked track and its sound (the home page), else
                                          * DABKE; at the right the maqam on its root (a root a quarter tone flat: its
                                          * sign). A message, or a held step's locks, over both, in red */
{
    char b[72], b2[72];
    int32_t end, room, flat = set.ntune[set.ch[C_ROOT] % 12] < 0;
    if (!in_strip(0, 17))
        return;
    if (step_held() && !ui.save && !arp_panel_up()) {   /* a step held, on any page: its locks ("STEP 5: REVERB 37") */
        step_words(picked(), ui.sstep, b, b2);
        TXF(b, 6, 13, 1, K_RED, 0, 228);
        return;
    }
    if (ms_now < ui.msg_until) {
        TXF(ui.msg, 6, 13, 1, K_RED, 0, 228);
        return;
    }
    if (home) {                          /* "3 SAZ" (its arpeggio on: "3 SAZ ARP") */
        char n[32];
        b[0] = (char)('1' + picked());
        b[1] = ' ';
        b[2] = 0;
        track_sound(picked(), n);
        text_cat(b, n);
        if (set.arp)
            text_cat(b, " ARP");
        end = TXF(b, 6, 13, 1, K_INK, 0, 118);
    } else
        end = TXF(APP_NAME, 6, 13, 1, K_INK, 0, 110);
    room = 234 - end - 8 - (flat ? 7 : 0);
    maqam_name(b, 1);                    /* "BAYATI ON D" */
    TX(b, flat ? 227 : 234, 12, 0, K_INK, 2, room > 40 ? room : 40);
    if (flat)
        halfflat(231, 12, 9, K_INK);
}
static void glass(float cx, float y, float fill, float h)   /* a glass of red: its top y + 6, h tall */
{
    float top = y + 6.0f, bot = top + h, lv = bot - fm_maxf(0.04f, fill) * (h - 2.0f), wl = 11.0f - (lv - top) * 3.0f / h;
    a_quad(cx - 11.0f, top, cx + 11.0f, top, cx + 8.0f, bot, cx - 8.0f, bot, K_GLASS);
    a_quad(cx - wl, lv, cx + wl, lv, cx + 8.0f, bot, cx - 8.0f, bot, K_RED);
    box((int32_t)(cx - wl + 2.0f), (int32_t)lv, (int32_t)(2.0f * wl - 4.0f), 2, K_FOAM);
    a_seg(cx - 11.0f, top, cx + 11.0f, top, 1.0f, K_INK);
    a_seg(cx + 11.0f, top, cx + 8.0f, bot, 1.0f, K_INK);
    a_seg(cx + 8.0f, bot, cx - 8.0f, bot, 1.0f, K_INK);
    a_seg(cx - 8.0f, bot, cx - 11.0f, top, 1.0f, K_INK);
}
static int kv_locked;                    /* (the value knob_value just gave is a lock's) */
static int32_t knob_shown(int pid, int *locked);
static void knob_value(int id, char *b, const char **label);
static float knob_fill(int id)           /* how full a knob's glass is, 0..1: where it is between its ends (a choice: its
                                          * place among its choices; a switch: full when on) */
{
    int t = picked(), pid = strip_id(id) >= 0 ? strip_id(id) : id, lk;
    if (knob_na(id))
        return 0.0f;
    if (id >= K_CH && id < K_CH + NCH) {
        int c = id - K_CH, n = ch_count(c);
        if (c == C_MODEL && instr_other() >= 0)   /* (another family's sound: its place there) */
            return fam_size(set.tsnd[t][0]) > 1 ? (float)instr_other() / (float)(fam_size(set.tsnd[t][0]) - 1) : 0.0f;
        return n > 1 ? (float)(set.ch[c] % n) / (float)(n - 1) : 0.0f;
    }
    switch (id) {
    case K_TSPACE: return (float)space_of(t) * 0.01f;
    case K_TCHORUS: return (float)set.x.chor[t] * 0.01f;
    case K_TPAN:                             /* (0.27) MOVE: PAN from the left, SPEED among its six, DEPTH */
    case K_TCSPD:
    case K_TCDEP: {
        int w = id - K_TPAN, v = mv_bg() ? mv_bg_value(w) : mv_get(t, w);
        return w == MV_PAN ? (float)(v + 50) * 0.01f : w == MV_SPEED ? (float)v / (float)(DAB_CHOPS - 1) : (float)v * 0.01f;
    }
    case K_BDSEND:
    case K_BRSEND:
    case K_BSPACE: return (float)bg_send(id) * 0.01f;
    case K_BDRIVE:
    case K_BLOW:
    case K_BHIGH:
    case K_BMID: {
        const par_t *p = &PAR[bg_base(id)];
        return fm_clampf((float)(bg_send(id) - p->lo) / (float)(p->hi - p->lo), 0.0f, 1.0f);
    }
    case K_TFX: return trk_fx_set(t) && !(set.x.tfx >> t & 1u) ? 1.0f : 0.0f;
    case K_BFX: return set.x.bfx ? 0.0f : 1.0f;
    case K_TMUTE: return (float)(set.mute >> t & 1u);
    case K_BMUTE: return (float)set.x.bmute;
    case K_TSOLO: return (float)(ui.solo >> t & 1u);
    case K_BSOLO: return (float)(ui.solo >> 8 & 1u);
    case K_EQLOW:
    case K_EQMID:
    case K_EQHIGH: return (float)(set.x.eq[id - K_EQLOW] + 24) / 36.0f;
    case K_RTYPE:
    case K_RSIZE:
    case K_RDAMP:
    case K_RPRE: return (float)set.x.rv[id - K_RTYPE] / (float)RV_MAX[id - K_RTYPE];
    case K_TSOUND: {
        int f = set.tsnd[t][0], n = sel_total();
        return n > 1 ? (float)sel_pos(t, f, f == SF_LEAD ? lead_pos(t) : set.tsnd[t][1]) / (float)(n - 1) : 0.0f;
    }
    case K_DRUM: return (float)ui.drum / (float)(DAB_NDRUM - 1);
    case K_DLEVEL: return (float)set.dlv[ui.drum] * 0.01f;
    case K_DTUNE: return (float)(set.dtune[ui.drum] - 25) / 375.0f;
    case K_DLEN: return (float)(set.dlen[ui.drum] - 20) / 480.0f;
    case K_TLEN: return fm_minf(1.0f, (float)trk_nsteps(t) / (float)DAB_TSTEPS);
    case K_SECOND: return (float)(ui.r1 + 1) / (float)rhythm_total();
    case K_QDEPTH: return (float)(set.qdepth - 20) / 60.0f;
    case K_CENTS: return (float)(set.ntune[ui.cur % 12] + 100) / 200.0f;
    case K_NOTE: return (float)(ui.cur % 12) / 11.0f;
    case K_TRACK: return (float)t / (float)(DAB_NPART - 1);
    case K_TDRUM: {
        int nd = dabke_sound_drums(set.tsnd[t][0]);
        return trk_drum(t) && nd > 1 ? (float)(ui.tdrum[t] % nd) / (float)(nd - 1) : 0.0f;
    }
    case K_FADE: return (float)ui.master / 127.0f;
    case K_TOPCLR: return set.top_mask ? 1.0f : 0.0f;
    case K_MIXLVL: return (float)ui.mix_lvl * 0.01f;
    case K_ADECAY: return (float)set.x.rv[1] / (float)RV_MAX[1];   /* (0.28) ANSWER's: REVERB DECAY the reverb's SIZE */
    case K_AMAIN: pid = PART_PAR[t]; break;   /* (MAIN: the picked track's LEVEL, below) */
    case K_ANSWER: case K_ARATE: case K_ACHANCE: case K_AREV: case K_AAMT: case K_ACLOUD: case K_AV1: case K_AV2: case K_AV3:
    case K_ADLY: {
        int k = an_k(id), cnt, pos;
        if (k < A_V1 || k == A_DLY)
            return (float)an_get(k) / (float)A_TOP[k];
        pos = an_sound_pos(an_sound(k - A_V1), &cnt);   /* (a voice: its sound's place in the list) */
        return cnt > 1 ? (float)pos / (float)(cnt - 1) : 0.0f;
    }
    }
    if (id >= K_MUTE && id < K_MUTE + DAB_NPART)
        return set.mute >> (id - K_MUTE) & 1u ? 0.0f : 1.0f;
    if (IS_KNOB(pid)) {
        const par_t *p = &PAR[pid];
        return p->hi > p->lo ? fm_clampf((float)(knob_shown(pid, &lk) - p->lo) / (float)(p->hi - p->lo), 0.0f, 1.0f) : 0.0f;
    }
    return 0.0f;
}
static void plock(int32_t x, int32_t y, uint16_t c)   /* a lock's mark: a small padlock, 5 x 7 */
{
    box(x, y + 3, 5, 4, c);
    box(x + 1, y, 3, 1, c);
    box(x + 1, y + 1, 1, 2, c);
    box(x + 3, y + 1, 1, 2, c);
}
static const char *glass_label(int id, const char *label, int arp)   /* a knob's name under its glass (label: its
                                          * name as knob_value gives it) */
{
    if (arp && label[0] == 'A' && label[1] == 'R' && label[2] == 'P' && label[3] == ' ')
        label += 4;
    if (id == K_ARATE || id == K_AAMT || id == K_ADECAY || id == K_AREV)   /* (0.28: ANSWER's, shorter on a glass, as
                                          * RAGA MEOW's; 0.37 its ATTACK's, RAGA MEOW 0.44's: up to 0.36 "ANSWER ATT") */
        label = id == K_ARATE ? "ARP RATE" : id == K_AAMT ? "REV AMT" : id == K_AREV ? "ATTACK" : "DECAY";
    return label;
}
static void glasses(const uint16_t *ids, int arp)   /* the row's four, K1 to K4: a glass each, as full as its knob is
                                          * turned, its name and value under it ("--" and an empty glass: it does
                                          * nothing here now); a lock's value blue, a padlock by the glass where the
                                          * picked track has a lock of that knob. arp: the ARP panel's (no "ARP " in
                                          * front of the names) */
{
    int k;
    if (!in_strip(186, 240))
        return;
    for (k = 0; k < 4; k++) {
        int id = ids[k], pid, na;
        float cx = (float)(k * 60 + 30);
        char v[40];
        const char *label = "";
        if (id == K_NONE)
            continue;
        knob_value(id, v, &label);
        na = v[0] == '-' && v[1] == '-' && !v[2];
        label = glass_label(id, label, arp);
        glass(cx, 186.0f, na ? 0.0f : knob_fill(id), 24.0f);
        TXF(label, (int32_t)cx, 226, 0, K_FAINT, 1, 58);
        TXF(v, (int32_t)cx, 238, 1, na ? mixc(K_INK, K_PAPER, 0.55f) : kv_locked ? K_LK : K_INK, 1, 58);
        pid = strip_id(id) >= 0 ? strip_id(id) : id;
        if (set.track && lk_ok(pid) && lk_has(picked(), pid))
            plock((int32_t)cx + 13, 192, K_LK);
    }
}
static const char S41_SENS[] DAB41_RO = "SENS";
static DAB41_CODE void sens_glass41(int k)   /* (0.41) PRESSURE SENS's glass in place k, as glasses() draws a knob's (RAGA
                                          * MEOW's: "SENS" under it, its value under that); never "--", never a lock's */
{
    float cx = (float)(k * 60 + 30);
    char v[40];
    const char *label;
    int pid = strip_id(K_SENS) >= 0 ? strip_id(K_SENS) : K_SENS;
    if (!in_strip(186, 240))
        return;
    sens_value41(v, &label);
    glass(cx, 186.0f, (float)(sens_get() + 5) / 10.0f, 24.0f);
    TXF(S41_SENS, (int32_t)cx, 226, 0, K_FAINT, 1, 58);
    TXF(v, (int32_t)cx, 238, 1, kv_locked ? K_LK : K_INK, 1, 58);
    if (set.track && lk_ok(pid) && lk_has(picked(), pid))
        plock((int32_t)cx + 13, 192, K_LK);
}
static DAB41_CODE void glasses41(const uint16_t *ids, int arp)   /* (0.41) page_frame's: glasses(), and PRESSURE SENS's
                                          * glass in its place (glasses() leaves it empty; the four never overlap) */
{
    uint16_t o[4];
    int k, sens = -1;
    for (k = 0; k < 4; k++) {
        o[k] = ids[k];
        if (ids[k] == K_SENS) {
            o[k] = K_NONE;
            sens = k;
        }
    }
    glasses(o, arp);
    if (sens >= 0)
        sens_glass41(sens);
}
static const char S42_SPEED[] DAB42_RO = "SPEED";
static DAB42_CODE void speed_glass42(int k)   /* (0.42) LOOP SPEED's glass in place k, as glasses() draws a knob's: glass()'s
                                         * shapes, "SPEED" under it, its value under that ("--" and an empty glass: no
                                         * loop), never a lock's. Its red K_RED as page_frame draws it (strip's inks(0):
                                         * RGB(210, 58, 42)), and drawn in every strip (no in_strip), each strip clipped to
                                         * its own rows (gfx.c): the ink table and the strip's rows are statics 0.42's
                                         * code here cannot reach (app/layout042.py: x42.c reaches 0.41's statics only
                                         * through its list) */
{
    float cx = (float)(k * 60 + 30), top = 192.0f, bot = 216.0f, lv, wl;
    char v[40];
    const char *label;
    int o;
    if (k < 0)                           /* (not on the row) */
        return;
    o = speed_at42();
    speed_value42(v, &label);
    lv = bot - fm_maxf(0.04f, o < 0 ? 0.0f : (float)o * 0.5f) * 22.0f;   /* (glass(cx, 186, fill, 24)) */
    wl = 11.0f - (lv - top) * 3.0f / 24.0f;
    a_quad(cx - 11.0f, top, cx + 11.0f, top, cx + 8.0f, bot, cx - 8.0f, bot, K_GLASS);
    a_quad(cx - wl, lv, cx + wl, lv, cx + 8.0f, bot, cx - 8.0f, bot, RGB(210, 58, 42));
    box((int32_t)(cx - wl + 2.0f), (int32_t)lv, (int32_t)(2.0f * wl - 4.0f), 2, K_FOAM);
    a_seg(cx - 11.0f, top, cx + 11.0f, top, 1.0f, K_INK);
    a_seg(cx + 11.0f, top, cx + 8.0f, bot, 1.0f, K_INK);
    a_seg(cx + 8.0f, bot, cx - 8.0f, bot, 1.0f, K_INK);
    a_seg(cx - 8.0f, bot, cx - 11.0f, top, 1.0f, K_INK);
    TXF(S42_SPEED, (int32_t)cx, 226, 0, K_FAINT, 1, 58);
    TXF(v, (int32_t)cx, 238, 1, o < 0 ? mixc(K_INK, K_PAPER, 0.55f) : K_INK, 1, 58);
}
static DAB42_CODE void glasses42(const uint16_t *ids)   /* (0.42) page_frame's: glasses41's (a page's glasses, arp 0,
                                         * as 0.41's page_frame called it: app/layout042.py writes the 0 into glasses41 on
                                         * the FM-1, fm1.toml layout_arg), and LOOP SPEED's glass in its place, which
                                         * glasses41 leaves empty (it knows no LOOP SPEED) */
{
    uint16_t o[4];
    int k, sp = -1;
    for (k = 0; k < 4; k++) {
        o[k] = ids[k];
        if (ids[k] == K_LSPD) {
            o[k] = K_NONE;
            sp = k;
        }
    }
    glasses41(o, 0);
    speed_glass42(sp);
}

/* ---- him, small and in ink, where RAGA MEOW draws its cat: his keffiyeh (its red lattice, its red hem), its black
 * agal, his dark glasses and moustache, his mouth open as he sings ---- */
static float fig_fade;                   /* (his colours faded toward the paper: an echo of him) */
static uint16_t fgc(uint16_t c) { return fig_fade > 0.0f ? mixc(c, K_PAPER, fig_fade) : c; }
static void fig(float x, float y, float s, float open)   /* (x, y) the middle of his face, s his size (1: the face 18 high) */
{
    static const int8_t DOT[9][2] = {{-6, -12}, {0, -14}, {6, -12}, {-10, -7}, {10, -7}, {-11, 2}, {11, 2}, {-12, 9}, {12, 9}};
    uint16_t cr = fgc(K_CREAM), rd = fgc(K_RED), ik = fgc(K_INK);
    int k;
    a_quad(x - 12.0f * s, y - 6.0f * s, x - 7.0f * s, y - 6.0f * s, x - 8.0f * s, y + 14.0f * s, x - 15.0f * s, y + 14.0f * s, cr);
    a_quad(x + 7.0f * s, y - 6.0f * s, x + 12.0f * s, y - 6.0f * s, x + 15.0f * s, y + 14.0f * s, x + 8.0f * s, y + 14.0f * s, cr);
    a_ell(x, y - 6.0f * s, 12.5f * s, 10.5f * s, cr);
    for (k = 0; k < 9; k++)              /* its red lattice */
        a_ell(x + (float)DOT[k][0] * s, y + (float)DOT[k][1] * s, 1.0f * s, 1.0f * s, rd);
    a_seg(x - 15.0f * s, y + 13.0f * s, x - 8.0f * s, y + 13.0f * s, 1.3f * s, rd);   /* its hem */
    a_seg(x + 8.0f * s, y + 13.0f * s, x + 15.0f * s, y + 13.0f * s, 1.3f * s, rd);
    a_ell(x, y + 1.5f * s, 7.5f * s, 9.0f * s, fgc(K_SKIN));
    a_seg(x - 12.0f * s, y - 8.0f * s, x + 12.0f * s, y - 8.0f * s, 2.2f * s, ik);   /* the agal */
    a_seg(x - 11.0f * s, y - 5.4f * s, x + 11.0f * s, y - 5.4f * s, 1.6f * s, ik);
    a_ell(x - 3.6f * s, y, 3.1f * s, 2.3f * s, ik);   /* the dark glasses */
    a_ell(x + 3.6f * s, y, 3.1f * s, 2.3f * s, ik);
    a_seg(x - 1.0f * s, y - 0.6f * s, x + 1.0f * s, y - 0.6f * s, 1.0f * s, ik);
    a_ell(x - 2.4f * s, y + 4.6f * s, 2.8f * s, 1.25f * s, ik);   /* the moustache */
    a_ell(x + 2.4f * s, y + 4.6f * s, 2.8f * s, 1.25f * s, ik);
    if (open > 0.05f)
        a_ell(x, y + 7.4f * s, 1.5f * s, (0.4f + open * 1.3f) * s, fgc(K_MOUTH));
    else
        a_seg(x - 1.5f * s, y + 7.2f * s, x + 1.5f * s, y + 7.2f * s, 0.9f * s, fgc(mixc(K_SKIN, K_INK, 0.5f)));
}
static void small_fig(float x, float y, float s, float open)   /* in his teal disc (the cat's) */
{
    a_ell(x, y - 2.0f * s, 22.0f * s, 22.0f * s, K_TEAL);
    fig(x, y, s, open);
}

/* ---- KEEP THE JAM and START FRESH ---- */
#define KEEP_DX 34.0f                    /* (the shelf's cassettes: one every 34 px, 26 wide, centred: 0.26's six) */
#define KEEP_W 26.0f
#define KEEP_X0 (120.0f - ((float)(KEEP_N - 1) * KEEP_DX + KEEP_W) * 0.5f)
static void keep_page(void)              /* SAVE: KEEP THE JAM (0.25), RAGA MEOW's shelf: the places, L and NEW, the one
                                          * SELECT points at slid out (red: a jam kept there); under the label what is there
                                          * now (up to 0.24 eight MY SOUND places) */
{
    static const char *const NM[2] = {"L", "NEW"};
    char b[48];
    int i;
    label_frame(18.0f, 164.0f);
    top_line(0);
    banner("KEEP THE JAM", 120.0f, 26.0f, 150.0f, 2);
    box(14, 150, 212, 5, K_WOOD);
    for (i = 0; i < KEEP_N; i++) {       /* (0.26: six, narrower, as RAGA MEOW's nine on its shelf) */
        float x = KEEP_X0 + (float)i * KEEP_DX, out = i == ui.slot ? -14.0f : 0.0f;
        int used = i < KEEP_NEW && jam_used[i];
        char d[4] = {(char)('1' + i), 0, 0, 0};
        box((int32_t)x, (int32_t)(96.0f + out), (int32_t)KEEP_W, 54, used ? K_RED : K_CREAM2);
        a_rim(x, 96.0f + out, KEEP_W, 54.0f, 1.0f, K_INK);
        if (used) {                      /* (a jam there: its label, a dot on it) */
            box((int32_t)x + 4, (int32_t)(106.0f + out), (int32_t)KEEP_W - 8, 10, K_CREAM2);
            a_ell(x + KEEP_W * 0.5f, 111.0f + out, 3.0f, 3.0f, K_INK);
        }
        TX(i < DAB_NJAM ? d : NM[i - DAB_NJAM], (int32_t)(x + KEEP_W * 0.5f), (int32_t)(142.0f + out), i == KEEP_NEW ? 0 : 1,
           used ? K_CREAM : K_INK, 1, 0);
    }
    a_rim(KEEP_X0 + (float)ui.slot * KEEP_DX - 3.0f, 79.0f, KEEP_W + 6.0f, 60.0f, 2.0f, K_RED);
    if (in_strip(164, 240)) {
        jam_label(ui.slot, b);
        TXF(b, 120, 178, 1, K_RED, 1, 210);
        TX(ui.slot == KEEP_NEW ? "PLAY STARTS IT  HOME LEAVES" : ui.slot == KEEP_L ? "PLAY LOADS IT  HOME LEAVES"
                                                                              : "SAVE KEEPS  PLAY LOADS",
           120, 202, 0, K_INK, 1, 0);
        TX("THE ONE YOU LEAVE GOES IN L", 120, 222, 0, mixc(K_INK, K_PAPER, 0.35f), 1, 0);
    }
    small_fig(206.0f, 214.0f, 0.75f, 0.2f);
}
static void fresh_page(void)             /* START FRESH (SAVE held at the start): a new cassette, its label empty; what goes
                                          * back to how it was; SAVE starts fresh, HOME keeps everything */
{
    static const char *const L[4] = {"EVERY SETTING, EVERY TRACK'S SOUND,", "THE LOOPS, THE STEPS, THE LOCKS",
                                     "AND THE MY SOUNDS GO BACK TO HOW", APP_NAME " WAS ON ITS FIRST START."};
    int i;
    label_frame(18.0f, 164.0f);
    banner("START FRESH", 120.0f, 26.0f, 130.0f, 2);
    if (in_strip(0, 17))
        TXF(ms_now < ui.msg_until ? ui.msg : APP_NAME, 6, 13, 1, ms_now < ui.msg_until ? K_RED : K_INK, 0, 228);
    if (in_strip(54, 118)) {             /* the cassette: its shell, its empty label, its window and two reels, no tape */
        box(70, 56, 100, 58, K_RED);
        a_rim(70.0f, 56.0f, 100.0f, 58.0f, 1.5f, K_INK);
        box(78, 62, 84, 38, K_CREAM2);
        a_rim(78.0f, 62.0f, 84.0f, 38.0f, 1.0f, K_INK);
        a_seg(84.0f, 69.0f, 156.0f, 69.0f, 1.0f, mixc(K_INK, K_CREAM2, 0.55f));
        box(92, 76, 56, 18, K_INK);
        for (i = 0; i < 2; i++) {
            a_ell(i ? 134.0f : 106.0f, 85.0f, 6.0f, 6.0f, K_CREAM);
            a_ell(i ? 134.0f : 106.0f, 85.0f, 2.0f, 2.0f, K_INK);
        }
        a_quad(88.0f, 114.0f, 152.0f, 114.0f, 146.0f, 104.0f, 94.0f, 104.0f, K_CREAM2);
        a_ell(104.0f, 109.0f, 2.0f, 2.0f, K_INK);
        a_ell(136.0f, 109.0f, 2.0f, 2.0f, K_INK);
    }
    for (i = 0; i < 4; i++)
        TX(L[i], 120, 130 + i * 12, 0, K_INK, 1, 210);
    box(22, 186, 94, 20, K_RED);
    TX("SAVE: START FRESH", 69, 200, 0, K_CREAM, 1, 0);
    a_rim(124.0f, 186.0f, 94.0f, 20.0f, 1.0f, K_INK);
    TX("HOME: KEEP ALL", 171, 200, 0, K_INK, 1, 0);
    small_fig(120.0f, 224.0f, 0.75f, 0.6f);
}

#include "panel.c"
DAB46_CODE void glasses46(const uint16_t *ids, int arp);   /* (0.46: batt46.h, the file's end) */

static void home_page(void)              /* RAGA MEOW's top line; DABKE's singer (scene.c, its own colours and pixels), the
                                          * eight tracks' list under him (0.37; up to 0.36 their lanes), the rhythm, the
                                          * dots and the tempo; the home page's row on the four glasses. In step mode: the
                                          * step view, a label of its own */
{
    top_line(1);
    if (ui.seq) {
        label_frame(18.0f, 164.0f);
        banner("STEPS", 120.0f, 26.0f, 120.0f, 2);
        if (in_strip(30, 42))
            row_dots(3, ui.row[PG_HOME] % 3, dots_x(3), 36.0f);
        seq_view();
        ((void)glasses, glasses46)(STRIP_ROW, 0);   /* (0.46: with the battery's number, not in step mode) */
        return;
    }
    if (in_strip(HM_SCENE_Y, HM_SCENE_Y + 112)) {
        paper_on = 0;
        scene(0, HM_SCENE_Y, 240, 112);
        paper_on = 1;
        if (ui.mix_lvl < 100 && in_strip(HM_SCENE_Y + 98, HM_SCENE_Y + 112)) {   /* the MIDImix's master fader down: said
                                          * on a corner of the picture, so a quiet FM-1 is never a mystery */
            char b[32] = "MIDIMIX MASTER ", n[8];
            int_text(ui.mix_lvl, n);
            text_cat(b, n);
            box(0, HM_SCENE_Y + 99, text_wf(b, 0) + 9, 13, K_PAPER);
            TX(b, 4, HM_SCENE_Y + 109, 0, K_RED, 0, 0);
        }
    }
    home_panel();
    ((void)glasses, glasses46)(STRIP_ROW, 0);   /* (0.46: the battery's number, then the glasses) */
}

/* the maqam page: the maqam on its root, as the maqam has it or changed by hand; the twelve keys (red: in the maqam;
 * amber: retuned, its cents on it), the note TUNING points at framed on that row; the scale written out from its root,
 * a quarter flat with its sign. RAGA MEOW's raag page's keys */
static uint16_t key_colour(int pc, uint32_t sc)   /* key pc's state there, in DABKE's own inks' names (the simulator's
                                                   * check mq_col reads it): K_AMB retuned, K_WH in the maqam, K_GR not */
{
    return set.ntune[pc] ? K_AMB : (sc >> pc & 1u) ? K_WH : K_GR;
}
#define K_EYE RGB(232, 195, 58)          /* (RAGA MEOW's yellow: a retuned key) */
static void pic_maqam(void)
{
    static const uint8_t WK[7] = {0, 2, 4, 5, 7, 9, 11}, BK[5] = {1, 3, 6, 8, 10}, BX[5] = {1, 2, 4, 5, 6};
    uint32_t sc = dabke_maqam_scale(set.ch[C_MAQAM], set.ch[C_ROOT]);
    int i, tun = ui.row[PG_SEL] == 1, as = maqam_as_set(), flat = set.ntune[set.ch[C_ROOT] % 12] < 0;
    const float x0 = 22.0f, y0 = 90.0f;
    char b[40], t[12];
    if (in_strip(50, 88)) {
        TX(as ? "AS THE MAQAM HAS IT" : "CHANGED BY HAND", 120, 62, 0, as ? K_FAINT : K_RED, 1, 0);
        maqam_name(b, 1);                /* "BAYATI ON D" */
        TX(b, flat ? 116 : 120, 82, 2, K_INK, 1, 200);
        if (flat)
            halfflat(120 + text_wf(b, 2) / 2 + 2, 82, 12, K_INK);
    }
    if (in_strip(y0 - 2, y0 + 54)) {     /* one octave, C to B */
        for (i = 0; i < 7; i++) {
            int pc = WK[i], sel = tun && pc == ui.cur % 12;
            uint16_t kc = key_colour(pc, sc), fill = kc == K_AMB ? K_EYE : kc == K_WH ? K_RED : K_CREAM2;
            float x = x0 + (float)i * 28.0f;
            box((int32_t)x, (int32_t)y0, 26, 50, fill);
            a_rim(x, y0, 26.0f, 50.0f, sel ? 2.0f : 1.0f, K_INK);
            TX(NOTE_NAME[pc], (int32_t)x + 13, (int32_t)y0 + 47, 1, fill == K_RED ? K_CREAM : K_INK, 1, 0);
            if (set.ntune[pc]) {         /* (retuned: its cents, under the black keys) */
                int_text(set.ntune[pc], t);
                TX(t, (int32_t)x + 13, (int32_t)y0 + 36, 0, K_INK, 1, 26);
            }
        }
        for (i = 0; i < 5; i++) {
            int pc = BK[i], sel = tun && pc == ui.cur % 12;
            uint16_t kc = key_colour(pc, sc), fill = kc == K_AMB ? K_EYE : kc == K_WH ? K_RED : K_INK;
            float x = x0 + (float)BX[i] * 28.0f - 10.0f;
            box((int32_t)x - 1, (int32_t)y0, 20, 29, K_PAPER);   /* (a gap round it, as a black key's) */
            box((int32_t)x, (int32_t)y0, 18, 28, fill);
            a_rim(x, y0, 18.0f, 28.0f, sel ? 2.0f : 1.0f, sel ? K_RED : K_INK);
            TX(NOTE_NAME[pc], (int32_t)x + 9, (int32_t)y0 + 13, 1, fill == K_EYE ? K_INK : K_CREAM, 1, 18);
            if (set.ntune[pc]) {
                int_text(set.ntune[pc], t);
                TX(t, (int32_t)x + 9, (int32_t)y0 + 24, 0, fill == K_EYE ? K_INK : K_CREAM, 1, 18);
            }
        }
    }
    if (in_strip(142, 178)) {            /* the scale written out from its root; how a key is retuned */
        int32_t x = 0, w = 0;
        int k, r = set.ch[C_ROOT] % 12;
        for (k = 0; k < 12; k++) {       /* (its width first, to sit in the middle) */
            int pc = (r + k) % 12;
            if (sc >> pc & 1u)
                w += text_wf(NOTE_NAME[pc], 2) + (set.ntune[pc] < 0 && set.ntune[pc] > -100 ? 18 : 9);
        }
        x = 120 - (w - 9) / 2;
        for (k = 0; k < 12; k++) {
            int pc = (r + k) % 12;
            if (!(sc >> pc & 1u))
                continue;
            if (set.ntune[pc] < 0 && set.ntune[pc] > -100) {   /* a quarter flat: its letter and the half-flat sign */
                x = TX(NOTE_NAME[pc], x, 162, 2, K_RED, 0, 0);
                halfflat(x + 4, 162, 12, K_RED);
                x += 18;
            } else
                x = TX(NOTE_NAME[pc], x, 162, 2, K_INK, 0, 0) + 9;
        }
        TX(ui.edit_held ? "KEYS: A QUARTER FLAT OR BACK" : "EDIT + KEY: A QUARTER FLAT", 120, 175, 0,
           ui.edit_held ? K_RED : K_FAINT, 1, 0);   /* (how a key is made a quarter flat) */
    }
}

/* ---- the knobs' little drawings, in the box's own coordinates ---- */
static float IX, IY, IW, IH;
#define I_MID (IH * 0.5f)
#define I_BASE (IH - 3.0f)
static void iline(float x0, float y0, float x1, float y1, uint16_t c, int lw) { seg(IX + x0, IY + y0, IX + x1, IY + y1, c, lw); }
static void ito(float x, float y) { pl_to(IX + x, IY + y); }
static void idot(float x, float y, float r, uint16_t c) { disc(IX + x, IY + y, r, c); }
static void iring(float x, float y, float r, uint16_t c, int lw) { circ(IX + x, IY + y, r, c, lw); }
static void ibar(float bx, float bh, uint16_t c, float bw)
{
    if (bh > 0.3f)
        boxf(IX + bx, IY + IH - 2.0f - bh, bw, bh < 1.0f ? 1.0f : bh, c);
}
static void irect(float x, float y, float w, float h, uint16_t c) { boxf(IX + x, IY + y, w, h, c); }
static void iwave(float amp, float cyc, float ph, uint16_t c, float clip)
{
    float i, th = clip > 0.05f ? fm_tanhf(clip) : 1.0f;
    pl_start(c, 1);
    for (i = 0.0f; i <= IW; i += 2.0f) {
        float q = fm_sinf(i / IW * cyc * FM_TWO_PI + ph);
        if (clip > 0.05f)
            q = fm_tanhf(q * clip) / th;
        ito(i, IH * 0.5f - q * amp);
    }
}
static void ilowpass(float cut, float res)
{
    float i, cx = 5.0f + cut * (IW - 16.0f);
    pl_start(K_WH, 1);
    for (i = 0.0f; i <= IW; i += 2.0f) {
        float d = (i - cx) / 6.0f, f = d < 0.0f ? 0.0f : fm_minf(1.0f, d * d * 0.2f + d * 0.2f);
        ito(i, 16.0f + f * (IH - 22.0f) - res * 13.0f * fm_expf(-d * d * 0.5f));
    }
    idot(cx, 16.0f - res * 13.0f, 2.5f, K_AMB);
}
static void idecay(float len, uint16_t c)
{
    float i;
    pl_start(c, 1);
    for (i = 0.0f; i <= IW; i += 2.0f)
        ito(i, 6.0f + (IH - 10.0f) * (1.0f - fm_expf(-i / (3.0f + len * 30.0f))));
}
static void ilevel(float v, uint16_t c)      /* a fader: the value as a bar and a knob on it */
{
    irect(IW * 0.5f - 2.0f, 6.0f, 4.0f, IH - 12.0f, K_DIM);
    irect(IW * 0.5f - 2.0f, 6.0f + (IH - 12.0f) * (1.0f - v), 4.0f, (IH - 12.0f) * v, c);
    irect(IW * 0.5f - 10.0f, 3.0f + (IH - 12.0f) * (1.0f - v), 20.0f, 6.0f, K_WH);
}
static void iorn(int o, float t, uint16_t c)  /* an ornament's line: the pitch over a note's start */
{
    static const int8_t SH[ORN_COUNT][8] = {{0, 0, 0, 0, 0, 0, 0, 0}, {0, 1, 0, 0, 0, 0, 0, 0}, {1, 0, -1, 0, 0, 0, 0, 0},
                                            {-1, -1, 0, 0, 0, 0, 0, 0}, {0, 1, 0, 1, 0, 1, 0, 1}, {0, 1, 0, 1, 0, 1, 0, 1},
                                            {0, 1, 0, -1, 0, 0, 1, 0}};
    int k;
    pl_start(c, 2);
    for (k = 0; k < 8; k++) {
        float x0 = 3.0f + (float)k * (IW - 6.0f) / 8.0f, x1 = x0 + (IW - 6.0f) / 8.0f, y = I_MID - (float)SH[o][k] * 12.0f;
        if (o == ORN_SCOOP && k < 2)
            y = I_MID + 12.0f - (float)k * 6.0f;
        if (o == ORN_SHAKE)
            y = I_MID - 6.0f - 6.0f * fm_sinf((float)k * 1.6f + t * 6.0f);
        ito(x0, y);
        ito(x1, y);
    }
}

static void icon(int id, float x, float y, float w, float h, float t)
{
    float v, mid, base;
    uint16_t hot;
    int k, c = id >= K_CH && id < K_CH + NCH ? id - K_CH : -1;
    if (id == K_TFILT || id == K_TVOL || id == K_TBASS || id == K_THIGH || id == K_TDRIVE || id == K_TMID)   /* (the picked track's
                                              * CUTOFF, LEVEL, LOW, HIGH, DRIVE: as the mixer's rows draw them) */
        id = strip_id(id);
    v = IS_KNOB(id) ? par_norm(id) : 0.0f;
    hot = v > 0.01f ? K_AMB : K_WH;
    IX = x;
    IY = y;
    IW = w;
    IH = h;
    mid = I_MID;
    base = I_BASE;
    switch (id) {
    case P_ECHO: {
        float fbk = (float)set.par[P_ECHOFB] / 100.0f, dt = fm_maxf(0.06f, par_value(P_ECHOTIME) * 0.001f);
        int hop = (int)fmodp(t / dt, 6.0f);
        for (k = 0; k < 6; k++)
            ibar(2.0f + (float)k * 9.0f, (h - 8.0f) * (k ? v * fm_powf(fm_maxf(fbk, 0.05f), (float)(k - 1)) * 0.85f : 1.0f),
                 k && k == hop ? K_AMB : k ? K_GR : K_WH, 5.0f);
        return;
    }
    case P_ECHOTIME: {
        float gap = 8.0f + v * (w - 20.0f), ph = fmodp(t / fm_maxf(0.06f, par_value(P_ECHOTIME) * 0.001f), 2.0f);
        float pos = ph < 1.0f ? ph : 2.0f - ph;
        ibar(4.0f, h - 10.0f, K_WH, 3.0f);
        ibar(4.0f + gap, h - 10.0f, K_WH, 3.0f);
        idot(5.5f + pos * gap, mid, 3.0f, K_AMB);
        return;
    }
    case P_ECHOFB:
        for (k = 0; k < 7; k++)
            ibar(2.0f + (float)k * 7.5f, (h - 8.0f) * fm_powf(0.12f + v * 0.8f, (float)k), k ? K_AMB : K_WH, 4.0f);
        return;
    case P_REVERB:
        idot(4.0f, base - 2.0f, 2.5f, K_WH);
        for (k = 0; k < 4; k++) {
            float f = fmodp(t * 0.35f + (float)k / 4.0f, 1.0f);
            arc(x + 4.0f, y + base - 2.0f, 4.0f + f * (w - 6.0f), -1.5708f, 0.0f,
                mixc(K_KBG, K_AMB, (1.0f - f) * (0.12f + 0.88f * v)), 1);
        }
        return;
    case P_TONE:
    case P_BRIGHT:
    case P_KITTONE:
        ilowpass(v, id == P_TONE ? par_norm(P_BODY) * 0.4f : 0.0f);
        return;
    case P_BASSTONE:
        ilowpass(v, 0.3f);
        return;
    case P_BODY: {                           /* a formant: the body's hump */
        float cx = 8.0f + v * (w - 16.0f), i;
        pl_start(K_AMB, 1);
        for (i = 0.0f; i <= w; i += 2.0f)
            ito(i, base - 4.0f - (h - 18.0f) * fm_expf(-(i - cx) * (i - cx) / 60.0f));
        return;
    }
    case P_DRIVE:
    case P_BUZZ:
        iwave(h * 0.3f, 1.5f, t * 2.5f, hot, v * 7.0f);
        return;
    case P_DETUNE:                           /* two pipes: two waves drifting apart */
        iwave(h * 0.22f, 1.5f, t * 1.6f, K_WH, 0.0f);
        iwave(h * 0.22f, 1.5f + v * 0.6f, t * 1.6f + v * 1.4f * fm_sinf(t * (0.5f + v * 4.0f)), K_AMB, 0.0f);
        return;
    case P_BREATH:
    case P_HISS: {
        int n = 3 + ri(v * 70.0f);
        for (k = 0; k < n; k++)
            irect(rndf() * w, 4.0f + rndf() * (h - 8.0f), 1.5f, 1.5f, v > 0.01f ? K_AMB : K_GR);
        return;
    }
    case P_CHORUS:
        iwave(h * 0.22f, 1.5f, t * 1.6f, K_WH, 0.0f);
        if (v > 0.01f) {
            float o2 = v * 1.1f * (0.6f + 0.4f * fm_sinf(t * 0.9f));
            iwave(h * 0.22f, 1.5f, t * 1.6f + o2, K_AMB, 0.0f);
            iwave(h * 0.22f, 1.5f, t * 1.6f - o2, K_AMB, 0.0f);
        }
        return;
    case P_PA: {                             /* a horn speaker on a pole, its sound going out */
        iline(10.0f, base, 10.0f, mid, K_GR, 2);
        irect(4.0f, mid - 6.0f, 12.0f, 12.0f, K_WH);
        for (k = 0; k < 3; k++) {
            float f = fmodp(t * 1.2f + (float)k / 3.0f, 1.0f);
            arc(x + 16.0f, y + mid, 4.0f + f * (w - 20.0f), -0.7f, 0.7f, mixc(K_KBG, K_AMB, (1.0f - f) * (0.15f + 0.85f * v)), 2);
        }
        return;
    }
    case P_WOW: {
        float a = t * 2.2f + v * 1.2f * fm_sinf(t * 3.4f), i;
        int s;
        for (s = 0; s < 2; s++) {
            float cx = s ? w - 14.0f : 14.0f;
            iring(cx, mid + 6.0f, 11.0f, K_WH, 1);
            for (k = 0; k < 3; k++) {
                float b = a + (float)k * 2.0944f;
                iline(cx, mid + 6.0f, cx + fm_cosf(b) * 9.0f, mid + 6.0f + fm_sinf(b) * 9.0f, K_GR, 1);
            }
        }
        pl_start(hot, 1);
        for (i = 14.0f; i <= w - 14.0f; i += 2.0f)
            ito(i, mid - 7.0f + fm_sinf(i * 0.5f + t * 6.0f) * v * 5.0f);
        return;
    }
    case P_AGE: {
        int n = ri(v * 14.0f), tk = (int)fm_floorf(t * 7.0f);
        ilowpass(1.0f - v * 0.7f, 0.0f);
        for (k = 0; k < n; k++)
            irect((float)((k * 37 + tk * 13) % (int)w), 6.0f + (float)((k * 53) % (int)(h - 12.0f)), 1.5f, 1.5f, K_GR);
        return;
    }
    case P_ATTACK:
        pl_start(hot, 1);
        ito(0.0f, base);
        ito((0.03f + v * 0.62f) * w, 8.0f);
        ito(w - 12.0f, 8.0f);
        ito(w, base);
        return;
    case P_RELEASE:
        pl_start(K_AMB, 1);
        ito(0.0f, base);
        ito(3.0f, 8.0f);
        ito(12.0f, 8.0f);
        ito(12.0f + (0.08f + v * 0.92f) * (w - 13.0f), base);
        return;
    case P_GLIDE:                            /* two notes and the slide between them */
        iline(2.0f, base - 6.0f, 14.0f, base - 6.0f, K_WH, 2);
        iline(14.0f, base - 6.0f, 14.0f + 2.0f + v * (w - 32.0f), 10.0f, K_AMB, 2);
        iline(14.0f + 2.0f + v * (w - 32.0f), 10.0f, w - 2.0f, 10.0f, K_WH, 2);
        return;
    case P_KITDECAY:
    case P_BASSDECAY:
        idecay(v, K_AMB);
        return;
    case P_TRANSPOSE:
    case P_TUNE: {
        float a = (v - 0.5f) * 1.7f;
        for (k = -2; k <= 2; k++)
            idot(w / 2.0f + fm_sinf((float)k * 0.42f) * (h - 6.0f), base - fm_cosf((float)k * 0.42f) * (h - 6.0f), 1.2f, K_GR);
        iline(w / 2.0f, base, w / 2.0f + fm_sinf(a) * (h - 12.0f), base - fm_cosf(a) * (h - 12.0f),
              fm_fabsf(v - 0.5f) > 0.01f ? K_AMB : K_WH, 2);
        idot(w / 2.0f, base, 3.0f, K_WH);
        return;
    }
    case P_VIBRATE:
        iwave(h * 0.24f, 1.0f + v * 3.0f, t * par_value(P_VIBRATE) * 1.2f, K_AMB, 0.0f);
        return;
    case P_VIBDEPTH:
        iwave(2.0f + v * h * 0.38f, 2.0f, t * par_value(P_VIBRATE) * 1.2f, hot, 0.0f);
        return;
    case P_VIBDELAY: {
        float i, d = 4.0f + v * (w - 16.0f);
        pl_start(K_AMB, 1);
        for (i = 0.0f; i <= w; i += 2.0f)
            ito(i, mid - (i > d ? fm_minf(1.0f, (i - d) / 10.0f) * 9.0f * fm_sinf(i * 0.6f - t * 6.0f) : 0.0f));
        iline(d, 6.0f, d, h - 6.0f, K_DIM, 1);
        return;
    }
    case P_ORNSPEED:
        iorn(ORN_TRILL, t, K_AMB);
        return;
    case P_ORNAMOUNT:
        for (k = 0; k < 10; k++)
            idot(5.0f + (float)(k % 5) * 11.0f, mid - 8.0f + (float)(k / 5) * 16.0f, 3.0f,
                 (float)k < v * 10.0f ? K_AMB : K_DIM);
        return;
    case P_DRONE:
    case P_LEAD:
    case P_LEFT:
    case P_BASS:
    case P_DRUMS:
    case P_GDRUM:
    case P_GKICK:
    case P_GCLAP:
    case P_GMETAL:
    case P_VELAMT:
        ilevel(v, K_AMB);
        return;
    case P_SWING:
        for (k = 0; k < 4; k++) {
            idot(5.0f + (float)k * 13.0f, mid, 2.5f, K_WH);
            idot(5.0f + (float)k * 13.0f + 5.0f + v * 5.0f, mid, 2.0f, v > 0.01f ? K_AMB : K_GR);
        }
        return;
    case P_ACCENT:
        for (k = 0; k < 8; k++)
            ibar(3.0f + (float)k * 6.3f, k % 4 == 0 ? 14.0f + v * (h - 22.0f) : 14.0f, k % 4 == 0 ? K_AMB : K_WH, 4.0f);
        return;
    case P_LOOSE:
        for (k = 0; k < 8; k++)
            ibar(3.0f + (float)k * 6.3f + v * 2.0f * fm_sinf((float)k * 3.1f), 14.0f + v * 12.0f * fm_sinf((float)k * 1.7f + 1.0f),
                 K_AMB, 4.0f);
        return;
    case P_BALANCE: {
        float a = (v - 0.5f) * 0.9f, dx = fm_cosf(a) * 22.0f, dy = fm_sinf(a) * 22.0f;
        pl_start(K_GR, 1);
        ito(w / 2.0f - 6.0f, base);
        ito(w / 2.0f, mid);
        ito(w / 2.0f + 6.0f, base);
        iline(w / 2.0f - dx, mid - dy, w / 2.0f + dx, mid + dy, K_WH, 2);
        idot(w / 2.0f - dx, mid - dy - 6.0f, 5.0f, fm_fabsf(v - 0.5f) > 0.01f ? K_AMB : K_WH);
        idot(w / 2.0f + dx, mid + dy - 4.0f, 3.0f, K_WH);
        return;
    }
    case P_KITTUNE: {
        float f = 0.25f + v * 0.9f, i;
        pl_start(K_AMB, 1);
        for (i = 0.0f; i <= w; i += 1.5f)
            ito(i, mid - fm_sinf(i * f) * fm_expf(-i / 20.0f) * (h * 0.4f));
        return;
    }
    case P_ARPGATE: {                        /* four notes, each as long as it is set; at the top they join */
        int tied = set.par[id] >= PAR[id].hi;
        for (k = 0; k < 4; k++)
            irect(2.0f + (float)k * 13.0f, mid - 2.0f - (float)(k % 2) * 8.0f, tied ? 15.0f : 2.0f + v * 11.0f, 5.0f, K_AMB);
        return;
    }
    case K_DLEVEL:
        ilevel((float)set.dlv[ui.drum] / 100.0f, K_AMB);
        return;
    case K_DTUNE: {
        float f = 0.15f + (float)set.dtune[ui.drum] / 400.0f, i;
        pl_start(K_AMB, 1);
        for (i = 0.0f; i <= w; i += 1.5f)
            ito(i, mid - fm_sinf(i * f) * fm_expf(-i / 20.0f) * (h * 0.4f));
        return;
    }
    case K_DLEN:
        idecay((float)set.dlen[ui.drum] / 500.0f, K_AMB);
        return;
    case K_DRUM: {                           /* a darbuka, lit when its drum plays */
        int lit = ms_now - ui.hit_at[ui.drum] < 120u;
        ellipse(x + w / 2.0f, y + 14.0f, 17.0f, 5.0f, lit ? K_AMB : K_WH);
        boxf(x + w / 2.0f - 15.0f, y + 15.0f, 30.0f, 8.0f, K_GR);
        boxf(x + w / 2.0f - 7.0f, y + 23.0f, 14.0f, 14.0f, K_GR);
        boxf(x + w / 2.0f - 12.0f, y + 37.0f, 24.0f, 6.0f, K_GR);
        return;
    }
    case P_FILTER: case P_FILTER + 1: case P_FILTER + 2: case P_FILTER + 3:
    case P_FILTER + 4: case P_FILTER + 5: case P_FILTER + 6: case P_FILTER + 7: {
        float f = (float)set.par[id] / 50.0f, i;   /* the response: flat; the highs going (left); the lows (right) */
        pl_start(f != 0.0f ? K_AMB : K_WH, 1);
        for (i = 0.0f; i <= w; i += 2.0f) {
            float d = 0.0f;
            if (f < 0.0f) { float c = w * (1.0f + f * 0.85f); d = i > c ? fm_minf(1.0f, (i - c) / 10.0f) : 0.0f; }
            if (f > 0.0f) { float c = w * f * 0.85f; d = i < c ? fm_minf(1.0f, (c - i) / 10.0f) : 0.0f; }
            ito(i, 14.0f + d * (h - 24.0f));
        }
        return;
    }
    case P_LOWEQ: case P_LOWEQ + 1: case P_LOWEQ + 2: case P_LOWEQ + 3:
    case P_LOWEQ + 4: case P_LOWEQ + 5: case P_LOWEQ + 6: case P_LOWEQ + 7: {
        float f = (float)set.par[id] / 50.0f, i;   /* the lows raised or lowered, the rest as it is */
        pl_start(f != 0.0f ? K_AMB : K_WH, 1);
        for (i = 0.0f; i <= w; i += 2.0f)
            ito(i, mid - f * 14.0f * (1.0f - fm_minf(1.0f, fm_maxf(0.0f, (i - 10.0f) / 18.0f))));
        return;
    }
    case P_HIGHEQ: case P_HIGHEQ + 1: case P_HIGHEQ + 2: case P_HIGHEQ + 3:
    case P_HIGHEQ + 4: case P_HIGHEQ + 5: case P_HIGHEQ + 6: case P_HIGHEQ + 7: {
        float f = (float)set.par[id] / 50.0f, i;   /* the highs raised or lowered, the rest as it is */
        pl_start(f != 0.0f ? K_AMB : K_WH, 1);
        for (i = 0.0f; i <= w; i += 2.0f)
            ito(i, mid - f * 14.0f * fm_minf(1.0f, fm_maxf(0.0f, (i - (w - 28.0f)) / 18.0f)));
        return;
    }
    case P_MIDEQ: case P_MIDEQ + 1: case P_MIDEQ + 2: case P_MIDEQ + 3:
    case P_MIDEQ + 4: case P_MIDEQ + 5: case P_MIDEQ + 6: case P_MIDEQ + 7: {
        float f = (float)set.par[id] / 50.0f, i;   /* (0.25) the middle raised or lowered in a wide bell, the rest as it is */
        pl_start(f != 0.0f ? K_AMB : K_WH, 1);
        for (i = 0.0f; i <= w; i += 2.0f) {
            float d = (i - w * 0.5f) / (w * 0.3f);
            ito(i, mid - f * 14.0f / (1.0f + d * d));
        }
        return;
    }
    case P_TDRIVE: case P_TDRIVE + 1: case P_TDRIVE + 2: case P_TDRIVE + 3:
    case P_TDRIVE + 4: case P_TDRIVE + 5: case P_TDRIVE + 6: case P_TDRIVE + 7:   /* (as the song's DRIVE draws it) */
        iwave(h * 0.3f, 1.5f, t * 2.5f, hot, v * 7.0f);
        return;
    case K_MUTE: case K_MUTE + 1: case K_MUTE + 2: case K_MUTE + 3:
    case K_MUTE + 4: case K_MUTE + 5: case K_MUTE + 6: case K_MUTE + 7: {   /* a speaker, its sound going out, or not */
        int m = set.mute >> (id - K_MUTE) & 1u;
        irect(8.0f, mid - 5.0f, 7.0f, 10.0f, m ? K_GR : K_WH);
        for (k = 0; k < 6; k++)
            iline(15.0f + (float)k, mid - 5.0f - (float)k * 1.5f, 15.0f + (float)k, mid + 5.0f + (float)k * 1.5f, m ? K_GR : K_WH, 1);
        if (m) {
            iline(28.0f, mid - 7.0f, 40.0f, mid + 7.0f, K_RED, 2);
            iline(28.0f, mid + 7.0f, 40.0f, mid - 7.0f, K_RED, 2);
        } else
            for (k = 0; k < 2; k++)
                arc(x + 22.0f, y + mid, 7.0f + (float)k * 7.0f, -0.8f, 0.8f, K_AMB, 1);
        return;
    }
    case K_TRACK:                            /* the eight tracks, the picked one lit (all: every one), drawn below */
        for (k = 0; k < DAB_NPART; k++) {
            int on = !set.track || set.track == k + 1;
            irect(4.0f + (float)(k & 3) * 12.0f, 6.0f + (float)(k >> 2) * 12.0f, 9.0f, 9.0f, on ? K_AMB : K_DIM);
        }
        track_icon(picked(), ri(x + w / 2.0f) - 5, ri(y + h) - 16, K_WH);
        return;
    case K_TSEND: {                          /* the picked track into the delay and the reverb: its echoes */
        float sv = par_norm(P_SEND + picked());
        idot(4.0f, base - 2.0f, 2.5f, K_WH);
        for (k = 0; k < 4; k++) {
            float f = fmodp(t * 0.35f + (float)k / 4.0f, 1.0f);
            arc(x + 4.0f, y + base - 2.0f, 4.0f + f * (w - 6.0f), -1.5708f, 0.0f,
                mixc(K_KBG, K_AMB, (1.0f - f) * sv), 1);
        }
        return;
    }
    case K_TPITCH: {                         /* its pitch: a note up or down from the middle line */
        float pv = (float)set.par[P_PITCH + picked()] / 48.0f;
        iline(4.0f, mid, w - 4.0f, mid, K_DIM, 1);
        iline(w / 2.0f, mid, w / 2.0f, mid - pv * (mid - 6.0f), pv != 0.0f ? K_AMB : K_WH, 1);
        idot(w / 2.0f, mid - pv * (mid - 6.0f), 4.0f, pv != 0.0f ? K_AMB : K_WH);
        return;
    }
    case K_TDRUM:                            /* the drum a tap adds: its track's sound's sign */
        track_icon(set.tsnd[picked()][0], ri(x + w / 2.0f) - 5, ri(y + mid) - 5, K_AMB);
        return;
    case K_TPAN: {                           /* (0.27) PAN: a line from left to right, the track a dot on it */
        int pv = mv_bg() ? mv_bg_value(MV_PAN) : mv_get(picked(), MV_PAN);
        iline(5.0f, mid, w - 5.0f, mid, K_DIM, 1);
        iline(w / 2.0f, mid - 5.0f, w / 2.0f, mid + 5.0f, K_GR, 1);
        idot(5.0f + (float)(pv + 50) * 0.01f * (w - 10.0f), mid, 4.0f, pv ? K_AMB : K_WH);
        return;
    }
    case K_TCSPD:                            /* (0.27) CHOP: a beat's pulses (SPEED), each down by DEPTH on its second half */
    case K_TCDEP: {
        int sp = mv_bg() ? mv_bg_value(MV_SPEED) : mv_get(picked(), MV_SPEED);
        int dp = mv_bg() ? mv_bg_value(MV_DEPTH) : mv_get(picked(), MV_DEPTH), np = (int)CHOP_PULSES[sp % DAB_CHOPS];
        float pw = (w - 8.0f) / (float)np, top = 8.0f, lo = top + (h - 16.0f) * (float)dp * 0.01f;
        pl_start(dp ? K_AMB : K_WH, 1);
        for (k = 0; k < np; k++) {
            float x0 = 4.0f + (float)k * pw;
            ito(x0, top);
            ito(x0 + pw * 0.5f, top);
            ito(x0 + pw * 0.5f, lo);
            ito(x0 + pw, lo);
            ito(x0 + pw, top);
        }
        return;
    }
    case K_FADE: {                           /* the scene fader: its cap, its top (the last 3 %) marked */
        float fy = 4.0f + (1.0f - (float)ui.master / 127.0f) * (h - 8.0f);
        irect(w / 2.0f - 1.0f, 4.0f, 2.0f, h - 8.0f, K_DIM);
        irect(w / 2.0f - 6.0f, 3.0f, 12.0f, 2.0f, set.top_mask ? K_AMB : K_GR);
        irect(w / 2.0f - 8.0f, fy - 2.0f, 16.0f, 4.0f, ui.master >= MASTER_TOP ? K_AMB : K_WH);
        return;
    }
    case K_TLEN: {                           /* LENGTH: a bar of steps, or two; a loop as it was played: its bars */
        int n = trk_nsteps(picked()), P = page_steps(), bars = (n + P - 1) / P, q;
        for (k = 0; k < bars && k < 8; k++)
            for (q = 0; q < 8; q++)
                irect(3.0f + (float)q * 6.0f, 6.0f + (float)k * (bars > 4 ? 6.0f : 12.0f), 4.0f, bars > 4 ? 4.0f : 8.0f,
                      k == 0 ? K_WH : K_AMB);
        return;
    }
    case K_TOPCLR:                           /* the controls with a top value, lit (4 a strip, 8 strips) */
        for (k = 0; k < 4 * DAB_NPART; k++)
            idot(6.0f + (float)(k >> 2) * 6.0f, 10.0f + (float)(k & 3) * 10.0f, 2.0f,
                 set.top_mask >> k & 1u ? K_AMB : K_DIM);
        return;
    case K_SECOND:
        for (k = 0; k < 8; k++)
            idot(4.0f + (float)k * 6.5f, mid - 10.0f, 2.2f, k % 4 == 0 ? K_WH : K_GR);
        if (ui.r1 >= 0)
            for (k = 0; k < 9; k++)
                idot(4.0f + (float)k * 5.8f, mid + 10.0f, 2.2f, k % 3 == 0 ? K_AMB : K_GR);
        else
            iline(4.0f, mid + 10.0f, w - 4.0f, mid + 10.0f, K_DIM, 1);
        return;
    }
    if (c < 0)
        return;
    if (c == C_MODEL && instr_other() >= 0) {   /* (INSTRUMENT on another family's sound: its own picture, 0.23. A drum
                                              * sound: its family's sign) */
        int f = set.tsnd[picked()][0];
        if (f == SF_BASS)
            c = C_BASSMODEL;
        else if (SF_DRUM(f)) {
            track_icon(f, ri(x + w / 2.0f) - 5, ri(y + mid) - 5, K_AMB);
            return;
        }
    }
    switch (c) {                             /* the choices */
    case C_MODEL:
    case C_LEFTMODEL:
    case C_DRONESND: {                       /* the instrument: a reed, a bow, a pluck, keys */
        int m = c == C_DRONESND ? DSND_MODEL[set.ch[c] % DAB_NDRONE] : set.ch[c];
        if (c == C_MODEL && instr_other() >= 0)   /* (the left hand's instrument, a drone sound's) */
            m = set.tsnd[picked()][0] == SF_DRONE ? DSND_MODEL[instr_other() % DAB_NDRONE] : instr_other();
        if (MD_PLUCKED(m)) {
            ellipse(x + 18.0f, y + mid + 6.0f, 14.0f, 11.0f, K_AMB);
            boxf(x + 28.0f, y + mid + 2.0f, w - 30.0f, 4.0f, K_WH);
            disc(x + 18.0f, y + mid + 6.0f, 3.5f, K_BLACK);
        } else if (m == MD_STRINGS || m == MD_VIOLIN) {
            ellipse(x + w / 2.0f, y + mid + 4.0f, 9.0f, 16.0f, K_AMB);
            iline(4.0f, h - 6.0f, w - 4.0f, 8.0f, K_WH, 1);
        } else if (m == MD_ORGAN || m == MD_LEAD || m == MD_SQUARE || m == MD_ACCORDION) {
            for (k = 0; k < 7; k++)
                irect(3.0f + (float)k * 7.0f, mid - 6.0f, 6.0f, 20.0f, k == (int)fm_floorf(t * 3.0f) % 7 ? K_AMB : K_WH);
        } else {                             /* a pipe and its holes */
            irect(6.0f, mid - 4.0f, w - 12.0f, 8.0f, K_AMB);
            if (m == MD_MIJWIZ)
                irect(6.0f, mid + 6.0f, w - 12.0f, 6.0f, K_AMB);
            for (k = 0; k < 5; k++)
                idot(16.0f + (float)k * 7.0f, mid, 1.6f, K_BLACK);
        }
        return;
    }
    case C_PLAY:
        for (k = 0; k < 3; k++)
            irect(6.0f + (float)k * 16.0f, set.ch[C_PLAY] == 2 ? mid - 12.0f + (float)k * 6.0f : base - 10.0f - (float)k * 12.0f,
                  12.0f, 5.0f, set.ch[C_PLAY] == 2 || k == 2 ? K_AMB : K_GR);
        if (set.ch[C_PLAY] == 0)
            iline(18.0f, base - 8.0f, 22.0f, base - 20.0f, K_AMB, 1);
        return;
    case C_DOUBLE:
        irect(6.0f, mid - 12.0f, w - 12.0f, 5.0f, K_WH);
        if (set.ch[c])
            irect(6.0f, set.ch[c] == 1 ? mid + 8.0f : mid - 22.0f, w - 12.0f, 5.0f, K_AMB);
        return;
    case C_ORN:
        iorn(set.ch[c] == ORN_AUTO ? (int)fm_floorf(t * 1.5f) % 5 + 1 : set.ch[c], t, set.ch[c] ? K_AMB : K_GR);
        return;
    case C_TRILLTO: {
        static const float UP[3] = {16.0f, 10.0f, 5.0f};
        int on = (int)fm_floorf(t * 8.0f) & 1;
        iline(6.0f, mid + 8.0f, w - 6.0f, mid + 8.0f, K_WH, 2);
        iline(6.0f, mid + 8.0f - UP[set.ch[c]], w - 6.0f, mid + 8.0f - UP[set.ch[c]], on ? K_AMB : K_GR, 2);
        return;
    }
    case C_PICK:
        for (k = 0; k < (set.ch[c] ? 6 : 1); k++)
            iline(6.0f + (float)k * 8.0f, mid + 10.0f, 10.0f + (float)k * 8.0f, mid - 10.0f, K_AMB, 2);
        return;
    case C_DRONE:
    case C_DRONEOCT:
        irect(4.0f, (c == C_DRONEOCT && set.ch[c] ? mid - 10.0f : mid + 4.0f), w - 8.0f, 6.0f, set.ch[C_DRONE] ? K_AMB : K_DIM);
        if (set.ch[C_DRONE] == 2)
            irect(4.0f, mid - 4.0f, w - 8.0f, 4.0f, K_WH);
        return;
    case C_BEND: {
        float i, d = 6.0f + (float)set.ch[c] * 8.0f;
        pl_start(K_AMB, 2);
        for (i = 0.0f; i <= w; i += 2.0f)
            ito(i, mid + 10.0f - d * fm_minf(1.0f, fm_maxf(0.0f, (i - 12.0f) / 20.0f)));
        return;
    }
    case C_PRESS:
    case C_TOUCH:                            /* a finger on a key */
        irect(6.0f, mid + 6.0f, w - 12.0f, 10.0f, K_WH);
        ellipse(x + w / 2.0f, y + mid - 2.0f - (set.ch[c] ? fm_fabsf(fm_sinf(t * 2.0f)) * 4.0f : 6.0f), 6.0f, 9.0f,
                set.ch[c] ? K_AMB : K_GR);
        return;
    case C_DSYNC:
        for (k = 0; k < 4; k++)
            idot(6.0f + (float)k * 14.0f, mid, k == (int)fm_floorf(t * 4.0f) % 4 ? 4.0f : 2.0f, set.ch[c] ? K_AMB : K_GR);
        return;
    case C_ADDCLAP:
    case C_ADDRIQ:
    case C_ADDSAGAT:
    case C_ADDKICK:
    case C_SYNC: {
        uint16_t cc = set.ch[c] ? K_AMB : K_GR;
        if (c == C_ADDCLAP) {
            ellipse(x + w / 2.0f - 7.0f, y + mid, 6.0f, 10.0f, cc);
            ellipse(x + w / 2.0f + 7.0f, y + mid, 6.0f, 10.0f, cc);
        } else if (c == C_ADDRIQ) {
            circ(x + w / 2.0f, y + mid, 15.0f, cc, 2);
            for (k = 0; k < 5; k++)
                disc(x + w / 2.0f + fm_cosf((float)k * 1.2566f) * 15.0f, y + mid + fm_sinf((float)k * 1.2566f) * 15.0f, 3.0f, cc);
        } else if (c == C_ADDSAGAT) {
            ellipse(x + w / 2.0f - 8.0f, y + mid, 8.0f, 4.0f, cc);
            ellipse(x + w / 2.0f + 8.0f, y + mid, 8.0f, 4.0f, cc);
        } else if (c == C_ADDKICK) {
            circ(x + w / 2.0f, y + mid, 16.0f, cc, 2);
            disc(x + w / 2.0f, y + mid, 5.0f, cc);
        } else {
            float yy;
            irect(6.0f, 18.0f, 8.0f, h - 34.0f, cc);
            for (yy = 16.0f; yy < h - 16.0f; yy += 1.0f) {
                float f = 1.0f - fm_fabsf(yy + 0.5f - mid) / (mid - 16.0f);
                irect(24.0f, yy, 22.0f * f, 1.0f, cc);
            }
        }
        return;
    }
    case C_VAR:
        for (k = 0; k < 8; k++) {
            int on = k % 4 == 0 || (set.ch[c] >= 1 && (k & 1)) || (set.ch[c] == 2 && k % 2 == 0);
            ibar(3.0f + (float)k * 6.3f, on ? h - 16.0f : 10.0f, on ? K_AMB : K_GR, 4.0f);
        }
        return;
    case C_AUTOFILL: {
        static const uint8_t FB[5] = {0, 2, 4, 8, 16};
        int n = FB[set.ch[c] % 5];
        for (k = 0; k < 8; k++) {
            int f = n && (n >= 8 ? k == 7 : (k + 1) % n == 0);
            ibar(3.0f + (float)k * 6.3f, f ? h - 12.0f : 12.0f, f ? K_AMB : n ? K_WH : K_GR, 4.0f);
        }
        return;
    }
    case C_FILL:
        if (set.ch[c] == 1) {
            for (k = 0; k < 4; k++)
                ibar(3.0f + (float)k * 6.3f, 16.0f, K_WH, 4.0f);
            ibar(w - 8.0f, h - 12.0f, K_AMB, 4.0f);
        } else if (set.ch[c] == 2)
            for (k = 0; k < 8; k++)
                ibar(3.0f + (float)k * 6.3f, k % 2 == 0 && k >= 4 ? h - 12.0f : k < 4 ? 14.0f : 2.0f, k >= 4 ? K_AMB : K_WH, 4.0f);
        else
            for (k = 0; k < 9; k++)
                ibar(2.0f + (float)k * 5.8f, 8.0f + (float)k * 5.0f, K_AMB, 3.0f);
        return;
    case C_LEFT: {
        for (k = 0; k < 9; k++)
            irect(1.0f + (float)k * 6.0f, 16.0f, 4.5f, h - 30.0f, k < 4 && set.ch[c] ? K_AMB : K_WH);
        return;
    }
    case C_BACKING:
    case C_CHORD: {
        int m = c == C_CHORD ? 1 : set.ch[c], q;
        if (m == 0)
            for (k = 0; k < 4; k++)
                for (q = 0; q < 3; q++)
                    irect(4.0f + (float)k * 13.0f, 14.0f + (float)q * 12.0f, 5.0f, 6.0f, K_AMB);
        else if (m == 1)
            for (q = 0; q < 3; q++)
                irect(2.0f, 14.0f + (float)q * (c == C_CHORD && !set.ch[c] ? 10.0f : 12.0f), w - 4.0f, 6.0f, K_AMB);
        else if (m == 2)
            for (k = 0; k < 8; k++) {
                q = k < 4 ? k : 7 - k;
                irect(2.0f + (float)k * 6.5f, h - 14.0f - (float)q * 12.0f, 5.0f, 6.0f,
                      (int)fm_floorf(t * 4.0f) % 8 == k ? K_AMB : K_WH);
            }
        else
            iline(8.0f, mid, w - 8.0f, mid, K_DIM, 2);
        return;
    }
    case C_BASSPLAY:
    case C_BASSMODEL: {
        static const int8_t PAT[4][8] = {{0, -1, 2, -1, 0, 1, 2, -1}, {0, -1, -1, -1, 0, -1, -1, -1},
                                         {0, -1, 4, -1, 0, -1, 4, -1}, {0, 1, 2, 3, 4, 3, 2, 1}};
        int m = c == C_BASSMODEL ? 0 : set.ch[c];
        if (m > 3)
            iline(8.0f, mid, w - 8.0f, mid, K_DIM, 2);
        else
            for (k = 0; k < 8; k++)
                if (PAT[m][k] >= 0)
                    idot(5.0f + (float)k * 6.3f, base - 8.0f - (float)PAT[m][k] * 7.0f, 2.6f,
                         (int)fm_floorf(t * 4.0f) % 8 == k ? K_AMB : K_WH);
        return;
    }
    case C_ARPMODE: {                        /* its path over four keys, the note playing lit */
        static const int8_t SEQ[ARP_NORDER][8] = {{0, 1, 2, 3, 0, 1, 2, 3}, {3, 2, 1, 0, 3, 2, 1, 0}, {0, 1, 2, 3, 2, 1, 0, 1},
                                                  {3, 2, 1, 0, 1, 2, 3, 2}, {2, 0, 3, 1, 2, 0, 3, 1}, {1, 3, 0, 2, 3, 0, 1, 2},
                                                  {0, 0, 0, 0, 0, 0, 0, 0}, {0, 3, 1, 2, 0, 3, 1, 2}, {0, 1, 0, 2, 0, 3, 0, 1}};
        int m = set.ch[c] % ARP_NORDER, now = set.arp && dabke_status()->tarp_n[picked()] ? (int)((dabke_status()->tarp_count[picked()] + 7u) % 8u) : -1;
        float dx = (w - 10.0f) / 7.0f;
        if (m == ARP_CHORD) {                /* all together: a column of four, again and again */
            for (k = 0; k < 4; k++) {
                int q;
                for (q = 0; q < 4; q++)
                    idot(6.0f + (float)k * 13.0f, base - 6.0f - (float)q * 10.0f, 2.4f, now >= 0 && now % 4 == k ? K_AMB : K_WH);
            }
            return;
        }
        pl_start(K_DIM, 1);                  /* (any: its path changes) */
        for (k = 0; k < 8; k++) {
            int q = m == ARP_ANY ? (int)((uint32_t)(k * 7 + (int)fm_floorf(t * 2.0f) * 3) % 4u) : SEQ[m][k];
            ito(5.0f + (float)k * dx, base - 6.0f - (float)q * 10.0f);
        }
        for (k = 0; k < 8; k++) {
            int q = m == ARP_ANY ? (int)((uint32_t)(k * 7 + (int)fm_floorf(t * 2.0f) * 3) % 4u) : SEQ[m][k];
            idot(5.0f + (float)k * dx, base - 6.0f - (float)q * 10.0f, 2.6f, k == now ? K_AMB : K_WH);
        }
        return;
    }
    case C_ARPRATE: {                        /* a beat, its notes; one lit in turn at their pace */
        int r = ARP_RATE[set.ch[c] % 6], lit = (int)fm_floorf(t * (float)set.par[P_TEMPO] / 60.0f * (float)r) % r;
        iline(3.0f, base - 2.0f, w - 3.0f, base - 2.0f, K_GR, 1);
        iline(3.0f, base - 26.0f, 3.0f, base - 2.0f, K_GR, 1);
        iline(w - 3.0f, base - 26.0f, w - 3.0f, base - 2.0f, K_GR, 1);
        for (k = 0; k < r; k++)
            ibar(6.0f + (float)k * (w - 12.0f) / (float)r, 18.0f, k == lit ? K_AMB : K_WH, r > 6 ? 3.0f : 4.0f);
        return;
    }
    case C_ARPOCT: {                         /* the octaves it goes over: the played one white, the others it adds amber */
        static const int8_t OLO[ARPO_N] = {0, 0, 0, 0, -1, -2, -1}, OHI[ARPO_N] = {0, 1, 2, 3, 0, 0, 1};
        int o = set.ch[c] % ARPO_N;
        for (k = -2; k <= 3; k++)
            irect(8.0f, mid - 2.0f - (float)k * 8.0f, w - 16.0f, 5.0f, k == 0 ? K_WH : k >= OLO[o] && k <= OHI[o] ? K_AMB : K_DIM);
        return;
    }
    case C_ARPPAT: {                         /* its eight steps: an accent tall, a note, a rest a dot; the step playing framed */
        const char *p = ARP_PAT_STEPS[set.ch[c] % DAB_ARP_NPAT];
        int now = set.arp && dabke_status()->tarp_n[picked()] ? dabke_status()->tarp_step[picked()] : -1;
        float cw = (w - 4.0f) / 8.0f;
        for (k = 0; k < 8; k++) {
            float bx = 2.0f + (float)k * cw;
            if (p[k] == 'X')
                irect(bx, mid - 12.0f, cw - 2.0f, 24.0f, K_AMB);
            else if (p[k] == 'x')
                irect(bx, mid - 4.0f, cw - 2.0f, 16.0f, K_WH);
            else
                irect(bx + cw * 0.5f - 1.5f, mid + 10.0f, 2.0f, 2.0f, K_GR);
            if (k == now)
                frame(x + bx - 1.0f, y + mid - 14.0f, cw, 28.0f, K_RED);
        }
        return;
    }
    case C_ARPREP: {                         /* each note so many times: two notes, their repeats */
        int r = set.ch[c] % 4 + 1, q;
        for (q = 0; q < 2; q++)
            for (k = 0; k < r; k++)
                idot(6.0f + (float)(q * r + k) * (w - 12.0f) / (float)(2 * r - 1 > 0 ? 2 * r - 1 : 1), mid + 6.0f - (float)q * 14.0f,
                     2.6f, q ? K_AMB : K_WH);
        return;
    }
    case C_ARPSWING: {                       /* pairs of notes, the second later as it swings */
        float sw = set.ch[c] ? (float)(set.ch[c] - 1) * 0.25f : par_norm(P_SWING);
        for (k = 0; k < 4; k++) {
            idot(5.0f + (float)k * 13.0f, mid, 2.6f, K_WH);
            idot(5.0f + (float)k * 13.0f + 6.0f + sw * 5.0f, mid, 2.2f, set.ch[c] ? K_AMB : K_GR);
        }
        return;
    }
    case C_ARPLATCH: {                       /* a padlock: closed, it keeps playing; open, it stops with the keys */
        int on = set.ch[c] != 0;
        irect(w / 2.0f - 10.0f, mid - 2.0f, 20.0f, 16.0f, on ? K_AMB : K_GR);
        arc(x + w / 2.0f + (on ? 0.0f : 6.0f), y + mid - 2.0f - (on ? 0.0f : 6.0f), 7.0f, 3.1416f, 6.2832f, on ? K_AMB : K_GR, 2);
        if (!on)
            iline(w / 2.0f - 1.0f, mid - 8.0f, w / 2.0f - 1.0f, mid - 2.0f, K_GR, 2);
        idot(w / 2.0f, mid + 5.0f, 2.0f, K_BLACK);
        return;
    }
    case C_SCENE:
        for (k = 0; k < 4; k++)
            irect(3.0f + (float)k * 13.0f, mid - 8.0f, 10.0f, 16.0f, k == set.ch[c] ? K_AMB : K_DIM);
        return;
    case C_USB:
        irect(14.0f, mid - 9.0f, 20.0f, 18.0f, set.ch[c] ? K_GR : K_AMB);
        irect(34.0f, mid - 6.0f, 8.0f, 4.0f, set.ch[c] ? K_GR : K_AMB);
        irect(34.0f, mid + 2.0f, 8.0f, 4.0f, set.ch[c] ? K_GR : K_AMB);
        return;
    }
}

static int32_t knob_shown(int pid, int *locked)   /* the value a knob shows: the held step's lock of it; else the lock
                                                   * that holds it now, while its step plays; else its own */
{
    int i;
    *locked = 0;
    if (!lk_ok(pid))
        return set.par[pid];
    if (step_held() && (i = lk_find(picked(), ui.sstep, pid)) >= 0) {
        *locked = 1;
        return DAB_LK_VAL(sq.lock[i]);
    }
    i = dabke_status()->lk_at[DAB_LKK(ed_trk(), pid)];
    if (i && i <= DAB_NLOCK && sq.lock[i - 1] && DAB_LK_ID(sq.lock[i - 1]) == pid) {
        *locked = 1;
        return DAB_LK_VAL(sq.lock[i - 1]);
    }
    return set.par[pid];
}
static void knob_value(int id, char *b, const char **label)   /* a knob's name and value, as words ("--": it does nothing
                                                               * there, knob_na says why) */
{
    char t[12];
    int pid = strip_id(id);
    b[0] = 0;
    kv_locked = 0;
    if (id >= K_ANSWER && id <= K_ADLY) {    /* (0.28) ANSWER's: "ANSWER ON", "ANSWER ARP RATE 8THS", "CHANCE 30 %",
                                              * "ANSWER ATTACK 5 MS" (0.35), "REVERB DECAY 1.6 S", "REVERB AMT 30 %",
                                              * "CLOUD 70", "MAIN 80", "VOICE 1 QANUN" (on a glass the shorter: glass_word) */
        if (id == K_ADECAY) {
            *label = "REVERB DECAY";
            an_decay_words(b);
        } else if (id == K_AMAIN) {
            *label = "MAIN";
            int_text(knob_shown(PART_PAR[picked()], &kv_locked), b);
        } else {
            *label = A_WORD[an_k(id)];
            an_value_words(an_k(id), an_k(id) >= A_V1 && an_k(id) <= A_V3 ? an_sound(an_k(id) - A_V1) : an_get(an_k(id)), b);
        }
        return;
    }
    if (knob_na(id)) {
        *label = id >= K_TPAN && id <= K_TCDEP ? MV_WORD[id - K_TPAN] : id == K_TCHORUS ? "CHORUS"
                 : (id >= K_BDSEND && id <= K_BSPACE) || (id >= K_BDRIVE && id <= K_BCHORUS) ||
                 id == K_BMID ? bg_word(id) : id >= K_CH && id < K_CH + NCH ? CHOICE[id - K_CH].label : PAR[id].word;
        text_cat(b, "--");
        return;
    }
    if (id >= K_CH && id < K_CH + NCH) {
        int c = id - K_CH;
        *label = CHOICE[c].label;
        if (c == C_MAQAM)
            maqam_name(b, 0);
        else if (c == C_MODEL && instr_other() >= 0)   /* (another family's sound: its own name there, "BRASS") */
            text_cat(b, FAM_LIST[set.tsnd[picked()][0]][instr_other()]);
        else
            text_cat(b, CHOICE[c].names[set.ch[c] % CHOICE[c].n]);
        return;
    }
    switch (id) {
    case K_SECOND:
        *label = "ADD RHYTHM";
        if (ui.r1 >= 0)
            rhythm_name_copy(b, ui.r1);
        else
            text_cat(b, "NONE");
        return;
    case K_QDEPTH:                           /* how flat a quarter flat is */
        *label = "DEPTH";
        int_text(set.qdepth, t);
        text_cat(b, t);
        text_cat(b, " CT");
        return;
    case K_CENTS:                            /* the note NOTE points at: its cents */
        *label = "ITS CENTS";
        int_text(set.ntune[ui.cur % 12], t);
        text_cat(b, t);
        return;
    case K_NOTE:
        *label = "NOTE";
        text_cat(b, NOTE_NAME[ui.cur % 12]);
        return;
    case K_TSPACE:                           /* the picked track's two sends together */
        *label = "SPACE";
        int_text(space_of(picked()), b);
        return;
    case K_TCHORUS:                          /* the picked track's CHORUS (a drum sound's: "--", above) */
        *label = "CHORUS";
        int_text(set.x.chor[picked()], b);
        return;
    case K_TPAN:                             /* (0.27) the picked track's MOVE: "LEFT 40", "1/16", "OFF"; the background's,
                                              * its drum tracks' middle */
    case K_TCSPD:
    case K_TCDEP:
        *label = MV_WORD[id - K_TPAN];
        mv_value_words(id - K_TPAN, mv_bg() ? mv_bg_value(id - K_TPAN) : mv_get(picked(), id - K_TPAN), b);
        return;
    case K_TFX:                              /* the MIXER: its effects in or out ("-": none set) */
        *label = "FX";
        text_cat(b, !trk_fx_set(picked()) ? "-" : set.x.tfx >> picked() & 1u ? "OFF" : "ON");
        return;
    case K_TMUTE:
        *label = "MUTE";
        text_cat(b, set.mute >> picked() & 1u ? "ON" : "OFF");
        return;
    case K_TSOLO:
        *label = "SOLO";
        text_cat(b, ui.solo >> picked() & 1u ? "ON" : "OFF");
        return;
    case K_EQLOW:
    case K_EQMID:
    case K_EQHIGH:
        *label = id == K_EQLOW ? "LOW" : id == K_EQMID ? "MID" : "HIGH";
        eq_words(set.x.eq[id - K_EQLOW], b);
        return;
    case K_RTYPE:
    case K_RSIZE:
    case K_RDAMP:
    case K_RPRE:
        *label = id == K_RTYPE ? "REVERB" : id == K_RSIZE ? "SIZE" : id == K_RDAMP ? "DAMP" : "PRE";
        rv_words(id - K_RTYPE, set.x.rv[id - K_RTYPE], b, 0);
        return;
    case K_TSOUND:
        *label = "SOUND";
        track_sound(picked(), b);
        return;
    case K_BDSEND:
    case K_BRSEND:
    case K_BSPACE:                           /* the background's: its drum tracks' sends, their middle (none with a drum
                                              * sound: "--", above) */
        *label = bg_word(id);
        int_text(bg_send(id), b);
        return;
    case K_BDRIVE:                           /* its DRIVE, LOW, HIGH (0.23), MID (0.25): its drum tracks', their middle */
    case K_BLOW:
    case K_BHIGH:
    case K_BMID:
        *label = bg_word(id);
        value_words(bg_base(id), bg_send(id), b);
        return;
    case K_BFX:
        *label = "FX";
        text_cat(b, set.x.bfx ? "OFF" : "ON");
        return;
    case K_BMUTE:
        *label = "MUTE";
        text_cat(b, set.x.bmute ? "ON" : "OFF");
        return;
    case K_BSOLO:
        *label = "SOLO";
        text_cat(b, ui.solo >> 8 & 1u ? "ON" : "OFF");
        return;
    case K_DRUM:
        *label = "DRUM";
        text_cat(b, DRUM_NAME[ui.drum]);
        return;
    case K_DLEVEL:
        *label = "DRUM LEVEL";
        int_text(set.dlv[ui.drum], b);
        return;
    case K_DTUNE:
        *label = "DRUM TUNE";
        int_text(set.dtune[ui.drum], t);
        text_cat(b, t);
        text_cat(b, " %");
        return;
    case K_DLEN:
        *label = "DRUM DECAY";
        int_text(set.dlen[ui.drum], t);
        text_cat(b, t);
        text_cat(b, " %");
        return;
    case K_TLEN: {                           /* "16 STEPS", "32 STEPS"; a loop as long as it was played: "64 PLAYED" */
        const dabke_status_t *s = dabke_status();
        int tk = picked(), n = trk_nsteps(tk), P = s->page;
        *label = "LENGTH";
        int_text(n, t);
        text_cat(b, t);
        text_cat(b, trk_loop(tk) && s->trk_played[tk] == s->trk_len[tk] && n != P && n != 2 * P ? " PLAYED" : " STEPS");
        return;
    }
    }
    if (id == K_TRACK) {
        *label = "TRACK";
        if (set.track)
            trk_name(set.track - 1, b);
        else
            text_cat(b, "ALL");
        return;
    }
    if (pid >= 0) {                          /* the picked track's strip */
        *label = strip_word(pid);
        if (pid >= P_PITCH && pid <= P_PITCH_LAST)   /* (in its box: "+1 1/4", shorter than the words) */
            par_text_at(pid, knob_shown(pid, &kv_locked), b);
        else
            value_words(pid, knob_shown(pid, &kv_locked), b);
        return;
    }
    if (id == K_TDRUM) {
        int tk = picked(), f = set.tsnd[tk][0], nd = dabke_sound_drums(f);
        *label = "DRUM";
        text_cat(b, trk_drum(tk) && nd > 0 ? DRUM_NAME[dabke_sound_drum(f, ui.tdrum[tk] % nd)] : "THE KEYS");
        return;
    }
    if (id == K_FADE) {
        *label = "FADE";
        int_text(ui.fade_own ? ui.fade : ((int)ui.master * 100 + 63) / 127, t);
        text_cat(b, t);
        if (ui.master >= MASTER_TOP)
            text_cat(b, " TOP");
        return;
    }
    if (id == K_TOPCLR) {
        *label = "TOP SOUND";
        text_cat(b, set.top_mask ? "TURN: CLEAR" : "NONE");
        return;
    }
    if (id >= K_MUTE && id < K_MUTE + DAB_NPART) {
        *label = "PART";
        text_cat(b, set.mute >> (id - K_MUTE) & 1u ? "MUTED" : "ON");
        return;
    }
    if (id == P_ARPGATE && knob_shown(id, &kv_locked) >= PAR[id].hi) {   /* the arpeggio's longest: the notes run into
                                                                           * each other */
        *label = PAR[id].word;
        text_cat(b, "TIED");
        return;
    }
    if (id >= P_FILTER && id <= P_LOWEQ_LAST) {   /* the mixer's filter and bass, in words: which way, how far */
        *label = PAR[id].word;
        value_words(id, knob_shown(id, &kv_locked), b);
        return;
    }
    if (IS_KNOB(id)) {
        *label = PAR[id].word;
        par_text_at(id, knob_shown(id, &kv_locked), b);
    } else
        *label = "";
}
static const char S41_PSENS[] DAB41_RO = "PRESSURE SENS", S41_PLUS[] DAB41_RO = "+";
static DAB41_CODE void sens_value41(char *b, const char **label)   /* (0.41) PRESSURE SENS's name and value, as
                                          * knob_value gives a knob's: RAGA MEOW's "PRESSURE SENS +2" (on its glass "SENS") */
{
    char t[12];
    b[0] = 0;
    kv_locked = 0;
    *label = S41_PSENS;
    if (sens_get() > 0)
        text_cat(b, S41_PLUS);
    int_text(sens_get(), t);
    text_cat(b, t);
}
static DAB41_CODE void knob_value41(int id, char *b, const char **label)   /* (0.41) knob_value's, PRESSURE SENS's here */
{
    if (id != K_SENS) {
        knob_value(id, b, label);
        return;
    }
    sens_value41(b, label);
}
static DAB42_CODE void knob_value42(int id, char *b, const char **label)   /* (0.42) knob_value41's (speak's), LOOP
                                         * SPEED's here */
{
    if (id != K_LSPD) {
        knob_value41(id, b, label);
        return;
    }
    speed_value42(b, label);
}

/* (0.43) POLY GLIDE (K_PGL: the SOUND page's seventh row, VOICES, K2, beside PLAY), RAGA MEOW 0.47's GLIDE (its MEEND
 * page's VOICES row: VOICES, GLIDE; there "ONLY IN POLY"): the picked track's, OFF or ON. ON, on a note sound in POLY: a
 * new note slides in from the track's nearest note, over its GLIDE as RAGA MEOW's SLIDE TIME (the engine's,
 * dabke_poly_glide). OFF: 0.42's glide. Turned: right ON, left OFF, said "TRACK 5 POLY GLIDE ON"; where it does
 * nothing (a drum sound, the drone's track, PLAY not POLY) "--", said why when turned, nothing changes (as PLAY and
 * GLIDE say it there, and RAGA MEOW's "ONLY IN POLY"); a step held: no lock can hold it. Kept in the settings, a bit a
 * track (set.x.rsv[1], 0 in every record before: OFF), so with the jam and after a power-off, given to the engine with
 * each track's sound (tpar43, ts_send's). Its glass drawn as LOOP SPEED's (speed_glass42: the statics glass() reads
 * are 0.41's, out of 0.43's reach, app/layout043.py) */
static const char S43_PGL[] DAB43_RO = "POLY GLIDE", S43_PGLS[] DAB43_RO = " POLY GLIDE ", S43_ON[] DAB43_RO = "ON",
                  S43_OFF[] DAB43_RO = "OFF", S43_NA[] DAB43_RO = "--", S43_POLY[] DAB43_RO = "ONLY IN POLY",
                  S43_NOTE[] DAB43_RO = "ONLY ON A NOTE SOUND", S43_DRONE[] DAB43_RO = "NOT ON THE DRONE'S TRACK";
static DAB43_CODE int pgl_row43(void)   /* (0.43) the knobs on the SOUND page's VOICES row: K_LSPD there is POLY GLIDE */
{
    return ui.page == PG_ENV && ui.row[PG_ENV] == PGL_ROW43;
}
static DAB43_CODE const char *pgl_na43(void)   /* (0.43) POLY GLIDE where it does nothing: why; 0: it does */
{
    int t = picked();
    if (trk_drum(t))
        return S43_NOTE;
    if (t == PART_DRONE)
        return S43_DRONE;
    return set.ch[C_PLAY] == 2 ? 0 : S43_POLY;   /* (the picked track's PLAY, as the page shows it: view_of) */
}
static DAB43_CODE int pgl_on43(void) { return set.x.rsv[1] >> picked() & 1u; }   /* (0.43) the picked track's, as kept */
static DAB43_CODE void pgl_value43(char *b, const char **label)   /* (0.43) POLY GLIDE's name and value, as knob_value
                                         * gives a knob's */
{
    b[0] = 0;
    *label = S43_PGL;
    text_cat(b, pgl_na43() ? S43_NA : pgl_on43() ? S43_ON : S43_OFF);
}
static DAB43_CODE void pgl_step43(int n)   /* (0.43) POLY GLIDE turned */
{
    int t = picked(), on;
    const char *na = pgl_na43();
    char b[48];
    if (na) {                            /* (knob_step's: said why, nothing changes; a step held, the hold no tap) */
        if (step_held())
            ui.wused |= (uint16_t)(1u << ui.skey);
        say(na);
        return;
    }
    if (step_held()) {
        lock_refuse(S43_PGL);
        return;
    }
    on = pgl_on43() + n;
    on = on < 0 ? 0 : on > 1 ? 1 : on;
    if (on != pgl_on43()) {             /* (turned past its end, ON still or OFF still: said, nothing written, no save,
                                         * as PLAY's turn past its end, set_choice; the code review's, 12-09) */
        set.x.rsv[1] = (uint8_t)((set.x.rsv[1] & ~(1u << t)) | (uint32_t)on << t);
        dabke_poly_glide(t, on);
        changed();
    }
    trk_name(t, b);
    text_cat(b, S43_PGLS);
    text_cat(b, on ? S43_ON : S43_OFF);
    say(b);
}
static DAB43_CODE void step43(int n)   /* (0.43) turn's, K_LSPD turned: LOOP SPEED's (speed_step42, as 0.42's turn
                                         * called it), POLY GLIDE's on the VOICES row */
{
    if (!pgl_row43()) {
        speed_step42(n);
        return;
    }
    pgl_step43(n);
}
static DAB43_CODE void knob_value43(int id, char *b, const char **label)   /* (0.43) knob_value42's (speak's), POLY
                                         * GLIDE's here */
{
    if (id != K_PGL || !pgl_row43()) {
        knob_value42(id, b, label);
        return;
    }
    pgl_value43(b, label);
}
static DAB43_CODE void pgl_glass43(int k)   /* (0.43) POLY GLIDE's glass in place k, as speed_glass42 draws LOOP SPEED's:
                                         * full ON, empty OFF, "--" and empty where it does nothing; never a lock's */
{
    float cx = (float)(k * 60 + 30), top = 192.0f, bot = 216.0f, lv, wl;
    char v[40];
    const char *label;
    int na = pgl_na43() != 0;
    pgl_value43(v, &label);
    lv = bot - fm_maxf(0.04f, !na && pgl_on43() ? 1.0f : 0.0f) * 22.0f;   /* (glass(cx, 186, fill, 24)) */
    wl = 11.0f - (lv - top) * 3.0f / 24.0f;
    a_quad(cx - 11.0f, top, cx + 11.0f, top, cx + 8.0f, bot, cx - 8.0f, bot, K_GLASS);
    a_quad(cx - wl, lv, cx + wl, lv, cx + 8.0f, bot, cx - 8.0f, bot, RGB(210, 58, 42));
    box((int32_t)(cx - wl + 2.0f), (int32_t)lv, (int32_t)(2.0f * wl - 4.0f), 2, K_FOAM);
    a_seg(cx - 11.0f, top, cx + 11.0f, top, 1.0f, K_INK);
    a_seg(cx + 11.0f, top, cx + 8.0f, bot, 1.0f, K_INK);
    a_seg(cx + 8.0f, bot, cx - 8.0f, bot, 1.0f, K_INK);
    a_seg(cx - 8.0f, bot, cx - 11.0f, top, 1.0f, K_INK);
    TXF(label, (int32_t)cx, 226, 0, K_FAINT, 1, 58);
    TXF(v, (int32_t)cx, 238, 1, na ? mixc(K_INK, K_PAPER, 0.55f) : K_INK, 1, 58);
}
static DAB43_CODE void glasses43(const uint16_t *ids)   /* (0.43) page_frame's: glasses42's, and POLY GLIDE's glass in
                                         * its place (K2: LOOP SPEED's id there is POLY GLIDE, the VOICES row's; LOOP
                                         * SPEED's own is K3), empty for glasses42 */
{
    uint16_t o[4];
    if (ids[1] != K_PGL) {
        glasses42(ids);
        return;
    }
    o[0] = ids[0];
    o[1] = K_NONE;
    o[2] = ids[2];
    o[3] = ids[3];
    glasses42(o);
    pgl_glass43(1);
}
static DAB43_CODE void tpar43(int t, int id, float v)   /* (0.43) ts_send's last: a track's sound's own value
                                         * (dabke_tpar, its tone as its instrument's, as 0.42 sent it), then the track's
                                         * POLY GLIDE, kept with the settings */
{
    dabke_tpar(t, id, v);
    dabke_poly_glide(t, (int)(set.x.rsv[1] >> (t & 7) & 1u));
}

/* ---- the pages' pictures ---- */
static const float ICX[4] = {37.0f, 90.0f, 150.0f, 203.0f};   /* the knobs' pictures' middles: over their glasses, the
                                          * outer two kept inside the frame */
static void knob_pics(const uint16_t *ids, float y, float h)   /* a row's four knobs' pictures (DABKE's own), ink and red */
{
    int k;
    for (k = 0; k < 4; k++) {
        float x0 = ICX[k] - 27.0f;
        int32_t a = ri(x0) + 2 < 12 ? 12 : ri(x0) + 2, b = ri(x0) + 52 > 228 ? 228 : ri(x0) + 52;   /* (a gap between
                                          * them, and from the frame) */
        if (ids[k] == K_NONE)
            continue;
        clip_set(a, ri(y), b - a, ri(h));
        icon(ids[k], x0, y, 54.0f, h, t_now);
        clip_all();
    }
}
static const char S41_LEAN[] DAB41_RO = "LEAN";
static DAB41_CODE void orn_pics41(const uint16_t *ids, float y, float h)   /* (0.41) the ORNAMENTS page's pictures: the
                                          * last of them ending at 212 (228 elsewhere, knob_pics), and its LEAN beside
                                          * them, where PRESSURE and PRESSURE SENS are: the lean on the keys now, a red
                                          * level, RAGA MEOW 0.47's (app.c pic_meend: on its EDIT page's rows with PRESSURE
                                          * and SENS), as it eases (the most leant track's) */
{
    uint16_t three[4];
    float x0 = ICX[3] - 27.0f;
    three[0] = ids[0]; three[1] = ids[1]; three[2] = ids[2]; three[3] = K_NONE;
    knob_pics(three, y, h);
    if (ids[3] != K_NONE) {
        clip_set(ri(x0) + 2, ri(y), 212 - (ri(x0) + 2), ri(h));
        icon(ids[3], x0, y, 54.0f, h, t_now);
        clip_all();
    }
    if (in_strip(60, 170)) {
        float lean = dabke_lean();
        lean = lean < 0.0f ? 0.0f : lean > 1.0f ? 1.0f : lean;   /* (fastmath.h's fm_clampf, written in: DAB41_INL) */
        TX(S41_LEAN, 222, 74, 0, K_INK, 1, 0);
        box(216, 80, 12, 80, K_GLASS);
        a_rim(216.0f, 80.0f, 12.0f, 80.0f, 1.0f, K_INK);
        box(217, 80 + (int32_t)(79.0f * (1.0f - lean)), 10, (int32_t)(79.0f * lean), K_RED);
    }
}
static DAB41_CODE void knob_pics41(const uint16_t *ids, float y, float h)   /* (0.41) pic_knobs' row of pictures:
                                          * knob_pics, or on the ORNAMENTS page (the page shown: pic_knobs draws ui.page's
                                          * here) the LEAN beside them */
{
    if (ui.page != PG_LFO) {
        knob_pics(ids, y, h);
        return;
    }
    orn_pics41(ids, y, h);
}
static void who_words(int pg, char *b)   /* whose the row shown is: "TRACK 3  SAZ" (the SOUND and ORNAMENTS pages: the sound
                                          * they change; the EDIT page's STEPS: the picked track); the RHYTHM page: its
                                          * rhythms and its tempo. A row of the whole instrument's (the arpeggio, the drone,
                                          * the settings, the scene): none */
{
    char n[40];
    int t = pg == PG_ENV || pg == PG_LFO ? ed_trk() : picked(), r = ui.row[pg];
    b[0] = 0;
    if ((pg == PG_ENV && r >= 4) || (pg == PG_LFO && r >= 2) || (pg == PG_EDIT && r != 0))
        return;
    if (pg == PG_GLO) {
        rhythm_name_copy(b, ui.r0);
        if (ui.r1 >= 0) {
            text_cat(b, " + ");
            rhythm_name_copy(n, ui.r1);
            text_cat(b, n);
        }
        text_cat(b, "  ");
        int_text(set.par[P_TEMPO], n);
        text_cat(b, n);
        text_cat(b, " BPM");
        return;
    }
    trk_name(t, b);
    text_cat(b, "  ");
    track_sound(t, n);
    text_cat(b, n);
}
static void pic_knobs(int pg)            /* a page of DABKE's knobs: whose it is, the row's four pictures, the row's name. In
                                          * step mode: the pictures smaller, the picked track's steps under them */
{
    uint16_t ids[4];
    char b[64], rn[48];
    int k;
    for (k = 0; k < 4; k++)
        ids[k] = (uint16_t)row_id(pg, ui.row[pg], k);
    if (ui.seq && set.track) {
        knob_pics(ids, 50.0f, 46.0f);
        steps_bottom();
        return;
    }
    if (in_strip(52, 70)) {
        who_words(pg, b);
        TXF(b, 120, 66, 1, K_INK, 1, 204);
    }
    knob_pics41(ids, 74.0f, 74.0f);          /* (0.41: on ORNAMENTS its LEAN too) */
    if (in_strip(158, 176))
        TXF(row_title(pg, ui.row[pg], rn), 120, 168, 0, K_FAINT, 1, 204);
}

/* the EFFECTS page: the hall (the delay and reverb, the wedding PA, the MASTER EQ, the background's rows), the tape, the
 * picked track (its sends, its tone) */
static void horn(int right, float pa, float drv)   /* the wedding PA: a horn up in a corner, its sound going out into
                                          * the hall as PA grows, rougher with DRIVE */
{
    float d = right ? -1.0f : 1.0f, x = right ? 226.0f : 14.0f, y = 60.0f;
    uint16_t c = pa > 0.0f ? K_INK : K_DIM;
    int k;
    a_seg(x + d * 3.0f, 50.0f, x + d * 3.0f, y - 4.0f, 1.5f, c);   /* (hung from above) */
    a_quad(x, y - 4.0f, x + d * 6.0f, y - 4.0f, x + d * 6.0f, y + 4.0f, x, y + 4.0f, c);
    a_quad(x + d * 6.0f, y - 2.0f, x + d * 20.0f, y - 8.0f, x + d * 20.0f, y + 8.0f, x + d * 6.0f, y + 2.0f, c);
    if (pa <= 0.0f)
        return;
    for (k = 0; k < 3; k++) {
        float f = fmodp(t_now * 1.2f + (float)k / 3.0f, 1.0f);
        a_arc(x + d * 20.0f, y, 4.0f + f * 28.0f, right ? 0.42f : -0.08f, right ? 0.58f : 0.08f, 1.2f + 1.6f * drv,
              mixc(K_PAPER, K_RED, (1.0f - f) * (0.25f + 0.75f * pa)));
    }
}
static void delay_words(char *b)         /* "300 MS  3 ECHOES" ("1/8": DELAY SYNC's), "NO DELAY" */
{
    char v[24];
    int reps = 1 + set.par[P_ECHOFB] / 15;
    b[0] = 0;
    if (!set.par[P_ECHO]) {
        text_cat(b, "NO DELAY");
        return;
    }
    if (set.ch[C_DSYNC])
        text_cat(b, N_DSYNC[set.ch[C_DSYNC] & 3]);
    else {
        par_text_at(P_ECHOTIME, set.par[P_ECHOTIME], v);
        text_cat(b, v);
    }
    text_cat(b, "  ");
    int_text(reps, v);
    text_cat(b, v);
    text_cat(b, reps == 1 ? " ECHO" : " ECHOES");
}
static void fx_space(void)               /* the reverb's kind drawn as RAGA MEOW draws it (a room, its ceiling flat; the
                                          * hall's arch; the temple's pointed roof), taller as its SIZE grows (0.23; up to
                                          * 0.22 the hall alone, taller as REVERB grew); him in it, his echoes as the delay
                                          * repeats him (smaller and fainter, as many as REPEATS gives, as far apart as
                                          * DELAY TIME), his ensemble beside him as CHORUS grows; the wedding PA's two horns */
{
    float size = (float)set.x.rv[1] * 0.01f, top = 118.0f + (1.0f - size) * 40.0f, ch = par_norm(P_CHORUS);
    float beat = t_now / 1.2f - fm_floorf(t_now / 1.2f), sp = 22.0f + par_norm(P_ECHOTIME) * 34.0f;
    int k, r = ui.row[PG_FX], reps = set.par[P_ECHO] ? 1 + set.par[P_ECHOFB] / 15 : 0;
    char b[64], v[16];
    if (set.x.rv[0] == DAB_RVB_ROOM) {   /* a room: low, its ceiling flat */
        float c = top - 30.0f;
        a_seg(30.0f, 176.0f, 30.0f, c, 3.0f, K_RED);
        a_seg(210.0f, 176.0f, 210.0f, c, 3.0f, K_RED);
        a_seg(30.0f, c, 210.0f, c, 3.0f, K_RED);
    } else if (set.x.rv[0] == DAB_RVB_TEMPLE) {   /* a temple: its roof pointed, a stone on top */
        a_seg(30.0f, 176.0f, 30.0f, top, 3.0f, K_RED);
        a_seg(210.0f, 176.0f, 210.0f, top, 3.0f, K_RED);
        a_seg(30.0f, top, 120.0f, top - 72.0f, 3.0f, K_RED);
        a_seg(210.0f, top, 120.0f, top - 72.0f, 3.0f, K_RED);
        a_seg(62.0f, top - 26.0f, 178.0f, top - 26.0f, 2.0f, K_RED);
        a_ell(120.0f, top - 77.0f, 4.0f, 4.0f, K_RED);
    } else {                             /* the hall's arch */
        a_seg(30.0f, 176.0f, 30.0f, top, 3.0f, K_RED);
        a_seg(210.0f, 176.0f, 210.0f, top, 3.0f, K_RED);
        a_arc(120.0f, top, 90.0f, 0.5f, 1.0f, 3.0f, K_RED);
    }
    horn(0, par_norm(P_PA), par_norm(P_DRIVE));
    horn(1, par_norm(P_PA), par_norm(P_DRIVE));
    if (ch > 0.0f) {                     /* his ensemble: two more singers, clearer as CHORUS grows */
        float sw = fm_sinf(t_now * FM_TWO_PI * 0.6f) * 2.5f;
        fig_fade = 0.75f - 0.55f * ch;
        fig(52.0f + sw, 104.0f, 0.62f, beat < 0.45f ? 1.0f : 0.2f);
        fig(90.0f - sw, 101.0f, 0.62f, beat > 0.1f && beat < 0.5f ? 1.0f : 0.2f);
        fig_fade = 0.0f;
    }
    small_fig(72.0f, 134.0f, 1.1f, beat < 0.4f ? 1.0f : 0.2f);
    for (k = 1; k <= reps && k <= 5; k++) {   /* his echoes: smaller and fainter */
        float x = 72.0f + (float)k * sp, s = 1.1f - (float)k * 0.15f;
        if (x > 188.0f || s < 0.3f)
            break;
        fig_fade = 0.18f * (float)k;
        fig(x, 134.0f - (float)k * 4.0f, s, 1.0f);
        fig_fade = 0.0f;
    }
    if (r == FX_RVB_ROW) {               /* (the REVERB row: its four) */
        b[0] = 0;
        text_cat(b, RV_NAME[set.x.rv[0] % DAB_NRVB]);
        text_cat(b, "  SIZE ");
        int_text(set.x.rv[1], v);
        text_cat(b, v);
        text_cat(b, "  DAMP ");
        int_text(set.x.rv[2], v);
        text_cat(b, v);
        text_cat(b, "  PRE ");
        int_text(set.x.rv[3], v);
        text_cat(b, v);
    } else if (r == FX_PA_ROW) {         /* (the WEDDING PA row: its four) */
        b[0] = 0;
        text_cat(b, "DRIVE ");
        int_text(set.par[P_DRIVE], v);
        text_cat(b, v);
        text_cat(b, "  CHORUS ");
        int_text(set.par[P_CHORUS], v);
        text_cat(b, v);
        text_cat(b, "  PA ");
        int_text(set.par[P_PA], v);
        text_cat(b, v);
    } else {
        delay_words(b);
        text_cat(b, "  REVERB ");
        int_text(set.par[P_REVERB], v);
        text_cat(b, v);
    }
    TX(b, 120, 172, 0, K_INK, 1, 200);
}
static void fx_tape(void)                /* the tape: two reels turning (WOBBLE makes them waver), its head glowing with
                                          * DRIVE, the old record's specks with TAPE AGE, its hiss, BRIGHTNESS a tilted line */
{
    float wow = par_norm(P_WOW), drv = par_norm(P_DRIVE), age = par_norm(P_AGE), hiss = par_norm(P_HISS);
    float br = par_norm(P_BRIGHT) - 1.0f, ph = t_now * 0.5f + wow * 0.06f * fm_sinf(t_now * 3.4f), px_ = 70.0f, py_ = 0.0f;
    uint16_t reel = mixc(K_WOOD2, K_PAPER, age * 0.45f);
    int k, i;
    char b[64], v[16];
    for (k = 0; k < 2; k++) {
        float x = k ? 170.0f : 70.0f;
        a_ell(x, 100.0f, 27.0f, 27.0f, K_INK);
        a_ell(x, 100.0f, 24.0f, 24.0f, reel);
        a_ell(x, 100.0f, 6.0f, 6.0f, K_CREAM);
        for (i = 0; i < 3; i++) {
            float a = (ph + (float)i / 3.0f) * FM_TWO_PI;
            a_ell(x + 14.0f * fm_cosf(a), 100.0f + 14.0f * fm_sinf(a), 4.5f, 4.5f, K_CREAM);
        }
    }
    for (i = 1; i <= 10; i++) {          /* the tape, between the reels, past the head: wavering with WOBBLE */
        float x = 70.0f + (float)i * 10.0f, y = wow * 3.0f * fm_sinf(t_now * 6.0f + (float)i * 0.9f);
        a_seg(px_, 127.0f + py_, x, 127.0f + y, 2.0f, K_INK);
        px_ = x;
        py_ = y;
    }
    box(110, 124, 20, 9, K_INK);
    if (drv > 0.0f) {                    /* DRIVE: the head glows */
        float fl = (6.0f + 16.0f * drv) * (1.0f + 0.15f * fm_sinf(t_now * 13.0f));
        a_tri(112.0f, 124.0f, 128.0f, 124.0f, 120.0f, 124.0f - fl, K_FLAME);
        a_tri(116.0f, 124.0f, 124.0f, 124.0f, 120.0f, 124.0f - fl * 0.55f, K_RED);
    }
    for (k = 0; k < (int)(40.0f * age); k++) {   /* TAPE AGE: the old record's specks, flickering */
        uint32_t h = (uint32_t)k * 2654435761u ^ (uint32_t)(t_now * 7.0f) * 40503u;
        a_ell(24.0f + (float)(h % 192u), 66.0f + (float)((h >> 8) % 100u), 0.9f, 0.9f, K_DIM);
    }
    for (k = 0; k < (int)(36.0f * hiss); k++) {   /* HISS: a fine noise along the tape */
        uint32_t h = (uint32_t)(k + 77) * 2246822519u ^ (uint32_t)(t_now * 11.0f) * 3266489917u;
        box(72 + (int32_t)(h % 96u), 121 + (int32_t)((h >> 9) % 13u), 1, 1, K_GR);
    }
    a_seg(40.0f, 152.0f + 8.0f * br, 200.0f, 152.0f - 8.0f * br, 2.0f, K_RED);   /* BRIGHTNESS: the highs lower as it goes down */
    TX("LOW", 40, 164, 0, mixc(K_INK, K_PAPER, 0.35f), 0, 0);
    TX("HIGH", 200, 164, 0, mixc(K_INK, K_PAPER, 0.35f), 2, 0);
    b[0] = 0;
    text_cat(b, "WOBBLE ");
    int_text(set.par[P_WOW], v);
    text_cat(b, v);
    text_cat(b, "  AGE ");
    int_text(set.par[P_AGE], v);
    text_cat(b, v);
    text_cat(b, "  HISS ");
    int_text(set.par[P_HISS], v);
    text_cat(b, v);
    TX(b, 120, 175, 0, K_INK, 1, 210);
}
static void fx_track(void)               /* the picked track, by name: its LEVEL a fader, its LOW, MID, HIGH and CUTOFF drawn
                                          * (how it sounds, low to high), its sends and DRIVE */
{
    int t = picked(), i, lv = par_eff(PART_PAR[t]);
    float flt = (float)set.par[P_FILTER + t] / 50.0f, bass = (float)set.par[P_LOWEQ + t] / 50.0f, px_ = 0.0f, py_ = 0.0f;
    float high = (float)set.par[P_HIGHEQ + t] / 50.0f, midq = (float)set.par[P_MIDEQ + t] / 50.0f;
    char b[64], n[32];
    trk_name(t, b);
    text_cat(b, " ");
    track_sound(t, n);
    text_cat(b, n);
    TXF(b, 120, 76, 3, K_INK, 1, 214);
    box(46, 104, 9, 50, K_GLASS);        /* its LEVEL */
    a_rim(46.0f, 104.0f, 9.0f, 50.0f, 1.0f, K_INK);
    if (lv > 0)
        box(47, 153 - lv * 48 / 100, 7, lv * 48 / 100, mute_eff(t) ? K_DIM : K_RED);
    box(82, 92, 132, 62, K_GLASS);       /* how it sounds: its CUTOFF (below 0 the highs close, above 0 the lows go), its
                                          * LOW and HIGH */
    a_rim(82.0f, 92.0f, 132.0f, 62.0f, 1.0f, K_INK);
    a_seg(84.0f, 123.0f, 212.0f, 123.0f, 1.0f, mixc(K_INK, K_PAPER, 0.7f));
    for (i = 0; i <= 32; i++) {          /* (20 Hz .. 20 kHz across, +-12 dB up and down) */
        float f = 20.0f * fm_exp2f((float)i * (9.97f / 32.0f)), db = 12.0f * bass / (1.0f + f * (1.0f / 250.0f)), x, y;
        db += 12.0f * high * f / (f + 3000.0f);
        {                                /* (its MID, 0.25: a wide bell at 1 kHz) */
            float o = fm_log2f(f * (1.0f / 1000.0f));
            db += 12.0f * midq / (1.0f + o * o * 0.5f);
        }
        if (flt < 0.0f) {                /* (the highs: closing from 20 kHz down to 30 Hz) */
            float r = f / (20000.0f * fm_exp2f(flt * 9.4f));
            db -= 3.0103f * fm_log2f(1.0f + r * r * r * r);
        } else if (flt > 0.0f) {         /* (the lows: going, up to 13 kHz) */
            float r = 20.0f * fm_exp2f(flt * 9.4f) / f;
            db -= 3.0103f * fm_log2f(1.0f + r * r * r * r);
        }
        x = 84.0f + (float)i * 4.0f;
        y = fm_clampf(123.0f - 2.3f * db, 94.0f, 152.0f);
        if (i)
            a_seg(px_, py_, x, y, 2.0f, K_RED);
        px_ = x;
        py_ = y;
    }
    TX("LOW", 86, 151, 0, mixc(K_INK, K_PAPER, 0.35f), 0, 0);
    TX("MID", 148, 151, 0, mixc(K_INK, K_PAPER, 0.35f), 1, 0);
    TX("HIGH", 210, 151, 0, mixc(K_INK, K_PAPER, 0.35f), 2, 0);
    b[0] = 0;                            /* its sends */
    text_cat(b, "DELAY ");
    int_text(set.par[P_SEND + t], n);
    text_cat(b, n);
    text_cat(b, "  REVERB ");
    int_text(set.par[P_RSEND + t], n);
    text_cat(b, n);
    text_cat(b, "  DRIVE ");
    int_text(set.par[P_TDRIVE + t], n);
    text_cat(b, n);
    TX(b, 120, 174, 0, K_INK, 1, 216);
}
static void fx_move(void)                /* (0.27) the MOVE row: the picked track, by name; where it stands, left to right
                                          * (PAN, a disc on the stage); its CHOP, two beats of its pulses, each down by
                                          * DEPTH on its second half (flat: none), a dot going along at the tempo */
{
    int t = picked(), pv = mv_get(t, MV_PAN), sp = mv_get(t, MV_SPEED), dp = mv_get(t, MV_DEPTH), i, np;
    float px = 40.0f + (float)(pv + 50) * 1.6f, top = 132.0f, lo = 132.0f + 22.0f * (float)dp * 0.01f, x0, pw, beat;
    char b[64], n[32];
    trk_name(t, b);
    text_cat(b, " ");
    track_sound(t, n);
    text_cat(b, n);
    TXF(b, 120, 76, 3, K_INK, 1, 214);
    a_seg(40.0f, 106.0f, 200.0f, 106.0f, 2.0f, mixc(K_INK, K_PAPER, 0.6f));   /* the stage, left to right */
    a_seg(120.0f, 100.0f, 120.0f, 112.0f, 1.0f, mixc(K_INK, K_PAPER, 0.6f));
    TX("L", 30, 110, 0, mixc(K_INK, K_PAPER, 0.35f), 1, 0);
    TX("R", 210, 110, 0, mixc(K_INK, K_PAPER, 0.35f), 1, 0);
    a_ell(px, 106.0f, 7.0f, 7.0f, pv ? K_RED : K_INK);
    np = 2 * (int)CHOP_PULSES[sp % DAB_CHOPS];   /* (two beats) */
    pw = 160.0f / (float)np;
    for (i = 0; i < np; i++) {               /* its pulses: up, then down by DEPTH */
        x0 = 40.0f + (float)i * pw;
        a_seg(x0, top, x0 + pw * 0.5f, top, 2.0f, dp ? K_RED : K_INK);
        if (dp) {
            a_seg(x0 + pw * 0.5f, top, x0 + pw * 0.5f, lo, 1.0f, K_RED);
            a_seg(x0 + pw * 0.5f, lo, x0 + pw, lo, 2.0f, K_RED);
            a_seg(x0 + pw, lo, x0 + pw, top, 1.0f, K_RED);
        } else
            a_seg(x0 + pw * 0.5f, top, x0 + pw, top, 2.0f, K_INK);
    }
    beat = t_now * (float)set.par[P_TEMPO] / 60.0f * 0.5f;   /* (the dot: two beats at the tempo) */
    beat -= fm_floorf(beat);
    a_ell(40.0f + beat * 160.0f, top - 6.0f, 2.5f, 2.5f, K_INK);
    b[0] = 0;                                /* its three, in words */
    text_cat(b, "PAN ");
    mv_value_words(MV_PAN, pv, n);
    text_cat(b, n);
    text_cat(b, "  CHOP ");
    mv_value_words(MV_SPEED, sp, n);
    text_cat(b, n);
    text_cat(b, "  DEPTH ");
    mv_value_words(MV_DEPTH, dp, n);
    text_cat(b, n);
    TX(b, 120, 174, 0, K_INK, 1, 216);
}
static void pic_fx(void)
{
    int r = ui.row[PG_FX];
    if (ui.seq && set.track)
        pic_knobs(PG_FX);
    else if (r == FX_MOVE_ROW && !ui.fx_bg)  /* (0.27) */
        fx_move();
    else if (r >= FX_TRK_ROW && r < FX_TRK_ROW + FX_TRK_N && !ui.fx_bg)
        fx_track();
    else if (r == FX_TAPE_ROW)
        fx_tape();
    else
        fx_space();
}
static void pic_mixer(void)              /* (the EDIT page's last row) the MIXER: the eight tracks and the background side by
                                          * side, each its LEVEL as a fader (red: heard; grey: silent, muted or another's
                                          * SOLO), how loud it is now beside it, its effects (FX: in; faint: out; "-":
                                          * none set), its MUTE and SOLO; the picked one red, its name on top */
{
    const dabke_status_t *s = dabke_status();
    char b[64], v[32];
    int i, t;
    b[0] = 0;
    if (ui.fx_bg) {
        text_cat(b, "BACKGROUND ");
        rhythm_name_copy(v, ui.r0);
        text_cat(b, v);
    } else {
        trk_name(picked(), b);
        text_cat(b, " ");
        track_sound(picked(), v);
        text_cat(b, v);
    }
    TXF(b, 120, 74, 1, K_INK, 1, 150);
    if (ui.solo)                         /* (a SOLO on somewhere: said up top, red) */
        TX("SOLO ON", 120, 62, 0, K_RED, 1, 0);
    if (!in_strip(78, 172))
        return;
    for (i = 0; i <= DAB_NTRK; i++) {
        int bg = i == DAB_NTRK, lvl, fx, has = 0, mute, solo = ui.solo >> i & 1u, silent, pk;
        float cx = 24.0f + (float)i * 24.0f, live = 0.0f, m;
        uint16_t faint = mixc(K_INK, K_PAPER, 0.6f), ink;
        if (bg) {                        /* the background: the rhythm's drums (every track with a drum sound) */
            lvl = set.par[P_DRUMS];
            fx = !set.x.bfx;
            for (t = 0; t < DAB_NTRK; t++)
                if (trk_drum(t)) {
                    has |= trk_fx_set(t);
                    live = fm_maxf(live, s->tlevel[t]);
                }
            mute = set.x.bmute;
            silent = mute || (ui.solo && !(ui.solo >> 8 & 1u)) || !s->running;
            pk = ui.fx_bg;
        } else {
            lvl = set.par[PART_PAR[i]];
            fx = !(set.x.tfx >> i & 1u);
            has = trk_fx_set(i);
            mute = set.mute >> i & 1u;
            silent = mute_eff(i);
            pk = !ui.fx_bg && i == picked();
            live = s->tlevel[i];
        }
        ink = pk ? K_RED : K_INK;
        if (bg)
            TX("BG", (int32_t)cx, 88, 0, ink, 1, 0);
        else {
            v[0] = (char)('1' + i);
            v[1] = 0;
            TX(v, (int32_t)cx, 88, 0, ink, 1, 0);
        }
        box((int32_t)cx - 7, 92, 9, 50, K_GLASS);   /* its LEVEL: a fader */
        a_rim(cx - 7.0f, 92.0f, 9.0f, 50.0f, pk ? 2.0f : 1.0f, ink);
        {
            int32_t h = (int32_t)(48.0f * (float)lvl * 0.01f);
            if (h > 0)
                box((int32_t)cx - 6, 141 - h, 7, h, silent ? K_DIM : K_RED);
        }
        m = live > 1e-5f ? (6.0206f * fm_log2f(live) + 48.0f) * (1.0f / 48.0f) : 0.0f;   /* (how loud now: -48 dB .. 0) */
        m = m < 0.0f ? 0.0f : m > 1.0f ? 1.0f : m;
        if (m > 0.0f && !silent)
            box((int32_t)cx + 4, 142 - (int32_t)(50.0f * m), 3, (int32_t)(50.0f * m), K_TEAL);
        TX(has ? "FX" : "-", (int32_t)cx, 153, 0, has && fx ? K_INK : faint, 1, 0);
        if (mute) {                      /* M: a dark box; S: a red one */
            box((int32_t)cx - 11, 157, 10, 11, K_INK);
            TX("M", (int32_t)cx - 6, 166, 0, K_PAPER, 1, 0);
        } else
            TX("M", (int32_t)cx - 6, 166, 0, faint, 1, 0);
        if (solo) {
            box((int32_t)cx + 1, 157, 10, 11, K_RED);
            TX("S", (int32_t)cx + 6, 166, 0, K_PAPER, 1, 0);
        } else
            TX("S", (int32_t)cx + 6, 166, 0, faint, 1, 0);
    }
}
static void an_foot(char *b)             /* the ANSWER picture's last line: "CHANCE 100 %  ATTACK 5 MS" (0.37: RAGA MEOW
                                          * 0.44's word; up to 0.36 REVERSES, though K4 was the answer's ATTACK from
                                          * 0.35) */
{
    char v[32];
    b[0] = 0;
    text_cat(b, "CHANCE ");
    an_value_words(A_CHANCE, an_get(A_CHANCE), v);
    text_cat(b, v);
    text_cat(b, "  ATTACK ");
    an_value_words(A_REV, an_get(A_REV), v);
    text_cat(b, v);
}
static void pic_answer(void)             /* (0.28: the EDIT page's ANSWER rows, RAGA MEOW 0.29's) the cloud: the core (the
                                          * picked track) in the middle, its three answer voices where they sound in the
                                          * field (left, a little right of the centre, right), each its instrument, lit red
                                          * while it sounds; what ANSWER is set to under them */
{
    static const int16_t X[DAB_NANS] = {46, 136, 194};
    const dabke_status_t *s = dabke_status();
    char b[64], v[32];
    int i, on = an_get(A_ON), t = picked();
    b[0] = 0;
    text_cat(b, "ANSWER ");
    text_cat(b, N_ANSWER[on % 3]);
    if (on == DAB_ANS_ARP) {
        text_cat(b, " ");
        text_cat(b, N_ARPR[an_get(A_RATE) % 6]);
    }
    TXF(b, 120, 74, 1, K_INK, 1, 210);
    trk_name(t, b);
    if (trk_drum(t))                         /* (a drum sound: its keys hit drums, no note to answer) */
        text_cat(b, ": A DRUM SOUND, NO ANSWERS");
    else {
        text_cat(b, " ");
        track_sound(t, v);
        text_cat(b, v);
    }
    TXF(b, 120, 94, 0, mixc(K_INK, K_PAPER, 0.35f), 1, 200);
    if (!in_strip(100, 176))
        return;
    a_seg(30.0f, 128.0f, 210.0f, 128.0f, 1.0f, mixc(K_INK, K_PAPER, 0.7f));   /* (the field, left to right) */
    disc(120.0f, 128.0f, 4.0f, K_INK);       /* (the core, in the middle) */
    for (i = 0; i < DAB_NANS; i++) {
        int lit = on && (s->cloud >> i & 1u);
        disc((float)X[i], 118.0f, lit ? 9.0f : 7.0f, lit ? K_RED : K_INK);
        if (!lit)
            disc((float)X[i], 118.0f, 5.5f, K_PAPER);
        an_sound_name(an_sound(i), v);
        TXF(v, X[i], 146, 0, on ? K_INK : mixc(K_INK, K_PAPER, 0.5f), 1, 66);
    }
    an_foot(b);
    TX(b, 120, 172, 0, K_INK, 1, 216);
}
static void page_frame(int pg)           /* a page: RAGA MEOW's label, its name on the ribbon, a dot a row, its picture, the
                                          * row's four glasses */
{
    uint16_t ids[4];
    int n = PAGE_ROWS[pg], k;
    label_frame(18.0f, 164.0f);
    top_line(0);
    banner(PAGE_TITLE[pg], 120.0f, 26.0f, ribbon_w(n), 2);
    if (in_strip(30, 42))
        row_dots(n, ui.row[pg], dots_x(n), 36.0f);
    if (pg == PG_SEL)
        pic_maqam();
    else if (pg == PG_FX)
        pic_fx();
    else if (pg == PG_EDIT && ui.row[pg] == MIX_ROW)
        pic_mixer();
    else if (pg == PG_EDIT && ui.row[pg] >= ANS_ROW)   /* (0.28: its ANSWER rows) */
        pic_answer();
    else
        pic_knobs(pg);
    for (k = 0; k < 4; k++)
        ids[k] = (uint16_t)row_id(pg, ui.row[pg], k);
    glasses43(ids);                          /* (0.41: PRESSURE SENS's too; 0.42: LOOP SPEED's; 0.43: POLY GLIDE's) */
}

/* ARP held: the arpeggio's panel over any page, as a page: ARP on its ribbon, its two rows as dots, both rows' pictures
 * (the other row faint), on or off; the row the knobs turn now on the glasses */
static void arp_page(void)
{
    int r, k;
    label_frame(18.0f, 164.0f);
    top_line(0);
    banner("ARP", 120.0f, 26.0f, 120.0f, 2);
    if (in_strip(30, 42))
        row_dots(2, ui.arp_row & 1u, dots_x(2), 36.0f);
    for (r = 0; r < 2; r++) {
        int act = r == (int)(ui.arp_row & 1u);
        float y = 50.0f + (float)r * 58.0f;
        if (!act)
            inks(0.62f);
        knob_pics(ARP_ROW[r], y, 40.0f);
        if (in_strip((int32_t)y + 40, (int32_t)y + 54))
            for (k = 0; k < 4; k++) {    /* (their names: "ORDER", not "ARP ORDER") */
                char b[40];
                const char *label = "";
                knob_value(ARP_ROW[r][k], b, &label);
                if (label[0] == 'A' && label[1] == 'R' && label[2] == 'P' && label[3] == ' ')
                    label += 4;
                TXF(label, (int32_t)ICX[k], (int32_t)y + 51, 0, act ? K_FAINT : mixc(K_FAINT, K_PAPER, 0.62f), 1, 54);
            }
        if (!act)
            inks(0.0f);
    }
    TX(set.arp ? "ARP IS ON.  SEL: THE OTHER FOUR" : "ARP IS OFF: TAP ARP.  SEL: THE OTHER FOUR", 120, 174, 0, K_INK, 1, 214);
    glasses(ARP_ROW[ui.arp_row & 1u], 1);
}

static void body(void)
{
    paper();
    if (ui.fresh)
        fresh_page();
    else if (arp_panel_up())
        arp_page();
    else if (ui.save)
        keep_page();
    else if (ui.page == PG_HOME)
        home_page();
    else
        page_frame(ui.page);
}

static void strip(int32_t y0, int32_t h)     /* rows y0 .. y0 + h - 1 drawn and sent (144 at most) */
{
    cv_begin(240, (uint32_t)h, K_PAPER);
    cv_oy = -y0;
    reg_y0 = y0;
    reg_y1 = y0 + h;
    clip_all();
    inks(0.0f);
    paper_on = 1;
    body();
    cv_oy = 0;
    cv_blit(0, (uint32_t)y0);
}

/* what the engine shows that the static parts draw: a change is a redraw */
static void engine_watch(void)
{
    const dabke_status_t *s = dabke_status();
    uint32_t sig;
    int k;
    dabke_load((int)plat_cpu_pct());
    if (s->beat_count != ui.beat_count) {
        ui.beat_count = s->beat_count;
        ui.beat_at = ms_now;
    }
    if (s->bar != ui.bar_seen) {
        ui.bar_seen = s->bar;
        if (s->bar && s->bar % 8u == 0u)
            ui.fill_at = ms_now;             /* (every eighth bar: confetti) */
    }
    if (s->in_fill)
        ui.fill_at = ms_now;
    for (k = 0; k < DAB_NDRUM; k++)
        if (s->hits[k] != ui.hits_seen[k]) {
            ui.hits_seen[k] = s->hits[k];
            ui.hit_at[k] = ms_now;
        }
    if (s->notes != ui.notes_seen)
        ui.notes_seen = s->notes;
    sig = (uint32_t)s->running | (uint32_t)(s->rec_track + 1) << 1 | (uint32_t)s->rec_waiting << 5 |
          (uint32_t)(s->left_root + 1) << 6 | (uint32_t)s->overdub << 10 | (uint32_t)(s->frozen != 0) << 11 |
          (uint32_t)(s->rec_track >= 0 ? s->trk_bars[s->rec_track] & 15u : 0u) << 12 | (uint32_t)s->dedit << 16 |
          (uint32_t)loops_mask() << 24;
    if (sig != ui.sig) {
        ui.sig = sig;
        ui.ver++;
    }
    {                                        /* the locks holding their knobs now: the pages show their values */
        uint32_t h = 0;
        for (k = 0; k < DAB_NLKS; k++)
            h = h * 31u + s->lk_at[k];
        if (h != ui.lk_sig) {
            ui.lk_sig = h;
            ui.ver++;
        }
    }
    if (sig != ui.sig || s->loop_off != ui.loop_off_seen || s->frozen != ui.frz_drawn) {
        ui.loop_off_seen = s->loop_off;
        ui.frz_drawn = s->frozen;
        ui.ver++;
    }
    if (ui.seq_say && dabke_idle()) {        /* SEQ's tap, let go: what it did, once the engine has it */
        ui.seq_say = 0;
        loop_say42(ui.seq_trk, loop_state(ui.seq_trk));   /* (0.42: loop_say42, a layer's and beats' words) */
    } else if (ui.rec_was >= 0 && s->rec_track < 0 && !ui.seq_down && dabke_idle()) {   /* a take that closed by itself
                                              * (its longest, the rhythm's end): what it kept */
        loop_say42(ui.rec_was, loop_state(ui.rec_was));
    }
    ui.rec_was = s->rec_track;
    if (s->frozen != ui.frz_seen && dabke_idle()) {   /* a frozen track let go another way (its last held note's key, its
                                              * sound now a drum's): said */
        uint8_t lost = (uint8_t)(ui.frz_seen & ~s->frozen);
        int t;
        for (t = 0; t < DAB_NTRK; t++)
            if (lost >> t & 1u)
                trk_words(t, " LET GO");
        ui.frz_seen = s->frozen;
        ui.ver++;
    }
    if (s->full != ui.full_seen) {           /* a note that found no room (128 a track, 512 in all) */
        ui.full_seen = s->full;
        say("NO ROOM FOR MORE NOTES");
    }
    if (s->loop_ver != ui.loop_ver && s->rec_track < 0 && dabke_idle()) {   /* the loops' notes changed: kept with the
                                                             * settings (0.25: once the audio side has taken all that was
                                                             * sent: a start's or a jam's loops, never a state on the way
                                                             * there) (saved
                                                             * when quiet), track after track in the pool; a track
                                                             * recording: once it has ended */
        uint32_t v = s->loop_ver;
        int t, a = 0, ch = 0, ch2 = 0;
        for (t = 0; t < DAB_NTRK; t++) {
            int n = s->trk_n[t] > DAB_LOOP_N ? DAB_LOOP_N : s->trk_n[t], nt = s->trk_takes[t] > DAB_TAKES ? DAB_TAKES
                                                                                                          : s->trk_takes[t];
            if (!s->trk_len[t])
                n = nt = 0;
            if (a + n > DAB_LOOP_N * 4)
                n = DAB_LOOP_N * 4 - a;
            if (n != set.lp[t].n || (n ? s->trk_len[t] : 0) != set.lp[t].len || (n ? s->trk_bars[t] : 0) != set.lp[t].bars ||
                nt != set.lp[t].takes || memcmp(set.lp[t].take, s->trk_take[t], (uint32_t)nt))
                ch = 1;
            set.lp[t].n = (uint16_t)n;
            set.lp[t].len = n ? s->trk_len[t] : 0;
            set.lp[t].bars = n ? s->trk_bars[t] : 0;
            set.lp[t].takes = (uint8_t)nt;
            memcpy(set.lp[t].take, s->trk_take[t], (uint32_t)nt);
            if (n && memcmp(&set.pool[a], s->trk_ev[t], (uint32_t)n * 4u)) {   /* (track after track: the later ones
                                                                                * are written again too) */
                memcpy(&set.pool[a], s->trk_ev[t], (uint32_t)n * 4u);
                ch = 1;
            }
            if (sq.played[t] != (n ? s->trk_played[t] : 0)) {   /* (its length as it was played: the sequencer's part) */
                sq.played[t] = n ? s->trk_played[t] : 0;
                ch2 = 1;
            }
            a += n;
        }
        if (v == s->loop_ver) {              /* (not changed while it was copied: else again next frame) */
            ui.loop_ver = v;
            if (ch)
                changed();
            if (ch2)
                sq_changed();
            ui.ver++;
        }
    }
    if (s->steps_ver != ui.steps_ver && dabke_idle()) {   /* the tracks' own steps and lengths (0.25: once the audio side
                                              * has taken all that was sent): steps 1 to 16 with the settings, the
                                              * rest with the sequencer's part */
        int t, j, k, ch = s->dedit != set.dedit, ch2 = s->two != sq.two;
        ui.steps_ver = s->steps_ver;
        for (t = 0; t < DAB_NTRK; t++) {
            int dn = s->dedit >> t & 1u ? s->tn[t] : 0;
            for (j = 0; j < DAB_TLANE; j++)
                for (k = 0; k < DAB_STEPS / 4; k++) {
                    if (set.tp[t][j][k] != s->tpat[t][j][k]) {
                        set.tp[t][j][k] = s->tpat[t][j][k];
                        ch = 1;
                    }
                    if (sq.tp2[t][j][k] != s->tpat[t][j][k + DAB_STEPS / 4]) {
                        sq.tp2[t][j][k] = s->tpat[t][j][k + DAB_STEPS / 4];
                        ch2 = 1;
                    }
                }
            if (sq.dn[t] != dn) {
                sq.dn[t] = (uint8_t)dn;
                ch2 = 1;
            }
        }
        set.dedit = s->dedit;
        sq.two = s->two;
        if (ch)
            changed();
        if (ch2)
            sq_changed();
        ui.ver++;
    }
}

static void speak(void)                  /* a screen reader that starts listening (or asks) hears the whole page, in RAGA
                                          * MEOW's shape: "DABKE. EFFECTS. TRACK 3, SAZ, FROZEN. MAQAM BAYATI ON D.
                                          * RHYTHM MAQSUM, TEMPO 120. TRACK 3 SENDS: DELAY SEND 30, REVERB SEND 30, ..." */
{
    char t[360], b[48], rn[48];
    int k;
    if (ann_on() && ann_where()) {
        int pg = ui.page, lp = loop_state(picked());
        t[0] = 0;
        text_cat(t, APP_NAME ". ");
        text_cat(t, ui.save ? "KEEP THE JAM" : arp_panel_up() ? "ARPEGGIO" : ui.seq && pg == PG_HOME ? "STEPS" : PAGE_TITLE[pg]);
        if (!ui.save && !arp_panel_up() && (pg == PG_ENV || pg == PG_LFO)) {   /* (whose sound they show, the picked
                                              * track's: "SOUND: TRACK 3") */
            text_cat(t, ": ");
            trk_name(ed_trk(), b);
            text_cat(t, b);
        }
        text_cat(t, ". ");
        trk_name(picked(), b);
        text_cat(t, b);
        text_cat(t, ", ");
        track_sound(picked(), b);
        text_cat(t, b);
        if (trk_frozen(picked()))
            text_cat(t, ", FROZEN");
        if (lp != LP_EMPTY) {
            static const char *const L[4] = {"", ", LOOP RECORDING", ", LOOP PLAYING", ", LOOP STOPPED"};
            text_cat(t, L[lp & 3]);
        }
        if (ui.mix_lvl < 100) {              /* (the MIDImix's master down) */
            text_cat(t, ", MIDIMIX MASTER ");
            int_text(ui.mix_lvl, b);
            text_cat(t, b);
        }
        text_cat(t, ". MAQAM ");
        maqam_name(b, 2);
        text_cat(t, b);
        text_cat(t, ". RHYTHM ");
        text_cat(t, set.rhy[0]);
        text_cat(t, ", TEMPO ");
        int_text(set.par[P_TEMPO], b);
        text_cat(t, b);
        text_cat(t, ". ");
        if (ui.save) {
            jam_label(ui.slot, b);
            text_cat(t, b);
            text_cat(t, ".");
        } else if (!arp_panel_up()) {
            int last = 3;
            text_cat(t, row_title(pg, ui.row[pg], rn));
            text_cat(t, ": ");
            while (last > 0 && kctl(last) == K_NONE)   /* (0.27: a row whose last knob is none, MOVE's and the MASTER
                                              * EQ's, ends on its last word too) */
                last--;
            for (k = 0; k < 4; k++) {
                const char *label = "";
                int id = kctl(k);
                if (id == K_NONE)
                    continue;
                knob_value43(id, b, &label);   /* (0.42: LOOP SPEED's too; 0.43: POLY GLIDE's) */
                text_cat(t, label);
                text_cat(t, " ");
                text_cat(t, b);
                text_cat(t, k < last ? ", " : ".");
            }
        }
        ann_say(t, 0, ANN_NOW);
        {                                    /* (0.25, COMBO 0.31's) asked (tools/fm1_remote.py screen): the load after the
                                              * page, a message of its own, for the checks: the processor's load, the
                                              * budget, what sounds, the notes, the notes let go, the cores (1: one, as a
                                              * fallback leaves it), the second core's jobs and doubts, the late renders;
                                              * the second core's busy share and the first's wait at the join (% of a
                                              * render's time, measured); the plan for each core (units) */
            const dabke_status_t *o = dabke_status();
            static const char *const W[16] = {"LOAD ", " BUDGET ", " COST ", " VOICES ", " DROPPED ", " CORES ", " JOBS ",
                                              " DOUBTS ", " LATE ", " LOAD2 ", " WAIT ", " COST1 ", " COST2 ", " CLOUD ",
                                              " CLOUD PLAYED ", " CLOUD DROPPED "};   /* (0.28: ANSWER's notes sounding (in
                                              * VOICES), its notes not played or let go for his (never in DROPPED: his
                                              * alone); 0.29: its notes played, beside them) */
            int32_t n[16];
            uint32_t jb, hr, tr;
            dabke_cpu2_said(&jb, &hr, &tr);
            n[0] = o->load; n[1] = o->budget; n[2] = o->cost; n[3] = o->voices; n[4] = (int32_t)o->shed;
            n[5] = o->cores; n[6] = (int32_t)jb; n[7] = (int32_t)tr; n[8] = (int32_t)plat_xruns();
            n[9] = o->load2; n[10] = o->wait1; n[11] = o->cost1; n[12] = o->cost2;
            n[13] = o->an_voices; n[14] = (int32_t)o->answers; n[15] = (int32_t)o->an_drop;
            t[0] = 0;
            for (k = 0; k < 16; k++) {
                text_cat(t, W[k]);
                int_text(n[k], b);
                text_cat(t, b);
            }
            ann_say(t, 0, 0);
        }
        {                                    /* (0.40) and DROPPED split by what each note was when let go (dabke.c
                                              * shed_count, the host tests' shed_* since 0.39), a message of its own, only
                                              * when asked: a released note's tail, a key held, an arpeggio's note, a latched
                                              * arpeggio's, a note REC holds, a loop's, a part's (the backing's, the bass
                                              * line's, the drone line's), a note that never started (no room); then the
                                              * blocks whose drums the second core made */
            static const char *const W[9] = {"SHED TAIL ", " KEY ", " ARP ", " LATCHED ", " FROZEN ", " LOOP ", " PART ",
                                             " NOSTART ", " DRUMS2 "};
            uint32_t o[8];
            dabke_shed_split(o);
            t[0] = 0;
            for (k = 0; k < 9; k++) {
                text_cat(t, W[k]);
                int_text(k < 8 ? (int32_t)o[k] : (int32_t)dabke_drums_late(), b);
                text_cat(t, b);
            }
            ann_say(t, 0, 0);
        }
    }
    ann_tick(plat_ms());
}

void app_ui_init(void)
{
    if (boot_ui) {                       /* the first screen after a start (on the FM-1 the panel is read by now; not
                                          * so in app_init): SAVE held, the START FRESH page. The SAVE held is not a
                                          * press there: let go and pressed again, it is */
        boot_ui = 0;
        if (plat_buttons() >> B_SAVE & 1u) {
            ui.fresh = 1;
            ui.btn = plat_buttons();
        }
    }
    lcd_fill(0, 0, 240, 240, K_PAPER);
    ui.ver++;
    ui.drawn_ver = ui.ver - 1u;
}

static void fresh_frame(void)            /* the START FRESH page's frame: its buttons, its words, its picture */
{
    input();
    if (!ui.fresh)
        return;
    if (ann_on() && ann_where())
        ann_say(APP_NAME ". START FRESH. " FRESH_WORDS ". SAVE STARTS FRESH. HOME KEEPS EVERYTHING.", 0, ANN_NOW);
    ann_tick(plat_ms());
    if (ui.msg_until && ms_now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.ver++;
    }
    if (ui.ver != ui.drawn_ver && ms_now - ui.full_at >= 50u) {
        ui.drawn_ver = ui.ver;
        ui.full_at = ms_now;
        strip(0, 120);
        strip(120, 120);
    }
}

DAB46_CODE void frame46(void);           /* (0.46: batt46.h, the file's end) */
void app_frame(void)
{
    const dabke_status_t *s;
    int full, anim, home, k;
    ms_now = plat_ms();
    t_now = (float)(ms_now % 3600000u) * 0.001f;
    if (ui.fresh) {
        fresh_frame();
        return;
    }
    seq_masks();
    input();
    if (ui.pick_at && ms_now - ui.pick_at >= 600u) {   /* the track picked last: one that stayed picked */
        ui.pick_at = 0;
        if (set.track)
            ui.last_trk = set.track;
    }
    usb_watch();
    ((void)engine_watch, frame46)();         /* (0.46: engine_watch, then the battery's number) */
    if (ui.an_feed && dabke_idle()) {        /* (0.28) ANSWER to the audio side, push_all's taken */
        ui.an_feed = 0;
        an_send();
    }
    if (ui.lk_feed < DAB_NLOCK) {            /* the kept locks to the audio side, each in its place: a few a frame */
        int n = 0;
        for (; ui.lk_feed < DAB_NLOCK && n < 16; ui.lk_feed++)
            if (sq.lock[ui.lk_feed]) {
                dabke_lock(ui.lk_feed, sq.lock[ui.lk_feed], lk_unit(DAB_LK_ID(sq.lock[ui.lk_feed])));
                n++;
            }
    }
    mix_leds();
    speak();
    s = dabke_status();
    ui.level += (s->level - ui.level) * (s->level > ui.level ? 0.5f : 0.1f);
    ui.lead += (s->lead - ui.lead) * (s->lead > ui.lead ? 0.5f : 0.15f);
    if (ui.msg_until && ms_now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.ver++;
    }
    /* a few seconds after the last change, and only when everything is silent, as RAGA MEOW's all_silent: a save
     * erases a flash sector with the interrupts off, which stops the sound for that long (14 ms on the owner's unit).
     * No key down, the rhythm stopped, nothing recording, no note sounding or frozen, the output's tail died away
     * (0.0005, some -66 dB, measured without the tape's HISS, which never stops) and nothing waiting for the audio
     * side. Up to 0.21 a quiet moment was enough (0.02, some
     * -34 dB, still heard) and frozen notes were saved over after a minute: a click in what sounded (the owner, 11-25:
     * "it's glitching ... when I turn filter or I turn pitch"). Changes made while frozen notes play wait for them to
     * stop; an update saves first anyway (app_update_save) */
    if ((set_dirty || sq_dirty) && ms_now - set_changed_at >= (set_dirty > 1 || sq_dirty > 1 ? 60000u : LAZY_SAVE_MS) &&
        !s->running && s->rec_track < 0 && !ui.keys && !s->held_n && !s->voices && s->music < QUIET_LVL && dabke_idle())
        save_settings();
    if (arp_panel_up() != ui.arp_shown) {    /* (the arpeggio's panel up or down: everything again) */
        ui.arp_shown = (uint8_t)arp_panel_up();
        ui.ver++;
    }
    {                                        /* (EDIT held or let go on the maqam page: its hint says what the keys do) */
        static uint8_t edit_shown;
        if (ui.page == PG_SEL && ui.edit_held != edit_shown)
            ui.ver++;
        edit_shown = ui.edit_held;
    }
    /* a whole redraw is 115 KB to the screen, about 21 ms the main loop waits for: twenty a second at most, in two
     * strips (the canvas holds 144 rows). Between them only what moves: the home page's scene 25 times a second, its
     * list's lines when they move (their bars, how loud each track plays: those lines alone, LIST_MS apart at least)
     * and its metronome; a page's picture 15 times a second (as RAGA MEOW's); the step view's row of steps when the
     * step playing moves */
    home = ui.page == PG_HOME && !ui.save && !arp_panel_up();
    full = ui.ver != ui.drawn_ver && ms_now - ui.full_at >= 50u;
    anim = ms_now - ui.anim_at >= (home && !ui.seq ? 40u : 66u);
    if (full) {
        ui.drawn_ver = ui.ver;
        ui.full_at = ms_now;
        ui.anim_at = ms_now;
        ui.head_sig = panel_head_sig();
        for (k = 0; k < 4; k++)
            ui.list_sig[k] = list_sig(k);
        ui.seq_sig = seq_sig();
        strip(0, 120);
        strip(120, 120);
        return;
    }
    if (home && ui.seq) {                    /* the step view: the step playing (a lock that holds a knob now: a whole
                                              * redraw, engine_watch) */
        uint32_t ss = seq_sig();
        if (ss != ui.seq_sig) {
            ui.seq_sig = ss;
            strip(SQ_ROW_Y - 2, SQ_ROW_H + 8);
        }
    } else if (home) {
        uint32_t hs = panel_head_sig();
        if (ms_now - ui.list_at >= LIST_MS) {   /* the tracks' list: the lines whose bar or word moved, at once (up to 0.36
                                              * the lanes, all of them, when a step moved) */
            int r0 = -1, r1 = -1;
            for (k = 0; k < 4; k++) {
                uint32_t ls = list_sig(k);
                if (ls != ui.list_sig[k]) {
                    ui.list_sig[k] = ls;
                    r0 = r0 < 0 ? k : r0;
                    r1 = k;
                }
            }
            if (r0 >= 0) {
                ui.list_at = ms_now;
                strip(HM_LIST_Y + r0 * 12, (r1 - r0 + 1) * 12);
            }
        }
        if (hs != ui.head_sig) {             /* the metronome */
            ui.head_sig = hs;
            strip(HM_FOOT_Y - 6, 13);
        }
        if (anim) {                          /* the scene, every time */
            ui.anim_at = ms_now;
            strip(HM_SCENE_Y, 112);
        }
    } else if (!ui.save && (arp_panel_up() || ui.page != PG_SEL)) {
        if (anim) {                          /* a page's picture (and in step mode its row of steps) */
            ui.anim_at = ms_now;
            strip(44, 140);
        }
    }
}

/* an update starts (the platform, right after app_panic, the interrupts on): what is not saved yet is saved now,
 * whatever was playing (the frame saves only a few seconds after a change, in a quiet moment), so this work is there
 * when DABKE is put back. The engine's panic ends a recording as REC does (dabke.c trk_runs, trk_stop) and stops the
 * sound; once it has taken that (its next block, 100 ms at most) its loops and steps are copied as a frame copies
 * them, and the settings and the sequencer's part saved if they changed (a failed save tried once more). Nothing
 * changed: nothing written. An update that installs nothing: the app goes on from here, saving as before */
void app_update_save(void)
{
#ifdef PLAT_HOST
    static int32_t lr[2u * APP_BLOCK];       /* (the simulator renders nothing in its "update": the blocks are run here) */
    int k;
    for (k = 0; k < 4 && !dabke_idle(); k++)
        app_render(lr, APP_BLOCK, 0);
#else
    uint32_t t0 = plat_ms();
    while (!dabke_idle() && plat_ms() - t0 < 100u)
        ;                                    /* (the audio interrupt takes the engine's messages) */
#endif
    ms_now = plat_ms();
    engine_watch();                          /* (the engine not done in time: a track still recording stays as it was kept) */
    if ((set_dirty || sq_dirty) && save_settings() != 0)
        save_settings();
}

/* backup and restore over USB (0.25, fm1.toml backup = true: the platform's device/backup.c; base/tools/fm1_backup.py
 * --magic DKBK), as DRIFT's: the session, L and the places. No restore while the rhythm runs (STOP FIRST); a backup
 * streams what is saved, what is not saved yet saved first, and nothing is saved while it streams */
int app_backup_playing(void) { return dabke_status()->running != 0; }
void app_backup_flush(void)
{
    if (set_dirty || sq_dirty) {
        uint8_t h = backup_hold;
        backup_hold = 0;
        save_settings();
        backup_hold = h;
    }
}
void app_backup_hold(int on) { backup_hold = (uint8_t)(on != 0); }
void app_backup_restored(void)           /* everything from the flash again, as at a start (the sound silent meanwhile) */
{
    uint32_t btn = ui.btn, keys = ui.keys;
    hush = 1;
    ram_forget();
    app_init();
    boot_ui = 0;
    ui.btn = btn;
    ui.keys = keys;
    app_ui_init();
    hush = 0;
}

/* ------------------------------------------------------------- host checks --- */
#ifdef PLAT_HOST
static int host_pitch_x10(void);
static int host_tone(int cents);
/* everything that is kept, as the settings, the sequencer's part and the engine have it now, in one number: the same
 * before and after a power cycle, if all of it was saved and came back */
static int bt46_host;                    /* (0.46) the battery's reading, "batt N" (0: none, so no number in any other script) */
static int bt46_now(void);
static uint32_t host_hash_kept;
static uint32_t host_hash_of(int part)   /* part 0: all of it; 1 the settings, 2 the sequencer's part, 3 the engine's
                                          * tracks (their loops, sounds and steps) */
{
    const dabke_status_t *s = dabke_status();
    uint32_t h = 2166136261u;
    const uint8_t *p;
    uint32_t i;
    int t, j;
#define HB(ptr, n) for (p = (const uint8_t *)(ptr), i = 0; i < (uint32_t)(n); i++) h = (h ^ p[i]) * 16777619u
    if (part == 0 || part == 1)
        HB(&set, sizeof set);
    if (part == 0 || part == 2) {
        HB(&sq, sizeof sq);
        HB(&mvs, sizeof mvs);            /* (0.27: MOVE, in the sequencer's object) */
    }
    if (part == 1 || part == 2)
        return h;
    for (t = 0; t < DAB_NTRK; t++) {
        HB(&s->trk_len[t], 2); HB(&s->trk_n[t], 2); HB(&s->trk_takes[t], 1); HB(&s->trk_bars[t], 1); HB(&s->trk_played[t], 2);
        HB(s->trk_take[t], s->trk_takes[t]);
        HB(s->trk_ev[t], 4u * s->trk_n[t]);
        HB(&s->tfam[t], 1); HB(&s->tidx[t], 1); HB(&s->tn[t], 1);
        for (j = 0; j < DAB_TLANE; j++)
            HB(s->tpat[t][j], DAB_TPAT);
    }
    HB(&s->dedit, 1); HB(&s->two, 1);
#undef HB
    return h;
}
static uint32_t host_hash(void) { return host_hash_of(0); }
/* everything a start makes, in one number: host_hash's (the settings, the sequencer's part, the engine's tracks) and
 * the kept sounds, the engine's knobs, each track's own sound and the locks as the audio side has them, the page, the
 * rhythms picked. "state_keep N" remembers it, "expect state_sameN 1" compares (START FRESH against a first start) */
static uint32_t host_state[4];
static uint32_t host_state_hash(void)
{
    uint32_t h = host_hash_of(0), i, k;
    int32_t v;
    const uint8_t *p;
    int t, id;
#define HB(ptr, n) for (p = (const uint8_t *)(ptr), i = 0; i < (uint32_t)(n); i++) h = (h ^ p[i]) * 16777619u
    HB(&kept, sizeof kept);
    for (id = 0; id < P_COUNT; id++) {
        v = dabke_host_par(id);
        HB(&v, sizeof v);
        for (t = 0; t < DAB_NTRK; t++) {
            v = dabke_host_tpar(t, id);
            HB(&v, sizeof v);
        }
    }
    for (t = 0; t < DAB_NTRK; t++) {
        v = dabke_host_tpar(t, DAB_PLAIN);
        HB(&v, sizeof v);
        for (k = 1; k < 5u; k += k == 1u ? 2u : 1u) {   /* (0.27: its MOVE as the engine has it set: PAN, DEPTH, SPEED;
                                              * not as it sounds, which moves with the chop) */
            v = dabke_host_move(t, (int)k);
            HB(&v, sizeof v);
        }
    }
    for (k = 0; k < DAB_NLOCK; k++) {
        uint32_t l = dabke_host_lock((int)k);
        HB(&l, sizeof l);
    }
    HB(&ui.page, 1); HB(&ui.save, 1); HB(&ui.seq, 1); HB(&ui.fresh, 1); HB(&ui.r0, 1); HB(&ui.r1, 1);
#undef HB
    return h;
}
static int host_try_bad, host_try_root, host_try_scale, host_try_flat;   /* (maqam_try: the line read) */
static uint16_t host_drawn(int32_t x, int32_t y)   /* (0.37) the colour at x, y as the screen draws it now: a strip one
                                          * row high, kept off the screen */
{
    cv_begin(240, 1, K_PAPER);
    cv_oy = -y;
    reg_y0 = y;
    reg_y1 = y + 1;
    clip_all();
    inks(0.0f);
    paper_on = 1;
    body();
    cv_oy = 0;
    return swap16(cv_px[x < 0 ? 0 : x > 239 ? 239 : x]);
}
static int host_an[22];                  /* (0.28: ANSWER's counts as "an_mark" found them: each voice's notes, then the
                                          * cloud's, dabke_host_answer's 20 ..; 0.29: then why not played, 32 ..; 0.30: its
                                          * notes not his key, 39; 0.33: its notes an overload read let go, 40; 0.36: the
                                          * kept voice's notes started past the cloud's gates, 41, the kept voice let go, 42) */
int app_expect(const char *what, int *got)
{
    const dabke_status_t *s = dabke_status();
    if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "fresh"))         /* the START FRESH page up */
        *got = ui.fresh;
    else if (!strcmp(what, "panel_cal")) {   /* the panel's calibration in the flash: its bytes' sum (-1 none) */
        uint8_t w[PLAT_STORE_MAX];
        int n = plat_store_load(OBJ_PANEL, w, sizeof w), k;
        for (k = 0, *got = n < 0 ? -1 : 0; k < n; k++)
            *got += w[k];
    }
    else if (!strncmp(what, "state_same", 10))   /* state_sameN: everything as "state_keep N" found it: 1 */
        *got = host_state_hash() == host_state[atoi(what + 10) & 3];
    else if (!strcmp(what, "maqam_bad"))     /* the maqamat (dabke_maqamat.h): lines with a note that cannot be read */
        *got = dabke_host_maqam(0);
    else if (!strcmp(what, "maqam_changed")) /* of the first fifteen, those whose keys are not 0.17's */
        *got = dabke_host_maqam(1);
    else if (!strcmp(what, "maqam_count"))
        *got = dabke_host_maqam(2);
    else if (!strcmp(what, "try_bad"))       /* the line maqam_try read: notes it could not read, its tonic's key, its
                                              * scale and its quarter-tone flats (a bit each from the tonic) */
        *got = host_try_bad;
    else if (!strcmp(what, "try_root"))
        *got = host_try_root;
    else if (!strcmp(what, "try_scale"))
        *got = host_try_scale;
    else if (!strcmp(what, "try_flat"))
        *got = host_try_flat;
    else if (!strncmp(what, "mq_col", 6)) {  /* mq_colN: key N's colour on the maqam page: 0 grey (not in the maqam), 1
                                              * white (in it), 2 amber (retuned) */
        uint16_t c = key_colour(atoi(what + 6) % 12, dabke_maqam_scale(set.ch[C_MAQAM], set.ch[C_ROOT]));
        *got = c == K_AMB ? 2 : c == K_WH ? 1 : 0;
    }
    else if (!strcmp(what, "save"))
        *got = ui.save;
    else if (!strcmp(what, "row"))           /* the page shown's row */
        *got = ui.row[ui.page];
    else if (!strcmp(what, "cur"))
        *got = ui.cur;
    else if (!strcmp(what, "octave"))
        *got = set.oct;
    else if (!strcmp(what, "sound"))
        *got = tname(PART_LEAD);
    else if (!strcmp(what, "rhythm"))
        *got = ui.r0;
    else if (!strcmp(what, "rhythm2"))
        *got = ui.r1;
    else if (!strcmp(what, "tempo_is_bpm"))
        *got = set.par[P_TEMPO] == rhythm_bpm(ui.r0);
    else if (!strcmp(what, "running"))
        *got = s->running;
    else if (!strcmp(what, "arp"))
        *got = set.arp;
    else if (!strcmp(what, "sync"))
        *got = set.ch[C_SYNC];
    else if (!strcmp(what, "left"))
        *got = set.ch[C_LEFT];
    else if (!strcmp(what, "tempo"))
        *got = set.par[P_TEMPO];
    else if (!strcmp(what, "scene"))
        *got = set.ch[C_SCENE];
    else if (!strncmp(what, "list", 4) && what[4] >= '0' && what[4] <= '7') {   /* (0.37) the home page's tracks' list:
                                              * listT, the word on track T+1's line (0 its job, 1 RECORDING, 2 MUTED, 3
                                              * FROZEN, 4 LATCHED, 5 ARP, 6 LOOP, 7 YOUR STEPS; -1 none); list_redT: its
                                              * line drawn on red (1), the picked one; list_barT: its bar, how loud it
                                              * plays (0..11); list_cutT: its name cut (1: never); list_wholeT: its name
                                              * whole (0: without its family, beside what it does); list_cuts: every
                                              * sound on every track beside every word, the names cut (0: none) */
        int t = what[4] - '0', st = list_state(t);
        char b[48];
        *got = list_text(t, st, b)[0] ? st : -1;
    } else if (!strcmp(what, "list_cuts")) {   /* (before list_cutT: its name begins the same) */
        int t, f, v, st, i, n = 0;
        for (t = 0; t < DAB_NTRK; t++) {
            uint8_t f0 = set.tsnd[t][0], v0 = set.tsnd[t][1], nm0 = set.ts[t].name;
            for (f = 0; f < SF_N; f++)
                for (v = 0; v < fam_size(f) + (f == SF_LEAD ? NPRESET + NKEPT : 0); v++) {
                    char b[48];
                    set.tsnd[t][0] = (uint8_t)f;
                    set.tsnd[t][1] = (uint8_t)(v < fam_size(f) ? v : 0);
                    i = v - fam_size(f);     /* (a lead's: its instrument's own, a ready sound, a MY SOUND) */
                    set.ts[t].name = i < 0 ? NONAME : i < NPRESET ? (uint8_t)i : (uint8_t)(SOUND_OWN + i - NPRESET);
                    for (st = LW_JOB; st <= LW_STEPS; st++) {
                        const char *wd = list_text(t, st, b);
                        n += text_wf(b, 0) > list_room(wd);
                    }
                }
            set.tsnd[t][0] = f0;
            set.tsnd[t][1] = v0;
            set.ts[t].name = nm0;
        }
        *got = n;
    } else if (!strncmp(what, "list_cut", 8) || !strncmp(what, "list_whole", 10)) {
        int t = atoi(what + (what[5] == 'c' ? 8 : 10)) & 7;
        char b[48], f[48];
        const char *wd = list_text(t, list_state(t), b);
        track_sound(t, f);
        *got = what[5] == 'c' ? text_wf(b, 0) > list_room(wd) : same_text(b, f);
    }
    else if (!strncmp(what, "glass_cut", 9)) {   /* (0.37) glass_cutK: knob K+1's name under its glass cut on the page
                                              * now (1: never) */
        int id = kctl(atoi(what + 9) & 3);
        char v[40];
        const char *label = "";
        if (id == K_PGL && pgl_row43())      /* (0.43: POLY GLIDE's glass, glasses43) */
            pgl_value43(v, &label);
        else if (id != K_NONE)
            knob_value41(id, v, &label);
        *got = text_wf(id == K_SENS ? S41_SENS : glass_label(id, label, 0), 0) > 58;   /* (0.41: SENS's glass, glasses41) */
    }
    else if (!strncmp(what, "list_red", 8)) {
        int t = atoi(what + 8) & 7;
        *got = host_drawn((t >> 2 ? 123 : 1) + 114, HM_LIST_Y + (t & 3) * 12) == K_RED;
    } else if (!strncmp(what, "list_bar", 8))
        *got = list_bar(atoi(what + 8) & 7);
    else if (!strncmp(what, "kb_lit", 6)) {  /* (0.37) kb_litK: key K drawn lit on the stage's keyboard (its lowest row of
                                              * a white key, its last of a black one); kb_handK: a hand drawn on key K (its
                                              * skin there, a row under the keys' top) */
        int k = atoi(what + 6);
        int32_t ky = HM_SCENE_Y + 112 - KB_KEYS, bl = 0, i;
        for (i = 0; i < 11; i++)
            bl |= KB_BLACK[i] == k;
        *got = host_drawn((int32_t)key_mid(k), ky + (bl ? 8 : KB_KEYS - 1)) == C_LIT;
    } else if (!strncmp(what, "kb_hand", 7)) {
        uint16_t c = host_drawn((int32_t)key_mid(atoi(what + 7)), HM_SCENE_Y + 112 - KB_KEYS + 1);
        *got = c == C_SKIN || c == C_SKIN2;
    }
    else if (!strcmp(what, "seq"))           /* step mode; the page of steps shown; the step held (-1 none) */
        *got = ui.seq;
    else if (!strcmp(what, "spage"))
        *got = ui.spage;
    else if (!strcmp(what, "sstep"))
        *got = step_held() ? ui.sstep : -1;
    else if (!strcmp(what, "pages"))         /* the picked track: its pages of steps, its steps; a page's steps */
        *got = trk_pages(picked());
    else if (!strcmp(what, "nsteps"))
        *got = trk_nsteps(picked());
    else if (!strcmp(what, "page_steps"))
        *got = page_steps();
    else if (!strncmp(what, "tstep", 5))     /* tstepN: the step track N is on */
        *got = s->tstep[atoi(what + 5) & 7];
    else if (!strncmp(what, "tn", 2) && what[2] >= '0' && what[2] <= '9')   /* tnN: track N's steps on the rhythm's clock */
        *got = s->tn[atoi(what + 2) & 7];
    else if (!strncmp(what, "his", 3))       /* hisN: track N is his */
        *got = trk_his(atoi(what + 3) & 7);
    else if (!strncmp(what, "trig", 4)) {    /* trigT_S: something of track T begins on its step S (1 his, 2 the rhythm's) */
        int k = 4;
        while (what[k] && what[k] != '_')
            k++;
        *got = what[k] ? step_trig(atoi(what + 4) & 7, atoi(what + k + 1)) : -1;
    } else if (!strcmp(what, "locks")) {     /* the locks in all; lockT_S_ID: that lock's value (-999 none); locksT: track
                                              * T's locks */
        int i;
        for (i = 0, *got = 0; i < DAB_NLOCK; i++)
            *got += sq.lock[i] != 0;
    } else if (!strncmp(what, "locks", 5))
        *got = lk_count(atoi(what + 5) & 7, -1);
    else if (!strncmp(what, "lock", 4)) {
        int t2 = atoi(what + 4) & 7, k = 4, st2, i;
        while (what[k] && what[k] != '_')
            k++;
        st2 = what[k] ? atoi(what + k + 1) : 0;
        if (what[k])
            k++;
        while (what[k] && what[k] != '_')
            k++;
        i = what[k] ? lk_find(t2, st2, atoi(what + k + 1)) : -1;
        *got = i >= 0 ? DAB_LK_VAL(sq.lock[i]) : -999;
    } else if (!strncmp(what, "lk_at", 5))   /* lk_atID: the lock holding knob ID now: its value (-999: none, its own) */
        *got = s->lk_at[DAB_LKK(ed_trk(), atoi(what + 5) % DAB_NLK)] ? DAB_LK_VAL(sq.lock[s->lk_at[DAB_LKK(ed_trk(), atoi(what + 5) % DAB_NLK)] - 1]) : -999;
    else if (!strncmp(what, "epar", 4))      /* eparID: knob ID as the engine has it now, x 1000 */
        *got = dabke_host_par(atoi(what + 4));
    else if (!strncmp(what, "played", 6))    /* playedN: track N's loop as long as it was played, ticks */
        *got = s->trk_played[atoi(what + 6) & 7];
    else if (!strcmp(what, "two"))           /* LENGTH two bars, a bit a track */
        *got = s->two;
    else if (!strcmp(what, "drum_take"))
        *got = s->drum_take;
    else if (!strncmp(what, "dtakes", 6))    /* dtakesN: track N's drum takes that can be taken back */
        *got = s->dtakes[atoi(what + 6) & 7];
    else if (!strcmp(what, "hand"))          /* the tracks whose last take he wrote by hand, a bit each */
        *got = s->hand;
    else if (!strcmp(what, "mid_keys"))      /* the FM-1's keys at the second level (locked steps) */
        *got = (int)ui.mid_keys;
    else if (!strncmp(what, "mid_key", 7))
        *got = (int)(ui.mid_keys >> (atoi(what + 7) & 31) & 1u);
    else if (!strncmp(what, "dim_key", 7) && what[7] >= '0' && what[7] <= '9')
        *got = (int)(ui.dim_keys >> (atoi(what + 7) & 31) & 1u);
    else if (!strcmp(what, "why_unsaved")) { /* what keeps a change from being saved now, as bits: 1 running, 2 a
                                              * recording, 4 a key down, 8 not silent (QUIET_LVL), 16 notes held, 32 a
                                              * note sounding; 0: nothing does */
        *got = (s->running ? 1 : 0) | (s->rec_track >= 0 ? 2 : 0) | (ui.keys ? 4 : 0) | (s->music >= QUIET_LVL ? 8 : 0) |
               (s->held_n ? 16 : 0) | (s->voices ? 32 : 0);
    } else if (!strcmp(what, "level1000"))
        *got = ui.level != ui.level || s->level != s->level ? -777 : (int)(ui.level * 1000.0f);   /* (-777: not a number) */
    else if (!strcmp(what, "gated")) {       /* the notes sounding by a key, a hold, a loop or the accompaniment (not the
                                              * ones dying away) */
        int i;
        for (i = 0, *got = 0; i < DAB_NTRK; i++)
            *got += dabke_host_voices(i);
    } else if (!strcmp(what, "held_locks")) {  /* the knobs a lock holds now */
        int i;
        for (i = 0, *got = 0; i < DAB_NLKS; i++)
            *got += s->lk_at[i] != 0;
    } else if (!strcmp(what, "hash_same"))   /* everything kept, as "hash_keep" last found it: 1 the same */
        *got = host_hash() == host_hash_kept;
    else if (!strncmp(what, "hash_part", 9)) /* hash_partN: part N's sum (0..9999), to tell which part differs */
        *got = (int)(host_hash_of(what[9] - '0') % 10000u);
    else if (!strcmp(what, "mirror")) { /* the locks here and on the audio side: the places that differ (0: none) */
        int i;
        for (i = 0, *got = 0; i < DAB_NLOCK; i++)
            *got += sq.lock[i] != dabke_host_lock(i);
    } else if (!strcmp(what, "lksums"))   /* the audio side's counts of its locks in step with them: 0 */
        *got = dabke_host_lock_sums();
    else if (!strcmp(what, "size_seq"))
        *got = (int)sizeof sq;

    else if (!strcmp(what, "size_ui"))       /* (the UI's state, bytes: for the RAM's count) */
        *got = (int)sizeof ui;
    else if (!strncmp(what, "starts", 6))    /* startsN: track N's notes and hits since the start */
        *got = (int)s->starts[atoi(what + 6) & 7];
    else if (!strcmp(what, "in_fill"))
        *got = s->in_fill;
    else if (!strncmp(what, "tapn", 4)) {    /* tapnT: the notes a tap adds on track T; tapT_I: note I of them */
        uint8_t nn[4];
        *got = chord_for(atoi(what + 4) & 7, nn);
    } else if (!strncmp(what, "tap", 3)) {
        uint8_t nn[4] = {0, 0, 0, 0};
        int k = 3, n2;
        while (what[k] && what[k] != '_')
            k++;
        n2 = chord_for(atoi(what + 3) & 7, nn);
        *got = what[k] && atoi(what + k + 1) < n2 ? nn[atoi(what + k + 1) & 3] : -1;
    }
    else if (!strcmp(what, "mute"))
        *got = set.mute;
    else if (!strcmp(what, "rec_track"))     /* the tracks: the one recording (-1 none), waiting for its first key */
        *got = s->rec_track;
    else if (!strcmp(what, "rec_waiting"))
        *got = s->rec_waiting;
    else if (!strcmp(what, "overdub"))
        *got = s->overdub;
    else if (!strncmp(what, "trk_n", 5))     /* keys track N's loop: its notes, length in ticks, bars, takes */
        *got = s->trk_n[atoi(what + 5) & 7];
    else if (!strncmp(what, "trk_len", 7))
        *got = s->trk_len[atoi(what + 7) & 7];
    else if (!strncmp(what, "trk_bars", 8))
        *got = s->trk_bars[atoi(what + 8) & 7];
    else if (!strncmp(what, "trk_takes", 9))
        *got = s->trk_takes[atoi(what + 9) & 7];
    else if (!strncmp(what, "trk_key", 7)) { /* trk_keyT_I: track T's note I's key; trk_posT_I its tick */
        int t = atoi(what + 7) & 7, i = atoi(what + 9) % DAB_LOOP_N;
        *got = s->trk_ev[t] ? (int)DAB_EV_NOTE(s->trk_ev[t][i]) : -1;
    } else if (!strncmp(what, "trk_dur", 7)) {   /* trk_durT_I: its length in ticks */
        int t = atoi(what + 7) & 7, i = atoi(what + 9) % DAB_LOOP_N;
        *got = s->trk_ev[t] ? (int)DAB_EV_LEN(s->trk_ev[t][i]) : -1;
    } else if (!strncmp(what, "trk_pos", 7)) {
        int t = atoi(what + 7) & 7, i = atoi(what + 9) % DAB_LOOP_N;
        *got = s->trk_ev[t] ? (int)DAB_EV_POS(s->trk_ev[t][i]) : -1;
    } else if (!strncmp(what, "kept_n", 6))  /* track N's loop as the settings keep it: its notes, takes */
        *got = set.lp[atoi(what + 6) & 7].n;
    else if (!strncmp(what, "kept_takes", 10))
        *got = set.lp[atoi(what + 10) & 7].takes;
    else if (!strcmp(what, "loop_plays"))
        *got = (int)s->loop_plays;
    else if (!strcmp(what, "loop_last_trk")) /* the last note the loops played: its track, its key */
        *got = (int)(s->loop_last >> 24);
    else if (!strcmp(what, "loop_last_key"))
        *got = (int)(s->loop_last & 255u);
    else if (!strcmp(what, "loop_last_tick"))   /* (0.42) the last note the loops played: its tick in its loop */
        *got = (int)(s->loop_last >> 8 & 0xFFFFu);
    else if (!strcmp(what, "beat_count"))    /* (0.42) the rhythm's beats since it started */
        *got = (int)s->beat_count;
    else if (!strncmp(what, "loop_speed", 10))   /* (0.42) loop_speedN: track N's loop's speed (0 NORMAL, 1 HALF, 2
                                              * DOUBLE); loop_beatsN: its length in beats when not whole bars, else 0 */
        *got = dabke_loop_speed_of(atoi(what + 10) & 7);
    else if (!strncmp(what, "loop_beats", 10))
        *got = dabke_loop_beats(atoi(what + 10) & 7);
    else if (!strncmp(what, "pgl_set", 7))   /* (0.43) pgl_setN: track N's POLY GLIDE as the settings keep it (1 ON);
                                              * pgl_onN: as the engine has it; pgl_centsN: track N's newest note of its keys
                                              * or loop, where it sounds against its key now (cents); pgl_slideN: it slides
                                              * (1); pgl_msN: its slide's time (ms, 0 none); pgl_nN: track N's notes sliding */
        *got = set.x.rsv[1] >> (atoi(what + 7) & 7) & 1u;
    else if (!strncmp(what, "pgl_on", 6))
        *got = dabke_host_pglide(atoi(what + 6) & 7, 0);
    else if (!strncmp(what, "pgl_cents", 9))
        *got = dabke_host_pglide(atoi(what + 9) & 7, 1);
    else if (!strncmp(what, "pgl_slide", 9))
        *got = dabke_host_pglide(atoi(what + 9) & 7, 2);
    else if (!strncmp(what, "pgl_ms", 6))
        *got = dabke_host_pglide(atoi(what + 6) & 7, 3);
    else if (!strncmp(what, "pgl_n", 5))
        *got = dabke_host_pglide(atoi(what + 5) & 7, 4);
    else if (!strcmp(what, "dedit"))         /* the tracks with their own steps; track T's lane L's step S: tpatT_L_S */
        *got = s->dedit;
    else if (!strncmp(what, "tpat", 4)) {
        int t = atoi(what + 4) & 7, k = 4, l;
        while (what[k] && what[k] != '_')
            k++;
        l = what[k] ? atoi(what + k + 1) % DAB_TLANE : 0;
        if (what[k])
            k++;
        while (what[k] && what[k] != '_')
            k++;
        *got = what[k] ? s->tpat[t][l][(atoi(what + k + 1) % DAB_TSTEPS) >> 2] >> (((atoi(what + k + 1) % DAB_TSTEPS) & 3) * 2) & 3 : -1;
    } else if ((!strncmp(what, "snd", 3) && what[3] != '_') || !strncmp(what, "esnd", 4)) {   /* track T's own sound: sndpT_ID its knob ID
                                              * (its steps), sndcT_C its choice C, sndnT its name (sound's numbers),
                                              * sndxT 1: its instrument's own tone; esndT_ID knob or choice ID (P_*) of
                                              * it as the engine has it now, x 1000 (DAB_PLAIN: P_COUNT) */
        int e = what[0] == 'e', t = atoi(what + 4) & 7, k = 4, id;   /* (sndp4_14, esnd4_14: the track at 4) */
        char w = what[3];
        while (what[k] && what[k] != '_')
            k++;
        id = what[k] ? atoi(what + k + 1) : 0;
        if (e)
            *got = dabke_host_tpar(t, id);
        else if (w == 'p')
            *got = DAB_SK(id) >= 0 ? set.ts[t].par[DAB_SK(id)] : -999;
        else if (w == 'c')
            *got = id >= 0 && id < NCH && sc_of(id) >= 0 ? set.ts[t].ch[sc_of(id)] : -999;
        else if (w == 'n')
            *got = tname(t);
        else
            *got = set.ts[t].plain;
    } else if (!strncmp(what, "tfam", 4))    /* track N's sound: its family, its number */
        *got = s->tfam[atoi(what + 4) & 7];
    else if (!strncmp(what, "tidx", 4))
        *got = s->tidx[atoi(what + 4) & 7];
    else if (!strncmp(what, "ktp", 3)) {     /* ktpT_L_S: a step as the settings keep it */
        int t = atoi(what + 3) & 7, k = 3, l;
        while (what[k] && what[k] != '_')
            k++;
        l = what[k] ? atoi(what + k + 1) % DAB_TLANE : 0;
        if (what[k])
            k++;
        while (what[k] && what[k] != '_')
            k++;
        *got = what[k] ? tp_get(t, l, atoi(what + k + 1) % DAB_STEPS) : -1;
    } else if (!strncmp(what, "ksnd", 4))    /* ksndT: track T's sound as the settings keep it, family x 100 + number */
        *got = set.tsnd[atoi(what + 4) & 7][0] * 100 + set.tsnd[atoi(what + 4) & 7][1];
    else if (!strcmp(what, "kept_dedit"))
        *got = set.dedit;
    else if (!strncmp(what, "voices", 6) && what[6] >= '0' && what[6] <= '9')   /* track N's notes sounding (key or
                                              * hold) */
        *got = dabke_host_voices(atoi(what + 6));
    else if (!strcmp(what, "drone_lvl"))     /* the drone's level x 1000; its note from the keys (-1: the tonic) */
        *got = dabke_host_drone();
    else if (!strcmp(what, "drone_note"))
        *got = dabke_host_drone_note();
    else if (!strcmp(what, "voice_cap"))     /* the load's guard: the notes it lets sound at once; sounding now; let go
                                              * early; renders past their time */
        *got = s->voice_cap;
    else if (!strcmp(what, "voices_all"))
        *got = s->voices;
    else if (!strcmp(what, "shed"))
        *got = (int)s->shed;
    else if (!strncmp(what, "shed_", 5)) {   /* (0.39) shed (DROPPED) split, since the start: shed_tail a released note's
                                              * tail, shed_key a key held, shed_arp an arpeggio's note, shed_latched a
                                              * latched arpeggio's, shed_frozen a note REC holds, shed_loop a loop's,
                                              * shed_part the backing's, bass line's or drone line's, shed_nostart a note
                                              * that never started; shed_held: key + arp + latched + frozen */
        static const char *const W[8] = {"tail", "key", "arp", "latched", "frozen", "loop", "part", "nostart"};
        int k;
        for (k = 0; k < 8 && strcmp(what + 5, W[k]); k++)
            ;
        if (k < 8)
            *got = dabke_host_shed(k);
        else if (!strcmp(what + 5, "held"))
            *got = dabke_host_shed(1) + dabke_host_shed(2) + dabke_host_shed(3) + dabke_host_shed(4);
        else
            return 0;
    }
    else if (!strcmp(what, "late"))
        *got = (int)s->late;
    else if (!strncmp(what, "vfam", 4))      /* the family of a note sounding on track N (-1: none) */
        *got = dabke_host_vfam(atoi(what + 4) & 7);
    else if (!strcmp(what, "orn_live"))      /* lead voices trilling or shaking now */
        *got = dabke_host_orn();
    else if (!strcmp(what, "snd_locks")) {   /* the steps' sound locks, in all */
        int i;
        for (i = 0, *got = 0; i < DAB_NLOCK; i++)
            *got += sq.lock[i] && DAB_LK_ID(sq.lock[i]) == DAB_LK_SOUND;
    } else if (!strncmp(what, "dsnd", 4))    /* dsndN: drum N's last hit: the track it came from x 100 + the number of the
                                              * sound (of that drum's family) that played it */
        *got = dabke_host_dsound(atoi(what + 4));
    else if (!strncmp(what, "hits", 4))      /* drum N's hits so far */
        *got = (int)s->hits[atoi(what + 4) % DAB_NDRUM];
    else if (!strcmp(what, "hold"))          /* notes held (frozen, the engine's), how many */
        *got = s->hold;
    else if (!strcmp(what, "held_n"))
        *got = s->held_n;
    else if (!strcmp(what, "frozen"))        /* the one logic: the frozen tracks (a bit each), those PLAY brings back */
        *got = s->frozen;
    else if (!strcmp(what, "kept_frozen"))
        *got = ui.kept_frozen;
    else if (!strcmp(what, "x_frz"))         /* (as the settings keep them) */
        *got = set.x.frz;
    else if (!strncmp(what, "fz_note", 7)) { /* fz_noteT_I: track T's held note I; fz_nT: how many */
        int t = atoi(what + 7) & 7, k = 7;
        while (what[k] && what[k] != '_')
            k++;
        *got = what[k] ? s->fz_note[t][atoi(what + k + 1) & 3] : -1;
    } else if (!strncmp(what, "fz_n", 4))
        *got = s->fz_n[atoi(what + 4) & 7];
    else if (!strcmp(what, "loop_off"))    /* the loops SEQ stopped, a bit each */
        *got = s->loop_off;
    else if (!strncmp(what, "loop", 4) && what[4] >= '0' && what[4] <= '9')   /* loopN: track N's loop: 0 empty, 1
                                              * recording, 2 playing, 3 stopped */
        *got = loop_state(atoi(what + 4) & 7);
    else if (!strcmp(what, "solo"))          /* the MIXER's SOLOs (bit 8: the background's) */
        *got = ui.solo;
    else if (!strcmp(what, "fx_bg"))         /* the background picked for the EFFECTS track rows and the MIXER */
        *got = ui.fx_bg;
    else if (!strcmp(what, "tfx"))           /* the tracks' effects out, a bit each; the background's; its MUTE */
        *got = set.x.tfx;
    else if (!strcmp(what, "bfx"))
        *got = set.x.bfx;
    else if (!strcmp(what, "bmute"))
        *got = set.x.bmute;
    else if (!strcmp(what, "mute_eff")) {    /* the tracks silent (MUTE, the background's, SOLO), a bit each */
        int t;
        for (t = 0, *got = 0; t < DAB_NTRK; t++)
            *got |= mute_eff(t) << t;
    } else if (!strncmp(what, "eq", 2) && what[2] >= '0' && what[2] <= '2')   /* eqN: the MASTER EQ's LOW, MID, HIGH, dB */
        *got = set.x.eq[what[2] - '0'];
    else if (!strncmp(what, "rv", 2) && what[2] >= '0' && what[2] <= '3' && !what[3])   /* rvN: the reverb's kind, SIZE,
                                              * DAMP, PRE (ms) */
        *got = set.x.rv[what[2] - '0'];
    else if (!strcmp(what, "mix_layer"))     /* the MIDImix's knobs' layer: 0 SOUND, 1 SENDS, 2 EQ (0.25); its master, 0..100 */
        *got = ui.mix_layer;
    else if (!strcmp(what, "bank_trk"))      /* the track BANK changes the sound of (0.25), 1.. */
        *got = bank_trk() + 1;
    else if (!strcmp(what, "mix_lvl"))
        *got = ui.mix_lvl;
    else if (!strncmp(what, "tlevel", 6))    /* tlevelN: how loud track N is now (the MIXER's live bar), x 1000 */
        *got = (int)(s->tlevel[atoi(what + 6) & 7] * 1000.0f);
    else if (!strcmp(what, "knob1") || !strcmp(what, "knob2") || !strcmp(what, "knob3") || !strcmp(what, "knob4"))
        *got = kctl(what[4] - '1');          /* knobN: the knob K1..K4 turns now (its id) */
    else if (!strcmp(what, "keep_ask"))
        *got = ui.keep_ask;
    else if (!strcmp(what, "track"))         /* the picked track: 0 all, 1 + PART_* */
        *got = set.track;
    else if (!strcmp(what, "master"))        /* the scene fader, 0..127; its top's controls, a bit each; control C's top */
        *got = ui.master;
    else if (!strcmp(what, "top_mask"))
        *got = (int)set.top_mask;
    else if (!strncmp(what, "top", 3))
        *got = set.top[atoi(what + 3) % (4 * DAB_NPART)];
    else if (!strncmp(what, "eff", 3))       /* knob N as it sounds (the scene fader between it and its top) */
        *got = par_eff(atoi(what + 3) % SET_NPAR);
    else if (!strcmp(what, "lit_keys"))      /* the FM-1's key lights as last sent: lit, dim */
        *got = (int)ui.lit_keys;
    else if (!strcmp(what, "dim_keys"))
        *got = (int)ui.dim_keys;
    else if (!strncmp(what, "lit_key", 7))   /* key N lit */
        *got = (int)(ui.lit_keys >> (atoi(what + 7) & 31) & 1u);
    else if (!strcmp(what, "arp_panel"))     /* the arpeggio: its panel up, its row; notes in its set; played since the
                                              * set began, the first sixteen; its pattern's step */
        *got = arp_panel_up();
    else if (!strcmp(what, "arp_row"))
        *got = ui.arp_row;
    else if (!strcmp(what, "arp_n"))
        *got = s->arp_n;
    else if (!strcmp(what, "arp_count"))
        *got = s->arp_count;
    else if (!strncmp(what, "arp_first", 9))
        *got = s->arp_first[atoi(what + 9) & 15];
    else if (!strncmp(what, "tarp_n", 6))    /* (0.25) tarp_nT: track T+1's arpeggio's notes in its set; tarp_countT: notes
                                              * it has played; tarpT: it is on; tarp_lat, tarp_kept: the tracks whose
                                              * arpeggio plays on latched, whose set PLAY's stop keeps; kept_arp: those
                                              * PLAY brings back; tarp_setT_I: its set's note I */
        *got = s->tarp_n[atoi(what + 6) & 7];
    else if (!strncmp(what, "tarp_count", 10))
        *got = s->tarp_count[atoi(what + 10) & 7];
    else if (!strcmp(what, "tarp_lat"))
        *got = s->tarp_lat;
    else if (!strcmp(what, "tarp_kept"))
        *got = s->tarp_kept;
    else if (!strcmp(what, "kept_arp"))
        *got = ui.kept_arp;
    else if (!strncmp(what, "tarp_set", 8)) {
        int t = atoi(what + 8) & 7, k = 8;
        while (what[k] && what[k] != '_')
            k++;
        *got = what[k] ? s->tarp_set[t][atoi(what + k + 1) & 15] : -1;
    } else if (!strncmp(what, "tarp", 4) && what[4] >= '0' && what[4] <= '9')
        *got = (int)(set.tarp >> (atoi(what + 4) & 7) & 1u);
    else if (!strncmp(what, "ta_", 3)) {     /* ta_T_K: track T+1's arpeggio's setting K (TA_*) */
        int t = atoi(what + 3) & 7, k = 3;
        while (what[k] && what[k] != '_')
            k++;
        *got = what[k] ? set.ta[t][atoi(what + k + 1) & 7] : -1;
    }
    else if (!strcmp(what, "pitch_x10"))     /* what sounds now: its pitch, tenths of a hertz */
        *got = host_pitch_x10();
    else if (!strncmp(what, "tone", 4) && what[4] >= '0' && what[4] <= '9')   /* toneC: the output's level at the pitch C
                                              * cents above MIDI note 0 (6000 middle C), dB of full scale */
        *got = host_tone(atoi(what + 4));
    else if (!strcmp(what, "side_mid")) {    /* the output's last 8192 samples: how wide, its sides (left less right)
                                              * against its middle, x 1000 (0: as one, mono; the middle silent: -1) */
        uint32_t w = host_out_w, i;
        float sm = 0.0f, ss = 0.0f;
        for (i = 0; i < 8192u; i++) {
            float a = host_out[(w - 8192u + i) & 8191u], b = host_side[(w - 8192u + i) & 8191u];
            sm += a * a;
            ss += b * b;
        }
        *got = sm > 1.0f ? (int)(fm_sqrtf(ss / sm) * 1000.0f + 0.5f) : -1;
    } else if (!strcmp(what, "lr_db10")) {   /* (0.27) the output's last 8192 samples: its left over its right, tenths of a
                                              * dB (999: the right silent, -999: the left; 0: as loud) */
        uint32_t w = host_out_w, i;
        float l2 = 0.0f, r2 = 0.0f;
        for (i = 0; i < 8192u; i++) {
            float a = host_out[(w - 8192u + i) & 8191u], b = host_side[(w - 8192u + i) & 8191u];
            l2 += (a + b) * (a + b);
            r2 += (a - b) * (a - b);
        }
        *got = r2 <= l2 * 1e-6f ? (l2 > 1.0f ? 999 : 0) : l2 <= r2 * 1e-6f ? -999
               : (int)(30.103f * fm_log2f(l2 / r2) + (l2 > r2 ? 0.5f : -0.5f));
    } else if (!strcmp(what, "chop_db10")) { /* (0.27) the output's last 8192 samples in 16 windows of 512 (11.6 ms): the
                                              * loudest over the quietest, tenths of a dB (999: one silent) */
        uint32_t w = host_out_w, i, k;
        float mx = 0.0f, mn = 1e30f;
        for (k = 0; k < 16u; k++) {
            float e = 0.0f;
            for (i = 0; i < 512u; i++) {
                float a = host_out[(w - 8192u + k * 512u + i) & 8191u];
                e += a * a;
            }
            mx = e > mx ? e : mx;
            mn = e < mn ? e : mn;
        }
        *got = mn <= mx * 1e-10f ? 999 : (int)(30.103f * fm_log2f(mx / mn) + 0.5f);
    } else if (!strncmp(what, "mvpan", 5))   /* (0.27) mvpanT, mvspdT, mvdepT: track T's PAN (-50..50), CHOP SPEED (0 1/4 ..
                                              * 5 1/32), CHOP DEPTH (0..100), as set; epanT, epsetT, echopT, edepT, espdT:
                                              * the engine's PAN as it sounds and as set, its CHOP's gain now, its DEPTH (x
                                              * 1000), its SPEED; chop_pos: the chop's place in its beat (of 4096); mv_on:
                                              * MOVE at work in the engine; mv_tag: the record's MOVE block's version (its
                                              * tag DKMn: n); jam_mvP: place P's jam's MOVE part, bytes (0: from before 0.27;
                                              * -1 none) */
        *got = mvs.pan[atoi(what + 5) & 7];
    else if (!strncmp(what, "mvspd", 5))
        *got = mvs.spd[atoi(what + 5) & 7];
    else if (!strncmp(what, "mvdep", 5))
        *got = mvs.dep[atoi(what + 5) & 7];
    else if (!strncmp(what, "epan", 4))
        *got = dabke_host_move(atoi(what + 4) & 7, 0);
    else if (!strncmp(what, "epset", 5))
        *got = dabke_host_move(atoi(what + 5) & 7, 1);
    else if (!strncmp(what, "echop", 5))
        *got = dabke_host_move(atoi(what + 5) & 7, 2);
    else if (!strncmp(what, "edep", 4))
        *got = dabke_host_move(atoi(what + 4) & 7, 3);
    else if (!strncmp(what, "espd", 4))
        *got = dabke_host_move(atoi(what + 4) & 7, 4);
    else if (!strcmp(what, "chop_pos"))
        *got = dabke_host_move(0, 5);
    else if (!strcmp(what, "mv_on"))
        *got = dabke_host_move(0, 6);
    else if (!strcmp(what, "mv_tag"))
        *got = (int)(mvs.tag >> 24) - '0';
    else if (!strncmp(what, "jam_mv", 6)) {
        jhead_t h;
        *got = plat_store_head((uint32_t)keep_obj(atoi(what + 6) % (KEEP_L + 1)), &h, sizeof h) == (int)sizeof h &&
               h.magic == JAM_MAGIC ? h.mv_size : -1;
    } else if (!strncmp(what, "tchorus", 7)) /* tchorusT: track T's CHORUS, as set (0..100) */
        *got = set.x.chor[atoi(what + 7) & 7];
    else if (!strncmp(what, "tdrv", 4))      /* tdrvT, thighT: track T's DRIVE (0..1000), its HIGH's gain less 1 (x 1000),
                                              * as they sound now (0.23) */
        *got = dabke_host_ins(atoi(what + 4) & 7, 1);
    else if (!strncmp(what, "thigh", 5))
        *got = dabke_host_ins(atoi(what + 5) & 7, 0);
    else if (!strncmp(what, "tmid", 4))      /* tmidT: track T's MID as it sounds now, dB x 1000 (0.25) */
        *got = dabke_host_ins(atoi(what + 4) & 7, 2);
    else if (!strcmp(what, "x_ver"))         /* the one logic's block's version (its tag DKXn: n): 2 since 0.21 */
        *got = (int)(set.x.tag >> 24) - '0';
    else if (!strcmp(what, "left_root"))
        *got = s->left_root;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty ? set_dirty : sq_dirty;
    else if (!strcmp(what, "set_dirty"))     /* (each on its own: the settings, the sequencer's part) */
        *got = set_dirty;
    else if (!strcmp(what, "sq_dirty"))
        *got = sq_dirty;
    else if (!strcmp(what, "kept")) {
        int i;
        for (i = 0, *got = 0; i < NKEPT; i++)
            *got |= kept.used[i] << i;
    } else if (!strcmp(what, "jam_used")) {  /* (0.25) KEEP THE JAM: the places with a jam, a bit each, L the bit after;
                                              * jam_tempoP: place P's tempo (DAB_NJAM: L's); jam_sizeP: its object's bytes
                                              * (-1 none); jam_fail, jam_bad: jams that did not fit or were refused, loads
                                              * that could not be read; stored_live, stored_seq, stored_kept, stored_settings:
                                              * those objects' bytes in the store (-1 none) */
        int i;
        for (i = 0, *got = 0; i <= KEEP_L; i++)
            *got |= jam_used[i] << i;
    } else if (!strncmp(what, "jam_tempo", 9))
        *got = jam_tempo[atoi(what + 9) % (KEEP_L + 1)];
    else if (!strncmp(what, "jam_size", 8))
        *got = plat_store_size((uint32_t)keep_obj(atoi(what + 8) % (KEEP_L + 1)));
    else if (!strcmp(what, "jam_fail"))
        *got = jam_stats[0];
    else if (!strcmp(what, "jam_bad"))
        *got = jam_stats[1];
    else if (!strcmp(what, "stored_live"))
        *got = plat_store_size(OBJ_LIVE);
    else if (!strcmp(what, "stored_seq"))
        *got = plat_store_size(OBJ_SEQ);
    else if (!strcmp(what, "stored_kept"))
        *got = plat_store_size(OBJ_KEPT);
    else if (!strcmp(what, "stored_settings"))
        *got = plat_store_size(OBJ_SETTINGS);
    else if (!strcmp(what, "store_hold"))
        *got = store_hold;
    else if (!strcmp(what, "cores"))         /* (0.25) the notes on 1 or 2 cores now; c2jobs, c2here, c2trips: the second
                                              * core's jobs done there, done here, its doubts; c2quit: given up this start;
                                              * cost, cost1, cost2: the render's units on one core, the first core's share on
                                              * two, the second's job */
        *got = s->cores;
    else if (!strcmp(what, "c2jobs") || !strcmp(what, "c2here") || !strcmp(what, "c2trips")) {
        uint32_t j, h, tr;
        dabke_cpu2_said(&j, &h, &tr);
        *got = (int)(what[2] == 'j' ? j : what[2] == 'h' ? h : tr);
    } else if (!strcmp(what, "c2quit"))
        *got = dabke_cpu2_quit();
    else if (!strcmp(what, "c2drums"))       /* (0.40) the second core's jobs with the drums in them (a block late) */
        *got = (int)dabke_drums_late();
    else if (!strcmp(what, "cost"))
        *got = s->cost;
    else if (!strcmp(what, "budget"))        /* (0.40) the readout's BUDGET and LOAD (the load as read: "loadpct fm1", as
                                              * the FM-1 would read it) */
        *got = s->budget;
    else if (!strcmp(what, "load"))
        *got = s->load;
    else if (!strcmp(what, "cost1"))
        *got = s->cost1;
    else if (!strcmp(what, "cost2"))
        *got = s->cost2;
    else if (!strcmp(what, "mixleds"))
        *got = (int)ui.mix_leds;
    else if (!strcmp(what, "size_settings"))
        *got = (int)sizeof set;
    else if (!strcmp(what, "size_kept"))
        *got = (int)sizeof kept;
    else if (!strcmp(what, "sound_knobs")) {     /* the knobs a sound changes: at most NSK */
        int i;
        for (i = 0, *got = 0; i < P_COUNT; i++)
            *got += SOUND_KNOB(i);
    }
    else if (!strcmp(what, "batt"))          /* (0.46) the battery's number shown: 0 none, 1 LOW, 2..11 10..100 %, 12 CHG */
        *got = bt46_now();
    else if (!strcmp(what, "slot"))
        *got = ui.slot;
    else if (!strcmp(what, "maqam"))
        *got = set.ch[C_MAQAM];
    else if (!strcmp(what, "root"))
        *got = set.ch[C_ROOT];
    else if (!strcmp(what, "qdepth"))
        *got = set.qdepth;
    else if (!strcmp(what, "drum"))
        *got = ui.drum;
    else if (!strcmp(what, "step"))
        *got = ui.step;
    else if (!strcmp(what, "own"))
        *got = set.own_used;
    else if (!strcmp(what, "own_len"))
        *got = ui.r0 >= dabke_rhythm_count() ? set.own_len[ui.r0 - dabke_rhythm_count()] : 0;
    else if (!strcmp(what, "hit"))
        *got = (gview_of == ui.r0 || (grid_view(), 1)) ? gview[ui.drum][ui.step % gview_len] : 0;
    else if (!strcmp(what, "keysdim"))
        *got = left_is_lower() ? (int)(0xFFFu & ~ui.keys) : 0;
    else if (!strcmp(what, "dlevel"))
        *got = set.dlv[ui.drum];
    else if (!strcmp(what, "dtune"))
        *got = set.dtune[ui.drum];
    else if (!strcmp(what, "dlen"))
        *got = set.dlen[ui.drum];
    else if (!strcmp(what, "pressure"))
        *got = ui.press_sent;
    else if (!strcmp(what, "sens"))              /* (0.41) PRESSURE SENS */
        *got = sens_get();
    else if (!strcmp(what, "lean_pct"))          /* (0.41) the lean as it eases, the LEAN picture's, % (rounded) */
        *got = (int)(dabke_lean() * 100.0f + 0.5f);
    else if (!strcmp(what, "lean_bar")) {        /* (0.41) the LEAN picture as drawn now: its red rows, of 79 */
        int y;
        for (y = 80, *got = 0; y < 160; y++)
            *got += host_drawn(222, y) == K_RED;
    }
    else if (!strncmp(what, "cents", 5))
        *got = set.ntune[atoi(what + 5) % 12];
    else if (!strncmp(what, "an", 2) && what[2] >= '1' && what[2] <= '3' && what[3] == '_') {   /* (0.28) ANSWER's voice
                                              * N: anN_n, its notes since "an_mark"; anN_ms, its last answer's onset after his
                                              * note (ms; -1 an arpeggio's); anN_key its key; anN_his, his key it answered;
                                              * anN_vel; anN_pan, its place as set (x 100: -70 left, 15, 70 right); anN_g,
                                              * its newest answer sounding: its level x 1000 (-1 none); anN_eg, its echo's;
                                              * anN_eside, the echo's side (-100 left, 100 right, 0 none); anN_ph8, its last
                                              * arpeggio note's place in its 8th (%: 0 on the 8th, 50 on the 16th between) */
        int v = what[2] - '1';
        const char *w = what + 4;
        *got = !strcmp(w, "n") ? dabke_host_answer(v, 0) - host_an[v] : !strcmp(w, "ms") ? dabke_host_answer(v, 1)
               : !strcmp(w, "key") ? dabke_host_answer(v, 2) : !strcmp(w, "vel") ? dabke_host_answer(v, 3)
               : !strcmp(w, "pan") ? dabke_host_answer(v, 4) : !strcmp(w, "g") ? dabke_host_answer(v, 5)
               : !strcmp(w, "eg") ? dabke_host_answer(v, 6) : !strcmp(w, "eside") ? dabke_host_answer(v, 7)
               : !strcmp(w, "ph8") ? dabke_host_answer(v, 8)
               : !strcmp(w, "his") ? dabke_host_answer(v, 9) : !strcmp(w, "amp") ? dabke_host_answer(v, 10) : -12345;
    } else if (!strncmp(what, "an_", 3)) {   /* (0.28) an_echoes, an_outside (notes outside the maqam), an_adrop (answers
                                              * not played), an_eover (echoes on a voice sounding), an_hisfirst (his notes
                                              * let go with one of the cloud's sounding), an_drop (its notes not played or
                                              * let go), an_all (its notes): since "an_mark"; an_voices (its notes now),
                                              * an_cloud (its voices sounding, a bit each), an_held (the notes ARP holds),
                                              * an_hold (paused by the load), an_beat (the clock's place in its beat, %) */
        static const char *const W[11] = {"echoes", "outside", "adrop", "eover", "voices", "cloud", "held", "drop", "all",
                                          "hold", "hisfirst"};
        int k;
        for (k = 0; k < 11 && strcmp(what + 3, W[k]); k++)
            ;
        if (!strcmp(what + 3, "beat"))
            *got = dabke_host_answer(0, 31);
        else if (!strncmp(what + 3, "why_", 4)) {   /* (0.29) an_why_hold, an_why_line, an_why_budget, an_why_voice:
                                              * answers not played since "an_mark", paused by the load, past the cloud's
                                              * line, past the guard's budget, no spare voice */
            static const char *const Y[4] = {"hold", "line", "budget", "voice"};
            int j;
            for (j = 0; j < 4 && strcmp(what + 7, Y[j]); j++)
                ;
            if (j >= 4)
                return 0;
            *got = dabke_host_answer(0, 32 + j) - host_an[14 + j];
        } else if (!strcmp(what + 3, "peak"))   /* (0.29) an_peak, an_meas: the load as the cloud reads it (%), at its
                                              * peak of late, now; an_pend: its notes on their way (tenths of a %) */
            *got = dabke_host_answer(0, 36);
        else if (!strcmp(what + 3, "meas"))
            *got = dabke_host_answer(0, 37);
        else if (!strcmp(what + 3, "pend"))
            *got = dabke_host_answer(0, 38);
        else if (!strcmp(what + 3, "varied"))   /* (0.30) an_varied: its notes not his key (an answer's, an arpeggio's),
                                              * an echo not its answer's, since "an_mark" */
            *got = dabke_host_answer(0, 39) - host_an[18];
        else if (!strcmp(what + 3, "hooked"))   /* (0.33) an_hooked: its notes an overload read let go, since "an_mark" */
            *got = dabke_host_answer(0, 40) - host_an[19];
        else if (!strcmp(what + 3, "kstart"))   /* (0.36) an_kstart: the kept voice's notes started past the cloud's own
                                              * gates, an_kgone: the kept voice let go, since "an_mark"; an_kept: a voice
                                              * kept now */
            *got = dabke_host_answer(0, 41) - host_an[20];
        else if (!strcmp(what + 3, "kgone"))
            *got = dabke_host_answer(0, 42) - host_an[21];
        else if (!strcmp(what + 3, "kept"))
            *got = dabke_host_answer(0, 43);
        else if (k >= 11)
            return 0;
        else
            *got = dabke_host_answer(0, 20 + k) - (k < 4 || k == 7 || k == 8 || k == 10 ? host_an[3 + k] : 0);
    } else if (!strncmp(what, "c_a", 3)) {   /* (0.28) ANSWER's as kept: c_answer, c_arate, c_achance, c_arev, c_aamt, c_acloud,
                                              * c_av1 .. c_av3; c_adecay (the reverb's SIZE), c_amain (the picked track's
                                              * LEVEL); c_aver (their version in MOVE's room) */
        static const char *const W[A_N] = {"answer", "arate", "achance", "arev", "aamt", "acloud", "av1", "av2", "av3", "adelay"};
        int k;
        for (k = 0; k < A_N && strcmp(what + 2, W[k]); k++)
            ;
        if (k < A_N)
            *got = an_get(k);
        else if (!strcmp(what + 2, "adecay"))
            *got = set.x.rv[1];
        else if (!strcmp(what + 2, "amain"))
            *got = set.par[PART_PAR[picked()]];
        else if (!strcmp(what + 2, "aver"))  /* (ANSWER's here: 1) */
            *got = !!(mvs.rsv[1] & AN_HERE);
        else
            return 0;
    }
    else if (!strncmp(what, "par", 3))
        *got = set.par[atoi(what + 3) % SET_NPAR];
    else if (!strncmp(what, "ch", 2))
        *got = set.ch[atoi(what + 2) % NCH];
    else
        return 0;
    return 1;
}

/* the pitch of what sounds now (tenths of a hertz, 30 .. 440 Hz; 0 none): the normalized autocorrelation of the last
 * 4096 samples, its first peak near the highest, between the samples' neighbours */
static int host_tone(int cents)          /* the output's last 8192 samples (186 ms): the level of the pitch CENTS above
                                          * MIDI note 0 (6000: middle C), dB of full scale, -120 the floor (Goertzel,
                                          * Hann window: a note sounding reads near its level, one a semitone away
                                          * some 25 dB lower) */
{
    uint32_t w = host_out_w, i;
    float f = 440.0f * fm_exp2f(((float)cents * 0.01f - 69.0f) * (1.0f / 12.0f)), c, s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, a;
    c = 2.0f * fm_cosf(6.2831853f * f / 44100.0f);
    for (i = 0; i < 8192u; i++) {
        float h = 0.5f - 0.5f * fm_cosf(6.2831853f * (float)i / 8192.0f);
        s0 = host_out[(w - 8192u + i) & 8191u] * (1.0f / 8388608.0f) * h + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    a = s1 * s1 + s2 * s2 - c * s1 * s2;
    a = a > 0.0f ? fm_sqrtf(a) * (4.0f / 8192.0f) : 0.0f;   /* (a full-scale sine: 1) */
    return a > 1e-6f ? (int)(6.0206f * fm_log2f(a) + (a >= 1.0f ? 0.5f : -0.5f)) : -120;
}
static int host_pitch_x10(void)
{
    static float x[4096], nsdf[1500];
    uint32_t w = host_out_w, i;
    int t, best = 0, k;
    float top = 0.0f;
    for (i = 0; i < 4096u; i++)
        x[i] = host_out[(w - 4096u + i) & 8191u];
    for (t = 100; t < 1470; t++) {
        float r = 0.0f, m = 0.0f;
        for (k = 0; k + t < 4096; k++) {
            r += x[k] * x[k + t];
            m += x[k] * x[k] + x[k + t] * x[k + t];
        }
        nsdf[t] = m > 0.0f ? 2.0f * r / m : 0.0f;
        if (nsdf[t] > top)
            top = nsdf[t];
    }
    if (top < 0.3f)
        return 0;
    for (t = 101; t < 1469; t++)
        if (nsdf[t] >= 0.9f * top && nsdf[t] >= nsdf[t - 1] && nsdf[t] >= nsdf[t + 1]) {
            best = t;
            break;
        }
    if (!best)
        return 0;
    {
        float a = nsdf[best - 1], b = nsdf[best], c = nsdf[best + 1], d = a - 2.0f * b + c;
        float tt = (float)best + (d != 0.0f ? 0.5f * (a - c) / d : 0.0f);
        return (int)(441000.0f / tt + 0.5f);
    }
}

/* the script's own commands: "scene N" (the home page's scene), "cpu PCT" */
static int host_fail_n;                  /* the app's own checks that failed ("held") */
int app_host_fails(void) { return host_fail_n; }
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "scene")) {
        set.ch[C_SCENE] = (uint8_t)(atoi(a) & 3);
        changed();
        return 1;
    }
    if (!strcmp(cmd, "reverb0")) {       /* reverb0: the REVERB MIX at 0, for the tests that measure notes or the delay
                                          * and not the reverb (0.23: RAGA MEOW's reverb rings on smoothly where the old
                                          * combs let a note's pitch die out) */
        set_par(P_REVERB, 0);
        changed();
        return 1;
    }
    if (!strcmp(cmd, "sends021")) {      /* sends021: every track's DELAY SEND and REVERB SEND, the DELAY and the REVERB
                                          * MIX as they started up to 0.21 (as a record from then keeps them), for the
                                          * tests about something else */
        static const int16_t D0[DAB_NTRK] = {100, 100, 100, 0, 30, 30, 30, 30};
        int t;
        for (t = 0; t < DAB_NTRK; t++) {
            set_par(P_SEND + t, D0[t]);
            set_par(P_RSEND + t, D0[t]);
        }
        set_par(P_ECHO, 0);
        set_par(P_REVERB, 25);
        changed();
        return 1;
    }
    if (!strcmp(cmd, "settle")) {        /* settle: everything stopped and let go (the rhythm, a recording, the frozen
                                          * notes, the arpeggio, step mode), for a check of what is left sounding or kept */
        int t;
        dabke_run(0);
        dabke_track_rec(-1);
        for (t = 0; t < DAB_NTRK; t++)
            dabke_freeze(t, 0);
        ui.kept_frozen = 0;
        ui.run_kept = 0;
        ui.frz_seen = 0;
        for (t = 0; t < DAB_NTRK; t++)       /* (every track's arpeggio off, 0.25) */
            if (set.tarp >> t & 1u) {
                set.tarp &= (uint8_t)~(1u << t);
                dabke_arp(t, DAB_ARPX_ON, 0.0f);
                changed();
            }
        set.arp = 0;
        ui.kept_arp = 0;
        step_mode(0);
        ui.seq_down = ui.play_down = 0;
        return 1;
    }
    if (!strcmp(cmd, "cores")) {         /* cores 1|2: the notes on one core (as up to 0.24) or split over two (0.25), the
                                          * second core trusted again (as after a power-off), for the checks of each;
                                          * c2bad N: the second core's next job: 1 a guard word read wrong, 2 its argument
                                          * read wrong, 3 a number that is no number in what it made, 4 dropped */
        dabke_host_c2(-1);
        dabke_cores(a && atoi(a) == 2);
        return 1;
    }
    if (!strcmp(cmd, "drums2")) {        /* (0.40) drums2 0: the drums made at once on the first core on two cores too (as
                                          * up to 0.39, from when they are next silent); drums2 1: a block late on the
                                          * second (0.40, as the FM-1 has it) */
        dabke_host_drums_now(!(a && atoi(a)));
        return 1;
    }
    if (!strcmp(cmd, "c2bad")) {
        dabke_host_c2(a ? atoi(a) : 1);
        return 1;
    }
    if (!strcmp(cmd, "jam_fill")) {      /* jam_fill: the loops' room (four tracks of 128 notes) and every lock's place
                                          * filled with a hum of notes and locks no packing shortens: a jam too big for an
                                          * object (KEEP THE JAM says so). The settings' loops only, not the audio side's */
        uint32_t r = 12345u, i;
        int t;
        for (t = 0; t < 4; t++) {
            set.lp[t].n = DAB_LOOP_N;
            set.lp[t].len = 1536;
            set.lp[t].bars = 8;
            set.lp[t].takes = 1;
            set.lp[t].take[0] = 0;
        }
        for (i = 0; i < DAB_LOOP_N * 4; i++) {
            r = r * 1103515245u + 12345u;
            set.pool[i] = DAB_EV(r >> 21 & 1535u, (r >> 8 & 255u) + 1u, 36u + (r >> 3 & 63u));
        }
        for (i = 0; i < DAB_NLOCK; i++) {
            r = r * 1103515245u + 12345u;
            sq.lock[i] = DAB_LK(r >> 29 & 7u, r >> 16 & 31u, P_FILTER + (r >> 12 & 7u), (int)(r >> 4 & 63u) - 32, 1);
        }
        for (i = 0; i < sizeof set.own; i++) {   /* (and every rhythm of his own, every step, full) */
            r = r * 1103515245u + 12345u;
            ((uint8_t *)set.own)[i] = (uint8_t)(r >> 24 | 1u);
        }
        for (i = 0; i < sizeof set.tp; i++)
            ((uint8_t *)set.tp)[i] = ((uint8_t *)sq.tp2)[i] = 0x55u;
        return 1;
    }
    if (!strcmp(cmd, "mysound")) {       /* mysound N: the picked track's lead sound kept as MY SOUND N + 1, as SAVE kept it
                                          * up to 0.24 (KEEP THE SOUND; 0.25's SAVE keeps the jam): for the checks of what
                                          * a MY SOUND does on the tracks */
        int slot = (a ? atoi(a) : 0) % NKEPT;
        view_of(lead_trk());
        whole_take(&kept.s[slot]);
        view_load();
        kept.used[slot] = 1;
        set.ts[lead_trk()].name = (uint8_t)(SOUND_OWN + slot);
        changed();
        sq_changed();
        save_settings();
        return 1;
    }
    if (!strcmp(cmd, "dkb8_record")) {   /* dkb8_record: the settings saved as 0.19 kept them (DKB8: no one logic's
                                          * block, each track's REVERB SEND not there), for a reboot to read */
        static settings_t o;
        int t;
        o = set;
        o.magic = SET_MAGIC8;
        o.size = SET8_SIZE;
        for (t = 0; t < DAB_NPART; t++)
            o.par[P_RSEND + t] = 0;
        if (plat_store_save(OBJ_LIVE, &o, SET8_SIZE)) {   /* (0.25: where the settings are now) */
            printf("FAIL dkb8_record: not saved\n");
            host_fail_n++;
        }
        return 1;
    }
    if (!strcmp(cmd, "shown")) {         /* shown TEXT: the screen's message now (its top line) has TEXT in it (0.26) */
        char want[96];
        const char *w = plat_host_line + 5;
        int k = 0, on = ui.msg_until && ms_now < ui.msg_until;
        while (*w == ' ')
            w++;
        while (w[k] && w[k] != '\n' && w[k] != '\r' && k < 95) {
            want[k] = w[k];
            k++;
        }
        while (k > 0 && want[k - 1] == ' ')
            k--;
        want[k] = 0;
        if (!on || !strstr(ui.msg, want)) {
            printf("FAIL shown \"%s\", the screen says \"%s\"\n", want, on ? ui.msg : "");
            host_fail_n++;
        } else
            printf("  ok shown \"%s\"\n", ui.msg);
        return 1;
    }
    if (!strcmp(cmd, "answer_line")) {   /* answer_line TEXT: (0.37) the ANSWER picture's last line is TEXT, the
                                          * picture on the screen (the EDIT page's ANSWER rows) */
        char x[64] = "", want[96];
        const char *w = plat_host_line + 11;
        int k = 0, up = !ui.fresh && !arp_panel_up() && !ui.save && ui.page == PG_EDIT && ui.row[PG_EDIT] >= ANS_ROW;
        while (*w == ' ')
            w++;
        while (w[k] && w[k] != '\n' && w[k] != '\r' && k < 95) {
            want[k] = w[k];
            k++;
        }
        while (k > 0 && want[k - 1] == ' ')
            k--;
        want[k] = 0;
        if (up)
            an_foot(x);
        if (strcmp(x, want)) {
            printf("FAIL answer_line \"%s\", wanted \"%s\"%s\n", x, want, up ? "" : " (the ANSWER picture is not up)");
            host_fail_n++;
        } else
            printf("  ok answer_line \"%s\"\n", x);
        return 1;
    }
    if (!strcmp(cmd, "held")) {          /* held TEXT: the held step's line on the screen is TEXT (no step held: "") */
        char x[72] = "", y[72], want[96];
        const char *w = plat_host_line + 4;
        int k = 0;
        while (*w == ' ')
            w++;
        while (w[k] && w[k] != '\n' && w[k] != '\r' && k < 95) {
            want[k] = w[k];
            k++;
        }
        while (k > 0 && want[k - 1] == ' ')
            k--;
        want[k] = 0;
        if (step_held())
            step_words(picked(), ui.sstep, x, y);
        if (strcmp(x, want)) {
            printf("FAIL held line \"%s\", wanted \"%s\"\n", x, want);
            host_fail_n++;
        } else
            printf("  ok held \"%s\"\n", x);
        return 1;
    }
    if (!strcmp(cmd, "hash_keep")) {     /* hash_keep: everything kept, remembered for "expect hash_same 1" */
        host_hash_kept = host_hash();
        return 1;
    }
    if (!strcmp(cmd, "panel_cal")) {     /* panel_cal HEX: the panel's calibration in the flash (OBJ_PANEL, the
                                          * platform's), as an FM-1 set up with OCT- and OCT+ has it (expect panel_cal) */
        uint8_t w[64];
        uint32_t n = 0;
        while (n < sizeof w && isxdigit((unsigned char)a[2u * n]) && isxdigit((unsigned char)a[2u * n + 1u])) {
            char h[3] = {a[2u * n], a[2u * n + 1u], 0};
            w[n++] = (uint8_t)strtoul(h, 0, 16);
        }
        if (!n || plat_store_save(OBJ_PANEL, w, n)) {
            printf("FAIL panel_cal: not saved\n");
            host_fail_n++;
        }
        return 1;
    }
    if (!strcmp(cmd, "state_keep")) {    /* state_keep N: everything a start makes, for "expect state_sameN 1" */
        host_state[atoi(a) & 3] = host_state_hash();
        return 1;
    }
    if (!strcmp(cmd, "maqam_try")) {     /* maqam_try NOTES: a line read as dabke_maqamat.h's are (expect try_bad ...) */
        const char *w = plat_host_line + 9;
        char line[96];
        int k = 0;
        while (*w == ' ')
            w++;
        while (w[k] && w[k] != '\n' && w[k] != '\r' && k < 95) {
            line[k] = w[k];
            k++;
        }
        line[k] = 0;
        host_try_bad = dabke_host_maqam_try(line, &host_try_root, &host_try_scale, &host_try_flat);
        printf("  maqam_try \"%s\": tonic %d, scale %03X, flat %03X, %d not read\n", line, host_try_root, host_try_scale,
               host_try_flat, host_try_bad);
        return 1;
    }
    if (!strcmp(cmd, "flash_same")) {    /* flash_same A B: two flash_dump images the same outside DABKE's own objects'
                                          * sectors (the settings, the sequencer's part, the kept sounds): another
                                          * firmware's data, the panel's calibration and the rest as they were */
        static uint8_t fa[0x100000], fb[0x100000];
        static const uint32_t MAP[OBJ_NOBJ] = APP_STORE_MAP;
        const char *nm[2] = {a, b};
        uint8_t *buf[2] = {fa, fb};
        uint32_t i, out = 0, own = 0;
        int j;
        for (j = 0; j < 2; j++) {
            char path[400];
            FILE *f;
            if (!strncmp(nm[j], "out:", 4))
                snprintf(path, sizeof path, "%s/%s", plat_host_dir, nm[j] + 4);
            else
                snprintf(path, sizeof path, "%s", nm[j]);
            f = fopen(path, "rb");
            if (!f || fread(buf[j], 1, 0x100000, f) != 0x100000) {
                printf("FAIL flash_same: no 1 MiB image at %s\n", nm[j]);
                host_fail_n++;
                if (f)
                    fclose(f);
                return 1;
            }
            fclose(f);
        }
        for (i = 0; i < 0x100000u; i++) {
            int mine = (i - MAP[OBJ_SETTINGS] < 0x2000u) || (i - MAP[OBJ_SEQ] < 0x2000u) || (i - MAP[OBJ_KEPT] < 0x2000u) ||
                       (i - MAP[OBJ_LIVE] < 0x2000u) || (i - MAP[OBJ_LAST] < 0x2000u) || (i - MAP[OBJ_JAM0] < 0x2000u) ||
                       (i - MAP[OBJ_JAM1] < 0x2000u) || (i - MAP[OBJ_JAM2] < 0x2000u) ||
                       (i - MAP[OBJ_JAM3] < 0x2000u);   /* (0.25: the simulator's places of the pool's objects; 0.26
                                         * four places) */
            if (fa[i] != fb[i]) {
                if (mine)
                    own++;
                else {
                    if (!out)
                        printf("  first byte changed outside DABKE's objects: %05X\n", i);
                    out++;
                }
            }
        }
        if (out) {
            printf("FAIL flash_same %s %s: %u bytes changed outside DABKE's objects\n", a, b, out);
            host_fail_n++;
        } else
            printf("  ok flash_same: nothing changed outside DABKE's objects (%u bytes changed in them)\n", own);
        return 1;
    }
    if (!strcmp(cmd, "cpu")) {           /* cpu PCT: the FM-1 as if PCT % as slow as the guard first assumes */
        dabke_host_cpu(atoi(a));
        return 1;
    }
    if (!strcmp(cmd, "an_mark")) {       /* (0.28) an_mark: ANSWER's counts from here (anN_n, an_echoes ...) */
        int k;
        for (k = 0; k < 3; k++)
            host_an[k] = dabke_host_answer(k, 0);
        for (k = 0; k < 11; k++)
            host_an[3 + k] = dabke_host_answer(0, 20 + k);
        for (k = 0; k < 4; k++)
            host_an[14 + k] = dabke_host_answer(0, 32 + k);
        host_an[18] = dabke_host_answer(0, 39);
        host_an[19] = dabke_host_answer(0, 40);
        host_an[20] = dabke_host_answer(0, 41);
        host_an[21] = dabke_host_answer(0, 42);
        return 1;
    }
    if (!strcmp(cmd, "batt")) {          /* (0.46) batt N: the battery's reading (0: none yet, -1: a USB host powers the FM-1) */
        bt46_host = atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "overload")) {      /* (0.33) overload: the FM-1's main loop read a render over 90 % of its time
                                          * (app_overload) */
        dabke_overload();
        return 1;
    }
    if (!strcmp(cmd, "adelay")) {        /* (0.32) adelay N: ANSWER's DELAY as its knob would (0 TOGETHER .. 3 WIDE) */
        an_put(A_DLY, atoi(a));
        an_send();
        sq_changed();
        return 1;
    }
    if (!strcmp(cmd, "an_v29")) {        /* (0.30) an_v29: ANSWER's values as 0.28 and 0.29 kept them (without 0.30's mark),
                                          * to be saved so (the session's next save) */
        mvs.rsv[1] &= (uint8_t)~AN_V30;
        sq_changed();
        return 1;
    }
    if (!strcmp(cmd, "loadpct")) {       /* (0.28) loadpct PCT: the platform's load as if PCT % (the load's guard and
                                          * ANSWER's line); -1: as it reads; (0.29) "loadpct fm1": as the FM-1 would read
                                          * it (the plan's time at the speed "cpu" sets), the guard's and ANSWER's */
        dabke_host_load(!strcmp(a, "fm1") ? -2 : atoi(a));
        return 1;
    }
    return 0;
}
#endif

/* ---- (0.45) FIXES (the panel's; the engine's are at dabke.c's end): each called where 0.44 made the call, at the file's
 * very end, its work written into it, so 0.44's own functions stay as they were, where they were (dabke.h DAB45_CODE)
 * ---- */
#ifdef PLAT_HOST
#define DAB45_INL inline __attribute__((always_inline))
#else
#define DAB45_INL __attribute__((section(".dab45_text"), disable_tail_calls)) inline __attribute__((always_inline))
#endif

/* The whole level as push_all sends it: the MIDImix's master fader's, where it stands. Up to 0.44 it was full, and
 * nothing sent the fader's again: a jam loaded (a place, L, NEW) with the fader down played at full level until the fader
 * was moved, the home page still saying MIDIMIX MASTER and its value. Sent right the first time, never full and then the
 * fader's: the two would be a moment apart, and heard. At a start, START FRESH and a restore push_all runs before the
 * fader is set (app_init: ui.mix_lvl 100, then ui.last_dbl 1, never 0 again): full, as ever */
static DAB45_INL void master45w(float v)
{
    dabke_master(ui.last_dbl && ui.mix_lvl < 100 ? (float)ui.mix_lvl * 0.01f : v);
}
DAB45_CODE void master45(float v) { master45w(v); }

/* A jam just loaded, all of it, to the engine (jam_apply), then what 0.44 did not see to:
 * - L: the jam he was in is in L's place in the flash by now (jam_load), and the one that was there nowhere but in the
 *   RAM: the session is saved here, in the silence of the load (two objects more to write). Up to 0.44 it waited for a
 *   quiet moment, which a jam that plays on does not give: the power off before it and L's jam was lost. (The tracks REC
 *   held in it are saved as a power-off keeps them, PLAY brings them back)
 * - Room in the engine's queue (511 messages; push_all alone sends 477) for what comes after: the loops stopped, the
 *   latched arpeggios' notes, the notes REC held, the rhythm's start, the first locks. Not enough: the engine's next block
 *   is waited for (it takes them all, within 6 ms; 30 ms and it goes on without). Up to 0.44 the last of them were lost:
 *   the rhythm did not start, notes held could not be let go, locks were missing. A jam that fits never waits */
static DAB45_INL void push_all45w(void)
{
    int t, i, n, need = 12;                  /* (ANSWER, the rhythm, and a knob or a key in the same moment) */
    push_all();
    if (ui.slot == KEEP_L) {
        set_dirty = sq_dirty = 1;
        save_settings();                     /* (it cannot be written: jam_apply leaves it to the next quiet moment) */
    }
    for (t = 0; t < DAB_NTRK; t++) {
        if (jx.loop_off >> t & 1u)
            need++;
        if (set.tarp >> t & 1u)
            need += jx.arpn[t] + 1;
        if (set.x.frz >> t & 1u)
            need += 2 * set.x.frz_n[t] + 1;
    }
    for (i = n = 0; i < DAB_NLOCK && n < 16; i++)
        if (sq.lock[i])
            n++;
    if (dabke_room45() < need + n) {
#ifdef PLAT_HOST
        static int32_t lr[2u * APP_BLOCK];   /* (the simulator renders nothing inside a press: the block is run here) */
        for (n = 0; n < 4 && !dabke_idle(); n++)
            app_render(lr, APP_BLOCK, 0);
#else
        uint32_t t0 = fm1_ms;                /* (plat_ms's own count: a call of it from here would give it a body of its
                                              * own among 0.44's functions, and move them) */
        while (!dabke_idle() && fm1_ms - t0 < 30u)
            ;                                /* (the audio interrupt takes them) */
#endif
    }
}
DAB45_CODE void push_all45(void) { push_all45w(); }

#include "batt46.h"                          /* (0.46) the battery's number: last, so everything before it keeps its place */
#include "keep47.h"                          /* (0.47) a jam loaded keeps the tempo that played: after it, the same way */
