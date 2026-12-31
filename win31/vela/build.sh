#!/bin/sh
# build.sh OUTDIR - VELA.EXE, VELAHOOK.DLL, VELAFILE.EXE, VELASET.EXE, VELAFIND.EXE and INSTALL.EXE, with Open Watcom 2 (WATCOM = its directory).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
set -e
: "${WATCOM:?set WATCOM to the directory of Open Watcom 2}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; out=$(cd "$1" && pwd); obj=$out-obj; mkdir -p "$obj"; cd "$obj"; rm -f ./*.o
export WATCOM PATH="$WATCOM/binl64:$PATH" INCLUDE="$WATCOM/h/win:$WATCOM/h" EDPATH="$WATCOM/eddat"
python3 "$here/files/pics.py" .; rm -rf "$here/__pycache__"
cc="wcc -zq -mm -2 -bt=windows -s -wx -wcd=303 -ox -i=$obj"
wcc -zq -ms -2 -bt=windows -bd -zu -s -wx -wcd=303 -os -fo=velahook.o "$here/velahook.c"
wlink op q sys windows_dll op map name "$out/VELAHOOK.DLL" file velahook.o \
    segment type code preload fixed segment type data preload fixed
for f in vela menu groups grpedit shell icons desktop common boot; do $cc -zW -fo=$f.o "$here/$f.c" & done
for f in files list tree drag ops bin props dos; do $cc -zW -fo=f_$f.o "$here/files/$f.c" & done
$cc -zW -fo=s_settings.o "$here/settings/settings.c" & $cc -zW -fo=i_install.o "$here/install/install.c" & $cc -zW -DFIND -fo=d_find.o "$here/find/find.c" & $cc -zW -DFILES -DFIND -fo=d_icons.o "$here/icons.c" & $cc -zW -DFILES -fo=f_icons.o "$here/icons.c" & wait
for f in vela menu groups grpedit shell icons desktop common boot s_settings i_install d_find d_icons f_files f_list f_tree f_drag f_ops f_bin f_props f_dos f_icons; do test -f $f.o; done
wrc -q -r -bt=windows -i="$here" -i="$obj" -i="$WATCOM/h/win" -fo=vela.res "$here/vela.rc"
wlink op q sys windows op stack=10k,heapsize=2k op map,static name "$out/VELA.EXE" file vela.o,menu.o,groups.o,grpedit.o,shell.o,icons.o,desktop.o,common.o,boot.o lib commdlg,shell op res=vela.res
wrc -q -r -bt=windows -i="$here/files" -i="$obj" -i="$WATCOM/h/win" -fo=files.res "$here/files/files.rc"
wlink op q sys windows op stack=12k,heapsize=4k op map,static name "$out/VELAFILE.EXE" file f_files.o,f_list.o,f_tree.o,f_drag.o,f_ops.o,f_bin.o,f_props.o,f_dos.o,f_icons.o,common.o \
    lib shell,toolhelp op res=files.res
wrc -q -r -bt=windows -i="$here/settings" -i="$obj" -i="$WATCOM/h/win" -fo=set.res "$here/settings/settings.rc"
wlink op q sys windows op stack=10k,heapsize=2k op map,static name "$out/VELASET.EXE" file s_settings.o,common.o,boot.o lib commdlg op res=set.res
wrc -q -r -bt=windows -i="$here/install" -i="$obj" -i="$WATCOM/h/win" -fo=ins.res "$here/install/install.rc"
wlink op q sys windows op stack=8k,heapsize=2k op map,static name "$out/INSTALL.EXE" file i_install.o,common.o,boot.o op res=ins.res
wrc -q -r -bt=windows -i="$here/find" -i="$obj" -i="$WATCOM/h/win" -fo=find.res "$here/find/find.rc"
wlink op q sys windows op stack=10k,heapsize=2k op map,static name "$out/VELAFIND.EXE" file d_find.o,d_icons.o,f_dos.o,common.o lib shell,toolhelp op res=find.res
