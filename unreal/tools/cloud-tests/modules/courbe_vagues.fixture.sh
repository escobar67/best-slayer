#!/usr/bin/env bash
# Module courbe_vagues : le banc d'équilibre (BSBalanceSimTest.cpp) relu tel quel, sans ses tests, avec quelques branchements : la difficulté
# choisie, une note par vague, la vie de la barre, un nom à lui. Rien n'est recopié à la main : si le banc change, la courbe suit ; si un repère disparaît, on s'arrête.
set -euo pipefail
bash "$BS_HERE/modules/equilibre.fixture.sh"
python3 - "$BS_SRC/Private/Items/Tests/BSBalanceSimTest.cpp" "$BS_OUT/BSWaveCurveSim.h" <<'PY'
import sys
src, dst = sys.argv[1:3]
s = open(src, encoding="utf-8").read()
def put(old, new, times=1):
    global s
    if s.count(old) != times: sys.exit(f"courbe_vagues : repère introuvable dans BSBalanceSimTest.cpp : {old!r}")
    s = s.replace(old, new)
end = s.find("using namespace BSBalanceSim;")
start = s.find("#include")
if min(start, end) < 0: sys.exit("courbe_vagues : le banc a changé de forme")
s = s[start:end]
put("namespace BSBalanceSim\n", "namespace BSWaveCurveSim\n")
put('S.Difficulty = TEXT("normal");', "S.Difficulty = Difficulty();")
put('Match.Load(Waves, TEXT("complete"), TEXT("normal"), Errors);', 'Match.Load(Waves, TEXT("complete"), Difficulty(), Errors);')
put("static const FWorld Before(false), After(true);\n\t\treturn bTuned ? After : Before;",
    "static std::map<std::string, std::pair<FWorld, FWorld>> Known;\n\t\tauto It = Known.find(*Difficulty());\n"
    "\t\tif (It == Known.end()) { It = Known.emplace(std::string(*Difficulty()), std::pair<FWorld, FWorld>(FWorld(false), FWorld(true))).first; }\n"
    "\t\treturn bTuned ? It->second.second : It->second.first;")
put("\tFBSFlatJson Read(const std::string& File, bool bTuned)", "\tinline FString& Difficulty() { static FString Id(TEXT(\"normal\")); return Id; }\n\n\tFBSFlatJson Read(const std::string& File, bool bTuned)")
# Vie telle que la barre la montre : PV, dégâts reçus et armure, sans vol de vie ni esquive (Ehp les compte)
put("struct FPower { double Wave = 0.0;", "struct FPower { double Bar = 0.0; double Wave = 0.0;")
put("\t\tP.Ehp = S.GetOr(", "\t\tP.Bar = S.GetOr(TEXT(\"max_health\"), 100.f) / FMath::Max(S.GetOr(TEXT(\"damage_taken_mult\"), 1.f), 0.1f) * (1.0 + FMath::Max(S.GetOr(TEXT(\"armor\"), 0.f), 0.f) / 100.0);\n\t\tP.Ehp = S.GetOr(")
put("\tFResult Simulate(const TCHAR* Hero,", '#include "Items/Tests/BSWaveCurve.h"\n#include "Items/Tests/BSWaveRhythm.h"\n\n\tFResult Simulate(const TCHAR* Hero,')
put("\t\t\tOut.WaveS += Last / 20.0;\n", "\t\t\tOut.WaveS += Last / 20.0;\n\t\t\tBSWaveCurve::Note(Wave, Queue, W, Now(), Rate, Cap, Last);\n"
    "\t\t\tBSWaveRhythm::NoteHero(Wave, Now().Wave * Use * (1.0 - Laid.Busy), Now().Ehp, Walk, Tier);\n")
put("\t\tOut.Minutes = Clock / 60.0;\n", "\t\tOut.Minutes = Clock / 60.0;\n\t\tBSWaveRhythm::Finish(Seed, bTuned, Out.BossS);\n")
# Les en-têtes relatifs du banc, vus depuis le dossier généré
here = sys.argv[1].rsplit("/", 1)[0]
s = s.replace('#include "../../', f'#include "{here}/../../')
put('#include "BSItemFightDouble.h"', f'#include "{here}/BSItemFightDouble.h"')
put('#include "Items/Tests/BSWaveCurve.h"', f'#include "{here}/BSWaveCurve.h"')
put('#include "Items/Tests/BSWaveRhythm.h"', f'#include "{here}/BSWaveRhythm.h"')
put('#include "Waves/BSWaveSchedule.h"', '#include "Waves/BSWaveSchedule.h"\n#include "Waves/BSWaveFlow.h"')
# Cartes et réglages lus à part : le banc d'équilibre joue sans carte
import json, os
def flat(p, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{p}.{k}" if p else k, x, out)
    elif isinstance(v, (bool, int, float)): out.append((p, float(v)))
maps = []
flat("", json.load(open(os.path.join(os.environ["BS_OUT"], "reglages", "arena_maps.json"), encoding="utf-8")), maps)
s += "\nnamespace BSWaveCurveMaps { struct FRow { const char* Key; float Number; }; inline const FRow Rows[] = {" + ", ".join(f'{{"{k}", {v!r}f}}' for k, v in maps) + "}; }\n"
open(dst, "w", encoding="utf-8").write("// Généré par modules/courbe_vagues.fixture.sh : ne pas modifier.\n#pragma once\n" + s + "\n#endif\n")
PY
