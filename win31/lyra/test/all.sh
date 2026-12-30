#!/bin/sh
# all.sh [DIR] - the players on this computer: music of every kind, and damaged files.  Needs gcc, numpy, libopenmpt.
# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
cd "$(dirname "$0")/.." || exit 1; d=${1:-$(mktemp -d)}; mkdir -p "$d/f"
src="$PWD/test/host.c song.c mod.c wav.c opl.c synth.c"; w="-DHOST -Wall -Wextra -Wno-parentheses -Wno-sign-compare"
gcc $w -O2 -o "$d/host" $src || exit 1
gcc $w -O1 -g -fsanitize=address,undefined -fno-sanitize=shift -o "$d/hostsan" $src || exit 1
python3 test/songs.py "$d/host" "$d/f" & p=$!; python3 test/adlib.py "$d/host" "$d/f" & p="$p $!"; bad=0; for i in $p; do wait $i || bad=1; done
p=""; for i in 1 2 3 4 5 6; do python3 test/fuzz.py "$d/hostsan" "$d/f" $((i + ${SEED:-0})) ${COUNT:-400} & p="$p $!"; done; for i in $p; do wait $i || bad=1; done
[ $bad = 0 ] && echo "all right" || { echo "WRONG"; exit 1; }
