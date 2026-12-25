"""Report blankMod (or converted mod) loc keys whose hash collides with one of the game's, or with another of ours."""

# Vic3 finds a text by the 32 bit MurmurHash3 of its key. Of two keys with the same hash it keeps one text and logs
# "Localization key hash collision" in error.log ('sn_constitution' and 'R10' share 1606710141). The converter keeps the keys
# it makes clear of the game's and blankMod's (helpers::LocKeyRegistry); blankMod's own keys are only checked here.
#
# Usage: python loc_key_collisions.py [localization folder]   (default: blankMod/output/localization; pass a converted
# mod's localization folder to check a whole conversion)

import glob
import os
import re
import sys
from collections import defaultdict

from pdx import BLANKMOD, V3

KEY = re.compile(r'^\s*([^\s:#"]+):\d*\s*"', re.M)


def rotl(x, r):
    return ((x << r) | (x >> (32 - r))) & 0xFFFFFFFF


def mix(k):
    return (rotl((k * 0xCC9E2D51) & 0xFFFFFFFF, 15) * 0x1B873593) & 0xFFFFFFFF


def mm3(key):
    data = key.encode("utf-8")
    h = 0
    whole = len(data) - len(data) % 4
    for i in range(0, whole, 4):
        h = (rotl(h ^ mix(int.from_bytes(data[i:i + 4], "little")), 13) * 5 + 0xE6546B64) & 0xFFFFFFFF
    if whole < len(data):
        h ^= mix(int.from_bytes(data[whole:], "little"))
    h ^= len(data)
    h ^= h >> 16
    h = (h * 0x85EBCA6B) & 0xFFFFFFFF
    h ^= h >> 13
    h = (h * 0xC2B2AE35) & 0xFFFFFFFF
    return h ^ (h >> 16)


def keys(root):
    found = set()
    for path in glob.glob(os.path.join(root, "**", "*.yml"), recursive=True):
        with open(path, encoding="utf-8-sig", errors="replace") as file:
            found |= set(KEY.findall(file.read()))
    return found


def main():
    ours_root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(BLANKMOD, "localization")
    game = keys(os.path.join(V3, "localization"))
    ours = keys(ours_root)
    by_hash = defaultdict(set)
    for key in game | ours:
        by_hash[mm3(key)].add(key)
    problems = sorted(sorted(group) for group in by_hash.values() if len(group) > 1 and group & ours)
    for group in problems:
        print(" & ".join(f"{key} ({'ours' if key in ours else 'game'})" for key in group))
    print(f"{len(problems)} collisions among {len(ours)} of our keys and {len(game)} of the game's.")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
