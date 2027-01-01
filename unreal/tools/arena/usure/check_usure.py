"""Vérifie sans Unreal la couche d'usure de M_ArenaPBR (Fonderie de secours et hub) et de M_ArenaFloor : python3 check_usure.py

Le faux moteur de check_radome.py exécute build_fonderie.py ; chaque nœud HLSL est compilé par Slang. Les matières du kit, de la
Cour et du Radôme sont vérifiées par leurs propres scripts (check_fonderie.py, check_cour.py, check_radome.py).
"""
import os
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
sys.argv = sys.argv[:1]
sys.dont_write_bytecode = True
sys.path[:0] = [os.path.join(HERE, "..", "radome"), HERE]
import check_radome as fake   # noqa: E402

fake.u.SystemLibrary = types.SimpleNamespace(get_engine_version=lambda: "faux moteur")
with open(os.path.join(HERE, "..", "build_fonderie.py"), encoding="utf-8") as f:
    source = f.read()
script = {"__file__": os.path.join(HERE, "..", "build_fonderie.py"), "__name__": "build_fonderie"}
exec(compile(source.rsplit("\nmain()", 1)[0], "build_fonderie.py", "exec"), script)
start = len(fake.customs)
textures = {k: fake.u.load_asset("x") for k in ("albedo", "normal", "rough", "ao", "height")}
script["build_pbr_master"](textures)
script["build_floor_master"](textures, None)
errors = list(script["report"]["errors"])
KINDS = dict(fake.TYPES, MaterialExpressionTextureCoordinate="float2", MaterialExpressionAppendVector="float4")
SCALARS = ("Rgh", "Met", "Sat")
for e in fake.customs[start:]:
    name, decl, params = e.props["description"], "", []
    for pin in e.props["inputs"]:
        key = pin.props["input_name"]
        cls = e.links[key].cls
        if "TextureObject" in cls:
            decl += "Texture2D {0}; SamplerState {0}Sampler;\n".format(key)
        else:
            params.append("{} {}".format("float" if key in SCALARS else KINDS.get(cls, "float3"), key))
    text = fake.PRE + "{}float3 {}({})\n{{\n{}\n}}\n".format(
        decl, "noeud", ", ".join(params), e.props["code"])
    try:
        fake.compiler.load_module_from_source("usure_{}".format(name), text)
    except Exception as error:   # noqa: BLE001 — Slang lève son propre type
        errors.append("{} : {}".format(name, str(error)[:900]))
for line in errors:
    print("ÉCHEC ", line)
print("usure : {} nœuds HLSL compilés, {} erreur(s)".format(len(fake.customs) - start, len(errors)))
sys.exit(1 if errors else 0)
