#!/bin/sh
# all.sh DIR FONTS [SECONDS] - the engine of Folio on this computer.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
t=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; d=$(cd "$1" && pwd); f=$(cd "$2" && pwd); s=${3:-20}; cd "$t/.."
g="gcc -DHOST -Wall -Wextra -Wno-misleading-indentation -Wno-parentheses -Wno-sign-compare -shared -fPIC -Wl,-Bsymbolic"; src="test/host.c text.c lay.c io.c docx.c rtf.c md.c pdf.c"
$g -O2 -o "$d/doc.so" $src & $g -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=all -o "$d/docsan.so" $src; wait
san() { LD_PRELOAD=$(gcc -print-file-name=libasan.so) ASAN_OPTIONS=detect_leaks=0 python3 "$@"; }
{
python3 test/edit.py "$d/doc.so" 1 "$s" & san test/edit.py "$d/docsan.so" 2 "$s" & python3 test/lay.py "$d/doc.so" "$f" 1 "$s" & python3 test/keep.py "$d/doc.so" "$f" 1 "$s" & san test/keep.py "$d/docsan.so" "$f" 2 "$s" &
if python3 -c 'import markdown_it' 2>/dev/null; then python3 test/md.py "$d/doc.so" "$f" "$d/md" 1 "$s" & san test/md.py "$d/docsan.so" "$f" "$d/md2" 2 "$s" & else echo "Markdown not tested: python3 has no markdown_it"; fi
python3 test/low.py "$d/doc.so" 1 & python3 test/files.py "$d/doc.so" "$f" "$d/files" 1 "$s" & san test/files.py "$d/docsan.so" "$f" "$d/files" 2 "$s" & python3 test/office.py "$d/doc.so" "$f" "$d/office" 1 4 & wait
} 2>&1 | tee "$d/log"; ! grep -qE 'BAD|ERROR|Error|runtime error' "$d/log"
