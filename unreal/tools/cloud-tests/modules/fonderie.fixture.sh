#!/usr/bin/env bash
# Fixture du module fonderie : BSFonderieFixture.h, la forme de l'arène lue dans arena_fonderie.json (mêmes clés que
# FBSArenaLayoutLoader, qui a besoin du moteur) et la liste des modules du kit Blender (kit_fonderie.json).
# Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
python3 - "$BS_REPO" "$BS_OUT/BSFonderieFixture.h" <<'PY'
import json, os, sys
repo, dst = sys.argv[1], sys.argv[2]
def load(*p):
    return json.load(open(os.path.join(repo, *p), encoding="utf-8"))
a = load("assets", "data", "arena_fonderie.json")
gates = load("assets", "data", "arena_maps.json")["maps"]["fonderie"]["arena_overrides"]["gate_points"]
kit = load("unreal", "BestSlayer", "SourceAssets", "Fonderie", "kit_fonderie.json")
f, fu, d, al = a["forges"], a["forges"]["furnace"], a["boss_door"], a["alcoves"]
L = ["// Généré par modules/fonderie.fixture.sh : ne pas modifier.", "#pragma once", '#include "Arena/BSArenaLayout.h"',
     "namespace BSFonderieFixture {", "inline FBSArenaLayout MakeLayout() {", "\tFBSArenaLayout L;"]
def n(k, v):
    L.append("\tL.{} = {!r}f;".format(k, float(v)))
def i(k, v):
    L.append("\tL.{} = {};".format(k, int(v)))
n("Half", a["half"]); n("WallHeight", a["wall"]["height"]); n("WallThickness", a["wall"]["thickness"])
def props(a):
    for p in a["plinths"]:
        L.append("\t{{ FBSArenaPlinth P; P.Pos = FVector2D({}, {}); P.Radius = {!r}f; P.Height = {!r}f; L.Plinths.Add(P); }}".format(*p["pos"], float(p["radius"]), float(p["height"])))
    for p in a["islands"]["items"]:
        L.append('\t{{ FBSArenaIsland I; I.Kind = TEXT("{}"); I.Pos = FVector2D({}, {}); I.RotDeg = {!r}f; I.Size = FVector({}, {}, {}); L.Islands.Add(I); }}'.format(p["kind"], *p["pos"], float(p["rot_deg"]), *p["size"]))
props(a)
for x in f["x"]:
    L.append("\tL.ForgeX.Add({!r}f);".format(float(x)))
for g in gates:
    L.append("\tL.GatePoints.Add(FVector2D({}, {}));".format(*g))
slabs = dict(load("assets", "data", "arena_waves.json")["gate_slabs"])
slabs.update(load("assets", "data", "arena_maps.json")["maps"]["fonderie"]["arena_overrides"].get("gate_slabs", {}))
L.append("\tL.bGateSlabs = {};".format("true" if slabs["enabled"] else "false"))
n("SlabMinRadius", slabs["min_radius"])
for k, s in (("ForgeZ", "z"), ("ForgeBaseHeight", "base_height"), ("ForgeLightHeight", "light_height"), ("ForgeLightForward", "light_forward")):
    n(k, f[s])
i("FurnaceSide", fu["side"]); i("FurnaceBay", fu["bay"])
for k, s in (("FurnaceWidth", "width"), ("FurnaceHeight", "height"), ("FurnaceLightHeight", "light_height"), ("FurnaceLightZ", "light_z"),
             ("FurnaceMouthHeight", "mouth_height"), ("FurnaceRunWidth", "run_width"), ("FurnaceRunTo", "run_to")):
    n(k, fu[s])
i("BossDoorSide", d["side"]); i("BossDoorBay", d["bay"]); n("BossDoorDepth", d["z"])
n("AlcoveLightZ", al["light_z"]); n("AlcoveLightDrop", al["light_drop"])
rot = list(a["lighting_peint"]["moon_rotation_deg"])
rot[1] = load("unreal", "BestSlayer", "Data", "arena_render.json")["kit"]["moon_yaw_deg"]   # valeur du décor modélisé, comme ABSArenaActor::BuildFrom
L.append("\tL.Lighting.MoonRotationDeg = FVector({}, {}, {});".format(*rot))
L += ["\treturn L;", "}"]
# grande cour du PvP : mêmes clés remplacées que ABSPvpArena::BuildCourt
c = load("assets", "data", "arena_debordement.json")
L += ["inline FBSArenaLayout MakeCourt() {", "\tFBSArenaLayout L = MakeLayout(); L.Plinths.Reset(); L.Islands.Reset(); L.GatePoints.Reset();"]
n("Half", c["half"]); n("WallHeight", c["wall"]["height"]); n("WallThickness", c["wall"]["thickness"])
props(c)
L += ["\treturn L;", "}", "struct FKitModule { const TCHAR* Name; float Min[3]; float Max[3]; };", "/** Modules du GLB et leur boîte (x, y, z du module, m). */", "inline const FKitModule KitModules[] = {"]
for name, m in kit["modules"].items():
    L.append('\t{{TEXT("{}"), {{{}}}, {{{}}}}},'.format(name, *(", ".join("{!r}f".format(float(v)) for v in b) for b in m["box"])))
L += ["};", "inline constexpr float KitHalf = {!r}f;".format(float(kit["half"])), "inline constexpr int32 KitBays = {};".format(kit["bays"]), "}", ""]
open(dst, "w", encoding="utf-8").write("\n".join(L))
PY
