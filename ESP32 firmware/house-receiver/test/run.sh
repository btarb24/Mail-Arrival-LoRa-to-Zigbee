#!/bin/sh
# Builds the PC test and runs it, in parallel. Needs gcc (Linux, WSL or macOS).
# Usage: test/run.sh ["path to the hut firmware folder"]    CFLAGS=-DOLD_HUT for a hut before 1.9
cd "$(dirname "$0")" || exit 1
HUT="${1:-../../../Wio firmware/mailbox}"
B=${BUILD:-$(mktemp -d)}
build() {
    out=$1; shift
    for f in ../main/house.c ../main/wio.c ../main/cmac.c "$HUT/app.c" hut.c sim.c; do
        gcc -std=gnu11 -Wall -Wextra -O2 $CFLAGS "$@" -I"$HUT" -I../main -c "$f" -o "$B/$out-$(basename "$f").o" || exit 1
    done
    gcc "$@" "$B/$out"-*.o -o "$B/$out" || exit 1
}
build sim & P1=$!; build asan -g -fsanitize=address,undefined -fno-sanitize-recover & P2=$!
wait $P1 && wait $P2 || { echo "BUILD FAILED"; exit 1; }
"$B/sim" -f "$B/frames.txt" > "$B/1.log" 2>&1 & P1=$!
"$B/asan" -r 1 12 > "$B/2.log" 2>&1 & P2=$!
"$B/sim" -r 13 70 > "$B/3.log" 2>&1 & P3=$!
"$B/sim" -r 71 128 > "$B/4.log" 2>&1 & P4=$!
R=0; for p in $P1 $P2 $P3 $P4; do wait $p || R=1; done
cat "$B/1.log" "$B/2.log" "$B/3.log" "$B/4.log"
[ $R = 0 ] && echo "ALL GOOD" || echo "SOMETHING FAILED"
exit $R
