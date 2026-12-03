import os
import sys, os, collections
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "blankmod_tools"))
from pdx import V3, parse, read_text
from pdx import BLANKMOD as B
def objs(path): return {k: v for k, op, v in parse(read_text(path))}
mod = objs(B+r"\common\cultures\00_cultures.txt"); van = objs(V3+r"\common\cultures\00_cultures.txt")
cnt = collections.Counter(); ex = collections.defaultdict(list)
for k in mod:
    if k not in van: continue
    m = {kk: v for kk, op, v in mod[k]}; v = {kk: vv for kk, op, vv in van[k]}
    for f in set(m) | set(v):
        if m.get(f) != v.get(f):
            cnt[f] += 1; ex[f].append(k)
for f, c in cnt.most_common():
    print(f, c, ex[f][:8])
for f in ["heritage","language","traditions","religion","ethnicities","graphics","color"]:
    for k in ex[f][:6]:
        m = {kk: v for kk, op, v in mod[k]}; v = {kk: vv for kk, op, vv in van[k]}
        print(f, k, "mod=", m.get(f), "van=", v.get(f))
