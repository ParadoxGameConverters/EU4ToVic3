import os
import sys, re, collections
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "blankmod_tools"))
from pdx import V3, parse, read_text
from pdx import BLANKMOD as B
def objs(path): return {k: v for k, op, v in parse(read_text(path))}
mod = objs(B+r"\common\cultures\00_cultures.txt"); van = objs(V3+r"\common\cultures\00_cultures.txt")
pref = re.compile(r"^[a-z]{2,3}_[A-Z]")
c = collections.Counter(); samples=[]
for k in mod:
    if k not in van: continue
    m = {kk: v for kk, op, v in mod[k]}; v = {kk: vv for kk, op, vv in van[k]}
    for f in m:
        if "names" in f and m.get(f) != v.get(f):
            names = [x[2] for x in m[f]]
            p = sum(1 for n in names if pref.match(n))
            kind = "prefixed" if p > len(names)/2 else "plain"
            c[kind]+=1
            if kind=="plain" and len(samples)<6: samples.append((k,f,names[:5], [x[2] for x in v.get(f,[])][:5]))
print(c); [print(s) for s in samples]
