#!/usr/bin/env python3
"""run.py DISK OUTDIR [TEST...] - Vela in Windows in QEMU: does things and leaves pictures to look at, one sheet for each test
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

DISK (see ../../vm/README.md) starts Windows with "win /s c:\\vela\\vela.exe", with MouseSpeed=0 in WIN.INI.  The tests run at the
same time, each on its own copy of the disk.  Those of the file windows (f_...) put files in C:\\TEST, and read the disk afterwards.  "full" needs IRIS.EXE and A.BMP in the directory of Windows."""
import os, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'vm'))
from vm import VM
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'tools'))
from fatimg import Fat

class Sheet:
    def __init__(s, disk, out, name):
        s.name, s.out, s.pics = name, out, []; s.img = f'{out}/{name}.img'; shutil.copy(disk, s.img)
        if name.startswith('f_'): put_files(s.img)
        s.floppy = f'{out}/{name}.flp' if name == 'f_floppy' else None
        if s.floppy: open(s.floppy, 'wb').write(bytes(1474560)); subprocess.run(['/sbin/mkfs.fat', s.floppy], check=True, capture_output=True)
        s.v = VM(s.img, floppy=s.floppy)
    def ready(s):                               # the taskbar is there
        for _ in range(60):
            time.sleep(.5); i = s.v.shot(f'{s.out}/{s.name}.png')
            if i.size == (640, 480) and i.getpixel((3, 456))[0] > 240 and i.getpixel((300, 455)) == i.getpixel((300, 477)): time.sleep(1.2); return True
        return False
    def __call__(s, wait=.6): time.sleep(wait); s.pics.append(s.v.shot(f'{s.out}/{s.name}.png').resize((640, 480)))
    def done(s, check=None):
        s.v.quit(); s.bad = check(Disk(s.img)) if check else []; os.remove(s.img)
        if s.floppy: os.remove(s.floppy)
        W = Image.new('RGB', (1920, 480 * ((len(s.pics) + 2) // 3)))
        for k, i in enumerate(s.pics): W.paste(i, (k % 3 * 640, k // 3 * 480))
        W.save(f'{s.out}/{s.name}.png')

class Disk:                                     # what is on it when the test is over
    def __init__(s, img):
        s.f = Fat(img + '@4032'); s.bad = []; s.all = {}; s.walk(None, '')
        with open(img, 'rb') as a, open(img + '.p', 'wb') as b: a.seek(4032 * 512); shutil.copyfileobj(a, b)
        r = subprocess.run(['/sbin/fsck.fat', '-n', img + '.p'], capture_output=True, text=True); os.remove(img + '.p')
        if r.returncode and 'differences' not in r.stdout: s.bad.append('fsck: ' + r.stdout[-300:])
    def walk(s, c, at):
        for o, n, attr, k, size in s.f.entries(c):
            if n in ('.', '..'): continue
            s.all[at + n] = None if attr & 16 else size
            if attr & 16 and at + n in ('TEST', 'VELABIN') or at: s.walk(k, at + n + '/') if attr & 16 else 0
    def there(s, *names): s.bad += ['missing ' + n for n in names if n not in s.all]; return s
    def gone(s, *names): s.bad += ['still there: ' + n for n in names if n in s.all]; return s
    def same(s, name, data):
        if name not in s.all or s.f.read(name) != data: s.bad.append('not the same: ' + name)
        return s
BIG = bytes(i * 7 + (i >> 8) & 255 for i in range(700000))
def put_files(img):                             # C:\\TEST
    top = img + '.d'; shutil.rmtree(top, ignore_errors=True)
    for n, d in {'LETTERS/ANNA.TXT': b'Dear Anna', 'LETTERS/BOB.WRI': b'x', 'LETTERS/OLD/YEAR95.TXT': b'old', 'PICTURES/DOT.BMP': b'BM', 'DEEP/A/B/C/END.TXT': b'end', 'BIG.DAT': BIG, 'RUN.BAT': b'@echo off', 'README': b'read me', 'SONG.WAV': bytes(5000), 'PACK.ZIP': b'zip'}.items():
        os.makedirs(os.path.dirname(f'{top}/{n}'), exist_ok=True); open(f'{top}/{n}', 'wb').write(d)
    os.makedirs(top + '/EMPTY'); t = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'tools', 'fatimg.py')
    subprocess.run([sys.executable, t, img + '@4032', 'mkdir', 'TEST'], check=True, capture_output=True); subprocess.run([sys.executable, t, img + '@4032', 'putdir', top, 'TEST'], check=True, capture_output=True); shutil.rmtree(top)

spanish = os.path.basename(sys.argv[1]).startswith('es')
def start(v, what):
    v.key('ctrl-esc'); time.sleep(.5); v.key('r'); time.sleep(.7); v.type(what); v.key('ret'); time.sleep(1.2)
def bar(v, *keys):                              # the menu of the taskbar
    v.click(610, 466, 2); time.sleep(.4); v.key(*keys)

def menus(s, v): s(0); v.click(30, 465); s(.5); v.to(60, 300); s(.7); v.to(170, 340); s(.6); v.click(280, 372); s(1.8); v.key('ctrl-esc'); s()
def buttons(s, v):
    v.click(140, 465); s(1); v.key('alt-spc'); time.sleep(.3); v.key('x'); s(1); v.click(140, 465); s(1); v.click(140, 465); s(1); v.click(140, 465, 2); s(.6); v.key('esc'); bar(v); s(.3); v.key('esc'); s(.5)
def windows(s, v):
    for p in 'notepad', 'clock', 'calc', 'winfile': start(v, p)
    s(.5); bar(v, 't'); s(1.5); bar(v, 'c'); s(1.2); bar(v, 'm'); s(1.5); v.click(250, 466); s(1.2); bar(v, 'up', 'ret'); s(1.5)
def dialogs(s, v):
    v.key('ctrl-esc', 'r'); s(.8); v.type('nothere.exe'); v.key('ret'); s(1); v.key('ret'); bar(v, 'e', 'down', 'ret'); time.sleep(.5); v.key('ctrl-esc'); s(.8); v.key('up', 'ret'); s(.8); v.key('ret'); s(3)
def full(s, v): start(v, 'iris a.bmp'); s(1.5); v.key('ret'); s(2.5); v.key('ctrl-esc'); s(.8); v.key('esc'); s(1); v.key('esc'); s(1.2); v.key('alt-spc'); time.sleep(.3); v.key('x'); s(1.2)

def shut(s, v, *keys):                          # and Windows comes back by itself
    v.key('ctrl-esc'); time.sleep(.5); v.key('up', 'ret'); time.sleep(.8); v.key(*keys); s(.4); v.key('ret'); s(1.2); s(1.5); s(2); s.ready(); s(1); v.key('ctrl-esc'); s(.8)
def restart(s, v): shut(s, v, 'down')
def reboot(s, v): shut(s, v, 'down', 'down')
def dos(s, v): start(v, 'command.com'); s(2); v.type('exit'); v.key('ret'); s(2.5); v.key('ctrl-esc'); s(.8)
def look(s, v):                                 # buttons, arrows, boxes, icons of messages; then the switch of the taskbar's menu
    start(v, 'winfile'); s(1); start(v, 'notepad'); v.type('abc'); v.key('home', 'alt-s'); time.sleep(.4); v.key('f'); s(.8); v.key('esc', 'esc', 'alt-f4'); s(1); v.key('esc'); time.sleep(.4)
    v.key('alt-spc'); time.sleep(.3); v.key('x'); s(1); bar(v); s(.4); v.key('up', 'up', 'ret'); s(1.2); v.key('ret'); s(2.5); s(4)

def desk(s, v):                                 # select, open, move, band, menus, a new one from the Start menu
    s(.5); v.click(40, 100); s(.4); v.key('down', 'down'); s(.4); v.key('ret'); s(2); v.key('alt-f4'); time.sleep(.8)
    v.drag((40, 100), (330, 170)); s(.6); v.drag((3, 3), (90, 260), stop=lambda: s(.2)); s(.4); v.drag((40, 30), (200, 105), stop=lambda: s(.2)); s(.6)
    v.click(420, 380, 2); s(.5); v.key('a'); s(.8); v.click(40, 100, 2); s(.5); v.key('esc', 'esc')
def desk_new(s, v):
    v.click(420, 380, 2); time.sleep(.5); v.key('n'); s(1); v.type('Games'); v.key('tab'); v.type('sol.exe'); v.key('tab', 'tab'); s(1); v.key('ret'); s(1); v.click(420, 380, 1); v.key('g', 'ret'); s(2); v.key('alt-f4'); time.sleep(.6)
    v.click(420, 380, 1); v.key('g', 'f2'); s(1); v.key('tab', 'tab', 'tab', 'tab'); v.type('progman.exe'); v.key('tab', 'tab'); s(1); v.key('spc', 'spc', 'spc'); s(.8); v.key('tab', 'ret'); s(.8); v.key('delete'); s(.8); v.key('ret'); s(.8)
    v.key('ctrl-esc'); time.sleep(.4); v.key('p'); time.sleep(.6); v.key('ret'); time.sleep(.6); v.key('down', 'down'); s(.5)
def desk_top(s, v):                             # it stays below, Alt+Tab passes it by, Alt+F4 on it shuts down
    start(v, 'notepad'); start(v, 'calc'); v.click(500, 300); s(.7); v.key('alt-tab'); s(.8); v.key('alt-tab'); s(.8); bar(v, 'm'); s(1.2); v.click(500, 300); v.key('alt-f4'); s(.8); v.key('esc'); s(.5);
def paper(s, v):                                # the page of Control Panel: another pattern
    v.click(420, 380, 2); time.sleep(.5); v.key('up', 'ret'); s(2.5); v.key('down', 'down', 'down'); s(.4); v.key('ret'); s(1.5); v.click(420, 380); v.key('n', 'ret'); s(1.5)
def wall(s, v):                                 # C:\\WINDOWS\\WIN.INI of this disk has a wallpaper
    s(.5); start(v, 'calc'); v.drag((300, 120), (450, 60)); s(1.5); v.key('alt-f4'); s(1); v.drag((40, 30), (200, 105)); s(.8)

def desk_add(s, v):                             # the right button on a program of the Start menu; then Vela ends and starts again
    v.key('ctrl-esc'); time.sleep(.4); v.key('p'); time.sleep(.6); v.key('ret'); time.sleep(.6); s(0); v.click(300, 390, 2); s(.7); v.key('down', 'down', 'ret'); s(1)
    v.drag((40, 30), (350, 180)); time.sleep(.4); bar(v, 'up', 'ret'); s(1.2); v.key('alt-tab'); s(1); v.key('alt-a' if spanish else 'alt-f', 'up', 'up', 'ret'); time.sleep(.8); slash = 'alt_r-grave_accent' if spanish else 'backslash'; v.key('c', 'shift-dot' if spanish else 'shift-semicolon', slash); v.type('vela'); v.key(slash); v.type('vela.exe'); v.key('ret'); s(3)
def desk_drop(s, v):                            # from File Manager: a program, a document, and a document on a program
    start(v, 'winfile'); s(1.5); v.drag((310, 225), (520, 430)); s(1); v.drag((310, 160), (440, 430)); s(1); v.key('alt-spc'); time.sleep(.3); v.key('m'); time.sleep(.2)
    for _ in range(14): v.key('right')
    v.key('ret'); s(1); v.drag((420, 160), (40, 100)); s(2)

def path(v, p):                                 # typed on either keyboard
    for ch in p: v.key({':': 'shift-dot', '\\': 'alt_r-grave_accent', '/': 'shift-7'}[ch]) if spanish and ch in ':\\/' else v.type(ch)
def files(v, where, run='r'):                   # a file window
    v.key('ctrl-esc'); time.sleep(.5); v.key(run); time.sleep(.7); path(v, 'c:\\vela\\velafile.exe ' + where); v.key('ret'); time.sleep(2.2)
    for _ in range(40):                         # until the free space is there, the last thing it reads: on a busy computer that takes longer
        i = v.shot(v.dir + '/a.png')
        if any(min(i.crop((319 + n, 378 + n, 400 + n, 392 + n)).convert('L').tobytes()) < 60 and i.getpixel((450 + n, 385 + n)) == (192, 192, 192) for n in (0, 22)): time.sleep(.4); return
        time.sleep(.3)
def f_look(s, v):                               # the views, the tree, the computer, the order
    v.key('ctrl-esc', 'f'); s(3); v.key('t', 'ret'); s(1); v.key('l', 'ret'); s(.8); v.key('backspace', 'backspace'); s(.8); v.key('w', 'ret'); time.sleep(.6); v.key('alt-v', 'l'); s(2); v.key('alt-v', 'g'); s(3); v.key('pgdn', 'pgdn'); s(2)
    v.key('alt-v', 'd'); time.sleep(.4); v.click(330, 93); s(.8); v.click(330, 93); s(.8); v.key('ctrl-a'); s(.6); v.key('backspace', 'backspace'); s(1); v.key('alt-v', 't'); s(1)
def f_ops(s, v):                                # copy, a copy beside itself, a new name, a new folder, cut, a bad name, delete
    files(v, 'c:\\test'); s(.3); v.key('l', 'ctrl-c', 'e', 'ret'); time.sleep(.6); v.key('ctrl-v'); s(1.5); v.key('backspace'); time.sleep(.6); v.key('b', 'ctrl-c', 'ctrl-v'); s(2.5)
    v.key('r', 'e', 'f2'); time.sleep(.3); s(.2); v.type('notes.txt'); v.key('ret'); s(.8); v.key('alt-f', 'f'); s(.8); v.type('mine'); v.key('ret'); time.sleep(.8); v.key('s', 'ctrl-x', 'm', 'ret'); time.sleep(.6); v.key('ctrl-v'); s(1); v.key('backspace'); time.sleep(.6)
    v.key('p', 'a', 'f2'); time.sleep(.3); v.type('to o'); v.key('ret'); s(.6); v.key('ret'); time.sleep(1); v.key('p', 'i', 'delete'); s(.6); v.key('ret'); s(1.5)
    return lambda d: d.there('TEST/EMPTY/LETTERS/OLD/YEAR95.TXT', 'TEST/LETTERS/OLD/YEAR95.TXT', 'TEST/NOTES.TXT', 'TEST/MINE/SONG.WAV', 'TEST/PACK.ZIP', 'VELABIN/INDEX', 'VELABIN/D00000/DOT.BMP').gone('TEST/README', 'TEST/SONG.WAV', 'TEST/PICTURES').same('TEST/EMPTY/LETTERS/ANNA.TXT', b'Dear Anna').same('TEST/BIG_2.DAT', BIG).same('TEST/BIG.DAT', BIG).bad
def f_bin(s, v):                                # delete, bring back, delete for good, empty
    files(v, 'c:\\test'); v.key('l', 'delete', 'ret'); time.sleep(1.2); v.key('r', 'u', 'delete', 'ret'); time.sleep(1); v.key('p', 'a', 'delete', 'ret'); s(1); v.key('tab', 'end'); s(1); v.key('tab', 'l', 'alt-f', 't'); s(1.2); v.key('r', 'alt-ret'); s(.8); v.key('esc'); time.sleep(.4); v.key('r', 'delete'); s(.6); v.key('ret'); s(1)
    v.key('alt-f', 'b'); s(.6); v.key('ret'); s(1.2)
    return lambda d: d.there('TEST/LETTERS/ANNA.TXT', 'TEST/LETTERS/OLD/YEAR95.TXT').gone('VELABIN', 'TEST/RUN.BAT', 'TEST/PACK.ZIP').bad
def f_props(s, v):
    files(v, 'c:\\test'); v.key('b', 'alt-ret'); s(1); v.key('esc', 'd', 'alt-ret'); s(1); v.key('esc'); time.sleep(.3); v.key('r', 'e', 'alt-ret'); time.sleep(.5); v.key('alt-r'); s(.4); v.key('ret'); time.sleep(.6); v.key('delete'); time.sleep(.5); v.key('ret'); s(.8); v.key('esc'); time.sleep(.3)
    v.key('ctrl-a', 'alt-ret'); s(1.2); v.key('esc', 'backspace'); time.sleep(.6); v.key('backspace'); time.sleep(.6); v.key('home', 'down', 'alt-ret'); s(1); v.key('esc')
    return lambda d: d.there('TEST/README').bad

def f_drag(s, v):                               # Esc, into a folder, to the bin of the tree, a copy with Ctrl (last: QEMU holds back the next key)
    files(v, 'c:\\test'); v.drag((245, 229), (245, 127), stop=lambda: (v.key('esc'), s(.5))); v.drag((245, 246), (245, 127), stop=lambda: s(.3)); s(.8); v.drag((245, 212), (80, 252), stop=lambda: s(.3)); time.sleep(.5); s(.2); v.key('ret'); s(1.2)
    v.cmd('sendkey ctrl 6000'); v.drag((245, 195), (245, 144), stop=lambda: s(.3)); time.sleep(4); s(.6)
    return lambda d: d.there('TEST/EMPTY/SONG.WAV', 'VELABIN/INDEX', 'TEST/PACK.ZIP', 'TEST/LETTERS/PACK.ZIP', 'TEST/RUN.BAT').gone('TEST/SONG.WAV', 'TEST/README', 'TEST/EMPTY/RUN.BAT').bad
def f_desk(s, v):                               # out of the window: a folder and a file to the desktop, a file to the bin there and to a folder there
    files(v, 'c:\\test'); v.drag((300, 21), (356, 25)); time.sleep(.5); v.drag((301, 148), (240, 430), stop=lambda: s(.3)); s(.8); v.drag((301, 216), (330, 430)); s(.8); v.drag((301, 182), (40, 310), stop=lambda: s(.3)); time.sleep(1.5); s(.3); v.key('ret'); s(2)
    v.drag((301, 182), (268, 409)); s(2); v.click(268, 409); v.click(268, 409); s(2.5); v.click(40, 310, 2); s(.6); v.key('e'); time.sleep(.6); s(1.5); v.key('ret'); s(1.5)
    return lambda d: d.there('TEST/LETTERS/PACK.ZIP', 'TEST/README').gone('TEST/BIG.DAT', 'TEST/PACK.ZIP', 'VELABIN').bad

def f_ask(s, v):                                # replace: no, all; a program in use; no disk in A:; the name of a folder in the tree
    files(v, 'c:\\test'); v.key('l', 'ctrl-c', 'e', 'ret'); time.sleep(.6); v.key('ctrl-v'); time.sleep(1.2); v.key('ctrl-v'); s(.8); v.key('n'); s(.8); v.key('a'); s(1); v.key('f4'); path(v, 'c:\\vela'); v.key('ret'); time.sleep(.8); v.key('v', 'delete', 'ret'); s(1); v.key('ret'); time.sleep(.4)
    v.key('f4'); path(v, 'a:'); v.key('ret'); time.sleep(4); s(.3); v.key('ret'); s(.8); v.key('f4'); path(v, 'c:\\test\\deep'); v.key('ret'); time.sleep(.8); v.key('tab', 'f2'); time.sleep(.3); v.type('high'); v.key('ret'); s(1)
    return lambda d: d.there('TEST/HIGH/A/B/C/END.TXT').gone('TEST/DEEP').bad
def f_floppy(s, v):                             # three files to a disk in A: that has room for two
    files(v, 'c:\\test'); v.key('b', 'ctrl-c', 'ctrl-v'); time.sleep(2); v.key('ctrl-v'); time.sleep(2); v.key('l', 'ctrl-c', 'f4'); path(v, 'a:'); v.key('ret'); time.sleep(3); v.key('ctrl-v'); time.sleep(3); s(.2); v.key('f4'); path(v, 'c:\\test'); v.key('ret'); time.sleep(1)
    v.key('b', 'shift-down', 'shift-down', 'ctrl-c'); s(.3); v.key('f4'); path(v, 'a:'); v.key('ret'); time.sleep(1.5); v.key('ctrl-v'); s(2); s(1)
    for _ in range(20):                         # until the message is there
        time.sleep(1)
        if len({v.shot(f'{s.out}/{s.name}.png').tobytes() for _ in range(3) if not time.sleep(.4)}) == 1: break
    s(.2); v.key('ret'); s(1.5); v.key('b', 'delete'); s(.8); v.key('ret'); time.sleep(2); s(.5)
    def check(d):
        f = Fat(s.floppy); d.bad += [] if f.read('LETTERS/ANNA.TXT') == b'Dear Anna' and f.read('BIG_2.DAT') == BIG else ['the floppy is not right']; names = [e[1] for e in f.entries()]; d.bad += [n + ' is on the floppy' for n in ('BIG.DAT', 'BIG_3.DAT') if n in names]; return d.gone('VELABIN').same('TEST/BIG.DAT', BIG).same('TEST/BIG_3.DAT', BIG).bad
    return check

def f_cancel(s, v):                             # Esc while all of C:\\WINDOWS is copied: what is there is whole
    files(v, 'c:\\'); v.key('w', 'ctrl-c', 'f4'); path(v, 'c:\\test\\empty'); v.key('ret'); time.sleep(1); v.key('ctrl-v'); time.sleep(1.2); s(0); v.key('esc'); time.sleep(1); s(.5); v.key('w', 'ret'); s(1)
    def check(d):
        n = [x[11:] for x, size in d.all.items() if x.startswith('TEST/EMPTY/WINDOWS/') and size is not None]; all = sum(e[2] & 16 == 0 for e in d.f.entries(next(k for _, n, _, k, _ in d.f.entries() if n == 'WINDOWS')))
        d.bad += [f'{len(n)} of {all} copied'] * (not 0 < len(n) < all) + ['not whole: ' + x for x in n if d.f.read(x) != d.f.read('TEST/EMPTY/' + x)]; return d.bad
    return check
def f_words(s, v):                              # the same windows in Spanish
    bar(v, 'e', 'down', 'ret'); time.sleep(.5); files(v, 'c:\\test', 'e'); v.key('alt-a'); s(.6); v.key('right'); s(.5); v.key('right'); s(.5); v.key('esc', 'esc', 'ctrl-a', 'alt-ret'); s(1); v.key('esc'); time.sleep(.3); v.key('b', 'alt-ret'); s(.8); v.key('esc'); time.sleep(.3); v.key('b', 'delete'); s(.8); v.key('ret'); time.sleep(1.5); v.click(245, 178, 2); s(.7); v.key('esc'); v.key('tab', 'end'); s(1); v.click(300, 300, 2); s(.7); v.key('esc')
    v.key('f4'); path(v, 'c:\\nothere'); v.key('ret'); s(.8); v.key('ret'); time.sleep(.3); v.key('f4'); path(v, ''); v.key('esc'); v.key('backspace'); s(1)
def f_two(s, v):                                # from one window to another; to Notepad
    files(v, 'c:\\test'); s(0); files(v, 'c:\\test\\empty'); s(.3); v.drag((300, 39), (300, 270)); s(.8); v.drag((245, 246), (450, 430), stop=lambda: s(.3)); s(1.5)
    start(v, 'notepad'); s(.3); v.drag((300, 12), (300, 404)); s(.8); v.click(300, 21); time.sleep(.5); v.drag((245, 212), (200, 446), stop=lambda: s(.3)); s(2)
    return lambda d: d.there('TEST/README', 'TEST/EMPTY/SONG.WAV').gone('TEST/SONG.WAV').bad

tests = dict(f_ask=f_ask, f_cancel=f_cancel, f_words=f_words, f_two=f_two, f_floppy=f_floppy, f_drag=f_drag, f_desk=f_desk, f_look=f_look, f_ops=f_ops, f_bin=f_bin, f_props=f_props, desk_add=desk_add, desk_drop=desk_drop, desk=desk, desk_new=desk_new, desk_top=desk_top, paper=paper, wall=wall, menus=menus, buttons=buttons, windows=windows, dialogs=dialogs, full=full, restart=restart, reboot=reboot, dos=dos, look=look)
def one(name):
    s = Sheet(sys.argv[1], sys.argv[2], name); check = None
    try:
        if not s.ready(): return name + ': NO TASKBAR'
        check = tests[name](s, s.v)
    finally: s.done(check)
    return name + (': FAILED ' + '; '.join(s.bad) if s.bad else ': the disk is right, look at ' if check else ': done, look at ') + f'{sys.argv[2]}/{name}.png'
os.makedirs(sys.argv[2], exist_ok=True)
with ThreadPoolExecutor(8) as e:
    r = list(e.map(one, sys.argv[3:] or tests)); print('\n'.join(r)); sys.exit(any('NO TASKBAR' in x or 'FAILED' in x for x in r))
