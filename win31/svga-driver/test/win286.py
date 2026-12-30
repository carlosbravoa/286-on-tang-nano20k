# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
"""win286.py - a 286 in protected mode with as much of Windows 3.1 as a display driver needs.

Every segment ends at the end of a mapped page with nothing after it, so an access past the
limit stops the run.  Every block of code executed is checked to be 286 code, and every port."""
import struct, sys, collections
from unicorn import *
from unicorn.x86_const import *
import capstone
import ne

class Fault(Exception): pass
PORTS_OK = {0x3C8, 0x3C9}
WINFLAGS = 0x0013                       # protected mode, 286, standard mode
F000_TEXT = b'286 on Tang Nano 20K BIOS'

class CPU:
    GDT = 0x10000
    def __init__(s, board=True):
        u = s.u = Uc(UC_ARCH_X86, UC_MODE_32)
        u.mem_map(s.GDT, 0x10000)
        u.reg_write(UC_X86_REG_GDTR, (0, s.GDT, 0xFFFF, 0))
        s.nsel = 2; s.seg = {}; s.next = 0x1000000; s.free = []
        s.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_16)
        s.seen = set(); s.dac = np_zeros(); s.dacstate = [0, 0, []]; s.ports = collections.Counter()
        s.mode = 3; s.log = []; s.err = None; s.phys = {}; s.vec = {}; s.vesa_ok = True
        s.imports = []; s.impidx = {}; s.hook2f = None; s.blocks = 0; s.insns = 0; s.repaints = 0
        s.colormatch = None; s.anyport = False
        # far return of a call from outside, and the imports
        s.stub = s.alloc(0x1000, code=True); s.stubtop = 16
        s.write(s.stub, 0, b'\xCD\xF1\xF4')
        rom = bytearray(0x10000)
        if board: rom[0xE000:0xE000 + len(F000_TEXT)] = F000_TEXT
        s.rom = s.alloc(0x10000, bytes(rom))
        s.bios = s.alloc(0x1000)                            # 0040h
        s.setdesc(0x40, s.seg[s.bios][0], 0x1000, False)
        # stack: a task's data segment
        s.stack = s.alloc(0x8000)
        s.write(s.stack, 0x0A, struct.pack('<HHH', 0x100, 0x7FF0, 0x7FF0))
        u.hook_add(UC_HOOK_INTR, s.on_int)
        u.hook_add(UC_HOOK_BLOCK, s.on_block)
        u.hook_add(UC_HOOK_MEM_INVALID, s.on_bad)
        u.hook_add(UC_HOOK_INSN, s.on_in, None, 1, 0, UC_X86_INS_IN)
        u.hook_add(UC_HOOK_INSN, s.on_out, None, 1, 0, UC_X86_INS_OUT)
        s.r16 = dict(ax=UC_X86_REG_AX, bx=UC_X86_REG_BX, cx=UC_X86_REG_CX, dx=UC_X86_REG_DX, si=UC_X86_REG_SI,
                     di=UC_X86_REG_DI, bp=UC_X86_REG_BP, sp=UC_X86_REG_SP, ip=UC_X86_REG_IP, cs=UC_X86_REG_CS,
                     ds=UC_X86_REG_DS, es=UC_X86_REG_ES, ss=UC_X86_REG_SS)
    # ---- segments
    def newsel(s, n=1):
        i = s.nsel
        while any((i + k) * 8 in (0x40,) for k in range(n)): i += 1
        s.nsel = i + n; assert s.nsel < 8192
        return i * 8
    def setdesc(s, sel, base, size, code):
        s.seg[sel] = [base, size, code]
        lim = 0xFFFF; acc = 0x9B if code else 0x93
        s.u.mem_write(s.GDT + (sel & ~7), struct.pack('<HHBBBB', lim, base & 0xFFFF, base >> 16 & 255, acc, 0, base >> 24))
    def place(s, size):
        pages = (max(size, 1) + 0xFFF) & ~0xFFF
        a = s.next; s.next += 0x20000; assert pages <= 0x10000
        s.u.mem_map(a, pages); return a + pages - size
    def alloc(s, size, data=b'', code=False, sel=None):
        b = s.place(size); sel = sel or s.newsel(); s.setdesc(sel, b, size, code)
        if data: s.u.mem_write(b, data)
        return sel
    def write(s, sel, off, data): s.u.mem_write(s.seg[sel][0] + off, bytes(data))
    def read(s, sel, off, n): return bytes(s.u.mem_read(s.seg[sel][0] + off, n))
    def w(s, sel, off): return struct.unpack('<H', s.read(sel, off, 2))[0]
    def g(s, r): return s.u.reg_read(s.r16[r])
    def p(s, **k):
        for r, v in k.items(): s.u.reg_write(s.r16[r], v & 0xFFFF)
    # ---- checks
    def fail(s, msg):
        if s.err is None:
            cs, ip = s.g('cs'), s.g('ip')
            s.err = f'{msg} at {s.where(cs, ip)}  ' + ' '.join(f'{r}={s.g(r):04x}' for r in 'ax bx cx dx si di bp sp ds es ss'.split())
        s.u.emu_stop()
    def where(s, cs, ip):
        for d in s.imports_mods if hasattr(s, 'imports_mods') else []:
            if cs in d.sels: return d.sym(d.sels.index(cs) + 1, ip)
        return f'{cs:04x}:{ip:04x}'
    def on_bad(s, u, acc, addr, size, val, d):
        near = [f'{k:04x}+{addr - b:x}(size {z:x})' for k, (b, z, c) in s.seg.items() if -16 <= addr - b < 0x10000 + 16]
        s.fail(f'access {acc} to {addr:x} {near[-2:]}'); return False
    def on_block(s, u, addr, size, d):
        s.blocks += 1
        c = bytes(u.mem_read(addr, size))
        if c in s.seen: return
        n = 0
        for i in s.md.disasm(c, addr):
            n += i.size
            b = i.bytes
            j = 0
            while b[j] in (0xF0, 0xF2, 0xF3, 0x26, 0x2E, 0x36, 0x3E): j += 1
            if b[j] in (0x64, 0x65, 0x66, 0x67, 0x0F): return s.fail('386 code: ' + i.mnemonic + ' ' + i.op_str)
        if n != size: return s.fail(f'not decoded: {c[n:].hex()}')
        s.seen.add(c)
    def on_in(s, u, port, size, d):
        if s.anyport: return 0
        s.ports['in %x' % port] += 1; s.fail('in from port %x' % port); return 0
    def on_out(s, u, port, size, val, d):
        if s.anyport: return
        s.ports['out %x' % port] += 1
        if port not in PORTS_OK or size != 1: return s.fail('out to port %x' % port)
        if port == 0x3C8: s.dacstate = [val & 255, 0, []]; return
        st = s.dacstate
        if val > 63: return s.fail('DAC value %x' % val)
        st[2].append(val)
        if len(st[2]) == 3: s.dac[st[0]] = st[2]; st[0] = (st[0] + 1) & 255; st[2] = []
    # ---- interrupts and imports
    def on_int(s, u, n, d):
        try: s._int(n)
        except Exception as e: s.fail(f'{type(e).__name__}: {e} in int {n:x}')
    def _int(s, n):
        if n == 0xF1: s.u.emu_stop(); s.finished = True; return
        if n == 0xF0: return s.imported((s.g('ip') - 2 - 16) // 8)
        ax = s.g('ax')
        if n == 0x10: s.log.append(('int10', ax, s.g('bx'))); return s.int10(ax)
        if n == 0x21:
            if ax >> 8 == 0x30: return s.p(ax=0x0005)
            if ax >> 8 == 0x35: o, g = s.vec.get(ax & 255, (0x1234, 0)); return s.p(bx=o, es=g)
            if ax >> 8 == 0x25: s.vec[ax & 255] = (s.g('dx'), s.g('ds')); return
        if n == 0x2F: s.log.append(('int2f', ax)); return
        s.fail('interrupt %x ax=%x' % (n, ax))
    def int10(s, ax):
        if ax == 0x4F02:
            if s.vesa_ok and s.g('bx') == 0x101:
                s.mode = 0x101; s.screen_clear(); s.write(s.bios, 0x49, b'\x5F'); s.p(ax=0x004F)
            else: s.p(ax=0x014F)
        elif ax >> 8 == 0: s.mode = ax & 255; s.write(s.bios, 0x49, bytes([ax & 0x7F])); s.screen_junk()
        elif ax == 0x1130: s.p(cx=16, dx=24, bp=0, es=s.rom)
        elif ax >> 8 in (0x11, 0x12): pass
        else: s.fail('int 10 ax=%x' % ax)
    def stubfor(s, mod, name):
        k = (mod, name)
        if k not in s.impidx:
            s.impidx[k] = len(s.imports); s.imports.append(k)
            f = getattr(s, f'i_{mod}_{name}', None); n = f.__defaults__[0] if f else 0
            o = 16 + 8 * s.impidx[k]
            s.write(s.stub, o, b'\xCD\xF0' + (b'\xCA' + struct.pack('<H', n) if n else b'\xCB'))
        return s.stub, 16 + 8 * s.impidx[k]
    def arg(s, i): return s.w(s.g('ss'), s.g('sp') + 4 + 2 * i)      # 0 = the last one pushed
    def imported(s, k):
        k = s.imports[k]; f = getattr(s, f'i_{k[0]}_{k[1]}', None)
        if not f: return s.fail(f'import {k} not known')
        s.p(bx=0xBBBB, cx=0xCCCC, dx=0xDDDD, es=0)          # what a callee may destroy
        r = f()
        if r is not None: s.p(ax=r)
    def i_KERNEL_175(s, n=2):                               # AllocSelector
        sel = s.newsel(); a = s.arg(0) & ~3
        if a: s.setdesc(sel, *s.seg[a])
        return sel
    def i_KERNEL_176(s, n=2):                               # FreeSelector
        a = s.arg(0); s.log.append(('free', a)); return 0
    def i_KERNEL_170(s, n=2): sel = s.newsel(); b, z, c = s.seg[s.arg(0)]; s.setdesc(sel, b, z, False); return sel
    i_KERNEL_171 = i_KERNEL_170
    def i_KERNEL_177(s, n=4):                               # PrestoChangoSelector(source, dest)
        b, z, c = s.seg[s.arg(1)]; s.setdesc(s.arg(0), b, z, not c); return s.arg(0)
    def i_KERNEL_206(s, n=2):                               # AllocSelectorArray
        k = s.arg(0); sel = s.newsel(k)
        for i in range(k): s.setdesc(sel + 8 * i, 0xFF000000, 0, False)
        return sel
    def i_KERNEL_187(s, n=6):                               # SetSelectorBase(sel, base)
        s.phys[s.arg(2)] = s.arg(0) | s.arg(1) << 16; s.screen_map(s.arg(2)); return s.arg(2)
    def i_KERNEL_189(s, n=6): assert s.arg(0) == 0xFFFF and s.arg(1) == 0; return 0
    def i_KERNEL_47(s, n=4): return 0x0777                  # GetModuleHandle
    def i_KERNEL_50(s, n=6): s.log.append(('getproc', s.arg(0), s.arg(1))); o = s.stubfor('X', 'proc%d' % s.arg(0)); s.p(dx=o[0]); return o[1]
    look = b''                                              # what SYSTEM.INI says of look= in [286svga]
    def i_KERNEL_128(s, n=22):                              # GetPrivateProfileString(section, key, default, buffer, size, file)
        t = lambda i: s.read(s.arg(i + 1), s.arg(i), 16).split(b'\0')[0]
        assert (t(9), t(7), t(5), t(0)) == (b'286svga', b'look', b'', b'system.ini') and s.arg(2) == 8
        s.write(s.arg(4), s.arg(3), s.look[:7] + b'\0'); return len(s.look[:7])
    def i_X_proc275(s, n=0): s.repaints += 1
    def i_KEYBOARD_100(s, n=2): return 1
    # ---- the picture
    def screen_map(s, sel):
        """the driver tells where its selectors point: give each its own memory with a guard after it"""
        P = s.phys[sel]; n, r = divmod(P - 0x7B0000, 65280)
        size = {0: 65280, 1: 65280, 2: 65280, 3: 65280, 4: 480 * 640 - 4 * 65280}.get(n) if r == 0 else None
        if size is None: s.setdesc(sel, 0xFF000000, 0, False); return
        if not hasattr(s, 'tiles'): s.tiles = {}
        if n not in s.tiles: s.tiles[n] = (s.place(size), size)
        s.setdesc(sel, *s.tiles[n], False)
    def screen_get(s): return b''.join(bytes(s.u.mem_read(*s.tiles[i])) for i in range(5))
    def screen_put(s, d):
        o = 0
        for i in range(5): b, z = s.tiles[i]; s.u.mem_write(b, d[o:o + z]); o += z
    def screen_clear(s):
        if hasattr(s, 'tiles'): s.screen_put(bytes(307200))
    def screen_junk(s):
        if hasattr(s, 'tiles'): s.screen_put(bytes([0xE5]) * 307200)
    # ---- calls
    def call(s, sel, off, args=b'', regs={}, sp=0x7FE0, count=0):
        """args: bytes as they lie on the stack (last argument lowest)"""
        sp -= len(args); s.write(s.stack, sp, args); sp -= 4; s.write(s.stack, sp, struct.pack('<HH', 0, s.stub))
        s.p(ss=s.stack, sp=sp, bp=0x5555, si=0x1111, di=0x2222, ds=s.stack, es=0, ax=0, bx=0, cx=0, dx=0)
        s.p(**regs); s.p(cs=sel); s.u.reg_write(UC_X86_REG_EFLAGS, 0x202)
        s.err = None; s.finished = False
        if not hasattr(s, 'clean'): s.clean = s.u.context_save()
        try: s.u.emu_start(off, 0xFFFFFFF0, count=count)
        except UcError as e: s.err = s.err or f'{e} at {s.where(s.g("cs"), s.g("ip"))}'
        if s.err: s.u.context_restore(s.clean); raise Fault(s.err)
        if not s.finished: raise Fault('stopped at ' + s.where(s.g('cs'), s.g('ip')))
        if s.g('sp') != sp + 4 + len(args): raise Fault(f'stack: sp={s.g("sp"):x}, not {sp + 4 + len(args):x}')
        if not regs:
            for r, v in (('si', 0x1111), ('di', 0x2222), ('bp', 0x5555), ('ds', s.stack)):
                if s.g(r) != v: raise Fault(f'{r} not preserved: {s.g(r):x}')
        if s.u.reg_read(UC_X86_REG_EFLAGS) & 0x400: raise Fault('direction flag left set')
        return s.g('ax') | s.g('dx') << 16

def np_zeros():
    import numpy as np
    return np.zeros((256, 3), np.uint8)

class Driver:
    CONST = {('KERNEL', 113): 3, ('KERNEL', 114): 8, ('KERNEL', 178): WINFLAGS}
    def __init__(d, cpu, path):
        d.c = cpu; n = d.ne = ne.NE(path); d.path = path
        if not hasattr(cpu, 'imports_mods'): cpu.imports_mods = []
        cpu.imports_mods.append(d)
        d.sels = []
        for g in n.segs:
            size = max(g['min'], len(g['data'])); size += 0x400 * (g['flags'] & 1)
            d.sels.append(cpu.alloc((size + 1) & ~1, g['data'], code=not g['flags'] & 1))
        d.ds = d.sels[n.autods - 1]
        for o, (sg, off, fl) in n.ents.items():              # as the loader does it: exported entries load DS
            if fl & 3 == 3 and cpu.read(d.sels[sg - 1], off, 3) in (b'\x1E\x58\x90', b'\x8C\xD8\x90'):
                cpu.write(d.sels[sg - 1], off, b'\xB8' + struct.pack('<H', d.ds))
        for sg, g in enumerate(n.segs):
            sel = d.sels[sg]
            for t, f, off, a, b in g['rel']:
                k = f & 3; add = f & 4
                if k == 0:
                    if a & 255 == 255: ts, to, _ = n.ents[b]
                    else: ts, to = a & 255, b
                    v = (d.sels[ts - 1], to)
                elif k == 1:
                    key = (n.mods[a - 1], b)
                    if key in d.CONST: v = (0, d.CONST[key])
                    elif key == ('KERNEL', 194): v = (0, cpu.rom)
                    elif key == ('KERNEL', 174): v = (0, cpu.stack)
                    else: v = cpu.stubfor(*key)
                elif k == 3: continue
                else: raise Fault('import by name')
                while True:
                    old = cpu.w(sel, off); ad = 0
                    if t == 0:
                        cpu.write(sel, off, bytes([(cpu.read(sel, off, 1)[0] * bool(add) + v[1]) & 255])); break
                    if t == 2: x = struct.pack('<H', v[0])
                    elif t == 3: x = struct.pack('<HH', v[1], v[0])
                    elif t == 5: x = struct.pack('<H', (v[1] + (old if add else 0)) & 0xFFFF)
                    else: raise Fault(f'relocation {t}')
                    cpu.write(sel, off, x)
                    if add or old == 0xFFFF: break
                    off = old
        d.syms = {}
        import os, re
        mp = os.path.splitext(path)[0] + '.MAP'
        if os.path.exists(mp):
            for m in re.finditer(r'(?m)^ ([0-9A-F]{4}):([0-9A-F]{4})\s+(?:Imp\s+)?(\S+)', open(mp, errors='replace').read()):
                d.syms.setdefault(int(m[1], 16), []).append((int(m[2], 16), m[3]))
            for v in d.syms.values(): v.sort()
    def sym(d, sg, ip):
        b = [x for x in d.syms.get(sg, []) if x[0] <= ip]
        return f'{sg}:{ip:04x}' + (f' ({b[-1][1]}+{ip - b[-1][0]:x})' if b else '')
    def addr(d, name):
        for sg, v in d.syms.items():
            for o, nm in v:
                if nm.upper() == name.upper(): return d.sels[sg - 1], o
        raise KeyError(name)
    def init(d):
        return d.c.call(d.sels[d.ne.cs - 1], d.ne.ip, regs=dict(di=d.ds, ds=d.ds, cx=0, si=0, es=0)) & 0xFFFF
    def __call__(d, name, *args, **kw):
        """args: ints are words, (sel, off) pairs are far pointers, ('d', n) doublewords"""
        b = b''
        for a in args:
            if isinstance(a, tuple) and a[0] == 'd': x = struct.pack('<I', a[1] & 0xFFFFFFFF)
            elif isinstance(a, tuple): x = struct.pack('<HH', a[1], a[0])
            elif a is None: x = bytes(4)
            else: x = struct.pack('<H', a & 0xFFFF)
            b = x + b
        sg, off, _ = d.ne.ents[d.ne.names[name.upper()]]
        return d.c.call(d.sels[sg - 1], off, b, **kw)
