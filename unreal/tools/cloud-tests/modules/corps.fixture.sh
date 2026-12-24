#!/usr/bin/env bash
# Fixture du module corps : BSEnemyBodyCfgFixture.h, réglages lus dans assets/data/feedback.json comme
# BSAnimationData > AnimReadBody (hit_react, hit_common > recoil, crowd_variety > death, death_styles, looks).
set -euo pipefail
python3 - "$BS_REPO/assets/data/feedback.json" "$BS_OUT/BSEnemyBodyCfgFixture.h" <<'PY'
import json, sys
fb = json.load(open(sys.argv[1], encoding="utf-8"))
L = ["// Généré par modules/corps.fixture.sh : ne pas modifier.", "#pragma once", "#include <cstring>",
     '#include "Animation/BSEnemyBodyFx.h"', "namespace BSEnemyBodyCfgFixture {",
     "inline FBSEnemyBodyConfig Make(const char* Type) {", "\tFBSEnemyBodyConfig B;"]
f = lambda v: f"{float(v)!r}f"
r = fb.get("hit_react")
if r is not None:
    L.append("\tB.Hit.bReact = true;")
    for k, n in (("light", "ReactLight"), ("heavy", "ReactHeavy"), ("area", "ReactArea"), ("in_s", "ReactInS"), ("back_s", "ReactBackS")):
        if k in r: L.append(f"\tB.Hit.{n} = {f(r[k])};")
rc = fb.get("hit_common", {}).get("recoil")
if rc is not None:
    L.append("\tB.Hit.bRecoil = true;")
    for k, n in (("light", "RecoilLight"), ("heavy", "RecoilHeavy"), ("area", "RecoilArea"), ("lift", "RecoilLift"),
                 ("elite_mult", "RecoilEliteMult"), ("max_m", "RecoilMaxM"), ("in_s", "RecoilInS"), ("back_s", "RecoilBackS")):
        if k in rc: L.append(f"\tB.Hit.{n} = {f(rc[k])};")
for t in fb.get("impact", {}).get("heavy_tags", []):
    L.append(f'\tB.Hit.HeavyTags.Add(TEXT("{t}"));')
cv = fb.get("crowd_variety", {})
if cv.get("enabled", False):
    d = cv.get("death", {})
    if d:
        L.append("\tB.Death.bPlan = true;")
        for k, n in (("yaw_jitter_deg", "YawJitterDeg"), ("slide_m", "SlideM"), ("slide_heavy_m", "SlideHeavyM"), ("slide_s", "SlideS"),
                     ("tip_min_deg", "TipMinDeg"), ("tip_max_deg", "TipMaxDeg"), ("heavy_tip_mult", "HeavyTipMult")):
            if k in d: L.append(f"\tB.Death.{n} = {f(d[k])};")
    s = cv.get("death_styles", {})
    if s and s.get("enabled", True):
        L.append("\tB.Death.bStyles = true;")
        for i, st in enumerate(("chute", "avant", "projete", "agonie")):
            if st in s.get("heavy", {}): L.append(f"\tB.Death.HeavyWeights[{i}] = {f(max(s['heavy'][st], 0))};")
            if st in s.get("normal", {}): L.append(f"\tB.Death.NormalWeights[{i}] = {f(max(s['normal'][st], 0))};")
            p = s.get("styles", {}).get(st, {})
            for k, n in (("tip_mult", "TipMult"), ("slide_mult", "SlideMult"), ("time_mult", "TimeMult"), ("spin_deg", "SpinDeg"),
                         ("lift_m", "LiftM"), ("hold_s", "HoldS"), ("clip_slow", "ClipSlow"), ("shake_m", "ShakeM"), ("shake_hz", "ShakeHz")):
                if k in p: L.append(f"\tB.Death.Styles[{i}].{n} = {f(p[k])};")
    lk = cv.get("looks")
    if lk is not None:
        L.append(f"\tB.Looks.bEnabled = {'true' if lk.get('enabled', True) else 'false'};")
        L.append(f"\tB.Looks.SizeJitter = {f(lk.get('size_jitter', 0.0))};")
        for t, vs in lk.get("types", {}).items():
            L.append(f'\tif (std::strcmp(Type, "{t}") == 0) {{')
            for v in vs:
                h = v.get("tint", "#FFFFFF").lstrip("#")
                rgb = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
                b = v.get("build", [1.0, 1.0])
                L.append("\t\t{ FBSLookVariant& V = B.Looks.Variants.AddDefaulted_GetRef(); "
                         f'V.Name = FString("{v.get("id", "")}"); V.Tint = FLinearColor({f(rgb[0])}, {f(rgb[1])}, {f(rgb[2])}, 1.f); '
                         f"V.Bright = {f(v.get('bright', 1.0))}; V.RoughnessAdd = {f(v.get('roughness_add', 0.0))}; "
                         f"V.Wide = {f(b[0])}; V.Tall = {f(b[1])}; }}")
            L.append("\t}")
L += ["\treturn B;", "}", "}"]
open(sys.argv[2], "w", encoding="utf-8").write("\n".join(L) + "\n")
PY
