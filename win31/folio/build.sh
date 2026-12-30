#!/bin/sh
# build.sh OUTDIR - FOLIO.EXE, with Open Watcom 2 (WATCOM = its directory).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
: "${WATCOM:?set WATCOM to the directory of Open Watcom 2}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; out=$(cd "$1" && pwd); obj=$out-obj; mkdir -p "$obj"; cd "$obj"; rm -f ./*.o
export WATCOM PATH="$WATCOM/binl64:$PATH" INCLUDE="$WATCOM/h/win:$WATCOM/h" EDPATH="$WATCOM/eddat"
cc="wcc -zq -mm -2 -bt=windows -s -wx -wcd=303 -wcd=124 -ox"
for f in text lay io docx rtf md pdf; do $cc -fo=$f.o "$here/$f.c" & done
for f in folio view bar print; do $cc -zW -fo=$f.o "$here/$f.c" & done; wait
wasm -zq -2 -mm -fo=hot.o "$here/hot.asm"
for f in text lay io docx rtf md pdf folio view bar print hot; do test -f $f.o; done
wrc -q -r -bt=windows -i="$here" -i="$WATCOM/h/win" -fo=folio.res "$here/folio.rc"
wlink op q sys windows op stack=12k,heapsize=1k op map,static name "$out/FOLIO.EXE" \
    file folio.o,view.o,bar.o,print.o,text.o,lay.o,io.o,docx.o,rtf.o,md.o,pdf.o,hot.o lib commdlg,shell op res=folio.res
