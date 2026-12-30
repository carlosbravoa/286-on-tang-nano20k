#!/usr/bin/env python3
"""md.py LIB FONTS DIR SEED [SECONDS] [FILES...] - Markdown, against markdown-it (python3-markdown-it): what Folio reads is what that reads,
and what Folio writes means to it the same as the file did; what is written is read again just the same; documents of any kind go there and back.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import ctypes, os, random, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from model import Doc
from markdown_it import MarkdownIt
M = MarkdownIt('commonmark').enable(['table', 'strikethrough']); M.validateLink = lambda u: True; GREY, BLUE = 0x787878, 0xFF0000; B, I, U, S, UP, DN, CODE, LINK = 1, 2, 4, 8, 16, 32, 64, 128
TAGS = {'b': B, 'strong': B, 'i': I, 'em': I, 'u': U, 'ins': U, 's': S, 'del': S, 'strike': S, 'sup': UP, 'sub': DN}
def cp(s):                                      # as Folio has the letters: some that Windows does not have become others
    o = []
    for c in s:
        if ord(c) < 128: o.append(c); continue
        v = ANSI(ord(c)); o.append(bytes([v]).decode('cp1252', 'replace') if v else '')
    return ''.join(o)
NOTE = re.compile(r'\[\^[^\]\s]+\]')
def body(t):                                    # without what is before it between --- and ---
    t = t.lstrip('\ufeff'); m = re.match(r'---\n(?=\S[^\n]*:)(.*?\n)?(---|\.\.\.)(\n|$)', t, re.S); return (t[m.end():], m[0]) if m and m[0].count('\n') <= 201 else (t, '')
def brief(x, y):                                # where they are not the same
    if x and y and x[:3] == y[:3] and x[0] not in ('code', 'row') and len(x) > 3 and isinstance(x[3], list) and isinstance(y[3], list):
        a, b = x[3], [c for c in y[3] if c[1] is not None and not c[0].isspace()]; k = next((i for i, (u, v) in enumerate(zip(a, b)) if u != v), min(len(a), len(b))); w = lambda z: ''.join(c[0] for c in z[max(0, k - 25):k + 25]) + ' ' + str([c[1] for c in z[max(0, k - 2):k + 3]]); return f'{x[:3]} at {k}\n   {w(a)!r}\n   {w(b)!r}'
    if x and y and x[0] == y[0] == 'row' and x[:3] == y[:3]:
        for u, v in zip(x[3], [plain(z) for z in y[3]] if ' ' in str(y[3]) or None in [c[1] for z in y[3] for c in z] else y[3]):
            if u != v: return f'cell\n   {u}\n   {v}'[:700]
    return f'\n   {str(x)[:300]}\n   {str(y)[:300]}'
def inline(ts, base=0):                         # (character, how it looks) without spaces; pictures and HTML apart
    o = []; f = base; st = []; bits = {}; up = []   # <b> and the like, if they go in pairs
    for i, t in enumerate(ts or []):
        m = re.fullmatch(r'<(/?)(\w+)>', t.content) if t.type == 'html_inline' else None
        if m and m[2].lower() in TAGS:
            if not m[1]: up.append((i, m[2].lower()))
            else:
                for j in range(len(up) - 1, -1, -1):
                    if TAGS[up[j][1]] == TAGS[m[2].lower()]: bits[up[j][0]] = TAGS[up[j][1]]; bits[i] = -TAGS[up[j][1]]; del up[j:]; break
    extra = 0
    for i, t in enumerate(ts or []):
        if i in bits: extra = extra | bits[i] if bits[i] > 0 else extra & ~-bits[i]; continue
        if t.type in ('text', 'code_inline', 'text_special'): o += [(c, f | extra | (CODE if t.type == 'code_inline' else 0)) for c in cp(NOTE.sub('', t.content) if t.type == 'text' else t.content) if not c.isspace()]
        elif t.type.endswith('_open'): st.append(f); f |= {'strong': B, 'em': I, 's': S, 'link': LINK}[t.type[:-5]]
        elif t.type.endswith('_close'): f = st.pop()
        elif t.type in ('image', 'html_inline') and not re.match('<br *(/)?>', t.content): o.append(('\0', re.sub(r'\s+', '', t.content if t.type[0] == 'h' else t.attrs['src'])))
    return o
def wanted(text):                               # blocks as markdown-it sees them
    o = []; q = l = 0; mark = []; ts = M.parse(text); row = None
    for i, t in enumerate(ts):
        k = t.type
        if k == 'blockquote_open': q += 1
        elif k == 'blockquote_close': q -= 1
        elif k in ('bullet_list_open', 'ordered_list_open'): mark.append([k[0], t.attrs.get('start', 1)])
        elif k in ('bullet_list_close', 'ordered_list_close'): mark.pop()
        elif k == 'list_item_open': l += 1; o.append(['item', q, l, mark[-1][0] if mark[-1][0] == 'b' else mark[-1][1]]); mark[-1][1] += 1
        elif k == 'list_item_close': l -= 1
        elif k == 'inline':
            p = ts[i - 1].type; h = p == 'heading_open'
            if row is not None: row.append(inline(t.children, B if p == 'th_open' else 0))
            else: f = inline(t.children, B if h else 0); m = re.match(r'\[[ xX]\](?=\s)', t.content) if o and o[-1][0] == 'item' and not h else None; o.append([ts[i - 1].tag, q, l, f[len(m[0].replace(' ', '')):] if m else f])
        elif k == 'fence' or k == 'code_block': o.append(['code', q, l, cp(t.content).rstrip('\n').split('\n'), t.info.strip()])
        elif k == 'hr': o.append(['hr', q, l])
        elif k == 'html_block': o.append(['html', q, l, re.sub(r'\s+', '', cp(t.content))])
        elif k == 'tr_open': row = []
        elif k == 'tr_close': o.append(['row', q, l, row]); row = None
    return o
def got(D):                                     # and as Folio has them
    o = []; code = 0
    for at, (t, looks, p, e) in enumerate(D.paras()):
        q = p['right'] // 500; l = (p['left'] - q * 500) // 360; f = []; 
        if p['list']: o.append(['item', q, l, 'b' if p['list'] == 1 else D.L.number_of(at)])
        elif p['first'] < 0 and (m := re.match(r'(\d+)[.)]\t', t)): o.append(['item', q, l, int(m[1])]); t = t[m.end():]; looks = looks[m.end():]
        for c, (fo, sz, fl, co) in zip(t, looks): f.append((c, None if co == GREY else (fl & 63 & ~(U if co == BLUE else 0)) | (CODE if fo == 'Courier New' else 0) | (LINK if co == BLUE else 0)))
        if not p['list'] and not p['first'] and not p['style'] and not p['after'] and (looks[0][0] if looks else e[0]) == 'Courier New' and all(x[0] == 'Courier New' for x in looks):
            on = code; code = 1
            if on and o and o[-1][0] == 'code' and not p['before'] and o[-1][1:3] == [q, l]: o[-1][3].append(t)
            elif looks and looks[0][3] == GREY: o.append(['code', q, l, [], t])
            else: o.append(['code', q, l, [t], ''])
            continue
        code = 0
        if p['tabs']: cells = [[]]; [cells.append([]) if c == '\t' else cells[-1].append((c, x)) for c, x in f]; o.append(['row', q, l, cells])
        elif p['align'] == 1: o.append(['hr', q, l])
        elif looks and all(x[3] == GREY for x in looks): o.append(['grey', q, l, re.sub(r'\s+', '', t)])
        elif t.strip(): o.append(['h%d' % (p['style'] + {24: 0, 22: 1, 20: 2, 18: 3}.get(looks[0][1], 0) if p['style'] == 3 else p['style']) if p['style'] else 'p', q, l, f])
    return o
def plain(f):                                   # without what is grey, and without spaces
    return [(c, x) for c, x in f if x is not None and not c.isspace() and c != '\xa0']
def differ(a, b):                               # what Folio read is not what it should
    a = [x for x in a if x[0] in ('item', 'code', 'hr', 'row') or x[3]]; b = list(b); i = 0
    for x in a:
        if i >= len(b): return x, None
        y = b[i]
        if x[0] == y[0] == 'row' and len(x[3]) == 1: y[3] = y[3][:1]
        if x[0] == 'item': ok = y == x
        elif x[0] == 'code': ok = y[0] == 'code' and y[1:3] == x[1:3] and y[4] == x[4] and '\n'.join(y[3]).rstrip() == '\n'.join(x[3]).rstrip()
        elif x[0] == 'html': ok = y[0] == 'grey'
        elif x[0] == 'hr': ok = y[:3] == x[:3]
        elif x[0] == 'row': ok = y[0] == 'row' and any(c[0] == '|' for c in y[3][-1]) or y[0] == 'row' and [[c for c in z if c[0] != '\0' and c[0] != '\xa0'] for z in x[3]] == [plain(z) for z in y[3]]
        else:
            z = [c for c in x[3] if c[0] != '\0']
            if len(z) < len(x[3]) and any(isinstance(c[1], int) and c[1] & LINK for c in z): ok = y[:3] == x[:3]        # a link around a picture stays as it is written
            elif not z and y[0] != x[0]: ok = y[0] == 'grey' or not x[3]; i -= not x[3]
            elif y[0] == 'grey' and '](' in y[3]: ok = y[1:3] == x[1:3]
            else: ok = y[:3] == x[:3] and (z == plain(y[3]) or '](' in ''.join(c for c, v in y[3] if v is None))      # so does one around HTML or another link
        if not ok: return x, y
        i += 1
    return None if i == len(b) or (i == len(b) - 1 and b[i][0] == 'grey' and ']:' in b[i][3]) else (None, b[i])     # definitions that nothing uses
def means(text):                                # to markdown-it, apart from what cannot be the same: spaces, and lists of the same kind one after the other
    o = [x for x in wanted(text) if not (x[0] not in ('item', 'code', 'hr') and not x[3]) and not (x[0] == 'code' and not x[4] and not any(x[3]))]
    return [x if x[0] == 'code' else ['html'] + x[1:3] if x[0] == 'html' or x[0] == 'p' and all(c[0] == '\0' for c in x[3]) else x[:4] for x in o]
def one(D):                                     # paragraphs without spaces; numbers as they are seen, of the list or in the text
    o = []
    for at, (t, looks, p, e) in enumerate(D.paras()):
        m = re.match(r'(\d+)[.)]\t', t) if p['first'] < 0 and not p['list'] else None; n = f'{D.L.number_of(at)}.' if p['list'] == 2 else m[1] + '.' if m else ''; k = m.end() if m else 0; f = [(c, x) for c, x in zip(t[k:], looks[k:]) if not c.isspace()]
        if f and not n and not p['list'] and o and o[-1][2]: o[-1] = (o[-1][0] + ''.join(c for c, x in f), o[-1][1] + [x for c, x in f], 0); continue     # an item that begins with an empty quote
        if n or f: o.append((n + ''.join(c for c, x in f), [None] * len(n) + [x for c, x in f], not f))
    return o
def lines(t, looks, p, e):                      # a paragraph that is written as lines of code
    return not (p['list'] or p['style'] or p['after'] or p['align']) and all(x[0] == 'Courier New' for x in looks or [e])
def main():
    global ANSI; D = Doc(sys.argv[1], sys.argv[2]); ANSI = D.L.ansi_of; ANSI.restype = ctypes.c_uint8; T = sys.argv[3]; seed = int(sys.argv[4]); end = time.time() + float(sys.argv[5] if len(sys.argv) > 5 else 10); os.makedirs(T, exist_ok=True); bad = n = 0; f1, f2 = f'{T}/m{seed}.md', f'{T}/n{seed}.md'
    def there(text, name):                      # 0: right
        open(f1, 'w', newline='').write(text); D.L.t_fresh(); main_, front = body(text); e = D.load(f1)
        if e: return f'{name}: not read, {e}'
        d = differ(wanted(cp(main_)), [x for x in got(D)][bool(front):]) if '~' not in text.replace('~~', '') else None
        if d: return f'{name}: read otherwise {brief(*d)}'
        a = one(D)
        if not D.L.t_fits(): return f'{name}: does not fit'
        if D.save(f2, 'md'): return f'{name}: not saved'
        w = open(f2, encoding='utf-8', newline='').read().replace('\r\n', '\n'); D.L.t_fresh(); D.load(f2); b = one(D)
        if a != b:
            for x, y in zip(a, b):
                if x[:2] != y[:2]: k = next((i for i, (u, v) in enumerate(zip(x[1], y[1])) if u != v or x[0][i] != y[0][i]), min(len(x[0]), len(y[0]))); return f'{name}: read again otherwise at {k}\n   {x[0][max(0, k - 40):k + 40]!r} {x[1][k:k + 2]}\n   {y[0][max(0, k - 40):k + 40]!r} {y[1][k:k + 2]}'
            return f'{name}: {len(a)} and {len(b)} paragraphs'
        x, y = means(cp(main_)), means(body(w)[0])
        for u, v in zip(x, y):
            if u[0] == v[0] and isinstance(u[-1], list): u, v = [[c if c[0] != '?' else '?' for c in z[-1]] if z[0] not in ('code', 'row') else z for z in (u, v)]        # signs that Windows does not have
            if u != v and not (u[0] == v[0] == 'row' and u[:3] == v[:3] and len(u[3]) == len(v[3]) and u[3][:-1] == v[3][:-1] and any(c[0] == '|' for c in v[3][-1])): return f'{name}: means another thing {brief(u, v)}'
        return f'{name}: means more or less, {len(x)} {len(y)}' if len(x) != len(y) else 0
    if len(sys.argv) > 6:
        for f in sys.argv[6:]:
            try: t = open(f, encoding='utf-8').read()
            except UnicodeDecodeError: continue
            r = there(t, f); n += 1; bad += bool(r)
            if r and bad < 25: print('BAD' , r)
        print(f'md: {n} files, {bad} not right'); return
    R = random.Random(seed); hurt = 0
    ATOMS = 'word two, *it* _it_ **bold** ***both*** `code` ``a`b`` [link](http://a.b/c_d) [t](<x y> "title") <http://auto.x> ![p](q.png) <kbd>K</kbd> <b>B</b> H<sub>2</sub>O \\* &amp; &copy; a_b_c 2*3 x~~gone~~y (par) [no] **b *bi* b** *i `c` i* « ñ é — é” it\'s 1. - + # > a|b ! [r][ref] [ref] [![b](c)](d) [**x** y](z) a<br>b ** * _ [ ] < & \\'.split(' ')
    def words(k): return ' '.join(R.choices(ATOMS, k=k)) if R.random() < .8 else ''.join(R.choices(ATOMS, k=k))
    def block(d):
        k = R.randrange(13); pre = lambda a, b, t: '\n'.join((a if i == 0 else b if x else '') + x for i, x in enumerate(t.split('\n')))
        if k < 3 or d > 3: return '\n'.join(words(R.randrange(1, 9)) + R.choice(['', '', '  ']) for _ in range(R.choice([1, 1, 2, 3]))).rstrip()
        if k == 3: return '#' * R.randrange(1, 7) + ' ' + words(3) + R.choice(['', ' ##'])
        if k == 4: return R.choice(['```', '~~~~', '```c']) + '\nint x;\n\n  *y\n\tz' if 0 else (lambda f: f[0] + '\nint x;\n\n  *y* `z\n\tw\n' + f[1])(R.choice([('```', '```'), ('~~~~', '~~~~'), ('```c', '```'), ('````md x', '````')]))
        if k == 5: return '    code *x*\n\n      more'
        if k in (6, 7): return '\n'.join(pre('- ', '  ', block(d + 1)) + R.choice(['', '\n']) for _ in range(R.randrange(1, 4))).rstrip('\n')
        if k == 8: s0 = R.choice([1, 1, 3, 9]); e_ = R.choice('..)'); return '\n'.join(pre(f'{s0 + i}{e_} ', ' ' * len(f'{s0 + i}. '), block(d + 1) if s0 == 1 else 'w ' + words(5)) + R.choice(['', '\n']) for i in range(R.randrange(1, 4))).rstrip('\n')
        if k == 9: return pre('> ', '> ', block(d + 1)).replace('\n\n', '\n>\n')
        if k == 10: n_ = R.randrange(1, 5); c = lambda: words(2).replace('|', '\\|').replace('``a`b``', 'q'); return '\n'.join(['| ' + ' | '.join(c() for _ in range(n_)) + ' |', '|' + '|'.join(R.choice(['---', ':-:', '--:', ':--']) for _ in range(n_)) + '|'] + ['| ' + ' | '.join(c() for _ in range(n_)) + ' |' for _ in range(R.randrange(4))])
        if k == 11: return R.choice(['---', '***', '_ _ _'])
        return R.choice(['<div>\nhey *x*\n</div>', '<!-- a\nb -->', words(3) + '\n===', words(3) + '\n---', '<pre>\nx\n</pre>'])
    other = 0
    while time.time() < end:
        n += 1; t = '\n\n'.join(block(0) for _ in range(R.randrange(1, 7))) + '\n\n[ref]: http://ref.er/x "T"\n'; t = t.replace('[ref][', '[ref] [').replace('\\``', '\\ ``').replace('(<x>', '(<x >'); t = re.sub(r'(?<=[*_])(?=&copy;)|(?<=&copy;)(?=[*_])', ' ', t)      # nor is a sign punctuation to it       # markdown-it takes [ref][![a](b) c](d) otherwise than CommonMark says
        r = there(t, f'{n}')
        if r: bad += 1; bad < 9 and print('differs', r, '\n--', repr(t)[:900])
        D.random(R, R.randrange(1, 40)); a = [re.sub(r'\s', '', y) for x in D.paras() for y in (x[0].split('\x0b') if lines(*x) else [x[0]])]; D.save(f1, 'md'); e = D.load(f1); b = [re.sub(r'\s', '', y) for x in D.paras() for y in [re.sub(r'^\d+[.)]\t', '', x[0]).replace('<br>', '')]]
        for x in range(8):                      # damaged
            z = bytearray(t.encode())
            for _ in range(R.randrange(1, 9)): z[R.randrange(len(z))] = R.choice(b'*_`[]()<>|#-~\\ \n\t&;!:1.\xc3\xe2')
            open(f1, 'wb').write(z); D.L.t_fresh(); hurt += D.load(f1) != 0; D.save(f2, 'md')
        q = lambda z: [y for y in z if y and not re.fullmatch('—+', y)]
        if e or q(a) != q(b): print('BAD document', seed, n, next(((x, y) for x, y in zip(q(a), q(b)) if x != y), (len(a), len(b)))); break
    print(f'md, seed {seed}: {n} files, {bad} not right, {n * 8} damaged ones did no harm ({hurt} refused); {n} documents have their text after Markdown')
    if bad * 500 > n: print('BAD: too many')               # stray ** beside a link that is kept as it is written may pair otherwise
main()
