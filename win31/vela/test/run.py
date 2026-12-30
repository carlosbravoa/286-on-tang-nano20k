#!/usr/bin/env python3
"""run.py DISK OUTDIR [TEST...] - Vela in Windows in QEMU: does things and leaves pictures to look at, one sheet for each test
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

DISK (see ../../vm/README.md) starts Windows with "win /s c:\\vela\\vela.exe", with MouseSpeed=0 in WIN.INI.  The tests run at the
same time, each on its own copy of the disk.  "full" needs IRIS.EXE and A.BMP in the directory of Windows."""
import os, shutil, sys, time
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'vm'))
from vm import VM
from PIL import Image

class Sheet:
    def __init__(s, disk, out, name):
        s.name, s.out, s.pics = name, out, []; s.img = f'{out}/{name}.img'; shutil.copy(disk, s.img); s.v = VM(s.img)
    def ready(s):                               # the taskbar is there
        for _ in range(60):
            time.sleep(.5); i = s.v.shot(f'{s.out}/{s.name}.png')
            if i.size == (640, 480) and i.getpixel((3, 456))[0] > 240 and i.getpixel((300, 455)) == i.getpixel((300, 477)): time.sleep(1.2); return True
        return False
    def __call__(s, wait=.6): time.sleep(wait); s.pics.append(s.v.shot(f'{s.out}/{s.name}.png').resize((640, 480)))
    def done(s):
        s.v.quit(); os.remove(s.img); W = Image.new('RGB', (1920, 480 * ((len(s.pics) + 2) // 3)))
        for k, i in enumerate(s.pics): W.paste(i, (k % 3 * 640, k // 3 * 480))
        W.save(f'{s.out}/{s.name}.png')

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

tests = dict(menus=menus, buttons=buttons, windows=windows, dialogs=dialogs, full=full, restart=restart, reboot=reboot, dos=dos, look=look)
def one(name):
    s = Sheet(sys.argv[1], sys.argv[2], name)
    try:
        if not s.ready(): return name + ': NO TASKBAR'
        tests[name](s, s.v); return name + ': done, look at ' + f'{sys.argv[2]}/{name}.png'
    finally: s.done()
os.makedirs(sys.argv[2], exist_ok=True)
with ThreadPoolExecutor() as e:
    r = list(e.map(one, sys.argv[3:] or tests)); print('\n'.join(r)); sys.exit(any('NO TASKBAR' in x for x in r))
