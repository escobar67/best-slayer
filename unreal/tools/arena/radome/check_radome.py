"""Vérifie build_radome.py sans Unreal : python3 check_radome.py [dossier de sortie du HLSL].

Un faux module `unreal` enregistre ce que le script crée. Échoue si une erreur est rapportée, si une matière ou un module
attendu par le C++ manque, ou (avec le compilateur Slang : pip install slangpy) si un nœud HLSL ne compile pas.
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
CPP = os.path.join(REPO, "unreal", "BestSlayer", "Source", "BestSlayer", "Private", "Arena", "Radome", "BSRadomeDecor.cpp")

assets, customs = {}, []
colors = []   # nœud branché sur la couleur de base de chaque matière
parameters, overrides, parents = [], [], {}   # comme check_cour.py : lus par l'aperçu (cour/preview_hlsl.py)


def glb_meshes(path):
    """Noms des maillages du fichier vraiment donné à l'import."""
    with open(path, "rb") as f:
        data = f.read()
    assert struct.unpack("<I", data[8:12])[0] == len(data), "GLB réécrit avec une mauvaise longueur"
    size = struct.unpack("<I", data[12:16])[0]
    return [m["name"] for m in json.loads(data[20:20 + size])["meshes"]]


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

    def get_bounding_box(self):
        v = lambda a: types.SimpleNamespace(x=a, y=a, z=a)
        return types.SimpleNamespace(min=v(0.0), max=v(700.0))

    def __getattr__(self, key):   # tout autre appel de l'API : accepté sans effet
        if key.startswith("__"):
            raise AttributeError(key)
        return lambda *a, **k: Obj()


class Names:
    """Énumération : tout membre existe."""
    def __getattr__(self, key):
        return key


class StaticMesh(Obj):
    def get_editor_property(self, key):
        return Obj(cls="MeshNaniteSettings") if key == "nanite_settings" else super().get_editor_property(key)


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
                for mesh in glb_meshes(t.props["filename"]):
                    p = "{}/{}".format(t.props["destination_path"], mesh)
                    assets[p] = StaticMesh(p)
            else:
                assets[path] = Obj(path)


class Mel(Obj):
    def create_material_expression(self, mat, cls, x, y):
        e = Obj(cls=cls)
        if cls == "MaterialExpressionCustom":
            e.owner = mat.name
            customs.append(e)
        if "Parameter" in cls:
            parameters.append(((cls, mat.name), e))
        return e

    def set_material_instance_parent(self, mi, parent):
        parents[mi.name] = parent.name

    def set_material_instance_scalar_parameter_value(self, mi, key, value):
        overrides.append((mi.name, parents[mi.name], key, value))

    set_material_instance_vector_parameter_value = set_material_instance_scalar_parameter_value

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
                   "MaterialVectorCoordTransformSource", "MaterialVectorCoordTransform", "MaterialPositionTransformSource"):
            return Names()
        if key in ("Vector", "Rotator", "LinearColor", "Name", "CustomInput", "AssetImportTask", "MaterialFactoryNew",
                   "MaterialInstanceConstantFactoryNew", "MaterialParameterCollectionFactoryNew", "CollectionScalarParameter"):
            def make(*args):
                made = Obj(cls=key)
                made.args = args
                return made
            return make
        return key


u = Unreal("unreal")
u.AssetToolsHelpers = types.SimpleNamespace(get_asset_tools=lambda: Tools())
u.MaterialEditingLibrary, u.EditorAssetLibrary, u.StaticMesh = Mel(), Eal(), StaticMesh
u.load_asset = lambda path: assets.get(path)
u.log = lambda text: None
sys.modules["unreal"] = u

with open(os.path.join(HERE, "build_radome.py"), encoding="utf-8") as f:
    source = f.read()
# la carte appelle l'acteur C++ : hors de portée ici ; le rapport n'est pas écrit dans le projet
script = {"__file__": os.path.join(HERE, "build_radome.py"), "__name__": "build_radome"}
exec(compile(source.rsplit("\nmain()", 1)[0], "build_radome.py", "exec"), script)
script["build_map"] = lambda arena: None
script["REPORT"] = os.path.join(tempfile.mkdtemp(), "radome-build.json")
script["main"]()
report = script["report"]
errors = list(report["errors"])

with open(CPP, encoding="utf-8") as f:
    cpp = f.read()
names = re.search(r"Names\[static_cast<int32>\(EBSRadomeMat::Count\)\] = \{(.*?)\};", cpp, re.S).group(1)
for name in re.findall(r'TEXT\("(\w+)"\)', names) + ["Etalonnage"]:
    if "/Game/BestSlayer/Arena/Radome/MI_Radome_" + name not in assets:
        errors.append("instance MI_Radome_{} attendue par le C++, jamais créée".format(name))
pieces = re.search(r"FBSRadomeModulePiece> Pieces = \{(.*?)\};", cpp, re.S).group(1)
for module, node in re.findall(r'\{TEXT\("(\w+)"\), TEXT\("(\w+)"\)', pieces):
    if "/Game/BestSlayer/Arena/Radome/Modules/SM_{}_{}".format(module, node) not in assets:
        errors.append("module SM_{}_{} attendu par le C++, jamais importé".format(module, node))

# le décor perd ses couleurs au fil de la partie : au moins une matière passe par ce nœud, relié à la collection
faded = [c for c in colors if c.props.get("description") == "Saturation du décor"]
if not faded or any(c.links["Sat"].cls != "MaterialExpressionCollectionParameter" for c in faded):
    errors.append("saturation du décor jamais branchée sur la couleur de base")

TYPES = {"MaterialExpressionScalarParameter": "float", "MaterialExpressionQualitySwitch": "float", "MaterialExpressionTime": "float", "MaterialExpressionCollectionParameter": "float", "MaterialExpressionPixelDepth": "float",
         "MaterialExpressionTextureCoordinate": "float2", "MaterialExpressionSceneTexture": "float4"}
try:
    import slangpy
    compiler = slangpy.create_device(type=slangpy.DeviceType.cpu)
except ImportError:
    compiler = None
out_dir = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
os.makedirs(out_dir, exist_ok=True)
PRE = "#define Texture2DSample(T, S, U) T.Sample(S, U)\n#define Texture2DSampleBias(T, S, U, B) T.SampleBias(S, U, B)\n#define Texture2DSampleLevel(T, S, U, L) T.SampleLevel(S, U, L)\n#define Texture2DSampleGrad(T, S, U, X, Y) T.SampleGrad(S, U, X, Y)\n"
for e in customs:
    # Slang compile ici un shader de pixel : ce qu'il ne peut pas voir est refusé à la main
    body, desc = re.sub(r"#if RAYHITGROUPSHADER.*?#endif", "", e.props["code"], flags=re.S), e.props["description"]
    if re.search(r"\b(ddx|ddy|fwidth)\s*\(|\.Sample\s*\(", body):
        errors.append("{} : dérivée d'écran sans garde RAYHITGROUPSHADER (refusée en lancer de rayons)".format(desc))
    if desc.endswith(("_centre", "_carre")) and re.search(r"\bdd[xy]\s*\(|Texture2DSample(Bias)?\s*\(", e.props["code"]):
        errors.append("{} : lecture à dérivée dans un shader de sommet".format(desc))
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
    sig = ", ".join("float4 v{0} : TEXCOORD{0}".format(i) for i in range(len(args)))
    text = PRE + "\n".join(decl) + "\nfloat3 Custom({})\n{{\n{}\n}}\nfloat4 main({}) : SV_Target {{ return float4(Custom({}), 1.0); }}\n".format(
        ", ".join(params), e.props["code"], sig, ", ".join(args))
    path = os.path.join(out_dir, e.props["description"] + ".frag.hlsl")
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    if compiler:
        try:
            compiler.load_module_from_source(e.props["description"], text)
        except RuntimeError as error:
            errors.append("{} : {}".format(e.props["description"], str(error)[:600]))

if __name__ == "__main__":
    for line in errors:
        print("ÉCHEC ", line)
    print("{} matières, {} modules, {} nœuds HLSL {}, {} avertissement(s), {} erreur(s)".format(len(report["materials"]), len(report["modules"]),
          len(customs), "compilés" if compiler else "NON compilés (slangpy absent)", len(report["warnings"]), len(errors)))
    sys.exit(1 if errors else 0)
