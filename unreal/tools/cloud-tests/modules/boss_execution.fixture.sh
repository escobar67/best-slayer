#!/usr/bin/env bash
# Module boss_execution : les fixtures de boss_riposte (boss avant et après réglages) et des vrais kits (heros_reponse), et les
# clips que chaque modèle de héros porte (models.json > required_clips), avec leur instant d'impact et leur durée (impacts.json).
set -euo pipefail
bash "$BS_HERE/modules/boss_riposte.fixture.sh"
bash "$BS_HERE/modules/heros_reponse.fixture.sh"
python3 -B - "$BS_REPO/unreal/tools" "$BS_OUT/BSExecutionClipsFixture.h" <<'PY'
import json, sys
tools, dst = sys.argv[1], sys.argv[2]
models = {m["id"]: m for m in json.load(open(tools + "/models.json", encoding="utf-8"))["models"]}
beats = json.load(open(tools + "/body-motion/heros_poses/impacts.json", encoding="utf-8"))
L = ["#pragma once", "namespace BSExecutionClipsFixture {", "/** Clip exigé à l'import du modèle ; Impact et Length : -1 s'ils ne sont pas relevés. */",
     "struct FClip { const char* Hero; const char* Clip; float Impact; float Length; };", "inline const FClip Clips[] = {"]
for hero in ("fantassin", "severe", "demain_9", "breche"):
    for clip in models[hero]["required_clips"]:
        beat = beats[hero].get(clip, {"impact": -1.0, "length": -1.0})
        L.append(f'\t{{"{hero}", "{clip}", {float(beat["impact"])!r}f, {float(beat["length"])!r}f}},')
open(dst, "w", encoding="utf-8").write("\n".join(L + ["};", "}"]) + "\n")
PY
