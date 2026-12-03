"""Decentralized World (DW) helpers: effective-load emulation of the EU5ToVic3 C++ loaders + coverage.

Emulates:
 - ModFilesystem.GetAllFilesInFolder: vanilla + DW files merged by file name, DW replaces a same-named vanilla file,
   result iterated in file-name order.
 - VanillaStateLoader: first file (in that order) that defines s:STATE wins.
 - PopLoader: last file that defines s:STATE wins (whole state entry).
 - CountryDefinitionLoader: last definition of a tag wins; decentralized == country_type = decentralized.
"""
import os
from pdx import V3, parse_file, get, get_all, bare, norm_prov, load_state_regions, sea_states


def merged_files(rel, dw_root, vanilla=V3):
    files = {}
    vd = os.path.join(vanilla, rel)
    if os.path.isdir(vd):
        for fn in os.listdir(vd):
            if fn.endswith(".txt"):
                files[fn] = os.path.join(vd, fn)
    if dw_root:
        dd = os.path.join(dw_root, rel)
        if os.path.isdir(dd):
            for fn in os.listdir(dd):
                if fn.endswith(".txt"):
                    files[fn] = os.path.join(dd, fn)
    return [files[k] for k in sorted(files)]


def parse_state_history(path):
    """{STATE: {'subs': [(tag, [provs], state_type)], 'homelands': [...], 'claims': [...], 'raw': items}}"""
    out = {}
    for k, _, v in parse_file(path):
        if k != "STATES" or not isinstance(v, list):
            continue
        for sk, _, sv in v:
            if not sk or not sk.startswith("s:") or not isinstance(sv, list):
                continue
            name = sk[2:]
            subs = []
            for cs in get_all(sv, "create_state"):
                tag = get(cs, "country") or ""
                if tag[:2] in ("c:", "C:") and len(tag) == 5:
                    tag = tag[2:]
                provs = [norm_prov(p) for p in bare(get(cs, "owned_provinces", []))]
                subs.append((tag, provs, get(cs, "state_type")))
            out[name] = {
                "subs": subs,
                "homelands": [h.replace("cu:", "") for h in get_all(sv, "add_homeland")],
                "claims": [c for c in get_all(sv, "add_claim")],
                "raw": sv,
            }
    return out


def parse_pops(path):
    """{STATE: {TAG: [ {culture, religion, size, pop_type} ]}}"""
    out = {}
    for k, _, v in parse_file(path):
        if k != "POPS" or not isinstance(v, list):
            continue
        for sk, _, sv in v:
            if not sk or not sk.startswith("s:") or not isinstance(sv, list):
                continue
            st = {}
            for rk, _, rv in sv:
                if not rk or not rk.startswith("region_state:") or not isinstance(rv, list):
                    continue
                pops = []
                for cp in get_all(rv, "create_pop"):
                    pops.append({
                        "culture": get(cp, "culture"),
                        "religion": get(cp, "religion"),
                        "size": int(float(get(cp, "size", "0"))),
                        "pop_type": get(cp, "pop_type"),
                    })
                st.setdefault(rk.split(":", 1)[1], []).extend(pops)
            out[sk[2:]] = st
    return out


def parse_countries(path):
    out = {}
    for k, _, v in parse_file(path):
        if k and isinstance(v, list):
            out[k] = {
                "type": get(v, "country_type"),
                "cultures": bare(get(v, "cultures", [])),
                "religion": get(v, "religion"),
                "capital": get(v, "capital"),
                "tier": get(v, "tier"),
                "dynamic": get(v, "dynamic_country_definition") == "yes",
                "file": os.path.basename(path),
            }
    return out


def effective(dw_root):
    states = {}
    states_src = {}
    for f in merged_files(os.path.join("common", "history", "states"), dw_root):
        for s, e in parse_state_history(f).items():
            if s not in states:
                states[s] = e
                states_src[s] = f
    pops = {}
    pops_src = {}
    for f in merged_files(os.path.join("common", "history", "pops"), dw_root):
        for s, e in parse_pops(f).items():
            pops[s] = e
            pops_src[s] = f
    countries = {}
    for f in merged_files(os.path.join("common", "country_definitions"), dw_root):
        countries.update(parse_countries(f))
    return {"states": states, "states_src": states_src, "pops": pops, "pops_src": pops_src, "countries": countries}


def land_states():
    sr = load_state_regions()
    seas = sea_states()
    return {k: v for k, v in sr.items() if k not in seas}


def coverage(eff, land=None):
    land = land or land_states()
    full, partial, none = [], [], []
    prov_total = prov_cov = 0
    detail = {}
    for s, d in land.items():
        provs = set(d["provinces"])
        prov_total += len(provs)
        cov = set()
        e = eff["states"].get(s)
        if e:
            for tag, plist, _ in e["subs"]:
                c = eff["countries"].get(tag)
                if not c or c["type"] != "decentralized":
                    continue
                if tag not in eff["pops"].get(s, {}):
                    continue
                cov |= set(plist) & provs
        prov_cov += len(cov)
        detail[s] = (len(cov), len(provs))
        if provs and cov == provs:
            full.append(s)
        elif cov:
            partial.append(s)
        else:
            none.append(s)
    return {"full": full, "partial": partial, "none": none, "prov_total": prov_total, "prov_cov": prov_cov, "detail": detail}
