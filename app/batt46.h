/* (0.46) THE BATTERY'S NUMBER, small and grey, on the home page at the right of the row's dots: "80%" in tens, "LOW" under
 * ten (red), "CHG" while a USB host (a computer, a phone) powers the FM-1, nothing before the first reading. The owner,
 * 12-18: "does the battery could be number only ... just small so I know how much battery it have?" As COMBO 0.61's
 * (its batt61.h: the same numbers, measured on his FM-1).
 * The reading is the platform's own (device/plat_fm1.c batt_raw: the battery's divider, ten a second, smoothed), never
 * read here again: no ADC access, no interrupt, nothing of the sound. His FM-1 reads 625 after a night on USB, a full
 * cell's 4.2 V; the tens follow a lithium cell's curve down from there (the stock firmware's three bars, 591, 561 and
 * 531, are 80, 50 and 10 here). About right, not a gauge: +-10. A step is taken every 5 s at most: down once the reading
 * is 3 under, up only by two steps (a cell rests back up after a loud passage), so it does not flicker.
 * The page is drawn again only when the number changes. Two old calls come here (app_frame's engine_watch, home_page's
 * glasses); code, constants and variables after everything 0.45 has (device/app.ld .dab46_text, .dab46_ro, .dab46_zero) */
#ifdef PLAT_HOST
#define B46_INL inline __attribute__((always_inline))
#define B46_READ() (bt46_host)
#else
#define B46_INL __attribute__((section(".dab46_text"), disable_tail_calls)) inline __attribute__((always_inline))
#define B46_READ() (usb.config && !usb.suspended ? -1 : (int)batt_raw)
#endif
static const int16_t B46_AT[10] DAB46_RO = {525, 539, 546, 552, 558, 565, 574, 585, 598, 613};   /* 10, 20 .. 100 % */
static struct { uint32_t at; int16_t avg; uint8_t shown; } bt46 DAB46_BSS;   /* shown: 0 nothing, 1 LOW, 2..11 10..100 %, 12 CHG */

static B46_INL void batt46(void)
{
    int r, n, i;
    if (bt46.at && ms_now - bt46.at < (bt46.shown ? 5000u : 500u))
        return;
    bt46.at = ms_now | 1u;
    r = B46_READ();
    if (r <= 0) {
        n = r ? 12 : 0;
        bt46.avg = 0;
    } else {
        bt46.avg = (int16_t)(bt46.avg ? bt46.avg + (r * 8 - bt46.avg) / 4 : r * 8);
        r = bt46.avg >> 3;
        n = 1;
        for (i = 0; i < 10; i++)
            n += r >= B46_AT[i];
        i = bt46.shown;
        if (i && i < 12 && (n == i + 1 || (n == i - 1 && r > B46_AT[n - 1] - 3)))
            n = i;
    }
    if (n != bt46.shown) {
        bt46.shown = (uint8_t)n;
        if (ui.page == PG_HOME && !ui.seq && !ui.save)
            ui.ver++;                        /* (the page whole, once, as after any change shown) */
    }
}
static B46_INL void frame46w(void)           /* app_frame's: what the engine says, then the battery */
{
    engine_watch();
    batt46();
}
static B46_INL void glasses46w(const uint16_t *ids, int arp)   /* the home page's: the battery's number (not on the step view,
                                              * whose dots and words are others), then its glasses */
{
    char b[8];
    int n = bt46.shown, i = 0;
    if (n && !ui.seq && in_strip(HM_FOOT_Y - 6, HM_FOOT_Y + 7)) {
        if (n == 1 || n == 12) {
            b[0] = n == 1 ? 'L' : 'C';
            b[1] = n == 1 ? 'O' : 'H';
            b[2] = n == 1 ? 'W' : 'G';
            i = 3;
        } else {
            if (n == 11)
                b[i++] = '1';
            b[i++] = (char)(n == 11 ? '0' : '0' + n - 1);
            b[i++] = '0';
            b[i++] = '%';
        }
        b[i] = 0;
        TX(b, 139, HM_FOOT_Y + 4, 0, n == 1 ? K_RED : K_GR, 0, 40);
    }
    glasses(ids, arp);
}
#ifdef PLAT_HOST
static int bt46_now(void) { return bt46.shown; }     /* (the simulator's "expect batt") */
#endif
DAB46_CODE void frame46(void) { frame46w(); }        /* (external, only their workers, so the old callers keep their */
DAB46_CODE void glasses46(const uint16_t *ids, int arp) { glasses46w(ids, arp); }   /* instructions, their arguments passed as before) */
