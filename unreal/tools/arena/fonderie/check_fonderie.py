"""Vérifie build_fonderie_kit.py sans Unreal : python3 check_fonderie.py [dossier de sortie du HLSL].

Un faux module `unreal` enregistre ce que le script crée. Échoue si une erreur est rapportée, si un module posé par le C++
(BSFonderieKit.cpp) ou une matière d'un module manque, ou (avec Slang : pip install slangpy) si un nœud HLSL ne compile pas.
"""
import json
import os
import re
import struct
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
CPP = os.path.join(REPO, "unreal", "BestSlayer", "Source", "BestSlayer", "Private", "Arena", "BSFonderieKit.cpp")
sys.dont_write_bytecode = True

assets, customs = {}, []
colors = []   # nœud branché sur la couleur de base de chaque matière


def glb_meshes(path):
    """Maillages du fichier vraiment donné à l'import : nom, emplacements de matière, boîte (cm, repère d'Unreal)."""
    with open(path, "rb") as f:
        data = f.read()
    assert struct.unpack("<I", data[8:12])[0] == len(data), "GLB de mauvaise longueur"
    size = struct.unpack("<I", data[12:16])[0]
    doc = json.loads(data[20:20 + size])
    for m in doc["meshes"]:
        acc = [doc["accessors"][p["attributes"]["POSITION"]] for p in m["primitives"]]
        lo = [min(a["min"][i] for a in acc) * 100.0 for i in (0, 2, 1)]
        hi = [max(a["max"][i] for a in acc) * 100.0 for i in (0, 2, 1)]
        yield m["name"], [doc["materials"][p["material"]]["name"] for p in m["primitives"]], lo, hi


class Obj:
    def __init__(self, name="", cls="Obj"):
        self.name, self.cls, self.props, self.links = name, cls, {}, {}

    def set_editor_property(self, key, value):
        self.props[key] = value

    def get_editor_property(self, key):
        return self.props.get(key)

    def get_name(self):
        return self.name.split("/")[-1]

    def get_path_name(self):
        return self.name

    def __getattr__(self, key):   # tout autre appel de l'API : accepté sans effet
        if key.startswith("__"):
            raise AttributeError(key)
        return lambda *a, **k: Obj()


class Names:
    """Énumération : tout membre existe."""
    def __getattr__(self, key):
        return key


class StaticMesh(Obj):
    def __init__(self, name, slots, lo, hi):
        super().__init__(name, "StaticMesh")
        self.slots, self.lo, self.hi, self.worn = slots, lo, hi, {}

    def get_editor_property(self, key):
        if key == "nanite_settings":
            return Obj(cls="MeshNaniteSettings")
        if key == "static_materials":
            out = []
            for name in self.slots:
                o = Obj()
                o.set_editor_property("material_slot_name", name)
                out.append(o)
            return out
        if key in ("positive_bounds_extension", "negative_bounds_extension") and key not in self.props:
            return types.SimpleNamespace(x=0.0, y=0.0, z=0.0)   # comme Unreal : nulle tant que rien ne la règle
        return super().get_editor_property(key)

    def set_material(self, i, mi):
        self.worn[i] = mi.get_name()

    def get_bounding_box(self):
        v = lambda a: types.SimpleNamespace(x=a[0], y=a[1], z=a[2])
        less, more = (self.get_editor_property(p) for p in ("negative_bounds_extension", "positive_bounds_extension"))
        return types.SimpleNamespace(min=v([a - b for a, b in zip(self.lo, (less.x, less.y, less.z))]),
                                     max=v([a + b for a, b in zip(self.hi, (more.x, more.y, more.z))]))


class Tools(Obj):
    def create_asset(self, name, root, cls, factory):
        a = assets["{}/{}".format(root, name)] = Obj("{}/{}".format(root, name), str(cls))
        if cls == "MaterialParameterCollection":
            a.props["scalar_parameters"] = []
        return a

    def import_asset_tasks(self, tasks):
        for t in tasks:
            path = "{}/{}".format(t.props["destination_path"], t.props["destination_name"])
            if t.props["filename"].endswith(".glb"):
                for mesh, slots, lo, hi in glb_meshes(t.props["filename"]):
                    p = "{}/{}".format(t.props["destination_path"], mesh)
                    assets[p] = StaticMesh(p, slots, lo, hi)
            else:
                assets[path] = Obj(path)


class Mel(Obj):
    def create_material_expression(self, mat, cls, x, y):
        e = Obj(cls=cls)
        if cls == "MaterialExpressionCustom":
            customs.append(e)
        return e

    def connect_material_expressions(self, src, out, dst, pin):
        dst.links[pin] = src
        return True

    def connect_material_property(self, src, out, prop):
        if prop == "MP_BASE_COLOR":
            colors.append(src)
        return True


class Eal(Obj):
    def does_asset_exist(self, path):
        return path in assets

    def does_directory_exist(self, path):
        return any(a.startswith(path + "/") for a in assets)

    def delete_asset(self, path):
        assets.pop(path, None)

    def list_assets(self, root, recursive=True, include_folder=False):
        return [a + "." + a.split("/")[-1] for a in list(assets) if a.startswith(root + "/")]

    def rename_asset(self, old, new):
        a = assets.pop(old)
        a.name = new
        assets[new] = a


class Unreal(types.ModuleType):
    def __getattr__(self, key):
        if key.startswith("MaterialExpression"):
            return key
        if key in ("CustomMaterialOutputType", "MaterialSamplerType", "MaterialProperty", "TextureCompressionSettings", "BlendMode",
                   "MaterialShadingModel", "MaterialDomain", "BlendableLocation", "SceneTextureId", "LocalPositionOrigin",
                   "TranslucencyLightingMode", "MaterialUsage", "MaterialVectorCoordTransformSource", "MaterialVectorCoordTransform"):
            return Names()
        if key in ("Vector", "Rotator", "LinearColor", "Name", "CustomInput", "AssetImportTask", "MaterialFactoryNew",
                   "MaterialInstanceConstantFactoryNew", "MaterialParameterCollectionFactoryNew", "CollectionScalarParameter"):
            def make(*args):
                made = Obj(cls=key)
                if key == "Vector":
                    made.x, made.y, made.z = args if len(args) == 3 else (0.0, 0.0, 0.0)
                return made
            return make
        return key


u = Unreal("unreal")
u.AssetToolsHelpers = types.SimpleNamespace(get_asset_tools=lambda: Tools())
u.MaterialEditingLibrary, u.EditorAssetLibrary, u.StaticMesh = Mel(), Eal(), StaticMesh
u.get_editor_subsystem = lambda cls: Obj()
u.load_asset = lambda path: assets.get(path)
u.log = lambda text: None
sys.modules["unreal"] = u

sys.path.insert(0, HERE)
import build_fonderie_kit as kit   # noqa: E402


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding="utf-8") as f:
        return json.load(f)


render = read("unreal", "BestSlayer", "Data", "arena_render.json")
report = kit.build(read("assets", "data", "arena_fonderie.json"), {**render, **render["kit"]},
                   read("assets", "data", "arena_grade.json")["profiles"]["fonderie"])
errors = list(report["errors"])
with open(CPP, encoding="utf-8") as f:
    cpp = f.read()
posed = re.search(r"Names = \{(.*?)\};", cpp, re.S).group(1)
for module in re.findall(r'TEXT\("(\w+)"\)', posed):
    mesh = assets.get(kit.ROOT + "/SM_Fonderie_" + module)
    if mesh is None:
        errors.append("module SM_Fonderie_{} posé par le C++, jamais importé".format(module))
    elif any(mesh.worn.get(i) != "MI_FonderieKit_" + slot for i, slot in enumerate(mesh.slots)):
        errors.append("module {} mal habillé : {}".format(module, mesh.worn))

# le décor perd ses couleurs au fil de la partie : au moins une matière passe par ce nœud, relié à la collection
faded = [c for c in colors if c.props.get("description") == "Saturation du décor"]
if not faded or any(c.links["Sat"].cls != "MaterialExpressionCollectionParameter" for c in faded):
    errors.append("saturation du décor jamais branchée sur la couleur de base")

TYPES = {"MaterialExpressionPerInstanceRandom": "float", "MaterialExpressionQualitySwitch": "float", "MaterialExpressionAppendVector": "float4", "MaterialExpressionScalarParameter": "float", "MaterialExpressionTime": "float", "MaterialExpressionCollectionParameter": "float", "MaterialExpressionPixelDepth": "float",
         "MaterialExpressionTextureCoordinate": "float2", "MaterialExpressionSceneTexture": "float4"}
try:
    import slangpy
    compiler = slangpy.create_device(type=slangpy.DeviceType.cpu)
except ImportError:
    compiler = None
out_dir = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
os.makedirs(out_dir, exist_ok=True)
PRE = "#define Texture2DSample(T, S, U) T.Sample(S, U)\n#define Texture2DSampleBias(T, S, U, B) T.SampleBias(S, U, B)\n#define Texture2DSampleLevel(T, S, U, L) T.SampleLevel(S, U, L)\n"
for e in customs:
    params, decl, args = [], [], []
    for pin in e.props["inputs"]:
        name = pin.props["input_name"]
        src = e.links.get(name)
        if src is None:
            errors.append("{} : entrée {} non branchée".format(e.props["description"], name))
        elif src.cls == "MaterialExpressionTextureObjectParameter":
            decl.append("Texture2D {0}; SamplerState {0}Sampler;".format(name))
        else:
            kind = TYPES.get(src.cls, "float3")
            params.append("{} {}".format(kind, name))
            args.append("v{}.{}".format(len(args), {"float": "x", "float2": "xy", "float3": "xyz", "float4": "xyzw"}[kind]))
    kind_out = "float" if e.props["output_type"] == "CMOT_FLOAT1" else "float3"
    sig = ", ".join("float4 v{0} : TEXCOORD{0}".format(i) for i in range(len(args)))
    text = PRE + "\n".join(decl) + "\n{} Custom({})\n{{\n{}\n}}\nfloat4 main({}) : SV_Target {{ return float4(Custom({}){}); }}\n".format(
        kind_out, ", ".join(params), e.props["code"], sig, ", ".join(args), ", 0.0, 0.0, 1.0" if kind_out == "float" else ", 1.0")
    path = os.path.join(out_dir, e.props["description"] + ".frag.hlsl")
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    if compiler:
        try:
            compiler.load_module_from_source(e.props["description"], text)
        except Exception as error:
            errors.append("{} : {}".format(e.props["description"], str(error)[:600]))

for line in errors:
    print("ÉCHEC ", line)
print("{} matières, {} modules, {} nœuds HLSL {}, {} avertissement(s), {} erreur(s)".format(len(report["materials"]), len(report["modules"]),
      len(customs), "compilés" if compiler else "NON compilés (slangpy absent)", len(report["warnings"]), len(errors)))
sys.exit(1 if errors else 0)
