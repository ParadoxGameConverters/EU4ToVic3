# EU4ToVic3-docs

Tools that keep the Vic3 side of EU4ToVic3 in step with the installed Victoria 3. They are Python 3 scripts with no
required third-party packages. With numpy and Pillow installed, `gen_state_regions.py` reads the sea coast from
`provinces.png`, which is more complete than `province_adjacencies.txt`; install them before regenerating. Re-run them after every Vic3 patch, and never hand-edit the files they generate.

## Layout

- `tools/gen_eu4_blankmod.py` regenerates the blankMod files that must be derived from vanilla. These are the state
  regions, `99_dynamic`, history global/ai/cultures/political movements, `common/cultures/00_cultures.txt` (vanilla
  plus the converter's name lists from `eu4_culture_names.txt`), the objectives patch and the CoA templates. It also
  deletes obsolete copies. The docstring has the full list. At the end it runs `tools/gen_third_odyssey.py`.
- `tools/gen_third_odyssey.py` writes `configurables/third_odyssey/map_data/state_regions/05_north_america.txt` from the
  blankMod copy plus the Third Odyssey state split (Elysia takes the Chesapeake). It stops when vanilla moved any of
  the provinces or hubs involved, so the split gets a human look. From the installed Vic3 it also writes the city and
  farm locator files (moved hubs put on their new province, needs Pillow) and `00_dynamic_state_names.txt` with the
  hook for the TO dynamic state names. `--no-game` skips those two.
- `tools/blankmod_tools/` holds the shared helpers, vendored from EU5ToVic3-docs:
  - `pdx.py`: parser and paths
  - `gen_state_regions.py`, `gen_vanilla_derived.py`: generators that `gen_eu4_blankmod.py` uses
  - `gen_dw.py` with `dwlib.py` and `dw_curated/`: Decentralized World generator
  - `check_refs.py`: reference checker for the blankMod and DW
  - `check_output.py`: checker for a finished conversion
- `tools/edit_culture_map.py`, `culturefields.py`, `namecheck.py`, `objdiff.py` and `textdiff.py` are small one-off
  helpers from the 1.15 update.

## Paths

`pdx.py` finds the repo's `EU4ToVic3/Data_Files` relative to itself. The Vic3 game folder defaults to the Steam path;
set `VIC3_GAME` to point elsewhere.

## Typical run (from `tools/`)

```
python gen_eu4_blankmod.py
python blankmod_tools/check_refs.py
python blankmod_tools/check_output.py <path to a converted mod folder>
```

To regenerate the Decentralized World, run `gen_dw.py` with `GEN_DW_OUT` set to a scratch copy of
`configurables/decentralized_world`. Copy back only the pops, states and the two country definition files. EU4ToVic3
keeps its own `99_decentralized_cultures.txt`, because the donor cultures live in the blankMod's
`01_converter_cultures.txt`.

`eu4_culture_names.txt` was extracted once with `--extract-names` from the 1.13 blankMod
`common/cultures/00_cultures.txt` (commit 9d9b223f).

On `check_output.py`: `vanilla_culture_rewritten`, `vanilla_religion_rewritten` and `metadata_replace_path` for
cultures/religions are expected for EU4ToVic3. It keeps `common/cultures` and `common/religions` in `replace_paths`.
