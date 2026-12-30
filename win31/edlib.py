# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
"""edits by line number of the ORIGINAL file, each with a check of its first and last line"""
import re
class F:
    def __init__(s, tree, name):
        s.p=f'{tree}/{name}'; s.n=name
        s.l=open(s.p,encoding='latin1',newline='').read().replace('\r\n','\n').split('\n'); s.e=[]
    def r(s,a,b,new,ca=None,cb=None):
        """replace lines a..b (1-based, b<a inserts before a)"""
        for i,c in ((a,ca),(b,cb)):
            if c is not None and c not in re.sub(r'\s+',' ',s.l[i-1]): raise SystemExit(f'{s.n}:{i}: {s.l[i-1]!r} lacks {c!r}')
        s.e.append((a,b,new)); return s
    def done(s):
        s.e.sort(key=lambda x:-x[0]); last=10**9
        for a,b,new in s.e:
            assert max(a-1,b)<last, (s.n,a,b,'overlap'); last=a
            s.l[a-1:b]=[] if new is None else new.strip('\n').split('\n')
        open(s.p,'w',encoding='latin1',newline='').write('\r\n'.join(s.l))
