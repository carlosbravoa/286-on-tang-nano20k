#!/bin/sh
# build16.sh DIR - T16.EXE and T16.map for test16.py: the parts of Pictor that paint, without its window.  WATCOM = the directory of Open Watcom 2
# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e; here=$(cd "$(dirname "$0")/.." && pwd); iris=$here/../iris; mkdir -p "$1"; cd "$1"; rm -f ./*.o
export PATH="$WATCOM/binl64:$PATH" INCLUDE="$WATCOM/h/win:$WATCOM/h" EDPATH="$WATCOM/eddat"; cc="wcc -zq -mm -2 -bt=windows -s -wx -wcd=303 -ox -i=$iris -dWITH_ALPHA"
for f in doc brush area edit view load save test/script; do $cc -fo="$(basename $f).o" "$here/$f.c" & done; for f in png jpeg gif bmp input; do $cc -fo=$f.o "$iris/$f.c" & done; $cc -zW -fo=t16.o "$here/test/t16.c"; wait
wasm -zq -2 -mm -fo=hot.o "$here/hot.asm"; wasm -zq -2 -mm -dREADERS -fo=read.o "$iris/hot.asm"
wlink op q sys windows op stack=10k,heapsize=1k op map,static name T16.EXE file t16.o,doc.o,brush.o,area.o,edit.o,view.o,load.o,save.o,script.o,hot.o,read.o,png.o,jpeg.o,gif.o,bmp.o,input.o
