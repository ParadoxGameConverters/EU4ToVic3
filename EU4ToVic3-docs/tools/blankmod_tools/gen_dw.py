"""Regenerate the Decentralized World (DW) submod history against the installed Vic3.

    python gen_dw.py            # writes into EU5ToVic3/Data_Files/configurables/decentralized_world

Inputs
  dw_curated/   hand-curated DW content, taken verbatim from EU4ToVic3 (commit 9d9b223f, Vic3 1.13 DW):
                states/, pops/, country_definitions/, cultures/ (99_ = DW cultures; 01_donor_ = EU4ToVic3 blankMod culture pool),
                discrimination_traits/ + discrimination_trait_groups/ (donor pool, EU4ToVic3 blankMod).
  Vic3 game     map_data/state_regions, common/history/{states,pops}, common/cultures, common/religions,
                common/country_definitions, common/discrimination_traits.

Rules (re-run next patch; only dw_curated is hand-edited)
  1. Every province of every land state (99_seas excluded) gets exactly one decentralized owner.
  2. Curated substates are re-projected onto current state geometry: a curated (state, tag) substate keeps
     the provinces that still exist; each province goes to the state that owns it *now*; the tag's curated
     pops for that substate are split between new states in proportion to provinces (first claim wins).
     Substates whose owner is not decentralized (e.g. vanilla BST) or has no pops are dropped.
  3. Provinces left over in a state that still has curated owners go to the curated owner with the most
     provinces there (no pop change).
  4. States with no curated owner get one generated tag Zxx (country_type decentralized, named from
     capital) whose pops are the vanilla pops of the state (all owners summed, grouped by culture+religion,
     groups under 3% dropped, pop_type dropped). Ratio 1.0: curated DW pops are ~1.0x vanilla (median of
     671 states 1.00, aggregate 1.08), so vanilla sizes are used as-is.
  5. Cultures that no longer exist are remapped: CULTURE_REMAP first (north_caucasian -> circassian), else
     the dominant vanilla culture of the state the pop now sits in, ignoring EAST_SLAVIC settler cultures
     (siberian was the catch-all for Siberian natives).
  6. Country definitions: curated blocks kept verbatim except capital (moved to the state where the tag
     owns most provinces, only when the old capital state no longer exists) and cultures (rule 5 remap). Curated
     tags that own nothing and have a dead capital are dropped.
  7. Pops are written into the vanilla pops file names, each state in the file vanilla uses for it, so no
     vanilla pops (non-decentralized tags) leak through PopLoader's later-file-wins.
  8. DW cultures = curated 99_ cultures + donor (01_) cultures that DW pops/definitions use. Their
     heritage/language/tradition traits not in vanilla are emitted (REPLACE_OR_CREATE) into DW
     discrimination_traits(+groups) from the donor pool.
"""
import collections
import hashlib
import os
import re
import sys

from pdx import V3, DW, parse, parse_file, read_text, get, get_all, bare, txt_files, load_state_regions, sea_states
from dwlib import parse_state_history, parse_pops, parse_countries

HERE = os.path.dirname(os.path.abspath(__file__))
CUR = os.path.join(HERE, "dw_curated")
OUT = DW
BOM = "﻿"
MIN_SHARE = 0.03
GEN_PREFIX = "Z"
CULTURE_REMAP = {"north_caucasian": "circassian"}
EAST_SLAVIC = {"russian", "ukrainian", "byelorussian"}
CUR = os.environ.get("GEN_DW_CURATED", CUR)
OUT = os.environ.get("GEN_DW_OUT", OUT)


# ------------------------------------------------------------------ text blocks
def top_blocks(text):
    """Yield (key, start, end) for top-level 'KEY = { ... }' blocks (end exclusive), respecting comments/quotes."""
    i, n, depth = 0, len(text), 0
    blocks = []
    cur = None
    while i < n:
        ch = text[i]
        if ch == "#":
            j = text.find("\n", i)
            i = n if j < 0 else j
            continue
        if ch == '"':
            j = text.find('"', i + 1)
            i = n if j < 0 else j + 1
            continue
        if ch == "{":
            if depth == 0:
                m = re.search(r"([A-Za-z0-9_:\.\-]+)\s*=\s*$", text[max(0, i - 200):i])
                key = m.group(1) if m else None
                start = i - (len(text[max(0, i - 200):i]) - m.start()) if m else i
                cur = (key, start)
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0 and cur:
                blocks.append((cur[0], cur[1], i + 1))
                cur = None
        i += 1
    return blocks


def stable_color(seed):
    h = hashlib.md5(seed.encode()).digest()
    return f"{40 + h[0] % 200} {40 + h[1] % 200} {40 + h[2] % 200}"


# ------------------------------------------------------------------ load
def load_dir_countries(d):
    out = {}
    for f in txt_files(d, ""):
        out.update(parse_countries(f))
    return out


def culture_names(path):
    return {k for k, _, v in parse_file(path) if k and isinstance(v, list)}


def main():
    log = []
    sr = load_state_regions()
    seas = sea_states()
    land = {k: v for k, v in sr.items() if k not in seas}
    prov2state = {p: s for s, d in land.items() for p in d["provinces"]}
    state_order = list(land)  # state_regions file order

    van_cultures = culture_names(os.path.join(V3, "common", "cultures", "00_cultures.txt"))
    dw_cult_file = os.path.join(CUR, "cultures", "99_decentralized_cultures.txt")
    donor_file = os.path.join(CUR, "cultures", "01_donor_converter_cultures.txt")
    dw_cultures = culture_names(dw_cult_file)
    donor_cultures = {k.split(":")[-1] for k in culture_names(donor_file)}

    van_countries = {}
    for f in txt_files(V3, os.path.join("common", "country_definitions")):
        van_countries.update(parse_countries(f))
    cur_nat = parse_countries(os.path.join(CUR, "country_definitions", "99_converter_decentralized_nation_definitions.txt"))
    cur_forced = parse_countries(os.path.join(CUR, "country_definitions", "99_converter_forced_decentralization.txt"))
    dec_tags = {t for t, c in {**van_countries, **cur_nat, **cur_forced}.items() if c["type"] == "decentralized"}
    # effective type: later file wins (forced/nat files sort after vanilla files)
    eff_type = {t: c["type"] for t, c in van_countries.items()}
    for t, c in {**cur_nat, **cur_forced}.items():
        eff_type[t] = c["type"]
    dec_tags = {t for t, ty in eff_type.items() if ty == "decentralized"}

    # vanilla pops / states (current game)
    van_pops = {}
    van_pop_file = {}
    for f in txt_files(V3, os.path.join("common", "history", "pops")):
        for s, e in parse_pops(f).items():
            van_pops[s] = e
            van_pop_file[s] = os.path.basename(f)
    van_states = parse_state_history(os.path.join(V3, "common", "history", "states", "00_states.txt"))

    def van_culture_mix(s):
        agg = collections.Counter()
        for pl in van_pops.get(s, {}).values():
            for p in pl:
                agg[(p["culture"], p["religion"])] += p["size"]
        return agg

    def dominant_culture(s, skip=()):
        c = collections.Counter()
        for (cu, _), n in van_culture_mix(s).items():
            if cu not in skip:
                c[cu] += n
        return c.most_common(1)[0][0] if c else None

    def remap_culture(cu, s):
        if cu in CULTURE_REMAP and CULTURE_REMAP[cu] in van_cultures:
            return CULTURE_REMAP[cu]
        return dominant_culture(s, EAST_SLAVIC) or dominant_culture(s)

    known_cultures = van_cultures | dw_cultures | donor_cultures

    # ------------------------------------------------------------------ curated states + pops
    cur_states = {}
    for f in txt_files(os.path.join(CUR, "states"), ""):
        for s, e in parse_state_history(f).items():
            cur_states.setdefault(s, e)
    cur_pops = {}
    for f in txt_files(os.path.join(CUR, "pops"), ""):
        cur_pops.update(parse_pops(f))

    owner = {}  # province -> tag
    contrib = collections.defaultdict(lambda: collections.defaultdict(float))  # (newstate, tag) -> (cul, rel) -> size
    state_type = {}
    dropped_subs = []
    for old, e in cur_states.items():
        for tag, provs, stype in e["subs"]:
            if tag not in dec_tags:
                dropped_subs.append((old, tag, "not decentralized"))
                continue
            pl = cur_pops.get(old, {}).get(tag)
            if not pl:
                dropped_subs.append((old, tag, "no pops"))
                continue
            provs = list(dict.fromkeys(provs))
            got = collections.Counter()
            for p in provs:
                ns = prov2state.get(p)
                if ns and p not in owner:
                    owner[p] = tag
                    got[ns] += 1
            for ns, k in got.items():
                frac = k / len(provs)
                for pop in pl:
                    contrib[(ns, tag)][(pop["culture"], pop["religion"])] += pop["size"] * frac
                if stype and (ns, tag) not in state_type:
                    state_type[(ns, tag)] = stype

    # ------------------------------------------------------------------ fill
    used_tags = set(van_countries) | set(cur_nat) | set(cur_forced)
    gen_defs = {}
    alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    gen_iter = (GEN_PREFIX + a + b for a in alphabet for b in alphabet)

    def next_tag():
        for t in gen_iter:
            if t not in used_tags:
                used_tags.add(t)
                return t
        raise RuntimeError("out of generated tags")

    leftover_log = []
    generated_states = []
    for s in state_order:
        provs = land[s]["provinces"]
        free = [p for p in provs if p not in owner]
        if not free:
            continue
        here = collections.Counter(owner[p] for p in provs if p in owner)
        if here:
            tag = here.most_common(1)[0][0]
            for p in free:
                owner[p] = tag
            leftover_log.append((s, tag, len(free)))
            continue
        mix = van_culture_mix(s)
        total = sum(mix.values())
        tag = next_tag()
        for p in free:
            owner[p] = tag
        groups = [(k, n) for k, n in mix.most_common() if total and n / total >= MIN_SHARE] or mix.most_common(1)
        if not groups:
            print("WARNING: no vanilla pops for", s, "- cannot generate", file=sys.stderr)
            continue
        for (cu, rel), n in groups:
            contrib[(s, tag)][(cu, rel)] += n
        cults = []
        for (cu, _), _n in groups:
            if cu not in cults:
                cults.append(cu)
        gen_defs[tag] = {"capital": s, "cultures": cults[:2]}
        generated_states.append((s, tag))

    # ------------------------------------------------------------------ culture remap (rule 5)
    remapped = collections.Counter()
    pops_out = collections.defaultdict(lambda: collections.defaultdict(lambda: collections.Counter()))
    for (s, tag), mix in contrib.items():
        for (cu, rel), n in mix.items():
            if cu not in known_cultures:
                new = remap_culture(cu, s)
                remapped[(cu, new)] += 1
                cu = new
            size = int(round(n))
            if size > 0:
                pops_out[s][tag][(cu, rel)] += size

    # every owner of provinces in a state must have pops there; give leftover-only owners nothing (they got
    # provinces via rule 3 only when they already had pops) -> sanity check
    for s in state_order:
        tags = {owner[p] for p in land[s]["provinces"]}
        for t in tags:
            if not pops_out[s].get(t):
                # owner whose projected pops rounded to 0: give it the state's dominant culture minimal pop
                dc = dominant_culture(s) or next(iter(pops_out[s][next(iter(pops_out[s]))]))[0]
                pops_out[s][t][(dc, None)] += 1000
                log.append(f"min pop for {t} in {s}")

    used_cultures = {cu for s in pops_out for t in pops_out[s] for (cu, _) in pops_out[s][t]}

    # ------------------------------------------------------------------ write states
    tag_prov_count = collections.defaultdict(collections.Counter)
    for p, t in owner.items():
        tag_prov_count[t][prov2state[p]] += 1

    lines = [BOM + "# GENERATED by EU5ToVic3-docs/blankmod_tools/gen_dw.py from dw_curated + Vic3 game files. Do not hand-edit;",
             "# edit dw_curated and re-run. Every land state is covered by decentralized owners.", "", "STATES = {"]
    for s in state_order:
        subs = collections.OrderedDict()
        for p in land[s]["provinces"]:
            subs.setdefault(owner[p], []).append(p)
        lines.append(f"\ts:{s} = {{")
        for t, pl in subs.items():
            lines.append("\t\tcreate_state = {")
            lines.append(f"\t\t\tcountry = c:{t}")
            lines.append("\t\t\towned_provinces = { " + " ".join(pl) + " }")
            st = state_type.get((s, t))
            if st:
                lines.append(f"\t\t\tstate_type = {st}")
            lines.append("\t\t}")
        homes = []
        for h in (van_states.get(s, {}).get("homelands", []) + cur_states.get(s, {}).get("homelands", [])):
            if h in known_cultures and h not in homes:
                homes.append(h)
        for cu in sorted({cu for t in pops_out[s] for (cu, _) in pops_out[s][t]}):
            pass
        for h in homes:
            lines.append(f"\t\tadd_homeland = cu:{h}")
        lines.append("\t}")
    lines.append("}")
    sdir = os.path.join(OUT, "common", "history", "states")
    os.makedirs(sdir, exist_ok=True)
    for fn in os.listdir(sdir):
        os.remove(os.path.join(sdir, fn))
    with open(os.path.join(sdir, "00_states-some.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")

    # ------------------------------------------------------------------ write pops
    pdir = os.path.join(OUT, "common", "history", "pops")
    os.makedirs(pdir, exist_ok=True)
    for fn in os.listdir(pdir):
        os.remove(os.path.join(pdir, fn))
    region_file = {}
    for s in state_order:
        region_file[s] = van_pop_file.get(s) or land[s]["file"]
    files = collections.OrderedDict()
    for fn in sorted({f for f in txt_files(V3, os.path.join("common", "history", "pops"))}):
        files[os.path.basename(fn)] = []
    for s in state_order:
        files.setdefault(region_file[s], []).append(s)
    for fn, states in files.items():
        out = [BOM + "# GENERATED by gen_dw.py - see 00_states-some.txt", "POPS = {"]
        for s in states:
            out.append(f"\ts:{s} = {{")
            for t, mix in pops_out[s].items():
                out.append(f"\t\tregion_state:{t} = {{")
                for (cu, rel), n in sorted(mix.items(), key=lambda kv: -kv[1]):
                    out.append("\t\t\tcreate_pop = {")
                    out.append(f"\t\t\t\tculture = {cu}")
                    if rel:
                        out.append(f"\t\t\t\treligion = {rel}")
                    out.append(f"\t\t\t\tsize = {n}")
                    out.append("\t\t\t}")
                out.append("\t\t}")
            out.append("\t}")
        out.append("}")
        with open(os.path.join(pdir, fn), "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(out) + "\n")

    # ------------------------------------------------------------------ country definitions
    owned_tags = set(owner.values())

    def fix_defs(src, dst, defs):
        text = read_text(src)
        out, last, dropped, moved = [], 0, [], []
        for key, a, b in top_blocks(text):
            block = text[a:b]
            if key in defs:
                d = defs[key]
                cap = d["capital"]
                counts = tag_prov_count.get(key)
                if counts and cap not in land:
                    newcap = counts.most_common(1)[0][0]
                    block = re.sub(r"capital\s*=\s*\S+", f"capital = {newcap}", block, count=1)
                    moved.append((key, cap, newcap))
                elif cap not in land:
                    dropped.append(key)
                    # drop block and its trailing comment/newline
                    out.append(text[last:a])
                    last = b
                    continue

                def cfix(m):
                    names = m.group(1).split()
                    new = []
                    for c in names:
                        if c not in known_cultures:
                            c = remap_culture(c, counts.most_common(1)[0][0]) if counts else CULTURE_REMAP.get(c)
                        if c and c not in new:
                            new.append(c)
                    return "cultures = { " + " ".join(new) + " }"
                block = re.sub(r"cultures\s*=\s*\{([^}]*)\}", cfix, block, count=1)
            out.append(text[last:a])
            out.append(block)
            last = b
        out.append(text[last:])
        res = "".join(out)
        with open(dst, "w", encoding="utf-8-sig", newline="\n") as f:
            f.write(res.lstrip(BOM))
        return dropped, moved

    cdir = os.path.join(OUT, "common", "country_definitions")
    os.makedirs(cdir, exist_ok=True)
    d1, m1 = fix_defs(os.path.join(CUR, "country_definitions", "99_converter_decentralized_nation_definitions.txt"),
                      os.path.join(cdir, "99_converter_decentralized_nation_definitions.txt"), cur_nat)
    d2, m2 = fix_defs(os.path.join(CUR, "country_definitions", "99_converter_forced_decentralization.txt"),
                      os.path.join(cdir, "99_converter_forced_decentralization.txt"), cur_forced)
    g = [BOM + "# GENERATED by gen_dw.py: one decentralized tag per land state that has no curated DW owner.",
         "# Cultures/pops follow vanilla history/pops of that state; names come from the capital state.", ""]
    for t, d in gen_defs.items():
        g += [f"{t} = {{ # {d['capital']}", f"\tcolor = {{ {stable_color(t + d['capital'])} }}", "\tcountry_type = decentralized",
              "\ttier = principality", "\tcultures = { " + " ".join(d["cultures"]) + " }", f"\tcapital = {d['capital']}",
              "\tis_named_from_capital = yes", "}"]
    with open(os.path.join(cdir, "99_converter_decentralized_generated.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(g) + "\n")

    # ------------------------------------------------------------------ cultures + traits
    def_cultures = set()
    for t, d in list(cur_nat.items()) + list(cur_forced.items()):
        def_cultures |= set(d["cultures"])
    need_donor = sorted((used_cultures | def_cultures) & (donor_cultures - dw_cultures - van_cultures))
    ctext = read_text(dw_cult_file)
    dtext = read_text(donor_file)
    extra = []
    for key, a, b in top_blocks(dtext):
        if key and key.split(":")[-1] in need_donor and ":" not in key:
            extra.append(dtext[a:b])
    cul_out = os.path.join(OUT, "common", "cultures", "99_decentralized_cultures.txt")
    with open(cul_out, "w", encoding="utf-8-sig", newline="\n") as f:
        f.write(ctext.rstrip() + "\n\n# --- copied from the EU4ToVic3 converter culture pool because DW pops/definitions use them (gen_dw.py)\n"
                + "\n".join(extra) + "\n")

    # traits used by DW cultures that vanilla lacks
    van_traits = set()
    for f in txt_files(V3, os.path.join("common", "discrimination_traits")):
        van_traits |= {k for k, _, v in parse_file(f) if k}
    van_groups = set()
    for f in txt_files(V3, os.path.join("common", "discrimination_trait_groups")):
        van_groups |= {k for k, _, v in parse_file(f) if k}
    used_traits = set()
    for k, _, v in parse_file(cul_out):
        if k and isinstance(v, list):
            for key in ("heritage", "language"):
                x = get(v, key)
                if x:
                    used_traits.add(x)
            used_traits |= set(bare(get(v, "traditions", [])))
    need_traits = sorted(used_traits - van_traits)
    donor_traits = {}
    for f in txt_files(os.path.join(CUR, "discrimination_traits"), ""):
        t = read_text(f)
        for key, a, b in top_blocks(t):
            donor_traits[key.split(":")[-1]] = re.sub(r"^[A-Z_]+:", "", t[a:b])
    donor_groups = {}
    for f in txt_files(os.path.join(CUR, "discrimination_trait_groups"), ""):
        t = read_text(f)
        for key, a, b in top_blocks(t):
            donor_groups[key.split(":")[-1]] = re.sub(r"^[A-Z_]+:", "", t[a:b])
    tdir = os.path.join(OUT, "common", "discrimination_traits")
    gdir = os.path.join(OUT, "common", "discrimination_trait_groups")
    for d in (tdir, gdir):
        os.makedirs(d, exist_ok=True)
        for fn in os.listdir(d):
            os.remove(os.path.join(d, fn))
    missing_traits = [t for t in need_traits if t not in donor_traits]
    tl = [BOM + "# GENERATED by gen_dw.py: traits used by DW cultures that vanilla lacks (donor: EU4ToVic3 blankMod)."]
    groups_needed = set()
    for t in need_traits:
        if t in donor_traits:
            tl.append("REPLACE_OR_CREATE:" + donor_traits[t])
            m = re.search(r"trait_group\s*=\s*(\S+)", donor_traits[t])
            if m and m.group(1) not in van_groups:
                groups_needed.add(m.group(1))
    with open(os.path.join(tdir, "99_decentralized_traits.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n\n".join(tl) + "\n")
    gl = [BOM + "# GENERATED by gen_dw.py: trait groups used by 99_decentralized_traits.txt that vanilla lacks."]
    missing_groups = []
    for gname in sorted(groups_needed):
        if gname in donor_groups:
            gl.append("REPLACE_OR_CREATE:" + donor_groups[gname])
        else:
            missing_groups.append(gname)
    with open(os.path.join(gdir, "99_decentralized_trait_groups.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n\n".join(gl) + "\n")

    # ------------------------------------------------------------------ report
    print(f"land states {len(land)}, provinces {len(prov2state)}, owned {len(owner)}")
    print(f"dropped curated substates: {len(dropped_subs)}", dropped_subs[:20])
    print(f"leftover fills: {len(leftover_log)}", leftover_log)
    print(f"generated tags: {len(gen_defs)}", generated_states)
    print("culture remaps:", dict(remapped))
    print("defs dropped:", d1 + d2, "capitals moved:", m1 + m2)
    print("donor cultures copied:", need_donor)
    print("non-vanilla traits:", need_traits, "missing in donor:", missing_traits, "groups:", sorted(groups_needed), "missing groups:", missing_groups)
    for l in log:
        print(l)


if __name__ == "__main__":
    main()
