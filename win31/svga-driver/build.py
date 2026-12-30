#!/usr/bin/env python3
"""Build the Windows 3.1 display driver of this machine.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

  build.py WIN31 TREE [--original]

  WIN31        the Windows 3.1 source tree (it has drivers/, core/ and, beside it, dos/ and sonic/)
  TREE         a work directory; the driver comes out as TREE/OBJ/DISPLAY.DRV
  --original   build the original Video 7 driver, without edits (the tests compare with it)

The original source is copied, never changed. Its own assembler and linker do the work, in
DOSBox ($DOSBOX, or the one on the path), several at a time and without a window."""
import os, sys, re, subprocess, shutil, hashlib
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__))
DOSBOX = os.environ.get('DOSBOX') or shutil.which('dosbox')
env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
JOBS = min(12, max(2, (os.cpu_count() or 4) * 3 // 4))
D, N = 'dos/tools/bin/', 'sonic/tools/bin/'
TOOLS = {'MASM.EXE': N + 'MASM.EXE', 'LINK4.EXE': N + '_LINK4.EXE', 'EXE2BIN.EXE': D + 'EXE2BIN.EXE',
         'RC.EXE': N + 'RC.EXE', 'RCPP.EXE': N + 'RCPP.EXE', 'RCPP.ERR': N + 'RCPP.ERR', 'MAPSYM.EXE': N + 'MAPSYM.EXE'}
CONF = """[sdl]
output=surface
[dosbox]
memsize=16
[cpu]
core=dynamic
cycles=max
[mixer]
nosound=true
[midi]
mpu401=none
mididevice=none
[sblaster]
sbtype=none
"""

def dos(tree, name, lines, t=60):
    """run a batch file in its own DOSBox"""
    bat = f'{tree}/BAT/{name}.BAT'
    out = f'{tree}/BAT/{name}.TXT'
    if os.path.exists(out): os.remove(out)
    body = ['@echo off', 'set PATH=C:\\T', 'set INCLUDE=C:\\INC'] + \
           [l.replace('@OUT', f'C:\\BAT\\{name}.TXT') for l in lines]
    open(bat, 'w', newline='').write('\r\n'.join(body) + '\r\n')
    subprocess.run([DOSBOX, '-conf', tree + '/dosbox.conf',
        '-c', f'mount c {tree}', '-c', 'c:', '-c', f'call C:\\BAT\\{name}.BAT', '-c', 'exit'],
        env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=t)
    return open(out, errors='replace').read() if os.path.exists(out) else ''

def fresh(w, tree):
    """copy the original driver, its headers and the tools; names in upper case"""
    v = w + '/drivers/display/8plane/v7vga'
    for d in ('SRC', 'MAK', 'RES31', 'RES96', 'INC'): shutil.rmtree(f'{tree}/{d}', ignore_errors=True)
    os.makedirs(tree + '/T', exist_ok=True)
    for a, d in (v + '/src', 'SRC'), (v + '/mak', 'MAK'), (v + '/res31', 'RES31'), (v + '/res96', 'RES96'), (w + '/core/inc', 'INC'):
        shutil.copytree(a, f'{tree}/{d}')
    if os.path.isdir(tree + '/SRC/inc'): os.rename(tree + '/SRC/inc', tree + '/SRC/INC')
    shutil.copy(w + '/win386r/lib/LIBW.LIB', tree + '/MAK/')
    for f, a in TOOLS.items(): shutil.copy(f'{w}/../{a}', f'{tree}/T/{f}')
    for r, ds, fs in os.walk(tree):
        for f in fs: os.chmod(f'{r}/{f}', 0o644)
    shutil.copy(tree + '/MAK/LNKCMD31', tree + '/MAK/LNKCMD')
    open(tree + '/dosbox.conf', 'w').write(CONF)

def main():
    w = os.path.abspath(os.path.expanduser(sys.argv[1])); tree = os.path.abspath(sys.argv[2])
    if not os.path.isdir(w + '/drivers/display/8plane/v7vga'): sys.exit(f'{w}: no drivers/display/8plane/v7vga there')
    if not DOSBOX: sys.exit('dosbox is not installed')
    fresh(w, tree)
    if '--original' not in sys.argv:
        subprocess.run([sys.executable, HERE + '/edits.py', tree], check=True)
    for d in ('BAT', 'OBJ'): os.makedirs(f'{tree}/{d}', exist_ok=True)
    objs = open(f'{tree}/MAK/LNKCMD').read()
    mods = [m.upper() for m in re.findall(r'(\w+)\.obj', objs)]
    # a module is assembled again if it, or a file it includes, has changed
    names = {}
    for d in ('SRC/INC', 'SRC', 'INC'):
        for f in os.listdir(f'{tree}/{d}'): names.setdefault(f.upper(), f'{tree}/{d}/{f}')
    def closure(f, seen):
        f = f.upper()
        if f in seen or f not in names: return seen
        seen.add(f)
        for i in re.findall(rb'(?im)^\s*include\s+([\w.\\]+)', open(names[f], 'rb').read()):
            closure(i.decode().split('\\')[-1], seen)
        return seen
    def key(m):
        h = hashlib.sha1()
        for f in sorted(closure(('VGA' if m == 'VGAVRAM' else m) + '.ASM', set())): h.update(open(names[f], 'rb').read())
        return h.hexdigest()
    todo = []
    for m in mods:
        p, k = f'{tree}/OBJ/{m}.OBJ', f'{tree}/OBJ/{m}.KEY'
        if os.path.exists(p) and os.path.exists(k) and open(k).read() == key(m): continue
        for f in (p, k):
            if os.path.exists(f): os.remove(f)
        todo.append(m)
    def asm(m):
        src = 'VGA' if m == 'VGAVRAM' else m
        return m, dos(tree, m, ['cd \\SRC',
            f'echo -B63 -ML -I..\\INC -I..\\SRC\\ -I..\\SRC\\INC {src} > \\BAT\\{m}.RSP',
            f'echo -DPALETTES -DHIRES -DPROTECTEDMODE ..\\OBJ\\{m}.OBJ; >> \\BAT\\{m}.RSP',
            f'masm < \\BAT\\{m}.RSP > @OUT'])
    bad = 0
    with ThreadPoolExecutor(JOBS) as ex:
        for m, out in ex.map(asm, todo):
            if not os.path.exists(f'{tree}/OBJ/{m}.OBJ') or re.search(r'\b[1-9]\d* Severe', out):
                bad += 1; print('=====', m); print(out[-1500:])
            elif re.search(r'\b[1-9]\d* Warning', out):
                print('--', m, [l for l in out.splitlines() if 'arning A' in l or 'warning' in l][:6])
            if os.path.exists(f'{tree}/OBJ/{m}.OBJ') and not re.search(r'\b[1-9]\d* Severe', out):
                open(f'{tree}/OBJ/{m}.KEY', 'w').write(key(m))
    if bad: sys.exit(f'{bad} modules failed')
    rb = [('RES31','CONFIG'),('RES31','COLORTAB'),('RES31','FONTS'),('RES96','CONFIG'),('RES96','FONTS')]
    def res(x):
        d, n = x
        return dos(tree, d + n[:3], [f'cd \\{d}', f'masm -b63 -t -v -z {n}; > @OUT', f'link4 {n}; >> @OUT',
                                f'exe2bin {n} >> @OUT', f'del {n}.EXE', f'del {n}.OBJ'])
    with ThreadPoolExecutor(5) as ex:
        for x, o in zip(rb, ex.map(res, [r for r in rb if not os.path.exists(f'{tree}/{r[0]}/{r[1]}.BIN')])):
            if not os.path.exists(f'{tree}/{x[0]}/{x[1]}.BIN'): sys.exit(f'{x}: {o}')
    o = dos(tree, 'LINK', ['cd \\OBJ', 'copy \\MAK\\V7256.DEF . > nul', 'copy \\MAK\\LNKCMD . > nul',
        'copy \\MAK\\LIBW.LIB . > nul', 'del DISPLAY.DRV', 'link4 @LNKCMD > @OUT'])
    o = '\n'.join(l for l in o.splitlines() if l.strip() and not re.match(r'(Object Modules|Run File|List File|Libraries|Definitions)', l))
    if 'error' in o: sys.exit(o[-3000:])
    o = dos(tree, 'RC', ['cd \\RES31', 'rc -r drv256.rc > @OUT', 'rc drv256.res \\OBJ\\DISPLAY.DRV >> @OUT',
                         'cd \\OBJ', 'mapsym display >> @OUT'])
    if re.search('error', o, re.I): print(o[-1500:])
    p = f'{tree}/OBJ/DISPLAY.DRV'
    print(p, os.path.getsize(p) if os.path.exists(p) else 'MISSING')
if __name__ == '__main__': main()
