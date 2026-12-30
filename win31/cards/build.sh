#!/bin/sh
# build.sh OUTDIR - FREECELL.EXE and SPIDER.EXE, with Open Watcom 2 (WATCOM = its directory).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
: "${WATCOM:?set WATCOM to the directory of Open Watcom 2}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; out=$(cd "$1" && pwd); obj=$out-obj; mkdir -p "$obj"; cd "$obj"; rm -f ./*.o
export WATCOM PATH="$WATCOM/binl64:$PATH" INCLUDE="$WATCOM/h/win:$WATCOM/h" EDPATH="$WATCOM/eddat"
cc="wcc -zq -mm -2 -bt=windows -s -wx -wcd=303 -ox"
for f in state freecell spider; do $cc -fo=$f.o "$here/$f.c" & done
for f in table pics; do $cc -zW -fo=$f.o "$here/$f.c" & done; wait
for f in state freecell spider table pics; do test -f $f.o; done
for g in freecell spider; do
    wrc -q -r -bt=windows -i="$here" -i="$WATCOM/h/win" -fo=$g.res "$here/$g.rc"
    wlink op q sys windows op stack=8k,heapsize=1k op map name "$out/$(echo $g | tr a-z A-Z).EXE" file table.o,pics.o,state.o,$g.o op res=$g.res
done
