#!/bin/sh
# build.sh OUTDIR - LYRA.EXE, with Open Watcom 2 (WATCOM = its directory).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
: "${WATCOM:?set WATCOM to the directory of Open Watcom 2}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; out=$(cd "$1" && pwd); obj=$out-obj; mkdir -p "$obj"; cd "$obj"; rm -f ./*.o
export WATCOM PATH="$WATCOM/binl64:$PATH" INCLUDE="$WATCOM/h/win:$WATCOM/h" EDPATH="$WATCOM/eddat"
cc="wcc -zq -mm -2 -bt=windows -s -wx -wcd=303 -ox"
for f in song mod wav opl synth bars; do $cc -fo=$f.o "$here/$f.c" & done
$cc -zW -fo=lyra.o "$here/lyra.c" & $cc -zW -zu -fo=adlib.o "$here/adlib.c" & wait
wasm -zq -2 -mm -fo=hot.o "$here/hot.asm"
for f in song mod wav opl synth bars lyra adlib hot; do test -f $f.o; done
wrc -q -r -bt=windows -i="$here" -i="$WATCOM/h/win" -fo=lyra.res "$here/lyra.rc"
wlink op q sys windows op stack=10k,heapsize=2k op map,static name "$out/LYRA.EXE" \
    file song.o,mod.o,wav.o,opl.o,synth.o,bars.o,hot.o,adlib.o,lyra.o lib commdlg,shell,mmsystem segment type code preload fixed op res=lyra.res
sed 's/$/\r/' "$here/lyra.txt" > "$out/LYRA.TXT"
