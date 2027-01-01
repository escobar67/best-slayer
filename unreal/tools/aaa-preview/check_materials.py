"""Vérifie sans Unreal les matériaux des effets AAA et des zones : python3 unreal/tools/aaa-preview/check_materials.py

Un faux module `unreal` enregistre ce que créent setup_aaa_materials.py, setup_play_materials.py et setup_portal_materials.py. Échoue si une erreur est
rapportée, si un matériau ou un paramètre posé par le C++ manque, ou (pip install slangpy) si un nœud HLSL ne compile pas.
Les noms de l'API d'Unreal eux-mêmes ne sont pas vérifiés : seul l'éditeur peut le faire.
"""
import os
import re
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
PRIVATE = os.path.join(TOOLS, "..", "BestSlayer", "Source", "BestSlayer", "Private", "Vfx")
WIDTH = {"CMOT_FLOAT1": "float", "CMOT_FLOAT2": "float2", "CMOT_FLOAT3": "float3", "CMOT_FLOAT4": "float4"}
assets = {"/Game/BestSlayer/Materials/M_BS_Personnage": None}
nodes, errors = [], []


class Obj:
    def __init__(self, name="", cls="Obj"):
        self.name, self.cls, self.props, self.links, self.owner = name, cls, {}, {}, None

    def set_editor_property(self, key, value):
        self.props[key] = value

    def get_name(self):
        return self.name.split("/")[-1] or self.cls

    def get_path_name(self):
        return self.name


class Names:
    def __getattr__(self, key):
        return key


def create_asset(name, root, _cls, _factory):
    path = "{}/{}".format(root, name)
    assets[path] = Obj(path, "Material")
    return assets[path]


def import_tasks(tasks):
    for t in tasks:
        path = "{}/{}".format(t.props["destination_path"], t.props["destination_name"])
        if not os.path.isfile(t.props["filename"]):
            errors.append("planche absente : " + t.props["filename"])
        assets[path] = Texture2D(path)


def create_expression(mat, cls, _x, _y):
    e = Obj(cls=cls)
    e.owner = mat
    nodes.append(e)
    return e


def connect(src, out, dst, pin):
    dst.links[pin] = (src, out)
    return True


class Texture2D(Obj):
    pass


class Unreal(types.ModuleType):
    def __getattr__(self, key):
        if key.startswith("MaterialExpression"):
            return key
        if key in ("CustomInput", "AssetImportTask", "MaterialFactoryNew"):
            return lambda *a: Obj(cls=key)
        if key == "LinearColor":
            return lambda *a: a
        return Names()


u = Unreal("unreal")
u.AssetToolsHelpers = types.SimpleNamespace(get_asset_tools=lambda: types.SimpleNamespace(create_asset=create_asset, import_asset_tasks=import_tasks))
u.MaterialEditingLibrary = types.SimpleNamespace(
    create_material_expression=create_expression, connect_material_expressions=connect, connect_material_property=lambda *a: bool(a),
    recompile_material=lambda m: None, set_material_usage=lambda *a: None)


def duplicate(src, dst):
    assets[dst] = Obj(dst, "Material")
    return assets[dst]


u.EditorAssetLibrary = types.SimpleNamespace(
    does_asset_exist=lambda p: p in assets, does_directory_exist=lambda p: True, make_directory=lambda p: None, delete_asset=lambda p: assets.pop(p, None),
    save_loaded_asset=lambda a, only_if_is_dirty=True: True, duplicate_asset=duplicate)
u.Texture2D, u.Material = Texture2D, "Material"
u.Paths = types.SimpleNamespace(convert_relative_path_to_full=lambda p: p, project_dir=lambda: os.path.join(TOOLS, "..", "BestSlayer"))
u.load_asset = lambda path: assets.get(path)
u.log = lambda text: None
sys.modules["unreal"] = u


def run(name):
    path = os.path.join(TOOLS, name)
    with open(path, encoding="utf-8") as f:
        source = f.read()
    space = {"__file__": path, "__name__": name}
    exec(compile(source.rsplit("\nmain()", 1)[0], name, "exec"), space)
    space["REPORT"] = os.path.join(tempfile.mkdtemp(), "report.json")
    space["main"]()
    errors.extend("{} : {}".format(name, e) for e in space["report"]["errors"])


def kind_of(src, out):
    """Type HLSL d'une sortie de nœud, comme Unreal le passe à un nœud Custom."""
    cls = src.cls.replace("MaterialExpression", "")
    if cls == "TextureObjectParameter":
        return "texture"
    if cls == "Custom":
        return WIDTH[src.props["output_type"]]
    if cls == "ComponentMask":
        return "float" if sum(bool(src.props.get(c)) for c in "rgba") == 1 else "float3"
    if out == "A" or cls in ("ScalarParameter", "Constant", "Fresnel", "Time", "PixelDepth", "DepthFade", "TwoSidedSign"):
        return "float"
    if cls in ("TextureCoordinate", "ScreenPosition") or out == "Size":
        return "float2"
    return "float4" if cls == "SceneTexture" else "float3"


for script in ("setup_play_materials.py", "setup_aaa_materials.py", "setup_portal_materials.py"):
    run(script)

try:
    import slangpy
    compiler = slangpy.create_device(type=slangpy.DeviceType.cpu)
except ImportError:
    compiler = None
customs = [n for n in nodes if n.cls == "MaterialExpressionCustom"]
for index, e in enumerate(customs):
    title, params, args = "{} > {}".format(e.owner.get_name(), e.props["description"]), [], []
    for pin in e.props["inputs"]:
        name = pin.props["input_name"]
        if name not in e.links:
            errors.append("{} : entrée {} non branchée".format(title, name))
            continue
        kind = kind_of(*e.links[name])
        if kind == "texture":  # Unreal passe la texture et son échantillonneur
            params.append("Texture2D {0}, SamplerState {0}Sampler".format(name))
            args.append("tex{0}, sam{0}".format(name))
            continue
        params.append("{} {}".format(kind, name))
        args.append("v{}{}".format(len(args), {"float": ".x", "float2": ".xy", "float3": ".xyz", "float4": ""}[kind]))
    out = WIDTH[e.props["output_type"]]
    pad = {"float": "float4(o, 0, 0, 1)", "float2": "float4(o, 0, 1)", "float3": "float4(o, 1)", "float4": "o"}[out]
    held = "".join("Texture2D tex{0};\nSamplerState sam{0};\n".format(a.split(",")[0][3:]) for a in args if a.startswith("tex"))
    text = held + ("struct FPar {{ float4 SvPosition; }};\nstruct FView {{ uint StateFrameIndexMod8; }};\nstatic FView View;\n{} Custom(FPar Parameters{})\n{{\n{}\n}}\n"
            "float4 main({}) : SV_Target {{ FPar p; p.SvPosition = 0; {} o = Custom(p{}); return {}; }}\n").format(
        out, "".join(", " + p for p in params), e.props["code"], ", ".join("float4 v{0} : TEXCOORD{0}".format(i) for i in range(len(args))), out,
        "".join(", " + a for a in args), pad)
    if compiler:
        try:
            compiler.load_module_from_source("n{}".format(index), text)
        except Exception as error:
            errors.append("{} : {}".format(title, str(error)[:700]))

# Chaque paramètre posé par le C++ existe, et chaque matériau qu'il charge est créé
known = {}
for n in nodes:
    if "parameter_name" in n.props:
        known.setdefault(n.owner.get_name(), set()).add(n.props["parameter_name"])
WHERE = {"BSAaaZoneDecal.cpp": {"Material": "M_DangerZone"},
         "BSAaaHeroLook.cpp": {"LensMaterial": "M_AaaHeroOutline", "AuraMaterial": "M_AaaAura", "Skin": "M_AaaFade"},
         "../PvP/BSPvpTeamOutline.cpp": {"LensMaterial": "M_AaaTeamOutline"},
         "BSAaaUltStage.cpp": {"Skin": "M_AaaHitRim"},
         "BSAaaWorldHits.cpp": {"Mid": "M_AaaHitRim"},
         "BSAaaWorld.cpp": {"PunchMaterial": "M_AaaPunch", "BeamMaterials[I]": "M_AaaBeam", "Mid": ("M_AaaFlipAdd", "M_AaaFlipMix", "M_AaaBeam")}}
checked = 0
for file, masters in WHERE.items():
    with open(os.path.join(PRIVATE, file), encoding="utf-8") as f:
        cpp = f.read()
    for name in re.findall(r"/Game/BestSlayer/Materials/Vfx/(M_Aaa\w+)\.", cpp):
        if "/Game/BestSlayer/Materials/Vfx/" + name not in assets:
            errors.append("{} : {} attendu, jamais créé".format(file, name))
    for holder, parameter in re.findall(r"([\w\[\]]+)->Set(?:Scalar|Vector|Texture)ParameterValue\(TEXT\(\"(\w+)\"\)", cpp):
        choice = masters.get(holder)
        if not choice:
            errors.append("{} : {} inconnu de ce contrôle".format(file, holder))
            continue
        checked += 1
        if not any(parameter in known.get(m, ()) for m in ([choice] if isinstance(choice, str) else choice)):
            errors.append("{} : paramètre {} absent de {}".format(file, parameter, choice))

# Vitres des portails : chaque réglage posé existe dans au moins une des trois matières, et chaque matière demandée est créée
with open(os.path.join(PRIVATE, "BSPortalPane.cpp"), encoding="utf-8") as f:
    cpp = f.read()
panes = [known.get(m, set()) for m in ("M_PortailPlaie", "M_PortailArene", "M_PortailSouffle")]
tear, gate = cpp.split("::ShowTear(")[1].split("::ShowGate(")
for body, masters in ((tear, panes[:1]), (gate, panes[1:])):
    for parameter in re.findall(r"(?:Set|ParameterValue)\(TEXT\(\"(\w+)\"\)", body):
        checked += 1
        errors.extend("BSPortalPane.cpp : paramètre {} absent".format(parameter) for m in masters if parameter not in m)
for file in ("../Match/BSMatchMarker.cpp", "../UI/Menus/BSMenuHubActor.cpp"):
    with open(os.path.join(PRIVATE, file), encoding="utf-8") as f:
        for name in re.findall(r"TEXT\(\"(M_Portail\w+)\"\)", f.read()):
            if "/Game/BestSlayer/Materials/Vfx/" + name not in assets:
                errors.append("{} : {} attendu, jamais créé".format(file, name))

for line in errors:
    print("ÉCHEC ", line)
print("{} matériaux, {} nœuds HLSL {}, {} paramètres du C++ retrouvés, {} erreur(s)".format(
    sum(1 for a in assets.values() if a and a.cls == "Material"), len(customs), "compilés" if compiler else "NON compilés (slangpy absent)", checked, len(errors)))
sys.exit(1 if errors else 0)
