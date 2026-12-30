#!/bin/sh
# build.sh OUTDIR - VELA.EXE and VELAHOOK.DLL, with Open Watcom 2 (WATCOM = its directory).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
: "${WATCOM:?set WATCOM to the directory of Open Watcom 2}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; out=$(cd "$1" && pwd); obj=$out-obj; mkdir -p "$obj"; cd "$obj"; rm -f ./*.o
export WATCOM PATH="$WATCOM/binl64:$PATH" INCLUDE="$WATCOM/h/win:$WATCOM/h" EDPATH="$WATCOM/eddat"
python3 "$here/icon.py" .
cc="wcc -zq -mm -2 -bt=windows -s -wx -wcd=303 -ox -i=$obj"
wcc -zq -ms -2 -bt=windows -bd -zu -s -wx -wcd=303 -os -fo=velahook.o "$here/velahook.c"
wlink op q sys windows_dll op map name "$out/VELAHOOK.DLL" file velahook.o \
    segment type code preload fixed segment type data preload fixed
for f in vela menu groups icons desktop; do $cc -zW -fo=$f.o "$here/$f.c" & done; wait
for f in vela menu groups icons desktop; do test -f $f.o; done
wrc -q -r -bt=windows -i="$here" -i="$obj" -i="$WATCOM/h/win" -fo=vela.res "$here/vela.rc"
wlink op q sys windows op stack=10k,heapsize=2k op map,static name "$out/VELA.EXE" file vela.o,menu.o,groups.o,icons.o,desktop.o lib commdlg,shell op res=vela.res
