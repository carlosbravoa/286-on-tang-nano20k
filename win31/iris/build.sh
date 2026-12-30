#!/bin/sh
# build.sh OUTDIR - IRIS.EXE, with Open Watcom 2 (WATCOM = its directory).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
: "${WATCOM:?set WATCOM to the directory of Open Watcom 2}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; out=$(cd "$1" && pwd); obj=$out-obj; mkdir -p "$obj"; cd "$obj"
export WATCOM PATH="$WATCOM/binl64:$PATH" INCLUDE="$WATCOM/h/win:$WATCOM/h" EDPATH="$WATCOM/eddat"
cc="wcc -zq -mm -2 -bt=windows -s -wx -wcd=303 -ox"
for f in jpeg png gif bmp scale input quant; do $cc -fo=$f.o "$here/$f.c" & done
$cc -zW -fo=iris.o "$here/iris.c" & wait
for f in jpeg png gif bmp scale input quant iris; do test -f $f.o; done
wasm -zq -2 -mm -fo=hot.o "$here/hot.asm"
wrc -q -r -bt=windows -i="$here" -i="$WATCOM/h/win" -fo=iris.res "$here/iris.rc"
wlink op q sys windows op stack=10k,heapsize=2k op map,static name "$out/IRIS.EXE" \
    file jpeg.o,png.o,gif.o,bmp.o,scale.o,input.o,quant.o,hot.o,iris.o lib commdlg,shell op res=iris.res
