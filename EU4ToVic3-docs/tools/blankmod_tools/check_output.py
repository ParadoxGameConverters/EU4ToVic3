"""Static checker for a converted EU5ToVic3 mod (output/<name>) against installed Vic3 1.15.

Loads vanilla + the output mod with Vic3's semantics (file overrides by relative path, replace_paths from .metadata/metadata.json),
then checks what the converter generated:
  - every create_state: owner tag has a country definition, state exists, provinces belong to that state
  - every land province is in at most one substate (and reports land provinces in none)
  - every pop: region_state owner has a substate in that state, culture and religion are defined
  - every country definition: capital state exists (and is owned by the country if it has land), cultures, religion, country_type, tier valid
  - every country has TAG and TAG_ADJ loc in every language (vanilla loc + output loc)
  - history/countries: tags defined, laws and scripted effects exist
  - homelands and claims refer to defined cultures and tags
  - culture definitions: religion, heritage/language/traditions, ethnicities, graphics exist; religion definitions: heritage, taboos exist
  - diplomacy: pacts, relations, rivalries, truces and liberty desire reference landed defined countries under ?= scopes, pact types
    exist, one overlord per subject; treaties: landed parties, known articles, directed/mutual parties right, no mutually exclusive
    articles, DLC articles behind has_dlc_feature; power blocs: known identity, level-1 primary principle, further principles only behind
    power_bloc_features, landed members in one bloc only and with their overlord, bloc names localized
Prints statistics (countries, states, substates, pops, substates by owner kind) and error counts by category.
Then (unless --no-refs) runs check_refs.py on the output as the blankMod layer for the general reference scan.

Usage: python check_output.py <output mod dir> [--verbose]
"""
import argparse
import collections
import glob
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdx import V3, DW, parse, read_text  # noqa: E402

LANGUAGES = ["braz_por", "english", "french", "german", "japanese", "korean", "polish", "russian", "simp_chinese", "spanish", "turkish"]
TIERS = {"city_state", "principality", "grand_principality", "kingdom", "empire", "hegemony"}
LOC_LINE = re.compile(r'^\s*([A-Za-z0-9_\-.]+):\d*\s*"(.*)"\s*$')
PREFIX = re.compile(r"^(REPLACE_OR_CREATE|INJECT_OR_CREATE|REPLACE|INJECT|TRY_REPLACE|TRY_INJECT|CREATE):")


def strip_prefix(key):
    return PREFIX.sub("", key)


class Game:
    """vanilla + mod with Vic3's file semantics."""

    def __init__(self, mod):
        self.mod = mod
        meta = json.load(open(os.path.join(mod, ".metadata", "metadata.json"), encoding="utf-8-sig"))
        self.replace_paths = set(meta["game_custom_data"]["replace_paths"])
        self.meta = meta

    def files(self, folder, ext=".txt"):
        eff = {}
        if folder not in self.replace_paths:
            for p in glob.glob(os.path.join(V3, folder, "**", "*" + ext), recursive=True):
                eff[os.path.relpath(p, os.path.join(V3, folder)).lower()] = p
        for p in glob.glob(os.path.join(self.mod, folder, "**", "*" + ext), recursive=True):
            eff[os.path.relpath(p, os.path.join(self.mod, folder)).lower()] = p
        return [eff[k] for k in sorted(eff)]

    def objects(self, folder):
        """top-level key -> value (last definition wins, operation prefixes stripped)"""
        out = {}
        for p in self.files(folder):
            for k, op, v in parse(read_text(p)):
                if k is None:
                    continue
                out[strip_prefix(k)] = v
        return out

    def keys(self, folder):
        return set(self.objects(folder))

    def locs(self, language):
        keys = set()
        for base in (V3, self.mod):
            for p in glob.glob(os.path.join(base, "localization", language, "**", "*.yml"), recursive=True):
                with open(p, encoding="utf-8-sig", errors="replace") as f:
                    for line in f:
                        m = LOC_LINE.match(line)
                        if m:
                            keys.add(m.group(1))
        return keys


def fields(block):
    d = collections.defaultdict(list)
    if isinstance(block, list):
        for k, op, v in block:
            d[k].append(v)
    return d


def values(block):
    return [v for k, op, v in block if k is None] if isinstance(block, list) else []


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mod")
    ap.add_argument("--verbose", action="store_true")
    ap.add_argument("--no-refs", action="store_true")
    args = ap.parse_args()
    game = Game(args.mod)

    errors = collections.Counter()
    details = collections.defaultdict(list)
    warns = collections.Counter()
    wdetails = collections.defaultdict(list)

    def err(kind, what):
        errors[kind] += 1
        details[kind].append(what)

    def warn(kind, what):
        warns[kind] += 1
        wdetails[kind].append(what)

    # --- metadata
    rp = game.replace_paths
    for bad in ("common/cultures", "common/religions", "common/history/interests", "common/history/trade_routes"):
        if bad in rp:
            err("metadata_replace_path", bad)
    if game.meta.get("supported_game_version") != "1.15.*":
        err("metadata_version", game.meta.get("supported_game_version"))

    # --- databases
    state_regions = {}
    sea_states = set()
    for p in game.files("map_data/state_regions"):
        for k, op, v in parse(read_text(p)):
            if k and isinstance(v, list):
                provs = set()
                for pk, pop, pv in v:
                    if pk == "provinces" and isinstance(pv, list):
                        provs |= {x.lower() for x in values(pv)}
                state_regions[k] = provs
                if "99_seas" in p:
                    sea_states.add(k)
    impassable = set()
    for p in game.files("map_data/state_regions"):
        for k, op, v in parse(read_text(p)):
            if k and isinstance(v, list):
                for pk, pop, pv in v:
                    if pk in ("impassable", "prime_land") and pk == "impassable" and isinstance(pv, list):
                        impassable |= {x.lower() for x in values(pv)}
    cultures = game.keys("common/cultures")
    religions = game.keys("common/religions")
    laws = game.keys("common/laws")
    effects = game.keys("common/scripted_effects")
    disc_traits = game.keys("common/discrimination_traits")
    ethnicities = game.keys("common/ethnicities")
    graphics = game.keys("common/culture_graphics")
    goods = game.keys("common/goods")
    country_types = game.keys("common/country_types")
    country_defs = game.objects("common/country_definitions")
    tags = {t for t, v in country_defs.items() if isinstance(v, list)}

    # --- states
    province_owner = {}
    substates = collections.defaultdict(set)  # state -> owners
    owned_states = collections.defaultdict(set)  # tag -> states
    substate_count = 0
    for p in game.files("common/history/states"):
        for k, op, v in parse(read_text(p)):
            if k != "STATES" or not isinstance(v, list):
                continue
            for sk, sop, sv in v:
                state = sk.split(":", 1)[-1] if sk else None
                if state not in state_regions:
                    err("state_unknown", state)
                    continue
                for ck, cop, cv in sv:
                    if ck == "create_state":
                        f = fields(cv)
                        tag = f["country"][0].split(":", 1)[-1] if f["country"] else None
                        substate_count += 1
                        if not tag or tag not in tags:
                            err("state_owner_undefined", f"{tag} in {state}")
                        substates[state].add(tag)
                        owned_states[tag].add(state)
                        provs = [x.lower() for b in f["owned_provinces"] for x in values(b)]
                        if not provs:
                            err("substate_without_provinces", f"{tag} in {state}")
                        for pr in provs:
                            if pr not in state_regions[state]:
                                err("province_not_in_state", f"{pr} in {state}")
                            if pr in province_owner:
                                err("province_in_two_substates", f"{pr}: {province_owner[pr]} and {tag}/{state}")
                            province_owner[pr] = f"{tag}/{state}"
                    elif ck == "add_homeland":
                        cu = cv.split(":", 1)[-1]
                        if cu not in cultures:
                            err("homeland_culture_undefined", f"{cu} in {state}")
                    elif ck == "add_claim":
                        t = cv.split(":", 1)[-1]
                        if t not in tags:
                            err("claim_tag_undefined", f"{t} in {state}")
    land_provinces = {p for s, ps in state_regions.items() if s not in sea_states for p in ps}
    unowned_land = land_provinces - set(province_owner)
    if unowned_land:
        warn("land_province_in_no_substate", f"{len(unowned_land)} provinces (impassable among them: {len(unowned_land & impassable)})")

    # --- pops
    total_pops = 0
    pops_by_kind = collections.Counter()
    pop_culture_use = collections.Counter()
    pop_state_owner_pops = collections.Counter()
    for p in game.files("common/history/pops"):
        for k, op, v in parse(read_text(p)):
            if k != "POPS" or not isinstance(v, list):
                continue
            for sk, sop, sv in v:
                state = sk.split(":", 1)[-1]
                if state not in state_regions:
                    err("pops_state_unknown", state)
                    continue
                for rk, rop, rv in sv:
                    tag = rk.split(":", 1)[-1] if rk else None
                    if tag not in substates[state]:
                        err("pops_without_substate", f"{tag} in {state}")
                    for ck, cop, cv in rv:
                        if ck != "create_pop":
                            continue
                        f = fields(cv)
                        size = int(float(f["size"][0])) if f["size"] else 0
                        total_pops += size
                        pop_state_owner_pops[tag] += size
                        cu = f["culture"][0] if f["culture"] else None
                        re_ = f["religion"][0] if f["religion"] else None
                        if not cu:
                            err("pop_without_culture", f"{tag} in {state}")
                        elif cu not in cultures:
                            err("pop_culture_undefined", cu)
                        else:
                            pop_culture_use[cu] += size
                        if re_ and re_ not in religions:
                            err("pop_religion_undefined", re_)
                        if size <= 0:
                            err("pop_size_nonpositive", f"{tag} in {state}")

    # --- country definitions (only output's, as country_definitions is replaced)
    landed = set(owned_states)
    english = game.locs("english")
    kinds = {}
    dw_tags = set()
    for p in glob.glob(os.path.join(DW, "common", "country_definitions", "*.txt")):
        dw_tags |= {strip_prefix(k) for k, op, v in parse(read_text(p)) if k}
    vanilla_defs = {}
    for p in glob.glob(os.path.join(V3, "common", "country_definitions", "*.txt")):
        for k, op, v in parse(read_text(p)):
            if k:
                vanilla_defs[k] = fields(v)
    for tag, block in country_defs.items():
        if not isinstance(block, list):
            continue
        f = fields(block)
        if f.get("dynamic_country_definition"):
            continue
        ctype = f["country_type"][0] if f["country_type"] else None
        if ctype and ctype not in country_types:
            err("country_type_unknown", f"{tag}: {ctype}")
        if not ctype:
            err("country_without_type", tag)
        tier = f["tier"][0] if f["tier"] else None
        if tier not in TIERS:
            err("country_tier_invalid", f"{tag}: {tier}")
        cap = f["capital"][0] if f["capital"] else None
        if not cap:
            (err if tag in landed else warn)("country_without_capital", tag)
        elif cap not in state_regions:
            err("country_capital_unknown_state", f"{tag}: {cap}")
        elif tag in landed and cap not in owned_states[tag]:
            warn("capital_not_owned", f"{tag}: {cap}")
        cults = [x for b in f["cultures"] for x in values(b)]
        if not cults:
            err("country_without_cultures", tag)
        for c in cults:
            if c not in cultures:
                err("country_culture_undefined", f"{tag}: {c}")
        rel = f["religion"][0] if f["religion"] else None
        if rel and rel not in religions:
            err("country_religion_undefined", f"{tag}: {rel}")
        if tag in landed:
            if ctype == "decentralized":
                if tag in dw_tags and (tag not in vanilla_defs or (vanilla_defs[tag]["country_type"] or [""])[0] != "decentralized"):
                    kinds[tag] = "Decentralized World"
                elif tag in vanilla_defs:
                    kinds[tag] = "vanilla natives"
                else:
                    kinds[tag] = "generated decentralized"
            else:
                kinds[tag] = "EU5"

    # --- loc
    for lang in LANGUAGES:
        keys = english if lang == "english" else game.locs(lang)
        missing = [t for t, b in country_defs.items() if isinstance(b, list) and not fields(b).get("dynamic_country_definition") and (t not in keys or t + "_ADJ" not in keys)]
        for t in missing:
            (err if lang == "english" else warn)(f"country_loc_missing_{'english' if lang == 'english' else 'other'}", f"{t} ({lang})")
    for c in pop_culture_use:
        if c not in english:
            err("culture_loc_missing", c)

    # --- history countries
    for p in game.files("common/history/countries"):
        for k, op, v in parse(read_text(p)):
            if k != "COUNTRIES" or not isinstance(v, list):
                continue
            for ck, cop, cv in v:
                tag = ck.split(":", 1)[-1]
                if tag not in tags:
                    err("history_country_undefined", tag)
                elif cop != "?=":
                    warn("history_country_unguarded", tag)
                for ek, eop, ev in cv:
                    if ek == "activate_law":
                        law = ev.split(":", 1)[-1]
                        if law not in laws:
                            err("law_undefined", law)
                    elif ek and ek.startswith("effect_") and ek not in effects:
                        err("effect_undefined", ek)
    for p in game.files("common/history/population"):
        for k, op, v in parse(read_text(p)):
            if k == "POPULATION" and isinstance(v, list):
                for ck, cop, cv in v:
                    tag = ck.split(":", 1)[-1]
                    if tag not in tags:
                        err("history_population_undefined", tag)
                    for ek, eop, ev in cv:
                        if ek and ek.startswith("effect_") and ek not in effects:
                            err("effect_undefined", ek)

    # --- culture and religion definitions written by the converter
    culture_defs = {}
    for p in glob.glob(os.path.join(args.mod, "common", "cultures", "*.txt")):
        for k, op, v in parse(read_text(p)):
            if k:
                culture_defs[strip_prefix(k)] = fields(v)
    for c, f in culture_defs.items():
        for r in f["religion"]:
            if r not in religions:
                err("culture_religion_undefined", f"{c}: {r}")
        for key in ("heritage", "language"):
            for t in f[key]:
                if t not in disc_traits:
                    err(f"culture_{key}_undefined", f"{c}: {t}")
        for b in f["traditions"]:
            for t in values(b):
                if t not in disc_traits:
                    err("culture_tradition_undefined", f"{c}: {t}")
        for b in f["ethnicities"]:
            for ek, eop, ev in b:
                if ev not in ethnicities:
                    err("culture_ethnicity_undefined", f"{c}: {ev}")
        for g in f["graphics"]:
            if g not in graphics:
                err("culture_graphics_undefined", f"{c}: {g}")
        if not f["heritage"] or not f["language"]:
            err("culture_missing_heritage_or_language", c)
        if c not in english:
            err("culture_loc_missing", c)
    vanilla_cultures = set()
    for p in glob.glob(os.path.join(V3, "common", "cultures", "*.txt")):
        vanilla_cultures |= {k for k, op, v in parse(read_text(p)) if k}
    for c in culture_defs:
        if c in vanilla_cultures:
            err("vanilla_culture_rewritten", c)
    religion_defs = {}
    for p in glob.glob(os.path.join(args.mod, "common", "religions", "99_converted*.txt")):
        for k, op, v in parse(read_text(p)):
            if k:
                religion_defs[strip_prefix(k)] = fields(v)
    vanilla_religions = set()
    for p in glob.glob(os.path.join(V3, "common", "religions", "*.txt")):
        vanilla_religions |= {k for k, op, v in parse(read_text(p)) if k}
    for r, f in religion_defs.items():
        for h in f["heritage"]:
            if h not in disc_traits:
                err("religion_heritage_undefined", f"{r}: {h}")
        for b in f["taboos"]:
            for t in values(b):
                if t not in goods:
                    err("religion_taboo_undefined", f"{r}: {t}")
        if r in vanilla_religions:
            err("vanilla_religion_rewritten", r)
        if r not in english:
            err("religion_loc_missing", r)

    # --- diplomacy (common/history/diplomacy), treaties (common/history/treaties), power blocs (common/history/power_blocs)
    # Everything the converter references must be a defined, landed country; scopes are guarded; pact types, treaty articles, identities
    # and principles exist in 1.15; a subject has one overlord; treaty articles respect their kind (mutual/directed), mutual_exclusions
    # and DLC gating; blocs start at level-1 primary principles and add further ones only behind has_dlc_feature = power_bloc_features.
    pact_types = set(game.keys("common/diplomatic_actions"))
    article_defs = game.objects("common/treaty_articles")
    article_kind = {}
    article_exclusions = {}
    article_dlc = set()
    for a, block in article_defs.items():
        if not isinstance(block, list):
            continue
        f = fields(block)
        article_kind[a] = f["kind"][0] if f["kind"] else None
        article_exclusions[a] = {x for b in f["mutual_exclusions"] for x in values(b)}
    for p in game.files("common/treaty_articles"):
        txt = read_text(p)
        for k, op, v in parse(txt):
            if k and "has_dlc_feature" in repr(v):
                article_dlc.add(strip_prefix(k))
    identities = game.keys("common/power_bloc_identities")
    principles = game.keys("common/power_bloc_principles")
    primary_for = collections.defaultdict(set)  # principle -> identities it's primary for
    principle_level = {}
    for g, block in game.objects("common/power_bloc_principle_groups").items():
        if not isinstance(block, list):
            continue
        f = fields(block)
        levels = [x for b in f["levels"] for x in values(b)]
        for i, pr in enumerate(levels):
            principle_level[pr] = i + 1
            primary_for[pr] |= set(f["primary_for_identity"])

    def landed_ref(kind, tag, where):
        if tag not in tags:
            err(f"{kind}_tag_undefined", f"{tag} in {where}")
            return False
        if tag not in landed:
            err(f"{kind}_tag_landless", f"{tag} in {where}")
            return False
        return True

    def ctag(value):
        return value.split(":", 1)[-1] if isinstance(value, str) else None

    dstats = collections.Counter()
    subject_overlords = collections.defaultdict(set)
    for p in game.files("common/history/diplomacy"):
        fname = os.path.basename(p)
        for k, op, v in parse(read_text(p)):
            if k != "DIPLOMACY" or not isinstance(v, list):
                continue
            for ck, cop, cv in v:
                if not ck or not ck.startswith("c:"):
                    continue
                tag = ctag(ck)
                if cop != "?=":
                    err("diplomacy_scope_unguarded", f"{tag} in {fname}")
                if not landed_ref("diplomacy", tag, fname) or not isinstance(cv, list):
                    continue
                for ek, eop, ev in cv:
                    f = fields(ev) if isinstance(ev, list) else collections.defaultdict(list)
                    target = ctag(f["country"][0]) if f["country"] else None
                    if ek in ("create_diplomatic_pact", "set_relations", "create_bidirectional_truce", "create_truce"):
                        if not target:
                            err("diplomacy_without_target", f"{tag} {ek} in {fname}")
                            continue
                        landed_ref("diplomacy", target, fname)
                        if target == tag:
                            err("diplomacy_with_self", f"{tag} {ek}")
                    if ek == "create_diplomatic_pact":
                        ptype = f["type"][0] if f["type"] else None
                        if ptype not in pact_types:
                            err("pact_type_unknown", f"{tag}->{target}: {ptype}")
                        dstats[f"pact {ptype}"] += 1
                        if fname == "00_subject_relationships.txt":
                            subject_overlords[target].add(tag)
                    elif ek == "set_relations":
                        val = float(f["value"][0]) if f["value"] else None
                        if val is None or not -100 <= val <= 100:
                            err("relations_out_of_bounds", f"{tag}->{target}: {val}")
                        dstats["relations"] += 1
                    elif ek in ("create_bidirectional_truce", "create_truce"):
                        months = int(f["months"][0]) if f["months"] else 0
                        if months <= 0:
                            err("truce_nonpositive", f"{tag}->{target}: {months}")
                        dstats["truces"] += 1
                    elif ek == "add_liberty_desire":
                        try:
                            float(ev)
                        except (TypeError, ValueError):
                            err("liberty_desire_not_a_number", f"{tag}: {ev}")
                        dstats["liberty desire"] += 1
    for subject, overlords in subject_overlords.items():
        if len(overlords) > 1:
            err("subject_with_several_overlords", f"{subject}: {sorted(overlords)}")
        if subject in subject_overlords and subject_overlords[subject] & {s for s, o in subject_overlords.items() if subject in o}:
            err("subjects_of_each_other", subject)

    treaty_pairs = collections.Counter()
    for p in game.files("common/history/treaties"):
        fname = os.path.basename(p)

        def treaty(tv, gated_by):
            f = fields(tv)
            first, second = ctag(f["first_country"][0]) if f["first_country"] else None, ctag(f["second_country"][0]) if f["second_country"] else None
            ok = landed_ref("treaty", first, fname) & landed_ref("treaty", second, fname)
            if first == second:
                err("treaty_with_self", first)
            treaty_pairs[tuple(sorted((first or "", second or "")))] += 1
            years = [x for b in f["binding_period"] if isinstance(b, list) for bk, bop, x in b if bk == "years"]
            if not years or int(years[0]) <= 0:
                err("treaty_binding_period_invalid", f"{first}/{second}")
            if (f["is_draft"] or ["?"])[0] != "no":
                err("treaty_is_draft", f"{first}/{second}")
            if not f["entered_into_force_on"]:
                err("treaty_without_date", f"{first}/{second}")
            arts = [fields(b) for blk in f["articles_to_create"] for bk, bop, b in blk if bk is None and isinstance(b, list)]
            names = [(a["article"] or [None])[0] for a in arts]
            if not arts:
                err("treaty_without_articles", f"{first}/{second}")
            for a, name in zip(arts, names):
                dstats[f"article {name}"] += 1
                if name not in article_kind:
                    err("treaty_article_unknown", f"{first}/{second}: {name}")
                    continue
                src, tgt = ctag((a["source_country"] or [None])[0]), ctag((a["target_country"] or [None])[0])
                if article_kind[name] == "directed":
                    if not src or not tgt or {src, tgt} != {first, second}:
                        err("treaty_directed_article_parties", f"{first}/{second}: {name} {src}->{tgt}")
                elif src or tgt:
                    err("treaty_mutual_article_with_parties", f"{first}/{second}: {name}")
                if name in article_dlc and not gated_by:
                    err("treaty_dlc_article_ungated", f"{first}/{second}: {name}")
                for other in names:
                    if other != name and other in article_exclusions.get(name, set()):
                        err("treaty_articles_mutually_exclusive", f"{first}/{second}: {name} + {other}")
            if ok:
                dstats["treaties"] += 1

        for k, op, v in parse(read_text(p)):
            if k != "TREATIES" or not isinstance(v, list):
                continue
            for tk, top, tv in v:
                if tk == "create_treaty":
                    treaty(tv, False)
                elif tk == "if" and isinstance(tv, list):
                    gated = "has_dlc_feature" in repr(fields(tv)["limit"])
                    for ik, iop, iv in tv:
                        if ik == "create_treaty":
                            treaty(iv, gated)
    for pair, count in treaty_pairs.items():
        if count > 1:
            warn("treaty_pair_repeated", f"{pair} x{count}")

    bloc_members = collections.defaultdict(set)
    bloc_owners = set()
    bloc_names = set()
    for p in game.files("common/history/power_blocs"):
        for k, op, v in parse(read_text(p)):
            if k != "POWER_BLOCS" or not isinstance(v, list):
                continue
            for ck, cop, cv in v:
                if not ck or not ck.startswith("c:") or not isinstance(cv, list):
                    continue
                owner = ctag(ck)
                if cop != "?=":
                    err("power_bloc_scope_unguarded", owner)
                landed_ref("power_bloc", owner, "power blocs")
                for ek, eop, ev in cv:
                    if ek == "create_power_bloc":
                        f = fields(ev)
                        identity = (f["identity"] or [None])[0]
                        principle = (f["principle"] or [None])[0]
                        name = (f["name"] or [None])[0]
                        bloc_names.add(name)
                        bloc_owners.add(owner)
                        dstats[f"bloc {identity}"] += 1
                        if identity not in identities:
                            err("power_bloc_identity_unknown", f"{owner}: {identity}")
                        if principle not in principles:
                            err("power_bloc_principle_unknown", f"{owner}: {principle}")
                        elif identity not in primary_for[principle]:
                            err("power_bloc_principle_not_primary", f"{owner}: {identity} + {principle}")
                        elif principle_level.get(principle) != 1:
                            err("power_bloc_principle_not_level_1", f"{owner}: {principle}")
                        if not f["founding_date"]:
                            err("power_bloc_without_founding_date", owner)
                        for m in f["member"]:
                            member = ctag(m)
                            if landed_ref("power_bloc_member", member, owner):
                                bloc_members[member].add(owner)
                            dstats["bloc members"] += 1
                    elif ek == "if":
                        if "power_bloc_features" not in repr(fields(ev)["limit"]):
                            err("power_bloc_extra_principle_ungated", owner)
                        for ik, iop, iv in ev:
                            if ik == "power_bloc" and isinstance(iv, list):
                                for pk, pop, pv in iv:
                                    if pk == "add_principle" and pv not in principles:
                                        err("power_bloc_principle_unknown", f"{owner}: {pv}")
                    elif ek == "power_bloc":
                        err("power_bloc_extra_principle_ungated", owner)
                        for pk, pop, pv in ev if isinstance(ev, list) else []:
                            if pk == "add_principle" and pv not in principles:
                                err("power_bloc_principle_unknown", f"{owner}: {pv}")
    for member, owners in bloc_members.items():
        if len(owners) > 1:
            err("power_bloc_member_of_several", f"{member}: {sorted(owners)}")
        if member in bloc_owners:
            err("power_bloc_owner_is_member", member)
        for overlord in subject_overlords.get(member, set()):
            if overlord not in owners and bloc_members.get(overlord, set()) != owners:
                err("power_bloc_member_overlord_elsewhere", f"{member} in {sorted(owners)}, overlord {overlord}")
    for lang in LANGUAGES:
        keys = english if lang == "english" else game.locs(lang)
        for name in bloc_names:
            if name not in keys:
                (err if lang == "english" else warn)("power_bloc_loc_missing", f"{name} ({lang})")

    # --- statistics
    print("=" * 70)
    print("check_output:", args.mod)
    print(f"countries defined: {len(tags)} (landed {len(landed)}, landless {len(tags) - len(landed)})")
    print(f"states with substates: {len(substates)} of {len(state_regions) - len(sea_states)} land states; substates: {substate_count}")
    print(f"land provinces: {len(land_provinces)}, owned: {len(set(province_owner) & land_provinces)}, unowned: {len(unowned_land)} "
          f"(impassable {len(unowned_land & impassable)})")
    print(f"total pops: {total_pops:,}")
    kind_states = collections.Counter()
    kind_pops = collections.Counter()
    kind_countries = collections.Counter(kinds.values())
    for tag, sts in owned_states.items():
        kind_states[kinds.get(tag, "?")] += len(sts)
        kind_pops[kinds.get(tag, "?")] += pop_state_owner_pops[tag]
    for k in sorted(kind_countries):
        print(f"  {k:26s} countries {kind_countries[k]:5d}  substates {kind_states[k]:5d}  pops {kind_pops[k]:>14,}")
    print("diplomacy:", ", ".join(f"{k} {v}" for k, v in sorted(dstats.items())))
    print("ERRORS:", sum(errors.values()))
    for k, v in sorted(errors.items(), key=lambda kv: -kv[1]):
        uniq = collections.Counter(details[k])
        print(f"  {k:40s} {v:6d}  ({len(uniq)} distinct)")
        for ref, c in uniq.most_common(None if args.verbose else 8):
            print(f"      {c:4d}x {ref}")
    print("WARNINGS:", sum(warns.values()))
    for k, v in sorted(warns.items(), key=lambda kv: -kv[1]):
        uniq = collections.Counter(wdetails[k])
        print(f"  {k:40s} {v:6d}  ({len(uniq)} distinct)")
        for ref, c in uniq.most_common(None if args.verbose else 5):
            print(f"      {c:4d}x {ref}")

    refs_failed = False
    if not args.no_refs:
        empty = os.path.join(os.path.dirname(os.path.abspath(__file__)), "check_output_no_dw")
        os.makedirs(empty, exist_ok=True)
        cmd = [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "check_refs.py"), "--blankmod", args.mod, "--dw", empty]
        if args.verbose:
            cmd.append("--verbose")
        refs_failed = subprocess.call(cmd) != 0
    return 1 if errors or refs_failed else 0


if __name__ == "__main__":
    sys.exit(main())
