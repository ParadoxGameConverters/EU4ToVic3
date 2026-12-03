"""Minimal Paradox-script reader shared by the blankMod tools.

parse(text) -> list of (key, op, value) where value is a str or a nested list of the same shape.
Bare tokens inside a block (e.g. province lists) come out as (None, None, token).
"""
import os
import re

# Vic3 install: set VIC3_GAME if it isn't the default Steam path.
V3 = os.environ.get("VIC3_GAME", r"C:\Program Files (x86)\Steam\steamapps\common\Victoria 3\game")
# This copy lives in EU4ToVic3/EU4ToVic3-docs/tools/blankmod_tools, so the repo's Data_Files is three levels up.
REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "EU4ToVic3", "Data_Files"))
BLANKMOD = os.path.join(REPO, "blankMod", "output")
DW = os.path.join(REPO, "configurables", "decentralized_world")
EU4REPO = REPO

_TOK = re.compile(r'"(?:[^"\\]|\\.)*"|#[^\n]*|[{}]|[<>!?]?=|[<>]|[^\s{}=<>"#]+')
OPS = ("=", "<", ">", "<=", ">=", "!=", "?=")


def read_text(path):
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        return f.read()


def tokens(text):
    return [t for t in _TOK.findall(text) if not t.startswith("#")]


def parse(text):
    toks = tokens(text)
    pos = 0
    n = len(toks)

    def block():
        nonlocal pos
        items = []
        while pos < n:
            t = toks[pos]
            if t == "}":
                pos += 1
                return items
            pos += 1
            if pos < n and toks[pos] in OPS:
                op = toks[pos]
                pos += 1
                if pos < n and toks[pos] == "{":
                    pos += 1
                    items.append((t.strip('"'), op, block()))
                elif pos < n:
                    v = toks[pos].strip('"')
                    pos += 1
                    # 'rgb { 1 2 3 }' / 'hsv { }' colour forms
                    if pos < n and toks[pos] == "{" and v in ("rgb", "hsv", "hsv360", "RGB", "HSV"):
                        pos += 1
                        items.append((t.strip('"'), op, block()))
                    else:
                        items.append((t.strip('"'), op, v))
            elif t == "{":
                items.append((None, None, block()))
            else:
                items.append((None, None, t.strip('"')))
        return items

    return block()


def parse_file(path):
    return parse(read_text(path))


def get(items, key, default=None):
    for k, _, v in items:
        if k == key:
            return v
    return default


def get_all(items, key):
    return [v for k, _, v in items if k == key]


def bare(items):
    return [v for k, _, v in items if k is None and isinstance(v, str)]


def strip_prefix(key):
    """INJECT:foo -> ('INJECT', 'foo'); foo -> (None, 'foo')."""
    if ":" in key:
        p, rest = key.split(":", 1)
        if p in ("INJECT", "TRY_INJECT", "REPLACE", "TRY_REPLACE", "REPLACE_OR_CREATE", "INJECT_OR_CREATE", "CREATE"):
            return p, rest
    return None, key


def txt_files(root, rel):
    d = os.path.join(root, rel)
    out = []
    if not os.path.isdir(d):
        return out
    for dp, _, fns in os.walk(d):
        for fn in fns:
            if fn.endswith(".txt"):
                out.append(os.path.join(dp, fn))
    return sorted(out)


def norm_prov(p):
    p = p.strip('"')
    return "x" + p[1:].upper() if p[:1] in "xX" else p


def load_state_regions(root=V3):
    """{STATE: {'file', 'id', 'provinces': [...], 'impassable': [...], 'items': parsed}}"""
    out = {}
    for f in txt_files(root, os.path.join("map_data", "state_regions")):
        for k, _, v in parse_file(f):
            if k and isinstance(v, list):
                out[k] = {
                    "file": os.path.basename(f),
                    "id": get(v, "id"),
                    "provinces": [norm_prov(x) for x in bare(get(v, "provinces", []))],
                    "impassable": [norm_prov(x) for x in bare(get(v, "impassable", []))],
                    "items": v,
                }
    return out


def sea_states(root=V3):
    seas = set()
    for f in txt_files(root, os.path.join("map_data", "state_regions")):
        b = os.path.basename(f)
        if b.startswith("99_seas") or "lakes" in b:
            for k, _, v in parse_file(f):
                if k:
                    seas.add(k)
    return seas
