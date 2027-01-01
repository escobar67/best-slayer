"""Vérifie build_cour.py sans Unreal : python3 check_cour.py [dossier de sortie du HLSL].

Un faux module `unreal` enregistre ce que le script crée. Échoue si une erreur est rapportée, si une matière attendue
par le C++ manque, ou (avec le compilateur Slang : pip install slangpy) si un nœud HLSL ne compile pas.
"""
import json
import os
import re
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
CPP = os.path.join(REPO, "unreal", "BestSlayer", "Source", "BestSlayer", "Private", "Arena", "Cour", "BSCourDecor.cpp")

assets, customs = {}, []
colors = []   # nœud branché sur la couleur de base de chaque matière
parameters, overrides, parents = [], [], {}   # ((classe, matière), nœud), (instance, matière, paramètre, valeur), instance → matière


class Obj:
    def __init__(self, name="", cls="Obj"):
        self.name, self.cls, self.props, self.links, self.outs = name, cls, {}, {}, {}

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
        return self.props.setdefault(key, Obj(cls="MeshNaniteSettings")) if key == "nanite_settings" else super().get_editor_property(key)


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
        dst.outs[pin] = out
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
                   "MaterialVectorCoordTransformSource", "MaterialVectorCoordTransform"):
            return Names()
        if key in ("Vector", "Rotator", "LinearColor", "Name", "CustomInput", "AssetImportTask", "MaterialFactoryNew",
                   "MaterialInstanceConstantFactoryNew", "MaterialParameterCollectionFactoryNew", "CollectionScalarParameter"):
            def make(*args):
                made = Obj(cls=key)
                made.args = args
                return made
            return make
        return key


NANITE = "/Game/BestSlayer/Arena/Cour/Nanite/SM_"


class Arena(Obj):
    """Décor fixe du C++ : la nuit et le jour partagent une pièce, l'observatoire a la sienne."""
    def bake_decor(self):
        place = self.props["map_id"].args[0]
        made = [NANITE + k for k in (["commun", "relue"] if place != "astres_morts" else ["obs"])]
        for path in made:
            assets.setdefault(path, StaticMesh(path))
        return made


class Editor(Obj):
    def spawn_actor_from_class(self, *args):
        return Arena()


u = Unreal("unreal")
u.AssetToolsHelpers = types.SimpleNamespace(get_asset_tools=lambda: Tools())
u.MaterialEditingLibrary, u.EditorAssetLibrary, u.StaticMesh = Mel(), Eal(), StaticMesh
u.load_asset = lambda path: assets.get(path)
u.log = lambda text: None
u.load_object = lambda outer, path: assets.get(path.split(".")[0])
u.get_editor_subsystem = lambda cls: Editor()
u.NaniteFallbackTarget = Names()
assets[NANITE + "relue"] = StaticMesh(NANITE + "relue")     # déjà fabriquée : rien à refaire
for setting in (("enabled", True), ("position_precision", 5)):
    assets[NANITE + "relue"].get_editor_property("nanite_settings").set_editor_property(*setting)
assets[NANITE + "perimee"] = StaticMesh(NANITE + "perimee")  # forme d'un ancien décor : doit partir
sys.modules["unreal"] = u

with open(os.path.join(HERE, "build_cour.py"), encoding="utf-8") as f:
    source = f.read()
# la carte appelle l'acteur C++ : hors de portée ici ; le rapport n'est pas écrit dans le projet
script = {"__file__": os.path.join(HERE, "build_cour.py"), "__name__": "build_cour"}
exec(compile(source.rsplit("\nmain()", 1)[0], "build_cour.py", "exec"), script)
script["build_map"] = lambda *a: None
script["REPORT"] = os.path.join(tempfile.mkdtemp(), "cour-build.json")
script["main"]()
report = script["report"]
errors = list(report["errors"])

with open(CPP, encoding="utf-8") as f:
    cpp = f.read()
names = re.findall(r'case EBSCourMat::\w+: return TEXT\("(\w+)"\)', cpp)
if len(names) < 20:
    errors.append("liste des matières illisible dans BSCourDecor.cpp")
for place in ("Nuit", "Jour", "Obs"):
    for name in names + ["Etalonnage"]:
        if "/Game/BestSlayer/Arena/Cour/MI_Cour_{}_{}".format(place, name) not in assets:
            errors.append("instance MI_Cour_{}_{} attendue par le C++, jamais créée".format(place, name))
# chaque paramètre réglé par une instance existe dans sa matière maîtresse
known = {}
for (cls, mat), e in parameters:
    known.setdefault(mat, set()).add(e.props.get("parameter_name"))
for mi, parent, key, _ in overrides:
    if key not in known.get(parent, set()):
        errors.append("{} règle « {} », absent de {}".format(mi, key, parent))

# décor en Nanite : pièces neuves réglées, pièce à jour laissée, ancienne retirée, matières prêtes pour Nanite
if {"maillages": 3, "neufs": 2, "retires": 1} != report["nanite"] or NANITE + "perimee" in assets:
    errors.append("maillages Nanite : bilan inattendu {}".format(report["nanite"]))
for name in ("commun", "obs"):
    made = assets[NANITE + name].props.get("nanite_settings")
    if made is None or made.props.get("enabled") is not True or made.props.get("position_precision") != 5 or made.props.get("fallback_percent_triangles") != 1.0:
        errors.append("maillage {} : Nanite mal réglé".format(name))
for name in ("Pierre", "Sol", "Metal", "Lointain", "Braise", "Fenetre", "Lune"):
    if assets["/Game/BestSlayer/Arena/Cour/M_Cour_" + name].props.get("used_with_nanite") is not True:
        errors.append("M_Cour_{} : drapeau Nanite absent, la pierre serait grise en jeu".format(name))

# hors du pixel shader, Texture2DSample lit la pleine taille : aucune matière posée en Nanite ne doit s'en servir
for e in customs:
    if e.owner.split("M_Cour_")[-1] in ("Pierre", "Sol", "Metal", "Lointain", "Braise", "Fenetre", "Lune") and "Texture2DSample(" in e.props["code"]:
        errors.append("{} : lecture de texture sans pente".format(e.props["description"]))

# le décor perd ses couleurs au fil de la partie : au moins une matière passe par ce nœud, relié à la collection
faded = [c for c in colors if c.props.get("description") == "Saturation du décor"]
if not faded or any(c.links["Sat"].cls != "MaterialExpressionCollectionParameter" for c in faded):
    errors.append("saturation du décor jamais branchée sur la couleur de base")

TYPES = {"MaterialExpressionScalarParameter": "float", "MaterialExpressionTime": "float", "MaterialExpressionCollectionParameter": "float", "MaterialExpressionPixelDepth": "float",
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
    params, decl, args = [], [], []
    for pin in e.props["inputs"]:
        name = pin.props["input_name"]
        src = e.links.get(name)
        if src is None:
            errors.append("{} : entrée {} non branchée".format(e.props["description"], name))
        elif src.cls == "MaterialExpressionTextureObjectParameter":
            decl.append("Texture2D {0}; SamplerState {0}Sampler;".format(name))
        else:
            kind = "float" if e.outs.get(name) == "A" else TYPES.get(src.cls, "float3")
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
    print("{} matières, {} nœuds HLSL {}, {} avertissement(s), {} erreur(s)".format(len(report["materials"]), len(customs),
          "compilés" if compiler else "NON compilés (slangpy absent)", len(report["warnings"]), len(errors)))
    sys.exit(1 if errors else 0)
