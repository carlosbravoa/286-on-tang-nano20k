"""vm.py - Windows 3.1 in QEMU as it is on the board, for tests: keys in, pictures of the screen out.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

    from vm import VM
    v = VM('disk.img')                          # icount='shift=7,sleep=on': about as slow as the board
    v.type('win /s\\n'); time.sleep(10); v.key('alt-f4'); v.shot('a.png'); v.quit()"""
import os, socket, subprocess, tempfile, time

KEYS = {' ': 'spc', '\n': 'ret', '.': 'dot', '\\': 'backslash', ':': 'shift-semicolon', '/': 'slash', '-': 'minus', '*': 'shift-8'}   # of a US keyboard

class VM:
    def __init__(s, img, mem=7, icount=None, bios='/usr/share/seabios/bios-256k.bin'):
        s.dir = tempfile.mkdtemp(); mon = s.dir + '/mon'
        cmd = ['qemu-system-i386', '-display', 'none', '-machine', 'pc', '-cpu', '486', '-m', str(mem), '-bios', bios, '-vga', 'none', '-device', 'VGA,vgamem_mb=1',
               '-drive', f'file={img},format=raw,if=ide', '-monitor', f'unix:{mon},server=on,wait=off', '-net', 'none']
        if icount: cmd += ['-icount', icount]
        s.p = subprocess.Popen(cmd, stdout=open(s.dir + '/log', 'w'), stderr=subprocess.STDOUT)
        for _ in range(50):
            time.sleep(.1)
            try: s.c = socket.socket(socket.AF_UNIX); s.c.connect(mon); break
            except OSError: pass
        s._answer()
    def _answer(s):
        b = b''
        while not b.endswith(b'(qemu) '):
            d = s.c.recv(65536)
            if not d: break
            b += d
        return b.decode('latin1')
    def cmd(s, x): s.c.sendall((x + '\n').encode()); return s._answer()
    def key(s, *keys):                          # QEMU's names: 'right', 'ret', 'ctrl-o'
        for k in keys: s.cmd(f'sendkey {k} 30'); time.sleep(.05)
    def type(s, text):
        for ch in text: s.key(KEYS.get(ch) or ('shift-' + ch.lower() if ch.isupper() else ch))
    def shot(s, name):
        from PIL import Image
        p = s.dir + '/screen.ppm'
        if os.path.exists(p): os.remove(p)
        s.cmd('screendump ' + p)
        im = Image.open(p).convert('RGB'); im.save(name); return im
    def quit(s):
        try: s.c.sendall(b'quit\n')
        except OSError: pass
        s.p.wait(10)
