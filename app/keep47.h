/* (0.47) A JAM LOADED FROM SAVE KEEPS THE TEMPO (the owner, 12-22: "when i change the project the tempo stay the same as the
 * one i was playing"). A place, L or NEW loaded from KEEP THE JAM takes the tempo that played last; its own only when no
 * rhythm has played since the power-on. The place is not touched, SAVE keeps what plays, the power-on's own jam and a restore
 * come back at their own tempo, a rhythm chosen brings its own as before. As COMBO 0.62's keep62.h and THAI 0.24's tempo_kept.
 * "A rhythm has played": ui.beat_at, which engine_watch sets with each beat the engine counts, 0 until the first.
 * "The tempo that played": jam_load and jam_new pack the jam he is in into L first (live_to_l41), or load nothing; so when
 * the new jam is made sane (jam_apply, before anything goes to the engine) L's tempo is the one that was set. The engine
 * never has the other one.
 * LOADED 2: the rhythm and the tempo that plays, not the place's own (the SAVE page's list keeps showing that).
 * Two old calls come here: jam_apply's of seq_sane41, jam_load's of jam_label. Code after everything 0.46 has
 * (device/app.ld .dab47_text); no variable of its own */
#ifdef PLAT_HOST
#define K47_INL inline __attribute__((always_inline))
#else
#define K47_INL __attribute__((section(".dab47_text"), disable_tail_calls)) inline __attribute__((always_inline))
#endif
static K47_INL void sane47w(void)            /* jam_apply's: the tempo, then PRESSURE SENS and the steps as before */
{
    if (ui.beat_at)
        set.par[P_TEMPO] = jam_tempo[KEEP_L];
    seq_sane41();
}
static K47_INL void label47w(int p, char *b)   /* jam_load's: place p's rhythm and the tempo it is about to have */
{
    int16_t own = jam_tempo[p];
    if (ui.beat_at)
        jam_tempo[p] = set.par[P_TEMPO];
    jam_label(p, b);
    jam_tempo[p] = own;
}
DAB47_CODE void seq_sane47(void) { sane47w(); }   /* (external, only their workers: 0.46's rule) */
DAB47_CODE void jam_label47(int p, char *b) { label47w(p, b); }
