# How app/tests/dkba-0.42.bin was made, with 0.42's simulator (its source: the 0.42 release, or
# backup-0.42-before-polyglide-1209), from the repository's root:
#   DABKE_0.42_HOST app/tests/dkba-0.42.make OUTDIR   (not a test of this version: .make)
# His FM-1 as 0.42 leaves it: 0.40's flash (app/tests/dkba-0.40.bin: his session from 0.27's, his 12-03 setup, his jams),
# then his 12-09 case on 0.42: track 5 LEFT HAND VIOLIN, PLAY POLY as it comes, GLIDE 500 MS; track 1 (MIJWIZ, a lead
# sound) PLAY POLY, GLIDE 500 MS; that jam kept by 0.42 in place 2 (DABKE LEBANON 154 replaced), the session saved.
# Then the whole flash. For app/tests/poly_glide_kept.txt (0.43): every track's POLY GLIDE OFF as 0.43 reads it, every
# value as 0.42 reads it (hash_part1 to 3), 0.42's glide
flash_load app/tests/dkba-0.40.bin
reboot
wait 900
listen
expect tfam4 4
expect tidx4 0
press SEL
tapkey w4
release SEL
wait 30
expect track 5
turn SELECT 38
wait 60
expect tfam4 2
expect tidx4 3
expect sndc4_1 2
tap ENV
wait 30
expect page 3
expect row 0
tap ENV
tap ENV
wait 30
expect row 2
turn K3 100
wait 30
expect sndp4_13 100
tap HOME
wait 30
press SEL
tapkey w0
release SEL
wait 30
expect track 1
expect tfam0 0
tap ENV
wait 30
expect row 2
turn K3 100
wait 30
expect sndp0_13 100
tap ENV
tap ENV
tap ENV
tap ENV
wait 30
expect row 0
turn K2 2
wait 30
expect ch1 2
tap HOME
wait 30
tap SAVE
wait 60
turn SELECT 1
wait 60
expect slot 1
tap SAVE
wait 60
tap SAVE
wait 600
said KEPT IN 2:
expect save 0
tap HOME
wait 100
wait 6000
expect dirty 0
expect jam_used 31
expect hash_part1 251
expect hash_part2 7674
expect hash_part3 8628
flash_dump out:dkba-0.42.bin
