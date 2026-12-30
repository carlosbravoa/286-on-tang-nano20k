#!/bin/sh
# build.sh OUTDIR - PICTOR.EXE, with Open Watcom 2 (WATCOM = its directory).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
: "${WATCOM:?set WATCOM to the directory of Open Watcom 2}"
here=$(cd "$(dirname "$0")" && pwd); iris=$here/../iris; mkdir -p "$1"; out=$(cd "$1" && pwd); obj=$out-obj; mkdir -p "$obj"; cd "$obj"; rm -f ./*.o
export WATCOM PATH="$WATCOM/binl64:$PATH" INCLUDE="$WATCOM/h/win:$WATCOM/h" EDPATH="$WATCOM/eddat"
cc="wcc -zq -mm -2 -bt=windows -s -wx -wcd=303 -ox -i=$iris -dWITH_ALPHA"
for f in doc brush area edit view load save; do $cc -fo=$f.o "$here/$f.c" & done
for f in png jpeg gif bmp input; do $cc -fo=$f.o "$iris/$f.c" & done            # the readers are those of Iris
for f in pictor panel; do $cc -zW -fo=$f.o "$here/$f.c" & done; wait
wasm -zq -2 -mm -fo=hot.o "$here/hot.asm"; wasm -zq -2 -mm -dREADERS -fo=read.o "$iris/hot.asm"
for f in doc brush area edit view load save png jpeg gif bmp input pictor panel hot read; do test -f $f.o; done
wrc -q -r -bt=windows -i="$here" -i="$WATCOM/h/win" -fo=pictor.res "$here/pictor.rc"
wlink op q sys windows op stack=10k,heapsize=1k op map,static name "$out/PICTOR.EXE" \
    file pictor.o,panel.o,doc.o,brush.o,area.o,edit.o,view.o,load.o,save.o,png.o,jpeg.o,gif.o,bmp.o,input.o,hot.o,read.o lib commdlg,shell op res=pictor.res
