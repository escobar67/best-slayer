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
python3 - "$tuned/assets/data" "$BS_OUT/BSBossRiposteFixture.h" "$BS_REPO/assets/data" <<'PY'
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
deep(w["modes"]["tranche"], "tranche.")
L += ["};", "struct FFlat { const char* Key; float Value; const char* Text; };", "inline const FFlat Execution[] = {", '\t{"", 0.f, nullptr},']
def flat(o, p):
    for k, v in (enumerate(o) if isinstance(o, list) else o.items()):
        if str(k).startswith("_"): continue
        if isinstance(v, (dict, list)): flat(v, f"{p}.{k}")
        else: L.append(f"\t{{{q(f'{p}.{k}')}, 0.f, {q(v)}}}," if isinstance(v, str) else f"\t{{{q(f'{p}.{k}')}, {float(v)!r}f, nullptr}},")
flat(b.get("execution", {}), "execution")
L += ["};", "// Combo de base des quatre héros (attack.phases, finisher_phases, combo_damage) et PV de départ",
      "struct FHeroPace { const char* Id; float MaxHealth; int32 Hit[3]; int32 Step[3]; float Damage[3]; };", "inline const FHeroPace Heroes[] = {"]
for h in ("fantassin", "breche", "severe", "demain_9"):
    d = json.load(open(f"{sys.argv[3]}/heroes/{h}.json", encoding="utf-8"))
    a, z = d["attack"]["phases"], d["attack"]["finisher_phases"]
    dmg = ", ".join(f"{float(x)!r}f" for x in d["attack"]["combo_damage"])
    L.append(f'\t{{{q(h)}, {float(d["stats"]["max_health"])!r}f, {{{a[0]}, {a[0]}, {z[0]}}}, {{{sum(a)}, {sum(a)}, {sum(z)}}}, {{{dmg}}}}},')
b0 = json.load(open(sys.argv[3] + "/arena_waves.json", encoding="utf-8"))["modes"]["complete"]["mid_boss_damage_mult"]
L += ["};", f"inline const float MidDamage[] = {{{float(b0[0])!r}f, {float(b0[1])!r}f}};", "}"]
open(dst, "w", encoding="utf-8").write("\n".join(L) + "\n")
PY
