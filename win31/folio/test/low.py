#!/usr/bin/env python3
"""low.py LIB SEED - the same with little memory: nothing breaks, and what did not fit can be undone.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import os, sys; src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'edit.py')).read()
exec(src.split('rounds = steps')[0]); R=random.Random(seed); L.t_limit(1500000); L.t_start(); fulls=n=0; end=time.time()+10
def all_(): return [(x.t,tuple(x.l),x.p) for x in map(read,range(L.t_count()))]
def rp(): p=R.randrange(L.t_count()); return p,R.randint(0,len(read(p).t))
while time.time()<end:
    n+=1; A=all_() if L.t_count()<3000 else None; a,b=sorted((rp(),rp())); at=rp(); q=R.random(); L.t_step(0,0)
    if q<.5: L.t_paste(U(*at),U(*a),U(*b))
    elif q<.8: L.t_look(U(*a),U(*b),1<<16,R.randrange(2)<<16)
    elif L.t_count()>300: L.t_delete(U(*a),U(*b))
    else: s=b'some words here\r'*60; L.t_insert(U(*at),s,len(s),PL)
    L.t_done(0)
    if L.t_full():
        fulls+=1
        if A is not None and all_()==A: continue
        r=L.t_undo(0); assert L.t_full()==0; assert r==0xFFFFFFFF or A is None or all_()==A,(n,q)
print('low memory, seed',seed,n,'steps',fulls,'times full, paragraphs',L.t_count())
