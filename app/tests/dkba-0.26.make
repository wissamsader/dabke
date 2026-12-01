# How app/tests/dkba-0.26.bin and dkbk-0.26.bak were made, with 0.26's simulator (its source: backups/release-0.26-before-
# move-1201), from the repository's root: DABKE_0.26_HOST app/tests/dkba-0.26.make OUTDIR (not a test of this version: .make)
# (0.26's simulator) his FM-1 as 0.26 leaves it, for app/tests/upgrade026.txt: from 0.25's (app/tests/dkba-0.25.bin:
# the session at 150 with a loop on track 1, MY SOUNDs 1 and 2, jams in places 1 (150), 2 (154) and L), his kind of
# session: track 1 on MY SOUND 1, Bayati on D, Malfuf at 102, track 3's LOW up; a jam kept in place 3 (Malfuf 102) and
# place 4 (Malfuf 108); the session saved. Then the flash (dkba-0.26.bin) and a USB backup of it (dkbk-0.26.bak)
flash_load app/tests/dkba-0.25.bin
reboot
wait 900
expect sound 101
expect jam_used 19
listen
turn SELECT -1
wait 60
expect sound 100
said TRACK 1: MY SOUND 1
turn PRESET 8
wait 60
expect rhythm 8
expect tempo 120
turn ALGO -9
wait 60
expect tempo 102
press SEL
tapkey w2
release SEL
wait 60
expect track 3
tap FX
wait 60
tap FX
wait 60
expect page 2
expect row 1
turn K1 5
wait 60
expect par57 10
press SEL
tapkey w0
release SEL
wait 60
expect track 1
tap HOME
wait 60
tap SAVE
wait 60
expect slot 2
tap SAVE
wait 100
said KEPT IN 3:
expect jam_used 23
turn ALGO 3
wait 60
expect tempo 108
tap SAVE
wait 60
expect slot 3
tap SAVE
wait 100
said KEPT IN 4:
expect jam_used 31
turn ALGO -3
wait 60
expect tempo 102
wait 6000
expect dirty 0
expect stored_seq 1936
expect stored_live 3840
flash_dump out:dkba-0.26.bin
backup out:dkbk-0.26.bak
wait 100
expect dirty 0
