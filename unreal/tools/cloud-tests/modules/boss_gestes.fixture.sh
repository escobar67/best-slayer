#!/usr/bin/env bash
# Module boss_gestes : les gestes de boss_gestures.json, avec la durée de chaque clip et les os lus dans les GLB des boss.
set -euo pipefail
python3 - "$BS_REPO" "$BS_OUT/BSBossGestureFixture.h" <<'PY'
import glob, json, struct, sys
repo, dst = sys.argv[1], sys.argv[2]
data = json.load(open(f"{repo}/unreal/BestSlayer/Data/boss_gestures.json", encoding="utf-8"))
tuned = json.load(open(f"{repo}/unreal/BestSlayer/Data/reglages/bosses.json", encoding="utf-8"))
base = json.load(open(f"{repo}/assets/data/bosses.json", encoding="utf-8"))
q = lambda s: json.dumps(s, ensure_ascii=False)
def glb(boss):
    raw = open(repo + "/" + base[boss]["model"]["scene"].removeprefix("res://"), "rb").read()
    g = json.loads(raw[20:20 + struct.unpack("<I", raw[12:16])[0]])
    clips = {a["name"]: max(g["accessors"][s["input"]]["max"][0] for s in a["samplers"]) for a in g["animations"]}
    names = {g["nodes"][j].get("name", "") for s in g["skins"] for j in s["joints"]}
    return clips, {n.split(":")[-1] for n in names}
T, G, C, R = [], [], [], []
for boss, gestures in data["bosses"].items():
    clips, bones = glb(boss)
    for name, length in sorted(clips.items()):
        C.append(f"\t{{{q(boss)}, {q(name)}, {float(length)!r}f}},")
    for key, g in gestures.items():
        if key.startswith("_"): continue
        shake = g.get("shake", [0, 0])
        G.append(f"\t{{{q(boss)}, {q(key)}, {q(g['clip'])}, {float(g['from'])!r}f, {float(g['to'])!r}f, {float(g.get('settle_s', 0.12))!r}f, {float(shake[0])!r}f, {float(shake[1])!r}f}},")
        for bone, v in g["turns"].items():
            T.append(f"\t{{{q(boss)}, {q(key)}, {q(bone)}, {{{', '.join(repr(float(x)) + 'f' for x in v)}}}, {'true' if bone in bones else 'false'}}},")
    for key, a in tuned[boss]["attacks"].items():
        if a.get("riposte") in (1, 2): R.append(f"\t{{{q(boss)}, {q(key)}, {float(a['windup'])!r}f}},")
    for key, a in base[boss]["attacks"].items():
        if isinstance(a, dict): R.append(f"\t{{{q(boss)}, {q('=' + key)}, 0.f}},")
def table(kind, fields, name, rows): return [f"struct {kind} {{ {fields} }};", f"inline const {kind} {name}[] = {{", *rows, "};"]
L = ["#pragma once", "namespace BSBossGestureFixture {", f"inline const float ReleaseS = {float(data['release_s'])!r}f;"]
L += table("FClip", "const char* Boss; const char* Name; float Length;", "Clips", C)
L += table("FGesture", "const char* Boss; const char* Key; const char* Clip; float From; float To; float SettleS; float ShakeDeg; float ShakeHz;", "Gestures", G)
L += table("FTurn", "const char* Boss; const char* Key; const char* Bone; float Deg[3]; bool bKnownBone;", "Turns", T)
L += ["// Ripostes (nom nu) et attaques d'origine (« = » devant)"] + table("FAttack", "const char* Boss; const char* Name; float WindupS;", "Attacks", R)
open(dst, "w", encoding="utf-8").write("\n".join(L + ["}"]) + "\n")
PY
