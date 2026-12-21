#!/usr/bin/env bash
# Fixture du module animation : BSAnimParityFixture.h. Compare les constantes de code des animateurs du jeu Godot
# (hero_animator.gd, enemy_animator.gd, boss_model.gd) à leur copie dans unreal/BestSlayer/Data/animation.json : le test
# BestSlayer.Animation.DataMatchesGodot échoue si l'une a bougé sans l'autre.
set -euo pipefail
python3 - "$BS_REPO" "$BS_OUT/BSAnimParityFixture.h" <<'PY'
import json, re, sys
repo, dst = sys.argv[1], sys.argv[2]
anim = json.load(open(f"{repo}/unreal/BestSlayer/Data/animation.json", encoding="utf-8"))
def gd(path):
    return open(f"{repo}/{path}", encoding="utf-8").read()
def const_dict(src, name):
    m = re.search(r"const %s := \{(.*?)\n\}" % name, src, re.S) or re.search(r"const %s := \{(.*?)\}" % name, src, re.S)
    return dict(re.findall(r'"([^"]+)":\s*("?[^,"}]+"?)', m.group(1))) if m else {}
def const_num(src, name):
    m = re.search(r"const %s := ([0-9.]+)" % name, src)
    return float(m.group(1)) if m else -1.0
hero, enemy, boss = gd("src/gameplay/player/hero_animator.gd"), gd("src/gameplay/enemies/enemy_animator.gd"), gd("src/gameplay/bosses/boss_model.gd")
fa = anim["heroes"]["fantassin"]
strings, numbers = [], []
kit = {k: v.strip('"') for k, v in const_dict(hero, "KIT_CLIPS").items()}
tripo = {k: v.strip('"') for k, v in const_dict(hero, "TRIPO_CLIPS").items()}
for key, clip in kit.items():
    strings.append((f"KIT_CLIPS.{key}", clip.replace("/", "__"), fa["clips"].get(key, "")))
strings.append(("TRIPO_CLIPS.idle", tripo.get("idle", "").replace("/", "__"), fa["clips"].get("idle", "")))
for key, v in const_dict(hero, "KIT_HOLD").items():
    numbers.append((f"KIT_HOLD.{key}", float(v), float(fa["hold_s"].get(key, -1))))
numbers += [
    ("hero BLEND", const_num(hero, "BLEND"), fa["blend_s"]["default"]),
    ("RUN_SPEED_REF", const_num(hero, "RUN_SPEED_REF"), fa["run_speed_ref_ms"]),
    ("enemy BLEND", const_num(enemy, "BLEND"), anim["enemies"]["blend_s"]),
    ("enemy MOVE_THRESHOLD", const_num(enemy, "MOVE_THRESHOLD"), anim["enemies"]["move_threshold_ms"]),
    ("enemy MOVE_RATE_MIN", const_num(enemy, "MOVE_RATE_MIN"), anim["enemies"]["move_rate"][0]),
    ("enemy MOVE_RATE_MAX", const_num(enemy, "MOVE_RATE_MAX"), anim["enemies"]["move_rate"][1]),
    ("boss BLEND", const_num(boss, "BLEND"), anim["bosses"]["blend_s"]),
    ("boss MOVE_THRESHOLD", const_num(boss, "MOVE_THRESHOLD"), anim["bosses"]["move_threshold_ms"]),
    ("boss HIT_COOLDOWN", const_num(boss, "HIT_COOLDOWN"), anim["bosses"]["hit_cooldown_s"]),
]
keys = [k for k in fa["clips"] if not k.startswith("_")]
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/animation.fixture.sh : ne pas modifier.\n#pragma once\n")
    f.write("namespace BSAnimParityFixture {\n")
    f.write("struct FStr { const char* Name; const char* Godot; const char* Json; };\n")
    f.write("struct FNum { const char* Name; double Godot; double Json; };\n")
    f.write("inline const FStr Strings[] = {\n" + "".join(f'\t{{"{n}", "{g}", "{j}"}},\n' for n, g, j in strings) + "};\n")
    f.write("inline const FNum Numbers[] = {\n" + "".join(f'\t{{"{n}", {g!r}, {float(j)!r}}},\n' for n, g, j in numbers) + "};\n")
    f.write("inline const char* const HeroKeys[] = {" + ", ".join(f'"{k}"' for k in keys) + "};\n")
    f.write(f"constexpr int StringCount = {len(strings)};\nconstexpr int NumberCount = {len(numbers)};\nconstexpr int HeroKeyCount = {len(keys)};\n}}\n")
PY
