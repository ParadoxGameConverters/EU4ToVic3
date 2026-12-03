"""Token-normalised unified diff (comments/whitespace ignored) of a mod file vs vanilla. Usage: textdiff.py <mod file> <vanilla rel>"""
import os
import sys, os, difflib, re
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "blankmod_tools"))
from pdx import V3, read_text
def lines(p):
    out=[]
    for l in read_text(p).splitlines():
        l = re.sub(r"#.*", "", l).strip()
        l = re.sub(r"\s+", " ", l)
        if l: out.append(l)
    return out
a = lines(os.path.join(V3, sys.argv[2])); b = lines(sys.argv[1])
for l in difflib.unified_diff(a, b, "vanilla", "mod", n=int(sys.argv[3]) if len(sys.argv)>3 else 2, lineterm=""):
    print(l)
