"""Per-object diff of a blankMod whole-file copy against installed Vic3. Usage: objdiff.py <mod file> <vanilla rel path>"""
import os
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "blankmod_tools"))
from pdx import V3, parse, read_text
def objs(path):
    out = {}
    for k, op, v in parse(read_text(path)):
        out[k] = v
    return out
mod = objs(sys.argv[1]); van = objs(os.path.join(V3, sys.argv[2]))
print("only in mod:", sorted(set(mod) - set(van)))
print("only in vanilla:", sorted(set(van) - set(mod)))
ch = [k for k in mod if k in van and mod[k] != van[k]]
print("changed:", len(ch), ch[:80])
if len(sys.argv) > 3:
    for k in ch[:int(sys.argv[3])]:
        print("==", k); print(" mod:", mod[k]); print(" van:", van[k])
