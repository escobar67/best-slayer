#!/usr/bin/env bash
# Module equilibre : fixtures de hub_forge, plus $BS_OUT/BSBalanceFixture.h : tous les JSON utiles, tels quels et avec les
# réglages d'Unreal (« reglages/<nom> »).
set -euo pipefail
bash "$BS_HERE/modules/hub_forge.fixture.sh"
bash "$BS_HERE/modules/heros_reponse.fixture.sh" # les vrais kits (BSKitBench.h)
python3 - "$BS_REPO/assets/data" "$BS_OUT/reglages" "$BS_OUT/BSBalanceFixture.h" "$BS_REPO/unreal/BestSlayer/Data/arena_mue.json" <<'PY'
import json, os, sys
root, tuned, dst, traps = sys.argv[1:5]
files = ["loot_items.json", "progression.json", "currencies.json", "mutators.json", "stats.json", "arena_waves.json", "enemies.json",
         "bosses.json"] + [f"heroes/{h}.json" for h in ("fantassin", "breche", "severe", "demain_9")]
def flat(p, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{p}.{k}" if p else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v): flat(f"{p}.{i}" if p else str(i), x, out)
    elif isinstance(v, (bool, int, float)): out.append((p, float(v), None))
    elif isinstance(v, str): out.append((p, 0.0, v))
def c(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/equilibre.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSBalanceFixture {\nstruct FEntry { const char* File; const char* Key; float Number; const char* Text; };\ninline const FEntry Entries[] = {\n")
    for where, prefix in ((root, ""), (tuned, "reglages/")):
        for n in files:
            out = []; flat("", json.load(open(os.path.join(where, n), encoding="utf-8")), out)
            for k, v, t in out: f.write(f"{{{c(prefix + n)}, {c(k)}, {v!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
    out = []; flat("", json.load(open(traps, encoding="utf-8")), out) # les pièges de l'arène n'existent que dans Unreal
    for k, v, t in out: f.write(f"{{{c('reglages/arena_mue.json')}, {c(k)}, {v!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
    f.write("};\n}\n")
PY
