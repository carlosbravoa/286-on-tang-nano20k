#!/usr/bin/env python3
"""run.py DISK OUTDIR [TEST...] - Vela in Windows in QEMU: does things and leaves pictures to look at, one sheet for each test
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

DISK (see ../../vm/README.md) starts Windows with "win /s c:\\vela\\vela.exe", with MouseSpeed=0 in WIN.INI.  The tests run at the
same time, each on its own copy of the disk.  Those of the file windows (f_...) put files in C:\\TEST, and read the disk afterwards.  "full" needs IRIS.EXE and A.BMP in the directory of Windows."""
import os, shutil, struct, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'vm'))
from vm import VM
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'tools'))
from fatimg import Fat

def picture(w=200, h=150):                      # a .BMP: red above, yellow below, a blue bar at the left
    import io; i = Image.new('RGB', (w, h), (255, 0, 0)); i.paste((255, 255, 0), (0, h // 2, w, h)); i.paste((0, 0, 255), (0, 0, 20, h)); b = io.BytesIO(); i.quantize(16).save(b, 'BMP'); return b.getvalue()
class Sheet:
    def __init__(s, disk, out, name):
        s.name, s.out, s.pics = name, out, []; s.img = f'{out}/{name}.img'; shutil.copy(disk, s.img)
        if name.startswith('f_'): put_files(s.img)
        if name.startswith('s_'): shell_disk(s.img, name)
        if name.startswith('set_'): f = Fat(s.img + '@4032'); f.write('WINDOWS/TEST.BMP', picture()); f.save()
        if name == 'set_none': ini(s.img, 'WIN.INI', 'Desktop', Wallpaper='test.bmp', TileWallpaper='1')
        if name.startswith('i_'): card(s.img, name)
        if name.startswith('find_'): needles(s.img)
        s.floppy = f'{out}/{name}.flp' if name == 'f_floppy' else None
        if s.floppy: open(s.floppy, 'wb').write(bytes(1474560)); subprocess.run(['/sbin/mkfs.fat', s.floppy], check=True, capture_output=True)
        s.v = VM(s.img, floppy=s.floppy)
    def again(s, change=None):                  # the computer is turned off and on; change: something to do with the disk before
        time.sleep(1.5); s.v.quit()
        if change: change(s.img)
        s.v = VM(s.img); return s.v
    def ready(s):                               # the taskbar is there
        for _ in range(60):
            time.sleep(.5); i = s.v.shot(f'{s.out}/{s.name}.png')
            if i.size == (640, 480) and i.getpixel((3, 456))[0] > 240 and i.getpixel((300, 455)) == i.getpixel((300, 477)): time.sleep(1.2); return True
        return False
    def text(s, yes):                           # wait until the screen is in text mode (a DOS window), or is not
        seen = 0
        for _ in range(28):
            time.sleep(.5)
            i = s.v.shot(f'{s.out}/{s.name}.png')           # a DOS window that comes back is black in QEMU, with Program Manager too
            if (i.size != (640, 480) or i.getextrema() == ((0, 0),) * 3) == yes: seen += 1         # for a while, for it is black between two modes as well
            else: seen = 0
            if seen == 4: return True
        return False
    def progman(s):                             # a window with a blue title is there, and no longer changes
        last = None
        for _ in range(80):
            time.sleep(.5); i = s.v.shot(f'{s.out}/{s.name}.png'); n = i.size == (640, 480) and sum(c for c, p in i.getcolors(1 << 20) if p[0] == p[1] == 0 and 150 < p[2] < 200) > 3000
            if n and last == (n, i.crop((230, 0, 640, 480)).tobytes()): return True
            last = (n, i.crop((230, 0, 640, 480)).tobytes())
        return False
    def __call__(s, wait=.6): time.sleep(wait); s.pics.append(s.v.shot(f'{s.out}/{s.name}.png').resize((640, 480)))
    def done(s, check=None):
        s.v.quit(); s.bad = []
        try: s.bad = check(Disk(s.img)) if check else []
        except (Exception, SystemExit) as e: s.bad = [f'{type(e).__name__}: {e}']           # a file that should be there is not
        os.remove(s.img)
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
def ini(img, file, section, **lines):           # sets lines of an .INI of Windows
    f = Fat(img + '@4032'); t = f.read('WINDOWS/' + file).decode('latin1').split('\r\n'); at = next(i for i, l in enumerate(t) if l.strip().lower() == f'[{section}]'.lower()); end = next((i for i in range(at + 1, len(t)) if t[i].startswith('[')), len(t))
    t[at + 1:end] = [f'{k}={v}' for k, v in lines.items()] + [l for l in t[at + 1:end] if l.split('=')[0].strip().lower() not in [k.lower() for k in lines]]; f.write('WINDOWS/' + file, '\r\n'.join(t).encode('latin1')); f.save()
def shell_disk(img, name):                      # "win" starts what shell= says; DDETEST.EXE (built by the caller, DDETEST=its path) is there
    f = Fat(img + '@4032'); f.write('FDAUTO.BAT', f.read('FDAUTO.BAT').replace(b' c:\\vela\\vela.exe', b''))
    if os.environ.get('DDETEST'): f.write('WINDOWS/DDETEST.EXE', open(os.environ['DDETEST'], 'rb').read())
    f.write('DDE.TXT', DDE.replace('StartUp', 'Inicio' if spanish else 'StartUp').replace('\n', '\r\n').encode('latin1'))
    if name == 's_rescue': f.remove('VELA/VELAHOOK.DLL')
    if name == 's_setup': f.write('WINDOWS/PROGMAN.INI', b'[Settings]\r\nWindow=60 28 565 388 1\r\n[Groups]\r\n')
    f.save()
    if name in ('s_switch', 's_beside'): f.write('FDAUTO.BAT', f.read('FDAUTO.BAT').replace(b'win /s', b'win /s c:\\vela\\vela.exe', 1)); f.save(); return
    ini(img, 'SYSTEM.INI', 'boot', shell='c:\\vela\\vela.exe')
    if name == 's_start': ini(img, 'WIN.INI', 'windows', load='calc.exe', run='c:\\vela\\vela.exe,clock.exe c:\\windows\\notepad.exe')
class Grp:                                      # a group file, read and checked
    def __init__(s, b):
        w = lambda o: struct.unpack_from('<H', b, o)[0]; z = lambda o: b[o:b.index(b'\0', o)].decode('latin1')
        s.bad = [] if b[:4] == b'PMCC' and not sum(struct.unpack_from(f'<{len(b) // 2}H', b)) & 65535 and w(6) <= len(b) else ['checksum or size']; s.name = z(w(22)); s.items = {}; s.tags = []; p = w(6)
        while p < len(b):
            i, n, c = struct.unpack_from('<3H', b, p); s.tags.append((i, n, b[p + 6:p + c]))
            if i == 0xFFFF: s.bad += [] if p + 6 == len(b) else ['something after the last tag']; break
            p += c
        if s.tags and (s.tags[0] != (0x8000, 0xFFFF, b'PMCC') or s.tags[-1][0] != 0xFFFF): s.bad.append('tags')
        for k in range(w(32)):
            o = w(34 + 2 * k)
            if not o: continue
            d = struct.unpack_from('<2h10H', b, o); t = {i: x for i, n, x in s.tags if n == k}
            if d[3] != 12 or d[4] != 128 or any(a + n > w(6) for a, n in zip(d[6:9], d[3:6])): s.bad.append(f'icon of item {k}: {d}')
            s.items[z(d[9])] = dict(command=z(d[10]), icon=z(d[11]), index=d[2], at=d[:2], tags=t, slot=k)
def groups(d):                                  # by name, through PROGMAN.INI
    t = d.f.read('WINDOWS/PROGMAN.INI').decode('latin1').split('\r\n'); g = {}; at = 0
    for l in t:
        if l.startswith('['): at = l.lower() == '[groups]'
        elif at and l.lower().startswith('group') and '=' in l:
            x = Grp(d.f.read(l.split('=')[1].strip()[3:].replace('\\', '/'))); g[x.name] = x; d.bad += [f'{x.name}: {b}' for b in x.bad]
    o = [l.split('=')[1].split() for l in t if l.lower().startswith('order=')]; d.bad += ['Order= has one twice'] * any(len(set(x)) != len(x) for x in o); return g
DDE = '''R PROGMAN
E [CreateGroup(Test Games)]
E [AddItem(C:\\WINDOWS\\SOL.EXE,"Solitaire, new",C:\\WINDOWS\\SOL.EXE,0,-1,-1,C:\\VELA)] [AddItem(notepad.exe c:\\windows\\win.ini,Read Me)]
E [additem(calc.exe,Small Calc,calc.exe,0,100,20,,1603,1)]
E [ReplaceItem(Read Me)][AddItem(write.exe,Read Me 2)]
E [DeleteItem(nothing)]
E [ShowGroup(StartUp,2)][AddItem(clock.exe,Clock)]
E [CreateGroup("Gone")][DeleteGroup(Gone)]
E [CreateGroup(Nowhere)][Bad(]
E [ExitProgman(1)]
E [AddItem(a,b,c,d,e)]
R Test Games
R Nothing
R Groups'''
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

def menus(s, v): s(0); v.click(30, 465); s(.5); v.to(60, 248); s(.7); v.to(170, 288); s(.6); v.click(280, 320); s(1.8); v.key('ctrl-esc'); s()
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
def look(s, v):                                 # buttons, arrows, boxes, icons of messages
    start(v, 'winfile'); s(1); start(v, 'notepad'); v.type('abc'); v.key('home', 'alt-s'); time.sleep(.4); v.key('f'); s(.8); v.key('esc', 'esc', 'alt-f4'); s(1); v.key('esc'); time.sleep(.4)
    v.key('alt-spc'); time.sleep(.3); v.key('x'); s(1)

def profile(d, file, section):                  # what an .INI says
    r = {}; at = 0
    for l in d.f.read('WINDOWS/' + file).decode('latin1').split('\r\n'):
        if l.startswith('['): at = l.strip().lower() == f'[{section}]'.lower()
        elif at and '=' in l: k, x = l.split('=', 1); r[k.strip().lower()] = x.strip()
    return r
def differs(d, *want): return d.bad + [f'{f} [{s}] {k}: {profile(d, f, s).get(k)!r}, not {x!r}' for f, s, k, x in want if profile(d, f, s).get(k) != x]
def set_open(v, letter): v.key('ctrl-esc'); time.sleep(.4); v.key('s', 'ret'); time.sleep(.5); v.key('ret'); time.sleep(2.2); v.key('alt-' + letter); time.sleep(1)
def set_back(s, v):                             # a wallpaper and a pattern, tiled, then in the middle
    v.click(420, 380, 2); time.sleep(.5); v.key('up', 'ret'); s(2.5); v.key('alt-w', 't'); s(2); v.key('alt-t'); s(1.5); v.key('alt-p', 'down', 'down', 'down'); s(.6); v.key('alt-a'); s(3)
    v.key('alt-c'); time.sleep(1); v.key('ret'); s(3)
    return lambda d: differs(d, ('WIN.INI', 'desktop', 'wallpaper', 'test.bmp'), ('WIN.INI', 'desktop', 'tilewallpaper', '0')) + ['no pattern'] * (len(profile(d, 'WIN.INI', 'desktop')['pattern'].split()) != 8)
def set_none(s, v):                             # from a wallpaper to none
    set_open(v, 'b'); s(1); v.key('alt-w', 'home'); s(1); v.key('ret'); s(3)
    return lambda d: d.bad + ['still a wallpaper: ' + profile(d, 'WIN.INI', 'desktop')['wallpaper']] * (not profile(d, 'WIN.INI', 'desktop')['wallpaper'].startswith('('))
def set_colors(s, v):                           # one of ours; the picture chooses a part; one of CONTROL.INI is only looked at
    start(v, 'notepad'); set_open(v, 'o'); s(.5); v.key('alt-s', 'home', 'down'); s(.8); v.key('alt-a'); s(2.5); v.click(300, 180); s(.6); v.key('alt-s', 'end'); s(.8); v.key('alt-r'); s(1.5); v.key('esc'); time.sleep(.5); v.key('esc'); s(1.5)
    return lambda d: differs(d, ('WIN.INI', 'colors', 'background', '0 128 128'), ('WIN.INI', 'colors', 'menu', '192 192 192'), ('WIN.INI', 'colors', 'activetitle', '0 0 128'), ('CONTROL.INI', 'current', 'color schemes', 'Vela'))
def set_general(s, v):                          # Spanish, no clock, Vela as the shell, another folder: first one that cannot be
    set_open(v, 'g'); s(.4); v.key('alt-l'); v.key('alt-k', 'alt-v', 'alt-d', 'home', 'shift-end'); path(v, 'q:\\x'); v.key('ret'); s(1); v.key('ret'); time.sleep(.5); v.key('home', 'shift-end'); path(v, 'c:\\work\\mine'); s(.4); v.key('ret'); s(2); v.key('ctrl-esc'); s(.7); v.key('d'); s(2.5)
    v.key('alt-f4'); time.sleep(.8); v.key('ctrl-esc'); time.sleep(.4); v.key('c'); time.sleep(.5); v.key('ret'); time.sleep(2.2); v.key('alt-g'); s(1); v.key('esc')
    return lambda d: differs(d, ('VELA.INI', 'Vela', 'language', 'es'), ('VELA.INI', 'Vela', 'clock', '0'), ('VELA.INI', 'Vela', 'documents', 'C:\\WORK\\MINE'), ('SYSTEM.INI', 'boot', 'shell', 'C:\\VELA\\VELA.EXE')) + ['no folder'] * (d.f.find('WORK/MINE')[1] is None)

PACK = ('VELA.EXE', 'VELAHOOK.DLL', 'VELAFILE.EXE', 'VELASET.EXE', 'VELAFIND.EXE', 'INSTALL.EXE')
def card(img, name):                            # the files as they come, in C:\\CARD; INSTALL.EXE is started.  VELA=, SVGA=: where they were built
    f = Fat(img + '@4032'); pack = {n: open(f"{os.environ['VELA']}/{n}", 'rb').read() for n in PACK}; [f.mkdir(n) for n in ('CARD', 'CARD/VELA', 'CARD/SVGA')]
    for n, b in pack.items(): f.write('CARD/VELA/' + n, b)
    f.write('CARD/SVGA/286SVGA.DRV', open(f"{os.environ['SVGA']}/286SVGA.DRV", 'rb').read())
    for n in PACK:                              # an older Vela for i_update, none for i_new and i_driver
        if f.find('VELA/' + n)[1] is not None: f.remove('VELA/' + n)
        if name in ('i_update', 'i_remove'): f.write('VELA/' + n, pack[n] + b'old' * (name == 'i_update'))
    if name in ('i_new', 'i_driver'): f.remove('VELA')
    f.write('FDAUTO.BAT', f.read('FDAUTO.BAT').replace(b'c:\\vela\\vela.exe', b'c:\\card\\vela\\install.exe').replace(b'win /s', b'win /s' if spanish else b'if exist c:\\windows\\velaupd.bat call c:\\windows\\velaupd.bat\r\nwin /s')); f.save()          # the early 3.1 cannot run it by itself
    if name == 'i_driver': f.remove('WINDOWS/SYSTEM/286SVGA.DRV'); f.save(); ini(img, 'SYSTEM.INI', 'boot', **{'display.drv': 'vga.drv'})
    if name in ('i_update', 'i_remove'): ini(img, 'SYSTEM.INI', 'boot', shell='c:\\vela\\vela.exe'); f = Fat(img + '@4032'); f.write('WINDOWS/VELA.INI', b'[Vela]\r\nFolder=C:\\VELA\r\nShell=progman.exe\r\n'); f.save()
def no_card(img): f = Fat(img + '@4032'); f.write('FDAUTO.BAT', f.read('FDAUTO.BAT').replace(b' c:\\card\\vela\\install.exe', b'')); f.save()
def whole(d, there=True):                       # the files in C:\\VELA are those of the card, or are gone; nothing waits
    for n in PACK:
        have = d.f.find('VELA')[1] is not None and d.f.find('VELA/' + n)[1] is not None
        if have != there or there and d.f.read('VELA/' + n) != d.f.read('CARD/VELA/' + n): d.bad.append(('not the new ' if there else 'still there: ') + n)
        if have and d.f.find('VELA/' + n[:-3] + 'NW_')[1] is not None: d.bad.append('still waits: ' + n)
    if d.f.find('WINDOWS/VELAUPD.BAT')[1] is not None: d.bad.append('VELAUPD.BAT is still there')
    return d
def i_new(s, v):                                # nothing changed in the window; Windows starts again, with Vela
    s.progman(); s(1); v.key('ret'); s(4); v.key('ret'); s(6); v = s.again(no_card); s.ready(); s(1); v.key('ctrl-esc'); s(1)
    return lambda d: differs(whole(d), ('SYSTEM.INI', 'boot', 'shell', 'C:\\VELA\\VELA.EXE'), ('VELA.INI', 'Vela', 'folder', 'C:\\VELA'), ('SYSTEM.INI', 'boot', 'display.drv', '286svga.drv'))
def i_driver(s, v):                             # in Spanish, another folder, beside Program Manager, with the driver and the buttons
    s.progman(); s(1); v.key('alt-s'); s(1.5); v.key('alt-c', 'home', 'shift-end'); path(v, 'c:\\more\\vela'); v.key('alt-j', 'alt-l', 'alt-b'); s(.8); v.key('alt-i'); s(1.5); v.key('s' if spanish else 'y'); s(4); v.key('ret'); s(6)
    v = s.again(no_card); s.ready(); s(2)
    return lambda d: differs(d, ('SYSTEM.INI', 'boot', 'shell', 'progman.exe'), ('SYSTEM.INI', 'boot', 'display.drv', '286svga.drv'), ('SYSTEM.INI', '286svga', 'look', 'vela'), ('WIN.INI', 'windows', 'run', 'C:\\MORE\\VELA\\VELA.EXE'), ('VELA.INI', 'Vela', 'display', 'vga.drv'), ('VELA.INI', 'Vela', 'language', 'es')) + ['no driver'] * (d.f.find('WINDOWS/SYSTEM/286SVGA.DRV')[1] is None) + ['no files'] * (d.f.find('MORE/VELA/VELAFILE.EXE')[1] is None)
def i_update(s, v):                             # Vela runs while a newer one is installed over it
    s.ready(); s(2); v.key('ret'); s(4); v.key('ret'); s(9); v = s.again(no_card); s.ready(); s(1)
    return lambda d: differs(whole(d), ('SYSTEM.INI', 'boot', 'shell', 'C:\\VELA\\VELA.EXE'))
def i_remove(s, v):                             # and Program Manager is back; the driver was not ours to take away
    s.ready(); s(2); v.key('alt-r'); s(1); v.key('s' if spanish else 'y'); s(3); v.key('ret'); s(9); v = s.again(no_card); s.progman(); s(1)
    return lambda d: differs(whole(d, False), ('SYSTEM.INI', 'boot', 'shell', 'progman.exe'), ('SYSTEM.INI', 'boot', 'display.drv', '286svga.drv')) + ['C:\\VELA is still there'] * (d.f.find('VELA')[1] is not None)

def needles(img):                               # needle: ALPHA (across the edge of two pieces), GAMMA (capitals), BETA; and in SECRET, which is hidden.  With an n with tilde: DOS.TXT, WIN.TXT
    f = Fat(img + '@4032'); [f.mkdir(n) for n in ('FT', 'FT/ONE', 'FT/TWO', 'FT/TWO/DEEP')]
    for n, b in (('FT/ONE/ALPHA.TXT', b'x' * 4093 + b'needle' + b'y' * 9000), ('FT/TWO/DEEP/GAMMA.TXT', b'a NEEDLE here'), ('FT/BETA', b'needl needle'), ('FT/ONE/NONE.TXT', b'needl' * 3000), ('FT/EMPTY.TXT', b''), ('FT/TWO/DOS.TXT', b'el \xa4and\xa3 corre'), ('FT/TWO/WIN.TXT', b'EL \xd1AND\xda CORRE')): f.write(n, b)
    f.write('FT/SECRET.TXT', b'needle', 0x22); f.save()
def star(v): v.key('shift-bracket_right' if spanish else 'shift-8')
def find_name(s, v):                            # the whole disk, by name; sorted; opened; shown in its folder
    v.key('ctrl-esc', 'f', 'f', 'ret'); time.sleep(2.2); s(.3); v.type('notepad'); v.key('ret'); s(8); v.key('alt-n'); star(v); v.key('dot'); v.type('bmp'); v.key('comma'); v.type('win'); star(v); v.key('ret'); s(8)
    v.click(420, 193); s(.8); v.click(420, 193); s(.8); v.click(200, 210); s(.5); v.key('alt-f'); s(4); v.key('alt-f4'); time.sleep(1.5); v.click(200, 227); v.key('ret'); s(4)
def find_text(s, v):                            # F3 in a file window: its folder.  ALPHA, BETA, GAMMA; then names with a point or without; the n with tilde
    files(v, 'c:\\ft'); v.key('f3'); time.sleep(2.2); s(.3); v.key('alt-t'); v.type('needle'); v.key('ret'); s(2.5); v.key('alt-w'); star(v); v.key('dot'); star(v); v.key('ret'); s(2.5)
    if spanish: v.key('alt-w', 'alt-t', 'semicolon'); v.type('and'); v.key('ret'); s(2.5)
    v.key('alt-w'); v.type('deep'); v.key('ret'); s(2); v.click(200, 210); v.key('ret'); s(3)
    v.key('alt-f4'); time.sleep(1.5); v.key('esc'); time.sleep(1); set_open(v, 'g'); v.key('alt-l', 'ret'); time.sleep(1.5); v.key('ctrl-esc', 'b'); s(2.2)          # in Spanish
def find_stop(s, v):                            # stopped; a folder that is not there; a drive without a disk; the right button
    v.key('ctrl-esc', 'f', 'f', 'ret'); time.sleep(2.2); v.key('alt-t'); v.type('zzzz'); v.key('ret'); s(1.2); v.key('esc'); s(.8); v.key('alt-l'); path(v, 'c:\\nothere'); v.key('ret'); s(.8); v.key('ret'); v.key('alt-l'); path(v, 'a:'); v.key('ret'); s(4); v.key('ret')
    v.key('alt-w'); v.key('alt-l'); path(v, 'c:\\ft'); v.key('alt-u', 'ret'); s(1.5); v.click(200, 227, 2); s(1); v.key('esc'); s(.5)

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
def wall(s, v):                                 # C:\\WINDOWS\\WIN.INI of this disk has a wallpaper
    s(.5); start(v, 'calc'); v.drag((300, 120), (450, 60)); s(1.5); v.key('alt-f4'); s(1); v.drag((40, 30), (200, 105)); s(.8)

def desk_add(s, v):                             # the right button on a program of the Start menu; then Vela ends and starts again
    v.key('ctrl-esc'); time.sleep(.4); v.key('p'); time.sleep(.6); v.key('ret'); time.sleep(.6); s(0); v.click(300, 364, 2); s(.7); v.key('down', 'down', 'ret'); s(1)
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
    v.key('ctrl-esc', 'f', 'ret'); s(3); v.key('t', 'ret'); s(1); v.key('l', 'ret'); s(.8); v.key('backspace', 'backspace'); s(.8); v.key('w', 'ret'); time.sleep(.6); v.key('alt-v', 'l'); s(2); v.key('alt-v', 'g'); s(3); v.key('pgdn', 'pgdn'); s(2)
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
def calm(s, v):                                 # until nothing changes on the screen: a copy is ready, or a message is there
    for _ in range(40):
        time.sleep(.6)
        if len({v.shot(f'{s.out}/{s.name}.png').tobytes() for _ in range(4) if not time.sleep(.4)}) == 1: return
def f_floppy(s, v):                             # three files to a disk in A: that has room for two
    files(v, 'c:\\test'); v.key('b', 'ctrl-c', 'ctrl-v'); calm(s, v); v.key('ctrl-v'); calm(s, v); v.key('l', 'ctrl-c', 'f4'); path(v, 'a:'); v.key('ret'); calm(s, v); v.key('ctrl-v'); calm(s, v); s(.2); v.key('f4'); path(v, 'c:\\test'); v.key('ret'); time.sleep(1)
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

def s_start(s, v):                              # as the shell: load=, run= (without Vela itself); the menu of the taskbar has no Exit Vela; Shut Down
    s(2); s(2); bar(v); s(.5); v.key('esc', 'esc'); v.key('ctrl-esc'); time.sleep(.4); v.key('up', 'ret'); s(.8); v.key('ret'); time.sleep(2); s(1.5)
def s_dde(s, v):                                # as an installer; then the startup group, and Program Manager reads it all
    s(1); start(v, 'ddetest'); s(8); v.key('ctrl-esc', 'p'); time.sleep(.6); v.key('t'); s(1); v.key('esc', 'esc', 'esc'); v = s.again(); s.ready(); s(2); v.click(420, 380); v.key('ctrl-alt-c'); s(1.5)
    v = s.again(lambda i: ini(i, 'SYSTEM.INI', 'boot', shell='progman.exe')); s.progman(); s(1); v.key('ctrl-tab'); s(1); v.key('ctrl-tab'); s(1); v.key('ctrl-tab'); s(1); v.key('ctrl-tab'); s(1)
    def check(d):
        t = d.f.read('DDEOUT.TXT').decode('latin1'); print(t) if os.environ.get('SHOW') else 0; got = [l.rsplit(': ', 1)[1] for l in t.split('\r\n') if l.startswith('E ') and ': ' in l]
        if got != 'yes yes yes yes NO yes yes NO NO NO'.split() or not t.startswith('1 answered, window') or 'NO ANSWER' in t or '\r\nEND' not in t: d.bad.append('answers: ' + ' '.join(got) + t[:30])
        g = groups(d); x = g.get('Test Games'); y = g.get('Inicio' if spanish else 'StartUp')
        if not x or set(x.items) != {'Solitaire, new', 'Small Calc', 'Read Me 2'}: d.bad.append('items: ' + repr(x and list(x.items)))
        else:
            c = x.items['Small Calc']; d.bad += [f'item: {c}'] * (c['tags'].get(0x8102) != b'\x43\x06' or 0x8103 not in c['tags']); q = x.items['Solitaire, new']; d.bad += [f'item: {q}'] * (q['command'] != 'C:\\VELA\\SOL.EXE' or q['tags'].get(0x8101) != b'C:\\WINDOWS\\\0')
        d.bad += ['Clock is not there'] * (not y or 'Clock' not in y.items) + ['Gone or Nowhere is there'] * ('Gone' in g or 'Nowhere' in g); return d.bad
    return check
def s_edit(s, v):                               # the Start menu changed with the right button and Shift+F10; Mine, then Own, is the fourth group in both languages
    def group(*keys): v.key('ctrl-esc', 'p'); time.sleep(.6); v.key(*keys); time.sleep(.4)
    mine = 'down', 'down', 'down'
    v.key('ctrl-esc', 'p'); time.sleep(.5); v.key('left', 'shift-f10'); s(.6); v.key('down', 'ret'); time.sleep(.7); v.type('Mine'); s(.3); v.key('ret'); time.sleep(1.2)
    for name, file in ('Sums', 'calc.exe'), ('Zap', 'clock.exe'): group(*mine, 'shift-f10'); s(.4); v.key('n', 'ret'); time.sleep(.7); v.type(name); v.key('tab'); v.type(file); s(.3); v.key('ret'); time.sleep(1.2)
    group(*mine, 'ret'); s(.4); v.key('shift-f10'); s(.5); v.key('up', 'ret'); time.sleep(.8); v.type('Adding'); s(.3); v.key('ret'); time.sleep(1.2)
    group(*mine, 'ret'); v.key('down', 'shift-f10'); time.sleep(.4); v.key('r', 'ret'); s(.7); v.key('ret'); time.sleep(1.2)
    group(*mine, 'shift-f10'); time.sleep(.3); v.key('r', 'ret'); time.sleep(.7); v.type('Own'); v.key('ret'); time.sleep(1.2)
    group('up', 'shift-f10'); time.sleep(.3); v.key('up', 'ret'); time.sleep(.7); v.type('Zz'); v.key('ret'); time.sleep(1.2); group('up'); s(.2); v.key('shift-f10'); time.sleep(.3); v.key('r', 'r', 'ret'); time.sleep(1.2)
    v.click(30, 465); time.sleep(.4); v.to(60, 274); time.sleep(.6); v.click(170, 331, 2); s(.6); v.key('esc'); group(*mine, 'ret'); s(.3); v.key('esc', 'esc', 'esc')
    def check(d):
        g = groups(d); o = g.get('Own'); return d.bad + [f'groups: {list(g)}, in Own: {o and o.items}'] * (len(g) != 5 or not o or set(o.items) != {'Adding'} or o.items['Adding']['command'] != 'calc.exe')
    return check
def s_beside(s, v): c = s_edit(s, v); v.click(140, 466); s(1.5); return c      # the same with Program Manager there: it reads the groups again
def s_setup(s, v):                              # Windows Setup makes the groups of Windows again
    start(v, 'setup /p')
    for _ in range(4): s(4)
    s.progman(); v.key('ctrl-esc', 'p'); s(1)
    return lambda d: [f'groups: {[(n, len(x.items)) for n, x in g.items()]}' for g in [groups(d)] if len(g) < 4 or d.bad] + d.bad
def s_dos(s, v):                                # with no window on the desktop, from the Start menu; it asks for its icon and name; to Windows and back; a second one beside the first
    v.key('ctrl-esc', 'p', 'down', 'down', 'ret'); time.sleep(.5); v.key('d'); dos = [s.text(True)]; s(.5); v.key('alt-esc'); dos.append(s.text(False)); s(1.5); v.key('ctrl-esc'); s(.6); v.key('esc')
    start(v, 'command.com'); dos.append(s.text(True)); s(.5); v.type('exit'); v.key('ret'); dos.append(s.text(False)); s(1); v.click(140, 466); dos.append(s.text(True)); s(.5); v.type('exit'); v.key('ret'); dos.append(s.text(False)); s(1.5)
    return lambda d: [f'text and Windows as they should be: {dos}'] * (not all(dos))
def docs(s, v):                                  # the folder does not exist at first; then a link to it on the desktop
    v.key('ctrl-esc'); s(.5); v.key('d'); s(3); v.key('alt-f4'); time.sleep(.8); v.key('ctrl-esc', 'down', 'down', 'shift-f10'); s(.5); v.key('up', 'ret'); s(.8); v.key('d', 'ret'); s(3)
    return lambda d: d.bad + ['no DOCUMENT'] * (not any(n == 'DOCUMENT' and a & 16 for _, n, a, _, _ in d.f.entries())) + ['not in VELA.INI'] * (b'C:\\DOCUMENT\\' not in d.f.read('WINDOWS/VELA.INI'))
def s_switch(s, v):                             # beside Program Manager: on; then it is the shell; off; then Program Manager
    s(.5); bar(v); s(.5); v.key('up', 'up', 'ret'); s(.8); v.key('ret'); time.sleep(1); bar(v); s(.5); v.key('esc'); v = s.again(lambda i: plain(i)); s.ready(); s(1); bar(v, 'up', 'ret'); s(.8); v.key('ret'); v = s.again(); s.progman(); s(1)
    return lambda d: d.bad + ['shell= is not as it was'] * (b'shell=progman.exe' not in d.f.read('WINDOWS/SYSTEM.INI').lower())
def plain(img): f = Fat(img + '@4032'); f.write('FDAUTO.BAT', f.read('FDAUTO.BAT').replace(b' c:\\vela\\vela.exe', b'')); f.save()
def s_rescue(s, v): s.progman(); s(0); v.key('ret'); time.sleep(1); s.progman(); s(0)          # Vela cannot start: Program Manager does

tests = dict(find_name=find_name, find_text=find_text, find_stop=find_stop, i_new=i_new, i_driver=i_driver, i_update=i_update, i_remove=i_remove, set_back=set_back, set_none=set_none, set_colors=set_colors, set_general=set_general, docs=docs, s_start=s_start, s_beside=s_beside, s_setup=s_setup, s_dos=s_dos, s_dde=s_dde, s_edit=s_edit, s_switch=s_switch, s_rescue=s_rescue, f_ask=f_ask, f_cancel=f_cancel, f_words=f_words, f_two=f_two, f_floppy=f_floppy, f_drag=f_drag, f_desk=f_desk, f_look=f_look, f_ops=f_ops, f_bin=f_bin, f_props=f_props, desk_add=desk_add, desk_drop=desk_drop, desk=desk, desk_new=desk_new, desk_top=desk_top, wall=wall, menus=menus, buttons=buttons, windows=windows, dialogs=dialogs, full=full, restart=restart, reboot=reboot, dos=dos, look=look)
def one(name):
    s = Sheet(sys.argv[1], sys.argv[2], name); check = None
    try:
        if name != 's_rescue' and not name.startswith('i_') and not s.ready(): return name + ': NO TASKBAR'
        check = tests[name](s, s.v)
    finally: s.done(check)
    return name + (': FAILED ' + '; '.join(s.bad) if s.bad else ': the disk is right, look at ' if check else ': done, look at ') + f'{sys.argv[2]}/{name}.png'
os.makedirs(sys.argv[2], exist_ok=True)
with ThreadPoolExecutor(int(os.environ.get('VMS', 8))) as e:
    r = list(e.map(one, sys.argv[3:] or tests)); print('\n'.join(r)); sys.exit(any('NO TASKBAR' in x or 'FAILED' in x for x in r))
