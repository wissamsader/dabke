# How app/tests/dkba-0.27.bin was made, with 0.27's simulator (its source: backups/release-0.27-before-answer-1201), from
# the repository's root: DABKE_0.27_HOST app/tests/dkba-0.27.make OUTDIR (not a test of this version: .make)
# (0.27's simulator) his FM-1 as 0.27 leaves it, for app/tests/upgrade027.txt: from 0.26's (app/tests/dkba-0.26.bin: his
# session, track 1 on MY SOUND 1, Bayati on D, Malfuf at 102, a loop on track 1, MY SOUNDs 1 and 2, jams in the four
# places and L), MOVE set on the MIDImix's MOVE layer: track 1's PAN half left (LEFT 50), track 5's CHOP DEPTH 60 at 1/8;
# the jam kept in place 1 with it; the session saved. Then the flash (dkba-0.27.bin)
flash_load app/tests/dkba-0.26.bin
reboot
wait 900
expect sound 100
expect jam_used 31
listen
midi 90 1B 7F
midi 90 1B 7F
wait 60
expect mix_layer 2
midi B0 10 20
wait 60
expect mvpan0 -25
midi B0 2F 20
wait 60
expect mvspd4 1
midi B0 30 4C
wait 60
expect mvdep4 60
midi 90 1B 7F
midi 90 1B 7F
wait 60
expect mix_layer 0
tap SAVE
wait 60
expect slot 0
tap SAVE
wait 100
tap SAVE
wait 100
said KEPT IN 1
tap HOME
wait 60
wait 6000
expect dirty 0
expect stored_seq 1972
expect stored_live 3840
expect jam_mv0 36
flash_dump out:dkba-0.27.bin
wait 100
