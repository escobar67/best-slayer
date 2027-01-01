#!/usr/bin/env bash
# Le contrôle lui-même est éprouvé (oublis plantés), puis lancé sur le dépôt. Ensuite BSLivrableFixture.h : réglages aplatis et tous
# les assets que le code et les données nomment.
set -euo pipefail
python3 -B "$BS_HERE/../check_embarque.py" --autotest
python3 -B "$BS_HERE/../check_embarque.py"
python3 -B "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
python3 -B - "$BS_REPO" "$BS_OUT/BSLivrableFixture.h" "$BS_HERE/.." "$BS_OUT/reglages" <<'PY'
import json, re, sys
repo, dst, tools, tuned = sys.argv[1:5]
sys.path.insert(0, tools)
import embarquer
def flat(p, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{p}.{k}" if p else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v): flat(f"{p}.{i}" if p else str(i), x, out)
    elif isinstance(v, (bool, int, float)): out.append((p, float(v), None))
    elif isinstance(v, str): out.append((p, 0.0, v))
def c(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
def load(rel): return json.load(open(f"{repo}/{rel}", encoding="utf-8"))
def table(f, name, value):
    out = []; flat("", value, out)
    f.write(f"inline const FEntry {name}[] = {{\n" + "".join(f"{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n" for k, n, t in out) + "};\n")
named = {}
for names, (_, where) in embarquer.required_packages(embarquer.config()).items():
    for one in names.split("|"): named.setdefault(one, where)
OUTSIDE = {"Private/UI/Menus/BSMenuHubActor.cpp": "le hub, jamais en partie", "Private/Data/BSAssetPaths.cpp": "traduit un chemin des données, déjà nommé par elles"}
for path, text in embarquer.sources():
    if path in OUTSIDE: continue
    for lit in re.findall(r'TEXT\("(/Game/BestSlayer/[^"]*)"\)', text):
        if lit == embarquer.GAME or "Models/%s" in lit or lit.endswith("/%s/%s.%s"): continue  # racine ; modèles : déjà nommés un par un par presentation.json ; gestes de pack : dossier du héros, hors dépôt
        lit = lit.split(".")[0].replace("%s", "X")
        named.setdefault(lit + ("X" if lit.endswith("/") else ""), path)
show = load("unreal/BestSlayer/Data/presentation.json")["models"]
heroes = [(k, m) for k, m in show.items() if m["path"].startswith("characters/") and not m.get("parts")]
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/livrable.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSLivrableFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\nstruct FNamed { const char* Name; const char* Where; };\n")
    table(f, "Preload", load("unreal/BestSlayer/Data/prechargement.json"))
    table(f, "Machine", load("unreal/BestSlayer/Data/profils_machine.json"))
    table(f, "CardArt", load("assets/ui/cards/card_art.json"))
    # Les mêmes tables, réglages d'Unreal posés
    table(f, "OwnArt", json.load(open(f"{tuned}/ui/cards/card_art.json", encoding="utf-8")))
    table(f, "Loot", json.load(open(f"{tuned}/loot_items.json", encoding="utf-8")))
    f.write("inline const char* const Arenas[] = {" + ", ".join(c(k) for k in load("assets/data/arena_maps.json")["maps"] if not k.startswith("_")) + "};\n")
    f.write("inline const FNamed HeroFolders[] = {\n")
    for k, m in heroes:
        f.write(f"{{{c(k)}, {c('Models/' + m['path'] + '/')}}},\n")
        pack = (m.get('clip_pack') or {}).get('path')
        if pack: f.write(f"{{{c(k)}, {c(pack + '/')}}},\n")
        for prop in (m.get("props") or {}).values():
            prop = prop if isinstance(prop, str) else prop.get("model", "")
            if prop in show: f.write(f"{{{c(k)}, {c('Models/' + show[prop]['path'] + '/')}}},\n")
    f.write("};\ninline const FNamed Named[] = {\n" + "".join(f"{{{c(k)}, {c(w)}}},\n" for k, w in sorted(named.items())) + "};\n}\n")
PY
