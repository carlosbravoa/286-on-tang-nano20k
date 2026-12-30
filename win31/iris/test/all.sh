#!/bin/sh
# all.sh [DIR] - the readers on this computer: every kind of file, and damaged ones.  Needs gcc, numpy, Pillow.
# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
cd "$(dirname "$0")/.." || exit 1; d=${1:-$(mktemp -d)}; mkdir -p "$d"
src="test/host.c jpeg.c png.c gif.c bmp.c scale.c input.c quant.c"; w="-DHOST -Wall -Wno-parentheses -Wno-misleading-indentation -Wno-array-bounds"
gcc $w -O2 -o "$d/host" $src || exit 1
gcc $w -O1 -g -fsanitize=address,undefined -fno-sanitize=shift -o "$d/hostsan" $src || exit 1
p=""; for i in 0 1 2 3 4 5; do python3 test/formats.py "$d/host" "$d/f" $i 6 & p="$p $!"; done; bad=0; for i in $p; do wait $i || bad=1; done
p=""; for i in 1 2 3 4 5 6; do python3 test/fuzz.py "$d/hostsan" "$d/f" $((i + ${SEED:-0})) ${COUNT:-2000} & p="$p $!"; done; for i in $p; do wait $i || bad=1; done
[ $bad = 0 ] && echo "all right" || { echo "WRONG"; exit 1; }
