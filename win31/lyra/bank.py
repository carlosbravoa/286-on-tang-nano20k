#!/usr/bin/env python3
"""bank.py FREEDOOM OUT - the instruments of Lyra (gm.op2) from the sources of Freedoom, whose directory is given.
Its files are only read, as text and bytes: nothing of them is run.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

An instrument has 36 bytes: flags (1: always the same note, 4: two voices), tuning of the second voice (128: none), the note;
and for each voice the registers 20 60 80 E0, 40 (two parts) of the modulator, C0, the same of the carrier, a zero, and
what to add to the note.  128 of General MIDI, and its percussion from key 35 to 81."""
import ast, os, re, struct, sys
NOTE = {n: i for i, n in enumerate(['C', 'Cs', 'D', 'Ds', 'E', 'F', 'Fs', 'G', 'Gs', 'A', 'As', 'B'])}
NOTE.update(Db=1, Eb=3, Gb=6, Ab=8, Bb=10)
def value(n, octaves):
    if isinstance(n, ast.Attribute): return octaves[n.value.id] + NOTE[n.attr]
    return ast.literal_eval(n)
def main(src, out):
    d = os.path.join(src, 'lumps/genmidi'); text = open(d + '/config.py').read(); mid = open(d + '/midi.py').read()
    octaves = {('On' if m else 'O') + n: 12 * (int(n) * (-1 if m else 1) + 5) for m in (0, 1) for n in map(str, range(6))}
    lists = {t.targets[0].id: t.value.elts for t in ast.parse(text).body if isinstance(t, ast.Assign)}; o = b''; names = 0
    for call in lists['INSTRUMENTS'] + lists['PERCUSSION']:
        files = []; k = {}                      # some places have no instrument: a name is there, not a call
        if isinstance(call, ast.Call): files = [ast.literal_eval(a) for a in call.args]; k = {w.arg: value(w.value, octaves) for w in call.keywords}
        o += struct.pack('<HBB', ('note' in k) | 4 * (len(files) == 2), 128 + k.get('tune', 0), k.get('note', 0))
        for i in (0, 1):
            b = bytes(11)
            if i < len(files):
                raw = open(os.path.join(d, 'instruments', os.path.basename(files[i])), 'rb').read(); assert raw[:4] == b'SBI\x1a', files[i]; b = raw[36:47]
            m20, c20, m40, c40, m60, c60, m80, c80, me0, ce0, c0 = b
            o += struct.pack('<14Bh', m20, m60, m80, me0 & 3, m40 & 0xC0, m40 & 63, c0 & 15, c20, c60, c80, ce0 & 3, c40 & 0xC0, c40 & 63, 0, k.get('off%d' % (i + 1), 0) if i < len(files) else 0)
        names += 1
    assert names == 175, names; open(out, 'wb').write(o); print(names, 'instruments,', len(o), 'bytes')
main(*sys.argv[1:3])
