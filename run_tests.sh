#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 STUDIOMORPHIK
# DABKE's tests in the host simulator, from the repository's root. Build the simulator first:
#   python3 base/tools/build.py app --host
#   ./run_tests.sh [OUTDIR]
set -e
cd "$(dirname "$0")"
H=app/build/host/dabke_host
[ -x "$H" ] || { echo "no simulator: python3 base/tools/build.py app --host"; exit 1; }
OUT="${1:-app/build/host}"
mkdir -p "$OUT"
fail=0
for t in app/tests/*.txt; do
    n=$(basename "$t" .txt)
    if "$H" "$t" "$OUT" > "$OUT/$n.log" 2>&1; then
        echo "ok    $n  ($(grep -c '^ *ok ' "$OUT/$n.log") checks)"
    else
        echo "FAIL  $n  (see $OUT/$n.log)"
        fail=1
    fi
done
# (0.25) the move of the saves into the pool, on the FM-1's own storage.c (app/tests/store_check.c); (0.26) 0.25's pool
# (app/tests/store25.c, 0.25's own store) taken over by 0.26's eight sectors, one run
BASE=base
[ -f "$BASE/device/storage.c" ] || BASE=../fm1-organ/fm1-base
if cc -O2 -std=c99 -w -I "$BASE/include" -I "$BASE" -I app -o "$OUT/store_check" app/tests/store_check.c app/tests/store25.c &&
   "$OUT/store_check" > "$OUT/store_check.log" 2>&1; then
    echo "ok    store_check  ($(grep -c ' ok$' "$OUT/store_check.log") checks)"
else
    echo "FAIL  store_check  (see $OUT/store_check.log)"
    fail=1
fi
# (0.25) the notes on two cores, the second core never trusted when it should not be (app/tests/cores_check.c), and the
# shed order (app/tests/shed_check.c); (0.27) MOVE, each track's PAN and CHOP (app/tests/move_check.c); (0.28) ANSWER, the
# note cloud: OFF as 0.27 to the bit, his notes never cut, no crackle (app/tests/answer_check.c); (0.43) POLY GLIDE, a
# note's slide never from one its voice no longer has (app/tests/poly_glide_check.c); (0.44) ARP ORDER MAQAM, the
# maqam's keys up and down from the lowest key held, each its key's pitch (app/tests/maqam_arp_check.c): dabke.c included
# whole in each
for c in cores_check shed_check move_check answer_check poly_glide_check maqam_arp_check; do
    if cc -O1 -std=c99 -w -DPLAT_HOST -I app -I "$BASE/include" -o "$OUT/$c" "app/tests/$c.c" -lm &&
       "$OUT/$c" > "$OUT/$c.log" 2>&1; then
        echo "ok    $c  ($(grep -c ' ok$' "$OUT/$c.log") checks)"
    else
        echo "FAIL  $c  (see $OUT/$c.log)"
        fail=1
    fi
done
# (0.28) ANSWER OFF: a busy session through the whole app recorded, its SHA-256 0.27's own (app/tests/off027.sess).
# (0.40) The drums made at once on the first core, as up to 0.39 ("drums2 0" before it): on two cores 0.40 makes them a
# block late on the second (app/tests/cores_check.c checks that sound against the first core's, block for block)
{ echo "drums2 0"; cat app/tests/off027.sess; } > "$OUT/off027_now.sess"
if "$H" "$OUT/off027_now.sess" "$OUT" > "$OUT/off027.log" 2>&1 &&
   [ "$(shasum -a 256 "$OUT/off027.wav" | cut -d' ' -f1)" = "$(cut -d' ' -f1 app/tests/off027.sha256)" ]; then
    echo "ok    off027  (1 checks: the session's sound 0.27's to the bit)"
else
    echo "FAIL  off027  (the session's sound is not 0.27's: $OUT/off027.wav)"
    fail=1
fi
exit $fail
