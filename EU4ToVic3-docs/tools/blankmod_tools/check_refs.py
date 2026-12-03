"""Reference checker for EU5ToVic3 blankMod + decentralized_world against installed Vic3.

Scans every script file we ship (blankMod/output, configurables/decentralized_world; not localization)
for references to states, strategic regions, cultures, religions, laws, buildings, PMs, techs, ideologies,
parties, interest groups, journal entries, character templates, events, traits, modifiers, scripted
triggers/effects and REPLACE/INJECT targets that do not exist in Vic3 + the objects the mod layers create.
Also reports: files in folders Vic3 no longer reads, whole-file overrides of vanilla files, unprefixed
re-definitions of vanilla objects (duplicates), and c:TAG references that are not existence-guarded.

Usage:  python check_refs.py [--blankmod DIR] [--dw DIR] [--verbose] [--exceptions FILE]
Exit code 0 when there are no unexcepted errors.
"""
import argparse
import collections
import os
import re
import sys

from pdx import V3, BLANKMOD, DW, read_text, tokens, OPS

# folder -> category of the top-level objects it defines
DEF_FOLDERS = {
    "common/cultures": "culture",
    "common/religions": "religion",
    "common/laws": "law",
    "common/law_groups": "law_group",
    "common/buildings": "building",
    "common/production_methods": "pm",
    "common/production_method_groups": "pmg",
    "common/technology/technologies": "tech",
    "common/ideologies": "ideology",
    "common/parties": "party",
    "common/interest_groups": "ig",
    "common/journal_entries": "je",
    "common/journal_entry_groups": "je_group",
    "common/character_templates": "char_template",
    "common/character_traits": "char_trait",
    "common/discrimination_traits": "disc_trait",
    "common/discrimination_trait_groups": "disc_trait_group",
    "common/static_modifiers": "modifier",
    "common/scripted_triggers": "s_trigger",
    "common/scripted_effects": "s_effect",
    "common/script_values": "s_value",
    "common/country_definitions": "tag",
    "common/strategic_regions": "sr",
    "common/geographic_regions": "geo",
    "common/decisions": "decision",
    "common/on_actions": "on_action",
    "common/game_rules": "game_rule",
    "common/objectives": "objective",
    "common/objective_subgoals": "subgoal",
    "common/ai_strategies": "ai_strategy",
    "common/country_formation": "formation",
    "common/state_traits": "state_trait",
    "common/pop_types": "pop_type",
    "common/goods": "goods",
    "common/achievements": "achievement",
    "common/government_types": "gov_type",
    "common/institutions": "institution",
    "common/political_movements": "movement",
    "common/power_bloc_principles": "principle",
    "common/power_bloc_identities": "identity",
    "common/country_types": "country_type",
    "common/dynamic_country_names": "dyn_name",
    "common/dynamic_country_map_colors": "dyn_color",
    "common/customizable_localization": "custom_loc",
    "common/named_colors": "named_colors",
    "common/defines": "defines",
    "common/history/ai": "history",
    "common/history/global": "history",
    "common/history/states": "history",
    "common/history/pops": "history",
    "common/flag_definitions": "flag_def",
    "common/coat_of_arms/coat_of_arms": "coa",
    "common/amendments": "amendment",
    "common/social_hierarchies": "social_hierarchy",
    "common/subject_types": "subject_type",
}
# folders whose top-level objects are not database entries (no duplicate/override checks)
NON_DB = {"history", "defines", "named_colors", "on_action", "custom_loc", "dyn_name", "dyn_color", "coa", "achievement", "flag_def", "tag"}

PREFIXES = ("INJECT", "TRY_INJECT", "REPLACE", "TRY_REPLACE", "REPLACE_OR_CREATE", "INJECT_OR_CREATE", "CREATE")

SCOPE_REFS = {  # token prefix -> category
    "cu:": "culture",
    "rel:": "religion",
    "law_type:": "law",
    "ideology:": "ideology",
    "s:": "state",
    "sr:": "sr",
    "ig:": "ig",
    "b:": "building",
    "bt:": "building",
    "je:": "je",
    "py:": "party",
    "decree_type:": None,
    "pop_type:": "pop_type",
    "g:": "goods",
    "principle:": "principle",
    "power_bloc_identity:": "identity",
    "institution_type:": "institution",
    "trait:": "char_trait",
}

# key -> category of its bare value
KEY_REFS = {
    "is_party_type": "party",
    "has_journal_entry": "je",
    "has_technology_researched": "tech",
    "add_technology_researched": "tech",
    "can_research": "tech",
    "has_discrimination_trait": "disc_trait",
    "has_trait": "char_trait",
    "add_trait": "char_trait",
    "remove_trait": "char_trait",
    "is_interest_group_type": "ig",
    "interest_group": "ig",
    "law_enactment_ig": "ig",
    "template": "char_template",
    "has_template": "char_template",
    "owns_entire_state_region": "state",
    "owns_treaty_port_in": "state",
    "has_state_in_state_region": "state",
    "home_region": "state",
    "capital": "state_or_any",
    "state_region": "state",
    "has_state_trait": "state_trait",
    "is_pop_type": "pop_type",
    "has_building": "building",
    "is_building_type": "building",
    "production_method": "pm",
    "activate_production_method": "pm",
    "has_active_production_method": "pm",
    "has_modifier": "modifier_soft",
    "has_strategy": "ai_strategy",
    "is_target_in_global_variable_list": None,
    "has_government_type": "gov_type",
    "has_ideology": "ideology",
    "add_ideology": "ideology",
    "remove_ideology": "ideology",
    "set_ideology": "ideology",
    "is_member_of_any_power_bloc": None,
    "type": "typed",          # resolved by context below
    "religion": "religion_bare",
    "culture": "culture_bare",
    "ideology": "ideology",
    "heritage": "disc_trait",
    "language": "disc_trait",
}
# blocks whose bare-token children are of a category, keyed by (folder-kind, key)
LIST_REFS = {
    ("char_template", "traits"): "char_trait",
    ("culture", "traits"): "disc_trait",
    ("culture", "traditions"): "disc_trait",
    ("religion", "traits"): "disc_trait",
    ("tag", "cultures"): "culture",
    ("history_pops", None): None,
}

SAFE_SCOPE_VALUES = {"this", "THIS", "root", "ROOT", "prev", "PREV", "from", "FROM", "owner", "OWNER"}


def rel(path, root):
    return os.path.relpath(path, root).replace("\\", "/")


def script_files(root):
    out = []
    for dp, dns, fns in os.walk(root):
        r = rel(dp, root)
        if r.startswith("localization") or r.startswith("gfx") or r.startswith(".metadata"):
            continue
        for fn in fns:
            if fn.endswith((".txt", ".gui")):
                out.append(os.path.join(dp, fn))
    return sorted(out)


def folder_of(relpath):
    d = os.path.dirname(relpath)
    return d


def category_of_folder(d):
    if d in DEF_FOLDERS:
        return DEF_FOLDERS[d]
    for f, c in DEF_FOLDERS.items():
        if d.startswith(f + "/"):
            return c
    if d.startswith("events"):
        return "event_file"
    if d.startswith("map_data/state_regions"):
        return "state_regions"
    return None


def top_objects(toks):
    """yield (key, start_index_of_value, end_index) for top-level 'key = {...}' or key = value"""
    i, n = 0, len(toks)
    while i < n:
        k = toks[i]
        if i + 1 < n and toks[i + 1] in OPS:
            j = i + 2
            if j < n and toks[j] == "{":
                d = 0
                s = j
                while j < n:
                    if toks[j] == "{":
                        d += 1
                    elif toks[j] == "}":
                        d -= 1
                        if d == 0:
                            break
                    j += 1
                yield k, s, j
                i = j + 1
                continue
            yield k, j, j
            i = j + 1
            continue
        i += 1


class Layer:
    def __init__(self, name, root):
        self.name = name
        self.root = root
        self.files = {rel(p, root): p for p in script_files(root)} if root and os.path.isdir(root) else {}


def collect_defs(layers, replace_paths=()):
    """Return defs[cat] = set(keys), owner[(cat,key)] = [(layer, relpath, prefix)] using filename override semantics."""
    # effective file per relative path: last layer wins
    eff = {}
    for L in layers:
        for r, p in L.files.items():
            eff[r] = (L.name, p)
    defs = collections.defaultdict(set)
    owners = collections.defaultdict(list)
    events = set()
    namespaces = set()
    state_regions = {}
    for r, (lname, p) in sorted(eff.items()):
        d = folder_of(r)
        cat = category_of_folder(d)
        if cat is None:
            continue
        toks = tokens(read_text(p))
        if cat == "event_file":
            for k, s, e in top_objects(toks):
                if k == "namespace":
                    namespaces.add(toks[s].strip('"'))
                elif re.match(r"^[\w]+\.\d+$", k):
                    events.add(k)
            continue
        if cat == "state_regions":
            for k, s, e in top_objects(toks):
                state_regions[k] = r
            continue
        for k, s, e in top_objects(toks):
            pre = None
            key = k
            if ":" in k:
                p0, rest = k.split(":", 1)
                if p0 in PREFIXES:
                    pre, key = p0, rest
            if cat == "char_trait" or cat == "s_trigger" or cat == "s_effect" or cat == "s_value" or True:
                defs[cat].add(key)
            owners[(cat, key)].append((lname, r, pre))
            if cat == "tag":
                defs["tag"].add(key)
    defs["event"] = events
    defs["namespace"] = namespaces
    defs["state"] = {k for k in state_regions}
    return defs, owners, state_regions


def is_guarded(toks, idx, tag, obj_start=None):
    """c:TAG at idx is guarded if followed by ?= / used inside exists =, or an exists = c:TAG / c:TAG ?= appears earlier in an enclosing block."""
    if idx + 1 < len(toks) and toks[idx + 1] == "?=":
        return True
    if idx >= 2 and toks[idx - 1] == "=" and toks[idx - 2] == "exists":
        return True
    # walk back through enclosing blocks
    depth = 0
    j = idx - 1
    while j >= 0:
        t = toks[j]
        if t == "}":
            depth += 1
        elif t == "{":
            if depth == 0:
                pass  # leaving to the enclosing block, keep scanning
            else:
                depth -= 1
        elif depth == 0 and t == tag:
            if j >= 2 and toks[j - 1] == "=" and toks[j - 2] == "exists":
                return True
            if j + 1 < len(toks) and toks[j + 1] == "?=":
                return True
        j -= 1
    if obj_start is not None:
        for j in range(obj_start, idx):
            if toks[j] == tag and ((j >= 2 and toks[j - 1] == "=" and toks[j - 2] == "exists") or (j + 1 < len(toks) and toks[j + 1] == "?=")):
                return True
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--blankmod", default=BLANKMOD)
    ap.add_argument("--dw", default=DW)
    ap.add_argument("--vanilla", default=V3)
    ap.add_argument("--verbose", action="store_true")
    ap.add_argument("--exceptions", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "check_refs_exceptions.txt"))
    args = ap.parse_args()

    van = Layer("vanilla", args.vanilla)
    van.files = {}
    for sub in ("common", "events", "map_data/state_regions"):
        base = os.path.join(args.vanilla, sub)
        for dp, _, fns in os.walk(base):
            for fn in fns:
                if fn.endswith(".txt"):
                    p = os.path.join(dp, fn)
                    van.files[rel(p, args.vanilla)] = p
    dw = Layer("dw", args.dw)
    bm = Layer("blankmod", args.blankmod)

    defs, owners, state_regions = collect_defs([van, dw, bm])
    vdefs, vowners, _ = collect_defs([van])
    seas = {k for k, r in state_regions.items() if "99_seas" in r}

    exceptions = set()
    if os.path.exists(args.exceptions):
        for line in read_text(args.exceptions).splitlines():
            line = line.split("#", 1)[0].strip()
            if line:
                exceptions.add(line)

    errors = collections.Counter()
    details = collections.defaultdict(list)
    warns = collections.Counter()
    wdetails = collections.defaultdict(list)

    def err(kind, ref, where):
        sig = f"{kind}:{ref}"
        if sig in exceptions or f"{kind}:*" in exceptions or f"{kind}:{ref}@{where.split(':')[0]}" in exceptions:
            warns["excepted " + kind] += 1
            return
        errors[kind] += 1
        details[kind].append(f"{ref}  @ {where}")

    def warn(kind, ref, where):
        warns[kind] += 1
        wdetails[kind].append(f"{ref}  @ {where}")

    # --- structural checks on our layers
    for L in (bm, dw):
        for r, p in L.files.items():
            d = folder_of(r)
            if d.startswith("common/") or d.startswith("events") or d.startswith("gui") or d.startswith("map_data"):
                if not os.path.isdir(os.path.join(args.vanilla, d)) and not (L is dw):
                    err("dead_folder", r, L.name)
            if L is bm and r in van.files:
                warn("whole_file_override", r, L.name)
            if L is bm and r.endswith(".gui") and os.path.exists(os.path.join(args.vanilla, r)):
                warn("whole_file_override", r, L.name)

    # duplicates: unprefixed definitions in our layers of keys vanilla defines in a file we do not override
    for (cat, key), lst in owners.items():
        if cat in NON_DB:
            continue
        ours = [o for o in lst if o[0] != "vanilla"]
        theirs = [o for o in lst if o[0] == "vanilla"]
        for lname, r, pre in ours:
            if pre is None and theirs:
                err("duplicate_definition", f"{cat}:{key}", f"{r} (vanilla {theirs[0][1]})")
            if pre in ("INJECT", "REPLACE") and not theirs and len([o for o in ours if o[2] is None or o[2] in ('REPLACE_OR_CREATE', 'INJECT_OR_CREATE', 'CREATE')]) == 0:
                err("missing_patch_target", f"{cat}:{key}", f"{r} {pre}")
            if pre in ("TRY_INJECT", "TRY_REPLACE") and not theirs and len([o for o in ours if o[2] is None or o[2] in ('REPLACE_OR_CREATE', 'INJECT_OR_CREATE', 'CREATE')]) == 0:
                err("stale_try_patch_target", f"{cat}:{key}", f"{r} {pre}")

    # formables need a country definition for their tag
    for (cat, key), lst in owners.items():
        if cat == "formation" and any(o[0] != "vanilla" for o in lst) and key not in defs["tag"]:
            err("formation_without_country_definition", key, lst[0][1])

    # --- reference scan
    tag_re = re.compile(r"^c:([A-Z][A-Z0-9_]{2})$")
    for L in (bm, dw):
        for r, p in L.files.items():
            d = folder_of(r)
            fcat = category_of_folder(d)
            if fcat == "state_regions" or r.endswith(".gui"):
                continue
            toks = tokens(read_text(p))
            where_base = f"{L.name}/{r}"
            stack = []  # keys of enclosing blocks
            obj_start = 0
            prev_key = None
            n = len(toks)
            for i, t in enumerate(toks):
                if t == "{":
                    if not stack:
                        obj_start = i
                    stack.append(toks[i - 2] if i >= 2 and toks[i - 1] in OPS else None)
                    continue
                if t == "}":
                    if stack:
                        stack.pop()
                    continue
                if t in OPS:
                    continue
                tt = t.strip('"')
                key = toks[i - 2] if i >= 2 and toks[i - 1] in OPS else None
                is_key = i + 1 < n and toks[i + 1] in OPS
                where = f"{where_base}"
                # scope-prefixed references
                if ":" in tt and not tt.startswith(("global_var:", "var:", "flag:", "local_var:", "scope:")):
                    for pfx, cat in SCOPE_REFS.items():
                        if tt.startswith(pfx) and cat:
                            name = tt[len(pfx):].split(".")[0].split("|")[0]
                            if not name or "$" in name or "[" in name:
                                break
                            if cat == "state":
                                if name.startswith("STATE_") and name not in defs["state"]:
                                    err("state", name, where)
                            elif cat == "building":
                                if name not in defs["building"]:
                                    err("building", name, where)
                            elif name not in defs[cat]:
                                err(cat, name, where)
                            break
                    m = tag_re.match(tt)
                    if m and fcat not in ("history",):
                        if not is_guarded(toks, i, tt, obj_start):
                            warn("unguarded_tag", tt, where)
                        if m.group(1) not in defs["tag"]:
                            warn("tag_not_defined_by_vanilla_or_mod", tt, where)
                # bare STATE_ tokens
                if tt.startswith("STATE_") and not is_key and tt not in defs["state"]:
                    err("state", tt, where)
                if is_key and tt.startswith("STATE_") and fcat not in ("history",) and tt not in defs["state"]:
                    err("state", tt, where)
                if is_key and tt.startswith("s:STATE_"):
                    pass
                # key-based references (bare value)
                if key and not is_key and "$" not in tt and ":" not in tt and tt not in SAFE_SCOPE_VALUES and not re.match(r"^-?[\d.]+$", tt) and tt not in ("yes", "no"):
                    cat = KEY_REFS.get(key)
                    if cat == "typed":
                        if tt.startswith("building_"):
                            cat = "building"
                        elif tt.startswith("je_"):
                            cat = "je"
                        elif tt.startswith("pm_"):
                            cat = "pm"
                        elif tt.startswith("STATE_"):
                            cat = None
                        else:
                            cat = None
                    if cat == "religion_bare":
                        cat = "religion" if ("." not in tt and tt not in ("random",) and not tt.startswith(("owner", "global"))) else None
                    if cat == "culture_bare":
                        cat = "culture" if ("." not in tt and tt not in ("random",) and not tt.startswith(("owner", "global", "primary"))) else None
                    if cat == "state_or_any":
                        cat = "state" if tt.startswith("STATE_") else None
                    if cat == "modifier_soft":
                        cat = "modifier" if tt not in defs["modifier"] else None
                    if cat == "ideology" and not tt.startswith("ideology_"):
                        cat = None
                    if cat and cat != "state" and tt not in defs[cat]:
                        err(cat, tt, where)
                # add_modifier = { name = X }
                if key == "name" and not is_key and stack and stack[-1] in ("add_modifier", "remove_modifier") and "$" not in tt:
                    if tt not in defs["modifier"]:
                        err("modifier", tt, where)
                # trigger_event ids
                if key in ("id", "trigger_event") and re.match(r"^[a-z_0-9]+\.\d+$", tt):
                    if tt not in defs["event"]:
                        err("event", tt, where)
                # list-valued children
                if not is_key and key is None and stack:
                    blk = stack[-1]
                    cat = LIST_REFS.get((fcat, blk))
                    if fcat == "religion" and blk == "traits":
                        cat = "disc_trait"
                    if cat and tt not in defs[cat]:
                        err(cat, tt, where)
                # scripted trigger/effect style keys used with = yes/no
                if is_key and i + 2 < n and toks[i + 2] in ("yes", "no") and (tt.startswith(("converter_", "zzz_", "is_matriarchal", "is_feminist", "should_have", "uses_", "effect_")) or tt.endswith("_effect")):
                    if tt not in defs["s_trigger"] and tt not in defs["s_effect"] and tt not in defs["s_value"]:
                        err("scripted_trigger_or_effect", tt, where)

    # --- report
    print("=" * 70)
    print("check_refs: blankMod =", args.blankmod)
    print("            DW       =", args.dw)
    print("ERRORS:", sum(errors.values()))
    for k, v in sorted(errors.items(), key=lambda kv: -kv[1]):
        uniq = collections.Counter(x.split("  @")[0] for x in details[k])
        print(f"  {k:32s} {v:6d}  ({len(uniq)} distinct)")
        lim = None if args.verbose else 12
        for ref, c in uniq.most_common(lim):
            ex = next(x for x in details[k] if x.startswith(ref + "  @"))
            print(f"      {c:4d}x {ex}")
    perfile = collections.Counter()
    for k, lst in details.items():
        for x in lst:
            perfile[x.split("  @ ")[1].split(" ")[0]] += 1
    print("ERRORS PER FILE:")
    for f, c in perfile.most_common(None if args.verbose else 25):
        print(f"  {c:6d}  {f}")
    print("WARNINGS:", sum(warns.values()))
    for k, v in sorted(warns.items(), key=lambda kv: -kv[1]):
        uniq = collections.Counter(x.split("  @")[0] for x in wdetails[k])
        print(f"  {k:32s} {v:6d}  ({len(uniq)} distinct)")
        if args.verbose or k in ("whole_file_override",):
            for ref, c in uniq.most_common(None if args.verbose else 60):
                print(f"      {c:4d}x {ref}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
