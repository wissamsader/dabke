# How app/tests/dkba-0.40.bin was made, with 0.40's simulator (its source: the tag v0.40, or
# backups/release-0.40-before-pressure-1204), from the repository's root:
#   DABKE_0.40_HOST app/tests/dkba-0.40.make OUTDIR   (not a test of this version: .make)
# His FM-1 as 0.40 leaves it: his session from 0.27's (app/tests/dkba-0.27.bin: MY SOUNDs, jams in the four places
# and L, MOVE), then his 12-03 setup (the commands of app/tests/cores_his_setup.txt, without its checks), every knob
# of every page's rows turned (+1 on track 1, -2 on track 3), the jam kept by 0.40 in places 1 and 3, the session
# saved. Then the whole flash. For app/tests/lean.txt (0.41): every value as 0.40 reads it, PRESSURE SENS +2
flash_load app/tests/dkba-0.27.bin
reboot
wait 900
listen
listen
loadpct fm1
cpu 229
turn PRESET 8
wait 50
turn ALGO -9
wait 50
tap EDIT
tap EDIT
tap EDIT
tap EDIT
tap EDIT
tap EDIT
wait 50
turn K2 -10
wait 30
turn K3 -8
wait 30
tap HOME
wait 50
tap PLAY
wait 3000
press SEL
tapkey w5
release SEL
wait 30
tap SEQ
wait 30
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tap SEQ
wait 30
press SEL
tapkey w7
release SEL
wait 30
tap SEQ
wait 30
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tapkey 0
wait 117
tapkey 2
wait 117
tap SEQ
wait 30
wait 3000
press SEL
tapkey w3
release SEL
wait 30
key 0 down 90
key 4 down 90
key 7 down 90
key 11 down 90
wait 100
tap REC
wait 60
key 0 up
key 4 up
key 7 up
key 11 up
wait 3000
press SEL
tapkey w2
release SEL
wait 30
tap ARP
wait 30
key 9 down 90
key 12 down 90
key 16 down 90
key 19 down 90
wait 100
tap REC
wait 60
key 9 up
key 12 up
key 16 up
key 19 up
wait 3000
tap EDIT
tap EDIT
tap EDIT
tap EDIT
tap EDIT
wait 50
turn K1 2
wait 50
turn K2 2
wait 50
tap HOME
wait 3000
press SEL
tapkey w0
release SEL
wait 50
tap ENV
wait 30
turn K2 2
wait 30
tap HOME
wait 500
key 0 down 100
key 4 down 100
key 7 down 100
key 11 down 100
wait 740
key 0 up
key 4 up
key 7 up
key 11 up
wait 10
key 2 down 100
key 5 down 100
key 9 down 100
key 12 down 100
wait 740
key 2 up
key 5 up
key 9 up
key 12 up
wait 10
key 4 down 100
key 7 down 100
key 11 down 100
key 14 down 100
wait 740
key 4 up
key 7 up
key 11 up
key 14 up
wait 10
key 5 down 100
key 9 down 100
key 12 down 100
key 16 down 100
wait 740
key 5 up
key 9 up
key 12 up
key 16 up
wait 10
key 0 down 100
key 4 down 100
key 7 down 100
key 11 down 100
wait 740
key 0 up
key 4 up
key 7 up
key 11 up
wait 10
key 2 down 100
key 5 down 100
key 9 down 100
key 12 down 100
wait 740
key 2 up
key 5 up
key 9 up
key 12 up
wait 10
key 4 down 100
key 7 down 100
key 11 down 100
key 14 down 100
wait 740
key 4 up
key 7 up
key 11 up
key 14 up
wait 10
key 5 down 100
key 9 down 100
key 12 down 100
key 16 down 100
wait 740
key 5 up
key 9 up
key 12 up
key 16 up
wait 10
wait 1000
key 0 down 100
key 2 down 100
key 4 down 100
key 5 down 100
key 7 down 100
key 9 down 100
key 12 down 100
wait 150
key 14 down 100
wait 150
key 16 down 100
wait 150
key 17 down 100
wait 150
key 19 down 100
wait 150
key 12 up
key 21 down 100
wait 150
key 14 up
key 23 down 100
wait 150
key 16 up
key 24 down 100
wait 150
key 17 up
key 26 down 100
wait 150
key 19 up
key 12 down 100
wait 150
key 21 up
key 14 down 100
wait 150
key 23 up
key 16 down 100
wait 150
key 24 up
key 17 down 100
wait 150
key 26 up
key 19 down 100
wait 150
key 12 up
key 21 down 100
wait 150
key 14 up
key 23 down 100
wait 150
key 16 up
key 24 down 100
wait 150
key 17 up
key 26 down 100
wait 150
key 19 up
key 12 down 100
wait 150
key 21 up
key 14 down 100
wait 150
key 23 up
key 16 down 100
wait 150
key 24 up
key 17 down 100
wait 150
key 26 up
key 19 down 100
wait 150
key 12 up
key 21 down 100
wait 150
key 14 up
key 23 down 100
wait 150
key 16 up
key 24 down 100
wait 150
key 17 up
key 26 down 100
wait 150
key 19 up
key 12 down 100
wait 150
key 21 up
key 14 down 100
wait 150
key 23 up
key 16 down 100
wait 150
key 24 up
key 17 down 100
wait 150
key 26 up
key 19 down 100
wait 150
key 12 up
key 21 down 100
wait 150
key 14 up
key 23 down 100
wait 150
key 16 up
key 24 down 100
wait 150
key 17 up
key 26 down 100
wait 150
key 19 up
key 12 down 100
wait 150
key 21 up
key 14 down 100
wait 150
key 23 up
key 16 down 100
wait 150
key 24 up
key 17 down 100
wait 150
key 26 up
key 12 up
key 14 up
key 16 up
key 17 up
key 0 up
key 2 up
key 4 up
key 5 up
key 7 up
key 9 up
wait 1000
press SEL
tapkey w0
release SEL
wait 400
press SEL
tapkey w1
release SEL
wait 400
press SEL
tapkey w2
release SEL
wait 400
press SEL
tapkey w3
release SEL
wait 400
press SEL
tapkey w4
release SEL
wait 400
press SEL
tapkey w5
release SEL
wait 400
press SEL
tapkey w6
release SEL
wait 400
press SEL
tapkey w7
release SEL
wait 400
press SEL
tapkey w0
release SEL
wait 400
press SEL
tapkey w1
release SEL
wait 400
press SEL
tapkey w2
release SEL
wait 400
press SEL
tapkey w3
release SEL
wait 400
press SEL
tapkey w4
release SEL
wait 400
press SEL
tapkey w5
release SEL
wait 400
press SEL
tapkey w6
release SEL
wait 400
press SEL
tapkey w7
release SEL
wait 400
press SEL
tapkey w0
release SEL
wait 1000
tap PLAY
wait 600
settle
wait 300
tap SEL
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap SEL
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
tap FX
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap FX
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap FX
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap FX
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap FX
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap FX
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap FX
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap FX
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
tap ENV
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap ENV
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap ENV
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap ENV
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap ENV
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap ENV
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
tap LFO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap LFO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap LFO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap LFO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
tap GLO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap GLO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap GLO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap GLO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap GLO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap GLO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap GLO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap GLO
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
tap EDIT
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap EDIT
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap EDIT
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap EDIT
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap EDIT
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap EDIT
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
tap HOME
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
turn K1 1
wait 40
turn K2 1
wait 40
turn K3 1
wait 40
turn K4 1
wait 40
tap HOME
wait 60
press SEL
tapkey w2
release SEL
wait 60
tap SEL
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap SEL
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
tap FX
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap FX
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap FX
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap FX
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap FX
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap FX
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap FX
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap FX
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
tap ENV
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap ENV
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap ENV
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap ENV
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap ENV
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap ENV
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
tap LFO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap LFO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap LFO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap LFO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
tap GLO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap GLO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap GLO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap GLO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap GLO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap GLO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap GLO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap GLO
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
tap EDIT
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap EDIT
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap EDIT
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap EDIT
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap EDIT
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap EDIT
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
tap HOME
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
turn K1 -2
wait 40
turn K2 -2
wait 40
turn K3 -2
wait 40
turn K4 -2
wait 40
tap HOME
wait 60
press SEL
tapkey w0
release SEL
wait 60
tap SAVE
wait 100
tap SAVE
wait 100
tap SAVE
wait 600
tap HOME
wait 100
tap SAVE
wait 100
turn SELECT 2
wait 60
tap SAVE
wait 100
tap SAVE
wait 600
tap HOME
wait 100
wait 6000
expect dirty 0
expect jam_used >0
flash_dump out:dkba-0.40.bin
