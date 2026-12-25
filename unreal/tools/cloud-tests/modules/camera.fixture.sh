#!/usr/bin/env bash
# Module camera : BSTunedJsonFixture.h (données et réglages d'Unreal) et BSCameraFixture.h : silhouettes des boss
# (tools/camera-preview/silhouettes.json, tirées des GLB) et section boss_close de presentation.json.
set -euo pipefail
bash "$BS_HERE/modules/heros_reponse.fixture.sh"
python3 - "$BS_REPO" "$BS_HERE" "$BS_OUT/BSCameraFixture.h" <<'PY'
import json, sys
repo, here, dst = sys.argv[1:]
shapes = json.load(open(here + "/../camera-preview/silhouettes.json"))
show = json.load(open(repo + "/unreal/BestSlayer/Data/presentation.json", encoding="utf-8"))
fight = json.load(open(repo + "/assets/data/feedback.json", encoding="utf-8"))["boss_fight_camera"]
with open(dst, "w") as f:
    f.write("// Généré par modules/camera.fixture.sh : ne pas modifier.\n#pragma once\n#include <map>\n#include <string>\n#include <vector>\nnamespace BSCameraFixture {\n")
    f.write("struct FDot { float Ahead, Side, Up; bool bThreat; };\nstruct FPose { const char* Name; std::vector<FDot> Dots; std::vector<FDot> Bones; };\n")
    f.write("struct FBoss { const char* Name; float Radius; float RestTop; float Tall; std::vector<FPose> Poses; };\n")
    f.write("inline const std::map<std::string, float>& Close() { static const std::map<std::string, float> M = {\n")
    for k, v in show["boss_close"].items():
        if isinstance(v, (int, float)): f.write(f'\t{{"{k}", {float(v)!r}f}},\n')
    for k, v in show["boss_close"]["corner"].items(): f.write(f'\t{{"corner.{k}", {float(v)!r}f}},\n')
    for k in ("extra_distance", "fov_add_deg", "k"): f.write(f'\t{{"fight.{k}", {float(fight[k])!r}f}},\n')
    f.write("}; return M; }\ninline const std::map<std::string, float>& Arm() { static const std::map<std::string, float> M = {\n")
    for k, v in show["camera_arm"].items():
        if isinstance(v, (int, float)): f.write(f'\t{{"{k}", {float(v)!r}f}},\n')
    f.write("}; return M; }\ninline const std::vector<FBoss>& Bosses() { static const std::vector<FBoss> B = {\n")
    for boss, shape in shapes.items():
        body = show["models"][boss]["body"]
        f.write(f'\t{{"{boss}", {float(body["radius"])!r}f, {float(shape["rest_top"])!r}f, {float(body["height"])!r}f, {{\n')
        for name, pose in shape["poses"].items():
            dots = ",".join("{%rf,%rf,%rf,%s}" % (float(a), float(b), float(u), "true" if t else "false") for a, b, u, t in pose["dots"])
            bones = ",".join("{%rf,%rf,%rf,true}" % tuple(map(float, b)) for b in pose["bones"])
            f.write('\t\t{"%s", {%s}, {%s}},\n' % (name, dots, bones))
        f.write("\t}},\n")
    f.write("}; return B; }\n}\n")
PY
