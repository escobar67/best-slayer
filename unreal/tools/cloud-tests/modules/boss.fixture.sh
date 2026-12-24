#!/usr/bin/env bash
# Fixture du module boss : BSBossJsonFixture.h, généré depuis assets/data/bosses.json avec les règles du lecteur Unreal
# (FBSGameDataLoader > ParseBossCommon, ParseBoss) : nombres à tous les niveaux en clés pointées (« arrival.spin.ramp_s »),
# listes de nombres en « <clé>_<i> », seuils de phase = « phases » sinon « phase2_at ».
# Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
python3 - "$BS_REPO/assets/data/bosses.json" "$BS_OUT/BSBossJsonFixture.h" <<'PY'
import json, sys
src, dst = sys.argv[1], sys.argv[2]
d = json.load(open(src, encoding="utf-8"))
def num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)
def deep(obj, prefix, out, skip=None):
    for k, v in obj.items():
        if k.startswith("_") or k == skip:
            continue
        if num(v):
            out[prefix + k] = float(v)
        elif isinstance(v, dict):
            deep(v, prefix + k + ".", out)
        elif isinstance(v, list):
            for i, x in enumerate(v):
                if num(x):
                    out[f"{prefix}{k}_{i}"] = float(x)
def cstr(s):
    return json.dumps(s, ensure_ascii=False)
L = ["// Généré par modules/boss.fixture.sh depuis assets/data/bosses.json : ne pas modifier.", "#pragma once",
     "#include \"Data/BSGameDataTypes.h\"", "namespace BSBossJsonFixture {"]
# Réglages communs
common_flat = {}
sel = d.get("selection", {})
L.append("inline FBSBossCommonData Common() { FBSBossCommonData C;")
L.append(f"\tC.MinTelegraph = {float(d['min_telegraph'])!r}f;")
L.append(f"\tC.RepeatWeightMult = {float(sel['repeat_weight_mult'])!r}f; C.MaxRepeats = {int(sel['max_repeats'])};")
if "reposition_time" in sel: L.append(f"\tC.RepositionTime = {float(sel['reposition_time'])!r}f;")
if "phase_recover_mult" in sel: L.append(f"\tC.PhaseRecoverMult = {float(sel['phase_recover_mult'])!r}f;")
for k, v in d.get("stagger", {}).items():
    if num(v) and not k.startswith("_"):
        L.append(f"\tC.Stagger.Add({cstr(k)}, {float(v)!r}f);")
for k, v in d.get("stagger", {}).get("tag_gains", {}).items():
    if num(v):
        L.append(f"\tC.StaggerTagGains.Add({cstr(k)}, {float(v)!r}f);")
L.append(f"\tC.CoopHealthPerHero = {float(d['coop']['health_per_extra_hero'])!r}f;")
L.append(f"\tC.CoopStaggerPerHero = {float(d['coop']['stagger_per_extra_hero'])!r}f;")
for k, v in d.get("phase_change", {}).items():
    if num(v) and not k.startswith("_"):
        L.append(f"\tC.PhaseChange.Add({cstr(k)}, {float(v)!r}f);")
L.append("\treturn C; }")
# Boss
L.append("inline bool Boss(const FName& Id, FBSBossData& B) {")
for bid, b in d.items():
    if not isinstance(b, dict) or "attacks" not in b:
        continue
    L.append(f"\tif (Id == FName({cstr(bid)})) {{ B = FBSBossData(); B.Id = FName({cstr(bid)});")
    for key, field in (("health", "Health"), ("speed", "Speed"), ("damage_mult", "DamageMult"), ("phase_transition", "PhaseTransition"),
                       ("intro_time", "IntroTime"), ("rush_range", "RushRange"), ("rush_speed_mult", "RushSpeedMult")):
        if num(b.get(key)):
            L.append(f"\t\tB.{field} = {float(b[key])!r}f;")
    th = b["phases"] if isinstance(b.get("phases"), list) else ([b["phase2_at"]] if num(b.get("phase2_at")) and b["phase2_at"] > 0 else [])
    for t in th:
        if num(t) and t > 0:
            L.append(f"\t\tB.PhaseThresholds.Add({float(t)!r}f);")
    if num(b.get("model", {}).get("scale")):
        L.append(f"\t\tB.ModelScale = {float(b['model']['scale'])!r}f;")
    flat = {}
    deep(b, "", flat, skip="attacks")
    for k, v in sorted(flat.items()):
        L.append(f"\t\tB.Numbers.Add({cstr(k)}, {v!r}f);")
    for pk, pv in b.get("props", {}).items():
        if isinstance(pv, str) and not pk.startswith("_"):
            L.append(f"\t\tB.Props.Add({cstr(pk)}, {cstr(pv)});")
    for aid, a in b["attacks"].items():
        if aid.startswith("_") or not isinstance(a, dict):
            continue
        L.append(f"\t\t{{ FBSBossAttackData A; A.Id = FName({cstr(aid)});")
        for key, field in (("weight", "Weight"), ("windup", "Windup"), ("recover", "Recover"), ("cooldown", "Cooldown"),
                           ("min_range", "MinRange"), ("max_range", "MaxRange")):
            if num(a.get(key)):
                L.append(f"\t\t\tA.{field} = {float(a[key])!r}f;")
        if num(a.get("min_phase")): L.append(f"\t\t\tA.MinPhase = {round(a['min_phase'])};")
        if num(a.get("max_phase")): L.append(f"\t\t\tA.MaxPhase = {round(a['max_phase'])};")
        af = {}
        deep(a, "", af)
        for k, v in sorted(af.items()):
            L.append(f"\t\t\tA.Numbers.Add({cstr(k)}, {v!r}f);")
        L.append("\t\t\tB.Attacks.Add(A.Id, A); }")
    L.append("\t\treturn true; }")
L.append("\treturn false; }")
L.append("}")
open(dst, "w", encoding="utf-8").write("\n".join(L) + "\n")
PY
