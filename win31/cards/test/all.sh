#!/bin/sh
# all.sh [DIR [GAMES]] - the rules of both games, on this computer.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
here=$(cd "$(dirname "$0")" && pwd); d=${1:-$(mktemp -d)}; mkdir -p "$d"
for g in freecell spider; do
    gcc -DHOST -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wno-misleading-indentation -Wno-parentheses -shared -fPIC -o "$d/$g.so" "$here/../state.c" "$here/../$g.c" "$here/host.c"
done
p=; for s in 11 12 13 14 15 16; do ASAN_OPTIONS=detect_leaks=0 LD_PRELOAD=$(gcc -print-file-name=libasan.so) python3 "$here/rules.py" "$d/freecell.so" "$d/spider.so" $s "${2:-40}" & p="$p $!"; done
for i in $p; do wait "$i" || { echo WRONG; exit 1; }; done
echo all right
