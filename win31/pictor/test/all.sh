#!/bin/sh
# all.sh [DIR [SEED]] - the parts of Pictor on this computer, against models in numpy, Pillow and zipfile; damaged files; with the checks of
# memory of gcc.  Needs gcc, numpy, Pillow.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
cd "$(dirname "$0")/.." || exit 1; d=${1:-$(mktemp -d)}; s=${2:-1}; mkdir -p "$d"
src="test/host.c doc.c brush.c area.c edit.c view.c load.c save.c hotc.c test/script.c ../iris/input.c ../iris/png.c ../iris/jpeg.c ../iris/gif.c ../iris/bmp.c"
g="gcc -DHOST -DWITH_ALPHA -I../iris -w -shared -fPIC -Wl,-Bsymbolic"
$g -O2 -o "$d/pic.so" $src & $g -O1 -g -fsanitize=address,undefined -fno-sanitize=shift,alignment -o "$d/picsan.so" $src || exit 1; wait; test -f "$d/pic.so" || exit 1
asan=$(gcc -print-file-name=libasan.so); p=""; bad=0
run() { python3 "$@" & p="$p $!"; }
san() { LD_PRELOAD=$asan ASAN_OPTIONS=detect_leaks=0 python3 "$@" & p="$p $!"; }
for i in $s $((s + 1)); do run test/engine.py "$d/pic.so" $i 60; run test/edit.py "$d/pic.so" $i; run test/files.py "$d/pic.so" "$d/f" $i; done
i=$((s + 10)); san test/engine.py "$d/picsan.so" $i 25; san test/edit.py "$d/picsan.so" $i; san test/files.py "$d/picsan.so" "$d/f" $i 20
for i in $p; do wait $i || bad=1; done; [ $bad = 0 ] && echo "all right" || { echo "WRONG"; exit 1; }
