#!/usr/bin/env bash
# Module boss_riposte : la fixture du module boss deux fois, sans et avec les réglages Unreal (espace BSBossTunedFixture),
# plus ce qu'elle ne porte pas : textes d'attaque, patience au contact, difficultés et créneaux de boss.
set -euo pipefail
tuned="$BS_OUT/boss_riposte"
mkdir -p "$tuned/assets/data" "$tuned/out"
bash "$BS_HERE/modules/boss.fixture.sh"
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$tuned/assets/data"
BS_REPO="$tuned" BS_OUT="$tuned/out" bash "$BS_HERE/modules/boss.fixture.sh"
sed 's/BSBossJsonFixture/BSBossTunedFixture/' "$tuned/out/BSBossJsonFixture.h" > "$BS_OUT/BSBossTunedFixture.h"
python3 - "$tuned/assets/data" "$BS_OUT/BSBossRiposteFixture.h" <<'PY'
import json, sys
root, dst = sys.argv[1], sys.argv[2]
b = json.load(open(root + "/bosses.json", encoding="utf-8"))
w = json.load(open(root + "/arena_waves.json", encoding="utf-8"))
q = lambda s: json.dumps(s, ensure_ascii=False)
L = ["#pragma once", "#include \"CoreMinimal.h\"", "namespace BSBossRiposteFixture {",
     "struct FText { const char* Boss; const char* Attack; const char* Key; const char* Value; };", "inline const FText Texts[] = {"]
for i, boss in b.items():
    if isinstance(boss, dict) and "attacks" in boss:
        for a, atk in boss["attacks"].items():
            if isinstance(atk, dict):
                L += [f"\t{{{q(i)}, {q(a)}, {q(k)}, {q(v)}}}," for k, v in atk.items() if isinstance(v, str) and not k.startswith("_")]
L += ["};", "struct FNum { const char* Key; float Value; };", "inline const FNum Nums[] = {"]
def deep(o, p):
    for k, v in o.items():
        if k.startswith("_"): continue
        if isinstance(v, dict): deep(v, p + k + ".")
        elif isinstance(v, (int, float)): L.append(f"\t{{{q(p + k)}, {float(v)!r}f}},")
deep(b.get("contact", {}), "contact.")
deep(w["difficulties"], "difficulties.")
deep(w["modes"]["complete"], "complete.")
L += ["};", "}"]
open(dst, "w", encoding="utf-8").write("\n".join(L) + "\n")
PY
